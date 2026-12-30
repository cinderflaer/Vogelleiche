/*
 * vl_vulkan_solaris.inc - Native Vulkan 1.2 UE5-Nanite-Style Hybrid Engine Backend
 *                         for SOLARIS HYBRID (Hardware Curved PN-Tris + Compute Sub-Pixel Nano-Dots).
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_now_us
 *   - vl_vk_solaris_set_pipelines
 *   - vl_vk_solaris_upload_patches
 *   - vl_vk_solaris_render_frame
 *   - vl_vk_solaris_bench
 *   - vl_vk_solaris_window_present
 */

#define VL_SOL_UBO_SIZE            256u
#define VL_SOL_PUSH_SIZE           8u
#define VL_SOL_FRAMES              2u
#define VL_SOL_HW_VERTS_PER_PATCH  48u   /* S=4 -> 16 curved sub-tris */
#define VL_SOL_FMT_R32_UINT        98u
#ifndef VK_PIPELINE_STAGE_VERTEX_SHADER_BIT
#define VK_PIPELINE_STAGE_VERTEX_SHADER_BIT           0x00000008u
#endif
#ifndef VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
#define VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT    0x00000100u
#endif
#ifndef VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
#define VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT 0x00000400u
#endif
#ifndef VK_ACCESS_DEPTH_STENCIL_ATT_READ
#define VK_ACCESS_DEPTH_STENCIL_ATT_READ              0x00000200u
#endif
#ifndef VK_ACCESS_DEPTH_STENCIL_ATT_WRITE
#define VK_ACCESS_DEPTH_STENCIL_ATT_WRITE             0x00000400u
#endif
#define VL_SOL_MAX_PATCH_FLOATS    2359296u /* 65536 * 36 */
#define VL_SOL_MAX_INST_FLOATS     20480u   /* 1024 * 20 */
#define VL_SOL_MAX_DRAW_ENTRIES    262144u
#define VL_SOL_MAX_REFL_ENTRIES    65536u
#define VL_SOL_TOTAL_ENTRIES       (VL_SOL_MAX_DRAW_ENTRIES + VL_SOL_MAX_REFL_ENTRIES)
#define VL_SOL_INST_BYTES          ((VkDeviceSize)VL_SOL_MAX_INST_FLOATS * 4ULL)
#define VL_SOL_ENTRY_BYTES         ((VkDeviceSize)VL_SOL_TOTAL_ENTRIES * 4ULL)

typedef struct {
    /* Compute pipelines + descriptors (bindings 0..12) */
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    VkDescriptorSet       ds[VL_SOL_FRAMES];
    VkPipelineLayout      layout;
    VkShaderModule        raster_mod;
    VkShaderModule        resolve_mod;
    VkPipeline            raster_pipe;
    VkPipeline            resolve_pipe;

    /* Hardware Curved PN-Triangle Graphics pipeline + descriptors (bindings 0..3) */
    VkDescriptorSetLayout hw_dsl;
    VkDescriptorSet       hw_ds[VL_SOL_FRAMES];
    VkPipelineLayout      hw_layout;
    VkRenderPass          hw_rp;
    VkShaderModule        hw_vert_mod;
    VkShaderModule        hw_frag_mod;
    VkPipeline            hw_pipe;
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

    /* Compute Nano-Dot per-pixel SSBOs */
    VkBuffer              depth_buf;
    VkDeviceMemory        depth_mem;
    VkBuffer              nrm_buf;
    VkDeviceMemory        nrm_mem;
    VkBuffer              rdepth_buf;
    VkDeviceMemory        rdepth_mem;
    VkBuffer              rnrm_buf;
    VkDeviceMemory        rnrm_mem;
    VkDeviceSize          vis_bytes;

    /* Hardware Graphics Visibility-Buffer MRT images (r32ui) + Hardware D32_SFLOAT depth */
    VkImage               hw_depth_img;
    VkDeviceMemory        hw_depth_mem;
    VkImageView           hw_depth_view;
    VkImage               hw_nrm_img;
    VkDeviceMemory        hw_nrm_mem;
    VkImageView           hw_nrm_view;
    VkImage               hw_alb_img;
    VkDeviceMemory        hw_alb_mem;
    VkImageView           hw_alb_view;
    VkImage               rhw_depth_img;
    VkDeviceMemory        rhw_depth_mem;
    VkImageView           rhw_depth_view;
    VkImage               rhw_nrm_img;
    VkDeviceMemory        rhw_nrm_mem;
    VkImageView           rhw_nrm_view;
    VkImage               rhw_alb_img;
    VkDeviceMemory        rhw_alb_mem;
    VkImageView           rhw_alb_view;
    VkImage               hw_z_img;
    VkDeviceMemory        hw_z_mem;
    VkImageView           hw_z_view;
    VkFramebuffer         hw_fb;
    VkFramebuffer         rhw_fb;

    /* Outdoor Compute Nano-Dot albedo SSBOs + Texture2DArray + Patch UVs + Shadow Map */
    VkBuffer              alb_buf;
    VkDeviceMemory        alb_mem;
    VkBuffer              ralb_buf;
    VkDeviceMemory        ralb_mem;
    VkBuffer              patch_uv_buf;
    VkDeviceMemory        patch_uv_mem;
    VkDeviceSize          patch_uv_size;
    int                   has_uvs;
    VLBuffer              out_ubo_buf[VL_SOL_FRAMES];
    uint8_t               user_outdoor_ubo[128];
    int                   has_user_outdoor_ubo;
    VkImage               dummy_tex_img;
    VkDeviceMemory        dummy_tex_mem;
    VkImageView           dummy_tex_view;
    VkSampler             dummy_tex_samp;
    VkImage               tex_arr_img;
    VkDeviceMemory        tex_arr_mem;
    VkImageView           tex_arr_view;
    VkSampler             tex_arr_samp;
    int                   has_tex_arr;
    VkImage               sh_z_img;
    VkDeviceMemory        sh_z_mem;
    VkImageView           sh_z_view;
    VkSampler             sh_samp;
    VkRenderPass          sh_rp;
    VkFramebuffer         sh_fb;
    VkShaderModule        sh_vert_mod;
    VkShaderModule        sh_frag_mod;
    VkPipeline            sh_pipe;
    int                   has_shadow_target;
    int                   has_shadow_pipe;
    int                   has_outdoor_res;

    /* Final RGBA8 storage image output */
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

static int vl_sol_create_img2d(VLContext* c, uint32_t w, uint32_t h, uint32_t fmt,
                               VkFlags usage, VkFlags aspect,
                               VkImage* out_img, VkDeviceMemory* out_mem, VkImageView* out_view) {
    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1u;
    ici.mipLevels = 1u;
    ici.arrayLayers = 1u;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, out_img) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, *out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0u);
    if (mt < 0) return VL_VK_ERR_OUT_OF_MEMORY;
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, out_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, *out_img, *out_mem, 0u) != VK_SUCCESS) {
        vl_set_err("solaris image memory bind failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = *out_img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = fmt;
    ivci.subresourceRange.aspectMask = aspect;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = 1u;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, out_view) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateImageView failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static void vl_sol_destroy_img2d(VLContext* c, VkImage* img, VkDeviceMemory* mem, VkImageView* view) {
    if (*view) { g_vk.vkDestroyImageView(c->device, *view, NULL); *view = VK_NULL_HANDLE; }
    if (*img)  { g_vk.vkDestroyImage(c->device, *img, NULL); *img = VK_NULL_HANDLE; }
    if (*mem)  { g_vk.vkFreeMemory(c->device, *mem, NULL); *mem = VK_NULL_HANDLE; }
}

static void vl_sol_destroy_targets(VLContext* c, VLSolarisState* s) {
    if (s->hw_fb)  { g_vk.vkDestroyFramebuffer(c->device, s->hw_fb, NULL); s->hw_fb = VK_NULL_HANDLE; }
    if (s->rhw_fb) { g_vk.vkDestroyFramebuffer(c->device, s->rhw_fb, NULL); s->rhw_fb = VK_NULL_HANDLE; }
    vl_sol_destroy_img2d(c, &s->out_img, &s->out_mem, &s->out_view);
    vl_sol_destroy_img2d(c, &s->hw_depth_img, &s->hw_depth_mem, &s->hw_depth_view);
    vl_sol_destroy_img2d(c, &s->hw_nrm_img, &s->hw_nrm_mem, &s->hw_nrm_view);
    vl_sol_destroy_img2d(c, &s->hw_alb_img, &s->hw_alb_mem, &s->hw_alb_view);
    vl_sol_destroy_img2d(c, &s->rhw_depth_img, &s->rhw_depth_mem, &s->rhw_depth_view);
    vl_sol_destroy_img2d(c, &s->rhw_nrm_img, &s->rhw_nrm_mem, &s->rhw_nrm_view);
    vl_sol_destroy_img2d(c, &s->rhw_alb_img, &s->rhw_alb_mem, &s->rhw_alb_view);
    vl_sol_destroy_img2d(c, &s->hw_z_img, &s->hw_z_mem, &s->hw_z_view);
    if (s->depth_buf)  { g_vk.vkDestroyBuffer(c->device, s->depth_buf, NULL); s->depth_buf = VK_NULL_HANDLE; }
    if (s->depth_mem)  { g_vk.vkFreeMemory(c->device, s->depth_mem, NULL); s->depth_mem = VK_NULL_HANDLE; }
    if (s->nrm_buf)    { g_vk.vkDestroyBuffer(c->device, s->nrm_buf, NULL); s->nrm_buf = VK_NULL_HANDLE; }
    if (s->nrm_mem)    { g_vk.vkFreeMemory(c->device, s->nrm_mem, NULL); s->nrm_mem = VK_NULL_HANDLE; }
    if (s->alb_buf)    { g_vk.vkDestroyBuffer(c->device, s->alb_buf, NULL); s->alb_buf = VK_NULL_HANDLE; }
    if (s->alb_mem)    { g_vk.vkFreeMemory(c->device, s->alb_mem, NULL); s->alb_mem = VK_NULL_HANDLE; }
    if (s->rdepth_buf) { g_vk.vkDestroyBuffer(c->device, s->rdepth_buf, NULL); s->rdepth_buf = VK_NULL_HANDLE; }
    if (s->rdepth_mem) { g_vk.vkFreeMemory(c->device, s->rdepth_mem, NULL); s->rdepth_mem = VK_NULL_HANDLE; }
    if (s->rnrm_buf)   { g_vk.vkDestroyBuffer(c->device, s->rnrm_buf, NULL); s->rnrm_buf = VK_NULL_HANDLE; }
    if (s->rnrm_mem)   { g_vk.vkFreeMemory(c->device, s->rnrm_mem, NULL); s->rnrm_mem = VK_NULL_HANDLE; }
    if (s->ralb_buf)   { g_vk.vkDestroyBuffer(c->device, s->ralb_buf, NULL); s->ralb_buf = VK_NULL_HANDLE; }
    if (s->ralb_mem)   { g_vk.vkFreeMemory(c->device, s->ralb_mem, NULL); s->ralb_mem = VK_NULL_HANDLE; }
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

static void vl_sol_outdoor_cleanup(VLContext* c, VLSolarisState* s);
static int vl_sol_ensure_outdoor_resources(VLContext* c, VLSolarisState* s);
static void vl_sol_upload_outdoor_ubo(VLSolarisState* s, uint32_t slot, const uint8_t* ubo_256b);
static void vl_sol_record_shadow_pass(VLSolarisState* s, VkCommandBuffer cmd, uint32_t slot,
                                      uint32_t dot_draw, uint32_t hw_draw_off, uint32_t hw_draw_cnt,
                                      uint32_t ubo_flags);

static void vl_cleanup_solaris_slot(VLContext* c) {
    if (!c || !c->solaris) return;
    VLSolarisState* s = (VLSolarisState*)c->solaris;
    vl_sol_destroy_targets(c, s);
    vl_sol_destroy_patches(c, s);
    vl_sol_outdoor_cleanup(c, s);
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
    if (s->hw_pipe)      g_vk.vkDestroyPipeline(c->device, s->hw_pipe, NULL);
    if (s->hw_vert_mod)  g_vk.vkDestroyShaderModule(c->device, s->hw_vert_mod, NULL);
    if (s->hw_frag_mod)  g_vk.vkDestroyShaderModule(c->device, s->hw_frag_mod, NULL);
    if (s->hw_rp)        g_vk.vkDestroyRenderPass(c->device, s->hw_rp, NULL);
    if (s->hw_layout)    g_vk.vkDestroyPipelineLayout(c->device, s->hw_layout, NULL);
    if (s->hw_dsl)       g_vk.vkDestroyDescriptorSetLayout(c->device, s->hw_dsl, NULL);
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
    if (!s->dsl || !s->hw_dsl || !s->has_patches || !s->has_targets || !s->has_sync || !s->has_outdoor_res || !s->has_shadow_target) return;
    VkDescriptorBufferInfo p_bi   = { s->patch_buf,    0, s->patch_size };
    VkDescriptorBufferInfo uv_bi  = { s->patch_uv_buf, 0, s->patch_uv_size };
    VkDescriptorBufferInfo d_bi   = { s->depth_buf,    0, s->vis_bytes };
    VkDescriptorBufferInfo n_bi   = { s->nrm_buf,      0, s->vis_bytes };
    VkDescriptorBufferInfo a_bi   = { s->alb_buf,      0, s->vis_bytes };
    VkDescriptorBufferInfo rd_bi  = { s->rdepth_buf,   0, s->vis_bytes };
    VkDescriptorBufferInfo rn_bi  = { s->rnrm_buf,     0, s->vis_bytes };
    VkDescriptorBufferInfo ra_bi  = { s->ralb_buf,     0, s->vis_bytes };
    VkDescriptorImageInfo  oi     = { VK_NULL_HANDLE, s->out_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  hdi    = { VK_NULL_HANDLE, s->hw_depth_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  hni    = { VK_NULL_HANDLE, s->hw_nrm_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  hai    = { VK_NULL_HANDLE, s->hw_alb_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  rhdi   = { VK_NULL_HANDLE, s->rhw_depth_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  rhni   = { VK_NULL_HANDLE, s->rhw_nrm_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkDescriptorImageInfo  rhai   = { VK_NULL_HANDLE, s->rhw_alb_view, VL_S3D_IMAGE_LAYOUT_GENERAL };
    VkImageView tex_v = s->has_tex_arr ? s->tex_arr_view : s->dummy_tex_view;
    VkSampler   tex_s = s->has_tex_arr ? s->tex_arr_samp : s->dummy_tex_samp;
    VkDescriptorImageInfo  tex_ii = { tex_s, tex_v, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo  sh_ii  = { s->sh_samp, s->sh_z_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };

    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        VkDescriptorBufferInfo u_bi  = { s->ubo_buf[f].buf,     0, VL_SOL_UBO_SIZE };
        VkDescriptorBufferInfo ou_bi = { s->out_ubo_buf[f].buf, 0, 128u };
        VkDescriptorBufferInfo i_bi  = { s->inst_buf[f].buf,    0, VL_SOL_INST_BYTES };
        VkDescriptorBufferInfo e_bi  = { s->entry_buf[f].buf,   0, VL_SOL_ENTRY_BYTES };

        /* Compute Descriptor Set (0..20) */
        VkWriteDescriptorSet ws[21];
        memset(ws, 0, sizeof(ws));
        for (uint32_t k = 0u; k < 21u; k++) {
            ws[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            ws[k].dstSet = s->ds[f]; ws[k].dstBinding = k; ws[k].descriptorCount = 1u;
        }
        ws[0].descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo  = &u_bi;
        ws[1].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo  = &p_bi;
        ws[2].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo  = &i_bi;
        ws[3].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo  = &e_bi;
        ws[4].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo  = &d_bi;
        ws[5].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[5].pBufferInfo  = &n_bi;
        ws[6].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[6].pBufferInfo  = &rd_bi;
        ws[7].descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[7].pBufferInfo  = &rn_bi;
        ws[8].descriptorType  = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[8].pImageInfo   = &oi;
        ws[9].descriptorType  = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[9].pImageInfo   = &hdi;
        ws[10].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[10].pImageInfo  = &hni;
        ws[11].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[11].pImageInfo  = &rhdi;
        ws[12].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[12].pImageInfo  = &rhni;
        ws[13].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[13].pBufferInfo = &uv_bi;
        ws[14].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[14].pBufferInfo = &ou_bi;
        ws[15].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[15].pImageInfo = &tex_ii;
        ws[16].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[16].pImageInfo = &sh_ii;
        ws[17].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[17].pBufferInfo = &a_bi;
        ws[18].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[18].pBufferInfo = &ra_bi;
        ws[19].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[19].pImageInfo  = &hai;
        ws[20].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;    ws[20].pImageInfo  = &rhai;

        g_vk.vkUpdateDescriptorSets(c->device, 21u, ws, 0u, NULL);

        /* Hardware Graphics & Shadow Descriptor Set (0..6) */
        VkWriteDescriptorSet hws[7];
        memset(hws, 0, sizeof(hws));
        for (uint32_t k = 0u; k < 7u; k++) {
            hws[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            hws[k].dstSet = s->hw_ds[f]; hws[k].dstBinding = k; hws[k].descriptorCount = 1u;
        }
        hws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; hws[0].pBufferInfo = &u_bi;
        hws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; hws[1].pBufferInfo = &p_bi;
        hws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; hws[2].pBufferInfo = &i_bi;
        hws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; hws[3].pBufferInfo = &e_bi;
        hws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; hws[4].pBufferInfo = &uv_bi;
        hws[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; hws[5].pBufferInfo = &ou_bi;
        hws[6].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; hws[6].pImageInfo = &tex_ii;

        g_vk.vkUpdateDescriptorSets(c->device, 7u, hws, 0u, NULL);
    }
}

static int vl_sol_ensure_render_pass(VLContext* c, VLSolarisState* s) {
    if (s->hw_rp) return VL_VK_OK;
    VkAttachmentDescription atts[4];
    memset(atts, 0, sizeof(atts));
    /* 0: hw_depth, 1: hw_nrm, 2: hw_alb (all R32_UINT, cleared to 0, -> GENERAL) */
    atts[0].format = VL_SOL_FMT_R32_UINT;
    atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = VL_S3D_IMAGE_LAYOUT_GENERAL;

    atts[1] = atts[0];
    atts[2] = atts[0];

    /* 3: hw_z (D32_SFLOAT, cleared to 1.0, transient depth buffer) */
    atts[3].format = VK_FORMAT_D32_SFLOAT;
    atts[3].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[3].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[3].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[3].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[3].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[3].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[3].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT;

    VkAttachmentReference col_refs[3] = {
        { 0u, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT },
        { 1u, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT },
        { 2u, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT },
    };
    VkAttachmentReference dep_ref = { 3u, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };

    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 3u;
    sub.pColorAttachments = col_refs;
    sub.pDepthStencilAttachment = &dep_ref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATT_WRITE;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATT_READ | VK_ACCESS_DEPTH_STENCIL_ATT_WRITE;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 4u;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1u;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2u;
    rpci.pDependencies = deps;
    if (g_vk.vkCreateRenderPass(c->device, &rpci, NULL, &s->hw_rp) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateRenderPass failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_sol_ensure_descriptors(VLContext* c, VLSolarisState* s) {
    if (s->dsl && s->hw_dsl && s->layout && s->hw_layout && s->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[4] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VL_SOL_FRAMES * 4u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VL_SOL_FRAMES * 14u },
        { VL_S3D_DESC_TYPE_STORAGE_IMAGE, VL_SOL_FRAMES * 7u },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VL_SOL_FRAMES * 3u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = VL_SOL_FRAMES * 2u;
    dpci.poolSizeCount = 4u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &s->desc_pool) != VK_SUCCESS) {
        vl_set_err("solaris vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    /* Compute DSL: bindings 0..20 */
    VkDescriptorSetLayoutBinding binds[21];
    memset(binds, 0, sizeof(binds));
    for (uint32_t i = 0u; i < 21u; i++) {
        binds[i].binding = i;
        binds[i].descriptorCount = 1u;
        binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    for (uint32_t i = 1u; i <= 7u; i++) binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    for (uint32_t i = 8u; i <= 12u; i++) binds[i].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    binds[13].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    binds[14].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[15].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binds[16].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binds[17].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    binds[18].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    binds[19].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    binds[20].descriptorType = VL_S3D_DESC_TYPE_STORAGE_IMAGE;
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 21u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &s->dsl) != VK_SUCCESS) {
        vl_set_err("solaris compute vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    /* Graphics & Shadow DSL: bindings 0..6 */
    VkDescriptorSetLayoutBinding hbinds[7];
    memset(hbinds, 0, sizeof(hbinds));
    hbinds[0].binding = 0u; hbinds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    hbinds[0].descriptorCount = 1u; hbinds[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    for (uint32_t i = 1u; i <= 4u; i++) {
        hbinds[i].binding = i; hbinds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        hbinds[i].descriptorCount = 1u; hbinds[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    }
    hbinds[5].binding = 5u; hbinds[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    hbinds[5].descriptorCount = 1u; hbinds[5].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    hbinds[6].binding = 6u; hbinds[6].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    hbinds[6].descriptorCount = 1u; hbinds[6].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo hdslci = {0};
    hdslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    hdslci.bindingCount = 7u;
    hdslci.pBindings = hbinds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &hdslci, NULL, &s->hw_dsl) != VK_SUCCESS) {
        vl_set_err("solaris graphics vkCreateDescriptorSetLayout failed");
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
        vl_set_err("solaris compute vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    for (uint32_t i = 0u; i < VL_SOL_FRAMES; i++) set_layouts[i] = s->hw_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, s->hw_ds) != VK_SUCCESS) {
        vl_set_err("solaris graphics vkAllocateDescriptorSets failed");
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
        vl_set_err("solaris compute vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkPushConstantRange hpcr = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, VL_SOL_PUSH_SIZE };
    VkPipelineLayoutCreateInfo hplci = {0};
    hplci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    hplci.setLayoutCount = 1u;
    hplci.pSetLayouts = &s->hw_dsl;
    hplci.pushConstantRangeCount = 1u;
    hplci.pPushConstantRanges = &hpcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &hplci, NULL, &s->hw_layout) != VK_SUCCESS) {
        vl_set_err("solaris graphics vkCreatePipelineLayout failed");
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

    int rc;
    if ((rc = vl_sol_ensure_render_pass(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_outdoor_resources(c, s)) != VL_VK_OK) return rc;

    /* Final RGBA8 output storage image */
    if ((rc = vl_sol_create_img2d(c, w, h, VK_FORMAT_R8G8B8A8_UNORM,
                                  VL_S3D_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                  VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->out_img, &s->out_mem, &s->out_view)) != VL_VK_OK) {
        vl_sol_destroy_targets(c, s);
        return rc;
    }

    /* Hardware MRT Visibility images (R32_UINT, COLOR_ATTACHMENT | STORAGE) + D32_SFLOAT depth */
    VkFlags vis_img_usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VL_S3D_IMAGE_USAGE_STORAGE_BIT;
    if ((rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->hw_depth_img, &s->hw_depth_mem, &s->hw_depth_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->hw_nrm_img, &s->hw_nrm_mem, &s->hw_nrm_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->hw_alb_img, &s->hw_alb_mem, &s->hw_alb_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->rhw_depth_img, &s->rhw_depth_mem, &s->rhw_depth_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->rhw_nrm_img, &s->rhw_nrm_mem, &s->rhw_nrm_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VL_SOL_FMT_R32_UINT, vis_img_usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                  &s->rhw_alb_img, &s->rhw_alb_mem, &s->rhw_alb_view)) != VL_VK_OK ||
        (rc = vl_sol_create_img2d(c, w, h, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                  VK_IMAGE_ASPECT_DEPTH_BIT,
                                  &s->hw_z_img, &s->hw_z_mem, &s->hw_z_view)) != VL_VK_OK) {
        vl_sol_destroy_targets(c, s);
        return rc;
    }

    VkImageView fb_atts[4] = { s->hw_depth_view, s->hw_nrm_view, s->hw_alb_view, s->hw_z_view };
    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = s->hw_rp;
    fbci.attachmentCount = 4u;
    fbci.pAttachments = fb_atts;
    fbci.width = w;
    fbci.height = h;
    fbci.layers = 1u;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &s->hw_fb) != VK_SUCCESS) {
        vl_sol_destroy_targets(c, s);
        return VL_VK_ERR_INTERNAL;
    }
    VkImageView rfb_atts[4] = { s->rhw_depth_view, s->rhw_nrm_view, s->rhw_alb_view, s->hw_z_view };
    fbci.pAttachments = rfb_atts;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &s->rhw_fb) != VK_SUCCESS) {
        vl_sol_destroy_targets(c, s);
        return VL_VK_ERR_INTERNAL;
    }

    VkFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if ((rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->depth_buf,  &s->depth_mem))  != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->nrm_buf,    &s->nrm_mem))    != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->alb_buf,    &s->alb_mem))    != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->rdepth_buf, &s->rdepth_mem)) != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->rnrm_buf,   &s->rnrm_mem))   != VL_VK_OK ||
        (rc = vl_s3d_create_devlocal_buf(c, need, usage, &s->ralb_buf,   &s->ralb_mem))   != VL_VK_OK) {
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

static int vl_sol_make_comp_pipe(VLContext* c, VLSolarisState* s, const uint8_t* spv, uint32_t len,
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

static int vl_sol_make_hw_pipe(VLContext* c, VLSolarisState* s,
                               const uint8_t* vert_spv, uint32_t vert_len,
                               const uint8_t* frag_spv, uint32_t frag_len,
                               VkShaderModule* out_vm, VkShaderModule* out_fm, VkPipeline* out_pipe) {
    VkShaderModule vm = VK_NULL_HANDLE, fm = VK_NULL_HANDLE;
    int rc = vl_create_shader_mod(c->device, vert_spv, vert_len, &vm);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, frag_spv, frag_len, &fm);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, vm, NULL); return rc; }

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vm;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fm;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;

    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1u;
    vp.scissorCount = 1u;

    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

    VkPipelineColorBlendAttachmentState cba[3];
    memset(cba, 0, sizeof(cba));
    cba[0].colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    cba[1].colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    cba[2].colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 3u;
    cb.pAttachments = cba;

    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2u;
    dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2u;
    gpci.pStages = stages;
    gpci.pVertexInputState = &vi;
    gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp;
    gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms;
    gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb;
    gpci.pDynamicState = &dyn;
    gpci.layout = s->hw_layout;
    gpci.renderPass = s->hw_rp;
    gpci.subpass = 0u;

    VkPipeline pipe = VK_NULL_HANDLE;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &gpci, NULL, &pipe) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, vm, NULL);
        g_vk.vkDestroyShaderModule(c->device, fm, NULL);
        vl_set_err("solaris vkCreateGraphicsPipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    *out_vm = vm;
    *out_fm = fm;
    *out_pipe = pipe;
    return VL_VK_OK;
}

static void vl_sol_upload_frame_data(VLSolarisState* s, uint32_t slot,
                                     const uint8_t* ubo_256b,
                                     const float* inst_f32, uint32_t inst_len,
                                     const uint32_t* draw_u32, uint32_t draw_len,
                                     const uint32_t* refl_u32, uint32_t refl_len) {
    memcpy(s->ubo_buf[slot].mapped, ubo_256b, VL_SOL_UBO_SIZE);
    vl_sol_upload_outdoor_ubo(s, slot, ubo_256b);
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
                                   uint32_t dot_draw, uint32_t dot_refl,
                                   uint32_t hw_draw_off, uint32_t hw_draw_cnt,
                                   uint32_t hw_refl_off, uint32_t hw_refl_cnt,
                                   int with_ts) {
    if (with_ts && s->has_timestamps) {
        s->fn_reset_qpool(cmd, s->qpool, slot * 2u, 2u);
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->qpool, slot * 2u);
    }

    /* Clear Compute Nano-Dot buffers */
    s->fn_fill_buf(cmd, s->depth_buf,  0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->nrm_buf,    0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->alb_buf,    0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->rdepth_buf, 0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->rnrm_buf,   0u, s->vis_bytes, 0u);
    s->fn_fill_buf(cmd, s->ralb_buf,   0u, s->vis_bytes, 0u);

    uint32_t ubo_flags = 0u;
    memcpy(&ubo_flags, (const uint8_t*)s->ubo_buf[slot].mapped + 188u, 4u); /* ubo[11].w */
    vl_sol_record_shadow_pass(s, cmd, slot, dot_draw, hw_draw_off, hw_draw_cnt, ubo_flags);

    VkViewport vp = { 0.0f, 0.0f, (float)s->width, (float)s->height, 0.0f, 1.0f };
    VkRect2D sc = { { 0, 0 }, { s->width, s->height } };
    VkClearValue clears[4];
    memset(clears, 0, sizeof(clears));
    clears[3].depthStencil.depth = 1.0f;

    /* =====================================================================
     * HYBRID PATH A: Hardware Curved PN-Triangle Graphics Passes (0 atomics)
     * ===================================================================== */
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = s->hw_rp;
    rpbi.framebuffer = s->hw_fb;
    rpbi.renderArea.extent.width = s->width;
    rpbi.renderArea.extent.height = s->height;
    rpbi.clearValueCount = 4u;
    rpbi.pClearValues = clears;
    g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0u);
    if (hw_draw_cnt > 0u) {
        uint32_t hpc0[2] = { 0u, hw_draw_off };
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->hw_pipe);
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->hw_layout, 0u, 1u, &s->hw_ds[slot], 0u, NULL);
        g_vk.vkCmdPushConstants(cmd, s->hw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, VL_SOL_PUSH_SIZE, hpc0);
        g_vk.vkCmdDraw(cmd, VL_SOL_HW_VERTS_PER_PATCH, hw_draw_cnt, 0u, 0u);
    }
    g_vk.vkCmdEndRenderPass(cmd);

    rpbi.framebuffer = s->rhw_fb;
    g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0u);
    if (hw_refl_cnt > 0u) {
        uint32_t hpc2[2] = { 2u, VL_SOL_MAX_DRAW_ENTRIES + hw_refl_off };
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->hw_pipe);
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->hw_layout, 0u, 1u, &s->hw_ds[slot], 0u, NULL);
        g_vk.vkCmdPushConstants(cmd, s->hw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, VL_SOL_PUSH_SIZE, hpc2);
        g_vk.vkCmdDraw(cmd, VL_SOL_HW_VERTS_PER_PATCH, hw_refl_cnt, 0u, 0u);
    }
    g_vk.vkCmdEndRenderPass(cmd);

    /* Barrier: transfer clears + output image layout -> compute */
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

    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->layout, 0u, 1u, &s->ds[slot], 0u, NULL);

    /* =====================================================================
     * HYBRID PATH B: Compute Sub-Pixel Nano-Dot Rasterizer (tiny patches)
     * ===================================================================== */
    if (dot_draw > 0u || dot_refl > 0u) {
        uint32_t pc0[2] = { 0u, 0u };
        uint32_t pc1[2] = { 1u, 0u };
        uint32_t pc2[2] = { 2u, VL_SOL_MAX_DRAW_ENTRIES };
        uint32_t pc3[2] = { 3u, VL_SOL_MAX_DRAW_ENTRIES };

        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->raster_pipe);
        if (dot_draw > 0u) {
            g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc0);
            g_vk.vkCmdDispatch(cmd, dot_draw, 1u, 1u);
        }
        if (dot_refl > 0u) {
            g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc2);
            g_vk.vkCmdDispatch(cmd, dot_refl, 1u, 1u);
        }

        VkMemoryBarrier mb1 = {0};
        mb1.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        mb1.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        mb1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                  VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb1, 0u, NULL, 0u, NULL);

        if (dot_draw > 0u) {
            g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc1);
            g_vk.vkCmdDispatch(cmd, dot_draw, 1u, 1u);
        }
        if (dot_refl > 0u) {
            g_vk.vkCmdPushConstants(cmd, s->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, VL_SOL_PUSH_SIZE, pc3);
            g_vk.vkCmdDispatch(cmd, dot_refl, 1u, 1u);
        }

        VkMemoryBarrier mb2 = {0};
        mb2.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        mb2.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        mb2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                  VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 1u, &mb2, 0u, NULL, 0u, NULL);
    }

    /* =====================================================================
     * UNIFIED HYBRID RESOLVE: Per-pixel HW + Dot fusion + PBR + AgX + HUD
     * ===================================================================== */
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s->resolve_pipe);
    g_vk.vkCmdDispatch(cmd, (s->width + 7u) >> 3, (s->height + 7u) >> 3, 1u);

    if (with_ts && s->has_timestamps) {
        s->fn_write_ts(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, s->qpool, slot * 2u + 1u);
    }
}

static void vl_sol_parse_ubo_counts(const uint8_t* ubo_256b, uint32_t draw_len, uint32_t refl_len,
                                    uint32_t* out_w, uint32_t* out_h,
                                    uint32_t* out_dot_draw, uint32_t* out_dot_refl,
                                    uint32_t* out_hw_draw_off, uint32_t* out_hw_draw_cnt,
                                    uint32_t* out_hw_refl_off, uint32_t* out_hw_refl_cnt,
                                    uint32_t* out_upload_draw, uint32_t* out_upload_refl) {
    uint32_t hdr0[4], hdr12[4];
    memcpy(hdr0, ubo_256b, 16u);
    memcpy(hdr12, ubo_256b + 192u, 16u); /* [12] = hw_draw_off, hw_draw_cnt, hw_refl_off, hw_refl_cnt */
    *out_w = hdr0[0];
    *out_h = hdr0[1];
    uint32_t max_d = draw_len > VL_SOL_MAX_DRAW_ENTRIES ? VL_SOL_MAX_DRAW_ENTRIES : draw_len;
    uint32_t max_r = refl_len > VL_SOL_MAX_REFL_ENTRIES ? VL_SOL_MAX_REFL_ENTRIES : refl_len;
    uint32_t dd = hdr0[2] < max_d ? hdr0[2] : max_d;
    uint32_t dr = hdr0[3] < max_r ? hdr0[3] : max_r;
    uint32_t hdo = hdr12[0] < max_d ? hdr12[0] : max_d;
    uint32_t hdc = hdr12[1];
    if (hdo + hdc > max_d) hdc = max_d - hdo;
    uint32_t hro = hdr12[2] < max_r ? hdr12[2] : max_r;
    uint32_t hrc = hdr12[3];
    if (hro + hrc > max_r) hrc = max_r - hro;

    *out_dot_draw = dd;
    *out_dot_refl = dr;
    *out_hw_draw_off = hdo;
    *out_hw_draw_cnt = hdc;
    *out_hw_refl_off = hro;
    *out_hw_refl_cnt = hrc;
    uint32_t up_d = dd > (hdo + hdc) ? dd : (hdo + hdc);
    uint32_t up_r = dr > (hro + hrc) ? dr : (hro + hrc);
    *out_upload_draw = up_d;
    *out_upload_refl = up_r;
}

uint64_t vl_vk_now_us(void) {
    return vl_now_us();
}

int32_t vl_vk_solaris_set_pipelines(uint64_t handle,
                                    const uint8_t* hw_vert_spv, uint32_t hw_vert_len,
                                    const uint8_t* hw_frag_spv, uint32_t hw_frag_len,
                                    const uint8_t* raster_spv, uint32_t raster_len,
                                    const uint8_t* resolve_spv, uint32_t resolve_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!hw_vert_spv || hw_vert_len < 20u || !hw_frag_spv || hw_frag_len < 20u ||
        !raster_spv || raster_len < 20u || !resolve_spv || resolve_len < 20u) {
        vl_set_err("solaris invalid SPIR-V arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);

    int rc;
    if ((rc = vl_sol_ensure_render_pass(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_descriptors(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_sync(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_outdoor_resources(c, s)) != VL_VK_OK) return rc;

    VkShaderModule hvm = 0, hfm = 0, rm = 0, resm = 0;
    VkPipeline hp = 0, rp = 0, resp = 0;
    if ((rc = vl_sol_make_hw_pipe(c, s, hw_vert_spv, hw_vert_len, hw_frag_spv, hw_frag_len, &hvm, &hfm, &hp)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_make_comp_pipe(c, s, raster_spv, raster_len, &rm, &rp)) != VL_VK_OK) {
        g_vk.vkDestroyPipeline(c->device, hp, NULL);
        g_vk.vkDestroyShaderModule(c->device, hvm, NULL);
        g_vk.vkDestroyShaderModule(c->device, hfm, NULL);
        return rc;
    }
    if ((rc = vl_sol_make_comp_pipe(c, s, resolve_spv, resolve_len, &resm, &resp)) != VL_VK_OK) {
        g_vk.vkDestroyPipeline(c->device, hp, NULL);
        g_vk.vkDestroyShaderModule(c->device, hvm, NULL);
        g_vk.vkDestroyShaderModule(c->device, hfm, NULL);
        g_vk.vkDestroyPipeline(c->device, rp, NULL);
        g_vk.vkDestroyShaderModule(c->device, rm, NULL);
        return rc;
    }

    if (s->hw_pipe)      g_vk.vkDestroyPipeline(c->device, s->hw_pipe, NULL);
    if (s->hw_vert_mod)  g_vk.vkDestroyShaderModule(c->device, s->hw_vert_mod, NULL);
    if (s->hw_frag_mod)  g_vk.vkDestroyShaderModule(c->device, s->hw_frag_mod, NULL);
    if (s->raster_pipe)  g_vk.vkDestroyPipeline(c->device, s->raster_pipe, NULL);
    if (s->resolve_pipe) g_vk.vkDestroyPipeline(c->device, s->resolve_pipe, NULL);
    if (s->raster_mod)   g_vk.vkDestroyShaderModule(c->device, s->raster_mod, NULL);
    if (s->resolve_mod)  g_vk.vkDestroyShaderModule(c->device, s->resolve_mod, NULL);

    s->hw_vert_mod = hvm; s->hw_frag_mod = hfm; s->hw_pipe = hp;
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
                              VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              0u, 1u, &mb, 0u, NULL, 0u, NULL);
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
    uint32_t w, h, dd, dr, hdo, hdc, hro, hrc, upd, upr;
    vl_sol_parse_ubo_counts(ubo_256b, draw_len, refl_len, &w, &h, &dd, &dr, &hdo, &hdc, &hro, &hrc, &upd, &upr);

    uint64_t need_bytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < need_bytes) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_sol_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &s->readback_buf, (VkDeviceSize)need_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = s->frame_slot;
    g_vk.vkWaitForFences(c->device, 1u, &s->fence[slot], VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &s->fence[slot]);
    vl_sol_upload_frame_data(s, slot, ubo_256b, inst_f32, inst_len, draw_u32, upd, refl_u32, upr);

    uint64_t t0 = vl_now_us();
    VkCommandBuffer cmd = s->cmd[slot];
    g_vk.vkResetCommandBuffer(cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(cmd, &bi);

    vl_sol_record_dispatch(s, cmd, slot, dd, dr, hdo, hdc, hro, hrc, 1);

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
        st.draw_calls = (hdc > 0u ? 1u : 0u) + (hrc > 0u ? 1u : 0u);
        st.triangles = (hdc + hrc) * 16u;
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
    uint32_t w, h, dd, dr, hdo, hdc, hro, hrc, upd, upr;
    vl_sol_parse_ubo_counts(ubo_256b, draw_len, refl_len, &w, &h, &dd, &dr, &hdo, &hdc, &hro, &hrc, &upd, &upr);

    int rc = vl_sol_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;

    for (uint32_t sl = 0u; sl < VL_SOL_FRAMES; sl++) {
        vl_sol_upload_frame_data(s, sl, ubo_256b, inst_f32, inst_len, draw_u32, upd, refl_u32, upr);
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

        vl_sol_record_dispatch(s, cmd, slot, dd, dr, hdo, hdc, hro, hrc, 1);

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
    uint32_t w, h, dd, dr, hdo, hdc, hro, hrc, upd, upr;
    vl_sol_parse_ubo_counts(ubo_256b, draw_len, refl_len, &w, &h, &dd, &dr, &hdo, &hdc, &hro, &hrc, &upd, &upr);

    int rc = vl_sol_ensure_targets(c, s, w, h);
    if (rc != VL_VK_OK) return rc;

    if (!win->swapchain ||
        (win->width > 0u && win->height > 0u && (win->width != win->sc_w || win->height != win->sc_h))) {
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
    vl_sol_upload_frame_data(s, slot, ubo_256b, inst_f32, inst_len, draw_u32, upd, refl_u32, upr);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi);

    vl_sol_record_dispatch(s, win->sc_cmd, slot, dd, dr, hdo, hdc, hro, hrc, 0);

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
        st.draw_calls = (hdc > 0u ? 1u : 0u) + (hrc > 0u ? 1u : 0u);
        st.triangles = (hdc + hrc) * 16u;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}

#include "vl_vulkan_solaris_outdoor.inc"
