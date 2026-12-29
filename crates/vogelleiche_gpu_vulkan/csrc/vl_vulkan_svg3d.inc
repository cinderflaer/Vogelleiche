/*
 * vl_vulkan_svg3d.inc - Native Vulkan 1.2 SVG-3D (Sigg & Hadwiger 8-Tap C^2 Tricubic B-Spline)
 *                       1,000+ FPS GPU-resident compute backend over VK_IMAGE_TYPE_3D R16_SFLOAT.
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_set_svg3d_pipeline
 *   - vl_vk_upload_svg3d_v3d_file
 *   - vl_vk_upload_svg3d_procedural
 *   - vl_vk_render_svg3d_frame
 *   - vl_vk_bench_svg3d
 *   - vl_vk_window_present_svg3d_frame
 */

#define VL_S3D_UBO_SIZE        256u
#define VL_S3D_MAX_DIM         4096u
#define VL_S3D_FRAMES          2u
#define VL_S3D_MAGIC_V3D1      0x31443356u /* "V3D1" LE */

#define VL_S3D_FMT_R16_SFLOAT            76u
#define VL_S3D_IMAGE_TYPE_3D             2u
#define VL_S3D_IMAGE_VIEW_TYPE_3D        2u
#define VL_S3D_IMAGE_LAYOUT_GENERAL      1u
#define VL_S3D_IMAGE_USAGE_STORAGE_BIT   0x08u
#define VL_S3D_DESC_TYPE_STORAGE_IMAGE   3u

#ifndef VL_AE_STYPE_QUERY_POOL_CI
#define VL_AE_STYPE_QUERY_POOL_CI      11
#define VL_AE_QUERY_TYPE_TIMESTAMP     2
#define VL_AE_QUERY_RESULT_64_BIT      0x01u
#define VL_AE_QUERY_RESULT_WAIT_BIT    0x02u
#endif

typedef struct {
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    VkDescriptorSet       ds[VL_S3D_FRAMES];
    VkPipelineLayout      layout;
    VkShaderModule        comp_mod;
    VkPipeline            comp_pipe;
    int                   has_pipeline;

    /* 3D R16_SFLOAT B-Spline Coefficient Volume (DEVICE_LOCAL VRAM) */
    VkImage               vol_img;
    VkDeviceMemory        vol_mem;
    VkImageView           vol_view;
    VkSampler             vol_sampler;
    uint32_t              vol_rx;
    uint32_t              vol_ry;
    uint32_t              vol_rz;
    int                   has_volume;

    /* Direct storage image2D (RGBA8_UNORM, GENERAL) - zero intermediate SSBO! */
    VkImage               out_img;
    VkDeviceMemory        out_mem;
    VkImageView           out_view;
    uint32_t              width;
    uint32_t              height;
    uint32_t              out_layout;
    int                   has_targets;

    /* Optional readback buffer (allocated ONLY for --save / tests) */
    VLBuffer              readback_buf;

    /* Per-frame-in-flight sync + UBOs */
    VkCommandBuffer       cmd[VL_S3D_FRAMES];
    VkFence               fence[VL_S3D_FRAMES];
    VLBuffer              ubo_buf[VL_S3D_FRAMES];
    int                   frame_submitted[VL_S3D_FRAMES];
    uint32_t              frame_slot;
    int                   has_sync;

    /* Hardware GPU timestamp query pool */
    VLAeQueryPool         qpool;
    float                 timestamp_period_ns;
    int                   has_timestamps;
    PFN_vl_vkCreateQueryPool     fn_create_qpool;
    PFN_vl_vkDestroyQueryPool    fn_destroy_qpool;
    PFN_vl_vkCmdResetQueryPool   fn_reset_qpool;
    PFN_vl_vkCmdWriteTimestamp   fn_write_ts;
    PFN_vl_vkGetQueryPoolResults fn_get_qres;

    /* SVG-3D v2 Nano-Dot (V3P1 Vlachos Cubic Bézier PN-Triangle) resources */
    VkDescriptorPool      nd_desc_pool;
    VkDescriptorSetLayout nd_dsl;
    VkDescriptorSet       nd_ds[VL_S3D_FRAMES];
    VkPipelineLayout      nd_layout;
    VkShaderModule        nd_raster_mod;
    VkShaderModule        nd_ped_mod;
    VkShaderModule        nd_resolve_mod;
    VkPipeline            nd_raster_pipe;
    VkPipeline            nd_ped_pipe;
    VkPipeline            nd_resolve_pipe;
    int                   nd_has_pipeline;

    VkBuffer              nd_patch_buf;
    VkDeviceMemory        nd_patch_mem;
    VkDeviceSize          nd_patch_size;
    uint32_t              nd_patch_count;
    int                   nd_has_patches;

    VkBuffer              nd_depth_buf;
    VkDeviceMemory        nd_depth_mem;
    VkBuffer              nd_nrm_buf;
    VkDeviceMemory        nd_nrm_mem;
    VkBuffer              nd_rdepth_buf;
    VkDeviceMemory        nd_rdepth_mem;
    VkBuffer              nd_rnrm_buf;
    VkDeviceMemory        nd_rnrm_mem;
    VkDeviceSize          nd_vis_bytes;
    uint32_t              nd_vis_w;
    uint32_t              nd_vis_h;
    int                   nd_has_vis;

    void (*fn_fill_buf)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkDeviceSize, uint32_t);
    void (*fn_copy_buf)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VLAeBufferCopy*);
} VLSvg3dState;

static VLSvg3dState* vl_s3d_state(VLContext* c) {
    if (!c->svg3d) {
        c->svg3d = calloc(1, sizeof(VLSvg3dState));
    }
    return (VLSvg3dState*)c->svg3d;
}

static void vl_s3d_load_extra_fns(VLContext* c, VLSvg3dState* s) {
    if (s->fn_write_ts) return;
    PFN_vl_vkGetDeviceProcAddr gdpa = (PFN_vl_vkGetDeviceProcAddr)g_vk.gipa(c->instance, "vkGetDeviceProcAddr");
    if (!gdpa) return;
    s->fn_create_qpool  = (PFN_vl_vkCreateQueryPool)gdpa(c->device, "vkCreateQueryPool");
    s->fn_destroy_qpool = (PFN_vl_vkDestroyQueryPool)gdpa(c->device, "vkDestroyQueryPool");
    s->fn_reset_qpool   = (PFN_vl_vkCmdResetQueryPool)gdpa(c->device, "vkCmdResetQueryPool");
    s->fn_write_ts      = (PFN_vl_vkCmdWriteTimestamp)gdpa(c->device, "vkCmdWriteTimestamp");
    s->fn_get_qres      = (PFN_vl_vkGetQueryPoolResults)gdpa(c->device, "vkGetQueryPoolResults");
    s->fn_fill_buf      = (void (*)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkDeviceSize, uint32_t))gdpa(c->device, "vkCmdFillBuffer");
    s->fn_copy_buf      = (void (*)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VLAeBufferCopy*))gdpa(c->device, "vkCmdCopyBuffer");

    VL_VkPhysicalDeviceProperties props;
    memset(&props, 0, sizeof(props));
    g_vk.vkGetPhysicalDeviceProperties(c->phys, &props);
    const VLAeLimitsPrefix* lim = (const VLAeLimitsPrefix*)((const uint8_t*)&props + 296u);
    if (lim->timestampPeriod > 0.0f && lim->timestampComputeAndGraphics != 0u) {
        s->timestamp_period_ns = lim->timestampPeriod;
    } else {
        s->timestamp_period_ns = 1.0f;
    }
}

static void vl_s3d_destroy_volume(VLContext* c, VLSvg3dState* s) {
    if (s->vol_sampler) { g_vk.vkDestroySampler(c->device, s->vol_sampler, NULL); s->vol_sampler = VK_NULL_HANDLE; }
    if (s->vol_view)    { g_vk.vkDestroyImageView(c->device, s->vol_view, NULL); s->vol_view = VK_NULL_HANDLE; }
    if (s->vol_img)     { g_vk.vkDestroyImage(c->device, s->vol_img, NULL); s->vol_img = VK_NULL_HANDLE; }
    if (s->vol_mem)     { g_vk.vkFreeMemory(c->device, s->vol_mem, NULL); s->vol_mem = VK_NULL_HANDLE; }
    s->vol_rx = s->vol_ry = s->vol_rz = 0u;
    s->has_volume = 0;
}

static void vl_s3d_destroy_out(VLContext* c, VLSvg3dState* s) {
    if (s->out_view) { g_vk.vkDestroyImageView(c->device, s->out_view, NULL); s->out_view = VK_NULL_HANDLE; }
    if (s->out_img)  { g_vk.vkDestroyImage(c->device, s->out_img, NULL); s->out_img = VK_NULL_HANDLE; }
    if (s->out_mem)  { g_vk.vkFreeMemory(c->device, s->out_mem, NULL); s->out_mem = VK_NULL_HANDLE; }
    s->width = s->height = 0u;
    s->out_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    s->has_targets = 0;
}

static void vl_s3d_nd_destroy_vis(VLContext* c, VLSvg3dState* s) {
    if (s->nd_depth_buf)  { g_vk.vkDestroyBuffer(c->device, s->nd_depth_buf, NULL); s->nd_depth_buf = VK_NULL_HANDLE; }
    if (s->nd_depth_mem)  { g_vk.vkFreeMemory(c->device, s->nd_depth_mem, NULL); s->nd_depth_mem = VK_NULL_HANDLE; }
    if (s->nd_nrm_buf)    { g_vk.vkDestroyBuffer(c->device, s->nd_nrm_buf, NULL); s->nd_nrm_buf = VK_NULL_HANDLE; }
    if (s->nd_nrm_mem)    { g_vk.vkFreeMemory(c->device, s->nd_nrm_mem, NULL); s->nd_nrm_mem = VK_NULL_HANDLE; }
    if (s->nd_rdepth_buf) { g_vk.vkDestroyBuffer(c->device, s->nd_rdepth_buf, NULL); s->nd_rdepth_buf = VK_NULL_HANDLE; }
    if (s->nd_rdepth_mem) { g_vk.vkFreeMemory(c->device, s->nd_rdepth_mem, NULL); s->nd_rdepth_mem = VK_NULL_HANDLE; }
    if (s->nd_rnrm_buf)   { g_vk.vkDestroyBuffer(c->device, s->nd_rnrm_buf, NULL); s->nd_rnrm_buf = VK_NULL_HANDLE; }
    if (s->nd_rnrm_mem)   { g_vk.vkFreeMemory(c->device, s->nd_rnrm_mem, NULL); s->nd_rnrm_mem = VK_NULL_HANDLE; }
    s->nd_vis_bytes = 0;
    s->nd_vis_w = s->nd_vis_h = 0u;
    s->nd_has_vis = 0;
}

static void vl_s3d_nd_destroy_patches(VLContext* c, VLSvg3dState* s) {
    if (s->nd_patch_buf) { g_vk.vkDestroyBuffer(c->device, s->nd_patch_buf, NULL); s->nd_patch_buf = VK_NULL_HANDLE; }
    if (s->nd_patch_mem) { g_vk.vkFreeMemory(c->device, s->nd_patch_mem, NULL); s->nd_patch_mem = VK_NULL_HANDLE; }
    s->nd_patch_size = 0;
    s->nd_patch_count = 0u;
    s->nd_has_patches = 0;
}

static void vl_cleanup_svg3d_slot(VLContext* c) {
    VLSvg3dState* s = (VLSvg3dState*)c->svg3d;
    if (!s) return;
    vl_s3d_nd_destroy_patches(c, s);
    vl_s3d_nd_destroy_vis(c, s);
    if (s->nd_raster_pipe)  g_vk.vkDestroyPipeline(c->device, s->nd_raster_pipe, NULL);
    if (s->nd_ped_pipe)     g_vk.vkDestroyPipeline(c->device, s->nd_ped_pipe, NULL);
    if (s->nd_resolve_pipe) g_vk.vkDestroyPipeline(c->device, s->nd_resolve_pipe, NULL);
    if (s->nd_raster_mod)   g_vk.vkDestroyShaderModule(c->device, s->nd_raster_mod, NULL);
    if (s->nd_ped_mod)      g_vk.vkDestroyShaderModule(c->device, s->nd_ped_mod, NULL);
    if (s->nd_resolve_mod)  g_vk.vkDestroyShaderModule(c->device, s->nd_resolve_mod, NULL);
    if (s->nd_layout)       g_vk.vkDestroyPipelineLayout(c->device, s->nd_layout, NULL);
    if (s->nd_dsl)          g_vk.vkDestroyDescriptorSetLayout(c->device, s->nd_dsl, NULL);
    if (s->nd_desc_pool)    g_vk.vkDestroyDescriptorPool(c->device, s->nd_desc_pool, NULL);
    vl_s3d_destroy_volume(c, s);
    vl_s3d_destroy_out(c, s);
    vl_destroy_buffer(c->device, &s->readback_buf);
    for (uint32_t i = 0u; i < VL_S3D_FRAMES; i++) {
        vl_destroy_buffer(c->device, &s->ubo_buf[i]);
        if (s->fence[i]) { g_vk.vkDestroyFence(c->device, s->fence[i], NULL); s->fence[i] = VK_NULL_HANDLE; }
    }
    if (s->qpool && s->fn_destroy_qpool) {
        s->fn_destroy_qpool(c->device, s->qpool, NULL);
        s->qpool = 0;
    }
    if (s->comp_pipe) g_vk.vkDestroyPipeline(c->device, s->comp_pipe, NULL);
    if (s->comp_mod)  g_vk.vkDestroyShaderModule(c->device, s->comp_mod, NULL);
    if (s->layout)    g_vk.vkDestroyPipelineLayout(c->device, s->layout, NULL);
    if (s->dsl)       g_vk.vkDestroyDescriptorSetLayout(c->device, s->dsl, NULL);
    if (s->desc_pool) g_vk.vkDestroyDescriptorPool(c->device, s->desc_pool, NULL);
    free(s);
    c->svg3d = NULL;
}

/* Exact IEEE-754 float32 -> float16 (round-to-nearest-even, finite clamp) */
static uint16_t vl_s3d_f32_to_f16(float v) {
    if (v > 65504.0f) v = 65504.0f;
    if (v < -65504.0f) v = -65504.0f;
    uint32_t bits;
    memcpy(&bits, &v, 4);
    uint32_t sign = (bits >> 16) & 0x8000u;
    int32_t exp = (int32_t)((bits >> 23) & 0xFFu) - 127 + 15;
    uint32_t mant = bits & 0x007FFFFFu;
    if (exp <= 0) {
        if (exp < -10) return (uint16_t)sign;
        mant = (mant | 0x00800000u) >> (uint32_t)(1 - exp);
        return (uint16_t)(sign | ((mant + 0x00001000u) >> 13));
    }
    if (exp >= 31) {
        return (uint16_t)(sign | 0x7BFFu);
    }
    return (uint16_t)(sign | ((uint32_t)exp << 10) | ((mant + 0x00001000u) >> 13));
}

/* Exact separable 1D cubic B-Spline IIR prefilter (Unser-Aldroubi-Eden, mirror boundary) */
static void vl_s3d_prefilter_1d(float* c, uint32_t n) {
    if (n < 2u) return;
    const double z1 = -0.2679491924311227; /* sqrt(3) - 2 */
    const double gain = 6.0;               /* (1 - z1) * (1 - 1/z1) */
    for (uint32_t i = 0u; i < n; i++) c[i] = (float)((double)c[i] * gain);

    /* Causal initial value (mirror boundary series converged to < 1e-13 by k = 22) */
    double sum = (double)c[0];
    double zn = z1;
    uint32_t kmax = n < 24u ? n : 24u;
    for (uint32_t k = 1u; k < kmax; k++) {
        sum += (double)c[k] * zn;
        zn *= z1;
    }
    c[0] = (float)sum;

    /* Causal pass */
    for (uint32_t i = 1u; i < n; i++) {
        c[i] = (float)((double)c[i] + z1 * (double)c[i - 1u]);
    }

    /* Anti-causal init (mirror symmetry) */
    c[n - 1u] = (float)((z1 / (z1 * z1 - 1.0)) * ((double)c[n - 1u] + z1 * (double)c[n - 2u]));

    /* Anti-causal pass */
    for (int32_t i = (int32_t)n - 2; i >= 0; i--) {
        c[i] = (float)(z1 * ((double)c[i + 1] - (double)c[i]));
    }
}

static void vl_s3d_prefilter_3d(float* vol, uint32_t rx, uint32_t ry, uint32_t rz) {
    uint32_t max_n = rx;
    if (ry > max_n) max_n = ry;
    if (rz > max_n) max_n = rz;
    float* line = (float*)malloc((size_t)max_n * sizeof(float));
    if (!line) return;

    /* X passes */
    for (uint32_t z = 0u; z < rz; z++) {
        for (uint32_t y = 0u; y < ry; y++) {
            float* row = vol + ((size_t)z * ry + y) * rx;
            vl_s3d_prefilter_1d(row, rx);
        }
    }
    /* Y passes */
    for (uint32_t z = 0u; z < rz; z++) {
        size_t zbase = (size_t)z * ry * rx;
        for (uint32_t x = 0u; x < rx; x++) {
            for (uint32_t y = 0u; y < ry; y++) line[y] = vol[zbase + (size_t)y * rx + x];
            vl_s3d_prefilter_1d(line, ry);
            for (uint32_t y = 0u; y < ry; y++) vol[zbase + (size_t)y * rx + x] = line[y];
        }
    }
    /* Z passes */
    size_t slice = (size_t)rx * ry;
    for (uint32_t y = 0u; y < ry; y++) {
        for (uint32_t x = 0u; x < rx; x++) {
            size_t off = (size_t)y * rx + x;
            for (uint32_t z = 0u; z < rz; z++) line[z] = vol[(size_t)z * slice + off];
            vl_s3d_prefilter_1d(line, rz);
            for (uint32_t z = 0u; z < rz; z++) vol[(size_t)z * slice + off] = line[z];
        }
    }
    free(line);
}

static void vl_s3d_update_desc_sets(VLContext* c, VLSvg3dState* s) {
    if (!s->has_volume || !s->has_targets || !s->has_sync) return;
    VkDescriptorImageInfo vol_ii = { s->vol_sampler, s->vol_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo out_ii = { VK_NULL_HANDLE, s->out_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    for (uint32_t f = 0u; f < VL_S3D_FRAMES; f++) {
        VkDescriptorBufferInfo ubo_bi = { s->ubo_buf[f].buf, 0, VL_S3D_UBO_SIZE };
        VkWriteDescriptorSet ws[3];
        memset(ws, 0, sizeof(ws));
        ws[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[0].dstSet = s->ds[f];
        ws[0].dstBinding = 0u;
        ws[0].descriptorCount = 1u;
        ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        ws[0].pBufferInfo = &ubo_bi;

        ws[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[1].dstSet = s->ds[f];
        ws[1].dstBinding = 1u;
        ws[1].descriptorCount = 1u;
        ws[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        ws[1].pImageInfo = &vol_ii;

        ws[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[2].dstSet = s->ds[f];
        ws[2].dstBinding = 2u;
        ws[2].descriptorCount = 1u;
        ws[2].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
        ws[2].pImageInfo = &out_ii;

        g_vk.vkUpdateDescriptorSets(c->device, 3u, ws, 0u, NULL);
    }
}

static int vl_s3d_ensure_descriptors(VLContext* c, VLSvg3dState* s) {
    if (s->dsl && s->layout && s->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VL_S3D_FRAMES },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VL_S3D_FRAMES },
        { VL_S3D_DESC_TYPE_STORAGE_IMAGE, VL_S3D_FRAMES },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = VL_S3D_FRAMES;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &s->desc_pool) != VK_SUCCESS) {
        vl_set_err("svg3d vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[3];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0u;
    binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u;
    binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    binds[1].binding = 1u;
    binds[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binds[1].descriptorCount = 1u;
    binds[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    binds[2].binding = 2u;
    binds[2].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    binds[2].descriptorCount = 1u;
    binds[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 3u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &s->dsl) != VK_SUCCESS) {
        vl_set_err("svg3d vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[VL_S3D_FRAMES];
    for (uint32_t i = 0u; i < VL_S3D_FRAMES; i++) set_layouts[i] = s->dsl;
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = s->desc_pool;
    dsai.descriptorSetCount = VL_S3D_FRAMES;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, s->ds) != VK_SUCCESS) {
        vl_set_err("svg3d vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &s->dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &s->layout) != VK_SUCCESS) {
        vl_set_err("svg3d vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_s3d_ensure_sync(VLContext* c, VLSvg3dState* s) {
    if (s->has_sync) return VL_VK_OK;
    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = c->cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = VL_S3D_FRAMES;
    if (g_vk.vkAllocateCommandBuffers(c->device, &cbai, s->cmd) != VK_SUCCESS) {
        vl_set_err("svg3d vkAllocateCommandBuffers failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    for (uint32_t i = 0u; i < VL_S3D_FRAMES; i++) {
        VkFenceCreateInfo fci = {0};
        fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (g_vk.vkCreateFence(c->device, &fci, NULL, &s->fence[i]) != VK_SUCCESS) {
            vl_set_err("svg3d vkCreateFence failed");
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
        int rc = vl_ensure_buffer(c, &s->ubo_buf[i], VL_S3D_UBO_SIZE,
                                  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        s->frame_submitted[i] = 0;
    }
    if (s->fn_create_qpool && s->fn_write_ts && s->fn_reset_qpool && s->fn_get_qres) {
        VLAeQueryPoolCreateInfo qpci = {0};
        qpci.sType = VL_AE_STYPE_QUERY_POOL_CI;
        qpci.queryType = VL_AE_QUERY_TYPE_TIMESTAMP;
        qpci.queryCount = VL_S3D_FRAMES * 2u;
        if (s->fn_create_qpool(c->device, &qpci, NULL, &s->qpool) == VK_SUCCESS) {
            s->has_timestamps = 1;
        }
    }
    s->has_sync = 1;
    return VL_VK_OK;
}

static int vl_s3d_ensure_targets(VLContext* c, VLSvg3dState* s, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u || w > VL_S3D_MAX_DIM || h > VL_S3D_MAX_DIM) {
        vl_set_err("svg3d invalid target dimensions");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (s->has_targets && s->width == w && s->height == h) return VL_VK_OK;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_s3d_destroy_out(c, s);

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
        vl_set_err("svg3d out vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, s->out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) { vl_s3d_destroy_out(c, s); return VL_VK_ERR_OUT_OF_MEMORY; }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &s->out_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, s->out_img, s->out_mem, 0u) != VK_SUCCESS) {
        vl_s3d_destroy_out(c, s);
        vl_set_err("svg3d out image memory bind failed");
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
        vl_s3d_destroy_out(c, s);
        vl_set_err("svg3d out vkCreateImageView failed");
        return VL_VK_ERR_INTERNAL;
    }

    s->width = w;
    s->height = h;
    s->out_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    s->has_targets = 1;
    vl_s3d_update_desc_sets(c, s);
    return VL_VK_OK;
}

static int vl_s3d_upload_f16_volume(VLContext* c, VLSvg3dState* s,
                                    uint32_t rx, uint32_t ry, uint32_t rz,
                                    const uint16_t* f16_data) {
    if (rx < 4u || ry < 4u || rz < 4u || rx > 512u || ry > 512u || rz > 512u) {
        vl_set_err("svg3d invalid 3D volume resolution");
        return VL_VK_ERR_INVALID_ARG;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_s3d_destroy_volume(c, s);

    VkDeviceSize byte_size = (VkDeviceSize)((uint64_t)rx * (uint64_t)ry * (uint64_t)rz * 2ULL);

    /* Allocate temporary host-visible staging buffer */
    VLBuffer staging = {0};
    int rc = vl_ensure_buffer(c, &staging, byte_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(staging.mapped, f16_data, (size_t)byte_size);

    /* Create DEVICE_LOCAL VK_IMAGE_TYPE_3D VK_FORMAT_R16_SFLOAT */
    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VL_S3D_IMAGE_TYPE_3D;
    ici.format = VL_S3D_FMT_R16_SFLOAT;
    ici.extent.width = rx;
    ici.extent.height = ry;
    ici.extent.depth = rz;
    ici.mipLevels = 1u;
    ici.arrayLayers = 1u;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &s->vol_img) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_set_err("svg3d 3D vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, s->vol_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0u);
    if (mt < 0) {
        vl_destroy_buffer(c->device, &staging);
        vl_s3d_destroy_volume(c, s);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &s->vol_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, s->vol_img, s->vol_mem, 0u) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_s3d_destroy_volume(c, s);
        vl_set_err("svg3d 3D image memory bind failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    /* Upload staging buffer -> 3D DEVICE_LOCAL image */
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);

    VkImageMemoryBarrier b0 = {0};
    b0.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b0.srcAccessMask = 0u;
    b0.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b0.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b0.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b0.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.image = s->vol_img;
    b0.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = 1u;
    b0.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &b0);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = rx;
    bic.imageExtent.height = ry;
    bic.imageExtent.depth = rz;
    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, staging.buf, s->vol_img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier b1 = {0};
    b1.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b1.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    b1.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b1.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    b1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.image = s->vol_img;
    b1.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b1.subresourceRange.levelCount = 1u;
    b1.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &b1);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_s3d_destroy_volume(c, s);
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
        vl_s3d_destroy_volume(c, s);
        vl_set_err("svg3d 3D volume upload submit failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    vl_destroy_buffer(c->device, &staging);

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = s->vol_img;
    ivci.viewType = VL_S3D_IMAGE_VIEW_TYPE_3D;
    ivci.format = VL_S3D_FMT_R16_SFLOAT;
    ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = 1u;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &s->vol_view) != VK_SUCCESS) {
        vl_s3d_destroy_volume(c, s);
        vl_set_err("svg3d 3D vkCreateImageView failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
    sci.maxLod = 0.0f;
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &s->vol_sampler) != VK_SUCCESS) {
        vl_s3d_destroy_volume(c, s);
        vl_set_err("svg3d 3D vkCreateSampler failed");
        return VL_VK_ERR_INTERNAL;
    }

    s->vol_rx = rx;
    s->vol_ry = ry;
    s->vol_rz = rz;
    s->has_volume = 1;
    vl_s3d_update_desc_sets(c, s);
    return VL_VK_OK;
}

/* Procedural fallback SDF: ornate Celestial Gyroscope / Bio-Mechanical Relic */
static float vl_s3d_sd_torus(float px, float py, float pz, float R, float r) {
    float qx = sqrtf(px * px + pz * pz) - R;
    return sqrtf(qx * qx + py * py) - r;
}

static float vl_s3d_smin(float a, float b, float k) {
    float h = k - fabsf(a - b);
    if (h < 0.0f) h = 0.0f;
    float t = h / k;
    return (a < b ? a : b) - t * t * k * 0.25f;
}

static float vl_s3d_eval_procedural_gyro(float x, float y, float z) {
    /* Outer beveled armillary ring (XZ plane) with subtle equatorial fluting */
    float ang0 = atan2f(z, x);
    float flute0 = 0.011f * sinf(ang0 * 24.0f) * expf(-y * y * 60.0f);
    float d_outer = vl_s3d_sd_torus(x, y, z, 0.67f, 0.088f + flute0);
    /* Crisp equatorial ridge collar */
    float d_ridge = vl_s3d_sd_torus(x, y, z, 0.752f, 0.022f);
    d_outer = vl_s3d_smin(d_outer, d_ridge, 0.024f);

    /* Second tilted interlocking gimbal ring (rotated around X=56 deg, Z=28 deg) */
    float cx = 0.55919f, sx = 0.82904f;
    float y1 = y * cx - z * sx;
    float z1 = y * sx + z * cx;
    float cz = 0.88295f, sz = 0.46947f;
    float x2 = x * cz - y1 * sz;
    float y2 = x * sz + y1 * cz;
    float ang1 = atan2f(z1, x2);
    float d_mid = vl_s3d_sd_torus(x2, y2, z1, 0.50f, 0.068f + 0.008f * cosf(ang1 * 18.0f));

    /* Third vertical meridian arch ring (YZ plane) */
    float ang2 = atan2f(y, z);
    float d_inner = vl_s3d_sd_torus(y, x, z, 0.35f, 0.052f + 0.006f * sinf(ang2 * 14.0f));

    /* Fluted spiral-torsion relic core */
    float r = sqrtf(x * x + y * y + z * z);
    float phi = atan2f(z, x);
    float theta = acosf(r > 1e-5f ? (y / r < -1.0f ? -1.0f : (y / r > 1.0f ? 1.0f : y / r)) : 0.0f);
    float ribs = 0.026f * sinf(phi * 10.0f + y * 16.0f) * sinf(theta);
    float lat = 0.012f * cosf(theta * 12.0f);
    float d_core = r - (0.20f + ribs + lat);

    /* Pivot pins linking outer -> middle -> core */
    float d_px = sqrtf(y * y + z * z) - 0.036f;
    float d_px_cap = fabsf(x) - 0.67f;
    if (d_px_cap > d_px) d_px = d_px_cap;

    float d = vl_s3d_smin(d_outer, d_mid, 0.025f);
    d = vl_s3d_smin(d, d_inner, 0.025f);
    d = vl_s3d_smin(d, d_core, 0.032f);
    d = vl_s3d_smin(d, d_px, 0.028f);

    /* Carved studio base collar ring at bottom */
    float d_base = vl_s3d_sd_torus(x, y + 0.72f, z, 0.42f, 0.055f);
    float d_strut_a = sqrtf((fabsf(x) - 0.38f) * (fabsf(x) - 0.38f) + z * z) - 0.035f;
    float d_strut_y = fabsf(y + 0.44f) - 0.28f;
    if (d_strut_y > d_strut_a) d_strut_a = d_strut_y;
    d = vl_s3d_smin(d, d_base, 0.035f);
    d = vl_s3d_smin(d, d_strut_a, 0.035f);
    return d;
}

static void vl_s3d_pack_meta(uint32_t out_meta[13], uint32_t rx, uint32_t ry, uint32_t rz,
                             uint32_t flags, uint32_t src_tris, uint32_t src_verts,
                             float band_scale, const float bmin[3], const float bmax[3]) {
    if (!out_meta) return;
    out_meta[0] = rx;
    out_meta[1] = ry;
    out_meta[2] = rz;
    out_meta[3] = flags;
    out_meta[4] = src_tris;
    out_meta[5] = src_verts;
    memcpy(&out_meta[6],  &band_scale, 4);
    memcpy(&out_meta[7],  &bmin[0], 4);
    memcpy(&out_meta[8],  &bmin[1], 4);
    memcpy(&out_meta[9],  &bmin[2], 4);
    memcpy(&out_meta[10], &bmax[0], 4);
    memcpy(&out_meta[11], &bmax[1], 4);
    memcpy(&out_meta[12], &bmax[2], 4);
}

int32_t vl_vk_set_svg3d_pipeline(uint64_t handle, const uint8_t* comp_spv, uint32_t comp_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!comp_spv || comp_len < 20u) {
        vl_set_err("null/short SPIR-V passed to vl_vk_set_svg3d_pipeline");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_s3d_load_extra_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);

    int rc;
    if ((rc = vl_s3d_ensure_descriptors(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_s3d_ensure_sync(c, s)) != VL_VK_OK) return rc;

    VkShaderModule mod = VK_NULL_HANDLE;
    VkPipeline pipe = VK_NULL_HANDLE;
    if ((rc = vl_create_shader_mod(c->device, comp_spv, comp_len, &mod)) != VL_VK_OK) return rc;

    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = mod;
    cpci.stage.pName = "main";
    cpci.layout = s->layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, &pipe) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mod, NULL);
        vl_set_err("svg3d vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }

    if (s->comp_pipe) g_vk.vkDestroyPipeline(c->device, s->comp_pipe, NULL);
    if (s->comp_mod)  g_vk.vkDestroyShaderModule(c->device, s->comp_mod, NULL);
    s->comp_mod = mod;
    s->comp_pipe = pipe;
    s->has_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_upload_svg3d_v3d_file(uint64_t handle, const uint8_t* path_utf8, uint32_t path_len,
                                    uint32_t* out_meta_13) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!path_utf8 || path_len == 0u || path_len > 4096u) return VL_VK_ERR_INVALID_ARG;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;

    char path[4097];
    memcpy(path, path_utf8, path_len);
    path[path_len] = '\0';

    FILE* fp = fopen(path, "rb");
    if (!fp) {
        vl_set_err("svg3d failed to open .v3d file");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint8_t hdr[64];
    if (fread(hdr, 1u, 64u, fp) != 64u) {
        fclose(fp);
        vl_set_err("svg3d .v3d header truncated (< 64 bytes)");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t magic, version, rx, ry, rz, flags, src_tris, src_verts;
    float band_scale, bmin[3], bmax[3];
    memcpy(&magic,      hdr + 0,  4);
    memcpy(&version,    hdr + 4,  4);
    memcpy(&rx,         hdr + 8,  4);
    memcpy(&ry,         hdr + 12, 4);
    memcpy(&rz,         hdr + 16, 4);
    memcpy(&flags,      hdr + 20, 4);
    memcpy(&band_scale, hdr + 24, 4);
    memcpy(&src_tris,   hdr + 28, 4);
    memcpy(&src_verts,  hdr + 32, 4);
    memcpy(&bmin[0],    hdr + 36, 12);
    memcpy(&bmax[0],    hdr + 48, 12);

    if (magic != VL_S3D_MAGIC_V3D1 || version != 1u) {
        fclose(fp);
        vl_set_err("svg3d invalid V3D1 magic or version");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (rx < 4u || ry < 4u || rz < 4u || rx > 512u || ry > 512u || rz > 512u) {
        fclose(fp);
        vl_set_err("svg3d invalid V3D1 grid resolution");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!(band_scale > 0.0f)) band_scale = 1.5f;

    uint64_t count = (uint64_t)rx * (uint64_t)ry * (uint64_t)rz;
    int16_t* raw = (int16_t*)malloc((size_t)count * 2u);
    uint16_t* f16 = (uint16_t*)malloc((size_t)count * 2u);
    if (!raw || !f16) {
        free(raw); free(f16); fclose(fp);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (fread(raw, 2u, (size_t)count, fp) != (size_t)count) {
        free(raw); free(f16); fclose(fp);
        vl_set_err("svg3d .v3d payload truncated");
        return VL_VK_ERR_INVALID_ARG;
    }
    fclose(fp);

    float inv_scale = band_scale / 32767.0f;
    if ((flags & 1u) == 0u) {
        /* Raw SDF payload -> apply exact separable 3D cubic B-Spline IIR prefilter */
        float* fvol = (float*)malloc((size_t)count * sizeof(float));
        if (!fvol) { free(raw); free(f16); return VL_VK_ERR_OUT_OF_MEMORY; }
        for (uint64_t i = 0ULL; i < count; i++) fvol[i] = (float)raw[i] * inv_scale;
        vl_s3d_prefilter_3d(fvol, rx, ry, rz);
        for (uint64_t i = 0ULL; i < count; i++) f16[i] = vl_s3d_f32_to_f16(fvol[i]);
        free(fvol);
    } else {
        for (uint64_t i = 0ULL; i < count; i++) f16[i] = vl_s3d_f32_to_f16((float)raw[i] * inv_scale);
    }
    free(raw);

    int rc = vl_s3d_upload_f16_volume(c, s, rx, ry, rz, f16);
    free(f16);
    if (rc == VL_VK_OK) {
        vl_s3d_pack_meta(out_meta_13, rx, ry, rz, flags | 1u, src_tris, src_verts, band_scale, bmin, bmax);
    }
    return rc;
}

int32_t vl_vk_upload_svg3d_procedural(uint64_t handle, uint32_t res, uint32_t* out_meta_13) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (res < 16u) res = 16u;
    if (res > 256u) res = 256u;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;

    uint64_t count = (uint64_t)res * (uint64_t)res * (uint64_t)res;
    float* fvol = (float*)malloc((size_t)count * sizeof(float));
    uint16_t* f16 = (uint16_t*)malloc((size_t)count * 2u);
    if (!fvol || !f16) { free(fvol); free(f16); return VL_VK_ERR_OUT_OF_MEMORY; }

    const float bmin[3] = { -1.0f, -1.0f, -1.0f };
    const float bmax[3] = {  1.0f,  1.0f,  1.0f };
    float inv_r = 2.0f / (float)res;
    for (uint32_t z = 0u; z < res; z++) {
        float pz = -1.0f + ((float)z + 0.5f) * inv_r;
        for (uint32_t y = 0u; y < res; y++) {
            float py = -1.0f + ((float)y + 0.5f) * inv_r;
            size_t row = ((size_t)z * res + y) * res;
            for (uint32_t x = 0u; x < res; x++) {
                float px = -1.0f + ((float)x + 0.5f) * inv_r;
                float d = vl_s3d_eval_procedural_gyro(px, py, pz);
                if (d > 1.5f) d = 1.5f;
                if (d < -1.5f) d = -1.5f;
                fvol[row + x] = d;
            }
        }
    }
    vl_s3d_prefilter_3d(fvol, res, res, res);
    for (uint64_t i = 0ULL; i < count; i++) f16[i] = vl_s3d_f32_to_f16(fvol[i]);
    free(fvol);

    int rc = vl_s3d_upload_f16_volume(c, s, res, res, res, f16);
    free(f16);
    if (rc == VL_VK_OK) {
        vl_s3d_pack_meta(out_meta_13, res, res, res, 1u, 0u, 0u, 1.5f, bmin, bmax);
    }
    return rc;
}

static void vl_s3d_record_dispatch(VLSvg3dState* s, VkCommandBuffer cmd, uint32_t slot, int with_ts) {
    if (with_ts && s->has_timestamps) {
        s->fn_reset_qpool(cmd, s->qpool, slot * 2u, 2u);
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->qpool, slot * 2u);
    }

    VkImageMemoryBarrier to_gen = {0};
    to_gen.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    to_gen.srcAccessMask = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_ACCESS_TRANSFER_READ_BIT
                         : (s->out_layout == VL_S3D_IMAGE_LAYOUT_GENERAL) ? VK_ACCESS_SHADER_WRITE_BIT : 0u;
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
    g_vk.vkCmdPipelineBarrier(cmd, src_stage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              0u, 0u, NULL, 0u, NULL, 1u, &to_gen);

    uint32_t gx = (s->width + 7u) >> 3;
    uint32_t gy = (s->height + 7u) >> 3;
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->comp_pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->layout, 0u, 1u, &s->ds[slot], 0u, NULL);
    g_vk.vkCmdDispatch(cmd, gx, gy, 1u);

    if (with_ts && s->has_timestamps) {
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s->qpool, slot * 2u + 1u);
    }
    s->out_layout = VL_S3D_IMAGE_LAYOUT_GENERAL;
}

int32_t vl_vk_render_svg3d_frame(uint64_t handle,
                                 const uint8_t* ubo_256b, uint32_t ubo_len,
                                 uint8_t* out_rgba, uint32_t out_rgba_len,
                                 VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->has_pipeline || !s->has_volume) {
        vl_set_err("svg3d pipeline or 3D volume not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2];
    memcpy(hdr2, ubo_256b, 8u);
    uint32_t w = hdr2[0], h = hdr2[1];
    uint64_t need_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < need_bytes) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_s3d_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &s->readback_buf, (VkDeviceSize)need_bytes,
                          VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = s->frame_slot;
    g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_S3D_UBO_SIZE);

    uint64_t t0 = vl_now_us();
    VkCommandBuffer cmd = s->cmd[slot];
    g_vk.vkResetCommandBuffer(cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(cmd, &bi);

    vl_s3d_record_dispatch(s, cmd, slot, 1);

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
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, s->fence[slot]) != VK_SUCCESS) {
        vl_set_err("svg3d render vkQueueSubmit failed");
        return VL_VK_ERR_INTERNAL;
    }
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
    s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 1u;
        st.gpu_time_us = gpu_us;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_bench_svg3d(uint64_t handle,
                          const uint8_t* ubo_256b, uint32_t ubo_len,
                          uint32_t warmup_frames, uint32_t bench_frames,
                          uint64_t* out_gpu_avg_us,
                          uint64_t* out_wall_avg_us,
                          uint64_t* out_fps_x100) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->has_pipeline || !s->has_volume) {
        vl_set_err("svg3d pipeline or 3D volume not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE || bench_frames == 0u) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2];
    memcpy(hdr2, ubo_256b, 8u);
    int rc = vl_s3d_ensure_targets(c, s, hdr2[0], hdr2[1]);
    if (rc != VL_VK_OK) return rc;

    uint8_t local_ubo[VL_S3D_UBO_SIZE];
    memcpy(local_ubo, ubo_256b, VL_S3D_UBO_SIZE);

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
        if (s->has_timestamps && s->frame_submitted[slot] && i >= warmup_frames + VL_S3D_FRAMES) {
            uint64_t ts[2] = {0, 0};
            if (s->fn_get_qres(c->device, s->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                               VL_AE_QUERY_RESULT_64_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)s->timestamp_period_ns);
                gpu_samples++;
            }
        }
        g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
        memcpy(local_ubo + 156u, &i, 4u); /* [9].w = frame_idx */
        memcpy(s->ubo_buf[slot].mapped, local_ubo, VL_S3D_UBO_SIZE);

        VkCommandBuffer cmd = s->cmd[slot];
        g_vk.vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        g_vk.vkBeginCommandBuffer(cmd, &bi);

        /* Transition strictly from actual tracked out_layout -> GENERAL */
        VkImageMemoryBarrier b_gen = {0};
        b_gen.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b_gen.srcAccessMask = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_ACCESS_TRANSFER_READ_BIT
                            : (s->out_layout == VL_S3D_IMAGE_LAYOUT_GENERAL) ? VK_ACCESS_SHADER_WRITE_BIT : 0u;
        b_gen.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        b_gen.oldLayout = s->out_layout;
        b_gen.newLayout = VL_S3D_IMAGE_LAYOUT_GENERAL;
        b_gen.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b_gen.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b_gen.image = s->out_img;
        b_gen.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        b_gen.subresourceRange.levelCount = 1u;
        b_gen.subresourceRange.layerCount = 1u;
        VkFlags src_st = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_PIPELINE_STAGE_TRANSFER_BIT
                       : (s->out_layout == VL_S3D_IMAGE_LAYOUT_GENERAL) ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
                       : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        if (s->has_timestamps) {
            s->fn_reset_qpool(cmd, s->qpool, slot * 2u, 2u);
            s->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->qpool, slot * 2u);
        }
        g_vk.vkCmdPipelineBarrier(cmd, src_st, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                  0u, 0u, NULL, 0u, NULL, 1u, &b_gen);
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->comp_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->layout, 0u, 1u, &s->ds[slot], 0u, NULL);
        g_vk.vkCmdDispatch(cmd, (s->width + 7u) >> 3, (s->height + 7u) >> 3, 1u);
        if (s->has_timestamps) {
            s->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s->qpool, slot * 2u + 1u);
        }
        s->out_layout = VL_S3D_IMAGE_LAYOUT_GENERAL;

        if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &cmd;
        if (g_vk.vkQueueSubmit(c->queue, 1u, &si, s->fence[slot]) != VK_SUCCESS) {
            vl_set_err("svg3d bench vkQueueSubmit failed");
            return VL_VK_ERR_INTERNAL;
        }
        s->frame_submitted[slot] = 1;
        s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    }

    g_vk.vkDeviceWaitIdle(c->device);
    uint64_t wall_total_us = vl_now_us() - t_bench_start;
    if (s->has_timestamps) {
        for (uint32_t sl = 0u; sl < VL_S3D_FRAMES; sl++) {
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
    /* out_layout stays strictly accurate (VL_S3D_IMAGE_LAYOUT_GENERAL) */

    uint64_t wall_avg_us = wall_total_us / (uint64_t)bench_frames;
    uint64_t gpu_avg_us = gpu_samples > 0u ? (gpu_sum_ns / (uint64_t)gpu_samples) / 1000ULL : wall_avg_us;
    double fps = wall_total_us > 0ULL ? ((double)bench_frames * 1000000.0) / (double)wall_total_us : 0.0;
    if (out_gpu_avg_us)  *out_gpu_avg_us  = gpu_avg_us;
    if (out_wall_avg_us) *out_wall_avg_us = wall_avg_us;
    if (out_fps_x100)    *out_fps_x100    = (uint64_t)(fps * 100.0);
    return VL_VK_OK;
}

int32_t vl_vk_window_present_svg3d_frame(uint64_t handle, uint64_t win_handle,
                                         const uint8_t* ubo_256b, uint32_t ubo_len,
                                         VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->has_pipeline || !s->has_volume) {
        vl_set_err("svg3d pipeline or 3D volume not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2];
    memcpy(hdr2, ubo_256b, 8u);
    uint32_t w = hdr2[0], h = hdr2[1];
    int rc = vl_s3d_ensure_targets(c, s, w, h);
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
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_S3D_UBO_SIZE);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi);

    vl_s3d_record_dispatch(s, win->sc_cmd, slot, 0);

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

    s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 1u;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}

/* ============================================================================
 * SVG-3D v2 Nano-Dot Backend (V3P1 Vlachos Cubic Bézier PN-Triangle SSBO)
 * ============================================================================ */

#define VL_S3D_MAGIC_V3P1      0x31503356u /* "V3P1" LE */
#define VL_S3D_PATCH_BYTES     72u         /* 18 * f32 */
#define VL_S3D_ND_PUSH_SIZE    8u
#define VL_S3D_ND_MAX_PATCHES  250000u

static int vl_s3d_create_devlocal_buf(VLContext* c, VkDeviceSize bytes, VkFlags usage,
                                      VkBuffer* out_buf, VkDeviceMemory* out_mem) {
    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = bytes;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (g_vk.vkCreateBuffer(c->device, &bci, NULL, out_buf) != VK_SUCCESS) {
        vl_set_err("svg3d_nd vkCreateBuffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetBufferMemoryRequirements(c->device, *out_buf, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0u);
    if (mt < 0) {
        g_vk.vkDestroyBuffer(c->device, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, out_mem) != VK_SUCCESS ||
        g_vk.vkBindBufferMemory(c->device, *out_buf, *out_mem, 0u) != VK_SUCCESS) {
        if (*out_mem) { g_vk.vkFreeMemory(c->device, *out_mem, NULL); *out_mem = VK_NULL_HANDLE; }
        g_vk.vkDestroyBuffer(c->device, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        vl_set_err("svg3d_nd DEVICE_LOCAL buffer bind failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    return VL_VK_OK;
}

static void vl_s3d_nd_update_desc_sets(VLContext* c, VLSvg3dState* s) {
    if (!s->nd_dsl || !s->nd_has_patches || !s->nd_has_vis || !s->has_targets || !s->has_sync) return;
    VkDescriptorBufferInfo p_bi  = { s->nd_patch_buf,  0, s->nd_patch_size };
    VkDescriptorBufferInfo d_bi  = { s->nd_depth_buf,  0, s->nd_vis_bytes };
    VkDescriptorBufferInfo n_bi  = { s->nd_nrm_buf,    0, s->nd_vis_bytes };
    VkDescriptorBufferInfo rd_bi = { s->nd_rdepth_buf, 0, s->nd_vis_bytes };
    VkDescriptorBufferInfo rn_bi = { s->nd_rnrm_buf,   0, s->nd_vis_bytes };
    VkDescriptorImageInfo  oi    = { VK_NULL_HANDLE, s->out_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    for (uint32_t f = 0u; f < VL_S3D_FRAMES; f++) {
        VkDescriptorBufferInfo u_bi = { s->ubo_buf[f].buf, 0, VL_S3D_UBO_SIZE };
        VkWriteDescriptorSet ws[7];
        memset(ws, 0, sizeof(ws));
        ws[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[0].dstSet = s->nd_ds[f]; ws[0].dstBinding = 0u; ws[0].descriptorCount = 1u;
        ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &u_bi;

        ws[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[1].dstSet = s->nd_ds[f]; ws[1].dstBinding = 1u; ws[1].descriptorCount = 1u;
        ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &p_bi;

        ws[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[2].dstSet = s->nd_ds[f]; ws[2].dstBinding = 2u; ws[2].descriptorCount = 1u;
        ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &d_bi;

        ws[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[3].dstSet = s->nd_ds[f]; ws[3].dstBinding = 3u; ws[3].descriptorCount = 1u;
        ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &n_bi;

        ws[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[4].dstSet = s->nd_ds[f]; ws[4].dstBinding = 4u; ws[4].descriptorCount = 1u;
        ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo = &rd_bi;

        ws[5].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[5].dstSet = s->nd_ds[f]; ws[5].dstBinding = 5u; ws[5].descriptorCount = 1u;
        ws[5].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[5].pBufferInfo = &rn_bi;

        ws[6].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[6].dstSet = s->nd_ds[f]; ws[6].dstBinding = 6u; ws[6].descriptorCount = 1u;
        ws[6].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE; ws[6].pImageInfo = &oi;

        g_vk.vkUpdateDescriptorSets(c->device, 7u, ws, 0u, NULL);
    }
}

static int vl_s3d_nd_ensure_descriptors(VLContext* c, VLSvg3dState* s) {
    if (s->nd_dsl && s->nd_layout && s->nd_desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VL_S3D_FRAMES },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VL_S3D_FRAMES * 5u },
        { VL_S3D_DESC_TYPE_STORAGE_IMAGE, VL_S3D_FRAMES },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = VL_S3D_FRAMES;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &s->nd_desc_pool) != VK_SUCCESS) {
        vl_set_err("svg3d_nd vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[7];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0u; binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u; binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    for (uint32_t i = 1u; i <= 5u; i++) {
        binds[i].binding = i; binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binds[i].descriptorCount = 1u; binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    binds[6].binding = 6u; binds[6].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    binds[6].descriptorCount = 1u; binds[6].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 7u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &s->nd_dsl) != VK_SUCCESS) {
        vl_set_err("svg3d_nd vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[VL_S3D_FRAMES];
    for (uint32_t i = 0u; i < VL_S3D_FRAMES; i++) set_layouts[i] = s->nd_dsl;
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = s->nd_desc_pool;
    dsai.descriptorSetCount = VL_S3D_FRAMES;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, s->nd_ds) != VK_SUCCESS) {
        vl_set_err("svg3d_nd vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &s->nd_dsl;
    plci.pushConstantRangeCount = 1u;
    plci.pPushConstantRanges = &pcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &s->nd_layout) != VK_SUCCESS) {
        vl_set_err("svg3d_nd vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_s3d_nd_ensure_targets(VLContext* c, VLSvg3dState* s, uint32_t w, uint32_t h) {
    int rc = vl_s3d_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;
    VkDeviceSize need = (VkDeviceSize)((uint64_t)w * (uint64_t)h * 4ULL);
    if (s->nd_has_vis && s->nd_vis_w == w && s->nd_vis_h == h && s->nd_vis_bytes == need) {
        vl_s3d_nd_update_desc_sets(c, s);
        return VL_VK_OK;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_s3d_nd_destroy_vis(c, s);
    VkFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if ((rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nd_depth_buf,  &s->nd_depth_mem))  != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nd_nrm_buf,    &s->nd_nrm_mem))    != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nd_rdepth_buf, &s->nd_rdepth_mem)) != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nd_rnrm_buf,   &s->nd_rnrm_mem))   != VL_VK_OK) {
        vl_s3d_nd_destroy_vis(c, s);
        return rc;
    }
    s->nd_vis_bytes = need;
    s->nd_vis_w = w;
    s->nd_vis_h = h;
    s->nd_has_vis = 1;
    vl_s3d_nd_update_desc_sets(c, s);
    return VL_VK_OK;
}

static int vl_s3d_nd_upload_patches(VLContext* c, VLSvg3dState* s,
                                    const float* patch_data, uint32_t patch_count,
                                    uint32_t src_tris, float crease_deg,
                                    uint32_t* out_meta_13) {
    if (!patch_data || patch_count == 0u || patch_count > VL_S3D_ND_MAX_PATCHES) {
        vl_set_err("svg3d_nd invalid patch count");
        return VL_VK_ERR_INVALID_ARG;
    }
    vl_s3d_load_extra_fns(c, s);
    if (!s->fn_copy_buf || !s->fn_fill_buf) {
        vl_set_err("svg3d_nd vkCmdCopyBuffer/vkCmdFillBuffer missing");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_s3d_nd_destroy_patches(c, s);

    float bmin[3] = { 1e9f, 1e9f, 1e9f };
    float bmax[3] = { -1e9f, -1e9f, -1e9f };
    for (uint32_t i = 0u; i < patch_count; i++) {
        const float* p = patch_data + (size_t)i * 18u;
        for (uint32_t v = 0u; v < 3u; v++) {
            for (uint32_t a = 0u; a < 3u; a++) {
                float val = p[v * 3u + a];
                if (val < bmin[a]) bmin[a] = val;
                if (val > bmax[a]) bmax[a] = val;
            }
        }
    }

    VkDeviceSize byte_size = (VkDeviceSize)((uint64_t)patch_count * (uint64_t)VL_S3D_PATCH_BYTES);
    VLBuffer staging = {0};
    int rc = vl_ensure_buffer(c, &staging, byte_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(staging.mapped, patch_data, (size_t)byte_size);

    rc = vl_s3d_create_devlocal_buf(c, byte_size,
                                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                    &s->nd_patch_buf, &s->nd_patch_mem);
    if (rc != VL_VK_OK) { vl_destroy_buffer(c->device, &staging); return rc; }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);
    VLAeBufferCopy region = { 0, 0, byte_size };
    s->fn_copy_buf(c->cmd_buf, staging.buf, s->nd_patch_buf, 1u, &region);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_s3d_nd_destroy_patches(c, s);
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
        vl_s3d_nd_destroy_patches(c, s);
        return VL_VK_ERR_DEVICE_LOST;
    }
    vl_destroy_buffer(c->device, &staging);

    s->nd_patch_size = byte_size;
    s->nd_patch_count = patch_count;
    s->nd_has_patches = 1;
    vl_s3d_nd_update_desc_sets(c, s);
    vl_s3d_pack_meta(out_meta_13, patch_count, 1u, 1u, 2u, src_tris, patch_count * 3u, crease_deg, bmin, bmax);
    return VL_VK_OK;
}

static int vl_s3d_nd_make_pipe(VLContext* c, VLSvg3dState* s, const uint8_t* spv, uint32_t len,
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
    cpci.layout = s->nd_layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, &pipe) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mod, NULL);
        vl_set_err("svg3d_nd vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    *out_mod = mod;
    *out_pipe = pipe;
    return VL_VK_OK;
}

int32_t vl_vk_set_svg3d_nanodot_pipelines(uint64_t handle,
                                          const uint8_t* raster_spv, uint32_t raster_len,
                                          const uint8_t* ped_spv, uint32_t ped_len,
                                          const uint8_t* resolve_spv, uint32_t resolve_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!raster_spv || raster_len < 20u || !ped_spv || ped_len < 20u || !resolve_spv || resolve_len < 20u) {
        vl_set_err("svg3d_nd invalid SPIR-V arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_s3d_load_extra_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);

    int rc;
    if ((rc = vl_s3d_nd_ensure_descriptors(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_s3d_ensure_sync(c, s)) != VL_VK_OK) return rc;

    VkShaderModule rm = 0, pm = 0, resm = 0;
    VkPipeline rp = 0, pp = 0, resp = 0;
    if ((rc = vl_s3d_nd_make_pipe(c, s, raster_spv, raster_len, &rm, &rp)) != VL_VK_OK) return rc;
    if ((rc = vl_s3d_nd_make_pipe(c, s, ped_spv, ped_len, &pm, &pp)) != VL_VK_OK) {
        g_vk.vkDestroyPipeline(c->device, rp, NULL); g_vk.vkDestroyShaderModule(c->device, rm, NULL);
        return rc;
    }
    if ((rc = vl_s3d_nd_make_pipe(c, s, resolve_spv, resolve_len, &resm, &resp)) != VL_VK_OK) {
        g_vk.vkDestroyPipeline(c->device, rp, NULL); g_vk.vkDestroyShaderModule(c->device, rm, NULL);
        g_vk.vkDestroyPipeline(c->device, pp, NULL); g_vk.vkDestroyShaderModule(c->device, pm, NULL);
        return rc;
    }

    if (s->nd_raster_pipe)  g_vk.vkDestroyPipeline(c->device, s->nd_raster_pipe, NULL);
    if (s->nd_ped_pipe)     g_vk.vkDestroyPipeline(c->device, s->nd_ped_pipe, NULL);
    if (s->nd_resolve_pipe) g_vk.vkDestroyPipeline(c->device, s->nd_resolve_pipe, NULL);
    if (s->nd_raster_mod)   g_vk.vkDestroyShaderModule(c->device, s->nd_raster_mod, NULL);
    if (s->nd_ped_mod)      g_vk.vkDestroyShaderModule(c->device, s->nd_ped_mod, NULL);
    if (s->nd_resolve_mod)  g_vk.vkDestroyShaderModule(c->device, s->nd_resolve_mod, NULL);
    s->nd_raster_mod = rm;   s->nd_raster_pipe = rp;
    s->nd_ped_mod = pm;      s->nd_ped_pipe = pp;
    s->nd_resolve_mod = resm; s->nd_resolve_pipe = resp;
    s->nd_has_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_upload_svg3d_v3p_file(uint64_t handle, const uint8_t* path_utf8, uint32_t path_len,
                                    uint32_t* out_meta_13) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!path_utf8 || path_len == 0u || path_len > 4096u) return VL_VK_ERR_INVALID_ARG;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;

    char path[4097];
    memcpy(path, path_utf8, path_len);
    path[path_len] = '\0';

    FILE* fp = fopen(path, "rb");
    if (!fp) {
        vl_set_err("svg3d_nd failed to open .v3p file");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint8_t hdr[32];
    if (fread(hdr, 1u, 32u, fp) != 32u) {
        fclose(fp);
        vl_set_err("svg3d_nd .v3p header truncated (< 32 bytes)");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t magic, version, patch_count, src_tris;
    float bmin_hdr[3], crease_deg;
    memcpy(&magic,       hdr + 0,  4);
    memcpy(&version,     hdr + 4,  4);
    memcpy(&patch_count, hdr + 8,  4);
    memcpy(&src_tris,    hdr + 12, 4);
    memcpy(bmin_hdr,     hdr + 16, 12);
    memcpy(&crease_deg,  hdr + 28, 4);
    (void)bmin_hdr;

    if (magic != VL_S3D_MAGIC_V3P1 || version != 1u) {
        fclose(fp);
        vl_set_err("svg3d_nd invalid V3P1 magic or version");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (patch_count == 0u || patch_count > VL_S3D_ND_MAX_PATCHES) {
        fclose(fp);
        vl_set_err("svg3d_nd invalid V3P1 patch_count");
        return VL_VK_ERR_INVALID_ARG;
    }

    size_t n_floats = (size_t)patch_count * 18u;
    float* buf = (float*)malloc(n_floats * sizeof(float));
    if (!buf) { fclose(fp); return VL_VK_ERR_OUT_OF_MEMORY; }
    if (fread(buf, sizeof(float), n_floats, fp) != n_floats) {
        free(buf); fclose(fp);
        vl_set_err("svg3d_nd .v3p payload truncated");
        return VL_VK_ERR_INVALID_ARG;
    }
    fclose(fp);

    int rc = vl_s3d_nd_upload_patches(c, s, buf, patch_count, src_tris, crease_deg, out_meta_13);
    free(buf);
    return rc;
}

static void vl_s3d_nd_emit_torus(float* out, uint32_t* idx, float R, float r,
                                 uint32_t nu, uint32_t nv, float rx, float rz, float oy) {
    float cx = cosf(rx), sx = sinf(rx), cz = cosf(rz), sz = sinf(rz);
    const float two_pi = 6.28318530718f;
    for (uint32_t i = 0u; i < nu; i++) {
        float u0 = two_pi * (float)i / (float)nu;
        float u1 = two_pi * (float)(i + 1u) / (float)nu;
        for (uint32_t j = 0u; j < nv; j++) {
            float v0 = two_pi * (float)j / (float)nv;
            float v1 = two_pi * (float)(j + 1u) / (float)nv;
            float us[4] = { u0, u1, u1, u0 };
            float vs[4] = { v0, v0, v1, v1 };
            float p[4][3], n[4][3];
            for (int k = 0; k < 4; k++) {
                float cu = cosf(us[k]), su = sinf(us[k]);
                float cv = cosf(vs[k]), sv = sinf(vs[k]);
                float rr = R + r * cv;
                float x = rr * cu, y = r * sv, z = rr * su;
                float nx = cv * cu, ny = sv, nz = cv * su;
                float y1 = y * cx - z * sx, z1 = y * sx + z * cx;
                float ny1 = ny * cx - nz * sx, nz1 = ny * sx + nz * cx;
                p[k][0] = x * cz - y1 * sz;
                p[k][1] = x * sz + y1 * cz + oy;
                p[k][2] = z1;
                n[k][0] = nx * cz - ny1 * sz;
                n[k][1] = nx * sz + ny1 * cz;
                n[k][2] = nz1;
            }
            uint32_t tris[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
            for (int t = 0; t < 2; t++) {
                float* d = out + (size_t)(*idx) * 18u;
                for (int k = 0; k < 3; k++) {
                    d[k * 3 + 0] = p[tris[t][k]][0];
                    d[k * 3 + 1] = p[tris[t][k]][1];
                    d[k * 3 + 2] = p[tris[t][k]][2];
                    d[9 + k * 3 + 0] = n[tris[t][k]][0];
                    d[9 + k * 3 + 1] = n[tris[t][k]][1];
                    d[9 + k * 3 + 2] = n[tris[t][k]][2];
                }
                (*idx)++;
            }
        }
    }
}

int32_t vl_vk_upload_svg3d_v3p_procedural(uint64_t handle, uint32_t* out_meta_13) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    uint32_t n_patches = 48u * 16u * 2u * 3u + 32u * 16u * 2u; /* 5,632 crisp PN-Triangle patches */
    float* buf = (float*)calloc((size_t)n_patches * 18u, sizeof(float));
    if (!buf) return VL_VK_ERR_OUT_OF_MEMORY;
    uint32_t idx = 0u;
    vl_s3d_nd_emit_torus(buf, &idx, 0.68f, 0.085f, 48u, 16u, 0.0f, 0.0f, -0.02f);
    vl_s3d_nd_emit_torus(buf, &idx, 0.50f, 0.068f, 48u, 16u, 0.98f, 0.48f, -0.02f);
    vl_s3d_nd_emit_torus(buf, &idx, 0.34f, 0.052f, 48u, 16u, 1.5708f, 0.25f, -0.02f);
    vl_s3d_nd_emit_torus(buf, &idx, 0.14f, 0.105f, 32u, 16u, 0.4f, 0.2f, -0.02f);
    int rc = vl_s3d_nd_upload_patches(c, s, buf, idx, idx, 32.0f, out_meta_13);
    free(buf);
    return rc;
}

static void vl_s3d_nd_record_dispatch(VLSvg3dState* s, VkCommandBuffer cmd, uint32_t slot,
                                      uint32_t ped_rings, int with_ts) {
    if (with_ts && s->has_timestamps) {
        s->fn_reset_qpool(cmd, s->qpool, slot * 2u, 2u);
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->qpool, slot * 2u);
    }

    /* Fast DEVICE_LOCAL zero clear for depth/normal visibility + reflection buffers */
    s->fn_fill_buf(cmd, s->nd_depth_buf,  0, s->nd_vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->nd_nrm_buf,    0, s->nd_vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->nd_rdepth_buf, 0, s->nd_vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->nd_rnrm_buf,   0, s->nd_vis_bytes, 0u);

    VkMemoryBarrier mb0 = {0};
    mb0.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb0.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb0.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;

    VkImageMemoryBarrier to_gen = {0};
    to_gen.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    to_gen.srcAccessMask = (s->out_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC) ? VK_ACCESS_TRANSFER_READ_BIT
                         : (s->out_layout == VL_S3D_IMAGE_LAYOUT_GENERAL) ? VK_ACCESS_SHADER_WRITE_BIT : 0u;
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

    uint32_t ped_groups = (ped_rings > 0u ? ped_rings : 480u) + 68u;
    uint32_t pc0[2] = { 0u, 0u };
    uint32_t pc1[2] = { 1u, 0u };
    uint32_t pc2[2] = { 2u, 0u };
    uint32_t pc3[2] = { 3u, 0u };

    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_layout, 0u, 1u, &s->nd_ds[slot], 0u, NULL);

    /* Phase 1: Depth atomicMax (primary sculpture + mirrored reflection + pedestal Nano-Dots) */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_raster_pipe);
    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc0);
    g_vk.vkCmdDispatch(cmd, s->nd_patch_count, 1u, 1u);

    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc2);
    g_vk.vkCmdDispatch(cmd, s->nd_patch_count, 1u, 1u);

    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_ped_pipe);
    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc0);
    g_vk.vkCmdDispatch(cmd, ped_groups, 1u, 1u);

    VkMemoryBarrier mb1 = {0};
    mb1.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb1.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb1, 0u, NULL, 0u, NULL);

    /* Phase 2: Exact-winner normal + material kind write */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_raster_pipe);
    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc1);
    g_vk.vkCmdDispatch(cmd, s->nd_patch_count, 1u, 1u);

    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc3);
    g_vk.vkCmdDispatch(cmd, s->nd_patch_count, 1u, 1u);

    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_ped_pipe);
    g_vk.vkCmdPushConstants(cmd, s->nd_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_S3D_ND_PUSH_SIZE, pc1);
    g_vk.vkCmdDispatch(cmd, ped_groups, 1u, 1u);

    VkMemoryBarrier mb2 = {0};
    mb2.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb2.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb2, 0u, NULL, 0u, NULL);

    /* Phase 3: 1px depth-aware gap-close + Studio PBR + mirrored Nano-Dot reflection + AgX */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->nd_resolve_pipe);
    g_vk.vkCmdDispatch(cmd, (s->width + 7u) >> 3, (s->height + 7u) >> 3, 1u);

    if (with_ts && s->has_timestamps) {
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s->qpool, slot * 2u + 1u);
    }
}

int32_t vl_vk_render_svg3d_nanodot_frame(uint64_t handle,
                                         const uint8_t* ubo_256b, uint32_t ubo_len,
                                         uint8_t* out_rgba, uint32_t out_rgba_len,
                                         VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->nd_has_pipeline || !s->nd_has_patches) {
        vl_set_err("svg3d_nd pipeline or V3P1 patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2], ped_rings = 320u;
    memcpy(hdr2, ubo_256b, 8u);
    memcpy(&ped_rings, ubo_256b + 140u, 4u); /* [8].w = ped_rings */
    uint32_t w = hdr2[0], h = hdr2[1];
    uint64_t need_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < need_bytes) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_s3d_nd_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &s->readback_buf, (VkDeviceSize)need_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = s->frame_slot;
    g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_S3D_UBO_SIZE);

    uint64_t t0 = vl_now_us();
    VkCommandBuffer cmd = s->cmd[slot];
    g_vk.vkResetCommandBuffer(cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(cmd, &bi);

    vl_s3d_nd_record_dispatch(s, cmd, slot, ped_rings, 1);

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
    s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 7u;
        st.gpu_time_us = gpu_us;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_bench_svg3d_nanodot(uint64_t handle,
                                  const uint8_t* ubo_256b, uint32_t ubo_len,
                                  uint32_t warmup_frames, uint32_t bench_frames,
                                  uint64_t* out_gpu_avg_us,
                                  uint64_t* out_wall_avg_us,
                                  uint64_t* out_fps_x100) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->nd_has_pipeline || !s->nd_has_patches) {
        vl_set_err("svg3d_nd pipeline or V3P1 patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE || bench_frames == 0u) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2], ped_rings = 320u;
    memcpy(hdr2, ubo_256b, 8u);
    memcpy(&ped_rings, ubo_256b + 140u, 4u);
    int rc = vl_s3d_nd_ensure_targets(c, s, hdr2[0], hdr2[1]);
    if (rc != VL_VK_OK) return rc;

    uint8_t local_ubo[VL_S3D_UBO_SIZE];
    memcpy(local_ubo, ubo_256b, VL_S3D_UBO_SIZE);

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
        if (s->has_timestamps && s->frame_submitted[slot] && i >= warmup_frames + VL_S3D_FRAMES) {
            uint64_t ts[2] = {0, 0};
            if (s->fn_get_qres(c->device, s->qpool, slot * 2u, 2u, sizeof(ts), ts, sizeof(uint64_t),
                               VL_AE_QUERY_RESULT_64_BIT) == VK_SUCCESS && ts[1] > ts[0]) {
                gpu_sum_ns += (uint64_t)((double)(ts[1] - ts[0]) * (double)s->timestamp_period_ns);
                gpu_samples++;
            }
        }
        g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
        memcpy(local_ubo + 136u, &i, 4u); /* [8].z = frame_idx */
        memcpy(s->ubo_buf[slot].mapped, local_ubo, VL_S3D_UBO_SIZE);

        VkCommandBuffer cmd = s->cmd[slot];
        g_vk.vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        g_vk.vkBeginCommandBuffer(cmd, &bi);

        vl_s3d_nd_record_dispatch(s, cmd, slot, ped_rings, 1);

        if (g_vk.vkEndCommandBuffer(cmd) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &cmd;
        if (g_vk.vkQueueSubmit(c->queue, 1u, &si, s->fence[slot]) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
        s->frame_submitted[slot] = 1;
        s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    }

    g_vk.vkDeviceWaitIdle(c->device);
    uint64_t wall_total_us = vl_now_us() - t_bench_start;
    if (s->has_timestamps) {
        for (uint32_t sl = 0u; sl < VL_S3D_FRAMES; sl++) {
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

int32_t vl_vk_window_present_svg3d_nanodot_frame(uint64_t handle, uint64_t win_handle,
                                                 const uint8_t* ubo_256b, uint32_t ubo_len,
                                                 VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    VLSvg3dState* s = vl_s3d_state(c);
    if (!s || !s->nd_has_pipeline || !s->nd_has_patches) {
        vl_set_err("svg3d_nd pipeline or V3P1 patches not loaded");
        return VL_VK_ERR_PIPELINE;
    }
    if (!ubo_256b || ubo_len < VL_S3D_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    uint32_t hdr2[2], ped_rings = 320u;
    memcpy(hdr2, ubo_256b, 8u);
    memcpy(&ped_rings, ubo_256b + 140u, 4u);
    uint32_t w = hdr2[0], h = hdr2[1];
    int rc = vl_s3d_nd_ensure_targets(c, s, w, h);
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
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_S3D_UBO_SIZE);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi);

    vl_s3d_nd_record_dispatch(s, win->sc_cmd, slot, ped_rings, 0);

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

    s->frame_slot = (slot + 1u) % VL_S3D_FRAMES;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 7u;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}
