/*
 * vl_vulkan_rt_pathtracer.inc - Real-time textured, alpha-cutout multi-bounce hardware path tracing
 *                               (VK_KHR_ray_query) + motion-vector SVGF spatiotemporal denoiser
 *                               + zero-readback direct swapchain presentation.
 *
 * Included by vl_vulkan.c after vl_vulkan_rt.inc. Reuses `rt->tlas` directly.
 */

#define VL_RTPT_MAX_ATROUS         5u
#define VL_RTPT_UBO_SIZE           224u
#define VL_RTPT_LEGACY_UBO_SIZE    144u
#define VL_RTPT_SVGF_UBO_SIZE      48u
#define VL_RTPT_VIEW_TYPE_2D_ARRAY 5u
#define VL_RTPT_FMT_RGBA8_SRGB     43u
#define VL_RTPT_FMT_RGBA8_UNORM    37u

typedef struct {
    VkDescriptorPool      desc_pool;

    /* Path tracer compute pipeline (10 bindings) */
    VkShaderModule        pt_mod;
    VkDescriptorSetLayout pt_dsl;
    VkDescriptorSet       pt_ds;
    VkPipelineLayout      pt_layout;
    VkPipeline            pt_pipe;

    /* SVGF temporal accumulation pipeline (8 bindings) */
    VkShaderModule        temp_mod;
    VkDescriptorSetLayout temp_dsl;
    VkDescriptorSet       temp_ds;
    VkPipelineLayout      temp_layout;
    VkPipeline            temp_pipe;

    /* SVGF A-Trous edge-stopping wavelet pipeline (6 bindings) */
    VkShaderModule        atrous_mod;
    VkDescriptorSetLayout atrous_dsl;
    VkDescriptorSet       atrous_ds[VL_RTPT_MAX_ATROUS];
    VkPipelineLayout      atrous_layout;
    VkPipeline            atrous_pipe;

    /* ACES / AgX tonemap pipeline (3 bindings) */
    VkShaderModule        tm_mod;
    VkDescriptorSetLayout tm_dsl;
    VkDescriptorSet       tm_ds;
    VkPipelineLayout      tm_layout;
    VkPipeline            tm_pipe;

    /* Texture2DArray (albedo RGB sRGB + linear alpha for cutout) */
    VkImage               tex_img;
    VkDeviceMemory        tex_mem;
    VkImageView           tex_view;
    VkSampler             tex_sampler;
    uint32_t              tex_w;
    uint32_t              tex_h;
    uint32_t              tex_layers;

    /* Direct swapchain staging image (zero CPU readback) */
    VkImage               present_img;
    VkDeviceMemory        present_mem;
    uint32_t              present_w;
    uint32_t              present_h;
    int                   present_init;

    /* Persistent buffers */
    VLBuffer              pt_ubo_buf;
    VLBuffer              svgf_temp_ubo_buf;
    VLBuffer              svgf_atrous_ubo_buf[VL_RTPT_MAX_ATROUS];
    VLBuffer              svgf_tm_ubo_buf;
    VLBuffer              tri_nrm_buf;
    VLBuffer              tri_uv_buf;
    VLBuffer              mat_buf;
    VLBuffer              raw_rad_buf;
    VLBuffer              gbuf_nd_buf[2];
    VLBuffer              gbuf_alb_buf;
    VLBuffer              mv_buf;
    VLBuffer              accum_buf[2];
    VLBuffer              var_buf;
    VLBuffer              atrous_buf[2];
    VLBuffer              out_rgba_buf;

    /* Auto-tracked previous camera matrix for legacy callers / has_prev == 0 */
    float                 prev_vp[16];
    float                 prev_cam_pos[3];
    int                   has_prev_cam;

    uint32_t              buf_w;
    uint32_t              buf_h;
    uint32_t              ping;
    int                   has_history;
    int                   initialized;
} VLRtPtState;

static VLRtPtState* vl_rtpt_state(VLContext* c) {
    if (!c->rt_pathtracer) {
        c->rt_pathtracer = calloc(1, sizeof(VLRtPtState));
    }
    return (VLRtPtState*)c->rt_pathtracer;
}

static void vl_rtpt_destroy_textures(VLContext* c, VLRtPtState* st) {
    if (st->tex_view) { g_vk.vkDestroyImageView(c->device, st->tex_view, NULL); st->tex_view = VK_NULL_HANDLE; }
    if (st->tex_img)  { g_vk.vkDestroyImage(c->device, st->tex_img, NULL); st->tex_img = VK_NULL_HANDLE; }
    if (st->tex_mem)  { g_vk.vkFreeMemory(c->device, st->tex_mem, NULL); st->tex_mem = VK_NULL_HANDLE; }
    st->tex_w = 0u;
    st->tex_h = 0u;
    st->tex_layers = 0u;
}

static void vl_rtpt_destroy_present_img(VLContext* c, VLRtPtState* st) {
    if (st->present_img) { g_vk.vkDestroyImage(c->device, st->present_img, NULL); st->present_img = VK_NULL_HANDLE; }
    if (st->present_mem) { g_vk.vkFreeMemory(c->device, st->present_mem, NULL); st->present_mem = VK_NULL_HANDLE; }
    st->present_w = 0u;
    st->present_h = 0u;
    st->present_init = 0;
}

static void vl_cleanup_rt_pathtracer_slot(VLContext* c) {
    VLRtPtState* st = (VLRtPtState*)c->rt_pathtracer;
    if (!st) return;

    vl_rtpt_destroy_textures(c, st);
    if (st->tex_sampler) { g_vk.vkDestroySampler(c->device, st->tex_sampler, NULL); st->tex_sampler = VK_NULL_HANDLE; }
    vl_rtpt_destroy_present_img(c, st);

    vl_destroy_buffer(c->device, &st->pt_ubo_buf);
    vl_destroy_buffer(c->device, &st->svgf_temp_ubo_buf);
    vl_destroy_buffer(c->device, &st->svgf_tm_ubo_buf);
    for (uint32_t i = 0u; i < VL_RTPT_MAX_ATROUS; i++) {
        vl_destroy_buffer(c->device, &st->svgf_atrous_ubo_buf[i]);
    }
    vl_destroy_buffer(c->device, &st->tri_nrm_buf);
    vl_destroy_buffer(c->device, &st->tri_uv_buf);
    vl_destroy_buffer(c->device, &st->mat_buf);
    vl_destroy_buffer(c->device, &st->raw_rad_buf);
    vl_destroy_buffer(c->device, &st->gbuf_nd_buf[0]);
    vl_destroy_buffer(c->device, &st->gbuf_nd_buf[1]);
    vl_destroy_buffer(c->device, &st->gbuf_alb_buf);
    vl_destroy_buffer(c->device, &st->mv_buf);
    vl_destroy_buffer(c->device, &st->accum_buf[0]);
    vl_destroy_buffer(c->device, &st->accum_buf[1]);
    vl_destroy_buffer(c->device, &st->var_buf);
    vl_destroy_buffer(c->device, &st->atrous_buf[0]);
    vl_destroy_buffer(c->device, &st->atrous_buf[1]);
    vl_destroy_buffer(c->device, &st->out_rgba_buf);

    if (st->pt_pipe)       g_vk.vkDestroyPipeline(c->device, st->pt_pipe, NULL);
    if (st->pt_mod)        g_vk.vkDestroyShaderModule(c->device, st->pt_mod, NULL);
    if (st->pt_layout)     g_vk.vkDestroyPipelineLayout(c->device, st->pt_layout, NULL);
    if (st->pt_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->pt_dsl, NULL);

    if (st->temp_pipe)     g_vk.vkDestroyPipeline(c->device, st->temp_pipe, NULL);
    if (st->temp_mod)      g_vk.vkDestroyShaderModule(c->device, st->temp_mod, NULL);
    if (st->temp_layout)   g_vk.vkDestroyPipelineLayout(c->device, st->temp_layout, NULL);
    if (st->temp_dsl)      g_vk.vkDestroyDescriptorSetLayout(c->device, st->temp_dsl, NULL);

    if (st->atrous_pipe)   g_vk.vkDestroyPipeline(c->device, st->atrous_pipe, NULL);
    if (st->atrous_mod)    g_vk.vkDestroyShaderModule(c->device, st->atrous_mod, NULL);
    if (st->atrous_layout) g_vk.vkDestroyPipelineLayout(c->device, st->atrous_layout, NULL);
    if (st->atrous_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, st->atrous_dsl, NULL);

    if (st->tm_pipe)       g_vk.vkDestroyPipeline(c->device, st->tm_pipe, NULL);
    if (st->tm_mod)        g_vk.vkDestroyShaderModule(c->device, st->tm_mod, NULL);
    if (st->tm_layout)     g_vk.vkDestroyPipelineLayout(c->device, st->tm_layout, NULL);
    if (st->tm_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->tm_dsl, NULL);

    if (st->desc_pool)     g_vk.vkDestroyDescriptorPool(c->device, st->desc_pool, NULL);

    free(st);
    c->rt_pathtracer = NULL;
}

static int vl_rtpt_ensure_pool(VLContext* c, VLRtPtState* st) {
    if (st->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[4] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 16u },
        { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 4u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 64u },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 16u;
    dpci.poolSizeCount = 4u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &st->desc_pool) != VK_SUCCESS) {
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    return VL_VK_OK;
}

static int vl_rtpt_ensure_sampler(VLContext* c, VLRtPtState* st) {
    if (st->tex_sampler) return VL_VK_OK;
    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
    sci.maxLod = 0.0f;
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &st->tex_sampler) != VK_SUCCESS) {
        vl_set_err("rt_pt vkCreateSampler failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_rtpt_upload_tex_array_internal(VLContext* c, VLRtPtState* st,
                                             const uint8_t* rgba8, uint32_t rgba_len,
                                             uint32_t layers, uint32_t w, uint32_t h) {
    if (!rgba8 || layers == 0u || w == 0u || h == 0u) return VL_VK_ERR_INVALID_ARG;
    uint64_t layer_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    uint64_t total_bytes = layer_bytes * (uint64_t)layers;
    if (total_bytes > (uint64_t)rgba_len || total_bytes > (uint64_t)INT32_MAX) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!g_vk.vkCmdCopyBufferToImage) {
        vl_set_err("vkCmdCopyBufferToImage missing for rt_pt texture upload");
        return VL_VK_ERR_UNAVAILABLE;
    }
    int rc = vl_rtpt_ensure_sampler(c, st);
    if (rc != VL_VK_OK) return rc;

    g_vk.vkDeviceWaitIdle(c->device);
    vl_rtpt_destroy_textures(c, st);

    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VL_RTPT_FMT_RGBA8_SRGB;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1u;
    ici.mipLevels = 1u;
    ici.arrayLayers = layers;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &st->tex_img) != VK_SUCCESS) {
        vl_set_err("rt_pt texture array vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, st->tex_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) {
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &st->tex_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, st->tex_img, st->tex_mem, 0) != VK_SUCCESS) {
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = st->tex_img;
    ivci.viewType = VL_RTPT_VIEW_TYPE_2D_ARRAY;
    ivci.format = VL_RTPT_FMT_RGBA8_SRGB;
    ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = layers;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &st->tex_view) != VK_SUCCESS) {
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_INTERNAL;
    }

    VLBuffer staging = {0};
    rc = vl_ensure_buffer(c, &staging, (VkDeviceSize)total_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (rc != VL_VK_OK) {
        vl_rtpt_destroy_textures(c, st);
        return rc;
    }
    memcpy(staging.mapped, rgba8, (size_t)total_bytes);

    VkBufferImageCopy* copies = (VkBufferImageCopy*)calloc(layers, sizeof(VkBufferImageCopy));
    if (!copies) {
        vl_destroy_buffer(c->device, &staging);
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    for (uint32_t l = 0u; l < layers; l++) {
        copies[l].bufferOffset = (VkDeviceSize)(layer_bytes * (uint64_t)l);
        copies[l].imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        copies[l].imageSubresource.baseArrayLayer = l;
        copies[l].imageSubresource.layerCount = 1u;
        copies[l].imageExtent.width = w;
        copies[l].imageExtent.height = h;
        copies[l].imageExtent.depth = 1u;
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        free(copies);
        vl_destroy_buffer(c->device, &staging);
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_INTERNAL;
    }

    VkImageMemoryBarrier b0 = {0};
    b0.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b0.srcAccessMask = 0u;
    b0.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b0.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b0.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b0.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.image = st->tex_img;
    b0.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = 1u;
    b0.subresourceRange.layerCount = layers;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &b0);

    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, staging.buf, st->tex_img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, layers, copies);

    VkImageMemoryBarrier b1 = {0};
    b1.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b1.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    b1.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b1.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    b1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.image = st->tex_img;
    b1.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b1.subresourceRange.levelCount = 1u;
    b1.subresourceRange.layerCount = layers;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &b1);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        free(copies);
        vl_destroy_buffer(c->device, &staging);
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    int sub_ok = (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) == VK_SUCCESS &&
                  g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) == VK_SUCCESS);
    free(copies);
    vl_destroy_buffer(c->device, &staging);
    if (!sub_ok) {
        vl_rtpt_destroy_textures(c, st);
        return VL_VK_ERR_DEVICE_LOST;
    }

    st->tex_w = w;
    st->tex_h = h;
    st->tex_layers = layers;
    return VL_VK_OK;
}

static int vl_rtpt_ensure_present_img(VLContext* c, VLRtPtState* st, uint32_t w, uint32_t h) {
    if (st->present_img && st->present_w == w && st->present_h == h) return VL_VK_OK;
    vl_rtpt_destroy_present_img(c, st);
    VkImageView dummy = VK_NULL_HANDLE;
    int rc = vl_create_image_2d(c, w, h, VL_RTPT_FMT_RGBA8_UNORM,
                                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT,
                                &st->present_img, &st->present_mem, &dummy);
    if (dummy) g_vk.vkDestroyImageView(c->device, dummy, NULL);
    if (rc != VL_VK_OK) return rc;
    st->present_w = w;
    st->present_h = h;
    st->present_init = 0;
    return VL_VK_OK;
}

static int vl_rtpt_create_pipe(VLContext* c, VLRtPtState* st,
                               const uint8_t* spv, uint32_t spv_len,
                               const VkDescriptorSetLayoutBinding* binds, uint32_t nbinds,
                               VkShaderModule* out_mod, VkDescriptorSetLayout* out_dsl,
                               VkDescriptorSet* out_sets, uint32_t nsets,
                               VkPipelineLayout* out_layout, VkPipeline* out_pipe) {
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;

    if (!*out_dsl) {
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = nbinds;
        dslci.pBindings = binds;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, out_dsl) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        for (uint32_t i = 0u; i < nsets; i++) {
            VkDescriptorSetAllocateInfo dsai = {0};
            dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            dsai.descriptorPool = st->desc_pool;
            dsai.descriptorSetCount = 1u;
            dsai.pSetLayouts = out_dsl;
            if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &out_sets[i]) != VK_SUCCESS) {
                g_vk.vkDestroyShaderModule(c->device, nm, NULL);
                return VL_VK_ERR_OUT_OF_MEMORY;
            }
        }
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1u;
        plci.pSetLayouts = out_dsl;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, out_layout) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_PIPELINE;
        }
    }

    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = nm;
    cpci.stage.pName = "main";
    cpci.layout = *out_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    if (*out_pipe) g_vk.vkDestroyPipeline(c->device, *out_pipe, NULL);
    if (*out_mod)  g_vk.vkDestroyShaderModule(c->device, *out_mod, NULL);
    *out_mod = nm;
    *out_pipe = np;
    return VL_VK_OK;
}

static void vl_rtpt_compute_barrier(VkCommandBuffer cmd, VkFlags dst_stage, VkFlags dst_access) {
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = dst_access;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, dst_stage, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
}

static void vl_rtpt_compute_vp(const float* u1_pos_th, const float* u2_fwd_asp,
                               const float* u3_right, const float* u4_up,
                               float out_vp[16], float out_pos[3]) {
    float px = u1_pos_th[0], py = u1_pos_th[1], pz = u1_pos_th[2];
    float th = u1_pos_th[3] > 0.05f ? u1_pos_th[3] : 0.05f;
    float fx = u2_fwd_asp[0], fy = u2_fwd_asp[1], fz = u2_fwd_asp[2];
    float asp = u2_fwd_asp[3] > 0.05f ? u2_fwd_asp[3] : 0.05f;
    float rx = u3_right[0], ry = u3_right[1], rz = u3_right[2];
    float ux = u4_up[0], uy = u4_up[1], uz = u4_up[2];
    float fl = sqrtf(fx * fx + fy * fy + fz * fz);
    if (fl > 1e-6f) { fx /= fl; fy /= fl; fz /= fl; }
    float rl = sqrtf(rx * rx + ry * ry + rz * rz);
    if (rl > 1e-6f) { rx /= rl; ry /= rl; rz /= rl; }
    float ul = sqrtf(ux * ux + uy * uy + uz * uz);
    if (ul > 1e-6f) { ux /= ul; uy /= ul; uz /= ul; }
    float sx = 1.0f / (asp * th);
    float sy = 1.0f / th;
    rx *= sx; ry *= sx; rz *= sx;
    ux *= sy; uy *= sy; uz *= sy;
    float tx = -(px * rx + py * ry + pz * rz);
    float ty = -(px * ux + py * uy + pz * uz);
    float tz = -(px * fx + py * fy + pz * fz);
    out_vp[0]  = rx; out_vp[1]  = ux; out_vp[2]  = fx; out_vp[3]  = fx;
    out_vp[4]  = ry; out_vp[5]  = uy; out_vp[6]  = fy; out_vp[7]  = fy;
    out_vp[8]  = rz; out_vp[9]  = uz; out_vp[10] = fz; out_vp[11] = fz;
    out_vp[12] = tx; out_vp[13] = ty; out_vp[14] = tz; out_vp[15] = tz;
    out_pos[0] = px; out_pos[1] = py; out_pos[2] = pz;
}

int32_t vl_vk_rt_pt_init(uint64_t handle,
                         const uint8_t* pt_spv, uint32_t pt_len,
                         const uint8_t* temp_spv, uint32_t temp_len,
                         const uint8_t* atrous_spv, uint32_t atrous_len,
                         const uint8_t* tm_spv, uint32_t tm_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    if (!pt_spv || pt_len == 0u || !temp_spv || temp_len == 0u ||
        !atrous_spv || atrous_len == 0u || !tm_spv || tm_len == 0u) {
        return VL_VK_ERR_INVALID_ARG;
    }

    VLRtPtState* st = vl_rtpt_state(c);
    if (!st) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_rtpt_ensure_pool(c, st);
    if (rc != VL_VK_OK) return rc;

    if (!st->tex_view) {
        static const uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
        if ((rc = vl_rtpt_upload_tex_array_internal(c, st, white_px, 4u, 1u, 1u, 1u)) != VL_VK_OK) {
            return rc;
        }
    }

    VkDescriptorSetLayoutBinding temp_binds[8] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 7u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, temp_spv, temp_len, temp_binds, 8u,
            &st->temp_mod, &st->temp_dsl, &st->temp_ds, 1u, &st->temp_layout, &st->temp_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding atrous_binds[6] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, atrous_spv, atrous_len, atrous_binds, 6u,
            &st->atrous_mod, &st->atrous_dsl, st->atrous_ds, VL_RTPT_MAX_ATROUS, &st->atrous_layout, &st->atrous_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding tm_binds[3] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, tm_spv, tm_len, tm_binds, 3u,
            &st->tm_mod, &st->tm_dsl, &st->tm_ds, 1u, &st->tm_layout, &st->tm_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding pt_binds[10] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 7u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 8u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 9u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, pt_spv, pt_len, pt_binds, 10u,
            &st->pt_mod, &st->pt_dsl, &st->pt_ds, 1u, &st->pt_layout, &st->pt_pipe)) != VL_VK_OK) {
        return rc;
    }

    st->has_history = 0;
    st->has_prev_cam = 0;
    st->initialized = 1;
    return VL_VK_OK;
}

int32_t vl_vk_rt_pt_upload_textures(uint64_t handle,
                                    const uint8_t* rgba8_layers, uint32_t rgba_len,
                                    uint32_t layer_count, uint32_t tex_w, uint32_t tex_h) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRtPtState* st = vl_rtpt_state(c);
    if (!st) return VL_VK_ERR_OUT_OF_MEMORY;
    return vl_rtpt_upload_tex_array_internal(c, st, rgba8_layers, rgba_len, layer_count, tex_w, tex_h);
}

static int vl_rtpt_prepare_and_record(VLContext* c, VLRTState* rt, VLRtPtState* st,
                                      VkCommandBuffer cmd,
                                      const uint8_t* pt_ubo, uint32_t pt_ubo_len,
                                      const uint8_t* svgf_ubo, uint32_t svgf_ubo_len,
                                      const float* tri_nrm_v4, uint32_t tri_count,
                                      const float* tri_uv_v4, uint32_t tri_uv_tri_count,
                                      const float* mat_v4, uint32_t mat_vec4_count,
                                      uint32_t width, uint32_t height,
                                      uint32_t atrous_iters,
                                      uint32_t* out_final_atrous_idx,
                                      float out_cur_vp[16], float out_cur_pos[3]) {
    uint64_t px_count = (uint64_t)width * (uint64_t)height;
    VkDeviceSize pbytes = (VkDeviceSize)(px_count * 16ULL);
    VkDeviceSize rbytes = (VkDeviceSize)(px_count * 4ULL);
    VkDeviceSize tbytes = (VkDeviceSize)tri_count * 16ULL;
    VkDeviceSize uvbytes = (VkDeviceSize)tri_count * 32ULL;
    VkDeviceSize mbytes = (VkDeviceSize)mat_vec4_count * 16ULL;
    int rc;

    if (st->buf_w != width || st->buf_h != height) {
        st->buf_w = width;
        st->buf_h = height;
        st->has_history = 0;
        st->has_prev_cam = 0;
        st->ping = 0u;
    }

    if ((rc = vl_ensure_buffer(c, &st->pt_ubo_buf, VL_RTPT_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->svgf_temp_ubo_buf, VL_RTPT_SVGF_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->svgf_tm_ubo_buf, VL_RTPT_SVGF_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    for (uint32_t i = 0u; i < atrous_iters; i++) {
        if ((rc = vl_ensure_buffer(c, &st->svgf_atrous_ubo_buf[i], VL_RTPT_SVGF_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    }
    if ((rc = vl_ensure_buffer(c, &st->tri_nrm_buf, tbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->tri_uv_buf, uvbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->mat_buf, mbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->raw_rad_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_nd_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_nd_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_alb_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->mv_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->accum_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->accum_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->var_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->atrous_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->atrous_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->out_rgba_buf, rbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) != VL_VK_OK) return rc;

    uint32_t cur_i = st->ping & 1u;
    uint32_t prv_i = cur_i ^ 1u;
    if (!st->has_history) {
        memset(st->accum_buf[prv_i].mapped, 0, (size_t)pbytes);
        memset(st->gbuf_nd_buf[prv_i].mapped, 0, (size_t)pbytes);
        memset(st->mv_buf.mapped, 0, (size_t)pbytes);
    }

    /* Assemble 224-byte PtConfig UBO; auto-populate prev_view_proj if legacy/has_prev == 0 */
    uint8_t full_pt_ubo[VL_RTPT_UBO_SIZE];
    memset(full_pt_ubo, 0, sizeof(full_pt_ubo));
    if (pt_ubo_len >= VL_RTPT_UBO_SIZE) {
        memcpy(full_pt_ubo, pt_ubo, VL_RTPT_UBO_SIZE);
    } else {
        memcpy(full_pt_ubo, pt_ubo, VL_RTPT_LEGACY_UBO_SIZE);
    }
    float u1[4], u2[4], u3[4], u4[4];
    memcpy(u1, full_pt_ubo + 16u, 16u);
    memcpy(u2, full_pt_ubo + 32u, 16u);
    memcpy(u3, full_pt_ubo + 48u, 16u);
    memcpy(u4, full_pt_ubo + 64u, 16u);
    vl_rtpt_compute_vp(u1, u2, u3, u4, out_cur_vp, out_cur_pos);

    float caller_has_prev = 0.0f;
    memcpy(&caller_has_prev, full_pt_ubo + 220u, 4u);
    if (caller_has_prev <= 0.5f) {
        if (st->has_prev_cam) {
            float flag_one = 1.0f;
            memcpy(full_pt_ubo + 144u, st->prev_vp, 64u);
            memcpy(full_pt_ubo + 208u, st->prev_cam_pos, 12u);
            memcpy(full_pt_ubo + 220u, &flag_one, 4u);
        } else {
            float flag_zero = 0.0f;
            memcpy(full_pt_ubo + 144u, out_cur_vp, 64u);
            memcpy(full_pt_ubo + 208u, out_cur_pos, 12u);
            memcpy(full_pt_ubo + 220u, &flag_zero, 4u);
        }
    }
    memcpy(st->pt_ubo_buf.mapped, full_pt_ubo, VL_RTPT_UBO_SIZE);

    uint8_t temp_ubo[VL_RTPT_SVGF_UBO_SIZE];
    memcpy(temp_ubo, svgf_ubo, VL_RTPT_SVGF_UBO_SIZE);
    if (!st->has_history) {
        uint32_t rst = 1u;
        memcpy(temp_ubo + 12u, &rst, 4u);
    }
    memcpy(st->svgf_temp_ubo_buf.mapped, temp_ubo, VL_RTPT_SVGF_UBO_SIZE);
    memcpy(st->svgf_tm_ubo_buf.mapped, svgf_ubo, VL_RTPT_SVGF_UBO_SIZE);
    for (uint32_t i = 0u; i < atrous_iters; i++) {
        uint8_t au[VL_RTPT_SVGF_UBO_SIZE];
        memcpy(au, svgf_ubo, VL_RTPT_SVGF_UBO_SIZE);
        uint32_t sw = 1u << i;
        memcpy(au + 8u, &sw, 4u);
        memcpy(st->svgf_atrous_ubo_buf[i].mapped, au, VL_RTPT_SVGF_UBO_SIZE);
    }

    memcpy(st->tri_nrm_buf.mapped, tri_nrm_v4, (size_t)tbytes);
    if (tri_uv_v4 && tri_uv_tri_count > 0u) {
        uint32_t copy_tris = (tri_uv_tri_count < tri_count) ? tri_uv_tri_count : tri_count;
        memcpy(st->tri_uv_buf.mapped, tri_uv_v4, (size_t)copy_tris * 32u);
        if (copy_tris < tri_count) {
            float* dst_uv = (float*)st->tri_uv_buf.mapped;
            for (uint32_t t = copy_tris; t < tri_count; t++) {
                float* p = dst_uv + (size_t)t * 8u;
                p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = 0.0f;
                p[6] = -1.0f;
                p[7] = 0.0f;
            }
        }
    } else {
        float* dst_uv = (float*)st->tri_uv_buf.mapped;
        for (uint32_t t = 0u; t < tri_count; t++) {
            float* p = dst_uv + (size_t)t * 8u;
            p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = 0.0f;
            p[6] = -1.0f;
            p[7] = 0.0f;
        }
    }
    memcpy(st->mat_buf.mapped, mat_v4, (size_t)mbytes);

    /* Update descriptor sets */
    VL_VkWriteDescriptorSetASKHR asw = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, NULL, 1u, &rt->tlas };
    VkDescriptorBufferInfo bi_pt_ubo  = { st->pt_ubo_buf.buf, 0, VL_RTPT_UBO_SIZE };
    VkDescriptorBufferInfo bi_tri     = { st->tri_nrm_buf.buf, 0, tbytes };
    VkDescriptorBufferInfo bi_mat     = { st->mat_buf.buf, 0, mbytes };
    VkDescriptorBufferInfo bi_raw     = { st->raw_rad_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_nd_cur  = { st->gbuf_nd_buf[cur_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_nd_prv  = { st->gbuf_nd_buf[prv_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_alb     = { st->gbuf_alb_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_uv      = { st->tri_uv_buf.buf, 0, uvbytes };
    VkDescriptorImageInfo  ii_tex     = { st->tex_sampler, st->tex_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorBufferInfo bi_mv      = { st->mv_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_acc_prv = { st->accum_buf[prv_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_acc_cur = { st->accum_buf[cur_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_var     = { st->var_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_tu      = { st->svgf_temp_ubo_buf.buf, 0, VL_RTPT_SVGF_UBO_SIZE };
    VkDescriptorBufferInfo bi_tmu     = { st->svgf_tm_ubo_buf.buf, 0, VL_RTPT_SVGF_UBO_SIZE };
    VkDescriptorBufferInfo bi_rgba    = { st->out_rgba_buf.buf, 0, rbytes };

    VkWriteDescriptorSet pt_ws[10];
    memset(pt_ws, 0, sizeof(pt_ws));
    for (uint32_t i = 0u; i < 10u; i++) {
        pt_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        pt_ws[i].dstSet = st->pt_ds;
        pt_ws[i].dstBinding = i;
        pt_ws[i].descriptorCount = 1u;
    }
    pt_ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pt_ws[0].pBufferInfo = &bi_pt_ubo;
    pt_ws[1].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; pt_ws[1].pNext = &asw;
    pt_ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[2].pBufferInfo = &bi_tri;
    pt_ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[3].pBufferInfo = &bi_mat;
    pt_ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[4].pBufferInfo = &bi_raw;
    pt_ws[5].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[5].pBufferInfo = &bi_nd_cur;
    pt_ws[6].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[6].pBufferInfo = &bi_alb;
    pt_ws[7].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[7].pBufferInfo = &bi_uv;
    pt_ws[8].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pt_ws[8].pImageInfo = &ii_tex;
    pt_ws[9].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[9].pBufferInfo = &bi_mv;
    g_vk.vkUpdateDescriptorSets(c->device, 10u, pt_ws, 0u, NULL);

    VkWriteDescriptorSet tp_ws[8];
    memset(tp_ws, 0, sizeof(tp_ws));
    for (uint32_t i = 0u; i < 8u; i++) {
        tp_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        tp_ws[i].dstSet = st->temp_ds;
        tp_ws[i].dstBinding = i;
        tp_ws[i].descriptorCount = 1u;
        tp_ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    tp_ws[0].pBufferInfo = &bi_tu;
    tp_ws[1].pBufferInfo = &bi_raw;
    tp_ws[2].pBufferInfo = &bi_nd_cur;
    tp_ws[3].pBufferInfo = &bi_acc_prv;
    tp_ws[4].pBufferInfo = &bi_nd_prv;
    tp_ws[5].pBufferInfo = &bi_acc_cur;
    tp_ws[6].pBufferInfo = &bi_var;
    tp_ws[7].pBufferInfo = &bi_mv;
    g_vk.vkUpdateDescriptorSets(c->device, 8u, tp_ws, 0u, NULL);

    VkDescriptorBufferInfo bi_au[VL_RTPT_MAX_ATROUS];
    VkDescriptorBufferInfo bi_ain[VL_RTPT_MAX_ATROUS];
    VkDescriptorBufferInfo bi_aout[VL_RTPT_MAX_ATROUS];
    for (uint32_t p = 0u; p < atrous_iters; p++) {
        bi_au[p].buffer = st->svgf_atrous_ubo_buf[p].buf; bi_au[p].offset = 0; bi_au[p].range = VL_RTPT_SVGF_UBO_SIZE;
        bi_ain[p].buffer = (p == 0u) ? st->accum_buf[cur_i].buf : st->atrous_buf[(p - 1u) & 1u].buf;
        bi_ain[p].offset = 0; bi_ain[p].range = pbytes;
        bi_aout[p].buffer = st->atrous_buf[p & 1u].buf;
        bi_aout[p].offset = 0; bi_aout[p].range = pbytes;

        VkWriteDescriptorSet aw[6];
        memset(aw, 0, sizeof(aw));
        for (uint32_t i = 0u; i < 6u; i++) {
            aw[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            aw[i].dstSet = st->atrous_ds[p];
            aw[i].dstBinding = i;
            aw[i].descriptorCount = 1u;
            aw[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        }
        aw[0].pBufferInfo = &bi_au[p];
        aw[1].pBufferInfo = &bi_ain[p];
        aw[2].pBufferInfo = &bi_nd_cur;
        aw[3].pBufferInfo = &bi_alb;
        aw[4].pBufferInfo = &bi_var;
        aw[5].pBufferInfo = &bi_aout[p];
        g_vk.vkUpdateDescriptorSets(c->device, 6u, aw, 0u, NULL);
    }

    uint32_t final_atrous_idx = (atrous_iters - 1u) & 1u;
    *out_final_atrous_idx = final_atrous_idx;
    VkDescriptorBufferInfo bi_tm_in = { st->atrous_buf[final_atrous_idx].buf, 0, pbytes };
    VkWriteDescriptorSet tm_ws[3];
    memset(tm_ws, 0, sizeof(tm_ws));
    for (uint32_t i = 0u; i < 3u; i++) {
        tm_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        tm_ws[i].dstSet = st->tm_ds;
        tm_ws[i].dstBinding = i;
        tm_ws[i].descriptorCount = 1u;
        tm_ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    tm_ws[0].pBufferInfo = &bi_tmu;
    tm_ws[1].pBufferInfo = &bi_tm_in;
    tm_ws[2].pBufferInfo = &bi_rgba;
    g_vk.vkUpdateDescriptorSets(c->device, 3u, tm_ws, 0u, NULL);

    uint32_t gx = (width + 7u) / 8u;
    uint32_t gy = (height + 7u) / 8u;

    /* 1. Textured alpha-cutout multi-bounce hardware path tracing pass */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->pt_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->pt_layout, 0u, 1u, &st->pt_ds, 0u, NULL);
    g_vk.vkCmdDispatch(cmd, gx, gy, 1u);
    vl_rtpt_compute_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    /* 2. SVGF motion-vector temporal accumulation + YCoCg variance clamp pass */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->temp_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->temp_layout, 0u, 1u, &st->temp_ds, 0u, NULL);
    g_vk.vkCmdDispatch(cmd, gx, gy, 1u);
    vl_rtpt_compute_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    /* 3. SVGF A-Trous edge-stopping wavelet filter passes */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->atrous_pipe);
    for (uint32_t p = 0u; p < atrous_iters; p++) {
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->atrous_layout, 0u, 1u, &st->atrous_ds[p], 0u, NULL);
        g_vk.vkCmdDispatch(cmd, gx, gy, 1u);
        vl_rtpt_compute_barrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    }

    /* 4. ACES / AgX tonemap pass */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->tm_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, st->tm_layout, 0u, 1u, &st->tm_ds, 0u, NULL);
    g_vk.vkCmdDispatch(cmd, gx, gy, 1u);
    return VL_VK_OK;
}

int32_t vl_vk_rt_pt_render_textured_frame(uint64_t handle,
                                          const uint8_t* pt_ubo, uint32_t pt_ubo_len,
                                          const uint8_t* svgf_ubo, uint32_t svgf_ubo_len,
                                          const float* tri_nrm_v4, uint32_t tri_count,
                                          const float* tri_uv_v4, uint32_t tri_uv_tri_count,
                                          const float* mat_v4, uint32_t mat_vec4_count,
                                          uint32_t width, uint32_t height,
                                          uint32_t atrous_iters,
                                          float* out_raw_rad_v4,
                                          float* out_denoised_rad_v4,
                                          float* out_mv_v4,
                                          uint8_t* out_rgba8, uint32_t out_rgba_len,
                                          VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = (VLRTState*)c->rt;
    VLRtPtState* st = (VLRtPtState*)c->rt_pathtracer;
    if (!rt || !rt->tlas || !st || !st->initialized) return VL_VK_ERR_PIPELINE;
    if (!pt_ubo || pt_ubo_len < VL_RTPT_LEGACY_UBO_SIZE || !svgf_ubo || svgf_ubo_len < VL_RTPT_SVGF_UBO_SIZE ||
        !tri_nrm_v4 || tri_count == 0u || !mat_v4 || mat_vec4_count < 2u ||
        width == 0u || height == 0u || !out_rgba8) {
        return VL_VK_ERR_INVALID_ARG;
    }
    uint64_t px_count = (uint64_t)width * (uint64_t)height;
    if (px_count * 16ULL > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < px_count * 4ULL) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (atrous_iters == 0u) atrous_iters = 1u;
    if (atrous_iters > VL_RTPT_MAX_ATROUS) atrous_iters = VL_RTPT_MAX_ATROUS;

    uint64_t t0 = vl_now_us();
    VkDeviceSize pbytes = (VkDeviceSize)(px_count * 16ULL);
    VkDeviceSize rbytes = (VkDeviceSize)(px_count * 4ULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    uint32_t final_atrous_idx = 0u;
    float cur_vp[16];
    float cur_pos[3];
    int rc = vl_rtpt_prepare_and_record(
        c, rt, st, c->cmd_buf,
        pt_ubo, pt_ubo_len, svgf_ubo, svgf_ubo_len,
        tri_nrm_v4, tri_count, tri_uv_v4, tri_uv_tri_count,
        mat_v4, mat_vec4_count, width, height, atrous_iters,
        &final_atrous_idx, cur_vp, cur_pos);
    if (rc != VL_VK_OK) return rc;

    vl_rtpt_compute_barrier(c->cmd_buf, VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(out_rgba8, st->out_rgba_buf.mapped, (size_t)rbytes);
    if (out_raw_rad_v4)      memcpy(out_raw_rad_v4, st->raw_rad_buf.mapped, (size_t)pbytes);
    if (out_denoised_rad_v4) memcpy(out_denoised_rad_v4, st->atrous_buf[final_atrous_idx].mapped, (size_t)pbytes);
    if (out_mv_v4)           memcpy(out_mv_v4, st->mv_buf.mapped, (size_t)pbytes);

    memcpy(st->prev_vp, cur_vp, sizeof(cur_vp));
    memcpy(st->prev_cam_pos, cur_pos, sizeof(cur_pos));
    st->has_prev_cam = 1;
    st->has_history = 1;
    st->ping ^= 1u;

    if (out_stats) {
        out_stats->draw_calls = 3u + atrous_iters;
        out_stats->triangles = tri_count;
        out_stats->vertices_3d = tri_count * 3u;
        out_stats->vertices_2d = 0u;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

int32_t vl_vk_rt_pt_render_frame(uint64_t handle,
                                 const uint8_t* pt_ubo, uint32_t pt_ubo_len,
                                 const uint8_t* svgf_ubo, uint32_t svgf_ubo_len,
                                 const float* tri_nrm_v4, uint32_t tri_count,
                                 const float* mat_v4, uint32_t mat_vec4_count,
                                 uint32_t width, uint32_t height,
                                 uint32_t atrous_iters,
                                 float* out_raw_rad_v4,
                                 float* out_denoised_rad_v4,
                                 uint8_t* out_rgba8, uint32_t out_rgba_len,
                                 VLRenderStats* out_stats) {
    return vl_vk_rt_pt_render_textured_frame(
        handle, pt_ubo, pt_ubo_len, svgf_ubo, svgf_ubo_len,
        tri_nrm_v4, tri_count, NULL, 0u,
        mat_v4, mat_vec4_count, width, height, atrous_iters,
        out_raw_rad_v4, out_denoised_rad_v4, NULL,
        out_rgba8, out_rgba_len, out_stats);
}

/* Direct GPU-to-swapchain presentation with ZERO CPU readback. */
int32_t vl_vk_rt_pt_window_present(uint64_t handle, uint64_t win_handle,
                                   const uint8_t* pt_ubo, uint32_t pt_ubo_len,
                                   const uint8_t* svgf_ubo, uint32_t svgf_ubo_len,
                                   const float* tri_nrm_v4, uint32_t tri_count,
                                   const float* tri_uv_v4, uint32_t tri_uv_tri_count,
                                   const float* mat_v4, uint32_t mat_vec4_count,
                                   uint32_t width, uint32_t height,
                                   uint32_t atrous_iters,
                                   VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = (VLRTState*)c->rt;
    VLRtPtState* st = (VLRtPtState*)c->rt_pathtracer;
    if (!rt || !rt->tlas || !st || !st->initialized) return VL_VK_ERR_PIPELINE;
    if (!pt_ubo || pt_ubo_len < VL_RTPT_LEGACY_UBO_SIZE || !svgf_ubo || svgf_ubo_len < VL_RTPT_SVGF_UBO_SIZE ||
        !tri_nrm_v4 || tri_count == 0u || !mat_v4 || mat_vec4_count < 2u ||
        width == 0u || height == 0u) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!g_vk.vkCmdCopyBufferToImage || !g_vk.vkCmdBlitImage) {
        vl_set_err("vkCmdCopyBufferToImage/vkCmdBlitImage missing for rt_pt present");
        return VL_VK_ERR_UNAVAILABLE;
    }
    if (atrous_iters == 0u) atrous_iters = 1u;
    if (atrous_iters > VL_RTPT_MAX_ATROUS) atrous_iters = VL_RTPT_MAX_ATROUS;

    int rc = vl_rtpt_ensure_present_img(c, st, width, height);
    if (rc != VL_VK_OK) return rc;

    if (!win->swapchain ||
        (win->width > 0u && win->height > 0u && (win->width != win->sc_w || win->height != win->sc_h))) {
        rc = vl_create_swapchain_resources(c, win);
        if (rc != VL_VK_OK) return rc;
    }
    uint64_t t0 = vl_now_us();
    if (g_vk.vkWaitForFences(c->device, 1u, &win->sc_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }

    uint32_t img_idx = 0u;
    VkResult acq = win->vkAcquireNextImageKHR(c->device, win->swapchain, UINT64_MAX,
                                              win->sem_acquire, VK_NULL_HANDLE, &img_idx);
    if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
        rc = vl_create_swapchain_resources(c, win);
        if (rc != VL_VK_OK) return rc;
        acq = win->vkAcquireNextImageKHR(c->device, win->swapchain, UINT64_MAX,
                                         win->sem_acquire, VK_NULL_HANDLE, &img_idx);
    }
    if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) return VL_VK_ERR_SWAPCHAIN;

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(win->sc_cmd, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    uint32_t final_atrous_idx = 0u;
    float cur_vp[16];
    float cur_pos[3];
    rc = vl_rtpt_prepare_and_record(
        c, rt, st, win->sc_cmd,
        pt_ubo, pt_ubo_len, svgf_ubo, svgf_ubo_len,
        tri_nrm_v4, tri_count, tri_uv_v4, tri_uv_tri_count,
        mat_v4, mat_vec4_count, width, height, atrous_iters,
        &final_atrous_idx, cur_vp, cur_pos);
    if (rc != VL_VK_OK) return rc;

    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkImageMemoryBarrier ib[2];
    memset(ib, 0, sizeof(ib));
    ib[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib[0].srcAccessMask = st->present_init ? VK_ACCESS_TRANSFER_READ_BIT : 0u;
    ib[0].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ib[0].oldLayout = st->present_init ? VK_IMAGE_LAYOUT_TRANSFER_SRC : VK_IMAGE_LAYOUT_UNDEFINED;
    ib[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    ib[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].image = st->present_img;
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
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 1u, &mb, 0u, NULL, 2u, ib);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = width;
    bic.imageExtent.height = height;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyBufferToImage(win->sc_cmd, st->out_rgba_buf.buf, st->present_img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier sb = {0};
    sb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    sb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    sb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    sb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    sb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    sb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.image = st->present_img;
    sb.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    sb.subresourceRange.levelCount = 1u;
    sb.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &sb);

    VkImageBlit blit = {0};
    blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.srcSubresource.layerCount = 1u;
    blit.srcOffsets[1].x = (int32_t)width;
    blit.srcOffsets[1].y = (int32_t)height;
    blit.srcOffsets[1].z = 1;
    blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.dstSubresource.layerCount = 1u;
    blit.dstOffsets[1].x = (int32_t)win->sc_w;
    blit.dstOffsets[1].y = (int32_t)win->sc_h;
    blit.dstOffsets[1].z = 1;
    g_vk.vkCmdBlitImage(win->sc_cmd,
                        st->present_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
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
    st->present_init = 1;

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
        return VL_VK_ERR_DEVICE_LOST;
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
        vl_create_swapchain_resources(c, win);
    } else if (pr != VK_SUCCESS) {
        return VL_VK_ERR_SWAPCHAIN;
    }

    memcpy(st->prev_vp, cur_vp, sizeof(cur_vp));
    memcpy(st->prev_cam_pos, cur_pos, sizeof(cur_pos));
    st->has_prev_cam = 1;
    st->has_history = 1;
    st->ping ^= 1u;

    if (out_stats) {
        out_stats->draw_calls = 3u + atrous_iters;
        out_stats->triangles = tri_count;
        out_stats->vertices_3d = tri_count * 3u;
        out_stats->vertices_2d = 0u;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}
