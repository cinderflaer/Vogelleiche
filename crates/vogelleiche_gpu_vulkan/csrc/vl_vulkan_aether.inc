/*
 * vl_vulkan_aether.inc - 100% GPU-resident Aether 1K AAA 3-pass compute backend.
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_window_set_prefer_immediate
 *   - vl_vk_set_aether_pipelines
 *   - vl_vk_render_aether_frame
 *   - vl_vk_bench_aether
 *   - vl_vk_window_present_aether_frame
 */

#define VL_AE_UBO_SIZE   256u
#define VL_AE_MAX_DIM    4096u
#define VL_AE_FRAMES     2u
#ifndef VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
#define VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT 0x01u
#endif

/* Vulkan 1.0/1.2 query pool constants & types (not in core vl_vulkan.c header) */
#define VL_AE_STYPE_QUERY_POOL_CI      11
#define VL_AE_QUERY_TYPE_TIMESTAMP     2
#define VL_AE_QUERY_RESULT_64_BIT      0x01u
#define VL_AE_QUERY_RESULT_WAIT_BIT    0x02u

typedef uint64_t VLAeQueryPool;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queryType;
    uint32_t queryCount;
    VkFlags pipelineStatistics;
} VLAeQueryPoolCreateInfo;

typedef struct {
    VkDeviceSize srcOffset;
    VkDeviceSize dstOffset;
    VkDeviceSize size;
} VLAeBufferCopy;

typedef VkResult (*PFN_vl_vkCreateQueryPool)(VkDevice, const VLAeQueryPoolCreateInfo*, const void*, VLAeQueryPool*);
typedef void     (*PFN_vl_vkDestroyQueryPool)(VkDevice, VLAeQueryPool, const void*);
typedef void     (*PFN_vl_vkCmdResetQueryPool)(VkCommandBuffer, VLAeQueryPool, uint32_t, uint32_t);
typedef void     (*PFN_vl_vkCmdWriteTimestamp)(VkCommandBuffer, uint32_t, VLAeQueryPool, uint32_t);
typedef VkResult (*PFN_vl_vkGetQueryPoolResults)(VkDevice, VLAeQueryPool, uint32_t, uint32_t, size_t, void*, VkDeviceSize, VkFlags);
typedef void     (*PFN_vl_vkCmdCopyBuffer)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VLAeBufferCopy*);
typedef void*    (*PFN_vl_vkGetDeviceProcAddr)(VkDevice, const char*);

typedef struct {
    /* Exact Vulkan 1.0 VkPhysicalDeviceLimits prefix up to timestampPeriod */
    uint32_t maxImageDimension1D;
    uint32_t maxImageDimension2D;
    uint32_t maxImageDimension3D;
    uint32_t maxImageDimensionCube;
    uint32_t maxImageArrayLayers;
    uint32_t maxTexelBufferElements;
    uint32_t maxUniformBufferRange;
    uint32_t maxStorageBufferRange;
    uint32_t maxPushConstantsSize;
    uint32_t maxMemoryAllocationCount;
    uint32_t maxSamplerAllocationCount;
    uint64_t bufferImageGranularity;
    uint64_t sparseAddressSpaceSize;
    uint32_t maxBoundDescriptorSets;
    uint32_t maxPerStageDescriptorSamplers;
    uint32_t maxPerStageDescriptorUniformBuffers;
    uint32_t maxPerStageDescriptorStorageBuffers;
    uint32_t maxPerStageDescriptorSampledImages;
    uint32_t maxPerStageDescriptorStorageImages;
    uint32_t maxPerStageDescriptorInputAttachments;
    uint32_t maxPerStageResources;
    uint32_t maxDescriptorSetSamplers;
    uint32_t maxDescriptorSetUniformBuffers;
    uint32_t maxDescriptorSetUniformBuffersDynamic;
    uint32_t maxDescriptorSetStorageBuffers;
    uint32_t maxDescriptorSetStorageBuffersDynamic;
    uint32_t maxDescriptorSetSampledImages;
    uint32_t maxDescriptorSetStorageImages;
    uint32_t maxDescriptorSetInputAttachments;
    uint32_t maxVertexInputAttributes;
    uint32_t maxVertexInputBindings;
    uint32_t maxVertexInputAttributeOffset;
    uint32_t maxVertexInputBindingStride;
    uint32_t maxVertexOutputComponents;
    uint32_t maxTessellationGenerationLevel;
    uint32_t maxTessellationPatchSize;
    uint32_t maxTessellationControlPerVertexInputComponents;
    uint32_t maxTessellationControlPerVertexOutputComponents;
    uint32_t maxTessellationControlPerPatchOutputComponents;
    uint32_t maxTessellationControlTotalOutputComponents;
    uint32_t maxTessellationEvaluationInputComponents;
    uint32_t maxTessellationEvaluationOutputComponents;
    uint32_t maxGeometryShaderInvocations;
    uint32_t maxGeometryInputComponents;
    uint32_t maxGeometryOutputComponents;
    uint32_t maxGeometryOutputVertices;
    uint32_t maxGeometryTotalOutputComponents;
    uint32_t maxFragmentInputComponents;
    uint32_t maxFragmentOutputAttachments;
    uint32_t maxFragmentDualSrcAttachments;
    uint32_t maxFragmentCombinedOutputResources;
    uint32_t maxComputeSharedMemorySize;
    uint32_t maxComputeWorkGroupCount[3];
    uint32_t maxComputeWorkGroupInvocations;
    uint32_t maxComputeWorkGroupSize[3];
    uint32_t subPixelPrecisionBits;
    uint32_t subTexelPrecisionBits;
    uint32_t mipmapPrecisionBits;
    uint32_t maxDrawIndexedIndexValue;
    uint32_t maxDrawIndirectCount;
    float    maxSamplerLodBias;
    float    maxSamplerAnisotropy;
    uint32_t maxViewports;
    uint32_t maxViewportDimensions[2];
    float    viewportBoundsRange[2];
    uint32_t viewportSubPixelBits;
    size_t   minMemoryMapAlignment;
    uint64_t minTexelBufferOffsetAlignment;
    uint64_t minUniformBufferOffsetAlignment;
    uint64_t minStorageBufferOffsetAlignment;
    int32_t  minTexelOffset;
    uint32_t maxTexelOffset;
    int32_t  minTexelGatherOffset;
    uint32_t maxTexelGatherOffset;
    float    minInterpolationOffset;
    float    maxInterpolationOffset;
    uint32_t subPixelInterpolationOffsetBits;
    uint32_t maxFramebufferWidth;
    uint32_t maxFramebufferHeight;
    uint32_t maxFramebufferLayers;
    uint32_t framebufferColorSampleCounts;
    uint32_t framebufferDepthSampleCounts;
    uint32_t framebufferStencilSampleCounts;
    uint32_t framebufferNoAttachmentsSampleCounts;
    uint32_t maxColorAttachments;
    uint32_t sampledImageColorSampleCounts;
    uint32_t sampledImageIntegerSampleCounts;
    uint32_t sampledImageDepthSampleCounts;
    uint32_t sampledImageStencilSampleCounts;
    uint32_t storageImageSampleCounts;
    uint32_t maxSampleMaskWords;
    uint32_t timestampComputeAndGraphics;
    float    timestampPeriod;
} VLAeLimitsPrefix;

typedef struct {
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    /* [frame_slot][ping_pong] -> 4 descriptor sets for zero contention in flight! */
    VkDescriptorSet       ds[VL_AE_FRAMES][2];
    VkPipelineLayout      layout;

    VkShaderModule        quarter_mod;
    VkShaderModule        shade_mod;
    VkShaderModule        post_mod;

    VkPipeline            quarter_pipe;
    VkPipeline            shade_pipe;
    VkPipeline            post_pipe;
    int                   has_pipelines;

    uint32_t              width;
    uint32_t              height;
    uint32_t              q_width;
    uint32_t              q_height;
    uint32_t              ping_pong;
    uint32_t              frame_slot;
    int                   has_targets;

    /* Per-frame-in-flight command buffers, fences, and UBOs */
    VkCommandBuffer       cmd[VL_AE_FRAMES];
    VkFence               fence[VL_AE_FRAMES];
    VLBuffer              ubo_buf[VL_AE_FRAMES];
    int                   frame_submitted[VL_AE_FRAMES];
    int                   has_sync;

    /* Pure DEVICE_LOCAL VRAM buffers (fits inside RX 9060 XT Infinity Cache!) */
    VLBuffer              quarter_buf;
    VLBuffer              hdr_buf;
    VLBuffer              hist_buf[2];
    VLBuffer              out_rgba_dev;

    /* Optional HOST_VISIBLE staging buffer (allocated ONLY for CPU readback / --save) */
    VLBuffer              readback_buf;

    /* GPU-only swapchain blit staging image (RGBA8_UNORM, zero CPU copy) */
    VkImage               present_img;
    VkDeviceMemory        present_mem;
    uint32_t              present_w;
    uint32_t              present_h;
    int                   present_init;

    /* Hardware GPU timestamp query pool (2 timestamps per frame slot) */
    VLAeQueryPool         qpool;
    float                 timestamp_period_ns;
    int                   has_timestamps;
    PFN_vl_vkCreateQueryPool     fn_create_qpool;
    PFN_vl_vkDestroyQueryPool    fn_destroy_qpool;
    PFN_vl_vkCmdResetQueryPool   fn_reset_qpool;
    PFN_vl_vkCmdWriteTimestamp   fn_write_ts;
    PFN_vl_vkGetQueryPoolResults fn_get_qres;
    PFN_vl_vkCmdCopyBuffer       fn_copy_buf;
} VLAetherState;

static VLAetherState* vl_ae_state(VLContext* c) {
    if (!c->aether) {
        c->aether = calloc(1, sizeof(VLAetherState));
    }
    return (VLAetherState*)c->aether;
}

static void vl_ae_load_extra_fns(VLContext* c, VLAetherState* a) {
    if (a->fn_copy_buf) return;
    PFN_vl_vkGetDeviceProcAddr gdpa = (PFN_vl_vkGetDeviceProcAddr)g_vk.gipa(c->instance, "vkGetDeviceProcAddr");
    if (!gdpa) return;
    a->fn_copy_buf     = (PFN_vl_vkCmdCopyBuffer)gdpa(c->device, "vkCmdCopyBuffer");
    a->fn_create_qpool = (PFN_vl_vkCreateQueryPool)gdpa(c->device, "vkCreateQueryPool");
    a->fn_destroy_qpool= (PFN_vl_vkDestroyQueryPool)gdpa(c->device, "vkDestroyQueryPool");
    a->fn_reset_qpool  = (PFN_vl_vkCmdResetQueryPool)gdpa(c->device, "vkCmdResetQueryPool");
    a->fn_write_ts     = (PFN_vl_vkCmdWriteTimestamp)gdpa(c->device, "vkCmdWriteTimestamp");
    a->fn_get_qres     = (PFN_vl_vkGetQueryPoolResults)gdpa(c->device, "vkGetQueryPoolResults");

    VL_VkPhysicalDeviceProperties props;
    memset(&props, 0, sizeof(props));
    g_vk.vkGetPhysicalDeviceProperties(c->phys, &props);
    /* VkPhysicalDeviceLimits is 8-byte aligned right after pipelineCacheUUID (offset 296) */
    const VLAeLimitsPrefix* lim = (const VLAeLimitsPrefix*)((const uint8_t*)&props + 296u);
    if (lim->timestampPeriod > 0.0f && lim->timestampComputeAndGraphics != 0u) {
        a->timestamp_period_ns = lim->timestampPeriod;
    } else {
        a->timestamp_period_ns = 1.0f;
    }
}

static void vl_ae_destroy_present_img(VLContext* c, VLAetherState* a) {
    if (a->present_img) { g_vk.vkDestroyImage(c->device, a->present_img, NULL); a->present_img = VK_NULL_HANDLE; }
    if (a->present_mem) { g_vk.vkFreeMemory(c->device, a->present_mem, NULL); a->present_mem = VK_NULL_HANDLE; }
    a->present_w = 0;
    a->present_h = 0;
    a->present_init = 0;
}

static void vl_cleanup_aether_slot(VLContext* c) {
    VLAetherState* a = (VLAetherState*)c->aether;
    if (!a) return;
    vl_ae_destroy_present_img(c, a);
    vl_destroy_buffer(c->device, &a->quarter_buf);
    vl_destroy_buffer(c->device, &a->hdr_buf);
    vl_destroy_buffer(c->device, &a->hist_buf[0]);
    vl_destroy_buffer(c->device, &a->hist_buf[1]);
    vl_destroy_buffer(c->device, &a->out_rgba_dev);
    vl_destroy_buffer(c->device, &a->readback_buf);
    for (uint32_t i = 0u; i < VL_AE_FRAMES; i++) {
        vl_destroy_buffer(c->device, &a->ubo_buf[i]);
        if (a->fence[i]) { g_vk.vkDestroyFence(c->device, a->fence[i], NULL); a->fence[i] = VK_NULL_HANDLE; }
    }
    if (a->qpool && a->fn_destroy_qpool) {
        a->fn_destroy_qpool(c->device, a->qpool, NULL);
        a->qpool = 0;
    }
    if (a->quarter_pipe) g_vk.vkDestroyPipeline(c->device, a->quarter_pipe, NULL);
    if (a->shade_pipe)   g_vk.vkDestroyPipeline(c->device, a->shade_pipe, NULL);
    if (a->post_pipe)    g_vk.vkDestroyPipeline(c->device, a->post_pipe, NULL);
    if (a->quarter_mod)  g_vk.vkDestroyShaderModule(c->device, a->quarter_mod, NULL);
    if (a->shade_mod)    g_vk.vkDestroyShaderModule(c->device, a->shade_mod, NULL);
    if (a->post_mod)     g_vk.vkDestroyShaderModule(c->device, a->post_mod, NULL);
    if (a->layout)       g_vk.vkDestroyPipelineLayout(c->device, a->layout, NULL);
    if (a->dsl)          g_vk.vkDestroyDescriptorSetLayout(c->device, a->dsl, NULL);
    if (a->desc_pool)    g_vk.vkDestroyDescriptorPool(c->device, a->desc_pool, NULL);
    free(a);
    c->aether = NULL;
}

static int vl_ae_ensure_dev_buffer(VLContext* c, VLBuffer* b, VkDeviceSize needed, VkFlags usage) {
    if (needed == 0u) needed = 256u;
    if (b->buf != VK_NULL_HANDLE && b->size >= needed && (b->usage & usage) == usage) {
        return VL_VK_OK;
    }
    vl_destroy_buffer(c->device, b);
    VkDeviceSize alloc_sz = needed < 4096u ? 4096u : ((needed + 4095u) & ~(VkDeviceSize)4095u);
    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = alloc_sz;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (g_vk.vkCreateBuffer(c->device, &bci, NULL, &b->buf) != VK_SUCCESS) {
        vl_set_err("aether device-local vkCreateBuffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetBufferMemoryRequirements(c->device, b->buf, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) {
        mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    }
    if (mt < 0) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("aether no suitable memory type for device buffer");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &b->mem) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("aether vkAllocateMemory failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindBufferMemory(c->device, b->buf, b->mem, 0u) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("aether vkBindBufferMemory failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    b->size = alloc_sz;
    b->usage = usage;
    b->mapped = NULL;
    return VL_VK_OK;
}

static void vl_ae_cmd_barrier(VkCommandBuffer cmd, VkFlags src_stage, VkFlags dst_stage,
                              VkFlags src_access, VkFlags dst_access) {
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = src_access;
    mb.dstAccessMask = dst_access;
    g_vk.vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
}

static int vl_ae_ensure_descriptors(VLContext* c, VLAetherState* a) {
    if (a->dsl && a->layout && a->desc_pool) return VL_VK_OK;

    const uint32_t total_sets = VL_AE_FRAMES * 2u;
    VkDescriptorPoolSize pool_sizes[2] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, total_sets },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, total_sets * 5u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = total_sets;
    dpci.poolSizeCount = 2u;
    dpci.pPoolSizes = pool_sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &a->desc_pool) != VK_SUCCESS) {
        vl_set_err("aether vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[6];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0u;
    binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u;
    binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    for (uint32_t i = 1u; i <= 5u; i++) {
        binds[i].binding = i;
        binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binds[i].descriptorCount = 1u;
        binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 6u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &a->dsl) != VK_SUCCESS) {
        vl_set_err("aether vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[VL_AE_FRAMES * 2u];
    VkDescriptorSet out_sets[VL_AE_FRAMES * 2u];
    for (uint32_t i = 0u; i < total_sets; i++) set_layouts[i] = a->dsl;
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = a->desc_pool;
    dsai.descriptorSetCount = total_sets;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, out_sets) != VK_SUCCESS) {
        vl_set_err("aether vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    for (uint32_t f = 0u; f < VL_AE_FRAMES; f++) {
        a->ds[f][0] = out_sets[f * 2u + 0u];
        a->ds[f][1] = out_sets[f * 2u + 1u];
    }

    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &a->dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &a->layout) != VK_SUCCESS) {
        vl_set_err("aether vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_ae_ensure_sync(VLContext* c, VLAetherState* a) {
    if (a->has_sync) return VL_VK_OK;
    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = c->cmd_pool;
    cbai.level = 0u; /* VK_COMMAND_BUFFER_LEVEL_PRIMARY */
    cbai.commandBufferCount = VL_AE_FRAMES;
    if (g_vk.vkAllocateCommandBuffers(c->device, &cbai, a->cmd) != VK_SUCCESS) {
        vl_set_err("aether vkAllocateCommandBuffers failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    for (uint32_t i = 0u; i < VL_AE_FRAMES; i++) {
        VkFenceCreateInfo fci = {0};
        fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (g_vk.vkCreateFence(c->device, &fci, NULL, &a->fence[i]) != VK_SUCCESS) {
            vl_set_err("aether vkCreateFence failed");
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
        int rc = vl_ensure_buffer(c, &a->ubo_buf[i], VL_AE_UBO_SIZE,
                                  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        a->frame_submitted[i] = 0;
    }
    if (a->fn_create_qpool && a->fn_write_ts && a->fn_reset_qpool && a->fn_get_qres) {
        VLAeQueryPoolCreateInfo qpci = {0};
        qpci.sType = VL_AE_STYPE_QUERY_POOL_CI;
        qpci.queryType = VL_AE_QUERY_TYPE_TIMESTAMP;
        qpci.queryCount = VL_AE_FRAMES * 2u;
        if (a->fn_create_qpool(c->device, &qpci, NULL, &a->qpool) == VK_SUCCESS) {
            a->has_timestamps = 1;
        }
    }
    a->has_sync = 1;
    return VL_VK_OK;
}

static int vl_ae_ensure_targets(VLContext* c, VLAetherState* a, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u || w > VL_AE_MAX_DIM || h > VL_AE_MAX_DIM) {
        vl_set_err("aether invalid target dimensions");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (a->has_targets && a->width == w && a->height == h) return VL_VK_OK;
    g_vk.vkDeviceWaitIdle(c->device);

    uint32_t qw = (w + 3u) >> 2;
    uint32_t qh = (h + 3u) >> 2;
    if (qw == 0u) qw = 1u;
    if (qh == 0u) qh = 1u;

    VkDeviceSize q_bytes   = (VkDeviceSize)((uint64_t)qw * (uint64_t)qh * 16ULL);
    VkDeviceSize hdr_bytes = (VkDeviceSize)((uint64_t)w * (uint64_t)h * 8ULL);
    VkDeviceSize out_bytes = (VkDeviceSize)((uint64_t)w * (uint64_t)h * 4ULL);

    int rc;
    VkFlags ssbo = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if ((rc = vl_ae_ensure_dev_buffer(c, &a->quarter_buf, q_bytes, ssbo)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_dev_buffer(c, &a->hdr_buf, hdr_bytes, ssbo)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_dev_buffer(c, &a->hist_buf[0], hdr_bytes, ssbo)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_dev_buffer(c, &a->hist_buf[1], hdr_bytes, ssbo)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_dev_buffer(c, &a->out_rgba_dev, out_bytes,
                                      ssbo | VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) != VL_VK_OK) return rc;

    a->width = w;
    a->height = h;
    a->q_width = qw;
    a->q_height = qh;
    a->ping_pong = 0u;
    a->has_targets = 1;

    /* Update all [frame_slot][ping_pong] descriptor sets */
    for (uint32_t f = 0u; f < VL_AE_FRAMES; f++) {
        for (uint32_t s = 0u; s < 2u; s++) {
            uint32_t prev_i = s;
            uint32_t next_i = s ^ 1u;
            VkDescriptorBufferInfo bi[6] = {
                { a->ubo_buf[f].buf,       0, VL_AE_UBO_SIZE },
                { a->quarter_buf.buf,      0, q_bytes },
                { a->hdr_buf.buf,          0, hdr_bytes },
                { a->hist_buf[prev_i].buf, 0, hdr_bytes },
                { a->hist_buf[next_i].buf, 0, hdr_bytes },
                { a->out_rgba_dev.buf,     0, out_bytes },
            };
            VkWriteDescriptorSet ws[6];
            memset(ws, 0, sizeof(ws));
            for (uint32_t i = 0u; i < 6u; i++) {
                ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                ws[i].dstSet = a->ds[f][s];
                ws[i].dstBinding = i;
                ws[i].descriptorCount = 1u;
                ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                ws[i].pBufferInfo = &bi[i];
            }
            g_vk.vkUpdateDescriptorSets(c->device, 6u, ws, 0u, NULL);
        }
    }
    return VL_VK_OK;
}

static int vl_ae_ensure_present_img(VLContext* c, VLAetherState* a, uint32_t w, uint32_t h) {
    if (a->present_img && a->present_w == w && a->present_h == h) return VL_VK_OK;
    vl_ae_destroy_present_img(c, a);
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
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &a->present_img) != VK_SUCCESS) {
        vl_set_err("aether present vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, a->present_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) {
        vl_ae_destroy_present_img(c, a);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &a->present_mem) != VK_SUCCESS) {
        vl_ae_destroy_present_img(c, a);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindImageMemory(c->device, a->present_img, a->present_mem, 0u) != VK_SUCCESS) {
        vl_ae_destroy_present_img(c, a);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    a->present_w = w;
    a->present_h = h;
    a->present_init = 0;
    return VL_VK_OK;
}

static void vl_ae_record_dispatches(VLAetherState* a, VkCommandBuffer cmd,
                                    uint32_t slot, uint32_t pp, int with_ts) {
    if (with_ts && a->has_timestamps) {
        a->fn_reset_qpool(cmd, a->qpool, slot * 2u, 2u);
        a->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, a->qpool, slot * 2u);
    }

    uint32_t qgx = (a->q_width + 7u) >> 3;
    uint32_t qgy = (a->q_height + 7u) >> 3;
    uint32_t fgx = (a->width + 7u) >> 3;
    uint32_t fgy = (a->height + 7u) >> 3;

    /* Pass 1: Quarter-res conservative cone-march */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, a->quarter_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, a->layout, 0u, 1u, &a->ds[slot][pp], 0u, NULL);
    g_vk.vkCmdDispatch(cmd, qgx, qgy, 1u);

    vl_ae_cmd_barrier(cmd,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_ACCESS_SHADER_WRITE_BIT,
                      VK_ACCESS_SHADER_READ_BIT);

    /* Pass 2: Full-res exact sub-mm convergence + AAA shading */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, a->shade_pipe);
    g_vk.vkCmdDispatch(cmd, fgx, fgy, 1u);

    vl_ae_cmd_barrier(cmd,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_ACCESS_SHADER_WRITE_BIT,
                      VK_ACCESS_SHADER_READ_BIT);

    /* Pass 3: TAA + CAS + AgX -> out_rgba_dev */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, a->post_pipe);
    g_vk.vkCmdDispatch(cmd, fgx, fgy, 1u);

    if (with_ts && a->has_timestamps) {
        a->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, a->qpool, slot * 2u + 1u);
    }
}

static int vl_ae_make_pipe(VLContext* c, VkPipelineLayout layout, VkShaderModule mod, VkPipeline* out) {
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = mod;
    cpci.stage.pName = "main";
    cpci.layout = layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, out) != VK_SUCCESS) {
        vl_set_err("aether vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_set_prefer_immediate(uint64_t win_handle, uint32_t enable) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    VLContext* c = vl_get_ctx(w->ctx_handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    int want = enable ? 1 : 0;
    if (w->prefer_immediate != want) {
        w->prefer_immediate = want;
        w->vsync = 0;
        return vl_create_swapchain_resources(c, w);
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_aether_pipelines(uint64_t handle,
                                   const uint8_t* q_spv, uint32_t q_len,
                                   const uint8_t* s_spv, uint32_t s_len,
                                   const uint8_t* p_spv, uint32_t p_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!q_spv || !s_spv || !p_spv) {
        vl_set_err("null SPIR-V pointer passed to vl_vk_set_aether_pipelines");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLAetherState* a = vl_ae_state(c);
    if (!a) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_ae_load_extra_fns(c, a);
    g_vk.vkDeviceWaitIdle(c->device);

    int rc;
    if ((rc = vl_ae_ensure_descriptors(c, a)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_sync(c, a)) != VL_VK_OK) return rc;

    VkShaderModule qm = VK_NULL_HANDLE, sm = VK_NULL_HANDLE, pm = VK_NULL_HANDLE;
    VkPipeline qp = VK_NULL_HANDLE, sp = VK_NULL_HANDLE, pp = VK_NULL_HANDLE;
    if ((rc = vl_create_shader_mod(c->device, q_spv, q_len, &qm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, s_spv, s_len, &sm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, p_spv, p_len, &pm)) != VL_VK_OK) goto fail;
    if ((rc = vl_ae_make_pipe(c, a->layout, qm, &qp)) != VL_VK_OK) goto fail;
    if ((rc = vl_ae_make_pipe(c, a->layout, sm, &sp)) != VL_VK_OK) goto fail;
    if ((rc = vl_ae_make_pipe(c, a->layout, pm, &pp)) != VL_VK_OK) goto fail;

    if (a->quarter_pipe) g_vk.vkDestroyPipeline(c->device, a->quarter_pipe, NULL);
    if (a->shade_pipe)   g_vk.vkDestroyPipeline(c->device, a->shade_pipe, NULL);
    if (a->post_pipe)    g_vk.vkDestroyPipeline(c->device, a->post_pipe, NULL);
    if (a->quarter_mod)  g_vk.vkDestroyShaderModule(c->device, a->quarter_mod, NULL);
    if (a->shade_mod)    g_vk.vkDestroyShaderModule(c->device, a->shade_mod, NULL);
    if (a->post_mod)     g_vk.vkDestroyShaderModule(c->device, a->post_mod, NULL);

    a->quarter_mod = qm; a->quarter_pipe = qp;
    a->shade_mod   = sm; a->shade_pipe   = sp;
    a->post_mod    = pm; a->post_pipe    = pp;
    a->has_pipelines = 1;
    return VL_VK_OK;

fail:
    if (qp) g_vk.vkDestroyPipeline(c->device, qp, NULL);
    if (sp) g_vk.vkDestroyPipeline(c->device, sp, NULL);
    if (pp) g_vk.vkDestroyPipeline(c->device, pp, NULL);
    if (qm) g_vk.vkDestroyShaderModule(c->device, qm, NULL);
    if (sm) g_vk.vkDestroyShaderModule(c->device, sm, NULL);
    if (pm) g_vk.vkDestroyShaderModule(c->device, pm, NULL);
    return rc;
}

int32_t vl_vk_render_aether_frame(uint64_t handle,
                                  const uint8_t* ubo_256b, uint32_t ubo_len,
                                  uint8_t* out_rgba, uint32_t out_rgba_len,
                                  VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLAetherState* a = vl_ae_state(c);
    if (!a || !a->has_pipelines) {
        vl_set_err("aether pipelines not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_AE_UBO_SIZE) {
        vl_set_err("aether UBO too small (need 256 bytes)");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16);
    uint32_t w = hdr4[0], h = hdr4[1];
    uint64_t need_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < need_bytes) {
        vl_set_err("aether output RGBA buffer too small");
        return VL_VK_ERR_INVALID_ARG;
    }

    int rc = vl_ae_ensure_targets(c, a, w, h);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &a->readback_buf, (VkDeviceSize)need_bytes,
                          VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = a->frame_slot;
    g_vk.vkWaitForFences(c->device, 1u, &a->fence[slot], VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &a->fence[slot]);
    memcpy(a->ubo_buf[slot].mapped, ubo_256b, VL_AE_UBO_SIZE);

    uint64_t t0 = vl_now_us();
    VkCommandBuffer cmd = a->cmd[slot];
    g_vk.vkResetCommandBuffer(cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(cmd, &bi);

    vl_ae_record_dispatches(a, cmd, slot, a->ping_pong, 1);

    vl_ae_cmd_barrier(cmd,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,
                      VK_ACCESS_SHADER_WRITE_BIT,
                      VK_ACCESS_TRANSFER_READ_BIT);
    if (a->fn_copy_buf) {
        VLAeBufferCopy cp = { 0, 0, (VkDeviceSize)need_bytes };
        a->fn_copy_buf(cmd, a->out_rgba_dev.buf, a->readback_buf.buf, 1u, &cp);
    }
    vl_ae_cmd_barrier(cmd,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,
                      VK_PIPELINE_STAGE_HOST_BIT,
                      VK_ACCESS_TRANSFER_WRITE_BIT,
                      VK_ACCESS_HOST_READ_BIT);

    if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &cmd;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, a->fence[slot]) != VK_SUCCESS) {
        vl_set_err("aether render vkQueueSubmit failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkWaitForFences(c->device, 1u, &a->fence[slot], VK_TRUE, UINT64_MAX);
    uint64_t wall_us = vl_now_us() - t0;

    uint64_t gpu_us = wall_us;
    if (a->has_timestamps) {
        uint64_t ts[2] = {0, 0};
        if (a->fn_get_qres(c->device, a->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                           VL_AE_QUERY_RESULT_64_BIT | VL_AE_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS) {
            if (ts[1] > ts[0]) {
                gpu_us = (uint64_t)((double)(ts[1] - ts[0]) * (double)a->timestamp_period_ns / 1000.0);
            }
        }
    }

    memcpy(out_rgba, a->readback_buf.mapped, (size_t)need_bytes);
    a->ping_pong ^= 1u;
    a->frame_slot = (slot + 1u) % VL_AE_FRAMES;

    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 3u;
        st.gpu_time_us = gpu_us;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_bench_aether(uint64_t handle,
                           const uint8_t* ubo_256b, uint32_t ubo_len,
                           uint32_t warmup_frames, uint32_t bench_frames,
                           uint64_t* out_gpu_avg_us,
                           uint64_t* out_wall_avg_us,
                           uint64_t* out_fps_x100) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLAetherState* a = vl_ae_state(c);
    if (!a || !a->has_pipelines) {
        vl_set_err("aether pipelines not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_AE_UBO_SIZE || bench_frames == 0u) {
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16);
    int rc = vl_ae_ensure_targets(c, a, hdr4[0], hdr4[1]);
    if (rc != VL_VK_OK) return rc;

    /* Zero CPU readback, 2 frames in flight, GPU timestamp query accumulation */
    uint8_t local_ubo[VL_AE_UBO_SIZE];
    memcpy(local_ubo, ubo_256b, VL_AE_UBO_SIZE);

    uint32_t total = warmup_frames + bench_frames;
    uint64_t gpu_sum_ns = 0ULL;
    uint32_t gpu_samples = 0u;
    uint64_t t_bench_start = 0ULL;

    for (uint32_t i = 0u; i < total; i++) {
        if (i == warmup_frames) {
            g_vk.vkDeviceWaitIdle(c->device);
            t_bench_start = vl_now_us();
        }
        uint32_t slot = a->frame_slot;
        g_vk.vkWaitForFences(c->device, 1u, &a->fence[slot], VK_TRUE, UINT64_MAX);
        if (a->has_timestamps && a->frame_submitted[slot] && i >= warmup_frames + VL_AE_FRAMES) {
            uint64_t ts[2] = {0, 0};
            if (a->fn_get_qres(c->device, a->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                               VL_AE_QUERY_RESULT_64_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)a->timestamp_period_ns);
                gpu_samples++;
            }
        }
        g_vk.vkResetFences(c->device, 1u, &a->fence[slot]);

        /* Update frame_idx inside UBO slot [10].z (byte offset 168) */
        memcpy(local_ubo + 168u, &i, 4u);
        memcpy(a->ubo_buf[slot].mapped, local_ubo, VL_AE_UBO_SIZE);

        VkCommandBuffer cmd = a->cmd[slot];
        g_vk.vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        g_vk.vkBeginCommandBuffer(cmd, &bi);
        vl_ae_record_dispatches(a, cmd, slot, a->ping_pong, 1);
        if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &cmd;
        if (g_vk.vkQueueSubmit(c->queue, 1u, &si, a->fence[slot]) != VK_SUCCESS) {
            vl_set_err("aether bench vkQueueSubmit failed");
            return VL_VK_ERR_INTERNAL;
        }
        a->frame_submitted[slot] = 1;
        a->ping_pong ^= 1u;
        a->frame_slot = (slot + 1u) % VL_AE_FRAMES;
    }

    g_vk.vkDeviceWaitIdle(c->device);
    uint64_t wall_total_us = vl_now_us() - t_bench_start;
    if (a->has_timestamps) {
        for (uint32_t s = 0u; s < VL_AE_FRAMES; s++) {
            if (a->frame_submitted[s]) {
                uint64_t ts[2] = {0, 0};
                if (a->fn_get_qres(c->device, a->qpool, s * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                                   VL_AE_QUERY_RESULT_64_BIT | VL_AE_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                    gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)a->timestamp_period_ns);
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

int32_t vl_vk_window_present_aether_frame(uint64_t handle, uint64_t win_handle,
                                          const uint8_t* ubo_256b, uint32_t ubo_len,
                                          VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    VLAetherState* a = vl_ae_state(c);
    if (!a || !a->has_pipelines) {
        vl_set_err("aether pipelines not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_AE_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;

    uint32_t hdr4[4];
    memcpy(hdr4, ubo_256b, 16);
    uint32_t w = hdr4[0], h = hdr4[1];
    int rc;
    if ((rc = vl_ae_ensure_targets(c, a, w, h)) != VL_VK_OK) return rc;
    if ((rc = vl_ae_ensure_present_img(c, a, w, h)) != VL_VK_OK) return rc;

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
    if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) {
        vl_set_err("aether vkAcquireNextImageKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    uint64_t t0 = vl_now_us();
    g_vk.vkWaitForFences(c->device, 1u, &win->sc_fence, VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &win->sc_fence);

    uint32_t slot = a->frame_slot;
    memcpy(a->ubo_buf[slot].mapped, ubo_256b, VL_AE_UBO_SIZE);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi);

    vl_ae_record_dispatches(a, win->sc_cmd, slot, a->ping_pong, 0);

    /* Direct GPU-to-GPU copy -> blit to swapchain (zero CPU readback!) */
    VkImageMemoryBarrier ib[2];
    memset(ib, 0, sizeof(ib));
    ib[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib[0].srcAccessMask = a->present_init ? VK_ACCESS_TRANSFER_READ_BIT : 0u;
    ib[0].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ib[0].oldLayout = a->present_init ? VK_IMAGE_LAYOUT_TRANSFER_SRC : VK_IMAGE_LAYOUT_UNDEFINED;
    ib[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    ib[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib[0].image = a->present_img;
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
    g_vk.vkCmdCopyBufferToImage(win->sc_cmd, a->out_rgba_dev.buf, a->present_img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier sb = {0};
    sb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    sb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    sb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    sb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    sb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    sb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    sb.image = a->present_img;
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
                        a->present_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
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
    a->present_init = 1;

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
        vl_set_err("aether window vkQueueSubmit failed");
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
        vl_set_err("aether vkQueuePresentKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    a->ping_pong ^= 1u;
    a->frame_slot = (slot + 1u) % VL_AE_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 3u;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}
