/*
 * vl_vulkan_mote.inc - Pure-Blood Mote procedural Gaussian splatting compute backend.
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_set_mote_pipelines
 *   - vl_vk_upload_mote_scene
 *   - vl_vk_render_mote_frame
 *   - vl_vk_get_mote_stats
 *   - vl_vk_window_present_mote_frame
 */

#define VL_MOTE_UBO_SIZE       256u
#define VL_MOTE_PAGE_STRIDE    64u
#define VL_MOTE_SPLAT_STRIDE   32u
#define VL_MOTE_HULL_STRIDE    32u
#define VL_MOTE_MAX_TIES       16384u
#define VL_MOTE_TIES_BYTES     ((4u + 2u * VL_MOTE_MAX_TIES) * 4u)

typedef struct {
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    VkDescriptorSet       ds[2]; /* ping-pong history_prev/history_next */
    VkPipelineLayout      layout;

    VkShaderModule        clear_mod;
    VkShaderModule        hull_mod;
    VkShaderModule        splat_mod;
    VkShaderModule        shade_mod;

    VkPipeline            clear_pipe;
    VkPipeline            hull_pipe;
    VkPipeline            splat_pipe;
    VkPipeline            shade_pipe;
    int                   has_pipelines;

    /* Persistent VRAM / coherent scene SSBOs */
    VLBuffer              ubo_buf;
    VLBuffer              pages_buf;
    VLBuffer              splats_buf;
    VLBuffer              hulls_buf;
    VLBuffer              chart_buf;
    uint32_t              page_count;
    uint32_t              splat_count;
    uint32_t              hull_count;
    uint32_t              chart_len;
    int                   has_scene;

    /* Host-RAM shadows for 4 KB dirty-chunk incremental SSBO uploads */
    uint8_t*              pages_shadow;
    size_t                pages_shadow_cap;
    size_t                pages_synced_bytes;
    uint8_t*              splats_shadow;
    size_t                splats_shadow_cap;
    size_t                splats_synced_bytes;
    uint8_t*              hulls_shadow;
    size_t                hulls_shadow_cap;
    size_t                hulls_synced_bytes;
    uint8_t*              chart_shadow;
    size_t                chart_shadow_cap;
    size_t                chart_synced_bytes;

    /* Descriptor set cache (re-written only on buffer realloc or target resize) */
    int                   desc_dirty;
    uint32_t              desc_w;
    uint32_t              desc_h;

    /* Screen-sized transient + temporal ping-pong buffers */
    uint32_t              target_w;
    uint32_t              target_h;
    VLBuffer              seen_buf;
    VLBuffer              hull_depth_buf;
    VLBuffer              ties_buf;
    VLBuffer              hist_buf[2];
    VLBuffer              out_rgba_buf;
    uint32_t              ping_pong;

    /* Staging image for swapchain blit presentation */
    uint32_t              present_w;
    uint32_t              present_h;
    uint32_t              present_fmt;
    VkImage               present_img;
    VkDeviceMemory        present_mem;
    VkImageView           present_view;
    int                   present_init;

    /* Last-frame readback telemetry [ties_count, ties_overflow, gaps_closed, open_gaps] */
    uint32_t              last_stats[4];
} VLMoteState;

static VLMoteState* vl_mote_state(VLContext* c) {
    if (!c->mote) {
        c->mote = calloc(1, sizeof(VLMoteState));
    }
    return (VLMoteState*)c->mote;
}

static void vl_mote_destroy_present_img(VkDevice dev, VLMoteState* m) {
    if (m->present_view) { g_vk.vkDestroyImageView(dev, m->present_view, NULL); m->present_view = VK_NULL_HANDLE; }
    if (m->present_img)  { g_vk.vkDestroyImage(dev, m->present_img, NULL); m->present_img = VK_NULL_HANDLE; }
    if (m->present_mem)  { g_vk.vkFreeMemory(dev, m->present_mem, NULL); m->present_mem = VK_NULL_HANDLE; }
    m->present_w = 0;
    m->present_h = 0;
    m->present_fmt = 0;
    m->present_init = 0;
}

static void vl_cleanup_mote_slot(VLContext* c) {
    VLMoteState* m = (VLMoteState*)c->mote;
    if (!m) return;
    vl_mote_destroy_present_img(c->device, m);
    vl_destroy_buffer(c->device, &m->ubo_buf);
    vl_destroy_buffer(c->device, &m->pages_buf);
    vl_destroy_buffer(c->device, &m->splats_buf);
    vl_destroy_buffer(c->device, &m->hulls_buf);
    vl_destroy_buffer(c->device, &m->chart_buf);
    vl_destroy_buffer(c->device, &m->seen_buf);
    vl_destroy_buffer(c->device, &m->hull_depth_buf);
    vl_destroy_buffer(c->device, &m->ties_buf);
    vl_destroy_buffer(c->device, &m->hist_buf[0]);
    vl_destroy_buffer(c->device, &m->hist_buf[1]);
    vl_destroy_buffer(c->device, &m->out_rgba_buf);
    if (m->clear_pipe) g_vk.vkDestroyPipeline(c->device, m->clear_pipe, NULL);
    if (m->hull_pipe)  g_vk.vkDestroyPipeline(c->device, m->hull_pipe, NULL);
    if (m->splat_pipe) g_vk.vkDestroyPipeline(c->device, m->splat_pipe, NULL);
    if (m->shade_pipe) g_vk.vkDestroyPipeline(c->device, m->shade_pipe, NULL);
    if (m->clear_mod)  g_vk.vkDestroyShaderModule(c->device, m->clear_mod, NULL);
    if (m->hull_mod)   g_vk.vkDestroyShaderModule(c->device, m->hull_mod, NULL);
    if (m->splat_mod)  g_vk.vkDestroyShaderModule(c->device, m->splat_mod, NULL);
    if (m->shade_mod)  g_vk.vkDestroyShaderModule(c->device, m->shade_mod, NULL);
    if (m->layout)     g_vk.vkDestroyPipelineLayout(c->device, m->layout, NULL);
    if (m->dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, m->dsl, NULL);
    if (m->desc_pool)  g_vk.vkDestroyDescriptorPool(c->device, m->desc_pool, NULL);
    free(m->pages_shadow);
    free(m->splats_shadow);
    free(m->hulls_shadow);
    free(m->chart_shadow);
    free(m);
    c->mote = NULL;
}

static VkDeviceSize vl_mote_grow_cap(VkDeviceSize cur_size, VkDeviceSize needed, VkDeviceSize min_cap) {
    if (cur_size >= needed) return needed;
    VkDeviceSize cap = cur_size ? cur_size : min_cap;
    if (cap < min_cap) cap = min_cap;
    while (cap < needed) {
        VkDeviceSize next = cap + (cap >> 1);
        if (next <= cap) { cap = needed; break; }
        cap = next;
    }
    cap = (cap + 4095u) & ~(VkDeviceSize)4095u;
    if (cap > (VkDeviceSize)INT32_MAX) cap = (VkDeviceSize)INT32_MAX;
    if (cap < needed) cap = needed;
    return cap;
}

static int vl_mote_sync_dirty_4k(VLBuffer* dst,
                                 uint8_t** shadow, size_t* shadow_cap, size_t* synced_bytes,
                                 const void* src, size_t new_bytes, size_t min_zero_bytes) {
    if (new_bytes == 0u) {
        if (*synced_bytes != 0u || !dst->mapped) {
            if (dst->mapped && min_zero_bytes > 0u) {
                memset(dst->mapped, 0, min_zero_bytes);
            }
            if (*shadow && *shadow_cap >= min_zero_bytes && min_zero_bytes > 0u) {
                memset(*shadow, 0, min_zero_bytes);
            }
            *synced_bytes = 0u;
        }
        return VL_VK_OK;
    }
    if (*shadow_cap < new_bytes) {
        size_t new_cap = (size_t)vl_mote_grow_cap((VkDeviceSize)*shadow_cap, (VkDeviceSize)new_bytes, 4096u);
        uint8_t* p = (uint8_t*)realloc(*shadow, new_cap);
        if (!p) {
            vl_set_err("out of host memory for mote shadow buffer");
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
        if (new_cap > *shadow_cap) {
            memset(p + *shadow_cap, 0, new_cap - *shadow_cap);
        }
        *shadow = p;
        *shadow_cap = new_cap;
    }
    const uint8_t* src_b = (const uint8_t*)src;
    uint8_t* dst_b = (uint8_t*)dst->mapped;
    uint8_t* sh_b = *shadow;
    if (*synced_bytes == 0u) {
        memcpy(dst_b, src_b, new_bytes);
        memcpy(sh_b, src_b, new_bytes);
    } else {
        const size_t chunk = 4096u;
        size_t common = new_bytes < *synced_bytes ? new_bytes : *synced_bytes;
        for (size_t off = 0u; off < common; off += chunk) {
            size_t len = (common - off < chunk) ? (common - off) : chunk;
            if (memcmp(sh_b + off, src_b + off, len) != 0) {
                memcpy(dst_b + off, src_b + off, len);
                memcpy(sh_b + off, src_b + off, len);
            }
        }
        if (new_bytes > common) {
            size_t tail = new_bytes - common;
            memcpy(dst_b + common, src_b + common, tail);
            memcpy(sh_b + common, src_b + common, tail);
        }
    }
    *synced_bytes = new_bytes;
    return VL_VK_OK;
}

static void vl_mote_cmd_barrier(VkCommandBuffer cmd, VkFlags src_stage, VkFlags dst_stage,
                                VkFlags src_access, VkFlags dst_access) {
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = src_access;
    mb.dstAccessMask = dst_access;
    g_vk.vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0, 1, &mb, 0, NULL, 0, NULL);
}

static int vl_mote_ensure_descriptors(VLContext* c, VLMoteState* m) {
    if (m->dsl && m->layout && m->desc_pool) return VL_VK_OK;

    VkDescriptorPoolSize pool_sizes[2] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 20u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 2u;
    dpci.poolSizeCount = 2u;
    dpci.pPoolSizes = pool_sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &m->desc_pool) != VK_SUCCESS) {
        vl_set_err("mote vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[11];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0;
    binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u;
    binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    for (uint32_t i = 1u; i <= 10u; i++) {
        binds[i].binding = i;
        binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binds[i].descriptorCount = 1u;
        binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 11u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &m->dsl) != VK_SUCCESS) {
        vl_set_err("mote vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[2] = { m->dsl, m->dsl };
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = m->desc_pool;
    dsai.descriptorSetCount = 2u;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, m->ds) != VK_SUCCESS) {
        vl_set_err("mote vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0u, 8u };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &m->dsl;
    plci.pushConstantRangeCount = 1u;
    plci.pPushConstantRanges = &pcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &m->layout) != VK_SUCCESS) {
        vl_set_err("mote vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_mote_make_compute_pipe(VLContext* c, VkPipelineLayout layout,
                                     VkShaderModule mod, VkPipeline* out_pipe) {
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = mod;
    cpci.stage.pName = "main";
    cpci.layout = layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("mote vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_mote_pipelines(uint64_t handle,
                                 const uint8_t* clear_spv, uint32_t clear_len,
                                 const uint8_t* hull_spv, uint32_t hull_len,
                                 const uint8_t* splat_spv, uint32_t splat_len,
                                 const uint8_t* shade_spv, uint32_t shade_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!clear_spv || !hull_spv || !splat_spv || !shade_spv) {
        vl_set_err("null SPIR-V pointer passed to vl_vk_set_mote_pipelines");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLMoteState* m = vl_mote_state(c);
    if (!m) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_mote_ensure_descriptors(c, m);
    if (rc != VL_VK_OK) return rc;

    VkShaderModule cm = VK_NULL_HANDLE, hm = VK_NULL_HANDLE, sm = VK_NULL_HANDLE, fm = VK_NULL_HANDLE;
    VkPipeline cp = VK_NULL_HANDLE, hp = VK_NULL_HANDLE, sp = VK_NULL_HANDLE, fp = VK_NULL_HANDLE;
    if ((rc = vl_create_shader_mod(c->device, clear_spv, clear_len, &cm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, hull_spv, hull_len, &hm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, splat_spv, splat_len, &sm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, shade_spv, shade_len, &fm)) != VL_VK_OK) goto fail;

    if ((rc = vl_mote_make_compute_pipe(c, m->layout, cm, &cp)) != VL_VK_OK) goto fail;
    if ((rc = vl_mote_make_compute_pipe(c, m->layout, hm, &hp)) != VL_VK_OK) goto fail;
    if ((rc = vl_mote_make_compute_pipe(c, m->layout, sm, &sp)) != VL_VK_OK) goto fail;
    if ((rc = vl_mote_make_compute_pipe(c, m->layout, fm, &fp)) != VL_VK_OK) goto fail;

    if (m->clear_pipe) g_vk.vkDestroyPipeline(c->device, m->clear_pipe, NULL);
    if (m->hull_pipe)  g_vk.vkDestroyPipeline(c->device, m->hull_pipe, NULL);
    if (m->splat_pipe) g_vk.vkDestroyPipeline(c->device, m->splat_pipe, NULL);
    if (m->shade_pipe) g_vk.vkDestroyPipeline(c->device, m->shade_pipe, NULL);
    if (m->clear_mod)  g_vk.vkDestroyShaderModule(c->device, m->clear_mod, NULL);
    if (m->hull_mod)   g_vk.vkDestroyShaderModule(c->device, m->hull_mod, NULL);
    if (m->splat_mod)  g_vk.vkDestroyShaderModule(c->device, m->splat_mod, NULL);
    if (m->shade_mod)  g_vk.vkDestroyShaderModule(c->device, m->shade_mod, NULL);

    m->clear_mod = cm; m->clear_pipe = cp;
    m->hull_mod  = hm; m->hull_pipe  = hp;
    m->splat_mod = sm; m->splat_pipe = sp;
    m->shade_mod = fm; m->shade_pipe = fp;
    m->has_pipelines = 1;
    return VL_VK_OK;

fail:
    if (cp) g_vk.vkDestroyPipeline(c->device, cp, NULL);
    if (hp) g_vk.vkDestroyPipeline(c->device, hp, NULL);
    if (sp) g_vk.vkDestroyPipeline(c->device, sp, NULL);
    if (fp) g_vk.vkDestroyPipeline(c->device, fp, NULL);
    if (cm) g_vk.vkDestroyShaderModule(c->device, cm, NULL);
    if (hm) g_vk.vkDestroyShaderModule(c->device, hm, NULL);
    if (sm) g_vk.vkDestroyShaderModule(c->device, sm, NULL);
    if (fm) g_vk.vkDestroyShaderModule(c->device, fm, NULL);
    return rc;
}

static int vl_mote_ensure_scene_dummies(VLContext* c, VLMoteState* m) {
    int rc;
    VkBuffer prev_ubo = m->ubo_buf.buf;
    VkBuffer prev_p = m->pages_buf.buf;
    VkBuffer prev_s = m->splats_buf.buf;
    VkBuffer prev_h = m->hulls_buf.buf;
    VkBuffer prev_c = m->chart_buf.buf;
    VkBuffer prev_t = m->ties_buf.buf;
    if ((rc = vl_ensure_buffer(c, &m->ubo_buf, VL_MOTE_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->pages_buf, m->pages_buf.size ? m->pages_buf.size : VL_MOTE_PAGE_STRIDE, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->splats_buf, m->splats_buf.size ? m->splats_buf.size : VL_MOTE_SPLAT_STRIDE, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->hulls_buf, m->hulls_buf.size ? m->hulls_buf.size : VL_MOTE_HULL_STRIDE, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->chart_buf, m->chart_buf.size ? m->chart_buf.size : 16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->ties_buf, VL_MOTE_TIES_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_ubo != m->ubo_buf.buf || prev_p != m->pages_buf.buf || prev_s != m->splats_buf.buf ||
        prev_h != m->hulls_buf.buf || prev_c != m->chart_buf.buf || prev_t != m->ties_buf.buf) {
        m->desc_dirty = 1;
    }
    return VL_VK_OK;
}

static int vl_mote_ensure_targets(VLContext* c, VLMoteState* m, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return VL_VK_ERR_INVALID_ARG;
    uint64_t px = (uint64_t)w * (uint64_t)h;
    if (px > (uint64_t)(INT32_MAX / 16)) {
        vl_set_err("mote framebuffer dimensions exceed buffer safety limit");
        return VL_VK_ERR_INVALID_ARG;
    }
    int need_zero = (m->target_w != w || m->target_h != h);
    VkDeviceSize seen_bytes = (VkDeviceSize)(px * 8ULL);
    VkDeviceSize hd_bytes   = (VkDeviceSize)(px * 4ULL);
    VkDeviceSize hist_bytes = (VkDeviceSize)(px * 16ULL);
    VkDeviceSize out_bytes  = (VkDeviceSize)(px * 4ULL);
    VkBuffer prev_seen = m->seen_buf.buf;
    VkBuffer prev_hd = m->hull_depth_buf.buf;
    VkBuffer prev_h0 = m->hist_buf[0].buf;
    VkBuffer prev_h1 = m->hist_buf[1].buf;
    VkBuffer prev_out = m->out_rgba_buf.buf;
    int rc;
    if ((rc = vl_ensure_buffer(c, &m->seen_buf, seen_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->hull_depth_buf, hd_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->hist_buf[0], hist_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->hist_buf[1], hist_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->out_rgba_buf, out_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) != VL_VK_OK) return rc;
    if (need_zero || prev_seen != m->seen_buf.buf || prev_hd != m->hull_depth_buf.buf ||
        prev_h0 != m->hist_buf[0].buf || prev_h1 != m->hist_buf[1].buf || prev_out != m->out_rgba_buf.buf) {
        m->desc_dirty = 1;
    }
    if (need_zero) {
        memset(m->hist_buf[0].mapped, 0, (size_t)hist_bytes);
        memset(m->hist_buf[1].mapped, 0, (size_t)hist_bytes);
        m->ping_pong = 0u;
    }
    m->target_w = w;
    m->target_h = h;
    return VL_VK_OK;
}

static void vl_mote_update_desc_sets(VLContext* c, VLMoteState* m) {
    if (!m->desc_dirty && m->desc_w == m->target_w && m->desc_h == m->target_h) {
        return;
    }
    uint64_t px = (uint64_t)m->target_w * (uint64_t)m->target_h;
    VkDeviceSize seen_bytes = (VkDeviceSize)(px * 8ULL);
    VkDeviceSize hd_bytes   = (VkDeviceSize)(px * 4ULL);
    VkDeviceSize hist_bytes = (VkDeviceSize)(px * 16ULL);
    VkDeviceSize out_bytes  = (VkDeviceSize)(px * 4ULL);
    VkDeviceSize page_bytes = m->pages_buf.size ? m->pages_buf.size : VL_MOTE_PAGE_STRIDE;
    VkDeviceSize splat_bytes = m->splats_buf.size ? m->splats_buf.size : VL_MOTE_SPLAT_STRIDE;
    VkDeviceSize hull_bytes = m->hulls_buf.size ? m->hulls_buf.size : VL_MOTE_HULL_STRIDE;
    VkDeviceSize chart_bytes = m->chart_buf.size ? m->chart_buf.size : 16u;

    for (uint32_t s = 0u; s < 2u; s++) {
        uint32_t prev_i = s;
        uint32_t next_i = s ^ 1u;
        VkDescriptorBufferInfo bi[11] = {
            { m->ubo_buf.buf,           0, VL_MOTE_UBO_SIZE },
            { m->pages_buf.buf,         0, page_bytes },
            { m->splats_buf.buf,        0, splat_bytes },
            { m->hulls_buf.buf,         0, hull_bytes },
            { m->seen_buf.buf,          0, seen_bytes },
            { m->hull_depth_buf.buf,    0, hd_bytes },
            { m->ties_buf.buf,          0, VL_MOTE_TIES_BYTES },
            { m->chart_buf.buf,         0, chart_bytes },
            { m->hist_buf[prev_i].buf,  0, hist_bytes },
            { m->hist_buf[next_i].buf,  0, hist_bytes },
            { m->out_rgba_buf.buf,      0, out_bytes },
        };
        VkWriteDescriptorSet ws[11];
        memset(ws, 0, sizeof(ws));
        for (uint32_t i = 0u; i < 11u; i++) {
            ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            ws[i].dstSet = m->ds[s];
            ws[i].dstBinding = i;
            ws[i].descriptorCount = 1u;
            ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            ws[i].pBufferInfo = &bi[i];
        }
        g_vk.vkUpdateDescriptorSets(c->device, 11u, ws, 0u, NULL);
    }
    m->desc_dirty = 0;
    m->desc_w = m->target_w;
    m->desc_h = m->target_h;
}

int32_t vl_vk_upload_mote_scene(uint64_t handle,
                                const uint8_t* pages, uint32_t pages_len, uint32_t page_count,
                                const uint8_t* splats, uint32_t splats_len, uint32_t splat_count,
                                const uint8_t* hull_blocks, uint32_t hull_len, uint32_t hull_count,
                                const float* chart_f32, uint32_t chart_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if ((page_count > 0 && !pages) || (splat_count > 0 && !splats) ||
        (hull_count > 0 && !hull_blocks) || (chart_len > 0 && !chart_f32)) {
        vl_set_err("null pointer with nonzero count in vl_vk_upload_mote_scene");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint64_t p_req = (uint64_t)page_count * VL_MOTE_PAGE_STRIDE;
    uint64_t s_req = (uint64_t)splat_count * VL_MOTE_SPLAT_STRIDE;
    uint64_t h_req = (uint64_t)hull_count * VL_MOTE_HULL_STRIDE;
    uint64_t c_req = (uint64_t)chart_len * 4ULL;
    if (p_req > (uint64_t)INT32_MAX || s_req > (uint64_t)INT32_MAX ||
        h_req > (uint64_t)INT32_MAX || c_req > (uint64_t)INT32_MAX) {
        vl_set_err("mote scene buffer exceeds safety limit");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((uint64_t)pages_len < p_req || (uint64_t)splats_len < s_req || (uint64_t)hull_len < h_req) {
        vl_set_err("mote scene byte slice shorter than count * stride");
        return VL_VK_ERR_INVALID_ARG;
    }

    VLMoteState* m = vl_mote_state(c);
    if (!m) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    VkDeviceSize pbytes = page_count ? (VkDeviceSize)page_count * VL_MOTE_PAGE_STRIDE : VL_MOTE_PAGE_STRIDE;
    VkDeviceSize sbytes = splat_count ? (VkDeviceSize)splat_count * VL_MOTE_SPLAT_STRIDE : VL_MOTE_SPLAT_STRIDE;
    VkDeviceSize hbytes = hull_count ? (VkDeviceSize)hull_count * VL_MOTE_HULL_STRIDE : VL_MOTE_HULL_STRIDE;
    VkDeviceSize cbytes = chart_len ? (VkDeviceSize)chart_len * 4ULL : 16u;

    VkDeviceSize p_alloc = vl_mote_grow_cap(m->pages_buf.size, pbytes, 64u * 1024u);
    VkDeviceSize s_alloc = vl_mote_grow_cap(m->splats_buf.size, sbytes, 256u * 1024u);
    VkDeviceSize h_alloc = vl_mote_grow_cap(m->hulls_buf.size, hbytes, 32u * 1024u);
    VkDeviceSize c_alloc = vl_mote_grow_cap(m->chart_buf.size, cbytes, 16u * 1024u);

    int p_grow = (m->pages_buf.buf == VK_NULL_HANDLE || m->pages_buf.size < pbytes);
    int s_grow = (m->splats_buf.buf == VK_NULL_HANDLE || m->splats_buf.size < sbytes);
    int h_grow = (m->hulls_buf.buf == VK_NULL_HANDLE || m->hulls_buf.size < hbytes);
    int c_grow = (m->chart_buf.buf == VK_NULL_HANDLE || m->chart_buf.size < cbytes);

    VkBuffer prev_ubo = m->ubo_buf.buf;
    VkBuffer prev_p = m->pages_buf.buf;
    VkBuffer prev_s = m->splats_buf.buf;
    VkBuffer prev_h = m->hulls_buf.buf;
    VkBuffer prev_c = m->chart_buf.buf;
    VkBuffer prev_t = m->ties_buf.buf;
    int rc;
    if ((rc = vl_ensure_buffer(c, &m->ubo_buf, VL_MOTE_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &m->pages_buf, p_grow ? p_alloc : pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_p != m->pages_buf.buf) { m->pages_synced_bytes = 0u; m->desc_dirty = 1; }
    if ((rc = vl_ensure_buffer(c, &m->splats_buf, s_grow ? s_alloc : sbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_s != m->splats_buf.buf) { m->splats_synced_bytes = 0u; m->desc_dirty = 1; }
    if ((rc = vl_ensure_buffer(c, &m->hulls_buf, h_grow ? h_alloc : hbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_h != m->hulls_buf.buf) { m->hulls_synced_bytes = 0u; m->desc_dirty = 1; }
    if ((rc = vl_ensure_buffer(c, &m->chart_buf, c_grow ? c_alloc : cbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_c != m->chart_buf.buf) { m->chart_synced_bytes = 0u; m->desc_dirty = 1; }
    if ((rc = vl_ensure_buffer(c, &m->ties_buf, VL_MOTE_TIES_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if (prev_ubo != m->ubo_buf.buf || prev_t != m->ties_buf.buf || !m->has_scene) m->desc_dirty = 1;

    if ((rc = vl_mote_sync_dirty_4k(&m->pages_buf, &m->pages_shadow, &m->pages_shadow_cap, &m->pages_synced_bytes,
                                    pages, (size_t)page_count * VL_MOTE_PAGE_STRIDE, VL_MOTE_PAGE_STRIDE)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_sync_dirty_4k(&m->splats_buf, &m->splats_shadow, &m->splats_shadow_cap, &m->splats_synced_bytes,
                                    splats, (size_t)splat_count * VL_MOTE_SPLAT_STRIDE, VL_MOTE_SPLAT_STRIDE)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_sync_dirty_4k(&m->hulls_buf, &m->hulls_shadow, &m->hulls_shadow_cap, &m->hulls_synced_bytes,
                                    hull_blocks, (size_t)hull_count * VL_MOTE_HULL_STRIDE, VL_MOTE_HULL_STRIDE)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_sync_dirty_4k(&m->chart_buf, &m->chart_shadow, &m->chart_shadow_cap, &m->chart_synced_bytes,
                                    chart_f32, (size_t)chart_len * 4u, 16u)) != VL_VK_OK) return rc;

    /* Reset temporal history only on initial upload or empty scene reset; keep TAA smooth during incremental LOD updates. */
    if (!m->has_scene || page_count == 0u || splat_count == 0u) {
        if (m->target_w > 0 && m->target_h > 0) {
            size_t hist_bytes = (size_t)((uint64_t)m->target_w * (uint64_t)m->target_h * 16ULL);
            if (m->hist_buf[0].mapped) memset(m->hist_buf[0].mapped, 0, hist_bytes);
            if (m->hist_buf[1].mapped) memset(m->hist_buf[1].mapped, 0, hist_bytes);
        }
        m->ping_pong = 0u;
    }
    m->page_count = page_count;
    m->splat_count = splat_count;
    m->hull_count = hull_count;
    m->chart_len = chart_len;
    m->has_scene = 1;
    return VL_VK_OK;
}

static void vl_mote_record_dispatches(VLMoteState* m, VkCommandBuffer cmd,
                                      uint32_t w, uint32_t h,
                                      uint32_t splat_count, uint32_t hull_count,
                                      uint32_t ds_idx) {
    VkDescriptorSet ds = m->ds[ds_idx];

    /* 1. Clear seen, hull_depth, and ties_stats[0..4] (2D dispatch scales past 4K/8K) */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->clear_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->layout, 0u, 1u, &ds, 0u, NULL);
    g_vk.vkCmdDispatch(cmd, (w + 7u) / 8u, (h + 7u) / 8u, 1u);
    vl_mote_cmd_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    /* 2. Solid hidden hull depth pre-pass */
    if (hull_count > 0u) {
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->hull_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->layout, 0u, 1u, &ds, 0u, NULL);
        g_vk.vkCmdDispatch(cmd, (hull_count + 63u) / 64u, 1u, 1u);
        vl_mote_cmd_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                            VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    }

    /* 3. Two-phase lock-free nearest32 splat rasterization (exact match to nearest64) */
    if (splat_count > 0u) {
        uint32_t pc0[2] = { 0u, VL_MOTE_MAX_TIES };
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->splat_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->layout, 0u, 1u, &ds, 0u, NULL);
        g_vk.vkCmdPushConstants(cmd, m->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, 8u, pc0);
        g_vk.vkCmdDispatch(cmd, (splat_count + 63u) / 64u, 1u, 1u);
        vl_mote_cmd_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                            VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

        uint32_t pc1[2] = { 1u, VL_MOTE_MAX_TIES };
        g_vk.vkCmdPushConstants(cmd, m->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, 8u, pc1);
        g_vk.vkCmdDispatch(cmd, (splat_count + 63u) / 64u, 1u, 1u);
        vl_mote_cmd_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                            VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    }

    /* 4. Gap closing + shading + TAA ping-pong + AgX tone map -> packed RGBA8 */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->shade_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m->layout, 0u, 1u, &ds, 0u, NULL);
    g_vk.vkCmdDispatch(cmd, (w + 7u) / 8u, (h + 7u) / 8u, 1u);
}

static int vl_mote_read_ubo_dims(const uint8_t* ubo, uint32_t ubo_len,
                                 uint32_t* out_w, uint32_t* out_h,
                                 uint32_t* out_splats, uint32_t* out_pages, uint32_t* out_hulls) {
    if (!ubo || ubo_len < VL_MOTE_UBO_SIZE) {
        vl_set_err("MoteFrameUniform must be at least 256 bytes");
        return VL_VK_ERR_INVALID_ARG;
    }
    float wf = 0.0f, hf = 0.0f;
    memcpy(&wf, ubo + 44u, 4u);
    memcpy(&hf, ubo + 60u, 4u);
    if (!(wf >= 1.0f && wf <= 8192.0f && hf >= 1.0f && hf <= 8192.0f)) {
        vl_set_err("invalid viewport dimensions in MoteFrameUniform");
        return VL_VK_ERR_INVALID_ARG;
    }
    *out_w = (uint32_t)wf;
    *out_h = (uint32_t)hf;
    memcpy(out_splats, ubo + 196u, 4u);
    memcpy(out_pages, ubo + 200u, 4u);
    memcpy(out_hulls, ubo + 204u, 4u);
    return VL_VK_OK;
}

int32_t vl_vk_render_mote_frame(uint64_t handle,
                                const uint8_t* ubo_256b, uint32_t ubo_len,
                                uint8_t* out_rgba, uint32_t out_rgba_len,
                                VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLMoteState* m = (VLMoteState*)c->mote;
    if (!m || !m->has_pipelines) {
        vl_set_err("mote compute pipelines not initialized");
        return VL_VK_ERR_PIPELINE;
    }
    uint32_t w = 0u, h = 0u, u_splats = 0u, u_pages = 0u, u_hulls = 0u;
    int rc = vl_mote_read_ubo_dims(ubo_256b, ubo_len, &w, &h, &u_splats, &u_pages, &u_hulls);
    if (rc != VL_VK_OK) return rc;
    uint64_t expected = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < expected) {
        vl_set_err("output RGBA buffer too small for mote frame");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint32_t splat_count = (u_splats < m->splat_count) ? u_splats : m->splat_count;
    uint32_t page_count  = (u_pages < m->page_count) ? u_pages : m->page_count;
    uint32_t hull_count  = (u_hulls < m->hull_count) ? u_hulls : m->hull_count;
    if (page_count == 0u) splat_count = 0u;

    if ((rc = vl_mote_ensure_scene_dummies(c, m)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_ensure_targets(c, m, w, h)) != VL_VK_OK) return rc;

    /* Upload uniform block (clamp counts in shader view to uploaded SSBO sizes) */
    memcpy(m->ubo_buf.mapped, ubo_256b, VL_MOTE_UBO_SIZE);
    memcpy((uint8_t*)m->ubo_buf.mapped + 196u, &splat_count, 4u);
    memcpy((uint8_t*)m->ubo_buf.mapped + 200u, &page_count, 4u);
    memcpy((uint8_t*)m->ubo_buf.mapped + 204u, &hull_count, 4u);

    vl_mote_update_desc_sets(c, m);

    uint64_t t0 = vl_now_us();
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("mote vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    vl_mote_record_dispatches(m, c->cmd_buf, w, h, splat_count, hull_count, m->ping_pong);

    vl_mote_cmd_barrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                        VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("mote vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("mote frame submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(out_rgba, m->out_rgba_buf.mapped, (size_t)expected);
    memcpy(m->last_stats, m->ties_buf.mapped, 16u);
    m->ping_pong ^= 1u;

    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 2u + (hull_count ? 1u : 0u) + (splat_count ? 2u : 0u);
        st.triangles = hull_count;
        st.vertices_3d = splat_count;
        st.vertices_2d = m->last_stats[0]; /* ties recorded */
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_get_mote_stats(uint64_t handle, uint32_t* out_stats4) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!out_stats4) return VL_VK_ERR_INVALID_ARG;
    VLMoteState* m = (VLMoteState*)c->mote;
    if (!m) {
        memset(out_stats4, 0, 16u);
        return VL_VK_OK;
    }
    memcpy(out_stats4, m->last_stats, 16u);
    return VL_VK_OK;
}

static int vl_mote_ensure_present_img(VLContext* c, VLMoteState* m, uint32_t w, uint32_t h, uint32_t sc_fmt) {
    int is_srgb = (sc_fmt == VK_FORMAT_R8G8B8A8_SRGB || sc_fmt == VK_FORMAT_B8G8R8A8_SRGB);
    uint32_t fmt = is_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    if (m->present_img && m->present_w == w && m->present_h == h && m->present_fmt == fmt) {
        return VL_VK_OK;
    }
    vl_mote_destroy_present_img(c->device, m);
    int rc = vl_r2_create_image(
        c, w, h, fmt, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        VK_IMAGE_ASPECT_COLOR_BIT,
        &m->present_img, &m->present_mem, &m->present_view
    );
    if (rc != VL_VK_OK) return rc;
    m->present_w = w;
    m->present_h = h;
    m->present_fmt = fmt;
    m->present_init = 0;
    return VL_VK_OK;
}

int32_t vl_vk_window_present_mote_frame(uint64_t handle, uint64_t win_handle,
                                        const uint8_t* ubo_256b, uint32_t ubo_len,
                                        VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    VLWindow* win = vl_get_win(win_handle);
    if (!c || !win) return VL_VK_ERR_INVALID_HANDLE;
    if (win->closed) return VL_VK_ERR_OUT_OF_DATE;
    VLMoteState* m = (VLMoteState*)c->mote;
    if (!m || !m->has_pipelines) {
        vl_set_err("mote compute pipelines not initialized");
        return VL_VK_ERR_PIPELINE;
    }
    if (!g_vk.vkCmdCopyBufferToImage || !g_vk.vkCmdBlitImage) {
        vl_set_err("vkCmdCopyBufferToImage/vkCmdBlitImage missing for mote present");
        return VL_VK_ERR_UNAVAILABLE;
    }
    if (!win->swapchain || win->sc_w != win->width || win->sc_h != win->height) {
        int rrc = vl_create_swapchain_resources(c, win);
        if (rrc != VL_VK_OK) return rrc;
    }

    uint32_t w = 0u, h = 0u, u_splats = 0u, u_pages = 0u, u_hulls = 0u;
    int rc = vl_mote_read_ubo_dims(ubo_256b, ubo_len, &w, &h, &u_splats, &u_pages, &u_hulls);
    if (rc != VL_VK_OK) return rc;
    uint32_t splat_count = (u_splats < m->splat_count) ? u_splats : m->splat_count;
    uint32_t page_count  = (u_pages < m->page_count) ? u_pages : m->page_count;
    uint32_t hull_count  = (u_hulls < m->hull_count) ? u_hulls : m->hull_count;
    if (page_count == 0u) splat_count = 0u;

    if ((rc = vl_mote_ensure_scene_dummies(c, m)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_ensure_targets(c, m, w, h)) != VL_VK_OK) return rc;
    if ((rc = vl_mote_ensure_present_img(c, m, w, h, win->sc_format)) != VL_VK_OK) return rc;

    uint64_t t0 = vl_now_us();
    if (g_vk.vkWaitForFences(c->device, 1u, &win->sc_fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("mote window vkWaitForFences failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    if (m->ties_buf.mapped) {
        memcpy(m->last_stats, m->ties_buf.mapped, 16u);
    }

    uint32_t img_idx = 0u;
    VkResult ar = win->vkAcquireNextImageKHR(c->device, win->swapchain, 5000000000ULL,
                                             win->sem_acquire, VK_NULL_HANDLE, &img_idx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) {
        int rrc = vl_create_swapchain_resources(c, win);
        return rrc == VL_VK_OK ? VL_VK_ERR_OUT_OF_DATE : rrc;
    }
    if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) {
        vl_set_err("mote vkAcquireNextImageKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }
    if (img_idx >= win->sc_img_count) return VL_VK_ERR_SWAPCHAIN;

    memcpy(m->ubo_buf.mapped, ubo_256b, VL_MOTE_UBO_SIZE);
    memcpy((uint8_t*)m->ubo_buf.mapped + 196u, &splat_count, 4u);
    memcpy((uint8_t*)m->ubo_buf.mapped + 200u, &page_count, 4u);
    memcpy((uint8_t*)m->ubo_buf.mapped + 204u, &hull_count, 4u);
    vl_mote_update_desc_sets(c, m);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(win->sc_cmd, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    vl_mote_record_dispatches(m, win->sc_cmd, w, h, splat_count, hull_count, m->ping_pong);

    /* Transition staging image -> TRANSFER_DST, copy out_rgba_buf -> staging image */
    VkImageMemoryBarrier ib[2];
    memset(ib, 0, sizeof(ib));
    ib[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib[0].srcAccessMask = m->present_init ? VK_ACCESS_TRANSFER_READ_BIT : 0u;
    ib[0].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ib[0].oldLayout = m->present_init ? VK_IMAGE_LAYOUT_TRANSFER_SRC : VK_IMAGE_LAYOUT_UNDEFINED;
    ib[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    ib[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].image = m->present_img;
    ib[0].subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ib[0].subresourceRange.levelCount = 1u;
    ib[0].subresourceRange.layerCount = 1u;

    ib[1].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib[1].srcAccessMask = 0u;
    ib[1].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ib[1].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ib[1].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    ib[1].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[1].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[1].image = win->sc_imgs[img_idx];
    ib[1].subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ib[1].subresourceRange.levelCount = 1u;
    ib[1].subresourceRange.layerCount = 1u;

    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT,
                              0u, 1u, &mb, 0u, NULL, 2u, ib);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = w;
    bic.imageExtent.height = h;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyBufferToImage(win->sc_cmd, m->out_rgba_buf.buf, m->present_img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    /* Transition staging image -> TRANSFER_SRC and blit (with RGBA->BGRA swizzle & scale) to swapchain */
    VkImageMemoryBarrier sb = {0};
    sb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    sb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    sb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    sb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    sb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    sb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.image = m->present_img;
    sb.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    sb.subresourceRange.levelCount = 1u;
    sb.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &sb);

    VkImageBlit blit = {0};
    blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.srcSubresource.layerCount = 1u;
    blit.srcOffsets[1].x = (int32_t)w;
    blit.srcOffsets[1].y = (int32_t)h;
    blit.srcOffsets[1].z = 1;
    blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.dstSubresource.layerCount = 1u;
    blit.dstOffsets[1].x = (int32_t)win->sc_w;
    blit.dstOffsets[1].y = (int32_t)win->sc_h;
    blit.dstOffsets[1].z = 1;
    g_vk.vkCmdBlitImage(win->sc_cmd,
                        m->present_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                        win->sc_imgs[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST,
                        1u, &blit, VK_FILTER_LINEAR);

    VkImageMemoryBarrier pb = {0};
    pb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    pb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    pb.dstAccessMask = 0u;
    pb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    pb.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    pb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    pb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    pb.image = win->sc_imgs[img_idx];
    pb.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    pb.subresourceRange.levelCount = 1u;
    pb.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &pb);

    if (g_vk.vkEndCommandBuffer(win->sc_cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    m->present_init = 1;

    g_vk.vkResetFences(c->device, 1u, &win->sc_fence);
    VkFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = 1u;
    si.pWaitSemaphores = &win->sem_acquire;
    si.pWaitDstStageMask = &wait_stage;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &win->sc_cmd;
    si.signalSemaphoreCount = 1u;
    si.pSignalSemaphores = &win->sem_present;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, win->sc_fence) != VK_SUCCESS) {
        vl_set_err("mote window vkQueueSubmit failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkPresentInfoKHR pi = {0};
    pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    pi.waitSemaphoreCount = 1u;
    pi.pWaitSemaphores = &win->sem_present;
    pi.swapchainCount = 1u;
    pi.pSwapchains = &win->swapchain;
    pi.pImageIndices = &img_idx;
    VkResult pr = win->vkQueuePresentKHR(c->queue, &pi);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
        int rrc = vl_create_swapchain_resources(c, win);
        if (rrc != VL_VK_OK) return rrc;
    } else if (pr != VK_SUCCESS) {
        vl_set_err("mote vkQueuePresentKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    m->ping_pong ^= 1u;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 2u + (hull_count ? 1u : 0u) + (splat_count ? 2u : 0u);
        st.triangles = hull_count;
        st.vertices_3d = splat_count;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}
