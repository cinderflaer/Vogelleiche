/*
 * vl_vulkan_solaris.inc - Native Vulkan 1.2 Multi-Instance Nano-Dot Compute Backend
 *                         for SOLARIS 3D (Pure-Blood 3D Arena Action Game, 0 triangles).
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_now_us
 *   - vl_vk_solaris_set_pipelines
 *   - vl_vk_solaris_upload_patches
 *   - vl_vk_solaris_render_frame
 *   - vl_vk_solaris_bench
 *   - vl_vk_solaris_window_present
 */

#define VL_SOL_UBO_SIZE          256u
#define VL_SOL_PUSH_SIZE         8u
#define VL_SOL_FRAMES            2u
#define VL_SOL_MAX_PATCH_FLOATS  147456u /* 4096 * 36 */
#define VL_SOL_MAX_INST_FLOATS   2560u   /* 128 * 20 */
#define VL_SOL_MAX_DRAW_ENTRIES  24576u
#define VL_SOL_MAX_REFL_ENTRIES  12288u
#define VL_SOL_TOTAL_ENTRIES     (VL_SOL_MAX_DRAW_ENTRIES + VL_SOL_MAX_REFL_ENTRIES)
#define VL_SOL_INST_BYTES        ((VkDeviceSize)VL_SOL_MAX_INST_FLOATS * 4ULL)
#define VL_SOL_ENTRY_BYTES       ((VkDeviceSize)VL_SOL_TOTAL_ENTRIES * 4ULL)

typedef struct {
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    VkDescriptorSet       ds[VL_SOL_FRAMES];
    VkPipelineLayout      layout;
    VkShaderModule        raster_mod;
    VkShaderModule        resolve_mod;
    VkPipeline            raster_pipe;
    VkPipeline            resolve_pipe;
    int                   has_pipeline;

    /* Static CNC PN-Patch catalog (DEVICE_LOCAL VRAM) */
    VkBuffer              patch_buf;
    VkDeviceMemory        patch_mem;
    VkDeviceSize          patch_size;
    int                   has_patches;

    /* Dynamic per-frame host-visible UBO, instance transforms, and culled entry indices */
    VLBuffer              ubo_buf[VL_SOL_FRAMES];
    VLBuffer              inst_buf[VL_SOL_FRAMES];
    VLBuffer              entry_buf[VL_SOL_FRAMES];
    VkCommandBuffer       cmd[VL_SOL_FRAMES];
    VkFence               fence[VL_SOL_FRAMES];
    int                   frame_submitted[VL_SOL_FRAMES];
    uint32_t              frame_slot;
    int                   has_sync;

    /* Per-pixel Nano-Dot depth/normal+material SSBOs + direct RGBA8 storage image */
    VkBuffer              depth_buf;
    VkDeviceMemory        depth_mem;
    VkBuffer              nrm_buf;
    VkDeviceMemory        nrm_mem;
    VkBuffer              rdepth_buf;
    VkDeviceMemory        rdepth_mem;
    VkBuffer              rnrm_buf;
    VkDeviceMemory        rnrm_mem;
    VkDeviceSize          vis_bytes;

    VkImage               out_img;
    VkDeviceMemory        out_mem;
    VkImageView           out_view;
    uint32_t              width;
    uint32_t              height;
    uint32_t              out_layout;
    int                   has_targets;

    /* Optional readback buffer (only for --save / headless tests) */
    VLBuffer              readback_buf;

    /* Extra Vulkan device functions + GPU timestamps */
    VLAeQueryPool                qpool;
    float                        timestamp_period_ns;
    int                          has_timestamps;
    void (*fn_copy_buf)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VLAeBufferCopy*);
    void (*fn_fill_buf)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkDeviceSize, uint32_t);
    PFN_vl_vkCreateQueryPool     fn_create_qpool;
    PFN_vl_vkDestroyQueryPool    fn_destroy_qpool;
    PFN_vl_vkCmdResetQueryPool   fn_reset_qpool;
    PFN_vl_vkCmdWriteTimestamp   fn_write_ts;
    PFN_vl_vkGetQueryPoolResults fn_get_qres;
    int                          extra_loaded;
} VLSolarisState;

static VLSolarisState* vl_sol_state(VLContext* c) {
    if (!c->solaris) {
        c->solaris = calloc(1u, sizeof(VLSolarisState));
    }
    return (VLSolarisState*)c->solaris;
}

static void vl_sol_load_fns(VLContext* c, VLSolarisState* s) {
    if (s->extra_loaded) return;
    PFN_vl_vkGetDeviceProcAddr gdpa = (PFN_vl_vkGetDeviceProcAddr)g_vk.gipa(c->instance, "vkGetDeviceProcAddr");
    if (!gdpa) return;
    s->fn_copy_buf      = (void (*)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VLAeBufferCopy*))gdpa(c->device, "vkCmdCopyBuffer");
    s->fn_fill_buf      = (void (*)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkDeviceSize, uint32_t))gdpa(c->device, "vkCmdFillBuffer");
    s->fn_create_qpool  = (PFN_vl_vkCreateQueryPool)gdpa(c->device, "vkCreateQueryPool");
    s->fn_destroy_qpool = (PFN_vl_vkDestroyQueryPool)gdpa(c->device, "vkDestroyQueryPool");
    s->fn_reset_qpool   = (PFN_vl_vkCmdResetQueryPool)gdpa(c->device, "vkCmdResetQueryPool");
    s->fn_write_ts      = (PFN_vl_vkCmdWriteTimestamp)gdpa(c->device, "vkCmdWriteTimestamp");
    s->fn_get_qres      = (PFN_vl_vkGetQueryPoolResults)gdpa(c->device, "vkGetQueryPoolResults");
    VL_VkPhysicalDeviceProperties props;
    memset(&props, 0, sizeof(props));
    g_vk.vkGetPhysicalDeviceProperties(c->phys, &props);
    const VLAeLimitsPrefix* lim = (const VLAeLimitsPrefix*)((const uint8_t*)&props + 296u);
    if (lim->timestampPeriod > 0.0f && lim->timestampComputeAndGraphics != 0u) {
        s->timestamp_period_ns = lim->timestampPeriod;
    } else {
        s->timestamp_period_ns = 1.0f;
    }
    s->extra_loaded = 1;
}

static void vl_sol_destroy_targets(VLContext* c, VLSolarisState* s) {
    if (s->out_view)   { g_vk.vkDestroyImageView(c->device, s->out_view, NULL); s->out_view = VK_NULL_HANDLE; }
    if (s->out_img)    { g_vk.vkDestroyImage(c->device, s->out_img, NULL); s->out_img = VK_NULL_HANDLE; }
    if (s->out_mem)    { g_vk.vkFreeMemory(c->device, s->out_mem, NULL); s->out_mem = VK_NULL_HANDLE; }
    if (s->depth_buf)  { g_vk.vkDestroyBuffer(c->device, s->depth_buf, NULL); s->depth_buf = VK_NULL_HANDLE; }
    if (s->depth_mem)  { g_vk.vkFreeMemory(c->device, s->depth_mem, NULL); s->depth_mem = VK_NULL_HANDLE; }
    if (s->nrm_buf)    { g_vk.vkDestroyBuffer(c->device, s->nrm_buf, NULL); s->nrm_buf = VK_NULL_HANDLE; }
    if (s->nrm_mem)    { g_vk.vkFreeMemory(c->device, s->nrm_mem, NULL); s->nrm_mem = VK_NULL_HANDLE; }
    if (s->rdepth_buf) { g_vk.vkDestroyBuffer(c->device, s->rdepth_buf, NULL); s->rdepth_buf = VK_NULL_HANDLE; }
    if (s->rdepth_mem) { g_vk.vkFreeMemory(c->device, s->rdepth_mem, NULL); s->rdepth_mem = VK_NULL_HANDLE; }
    if (s->rnrm_buf)   { g_vk.vkDestroyBuffer(c->device, s->rnrm_buf, NULL); s->rnrm_buf = VK_NULL_HANDLE; }
    if (s->rnrm_mem)   { g_vk.vkFreeMemory(c->device, s->rnrm_mem, NULL); s->rnrm_mem = VK_NULL_HANDLE; }
    s->vis_bytes = 0u;
    s->width = 0u;
    s->height = 0u;
    s->out_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    s->has_targets = 0;
}

static void vl_sol_destroy_patches(VLContext* c, VLSolarisState* s) {
    if (s->patch_buf) { g_vk.vkDestroyBuffer(c->device, s->patch_buf, NULL); s->patch_buf = VK_NULL_HANDLE; }
    if (s->patch_mem) { g_vk.vkFreeMemory(c->device, s->patch_mem, NULL); s->patch_mem = VK_NULL_HANDLE; }
    s->patch_size = 0u;
    s->has_patches = 0;
}

static void vl_cleanup_solaris_slot(VLContext* c) {
    if (!c || !c->solaris) return;
    VLSolarisState* s = (VLSolarisState*)c->solaris;
    vl_sol_destroy_targets(c, s);
    vl_sol_destroy_patches(c, s);
    vl_destroy_buffer(c->device, &s->readback_buf);
    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        vl_destroy_buffer(c->device, &s->ubo_buf[f]);
        vl_destroy_buffer(c->device, &s->inst_buf[f]);
        vl_destroy_buffer(c->device, &s->entry_buf[f]);
        if (s->fence[f]) { g_vk.vkDestroyFence(c->device, s->fence[f], NULL); s->fence[f] = VK_NULL_HANDLE; }
    }
    if (s->qpool && s->fn_destroy_qpool) {
        s->fn_destroy_qpool(c->device, s->qpool, NULL);
        s->qpool = 0;
    }
    if (s->raster_pipe)  g_vk.vkDestroyPipeline(c->device, s->raster_pipe, NULL);
    if (s->resolve_pipe) g_vk.vkDestroyPipeline(c->device, s->resolve_pipe, NULL);
    if (s->raster_mod)   g_vk.vkDestroyShaderModule(c->device, s->raster_mod, NULL);
    if (s->resolve_mod)  g_vk.vkDestroyShaderModule(c->device, s->resolve_mod, NULL);
    if (s->layout)       g_vk.vkDestroyPipelineLayout(c->device, s->layout, NULL);
    if (s->dsl)          g_vk.vkDestroyDescriptorSetLayout(c->device, s->dsl, NULL);
    if (s->desc_pool)    g_vk.vkDestroyDescriptorPool(c->device, s->desc_pool, NULL);
    free(s);
    c->solaris = NULL;
}

static void vl_sol_update_desc_sets(VLContext* c, VLSolarisState* s) {
    if (!s->dsl || !s->has_patches || !s->has_targets || !s->has_sync) return;
    VkDescriptorBufferInfo p_bi  = { s->patch_buf,  0, s->patch_size };
    VkDescriptorBufferInfo d_bi  = { s->depth_buf,  0, s->vis_bytes };
    VkDescriptorBufferInfo n_bi  = { s->nrm_buf,    0, s->vis_bytes };
    VkDescriptorBufferInfo rd_bi = { s->rdepth_buf, 0, s->vis_bytes };
    VkDescriptorBufferInfo rn_bi = { s->rnrm_buf,   0, s->vis_bytes };
    VkDescriptorImageInfo  oi    = { VK_NULL_HANDLE, s->out_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        VkDescriptorBufferInfo u_bi = { s->ubo_buf[f].buf,   0, VL_SOL_UBO_SIZE };
        VkDescriptorBufferInfo i_bi = { s->inst_buf[f].buf,  0, VL_SOL_INST_BYTES };
        VkDescriptorBufferInfo e_bi = { s->entry_buf[f].buf, 0, VL_SOL_ENTRY_BYTES };
        VkWriteDescriptorSet ws[9];
        memset(ws, 0, sizeof(ws));

        ws[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[0].dstSet = s->ds[f]; ws[0].dstBinding = 0u; ws[0].descriptorCount = 1u;
        ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &u_bi;

        ws[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[1].dstSet = s->ds[f]; ws[1].dstBinding = 1u; ws[1].descriptorCount = 1u;
        ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &p_bi;

        ws[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[2].dstSet = s->ds[f]; ws[2].dstBinding = 2u; ws[2].descriptorCount = 1u;
        ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &i_bi;

        ws[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[3].dstSet = s->ds[f]; ws[3].dstBinding = 3u; ws[3].descriptorCount = 1u;
        ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &e_bi;

        ws[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[4].dstSet = s->ds[f]; ws[4].dstBinding = 4u; ws[4].descriptorCount = 1u;
        ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo = &d_bi;

        ws[5].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[5].dstSet = s->ds[f]; ws[5].dstBinding = 5u; ws[5].descriptorCount = 1u;
        ws[5].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[5].pBufferInfo = &n_bi;

        ws[6].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[6].dstSet = s->ds[f]; ws[6].dstBinding = 6u; ws[6].descriptorCount = 1u;
        ws[6].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[6].pBufferInfo = &rd_bi;

        ws[7].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[7].dstSet = s->ds[f]; ws[7].dstBinding = 7u; ws[7].descriptorCount = 1u;
        ws[7].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[7].pBufferInfo = &rn_bi;

        ws[8].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[8].dstSet = s->ds[f]; ws[8].dstBinding = 8u; ws[8].descriptorCount = 1u;
        ws[8].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE; ws[8].pImageInfo = &oi;

        g_vk.vkUpdateDescriptorSets(c->device, 9u, ws, 0u, NULL);
    }
}

static int vl_sol_ensure_descriptors(VLContext* c, VLSolarisState* s) {
    if (s->dsl && s->layout && s->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VL_SOL_FRAMES },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VL_SOL_FRAMES * 7u },
        { VL_S3D_DESC_TYPE_STORAGE_IMAGE, VL_SOL_FRAMES },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = VL_SOL_FRAMES;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &s->desc_pool) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[9];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0u; binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u; binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    for (uint32_t i = 1u; i <= 7u; i++) {
        binds[i].binding = i; binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binds[i].descriptorCount = 1u; binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    binds[8].binding = 8u; binds[8].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    binds[8].descriptorCount = 1u; binds[8].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 9u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &s->dsl) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[VL_SOL_FRAMES];
    for (uint32_t i = 0u; i < VL_SOL_FRAMES; i++) set_layouts[i] = s->dsl;
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = s->desc_pool;
    dsai.descriptorSetCount = VL_SOL_FRAMES;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, s->ds) != VK_SUCCESS) {
        vl_set_err("solaris vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &s->dsl;
    plci.pushConstantRangeCount = 1u;
    plci.pPushConstantRanges = &pcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &s->layout) != VK_SUCCESS) {
        vl_set_err("solaris vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_sol_ensure_sync(VLContext* c, VLSolarisState* s) {
    if (s->has_sync) return VL_VK_OK;
    vl_sol_load_fns(c, s);
    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = c->cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = VL_SOL_FRAMES;
    if (g_vk.vkAllocateCommandBuffers(c->device, &cbai, s->cmd) != VK_SUCCESS) {
        vl_set_err("solaris vkAllocateCommandBuffers failed");
        return VL_VK_ERR_INTERNAL;
    }
    VkFenceCreateInfo fci = {0};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        if (g_vk.vkCreateFence(c->device, &fci, NULL, &s->fence[f]) != VK_SUCCESS) {
            vl_set_err("solaris vkCreateFence failed");
            return VL_VK_ERR_INTERNAL;
        }
        int rc;
        if ((rc = vl_ensure_buffer(c, &s->ubo_buf[f], VL_SOL_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK ||
            (rc = vl_ensure_buffer(c, &s->inst_buf[f], VL_SOL_INST_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK ||
            (rc = vl_ensure_buffer(c, &s->entry_buf[f], VL_SOL_ENTRY_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) {
            return rc;
        }
        s->frame_submitted[f] = 0;
    }
    if (s->fn_create_qpool && s->fn_reset_qpool && s->fn_write_ts && s->fn_get_qres) {
        VLAeQueryPoolCreateInfo qpci = {0};
        qpci.sType = VL_AE_STYPE_QUERY_POOL_CI;
        qpci.queryType = VL_AE_QUERY_TYPE_TIMESTAMP;
        qpci.queryCount = VL_SOL_FRAMES * 2u;
        if (s->fn_create_qpool(c->device, &qpci, NULL, &s->qpool) == VK_SUCCESS) {
            s->has_timestamps = 1;
        }
    }
    s->frame_slot = 0u;
    s->has_sync = 1;
    return VL_VK_OK;
}

static int vl_sol_ensure_targets(VLContext* c, VLSolarisState* s, uint32_t w, uint32_t h) {
    if (w < 16u || h < 16u || w > VL_S3D_MAX_DIM || h > VL_S3D_MAX_DIM) {
        vl_set_err("solaris invalid render dimensions");
        return VL_VK_ERR_INVALID_ARG;
    }
    VkDeviceSize need = (VkDeviceSize)((uint64_t)w * (uint64_t)h * 4ULL);
    if (s->has_targets && s->width == w && s->height == h && s->vis_bytes == need) {
        vl_sol_update_desc_sets(c, s);
        return VL_VK_OK;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sol_destroy_targets(c, s);

    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1u;
    ici.mipLevels = 1u;
    ici.arrayLayers = 1u;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VL_S3D_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &s->out_img) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, s->out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0u);
    if (mt < 0) { vl_sol_destroy_targets(c, s); return VL_VK_ERR_OUT_OF_MEMORY; }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &s->out_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, s->out_img, s->out_mem, 0u) != VK_SUCCESS) {
        vl_sol_destroy_targets(c, s);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = s->out_img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = 1u;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &s->out_view) != VK_SUCCESS) {
        vl_sol_destroy_targets(c, s);
        return VL_VK_ERR_INTERNAL;
    }

    int rc;
    VkFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if ((rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->depth_buf,  &s->depth_mem))  != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nrm_buf,    &s->nrm_mem))    != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->rdepth_buf, &s->rdepth_mem)) != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->rnrm_buf,   &s->rnrm_mem))   != VL_VK_OK) {
        vl_sol_destroy_targets(c, s);
        return rc;
    }
    s->vis_bytes = need;
    s->width = w;
    s->height = h;
    s->out_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    s->has_targets = 1;
    vl_sol_update_desc_sets(c, s);
    return VL_VK_OK;
}

static int vl_sol_make_pipe(VLContext* c, VLSolarisState* s, const uint8_t* spv, uint32_t len,
                            VkShaderModule* out_mod, VkPipeline* out_pipe) {
    VkShaderModule mod = VK_NULL_HANDLE;
    VkPipeline pipe = VK_NULL_HANDLE;
    int rc = vl_create_shader_mod(c->device, spv, len, &mod);
    if (rc != VL_VK_OK) return rc;
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = mod;
    cpci.stage.pName = "main";
    cpci.layout = s->layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, &pipe) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mod, NULL);
        vl_set_err("solaris vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    *out_mod = mod;
    *out_pipe = pipe;
    return VL_VK_OK;
}

static void vl_sol_upload_frame_data(VLSolarisState* s, uint32_t slot,
                                     const uint8_t* ubo_256b,
                                     const float* inst_f32, uint32_t inst_len,
                                     const uint32_t* draw_u32, uint32_t draw_len,
                                     const uint32_t* refl_u32, uint32_t refl_len) {
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_SOL_UBO_SIZE);
    if (inst_f32 && inst_len > 0u) {
        uint32_t n = inst_len > VL_SOL_MAX_INST_FLOATS ? VL_SOL_MAX_INST_FLOATS : inst_len;
        memcpy(s->inst_buf[slot].mapped, inst_f32, (size_t)n * sizeof(float));
    }
    uint32_t* emap = (uint32_t*)s->entry_buf[slot].mapped;
    if (draw_u32 && draw_len > 0u) {
        uint32_t n = draw_len > VL_SOL_MAX_DRAW_ENTRIES ? VL_SOL_MAX_DRAW_ENTRIES : draw_len;
        memcpy(emap, draw_u32, (size_t)n * sizeof(uint32_t));
    }
    if (refl_u32 && refl_len > 0u) {
        uint32_t n = refl_len > VL_SOL_MAX_REFL_ENTRIES ? VL_SOL_MAX_REFL_ENTRIES : refl_len;
        memcpy(emap + VL_SOL_MAX_DRAW_ENTRIES, refl_u32, (size_t)n * sizeof(uint32_t));
    }
}

static void vl_sol_record_dispatch(VLSolarisState* s, VkCommandBuffer cmd, uint32_t slot,
                                   uint32_t draw_count, uint32_t refl_count, int with_ts) {
    if (with_ts && s->has_timestamps) {
        s->fn_reset_qpool(cmd, s->qpool, slot * 2u, 2u);
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->qpool, slot * 2u);
    }

    s->fn_fill_buf(cmd, s->depth_buf,  0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->nrm_buf,    0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->rdepth_buf, 0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->rnrm_buf,   0u, s->vis_bytes, 0u);

    VkMemoryBarrier mb0 = {0};
    mb0.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb0.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb0.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;

    VkImageMemoryBarrier to_gen = {0};
    to_gen.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    to_gen.srcAccessMask = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_ACCESS_TRANSFER_READ_BIT : 0u;
    to_gen.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    to_gen.oldLayout = s->out_layout;
    to_gen.newLayout = VL_S3D_IMAGE_LAYOUT_GENERAL;
    to_gen.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_gen.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_gen.image = s->out_img;
    to_gen.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    to_gen.subresourceRange.levelCount = 1u;
    to_gen.subresourceRange.layerCount = 1u;
    VkFlags src_stage = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_PIPELINE_STAGE_TRANSFER_BIT
                      : (s->out_layout == VL_S3D_IMAGE_LAYOUT_GENERAL) ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
                      : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, src_stage | VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              0u, 1u, &mb0, 0u, NULL, 1u, &to_gen);
    s->out_layout = VL_S3D_IMAGE_LAYOUT_GENERAL;

    uint32_t pc0[2] = { 0u, 0u };
    uint32_t pc1[2] = { 1u, 0u };
    uint32_t pc2[2] = { 2u, VL_SOL_MAX_DRAW_ENTRIES };
    uint32_t pc3[2] = { 3u, VL_SOL_MAX_DRAW_ENTRIES };

    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->layout, 0u, 1u, &s->ds[slot], 0u, NULL);

    /* Phase 1: Depth atomicMax for primary + mirrored reflection Nano-Dots */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->raster_pipe);
    if (draw_count > 0u) {
        g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc0);
        g_vk.vkCmdDispatch(cmd, draw_count, 1u, 1u);
    }
    if (refl_count > 0u) {
        g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc2);
        g_vk.vkCmdDispatch(cmd, refl_count, 1u, 1u);
    }

    VkMemoryBarrier mb1 = {0};
    mb1.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb1.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb1, 0u, NULL, 0u, NULL);

    /* Phase 2: Exact-winner normal + packed material/part/emissive/flash write */
    if (draw_count > 0u) {
        g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc1);
        g_vk.vkCmdDispatch(cmd, draw_count, 1u, 1u);
    }
    if (refl_count > 0u) {
        g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc3);
        g_vk.vkCmdDispatch(cmd, refl_count, 1u, 1u);
    }

    VkMemoryBarrier mb2 = {0};
    mb2.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb2.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb2, 0u, NULL, 0u, NULL);

    /* Phase 3: Full-screen Studio PBR + planar reflections + aim reticle + AgX + HUD */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->resolve_pipe);
    g_vk.vkCmdDispatch(cmd, (s->width + 7u) >> 3, (s->height + 7u) >> 3, 1u);

    if (with_ts && s->has_timestamps) {
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s->qpool, slot * 2u + 1u);
    }
}

uint64_t vl_vk_now_us(void) {
    return vl_now_us();
}

int32_t vl_vk_solaris_set_pipelines(uint64_t handle,
                                    const uint8_t* raster_spv, uint32_t raster_len,
                                    const uint8_t* resolve_spv, uint32_t resolve_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!raster_spv || raster_len < 20u || !resolve_spv || resolve_len < 20u) {
        vl_set_err("solaris invalid SPIR-V arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);

    int rc;
    if ((rc = vl_sol_ensure_descriptors(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_sync(c, s)) != VL_VK_OK) return rc;

    VkShaderModule rm = 0, resm = 0;
    VkPipeline rp = 0, resp = 0;
    if ((rc = vl_sol_make_pipe(c, s, raster_spv, raster_len, &rm, &rp)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_make_pipe(c, s, resolve_spv, resolve_len, &resm, &resp)) != VL_VK_OK) {
        g_vk.vkDestroyPipeline(c->device, rp, NULL);
        g_vk.vkDestroyShaderModule(c->device, rm, NULL);
        return rc;
    }

    if (s->raster_pipe)  g_vk.vkDestroyPipeline(c->device, s->raster_pipe, NULL);
    if (s->resolve_pipe) g_vk.vkDestroyPipeline(c->device, s->resolve_pipe, NULL);
    if (s->raster_mod)   g_vk.vkDestroyShaderModule(c->device, s->raster_mod, NULL);
    if (s->resolve_mod)  g_vk.vkDestroyShaderModule(c->device, s->resolve_mod, NULL);
    s->raster_mod = rm;   s->raster_pipe = rp;
    s->resolve_mod = resm; s->resolve_pipe = resp;
    s->has_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_solaris_upload_patches(uint64_t handle, const float* patch_f32, uint32_t float_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!patch_f32 || float_len < 36u || float_len > VL_SOL_MAX_PATCH_FLOATS) {
        vl_set_err("solaris invalid patch buffer length");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    if (!s->fn_copy_buf || !s->fn_fill_buf) {
        vl_set_err("solaris vkCmdCopyBuffer/vkCmdFillBuffer missing");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sol_destroy_patches(c, s);

    VkDeviceSize byte_size = (VkDeviceSize)((uint64_t)float_len * sizeof(float));
    VLBuffer staging = {0};
    int rc = vl_ensure_buffer(c, &staging, byte_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(staging.mapped, patch_f32, (size_t)byte_size);

    rc = vl_s3d_create_devlocal_buf(c, byte_size,
                                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                    &s->patch_buf, &s->patch_mem);
    if (rc != VL_VK_OK) { vl_destroy_buffer(c->device, &staging); return rc; }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);
    VLAeBufferCopy region = { 0, 0, byte_size };
    s->fn_copy_buf(c->cmd_buf, staging.buf, s->patch_buf, 1u, &region);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_destroy_patches(c, s);
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_destroy_patches(c, s);
        return VL_VK_ERR_DEVICE_LOST;
    }
    vl_destroy_buffer(c->device, &staging);

    s->patch_size = byte_size;
    s->has_patches = 1;
    vl_sol_update_desc_sets(c, s);
    return VL_VK_OK;
}

int32_t vl_vk_solaris_render_frame(uint64_t handle,
                                   const uint8_t* ubo_256b, uint32_t ubo_len,
                                   const float* inst_f32, uint32_t inst_len,
                                   const uint32_t* draw_u32, uint32_t draw_len,
                                   const uint32_t* refl_u32, uint32_t refl_len,
                                   uint8_t* out_rgba, uint32_t out_rgba_len,
                                   VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSolarisState* s = vl_sol_state(c);
    if (!s || !s->has_pipeline || !s->has_patches) {
        vl_set_err("solaris pipeline or patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_SOL_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16u);
    uint32_t w = hdr4[0], h = hdr4[1];
    uint32_t draw_count = hdr4[2] < draw_len ? hdr4[2] : draw_len;
    uint32_t refl_count = hdr4[3] < refl_len ? hdr4[3] : refl_len;
    if (draw_count > VL_SOL_MAX_DRAW_ENTRIES) draw_count = VL_SOL_MAX_DRAW_ENTRIES;
    if (refl_count > VL_SOL_MAX_REFL_ENTRIES) refl_count = VL_SOL_MAX_REFL_ENTRIES;

    uint64_t need_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < need_bytes) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_sol_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &s->readback_buf, (VkDeviceSize)need_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = s->frame_slot;
    g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
    vl_sol_upload_frame_data(s, slot, ubo_256b, inst_f32, inst_len, draw_u32, draw_count, refl_u32, refl_count);

    uint64_t t0 = vl_now_us();
    VkCommandBuffer cmd = s->cmd[slot];
    g_vk.vkResetCommandBuffer(cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(cmd, &bi);

    vl_sol_record_dispatch(s, cmd, slot, draw_count, refl_count, 1);

    VkImageMemoryBarrier to_src = {0};
    to_src.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    to_src.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    to_src.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    to_src.oldLayout = VL_S3D_IMAGE_LAYOUT_GENERAL;
    to_src.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    to_src.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_src.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_src.image = s->out_img;
    to_src.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    to_src.subresourceRange.levelCount = 1u;
    to_src.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &to_src);
    s->out_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC;

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = w;
    bic.imageExtent.height = h;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyImageToBuffer(cmd, s->out_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                s->readback_buf.buf, 1u, &bic);

    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &hbar, 0u, NULL, 0u, NULL);

    if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &cmd;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, s->fence[slot]) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
    uint64_t wall_us = vl_now_us() - t0;

    uint64_t gpu_us = wall_us;
    if (s->has_timestamps) {
        uint64_t ts[2] = {0, 0};
        if (s->fn_get_qres(c->device, s->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                           VL_AE_QUERY_RESULT_64_BIT | VL_AE_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
            gpu_us = (uint64_t)((double)(ts[1] - ts[0]) * (double)s->timestamp_period_ns / 1000.0);
        }
    }

    memcpy(out_rgba, s->readback_buf.mapped, (size_t)need_bytes);
    s->frame_slot = (slot + 1u) % VL_SOL_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 5u;
        st.gpu_time_us = gpu_us;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_solaris_bench(uint64_t handle,
                            const uint8_t* ubo_256b, uint32_t ubo_len,
                            const float* inst_f32, uint32_t inst_len,
                            const uint32_t* draw_u32, uint32_t draw_len,
                            const uint32_t* refl_u32, uint32_t refl_len,
                            uint32_t warmup_frames, uint32_t bench_frames,
                            uint64_t* out_gpu_avg_us,
                            uint64_t* out_wall_avg_us,
                            uint64_t* out_fps_x100) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSolarisState* s = vl_sol_state(c);
    if (!s || !s->has_pipeline || !s->has_patches) {
        vl_set_err("solaris pipeline or patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_SOL_UBO_SIZE || bench_frames == 0u) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16u);
    uint32_t draw_count = hdr4[2] < draw_len ? hdr4[2] : draw_len;
    uint32_t refl_count = hdr4[3] < refl_len ? hdr4[3] : refl_len;
    if (draw_count > VL_SOL_MAX_DRAW_ENTRIES) draw_count = VL_SOL_MAX_DRAW_ENTRIES;
    if (refl_count > VL_SOL_MAX_REFL_ENTRIES) refl_count = VL_SOL_MAX_REFL_ENTRIES;

    int rc = vl_sol_ensure_targets(c, s, hdr4[0], hdr4[1]);
    if (rc != VL_VK_OK) return rc;

    for (uint32_t sl = 0u; sl < VL_SOL_FRAMES; sl++) {
        vl_sol_upload_frame_data(s, sl, ubo_256b, inst_f32, inst_len, draw_u32, draw_count, refl_u32, refl_count);
        s->frame_submitted[sl] = 0;
    }

    uint32_t total = warmup_frames + bench_frames;
    uint64_t gpu_sum_ns = 0ULL;
    uint32_t gpu_samples = 0u;
    uint64_t t_bench_start = 0ULL;

    for (uint32_t i = 0u; i < total; i++) {
        if (i == warmup_frames) {
            g_vk.vkDeviceWaitIdle(c->device);
            t_bench_start = vl_now_us();
        }
        uint32_t slot = s->frame_slot;
        g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
        if (s->has_timestamps && s->frame_submitted[slot] && i >= warmup_frames + VL_SOL_FRAMES) {
            uint64_t ts[2] = {0, 0};
            if (s->fn_get_qres(c->device, s->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                               VL_AE_QUERY_RESULT_64_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)s->timestamp_period_ns);
                gpu_samples++;
            }
        }
        g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);

        VkCommandBuffer cmd = s->cmd[slot];
        g_vk.vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        g_vk.vkBeginCommandBuffer(cmd, &bi);

        vl_sol_record_dispatch(s, cmd, slot, draw_count, refl_count, 1);

        if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &cmd;
        if (g_vk.vkQueueSubmit(c->queue, 1u, &si, s->fence[slot]) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
        s->frame_submitted[slot] = 1;
        s->frame_slot = (slot + 1u) % VL_SOL_FRAMES;
    }

    g_vk.vkDeviceWaitIdle(c->device);
    uint64_t wall_total_us = vl_now_us() - t_bench_start;
    if (s->has_timestamps) {
        for (uint32_t sl = 0u; sl < VL_SOL_FRAMES; sl++) {
            if (s->frame_submitted[sl]) {
                uint64_t ts[2] = {0, 0};
                if (s->fn_get_qres(c->device, s->qpool, sl * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                                   VL_AE_QUERY_RESULT_64_BIT | VL_AE_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                    gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)s->timestamp_period_ns);
                    gpu_samples++;
                }
            }
        }
    }

    uint64_t wall_avg_us = wall_total_us / (uint64_t)bench_frames;
    uint64_t gpu_avg_us = gpu_samples > 0u ? (gpu_sum_ns / (uint64_t)gpu_samples) / 1000ULL : wall_avg_us;
    double fps = wall_total_us > 0ULL ? ((double)bench_frames * 1000000.0) / (double)wall_total_us : 0.0;
    if (out_gpu_avg_us)  *out_gpu_avg_us  = gpu_avg_us;
    if (out_wall_avg_us) *out_wall_avg_us = wall_avg_us;
    if (out_fps_x100)    *out_fps_x100    = (uint64_t)(fps * 100.0);
    return VL_VK_OK;
}

int32_t vl_vk_solaris_window_present(uint64_t handle, uint64_t win_handle,
                                     const uint8_t* ubo_256b, uint32_t ubo_len,
                                     const float* inst_f32, uint32_t inst_len,
                                     const uint32_t* draw_u32, uint32_t draw_len,
                                     const uint32_t* refl_u32, uint32_t refl_len,
                                     VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    VLSolarisState* s = vl_sol_state(c);
    if (!s || !s->has_pipeline || !s->has_patches) {
        vl_set_err("solaris pipeline or patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_SOL_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16u);
    uint32_t w = hdr4[0], h = hdr4[1];
    uint32_t draw_count = hdr4[2] < draw_len ? hdr4[2] : draw_len;
    uint32_t refl_count = hdr4[3] < refl_len ? hdr4[3] : refl_len;
    if (draw_count > VL_SOL_MAX_DRAW_ENTRIES) draw_count = VL_SOL_MAX_DRAW_ENTRIES;
    if (refl_count > VL_SOL_MAX_REFL_ENTRIES) refl_count = VL_SOL_MAX_REFL_ENTRIES;

    int rc = vl_sol_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;

    if (!win->swapchain) {
        rc = vl_create_swapchain_resources(c, win);
        if (rc != VL_VK_OK) return rc;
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

    uint64_t t0 = vl_now_us();
    g_vk.vkWaitForFences(c->device, 1u, &win->sc_fence, VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &win->sc_fence);

    uint32_t slot = s->frame_slot;
    vl_sol_upload_frame_data(s, slot, ubo_256b, inst_f32, inst_len, draw_u32, draw_count, refl_u32, refl_count);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi);

    vl_sol_record_dispatch(s, win->sc_cmd, slot, draw_count, refl_count, 0);

    VkImageMemoryBarrier ib[2];
    memset(ib, 0, sizeof(ib));
    ib[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib[0].srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    ib[0].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    ib[0].oldLayout = VL_S3D_IMAGE_LAYOUT_GENERAL;
    ib[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    ib[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].image = s->out_img;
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
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 2u, ib);
    s->out_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC;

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
                        s->out_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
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
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, win->sc_fence) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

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
        return VL_VK_ERR_SWAPCHAIN;
    }

    s->frame_slot = (slot + 1u) % VL_SOL_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 5u;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}
