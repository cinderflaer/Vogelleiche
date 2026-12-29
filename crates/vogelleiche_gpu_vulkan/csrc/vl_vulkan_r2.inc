/*
 * vl_vulkan_r2.inc - Complete GPU Roadmap (R2) Vulkan 1.2+ extensions.
 *
 * Included by vl_vulkan.c. Implements:
 *   - 5-map PBR (albedo, normal, mr, ao, emissive) + 3-cascade CSM depth atlas
 *   - 4x MSAA color+depth render pass with hardware resolve into HDR16F
 *   - 1x depth pre-pass for SSAO & Motion Blur
 *   - SSAO, Motion Blur, and SMAA edge/blend fullscreen passes
 *   - Generic RenderGraph topological pass-order executor
 *   - Live atomic shader hot-reload (vl_vk_reload_shader_spv)
 *   - Rich GPU UI (9-slice, rounded-rect SDF, box-shadow, gradient, glyph)
 *   - GPU indirect frustum culling + vkCmdDrawIndexedIndirect
 *   - 4-bone skeletal skinning + 4 morph-target delta blends
 *   - Live clustered forward light-grid compute dispatch
 *   - Live Solari ReSTIR direct-lighting reservoir compute dispatch
 */

#define VL_R2_PASS_CSM        (1u << 0)
#define VL_R2_PASS_PBR        (1u << 1)
#define VL_R2_PASS_SSAO       (1u << 2)
#define VL_R2_PASS_MBLUR      (1u << 3)
#define VL_R2_PASS_BLOOM      (1u << 4)
#define VL_R2_PASS_COMPOSITE  (1u << 5)
#define VL_R2_PASS_SMAA       (1u << 6)
#define VL_R2_PASS_UI_RICH    (1u << 7)

#define VL_R2_ORD_CSM         1u
#define VL_R2_ORD_PBR         2u
#define VL_R2_ORD_SSAO        3u
#define VL_R2_ORD_MBLUR       4u
#define VL_R2_ORD_BLOOM       5u
#define VL_R2_ORD_COMPOSITE   6u
#define VL_R2_ORD_SMAA        7u
#define VL_R2_ORD_UI_RICH     8u

#define VL_R2_CSM_UBO_SIZE        224u
#define VL_R2_SSAO_UBO_SIZE       48u
#define VL_R2_MBLUR_UBO_SIZE      80u
#define VL_R2_MORPH_UBO_SIZE      32u
#define VL_R2_SOLARI_RES_SIZE     48u
#define VL_R2_UI_RICH_QUAD_SIZE   128u
#define VL_R2_UI_RICH_STRIDE      256u
#define VL_R2_INDIRECT_CMD_SIZE   20u

#define VL_R2_RELOAD_PBR3D_VERT       0u
#define VL_R2_RELOAD_PBR3D_FRAG       1u
#define VL_R2_RELOAD_QUAD2D_VERT      2u
#define VL_R2_RELOAD_QUAD2D_FRAG      3u
#define VL_R2_RELOAD_PBR_FULL_VERT    4u
#define VL_R2_RELOAD_PBR_FULL_FRAG    5u
#define VL_R2_RELOAD_SSAO_FRAG        6u
#define VL_R2_RELOAD_MBLUR_FRAG       7u
#define VL_R2_RELOAD_SMAA_FRAG        8u
#define VL_R2_RELOAD_UI_RICH_VERT     9u
#define VL_R2_RELOAD_UI_RICH_FRAG    10u
#define VL_R2_RELOAD_COMPUTE_SCALE   11u
#define VL_R2_RELOAD_INDIRECT_CULL   12u
#define VL_R2_RELOAD_CLUSTER_LIGHTS  13u
#define VL_R2_RELOAD_SOLARI_RESTIR   14u
#define VL_R2_RELOAD_COMP_R2_FRAG    15u

typedef struct {
    uint32_t tex_id;
    uint32_t index_offset;
    uint32_t index_count;
    uint32_t has_scissor;
    uint32_t sx;
    uint32_t sy;
    uint32_t sw;
    uint32_t sh;
    uint8_t  quad_ubo[VL_R2_UI_RICH_QUAD_SIZE];
} VLRichUiDraw;

_Static_assert(sizeof(VLRichUiDraw) == 160, "VLRichUiDraw layout mismatch");

typedef struct {
    /* Sampler shared across R2 fullscreen & depth reads */
    VkSampler             lin_sampler;
    VkSampler             near_sampler;

    /* 3-cascade CSM atlas (3*S x S horizontal tiles, D32_SFLOAT) */
    uint32_t              csm_size;
    VkImage               csm_img;
    VkDeviceMemory        csm_mem;
    VkImageView           csm_view;
    VkRenderPass          csm_rp;
    VkFramebuffer         csm_fb;
    VkShaderModule        csm_v_mod;
    VkDescriptorSetLayout csm_dsl;
    VkDescriptorSet       csm_ds[3];
    VkDescriptorSet       scene_depth_ds;
    VkPipelineLayout      csm_layout;
    VkPipeline            csm_pipe;
    VLBuffer              csm_tile_ubo[3];

    /* R2 render targets sized to (c->width, c->height) */
    uint32_t              target_w;
    uint32_t              target_h;
    uint32_t              hdr_fmt;
    VkImage               msaa_color_img, msaa_depth_img;
    VkDeviceMemory        msaa_color_mem, msaa_depth_mem;
    VkImageView           msaa_color_view, msaa_depth_view;
    VkImage               hdr_img, depth_img, ssao_img, mblur_img, comp_img;
    VkDeviceMemory        hdr_mem, depth_mem, ssao_mem, mblur_mem, comp_mem;
    VkImageView           hdr_view, depth_view, ssao_view, mblur_view, comp_view;
    VkRenderPass          msaa_rp, hdr_1x_rp, depth_only_rp, fs_hdr_rp, fs_rgba_rp;
    VkRenderPass          final_rp, ui_overlay_rp;
    VkFramebuffer         msaa_fb, hdr_1x_fb, depth_only_fb, ssao_fb, mblur_fb, comp_fb, final_fb, ui_overlay_fb;
    VkPipeline            depth_prepass_pipe;

    /* 5-map PBR + CSM */
    VkShaderModule        pbr_full_v_mod, pbr_full_f_mod;
    VkDescriptorSetLayout pbr_full_dsl;
    VkDescriptorSet       pbr_full_ds;
    VkPipelineLayout      pbr_full_layout;
    VkPipeline            pbr_full_msaa_pipe, pbr_full_1x_pipe;
    VLBuffer              csm_ubo_buf;

    /* Fullscreen post-process passes: SSAO, MotionBlur, CompositeR2, SMAA */
    VkShaderModule        fs_v_mod, ssao_f_mod, mblur_f_mod, comp_r2_f_mod, smaa_f_mod;
    VkDescriptorSetLayout ssao_dsl, mblur_dsl, comp_r2_dsl, smaa_dsl;
    VkDescriptorSet       ssao_ds, mblur_ds, comp_r2_ds, smaa_ds;
    VkPipelineLayout      ssao_layout, mblur_layout, comp_r2_layout, smaa_layout;
    VkPipeline            ssao_pipe, mblur_pipe, comp_r2_pipe, comp_r2_final_pipe, smaa_pipe;
    VLBuffer              ssao_ubo_buf, mblur_ubo_buf, smaa_ubo_buf;
    VkImage               zero_img;
    VkDeviceMemory        zero_mem;
    VkImageView           zero_view;
    VkFramebuffer         zero_fb;

    /* Rich UI (dynamic UBO stride 256B + per-texture descriptor set) */
    VkShaderModule        ui_rich_v_mod, ui_rich_f_mod;
    VkDescriptorSetLayout ui_rich_dsl;
    VkPipelineLayout      ui_rich_layout;
    VkPipeline            ui_rich_pipe;
    VLBuffer              ui_rich_ubo_buf;
    VkDescriptorSet       ui_rich_ds[VL_MAX_TEXTURES + 1];
    int                   has_r2_pipelines;

    /* Indirect frustum cull + vkCmdDrawIndexedIndirect */
    VkShaderModule        icull_mod;
    VkDescriptorSetLayout icull_dsl;
    VkDescriptorSet       icull_ds;
    VkPipelineLayout      icull_layout;
    VkPipeline            icull_pipe;
    VLBuffer              icull_ubo_buf, icull_sph_buf, icull_vis_buf, icull_cmd_buf;
    int                   has_icull_pipeline;

    /* Morph + 4-bone skinning */
    VkShaderModule        mskin_v_mod, mskin_f_mod;
    VkDescriptorSetLayout mskin_dsl;
    VkDescriptorSet       mskin_ds;
    VkPipelineLayout      mskin_layout;
    VkPipeline            mskin_pipe;
    VLBuffer              mskin_v_buf, mskin_bone_buf, mskin_weights_buf, mskin_deltas_buf;
    int                   has_mskin_pipeline;

    /* Clustered forward light grid compute */
    VkShaderModule        clight_mod;
    VkDescriptorSetLayout clight_dsl;
    VkDescriptorSet       clight_ds;
    VkPipelineLayout      clight_layout;
    VkPipeline            clight_pipe;
    VLBuffer              clight_ubo_buf, clight_centers_buf, clight_lights_buf, clight_masks_buf;
    int                   has_clight_pipeline;

    /* Solari ReSTIR GI compute */
    VkShaderModule        restir_mod;
    VkDescriptorSetLayout restir_dsl;
    VkDescriptorSet       restir_ds;
    VkPipelineLayout      restir_layout;
    VkPipeline            restir_pipe;
    VLBuffer              restir_ubo_buf, restir_lights_buf, restir_gbuf_buf;
    VLBuffer              restir_prev_buf, restir_out_buf;
    int                   has_restir_pipeline;
} VLR2State;

static VLR2State* vl_r2_state(VLContext* c) {
    if (!c->r2) {
        c->r2 = calloc(1, sizeof(VLR2State));
    }
    return (VLR2State*)c->r2;
}

static int vl_r2_create_image(VLContext* c, uint32_t w, uint32_t h, uint32_t fmt, uint32_t samples,
                              VkFlags usage, VkFlags aspect,
                              VkImage* out_img, VkDeviceMemory* out_mem, VkImageView* out_view) {
    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1;
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = samples;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, out_img) != VK_SUCCESS) {
        vl_set_err("R2 vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, *out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) {
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, out_mem) != VK_SUCCESS) {
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindImageMemory(c->device, *out_img, *out_mem, 0) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, *out_mem, NULL);
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        return VL_VK_ERR_INTERNAL;
    }
    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = *out_img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = fmt;
    ivci.subresourceRange.aspectMask = aspect;
    ivci.subresourceRange.levelCount = 1;
    ivci.subresourceRange.layerCount = 1;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, out_view) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, *out_mem, NULL);
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static void vl_r2_destroy_img(VkDevice d, VkImage* img, VkDeviceMemory* mem, VkImageView* view) {
    if (*view) { g_vk.vkDestroyImageView(d, *view, NULL); *view = VK_NULL_HANDLE; }
    if (*img)  { g_vk.vkDestroyImage(d, *img, NULL); *img = VK_NULL_HANDLE; }
    if (*mem)  { g_vk.vkFreeMemory(d, *mem, NULL); *mem = VK_NULL_HANDLE; }
}

static void vl_r2_destroy_targets(VLContext* c, VLR2State* r) {
    VkDevice d = c->device;
    if (r->ui_overlay_fb) { g_vk.vkDestroyFramebuffer(d, r->ui_overlay_fb, NULL); r->ui_overlay_fb = 0; }
    if (r->final_fb)      { g_vk.vkDestroyFramebuffer(d, r->final_fb, NULL); r->final_fb = 0; }
    if (r->comp_fb)       { g_vk.vkDestroyFramebuffer(d, r->comp_fb, NULL); r->comp_fb = 0; }
    if (r->mblur_fb)      { g_vk.vkDestroyFramebuffer(d, r->mblur_fb, NULL); r->mblur_fb = 0; }
    if (r->ssao_fb)       { g_vk.vkDestroyFramebuffer(d, r->ssao_fb, NULL); r->ssao_fb = 0; }
    if (r->depth_only_fb) { g_vk.vkDestroyFramebuffer(d, r->depth_only_fb, NULL); r->depth_only_fb = 0; }
    if (r->hdr_1x_fb)     { g_vk.vkDestroyFramebuffer(d, r->hdr_1x_fb, NULL); r->hdr_1x_fb = 0; }
    if (r->msaa_fb)       { g_vk.vkDestroyFramebuffer(d, r->msaa_fb, NULL); r->msaa_fb = 0; }
    vl_r2_destroy_img(d, &r->comp_img, &r->comp_mem, &r->comp_view);
    vl_r2_destroy_img(d, &r->mblur_img, &r->mblur_mem, &r->mblur_view);
    vl_r2_destroy_img(d, &r->ssao_img, &r->ssao_mem, &r->ssao_view);
    vl_r2_destroy_img(d, &r->depth_img, &r->depth_mem, &r->depth_view);
    vl_r2_destroy_img(d, &r->hdr_img, &r->hdr_mem, &r->hdr_view);
    vl_r2_destroy_img(d, &r->msaa_depth_img, &r->msaa_depth_mem, &r->msaa_depth_view);
    vl_r2_destroy_img(d, &r->msaa_color_img, &r->msaa_color_mem, &r->msaa_color_view);
    r->target_w = 0;
    r->target_h = 0;
}

static void vl_r2_destroy_csm_target(VLContext* c, VLR2State* r) {
    if (r->csm_fb) { g_vk.vkDestroyFramebuffer(c->device, r->csm_fb, NULL); r->csm_fb = 0; }
    vl_r2_destroy_img(c->device, &r->csm_img, &r->csm_mem, &r->csm_view);
    r->csm_size = 0;
}

static void vl_cleanup_r2_slot(VLContext* c) {
    VLR2State* r = (VLR2State*)c->r2;
    if (!r) return;
    VkDevice d = c->device;
    if (d) {
        /* Pipelines & layouts */
        if (r->pbr_full_msaa_pipe) g_vk.vkDestroyPipeline(d, r->pbr_full_msaa_pipe, NULL);
        if (r->pbr_full_1x_pipe)   g_vk.vkDestroyPipeline(d, r->pbr_full_1x_pipe, NULL);
        if (r->depth_prepass_pipe) g_vk.vkDestroyPipeline(d, r->depth_prepass_pipe, NULL);
        if (r->csm_pipe)           g_vk.vkDestroyPipeline(d, r->csm_pipe, NULL);
        if (r->ssao_pipe)          g_vk.vkDestroyPipeline(d, r->ssao_pipe, NULL);
        if (r->mblur_pipe)         g_vk.vkDestroyPipeline(d, r->mblur_pipe, NULL);
        if (r->comp_r2_pipe)       g_vk.vkDestroyPipeline(d, r->comp_r2_pipe, NULL);
        if (r->comp_r2_final_pipe) g_vk.vkDestroyPipeline(d, r->comp_r2_final_pipe, NULL);
        if (r->smaa_pipe)          g_vk.vkDestroyPipeline(d, r->smaa_pipe, NULL);
        if (r->ui_rich_pipe)       g_vk.vkDestroyPipeline(d, r->ui_rich_pipe, NULL);
        if (r->icull_pipe)         g_vk.vkDestroyPipeline(d, r->icull_pipe, NULL);
        if (r->mskin_pipe)         g_vk.vkDestroyPipeline(d, r->mskin_pipe, NULL);
        if (r->clight_pipe)        g_vk.vkDestroyPipeline(d, r->clight_pipe, NULL);
        if (r->restir_pipe)        g_vk.vkDestroyPipeline(d, r->restir_pipe, NULL);

        if (r->pbr_full_layout) g_vk.vkDestroyPipelineLayout(d, r->pbr_full_layout, NULL);
        if (r->csm_layout)      g_vk.vkDestroyPipelineLayout(d, r->csm_layout, NULL);
        if (r->ssao_layout)     g_vk.vkDestroyPipelineLayout(d, r->ssao_layout, NULL);
        if (r->mblur_layout)    g_vk.vkDestroyPipelineLayout(d, r->mblur_layout, NULL);
        if (r->comp_r2_layout)  g_vk.vkDestroyPipelineLayout(d, r->comp_r2_layout, NULL);
        if (r->smaa_layout)     g_vk.vkDestroyPipelineLayout(d, r->smaa_layout, NULL);
        if (r->ui_rich_layout)  g_vk.vkDestroyPipelineLayout(d, r->ui_rich_layout, NULL);
        if (r->icull_layout)    g_vk.vkDestroyPipelineLayout(d, r->icull_layout, NULL);
        if (r->mskin_layout)    g_vk.vkDestroyPipelineLayout(d, r->mskin_layout, NULL);
        if (r->clight_layout)   g_vk.vkDestroyPipelineLayout(d, r->clight_layout, NULL);
        if (r->restir_layout)   g_vk.vkDestroyPipelineLayout(d, r->restir_layout, NULL);

        if (r->pbr_full_dsl) g_vk.vkDestroyDescriptorSetLayout(d, r->pbr_full_dsl, NULL);
        if (r->csm_dsl)      g_vk.vkDestroyDescriptorSetLayout(d, r->csm_dsl, NULL);
        if (r->ssao_dsl)     g_vk.vkDestroyDescriptorSetLayout(d, r->ssao_dsl, NULL);
        if (r->mblur_dsl)    g_vk.vkDestroyDescriptorSetLayout(d, r->mblur_dsl, NULL);
        if (r->comp_r2_dsl)  g_vk.vkDestroyDescriptorSetLayout(d, r->comp_r2_dsl, NULL);
        if (r->smaa_dsl)     g_vk.vkDestroyDescriptorSetLayout(d, r->smaa_dsl, NULL);
        if (r->ui_rich_dsl)  g_vk.vkDestroyDescriptorSetLayout(d, r->ui_rich_dsl, NULL);
        if (r->icull_dsl)    g_vk.vkDestroyDescriptorSetLayout(d, r->icull_dsl, NULL);
        if (r->mskin_dsl)    g_vk.vkDestroyDescriptorSetLayout(d, r->mskin_dsl, NULL);
        if (r->clight_dsl)   g_vk.vkDestroyDescriptorSetLayout(d, r->clight_dsl, NULL);
        if (r->restir_dsl)   g_vk.vkDestroyDescriptorSetLayout(d, r->restir_dsl, NULL);

        if (r->csm_v_mod)      g_vk.vkDestroyShaderModule(d, r->csm_v_mod, NULL);
        if (r->pbr_full_v_mod) g_vk.vkDestroyShaderModule(d, r->pbr_full_v_mod, NULL);
        if (r->pbr_full_f_mod) g_vk.vkDestroyShaderModule(d, r->pbr_full_f_mod, NULL);
        if (r->fs_v_mod)       g_vk.vkDestroyShaderModule(d, r->fs_v_mod, NULL);
        if (r->ssao_f_mod)     g_vk.vkDestroyShaderModule(d, r->ssao_f_mod, NULL);
        if (r->mblur_f_mod)    g_vk.vkDestroyShaderModule(d, r->mblur_f_mod, NULL);
        if (r->comp_r2_f_mod)  g_vk.vkDestroyShaderModule(d, r->comp_r2_f_mod, NULL);
        if (r->smaa_f_mod)     g_vk.vkDestroyShaderModule(d, r->smaa_f_mod, NULL);
        if (r->ui_rich_v_mod)  g_vk.vkDestroyShaderModule(d, r->ui_rich_v_mod, NULL);
        if (r->ui_rich_f_mod)  g_vk.vkDestroyShaderModule(d, r->ui_rich_f_mod, NULL);
        if (r->icull_mod)      g_vk.vkDestroyShaderModule(d, r->icull_mod, NULL);
        if (r->mskin_v_mod)    g_vk.vkDestroyShaderModule(d, r->mskin_v_mod, NULL);
        if (r->mskin_f_mod)    g_vk.vkDestroyShaderModule(d, r->mskin_f_mod, NULL);
        if (r->clight_mod)     g_vk.vkDestroyShaderModule(d, r->clight_mod, NULL);
        if (r->restir_mod)     g_vk.vkDestroyShaderModule(d, r->restir_mod, NULL);

        vl_r2_destroy_targets(c, r);
        vl_r2_destroy_csm_target(c, r);
        if (r->zero_fb) g_vk.vkDestroyFramebuffer(d, r->zero_fb, NULL);
        vl_r2_destroy_img(d, &r->zero_img, &r->zero_mem, &r->zero_view);

        if (r->csm_rp)        g_vk.vkDestroyRenderPass(d, r->csm_rp, NULL);
        if (r->msaa_rp)       g_vk.vkDestroyRenderPass(d, r->msaa_rp, NULL);
        if (r->hdr_1x_rp)     g_vk.vkDestroyRenderPass(d, r->hdr_1x_rp, NULL);
        if (r->depth_only_rp) g_vk.vkDestroyRenderPass(d, r->depth_only_rp, NULL);
        if (r->fs_hdr_rp)     g_vk.vkDestroyRenderPass(d, r->fs_hdr_rp, NULL);
        if (r->fs_rgba_rp)    g_vk.vkDestroyRenderPass(d, r->fs_rgba_rp, NULL);
        if (r->final_rp)      g_vk.vkDestroyRenderPass(d, r->final_rp, NULL);
        if (r->ui_overlay_rp) g_vk.vkDestroyRenderPass(d, r->ui_overlay_rp, NULL);

        if (r->lin_sampler)  g_vk.vkDestroySampler(d, r->lin_sampler, NULL);
        if (r->near_sampler) g_vk.vkDestroySampler(d, r->near_sampler, NULL);

        for (int i = 0; i < 3; i++) vl_destroy_buffer(d, &r->csm_tile_ubo[i]);
        vl_destroy_buffer(d, &r->csm_ubo_buf);
        vl_destroy_buffer(d, &r->ssao_ubo_buf);
        vl_destroy_buffer(d, &r->mblur_ubo_buf);
        vl_destroy_buffer(d, &r->smaa_ubo_buf);
        vl_destroy_buffer(d, &r->ui_rich_ubo_buf);
        vl_destroy_buffer(d, &r->icull_ubo_buf);
        vl_destroy_buffer(d, &r->icull_sph_buf);
        vl_destroy_buffer(d, &r->icull_vis_buf);
        vl_destroy_buffer(d, &r->icull_cmd_buf);
        vl_destroy_buffer(d, &r->mskin_v_buf);
        vl_destroy_buffer(d, &r->mskin_bone_buf);
        vl_destroy_buffer(d, &r->mskin_weights_buf);
        vl_destroy_buffer(d, &r->mskin_deltas_buf);
        vl_destroy_buffer(d, &r->clight_ubo_buf);
        vl_destroy_buffer(d, &r->clight_centers_buf);
        vl_destroy_buffer(d, &r->clight_lights_buf);
        vl_destroy_buffer(d, &r->clight_masks_buf);
        vl_destroy_buffer(d, &r->restir_ubo_buf);
        vl_destroy_buffer(d, &r->restir_lights_buf);
        vl_destroy_buffer(d, &r->restir_gbuf_buf);
        vl_destroy_buffer(d, &r->restir_prev_buf);
        vl_destroy_buffer(d, &r->restir_out_buf);
    }
    free(r);
    c->r2 = NULL;
}

uint32_t vl_vk_validation_layer_active(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    return (c && c->validation_active) ? 1u : 0u;
}

uint32_t vl_vk_supports_msaa4(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    return (c && c->supports_msaa4) ? 1u : 0u;
}

static int vl_r2_create_samplers(VLContext* c, VLR2State* r) {
    if (!r->lin_sampler) {
        VkSamplerCreateInfo sci = {0};
        sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sci.magFilter = VK_FILTER_LINEAR;
        sci.minFilter = VK_FILTER_LINEAR;
        sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.maxLod = 1.0f;
        sci.maxAnisotropy = 1.0f;
        if (g_vk.vkCreateSampler(c->device, &sci, NULL, &r->lin_sampler) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
    }
    if (!r->near_sampler) {
        VkSamplerCreateInfo sci = {0};
        sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sci.magFilter = VK_FILTER_NEAREST;
        sci.minFilter = VK_FILTER_NEAREST;
        sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.maxLod = 1.0f;
        sci.maxAnisotropy = 1.0f;
        if (g_vk.vkCreateSampler(c->device, &sci, NULL, &r->near_sampler) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
    }
    return VL_VK_OK;
}

static int vl_r2_create_depth_only_rp(VkDevice dev, uint32_t depth_fmt, VkRenderPass* out_rp) {
    VkAttachmentDescription att = {0};
    att.format = depth_fmt;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    VkAttachmentReference dref = { 0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.pDepthStencilAttachment = &dref;
    VkSubpassDependency dep = {0};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAG_TESTS_BIT;
    dep.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT;
    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    if (g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("R2 depth-only render pass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_r2_create_msaa_rp(VkDevice dev, uint32_t color_fmt, uint32_t depth_fmt, VkRenderPass* out_rp) {
    VkAttachmentDescription atts[3];
    memset(atts, 0, sizeof(atts));
    /* 0: 4x color */
    atts[0].format = color_fmt;
    atts[0].samples = VK_SAMPLE_COUNT_4_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    /* 1: 4x depth */
    atts[1].format = depth_fmt;
    atts[1].samples = VK_SAMPLE_COUNT_4_BIT;
    atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT;
    /* 2: 1x resolve color -> SHADER_READ_ONLY */
    atts[2].format = color_fmt;
    atts[2].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[2].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[2].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[2].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[2].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[2].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;

    VkAttachmentReference cref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkAttachmentReference dref = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
    VkAttachmentReference rref = { 2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &cref;
    sub.pResolveAttachments = &rref;
    sub.pDepthStencilAttachment = &dref;

    VkSubpassDependency dep = {0};
    dep.srcSubpass = 0;
    dep.dstSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 3;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    if (g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("R2 MSAA render pass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_r2_create_ui_overlay_rp(VkDevice dev, VkRenderPass* out_rp) {
    VkAttachmentDescription att = {0};
    att.format = VK_FORMAT_R8G8B8A8_UNORM;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    att.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    VkAttachmentReference cref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &cref;
    VkSubpassDependency dep = {0};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    if (g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("R2 UI overlay render pass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_r2_ensure_targets(VLContext* c, VLR2State* r) {
    uint32_t w = c->width, h = c->height;
    if (r->final_fb && r->target_w == w && r->target_h == h) {
        return VL_VK_OK;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_r2_destroy_targets(c, r);
    int rc = VL_VK_OK;

    if (c->supports_msaa4) {
        rc = vl_r2_create_image(c, w, h, r->hdr_fmt, VK_SAMPLE_COUNT_4_BIT,
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT,
                                &r->msaa_color_img, &r->msaa_color_mem, &r->msaa_color_view);
        if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
        rc = vl_r2_create_image(c, w, h, c->depth_format, VK_SAMPLE_COUNT_4_BIT,
                                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                                VK_IMAGE_ASPECT_DEPTH_BIT,
                                &r->msaa_depth_img, &r->msaa_depth_mem, &r->msaa_depth_view);
        if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
    }
    rc = vl_r2_create_image(c, w, h, r->hdr_fmt, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &r->hdr_img, &r->hdr_mem, &r->hdr_view);
    if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
    rc = vl_r2_create_image(c, w, h, c->depth_format, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_DEPTH_BIT,
                            &r->depth_img, &r->depth_mem, &r->depth_view);
    if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
    rc = vl_r2_create_image(c, w, h, r->hdr_fmt, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &r->ssao_img, &r->ssao_mem, &r->ssao_view);
    if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
    rc = vl_r2_create_image(c, w, h, r->hdr_fmt, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &r->mblur_img, &r->mblur_mem, &r->mblur_view);
    if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }
    rc = vl_r2_create_image(c, w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &r->comp_img, &r->comp_mem, &r->comp_view);
    if (rc != VL_VK_OK) { vl_r2_destroy_targets(c, r); return rc; }

    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.width = w; fbci.height = h; fbci.layers = 1;

    if (c->supports_msaa4 && r->msaa_rp) {
        VkImageView mv[3] = { r->msaa_color_view, r->msaa_depth_view, r->hdr_view };
        fbci.renderPass = r->msaa_rp; fbci.attachmentCount = 3; fbci.pAttachments = mv;
        if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->msaa_fb) != VK_SUCCESS) {
            vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
        }
    }
    VkImageView hv[2] = { r->hdr_view, r->depth_view };
    fbci.renderPass = r->hdr_1x_rp; fbci.attachmentCount = 2; fbci.pAttachments = hv;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->hdr_1x_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.renderPass = r->depth_only_rp; fbci.attachmentCount = 1; fbci.pAttachments = &r->depth_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->depth_only_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.renderPass = r->fs_hdr_rp; fbci.pAttachments = &r->ssao_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->ssao_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.pAttachments = &r->mblur_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->mblur_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.renderPass = r->fs_rgba_rp; fbci.pAttachments = &r->comp_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->comp_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.renderPass = r->final_rp; fbci.pAttachments = &c->color_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->final_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    fbci.renderPass = r->ui_overlay_rp; fbci.pAttachments = &c->color_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->ui_overlay_fb) != VK_SUCCESS) {
        vl_r2_destroy_targets(c, r); return VL_VK_ERR_INTERNAL;
    }
    r->target_w = w; r->target_h = h;
    return VL_VK_OK;
}

static int vl_r2_ensure_csm_target(VLContext* c, VLR2State* r, uint32_t size) {
    if (size < 64u || size > 2048u) size = VL_DEFAULT_SHADOW_SIZE;
    if (r->csm_fb && r->csm_size == size) return VL_VK_OK;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_r2_destroy_csm_target(c, r);
    int rc = vl_r2_create_image(c, size * 3u, size, c->depth_format, VK_SAMPLE_COUNT_1_BIT,
                                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_DEPTH_BIT,
                                &r->csm_img, &r->csm_mem, &r->csm_view);
    if (rc != VL_VK_OK) return rc;
    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = r->csm_rp;
    fbci.attachmentCount = 1;
    fbci.pAttachments = &r->csm_view;
    fbci.width = size * 3u;
    fbci.height = size;
    fbci.layers = 1;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &r->csm_fb) != VK_SUCCESS) {
        vl_r2_destroy_csm_target(c, r);
        return VL_VK_ERR_INTERNAL;
    }
    r->csm_size = size;
    return VL_VK_OK;
}

static int vl_r2_build_depth_pipe(VLContext* c, VkShaderModule vmod, VkPipelineLayout layout,
                                  VkRenderPass rp, VkPipeline* out_pipe) {
    VkPipelineShaderStageCreateInfo st = {0};
    st.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st.stage = VK_SHADER_STAGE_VERTEX_BIT; st.module = vmod; st.pName = "main";
    VkVertexInputBindingDescription bd = { 0, VL_VERTEX3D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attr = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd;
    vi.vertexAttributeDescriptionCount = 1; vi.pVertexAttributeDescriptions = &attr;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    uint32_t dyn_s[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_s;
    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 1; gpci.pStages = &st;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = layout; gpci.renderPass = rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("R2 depth pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_r2_build_pbr_full_pipe(VLContext* c, VkShaderModule vmod, VkShaderModule fmod,
                                     VkPipelineLayout layout, VkRenderPass rp, uint32_t samples,
                                     VkPipeline* out_pipe) {
    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vmod; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fmod; st[1].pName = "main";
    VkVertexInputBindingDescription bd = { 0, VL_VERTEX3D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[4] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT,   12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT,      24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
    };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd;
    vi.vertexAttributeDescriptionCount = 4; vi.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = samples;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cba = {0};
    cba.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    uint32_t dyn_s[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_s;
    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2; gpci.pStages = st;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = layout; gpci.renderPass = rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("R2 PBR full pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_r2_build_fs_pipe(VLContext* c, VkShaderModule vmod, VkShaderModule fmod,
                               VkPipelineLayout layout, VkRenderPass rp, VkPipeline* out_pipe) {
    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vmod; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fmod; st[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    VkPipelineColorBlendAttachmentState cba = {0};
    cba.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    uint32_t dyn_s[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_s;
    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2; gpci.pStages = st;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = layout; gpci.renderPass = rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("R2 fullscreen pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_r2_build_ui_rich_pipe(VLContext* c, VkShaderModule vmod, VkShaderModule fmod,
                                    VkPipelineLayout layout, VkRenderPass rp, VkPipeline* out_pipe) {
    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vmod; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fmod; st[1].pName = "main";
    VkVertexInputBindingDescription bd = { 0, VL_VERTEX2D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[3] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT, 0 },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, 8 },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16 },
    };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd;
    vi.vertexAttributeDescriptionCount = 3; vi.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    VkPipelineColorBlendAttachmentState cba = {0};
    cba.blendEnable = VK_TRUE;
    cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba.colorBlendOp = VK_BLEND_OP_ADD;
    cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba.alphaBlendOp = VK_BLEND_OP_ADD;
    cba.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    uint32_t dyn_s[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_s;
    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2; gpci.pStages = st;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = layout; gpci.renderPass = rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("R2 UI rich pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_r2_create_dsl_and_layout(VLContext* c, const VkDescriptorSetLayoutBinding* binds,
                                       uint32_t nbinds, uint32_t alloc_sets,
                                       VkDescriptorSetLayout* out_dsl,
                                       VkDescriptorSet* out_sets,
                                       VkPipelineLayout* out_layout) {
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = nbinds;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, out_dsl) != VK_SUCCESS) {
        return VL_VK_ERR_PIPELINE;
    }
    if (alloc_sets > 0 && out_sets) {
        VkDescriptorSetLayout layouts[8];
        if (alloc_sets > 8) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, *out_dsl, NULL);
            *out_dsl = 0;
            return VL_VK_ERR_INVALID_ARG;
        }
        for (uint32_t i = 0; i < alloc_sets; i++) layouts[i] = *out_dsl;
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool;
        dsai.descriptorSetCount = alloc_sets;
        dsai.pSetLayouts = layouts;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, out_sets) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, *out_dsl, NULL);
            *out_dsl = 0;
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
    }
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1;
    plci.pSetLayouts = out_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, out_layout) != VK_SUCCESS) {
        g_vk.vkDestroyDescriptorSetLayout(c->device, *out_dsl, NULL);
        *out_dsl = 0;
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_r2_pipelines(uint64_t handle,
                               const uint8_t* shadow_v, uint32_t shadow_v_len,
                               const uint8_t* pbr_v, uint32_t pbr_v_len,
                               const uint8_t* pbr_f, uint32_t pbr_f_len,
                               const uint8_t* fs_v, uint32_t fs_v_len,
                               const uint8_t* ssao_f, uint32_t ssao_f_len,
                               const uint8_t* mblur_f, uint32_t mblur_f_len,
                               const uint8_t* comp_r2_f, uint32_t comp_r2_f_len,
                               const uint8_t* smaa_f, uint32_t smaa_f_len,
                               const uint8_t* ui_v, uint32_t ui_v_len,
                               const uint8_t* ui_f, uint32_t ui_f_len,
                               uint32_t csm_size) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = vl_r2_state(c);
    if (!r) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_ensure_default_white_tex(c);
    if (rc != VL_VK_OK) return rc;
    if ((rc = vl_r2_create_samplers(c, r)) != VL_VK_OK) return rc;
    if (r->hdr_fmt == 0) r->hdr_fmt = vl_pick_hdr_format(c->phys);
    if (c->hdr_format == 0) c->hdr_format = r->hdr_fmt;

    if (!r->csm_rp && (rc = vl_r2_create_depth_only_rp(c->device, c->depth_format, &r->csm_rp)) != VL_VK_OK) return rc;
    if (!r->depth_only_rp && (rc = vl_r2_create_depth_only_rp(c->device, c->depth_format, &r->depth_only_rp)) != VL_VK_OK) return rc;
    if (c->supports_msaa4 && !r->msaa_rp && (rc = vl_r2_create_msaa_rp(c->device, r->hdr_fmt, c->depth_format, &r->msaa_rp)) != VL_VK_OK) return rc;
    if (!r->hdr_1x_rp && (rc = vl_create_render_pass(c->device, r->hdr_fmt, c->depth_format, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &r->hdr_1x_rp)) != VL_VK_OK) return rc;
    if (!r->fs_hdr_rp && (rc = vl_create_color_only_rp(c->device, r->hdr_fmt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &r->fs_hdr_rp)) != VL_VK_OK) return rc;
    if (!r->fs_rgba_rp && (rc = vl_create_color_only_rp(c->device, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &r->fs_rgba_rp)) != VL_VK_OK) return rc;
    if (!r->final_rp && (rc = vl_create_color_only_rp(c->device, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT, &r->final_rp)) != VL_VK_OK) return rc;
    if (!r->ui_overlay_rp && (rc = vl_r2_create_ui_overlay_rp(c->device, &r->ui_overlay_rp)) != VL_VK_OK) return rc;

    if ((rc = vl_r2_ensure_csm_target(c, r, csm_size)) != VL_VK_OK) return rc;
    if ((rc = vl_r2_ensure_targets(c, r)) != VL_VK_OK) return rc;
    if (!r->zero_fb) {
        if ((rc = vl_r2_create_image(c, 1, 1, r->hdr_fmt, VK_SAMPLE_COUNT_1_BIT,
                                     VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                     VK_IMAGE_ASPECT_COLOR_BIT,
                                     &r->zero_img, &r->zero_mem, &r->zero_view)) != VL_VK_OK) return rc;
        VkFramebufferCreateInfo zfb = {0};
        zfb.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        zfb.renderPass = r->fs_hdr_rp; zfb.attachmentCount = 1; zfb.pAttachments = &r->zero_view;
        zfb.width = 1; zfb.height = 1; zfb.layers = 1;
        if (g_vk.vkCreateFramebuffer(c->device, &zfb, NULL, &r->zero_fb) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    }

    VkShaderModule mcsm = 0, mpv = 0, mpf = 0, mfs = 0, mssao = 0, mmb = 0, mcr2 = 0, msmaa = 0, muiv = 0, muif = 0;
    if ((rc = vl_create_shader_mod(c->device, shadow_v, shadow_v_len, &mcsm)) != VL_VK_OK) return rc;
    if ((rc = vl_create_shader_mod(c->device, pbr_v, pbr_v_len, &mpv)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, pbr_f, pbr_f_len, &mpf)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, fs_v, fs_v_len, &mfs)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, ssao_f, ssao_f_len, &mssao)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, mblur_f, mblur_f_len, &mmb)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, comp_r2_f, comp_r2_f_len, &mcr2)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, smaa_f, smaa_f_len, &msmaa)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, ui_v, ui_v_len, &muiv)) != VL_VK_OK) goto fail_mods;
    if ((rc = vl_create_shader_mod(c->device, ui_f, ui_f_len, &muif)) != VL_VK_OK) goto fail_mods;

    if (!r->csm_dsl) {
        VkDescriptorSetLayoutBinding b = { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL };
        VkDescriptorSet sets4[4] = {0};
        if ((rc = vl_r2_create_dsl_and_layout(c, &b, 1, 4, &r->csm_dsl, sets4, &r->csm_layout)) != VL_VK_OK) goto fail_mods;
        r->csm_ds[0] = sets4[0]; r->csm_ds[1] = sets4[1]; r->csm_ds[2] = sets4[2];
        r->scene_depth_ds = sets4[3];
    }
    if (!r->pbr_full_dsl) {
        VkDescriptorSetLayoutBinding b[8] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 5, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 6, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 7, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 8, 1, &r->pbr_full_dsl, &r->pbr_full_ds, &r->pbr_full_layout)) != VL_VK_OK) goto fail_mods;
    }
    if (!r->ssao_dsl) {
        VkDescriptorSetLayoutBinding b[2] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 2, 1, &r->ssao_dsl, &r->ssao_ds, &r->ssao_layout)) != VL_VK_OK) goto fail_mods;
    }
    if (!r->mblur_dsl) {
        VkDescriptorSetLayoutBinding b[3] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 3, 1, &r->mblur_dsl, &r->mblur_ds, &r->mblur_layout)) != VL_VK_OK) goto fail_mods;
    }
    if (!r->comp_r2_dsl) {
        VkDescriptorSetLayoutBinding b[4] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 4, 1, &r->comp_r2_dsl, &r->comp_r2_ds, &r->comp_r2_layout)) != VL_VK_OK) goto fail_mods;
    }
    if (!r->smaa_dsl) {
        VkDescriptorSetLayoutBinding b[2] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 2, 1, &r->smaa_dsl, &r->smaa_ds, &r->smaa_layout)) != VL_VK_OK) goto fail_mods;
    }
    if (!r->ui_rich_dsl) {
        VkDescriptorSetLayoutBinding b[2] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 2, 0, &r->ui_rich_dsl, NULL, &r->ui_rich_layout)) != VL_VK_OK) goto fail_mods;
    }

    VkPipeline pcsm = 0, pdpre = 0, ppmsaa = 0, pp1x = 0, pssao = 0, pmb = 0, pcr2 = 0, pcr2f = 0, psmaa = 0, pui = 0;
    if ((rc = vl_r2_build_depth_pipe(c, mcsm, r->csm_layout, r->csm_rp, &pcsm)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_depth_pipe(c, mcsm, r->csm_layout, r->depth_only_rp, &pdpre)) != VL_VK_OK) goto fail_pipes;
    if (c->supports_msaa4 && r->msaa_rp) {
        if ((rc = vl_r2_build_pbr_full_pipe(c, mpv, mpf, r->pbr_full_layout, r->msaa_rp, VK_SAMPLE_COUNT_4_BIT, &ppmsaa)) != VL_VK_OK) goto fail_pipes;
    }
    if ((rc = vl_r2_build_pbr_full_pipe(c, mpv, mpf, r->pbr_full_layout, r->hdr_1x_rp, VK_SAMPLE_COUNT_1_BIT, &pp1x)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_fs_pipe(c, mfs, mssao, r->ssao_layout, r->fs_hdr_rp, &pssao)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_fs_pipe(c, mfs, mmb, r->mblur_layout, r->fs_hdr_rp, &pmb)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_fs_pipe(c, mfs, mcr2, r->comp_r2_layout, r->fs_rgba_rp, &pcr2)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_fs_pipe(c, mfs, mcr2, r->comp_r2_layout, r->final_rp, &pcr2f)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_fs_pipe(c, mfs, msmaa, r->smaa_layout, r->final_rp, &psmaa)) != VL_VK_OK) goto fail_pipes;
    if ((rc = vl_r2_build_ui_rich_pipe(c, muiv, muif, r->ui_rich_layout, r->ui_overlay_rp, &pui)) != VL_VK_OK) goto fail_pipes;

    /* Swap atomically */
    if (r->csm_pipe)           g_vk.vkDestroyPipeline(c->device, r->csm_pipe, NULL);
    if (r->depth_prepass_pipe) g_vk.vkDestroyPipeline(c->device, r->depth_prepass_pipe, NULL);
    if (r->pbr_full_msaa_pipe) g_vk.vkDestroyPipeline(c->device, r->pbr_full_msaa_pipe, NULL);
    if (r->pbr_full_1x_pipe)   g_vk.vkDestroyPipeline(c->device, r->pbr_full_1x_pipe, NULL);
    if (r->ssao_pipe)          g_vk.vkDestroyPipeline(c->device, r->ssao_pipe, NULL);
    if (r->mblur_pipe)         g_vk.vkDestroyPipeline(c->device, r->mblur_pipe, NULL);
    if (r->comp_r2_pipe)       g_vk.vkDestroyPipeline(c->device, r->comp_r2_pipe, NULL);
    if (r->comp_r2_final_pipe) g_vk.vkDestroyPipeline(c->device, r->comp_r2_final_pipe, NULL);
    if (r->smaa_pipe)          g_vk.vkDestroyPipeline(c->device, r->smaa_pipe, NULL);
    if (r->ui_rich_pipe)       g_vk.vkDestroyPipeline(c->device, r->ui_rich_pipe, NULL);
    if (r->csm_v_mod)          g_vk.vkDestroyShaderModule(c->device, r->csm_v_mod, NULL);
    if (r->pbr_full_v_mod)     g_vk.vkDestroyShaderModule(c->device, r->pbr_full_v_mod, NULL);
    if (r->pbr_full_f_mod)     g_vk.vkDestroyShaderModule(c->device, r->pbr_full_f_mod, NULL);
    if (r->fs_v_mod)           g_vk.vkDestroyShaderModule(c->device, r->fs_v_mod, NULL);
    if (r->ssao_f_mod)         g_vk.vkDestroyShaderModule(c->device, r->ssao_f_mod, NULL);
    if (r->mblur_f_mod)        g_vk.vkDestroyShaderModule(c->device, r->mblur_f_mod, NULL);
    if (r->comp_r2_f_mod)      g_vk.vkDestroyShaderModule(c->device, r->comp_r2_f_mod, NULL);
    if (r->smaa_f_mod)         g_vk.vkDestroyShaderModule(c->device, r->smaa_f_mod, NULL);
    if (r->ui_rich_v_mod)      g_vk.vkDestroyShaderModule(c->device, r->ui_rich_v_mod, NULL);
    if (r->ui_rich_f_mod)      g_vk.vkDestroyShaderModule(c->device, r->ui_rich_f_mod, NULL);

    r->csm_v_mod = mcsm; r->pbr_full_v_mod = mpv; r->pbr_full_f_mod = mpf;
    r->fs_v_mod = mfs; r->ssao_f_mod = mssao; r->mblur_f_mod = mmb; r->comp_r2_f_mod = mcr2;
    r->smaa_f_mod = msmaa; r->ui_rich_v_mod = muiv; r->ui_rich_f_mod = muif;
    r->csm_pipe = pcsm; r->depth_prepass_pipe = pdpre;
    r->pbr_full_msaa_pipe = ppmsaa; r->pbr_full_1x_pipe = pp1x;
    r->ssao_pipe = pssao; r->mblur_pipe = pmb; r->comp_r2_pipe = pcr2; r->comp_r2_final_pipe = pcr2f;
    r->smaa_pipe = psmaa; r->ui_rich_pipe = pui;
    r->has_r2_pipelines = 1;
    return VL_VK_OK;

fail_pipes:
    if (pcsm)   g_vk.vkDestroyPipeline(c->device, pcsm, NULL);
    if (pdpre)  g_vk.vkDestroyPipeline(c->device, pdpre, NULL);
    if (ppmsaa) g_vk.vkDestroyPipeline(c->device, ppmsaa, NULL);
    if (pp1x)   g_vk.vkDestroyPipeline(c->device, pp1x, NULL);
    if (pssao)  g_vk.vkDestroyPipeline(c->device, pssao, NULL);
    if (pmb)    g_vk.vkDestroyPipeline(c->device, pmb, NULL);
    if (pcr2)   g_vk.vkDestroyPipeline(c->device, pcr2, NULL);
    if (pcr2f)  g_vk.vkDestroyPipeline(c->device, pcr2f, NULL);
    if (psmaa)  g_vk.vkDestroyPipeline(c->device, psmaa, NULL);
    if (pui)    g_vk.vkDestroyPipeline(c->device, pui, NULL);
fail_mods:
    if (mcsm)  g_vk.vkDestroyShaderModule(c->device, mcsm, NULL);
    if (mpv)   g_vk.vkDestroyShaderModule(c->device, mpv, NULL);
    if (mpf)   g_vk.vkDestroyShaderModule(c->device, mpf, NULL);
    if (mfs)   g_vk.vkDestroyShaderModule(c->device, mfs, NULL);
    if (mssao) g_vk.vkDestroyShaderModule(c->device, mssao, NULL);
    if (mmb)   g_vk.vkDestroyShaderModule(c->device, mmb, NULL);
    if (mcr2)  g_vk.vkDestroyShaderModule(c->device, mcr2, NULL);
    if (msmaa) g_vk.vkDestroyShaderModule(c->device, msmaa, NULL);
    if (muiv)  g_vk.vkDestroyShaderModule(c->device, muiv, NULL);
    if (muif)  g_vk.vkDestroyShaderModule(c->device, muif, NULL);
    return rc != VL_VK_OK ? rc : VL_VK_ERR_PIPELINE;
}

static VLTexture* vl_r2_tex(VLContext* c, uint32_t tex_id) {
    if (tex_id <= VL_MAX_TEXTURES && c->textures[tex_id].in_use) {
        return &c->textures[tex_id];
    }
    return &c->textures[0];
}

static int vl_r2_ensure_ui_rich_ds(VLContext* c, VLR2State* r, uint32_t tex_id, VkDescriptorSet* out_ds) {
    uint32_t idx = (tex_id <= VL_MAX_TEXTURES && c->textures[tex_id].in_use) ? tex_id : 0u;
    if (!r->ui_rich_ds[idx]) {
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool;
        dsai.descriptorSetCount = 1;
        dsai.pSetLayouts = &r->ui_rich_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &r->ui_rich_ds[idx]) != VK_SUCCESS) {
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
    }
    VLTexture* t = &c->textures[idx];
    VkDescriptorImageInfo ii = { t->sampler, t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorBufferInfo bi = { r->ui_rich_ubo_buf.buf, 0, VL_R2_UI_RICH_QUAD_SIZE };
    VkWriteDescriptorSet ws[2];
    memset(ws, 0, sizeof(ws));
    ws[0].sType = ws[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    ws[0].dstSet = ws[1].dstSet = r->ui_rich_ds[idx];
    ws[0].descriptorCount = ws[1].descriptorCount = 1;
    ws[0].dstBinding = 0; ws[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[0].pImageInfo = &ii;
    ws[1].dstBinding = 1; ws[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC; ws[1].pBufferInfo = &bi;
    g_vk.vkUpdateDescriptorSets(c->device, 2, ws, 0, NULL);
    *out_ds = r->ui_rich_ds[idx];
    return VL_VK_OK;
}

int32_t vl_vk_render_r2_frame(uint64_t handle,
                              const float* clear_rgba4,
                              const uint8_t* scene_ubo, uint32_t scene_ubo_len,
                              const uint8_t* csm_ubo, uint32_t csm_ubo_len,
                              const uint8_t* ssao_ubo, uint32_t ssao_ubo_len,
                              const uint8_t* mblur_ubo, uint32_t mblur_ubo_len,
                              const uint8_t* post_ubo, uint32_t post_ubo_len,
                              const uint32_t* tex_ids5,
                              uint32_t use_msaa4,
                              const uint32_t* pass_order, uint32_t pass_order_count,
                              const uint8_t* v3d, uint32_t v3d_bytes,
                              const uint32_t* i3d, uint32_t i3d_count,
                              const VLDrawRange* d3d, uint32_t d3d_count,
                              const uint8_t* v2d, uint32_t v2d_bytes,
                              const uint32_t* i2d, uint32_t i2d_count,
                              const VLRichUiDraw* ui_draws, uint32_t ui_draw_count,
                              uint8_t* out_rgba, uint32_t out_rgba_len,
                              VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = (VLR2State*)c->r2;
    if (!r || !r->has_r2_pipelines) {
        vl_set_err("R2 pipelines not configured");
        return VL_VK_ERR_PIPELINE;
    }
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!scene_ubo || scene_ubo_len < 176u || !csm_ubo || csm_ubo_len < VL_R2_CSM_UBO_SIZE ||
        !ssao_ubo || ssao_ubo_len < VL_R2_SSAO_UBO_SIZE ||
        !mblur_ubo || mblur_ubo_len < VL_R2_MBLUR_UBO_SIZE ||
        !post_ubo || post_ubo_len < 64u || !tex_ids5) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (ui_draw_count > 0 && (!ui_draws || ui_draw_count > 512u)) return VL_VK_ERR_INVALID_ARG;
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count);
    if (vrc != VL_VK_OK) return vrc;
    if (v2d_bytes > 0 || i2d_count > 0) {
        vrc = vl_validate_draw_inputs(VL_VERTEX2D_STRIDE, v2d, v2d_bytes, i2d, i2d_count, NULL, 0);
        if (vrc != VL_VK_OK) return vrc;
    }

    int rc = vl_r2_ensure_targets(c, r);
    if (rc != VL_VK_OK) return rc;

    uint64_t t0 = vl_now_us();
    VLRenderStats stats = {0};
    VkDeviceSize zero = 0;

    int do_3d = (v3d && v3d_bytes >= VL_VERTEX3D_STRIDE && i3d && i3d_count > 0);
    int do_ui = (v2d && v2d_bytes >= VL_VERTEX2D_STRIDE && i2d && i2d_count > 0 && ui_draws && ui_draw_count > 0);

    if ((rc = vl_ensure_buffer(c, &c->ubo_buf, scene_ubo_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->ubo_buf.mapped, scene_ubo, scene_ubo_len);
    if ((rc = vl_ensure_buffer(c, &r->csm_ubo_buf, VL_R2_CSM_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(r->csm_ubo_buf.mapped, csm_ubo, VL_R2_CSM_UBO_SIZE);
    for (int k = 0; k < 3; k++) {
        if ((rc = vl_ensure_buffer(c, &r->csm_tile_ubo[k], 64, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(r->csm_tile_ubo[k].mapped, csm_ubo + (size_t)k * 64u, 64);
    }
    if ((rc = vl_ensure_buffer(c, &r->ssao_ubo_buf, VL_R2_SSAO_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(r->ssao_ubo_buf.mapped, ssao_ubo, VL_R2_SSAO_UBO_SIZE);
    if ((rc = vl_ensure_buffer(c, &r->mblur_ubo_buf, VL_R2_MBLUR_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(r->mblur_ubo_buf.mapped, mblur_ubo, VL_R2_MBLUR_UBO_SIZE);
    if ((rc = vl_ensure_buffer(c, &r->smaa_ubo_buf, 64, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(r->smaa_ubo_buf.mapped, post_ubo, 64);

    if (do_3d) {
        if ((rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
        if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);
    }
    if (do_ui) {
        if (c->min_ubo_align > VL_R2_UI_RICH_STRIDE) {
            vl_set_err("device minUniformBufferOffsetAlignment exceeds 256B");
            return VL_VK_ERR_PIPELINE;
        }
        if ((rc = vl_ensure_buffer(c, &c->v2d_buf, v2d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->v2d_buf.mapped, v2d, v2d_bytes);
        if ((rc = vl_ensure_buffer(c, &c->i2d_buf, (VkDeviceSize)i2d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->i2d_buf.mapped, i2d, (size_t)i2d_count * 4u);
        VkDeviceSize ubo_need = (VkDeviceSize)ui_draw_count * VL_R2_UI_RICH_STRIDE;
        if ((rc = vl_ensure_buffer(c, &r->ui_rich_ubo_buf, ubo_need, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        for (uint32_t i = 0; i < ui_draw_count; i++) {
            memcpy((uint8_t*)r->ui_rich_ubo_buf.mapped + (size_t)i * VL_R2_UI_RICH_STRIDE,
                   ui_draws[i].quad_ubo, VL_R2_UI_RICH_QUAD_SIZE);
        }
    }

    /* Update descriptor sets */
    VLTexture* ta = vl_r2_tex(c, tex_ids5[0]);
    VLTexture* tn = vl_r2_tex(c, tex_ids5[1]);
    VLTexture* tm = vl_r2_tex(c, tex_ids5[2]);
    VLTexture* to = vl_r2_tex(c, tex_ids5[3]);
    VLTexture* te = vl_r2_tex(c, tex_ids5[4]);

    VkDescriptorBufferInfo csm_ti[3] = {
        { r->csm_tile_ubo[0].buf, 0, 64 },
        { r->csm_tile_ubo[1].buf, 0, 64 },
        { r->csm_tile_ubo[2].buf, 0, 64 },
    };
    VkDescriptorBufferInfo scene_bi = { c->ubo_buf.buf, 0, scene_ubo_len };
    VkDescriptorBufferInfo csm_bi = { r->csm_ubo_buf.buf, 0, VL_R2_CSM_UBO_SIZE };
    VkDescriptorImageInfo ii_a = { ta->sampler, ta->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_n = { tn->sampler, tn->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_m = { tm->sampler, tm->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_o = { to->sampler, to->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_e = { te->sampler, te->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_csm = { r->near_sampler, r->csm_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };

    VkDescriptorBufferInfo scene_depth_bi = { c->ubo_buf.buf, 0, 64 };
    VkWriteDescriptorSet ws[12];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 12; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].descriptorCount = 1; }
    for (int k = 0; k < 3; k++) {
        ws[k].dstSet = r->csm_ds[k]; ws[k].dstBinding = 0;
        ws[k].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[k].pBufferInfo = &csm_ti[k];
    }
    ws[3].dstSet = r->pbr_full_ds; ws[3].dstBinding = 0; ws[3].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[3].pBufferInfo = &scene_bi;
    ws[4].dstSet = r->pbr_full_ds; ws[4].dstBinding = 1; ws[4].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[4].pBufferInfo = &csm_bi;
    ws[5].dstSet = r->pbr_full_ds; ws[5].dstBinding = 2; ws[5].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[5].pImageInfo = &ii_a;
    ws[6].dstSet = r->pbr_full_ds; ws[6].dstBinding = 3; ws[6].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[6].pImageInfo = &ii_n;
    ws[7].dstSet = r->pbr_full_ds; ws[7].dstBinding = 4; ws[7].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[7].pImageInfo = &ii_m;
    ws[8].dstSet = r->pbr_full_ds; ws[8].dstBinding = 5; ws[8].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[8].pImageInfo = &ii_o;
    ws[9].dstSet = r->pbr_full_ds; ws[9].dstBinding = 6; ws[9].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[9].pImageInfo = &ii_e;
    ws[10].dstSet = r->pbr_full_ds; ws[10].dstBinding = 7; ws[10].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[10].pImageInfo = &ii_csm;
    ws[11].dstSet = r->scene_depth_ds; ws[11].dstBinding = 0; ws[11].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[11].pBufferInfo = &scene_depth_bi;
    g_vk.vkUpdateDescriptorSets(c->device, 12, ws, 0, NULL);

    /* Track which UI descriptor sets are needed before recording */
    VkDescriptorSet ui_sets[VL_MAX_TEXTURES + 1];
    memset(ui_sets, 0, sizeof(ui_sets));
    if (do_ui) {
        for (uint32_t i = 0; i < ui_draw_count; i++) {
            uint32_t tid = ui_draws[i].tex_id;
            uint32_t slot = (tid <= VL_MAX_TEXTURES && c->textures[tid].in_use) ? tid : 0u;
            if (!ui_sets[slot]) {
                if ((rc = vl_r2_ensure_ui_rich_ds(c, r, slot, &ui_sets[slot])) != VL_VK_OK) return rc;
            }
        }
    }

    /* Post-process descriptor sets */
    VkDescriptorImageInfo ii_depth = { r->near_sampler, r->depth_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_hdr = { r->lin_sampler, r->hdr_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorBufferInfo ssao_bi = { r->ssao_ubo_buf.buf, 0, VL_R2_SSAO_UBO_SIZE };
    VkDescriptorBufferInfo mblur_bi = { r->mblur_ubo_buf.buf, 0, VL_R2_MBLUR_UBO_SIZE };
    VkDescriptorBufferInfo smaa_bi = { r->smaa_ubo_buf.buf, 0, 64 };

    /* Default pass order if caller passed none */
    static const uint32_t default_order[7] = {
        VL_R2_ORD_CSM, VL_R2_ORD_PBR, VL_R2_ORD_SSAO,
        VL_R2_ORD_MBLUR, VL_R2_ORD_COMPOSITE, VL_R2_ORD_SMAA, VL_R2_ORD_UI_RICH
    };
    const uint32_t* order = (pass_order && pass_order_count > 0) ? pass_order : default_order;
    uint32_t order_n = (pass_order && pass_order_count > 0) ? pass_order_count : 7u;

    /* Validate DAG dependency order before recording any commands */
    int want_csm = 0, want_pbr = 0, want_ssao = 0, want_mblur = 0;
    int want_bloom = 0, want_comp = 0, want_smaa = 0;
    for (uint32_t p = 0; p < order_n; p++) {
        uint32_t op = order[p];
        if (op == VL_R2_ORD_CSM) want_csm = 1;
        else if (op == VL_R2_ORD_PBR) want_pbr = 1;
        else if (op == VL_R2_ORD_SSAO) want_ssao = 1;
        else if (op == VL_R2_ORD_MBLUR) want_mblur = 1;
        else if (op == VL_R2_ORD_BLOOM) want_bloom = 1;
        else if (op == VL_R2_ORD_COMPOSITE) want_comp = 1;
        else if (op == VL_R2_ORD_SMAA) want_smaa = 1;
    }
    int seen_pbr = 0, seen_ssao = 0, seen_mblur = 0, seen_bloom = 0, seen_comp = 0;
    for (uint32_t p = 0; p < order_n; p++) {
        uint32_t op = order[p];
        if (op == VL_R2_ORD_PBR) { seen_pbr = 1; }
        else if (op == VL_R2_ORD_SSAO) {
            if (want_pbr && !seen_pbr) { vl_set_err("SSAO pass scheduled before PBR/depth pass"); return VL_VK_ERR_INVALID_ARG; }
            seen_ssao = 1;
        } else if (op == VL_R2_ORD_MBLUR) {
            if (want_pbr && !seen_pbr) { vl_set_err("MotionBlur pass scheduled before PBR pass"); return VL_VK_ERR_INVALID_ARG; }
            seen_mblur = 1;
        } else if (op == VL_R2_ORD_BLOOM) {
            if (want_pbr && !seen_pbr) { vl_set_err("Bloom pass scheduled before PBR pass"); return VL_VK_ERR_INVALID_ARG; }
            seen_bloom = 1;
        } else if (op == VL_R2_ORD_COMPOSITE) {
            if ((want_pbr && !seen_pbr) || (want_ssao && !seen_ssao) ||
                (want_mblur && !seen_mblur) || (want_bloom && !seen_bloom)) {
                vl_set_err("Composite pass scheduled before upstream PBR/SSAO/Bloom/MotionBlur pass");
                return VL_VK_ERR_INVALID_ARG;
            }
            seen_comp = 1;
        } else if (op == VL_R2_ORD_SMAA) {
            if ((want_comp && !seen_comp) || (!want_comp && want_mblur && !seen_mblur) || (!want_comp && want_pbr && !seen_pbr)) {
                vl_set_err("SMAA pass scheduled before upstream color pass");
                return VL_VK_ERR_INVALID_ARG;
            }
        }
    }

    int has_csm_written = 0;
    int has_hdr_written = 0;
    int has_depth_written = 0;
    int has_ssao_written = 0;
    int has_bloom_written = 0;
    int has_mblur_written = 0;
    int has_comp_written = 0;
    int has_color_written = 0;

    int do_p3 = (want_bloom && c->has_p3_pipelines);
    if (want_bloom && !c->has_p3_pipelines) {
        vl_set_err("Bloom pass requested before load_p3_shaders");
        return VL_VK_ERR_PIPELINE;
    }
    if (do_p3 || (want_comp && c->has_p3_pipelines)) {
        if ((rc = vl_ensure_p3_targets(c)) != VL_VK_OK) return rc;
        if ((rc = vl_ensure_buffer(c, &c->post_ubo_buf, 64, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        if ((rc = vl_ensure_buffer(c, &c->post_h_ubo_buf, 64, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        if ((rc = vl_ensure_buffer(c, &c->post_v_ubo_buf, 64, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->post_ubo_buf.mapped, post_ubo, 64);
        float ph[16], pv[16];
        memcpy(ph, post_ubo, 64); memcpy(pv, post_ubo, 64);
        ph[0] = 1.0f / (float)c->bloom_w; ph[1] = 0.0f;
        pv[0] = 0.0f; pv[1] = 1.0f / (float)c->bloom_h;
        memcpy(c->post_h_ubo_buf.mapped, ph, 64);
        memcpy(c->post_v_ubo_buf.mapped, pv, 64);
    }

    VkImageView comp_scene_view = want_mblur ? r->mblur_view : r->hdr_view;
    VkImageView comp_bloom_view = (do_p3 && c->bloom_a_view) ? c->bloom_a_view : r->zero_view;
    VkImageView smaa_src_view = want_comp ? r->comp_view : comp_scene_view;
    VkDescriptorImageInfo ii_comp_scene = { r->lin_sampler, comp_scene_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_comp_bloom = { r->lin_sampler, comp_bloom_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_comp_ssao  = { r->lin_sampler, r->ssao_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ii_smaa_src   = { r->lin_sampler, smaa_src_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkWriteDescriptorSet pws[11];
    memset(pws, 0, sizeof(pws));
    for (int i = 0; i < 11; i++) { pws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; pws[i].descriptorCount = 1; }
    pws[0].dstSet = r->ssao_ds; pws[0].dstBinding = 0; pws[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[0].pImageInfo = &ii_depth;
    pws[1].dstSet = r->ssao_ds; pws[1].dstBinding = 1; pws[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pws[1].pBufferInfo = &ssao_bi;
    pws[2].dstSet = r->mblur_ds; pws[2].dstBinding = 0; pws[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[2].pImageInfo = &ii_hdr;
    pws[3].dstSet = r->mblur_ds; pws[3].dstBinding = 1; pws[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[3].pImageInfo = &ii_depth;
    pws[4].dstSet = r->mblur_ds; pws[4].dstBinding = 2; pws[4].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pws[4].pBufferInfo = &mblur_bi;
    pws[5].dstSet = r->comp_r2_ds; pws[5].dstBinding = 0; pws[5].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[5].pImageInfo = &ii_comp_scene;
    pws[6].dstSet = r->comp_r2_ds; pws[6].dstBinding = 1; pws[6].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[6].pImageInfo = &ii_comp_bloom;
    pws[7].dstSet = r->comp_r2_ds; pws[7].dstBinding = 2; pws[7].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[7].pImageInfo = &ii_comp_ssao;
    pws[8].dstSet = r->comp_r2_ds; pws[8].dstBinding = 3; pws[8].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pws[8].pBufferInfo = &smaa_bi;
    pws[9].dstSet = r->smaa_ds; pws[9].dstBinding = 0; pws[9].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pws[9].pImageInfo = &ii_smaa_src;
    pws[10].dstSet = r->smaa_ds; pws[10].dstBinding = 1; pws[10].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pws[10].pBufferInfo = &smaa_bi;
    g_vk.vkUpdateDescriptorSets(c->device, 11, pws, 0, NULL);

    if (do_p3) {
        VkDescriptorImageInfo ba_ii = { c->hdr_sampler, c->bloom_a_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
        VkDescriptorImageInfo bb_ii = { c->hdr_sampler, c->bloom_b_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
        VkDescriptorBufferInfo pu_bi = { c->post_ubo_buf.buf, 0, 64 };
        VkDescriptorBufferInfo ph_bi = { c->post_h_ubo_buf.buf, 0, 64 };
        VkDescriptorBufferInfo pv_bi = { c->post_v_ubo_buf.buf, 0, 64 };
        VkWriteDescriptorSet bws[6];
        memset(bws, 0, sizeof(bws));
        for (int i = 0; i < 6; i++) { bws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; bws[i].descriptorCount = 1; }
        bws[0].dstSet = c->bloom_ext_ds; bws[0].dstBinding = 0; bws[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; bws[0].pImageInfo = &ii_hdr;
        bws[1].dstSet = c->bloom_ext_ds; bws[1].dstBinding = 1; bws[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; bws[1].pBufferInfo = &pu_bi;
        bws[2].dstSet = c->bloom_blur_h_ds; bws[2].dstBinding = 0; bws[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; bws[2].pImageInfo = &ba_ii;
        bws[3].dstSet = c->bloom_blur_h_ds; bws[3].dstBinding = 1; bws[3].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; bws[3].pBufferInfo = &ph_bi;
        bws[4].dstSet = c->bloom_blur_v_ds; bws[4].dstBinding = 0; bws[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; bws[4].pImageInfo = &bb_ii;
        bws[5].dstSet = c->bloom_blur_v_ds; bws[5].dstBinding = 1; bws[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; bws[5].pBufferInfo = &pv_bi;
        g_vk.vkUpdateDescriptorSets(c->device, 6, bws, 0, NULL);
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("R2 vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->width, c->height} };
    VkClearValue c_clear = {0};
    if (clear_rgba4) memcpy(c_clear.color.float32, clear_rgba4, 16); else c_clear.color.float32[3] = 1.0f;
    VkClearValue d_clear = {0};
    d_clear.depthStencil.depth = 1.0f;

    /* Guarantee CSM atlas is always initialized in SHADER_READ_ONLY before PBR */
    if (!want_csm) {
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = r->csm_rp; rpbi.framebuffer = r->csm_fb;
        rpbi.renderArea.extent.width = r->csm_size * 3u; rpbi.renderArea.extent.height = r->csm_size;
        rpbi.clearValueCount = 1; rpbi.pClearValues = &d_clear;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
        has_csm_written = 1;
    }
    if (!want_pbr) {
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = r->depth_only_rp; rpbi.framebuffer = r->depth_only_fb;
        rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
        rpbi.clearValueCount = 1; rpbi.pClearValues = &d_clear;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
        has_depth_written = 1;

        rpbi.renderPass = r->hdr_1x_rp; rpbi.framebuffer = r->hdr_1x_fb;
        VkClearValue hc[2] = { c_clear, d_clear };
        rpbi.clearValueCount = 2; rpbi.pClearValues = hc;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
        has_hdr_written = 1;
    }

    for (uint32_t p = 0; p < order_n; p++) {
        uint32_t op = order[p];
        if (op == VL_R2_ORD_CSM) {
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = r->csm_rp; rpbi.framebuffer = r->csm_fb;
            rpbi.renderArea.extent.width = r->csm_size * 3u; rpbi.renderArea.extent.height = r->csm_size;
            rpbi.clearValueCount = 1; rpbi.pClearValues = &d_clear;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
            if (do_3d) {
                g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->csm_pipe);
                g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
                g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
                for (uint32_t k = 0; k < 3u; k++) {
                    VkViewport cvp = { (float)(k * r->csm_size), 0.0f, (float)r->csm_size, (float)r->csm_size, 0.0f, 1.0f };
                    VkRect2D csc = { {(int32_t)(k * r->csm_size), 0}, {r->csm_size, r->csm_size} };
                    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &cvp);
                    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &csc);
                    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->csm_layout, 0, 1, &r->csm_ds[k], 0, NULL);
                    if (d3d && d3d_count > 0) {
                        for (uint32_t i = 0; i < d3d_count; i++) {
                            if (d3d[i].index_count == 0) continue;
                            g_vk.vkCmdDrawIndexed(c->cmd_buf, d3d[i].index_count, 1, d3d[i].first_index, d3d[i].vertex_offset, 0);
                            stats.draw_calls += 1u;
                        }
                    } else {
                        g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
                        stats.draw_calls += 1u;
                    }
                }
            }
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            has_csm_written = 1;
        } else if (op == VL_R2_ORD_PBR) {
            (void)has_csm_written;
            /* 1) 1x depth pre-pass for SSAO & Motion Blur */
            VkRenderPassBeginInfo drp = {0};
            drp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            drp.renderPass = r->depth_only_rp; drp.framebuffer = r->depth_only_fb;
            drp.renderArea.extent.width = c->width; drp.renderArea.extent.height = c->height;
            drp.clearValueCount = 1; drp.pClearValues = &d_clear;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &drp, 0);
            if (do_3d) {
                g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
                g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
                g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->depth_prepass_pipe);
                g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->csm_layout, 0, 1, &r->scene_depth_ds, 0, NULL);
                g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
                g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
                if (d3d && d3d_count > 0) {
                    for (uint32_t i = 0; i < d3d_count; i++) {
                        if (d3d[i].index_count == 0) continue;
                        g_vk.vkCmdDrawIndexed(c->cmd_buf, d3d[i].index_count, 1, d3d[i].first_index, d3d[i].vertex_offset, 0);
                        stats.draw_calls += 1u;
                    }
                } else {
                    g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
                    stats.draw_calls += 1u;
                }
            }
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            has_depth_written = 1;

            /* 2) 5-map PBR + 3-cascade CSM pass (4x MSAA resolved into HDR16F when supported & requested) */
            int msaa_on = (use_msaa4 != 0 && c->supports_msaa4 && r->msaa_fb && r->pbr_full_msaa_pipe);
            VkClearValue clears3[3] = { c_clear, d_clear, c_clear };
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = msaa_on ? r->msaa_rp : r->hdr_1x_rp;
            rpbi.framebuffer = msaa_on ? r->msaa_fb : r->hdr_1x_fb;
            rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
            rpbi.clearValueCount = msaa_on ? 3u : 2u;
            rpbi.pClearValues = clears3;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
            if (do_3d) {
                g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                       msaa_on ? r->pbr_full_msaa_pipe : r->pbr_full_1x_pipe);
                g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                             r->pbr_full_layout, 0, 1, &r->pbr_full_ds, 0, NULL);
                g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
                g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
                if (d3d && d3d_count > 0) {
                    for (uint32_t i = 0; i < d3d_count; i++) {
                        if (d3d[i].index_count == 0) continue;
                        g_vk.vkCmdDrawIndexed(c->cmd_buf, d3d[i].index_count, 1, d3d[i].first_index, d3d[i].vertex_offset, 0);
                        stats.triangles += d3d[i].index_count / 3u;
                        stats.draw_calls += 1u;
                    }
                } else {
                    g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
                    stats.triangles += i3d_count / 3u;
                    stats.draw_calls += 1u;
                }
                stats.vertices_3d = v3d_bytes / VL_VERTEX3D_STRIDE;
            }
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            has_hdr_written = 1;
        } else if (op == VL_R2_ORD_SSAO) {
            if (!has_depth_written) {
                vl_set_err("SSAO requires initialized depth buffer");
                g_vk.vkEndCommandBuffer(c->cmd_buf);
                return VL_VK_ERR_INVALID_ARG;
            }
            VkClearValue bc = {0};
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = r->fs_hdr_rp; rpbi.framebuffer = r->ssao_fb;
            rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
            rpbi.clearValueCount = 1; rpbi.pClearValues = &bc;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->ssao_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->ssao_layout, 0, 1, &r->ssao_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            stats.draw_calls += 1u;
            has_ssao_written = 1;
        } else if (op == VL_R2_ORD_MBLUR) {
            if (!has_hdr_written || !has_depth_written) {
                vl_set_err("MotionBlur requires initialized HDR and depth buffers");
                g_vk.vkEndCommandBuffer(c->cmd_buf);
                return VL_VK_ERR_INVALID_ARG;
            }
            VkClearValue bc = {0};
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = r->fs_hdr_rp; rpbi.framebuffer = r->mblur_fb;
            rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
            rpbi.clearValueCount = 1; rpbi.pClearValues = &bc;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->mblur_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->mblur_layout, 0, 1, &r->mblur_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            stats.draw_calls += 1u;
            has_mblur_written = 1;
        } else if (op == VL_R2_ORD_BLOOM && do_p3) {
            VkClearValue bc = {0};
            VkViewport bvp = { 0.0f, 0.0f, (float)c->bloom_w, (float)c->bloom_h, 0.0f, 1.0f };
            VkRect2D bsc = { {0, 0}, {c->bloom_w, c->bloom_h} };
            VkRenderPassBeginInfo brp = {0};
            brp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            brp.renderPass = c->bloom_rp; brp.clearValueCount = 1; brp.pClearValues = &bc;
            brp.renderArea.extent.width = c->bloom_w; brp.renderArea.extent.height = c->bloom_h;

            brp.framebuffer = c->bloom_a_fb;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &brp, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_ext_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_ext_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);

            brp.framebuffer = c->bloom_b_fb;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &brp, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_blur_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_blur_h_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);

            brp.framebuffer = c->bloom_a_fb;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &brp, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_blur_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_blur_v_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            stats.draw_calls += 3u;
            has_bloom_written = 1;
        } else if (op == VL_R2_ORD_COMPOSITE) {
            if (!has_ssao_written) {
                VkClearValue sc1 = {0};
                sc1.color.float32[0] = 1.0f; sc1.color.float32[1] = 1.0f;
                sc1.color.float32[2] = 1.0f; sc1.color.float32[3] = 1.0f;
                VkRenderPassBeginInfo srp = {0};
                srp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
                srp.renderPass = r->fs_hdr_rp; srp.framebuffer = r->ssao_fb;
                srp.renderArea.extent.width = c->width; srp.renderArea.extent.height = c->height;
                srp.clearValueCount = 1; srp.pClearValues = &sc1;
                g_vk.vkCmdBeginRenderPass(c->cmd_buf, &srp, 0);
                g_vk.vkCmdEndRenderPass(c->cmd_buf);
                has_ssao_written = 1;
            }
            if (!has_bloom_written) {
                VkClearValue bc0 = {0};
                VkRenderPassBeginInfo brp0 = {0};
                brp0.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
                if (do_p3 && c->bloom_a_fb) {
                    brp0.renderPass = c->bloom_rp; brp0.framebuffer = c->bloom_a_fb;
                    brp0.renderArea.extent.width = c->bloom_w; brp0.renderArea.extent.height = c->bloom_h;
                } else {
                    brp0.renderPass = r->fs_hdr_rp; brp0.framebuffer = r->zero_fb;
                    brp0.renderArea.extent.width = 1; brp0.renderArea.extent.height = 1;
                }
                brp0.clearValueCount = 1; brp0.pClearValues = &bc0;
                g_vk.vkCmdBeginRenderPass(c->cmd_buf, &brp0, 0);
                g_vk.vkCmdEndRenderPass(c->cmd_buf);
                has_bloom_written = 1;
            }
            VkClearValue bc = {0};
            VkRenderPassBeginInfo crp = {0};
            crp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            crp.renderPass = want_smaa ? r->fs_rgba_rp : r->final_rp;
            crp.framebuffer = want_smaa ? r->comp_fb : r->final_fb;
            crp.renderArea.extent.width = c->width; crp.renderArea.extent.height = c->height;
            crp.clearValueCount = 1; crp.pClearValues = &bc;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &crp, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                   want_smaa ? r->comp_r2_pipe : r->comp_r2_final_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->comp_r2_layout, 0, 1, &r->comp_r2_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            stats.draw_calls += 1u;
            if (want_smaa) { has_comp_written = 1; } else { has_color_written = 1; }
        } else if (op == VL_R2_ORD_SMAA) {
            if (want_comp && !has_comp_written) {
                vl_set_err("SMAA requires composite target");
                g_vk.vkEndCommandBuffer(c->cmd_buf);
                return VL_VK_ERR_INVALID_ARG;
            }
            if (!want_comp && !has_hdr_written && !has_mblur_written) {
                vl_set_err("SMAA requires initialized color input");
                g_vk.vkEndCommandBuffer(c->cmd_buf);
                return VL_VK_ERR_INVALID_ARG;
            }
            VkClearValue bc = {0};
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = r->final_rp; rpbi.framebuffer = r->final_fb;
            rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
            rpbi.clearValueCount = 1; rpbi.pClearValues = &bc;
            g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
            g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_layout, 0, 1, &r->smaa_ds, 0, NULL);
            g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
            g_vk.vkCmdEndRenderPass(c->cmd_buf);
            stats.draw_calls += 1u;
            has_color_written = 1;
        } else if (op == VL_R2_ORD_UI_RICH) {
            if (!has_color_written) {
                VkClearValue bc = {0};
                VkRenderPassBeginInfo crp = {0};
                crp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
                crp.renderPass = r->final_rp; crp.framebuffer = r->final_fb;
                crp.renderArea.extent.width = c->width; crp.renderArea.extent.height = c->height;
                crp.clearValueCount = 1; crp.pClearValues = &bc;
                g_vk.vkCmdBeginRenderPass(c->cmd_buf, &crp, 0);
                g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
                g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
                g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_pipe);
                g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_layout, 0, 1, &r->smaa_ds, 0, NULL);
                g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
                g_vk.vkCmdEndRenderPass(c->cmd_buf);
                has_color_written = 1;
            }
            if (do_ui) {
                VkRenderPassBeginInfo urp = {0};
                urp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
                urp.renderPass = r->ui_overlay_rp; urp.framebuffer = r->ui_overlay_fb;
                urp.renderArea.extent.width = c->width; urp.renderArea.extent.height = c->height;
                g_vk.vkCmdBeginRenderPass(c->cmd_buf, &urp, 0);
                g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
                g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->ui_rich_pipe);
                g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v2d_buf.buf, &zero);
                g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i2d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
                for (uint32_t i = 0; i < ui_draw_count; i++) {
                    const VLRichUiDraw* ud = &ui_draws[i];
                    if (ud->index_count == 0 || (uint64_t)ud->index_offset + ud->index_count > i2d_count) continue;
                    uint32_t slot = (ud->tex_id <= VL_MAX_TEXTURES && c->textures[ud->tex_id].in_use) ? ud->tex_id : 0u;
                    if (!ui_sets[slot]) continue;
                    VkRect2D usc = sc;
                    if (ud->has_scissor) {
                        uint32_t sx = ud->sx < c->width ? ud->sx : c->width;
                        uint32_t sy = ud->sy < c->height ? ud->sy : c->height;
                        uint32_t sw = ((uint64_t)sx + (uint64_t)ud->sw <= (uint64_t)c->width) ? ud->sw : (c->width - sx);
                        uint32_t sh = ((uint64_t)sy + (uint64_t)ud->sh <= (uint64_t)c->height) ? ud->sh : (c->height - sy);
                        usc.offset.x = (int32_t)sx; usc.offset.y = (int32_t)sy;
                        usc.extent.width = sw; usc.extent.height = sh;
                    }
                    uint32_t dyn_off = i * VL_R2_UI_RICH_STRIDE;
                    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &usc);
                    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                                 r->ui_rich_layout, 0, 1, &ui_sets[slot], 1, &dyn_off);
                    g_vk.vkCmdDrawIndexed(c->cmd_buf, ud->index_count, 1, ud->index_offset, 0, 0);
                    stats.triangles += ud->index_count / 3u;
                    stats.draw_calls += 1u;
                }
                g_vk.vkCmdEndRenderPass(c->cmd_buf);
                stats.vertices_2d = v2d_bytes / VL_VERTEX2D_STRIDE;
            }
        }
    }

    if (!has_color_written) {
        VkClearValue bc = {0};
        VkRenderPassBeginInfo crp = {0};
        crp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        crp.renderPass = r->final_rp; crp.framebuffer = r->final_fb;
        crp.renderArea.extent.width = c->width; crp.renderArea.extent.height = c->height;
        crp.clearValueCount = 1; crp.pClearValues = &bc;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &crp, 0);
        g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
        g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
        g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_pipe);
        g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->smaa_layout, 0, 1, &r->smaa_ds, 0, NULL);
        g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
        stats.draw_calls += 1u;
    }

    /* Readback from color_img */
    VkImageMemoryBarrier bar = {0};
    bar.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    bar.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    bar.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    bar.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.image = c->color_img;
    bar.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bar.subresourceRange.levelCount = 1; bar.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bar);
    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent.width = c->width; region.imageExtent.height = c->height; region.imageExtent.depth = 1;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1, &region);
    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hbar, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("R2 vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("R2 submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

/* =========================================================================
 * Live atomic shader hot-reload
 * ========================================================================= */

static int vl_r2_reload_compute_slot(VkDevice dev, VkShaderModule nm,
                                     VkPipelineLayout layout,
                                     VkShaderModule* mod_slot, VkPipeline* pipe_slot) {
    if (!layout) {
        g_vk.vkDestroyShaderModule(dev, nm, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = nm;
    cpci.stage.pName = "main";
    cpci.layout = layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(dev, nm, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    if (*pipe_slot) g_vk.vkDestroyPipeline(dev, *pipe_slot, NULL);
    if (*mod_slot)  g_vk.vkDestroyShaderModule(dev, *mod_slot, NULL);
    *mod_slot = nm;
    *pipe_slot = np;
    return VL_VK_OK;
}

int32_t vl_vk_reload_shader_spv(uint64_t handle, uint32_t slot_kind,
                                const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    g_vk.vkDeviceWaitIdle(c->device);

    VLR2State* r = (VLR2State*)c->r2;
    if (slot_kind == VL_R2_RELOAD_PBR3D_VERT || slot_kind == VL_R2_RELOAD_PBR3D_FRAG ||
        slot_kind == VL_R2_RELOAD_QUAD2D_VERT || slot_kind == VL_R2_RELOAD_QUAD2D_FRAG) {
        if (!c->has_gfx_shaders) { g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE; }
        VkShaderModule old_v3 = c->v3d_mod, old_f3 = c->f3d_mod;
        VkShaderModule old_v2 = c->v2d_mod, old_f2 = c->f2d_mod;
        VkShaderModule* target = (slot_kind == VL_R2_RELOAD_PBR3D_VERT) ? &c->v3d_mod :
                                 (slot_kind == VL_R2_RELOAD_PBR3D_FRAG) ? &c->f3d_mod :
                                 (slot_kind == VL_R2_RELOAD_QUAD2D_VERT) ? &c->v2d_mod : &c->f2d_mod;
        VkShaderModule old_mod = *target;
        *target = nm;
        VkPipeline np3 = 0, np2 = 0;
        rc = vl_build_gfx_pipelines(c, c->offscreen_rp, &np3, &np2);
        if (rc != VL_VK_OK) {
            c->v3d_mod = old_v3; c->f3d_mod = old_f3;
            c->v2d_mod = old_v2; c->f2d_mod = old_f2;
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return rc;
        }
        g_vk.vkDestroyPipeline(c->device, c->pipe3d_offscreen, NULL);
        g_vk.vkDestroyPipeline(c->device, c->pipe2d_offscreen, NULL);
        g_vk.vkDestroyShaderModule(c->device, old_mod, NULL);
        c->pipe3d_offscreen = np3; c->pipe2d_offscreen = np2;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_COMPUTE_SCALE) {
        rc = vl_r2_reload_compute_slot(c->device, nm, c->comp_layout, &c->comp_mod, &c->comp_pipe);
        if (rc == VL_VK_OK) c->has_compute = 1;
        return rc;
    }
    if (slot_kind == VL_R2_RELOAD_INDIRECT_CULL) {
        if (!r) { g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE; }
        rc = vl_r2_reload_compute_slot(c->device, nm, r->icull_layout, &r->icull_mod, &r->icull_pipe);
        if (rc == VL_VK_OK) r->has_icull_pipeline = 1;
        return rc;
    }
    if (slot_kind == VL_R2_RELOAD_CLUSTER_LIGHTS) {
        if (!r) { g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE; }
        rc = vl_r2_reload_compute_slot(c->device, nm, r->clight_layout, &r->clight_mod, &r->clight_pipe);
        if (rc == VL_VK_OK) r->has_clight_pipeline = 1;
        return rc;
    }
    if (slot_kind == VL_R2_RELOAD_SOLARI_RESTIR) {
        if (!r) { g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE; }
        rc = vl_r2_reload_compute_slot(c->device, nm, r->restir_layout, &r->restir_mod, &r->restir_pipe);
        if (rc == VL_VK_OK) r->has_restir_pipeline = 1;
        return rc;
    }
    if (!r || !r->has_r2_pipelines) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    if (slot_kind == VL_R2_RELOAD_PBR_FULL_VERT || slot_kind == VL_R2_RELOAD_PBR_FULL_FRAG) {
        VkShaderModule nv = (slot_kind == VL_R2_RELOAD_PBR_FULL_VERT) ? nm : r->pbr_full_v_mod;
        VkShaderModule nf = (slot_kind == VL_R2_RELOAD_PBR_FULL_FRAG) ? nm : r->pbr_full_f_mod;
        VkPipeline npm = 0, np1 = 0;
        if (c->supports_msaa4 && r->msaa_rp) {
            if ((rc = vl_r2_build_pbr_full_pipe(c, nv, nf, r->pbr_full_layout, r->msaa_rp, VK_SAMPLE_COUNT_4_BIT, &npm)) != VL_VK_OK) {
                g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
            }
        }
        if ((rc = vl_r2_build_pbr_full_pipe(c, nv, nf, r->pbr_full_layout, r->hdr_1x_rp, VK_SAMPLE_COUNT_1_BIT, &np1)) != VL_VK_OK) {
            if (npm) g_vk.vkDestroyPipeline(c->device, npm, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        if (r->pbr_full_msaa_pipe) g_vk.vkDestroyPipeline(c->device, r->pbr_full_msaa_pipe, NULL);
        if (r->pbr_full_1x_pipe)   g_vk.vkDestroyPipeline(c->device, r->pbr_full_1x_pipe, NULL);
        if (slot_kind == VL_R2_RELOAD_PBR_FULL_VERT) { g_vk.vkDestroyShaderModule(c->device, r->pbr_full_v_mod, NULL); r->pbr_full_v_mod = nm; }
        else { g_vk.vkDestroyShaderModule(c->device, r->pbr_full_f_mod, NULL); r->pbr_full_f_mod = nm; }
        r->pbr_full_msaa_pipe = npm; r->pbr_full_1x_pipe = np1;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_SSAO_FRAG) {
        VkPipeline np = 0;
        if ((rc = vl_r2_build_fs_pipe(c, r->fs_v_mod, nm, r->ssao_layout, r->fs_hdr_rp, &np)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        g_vk.vkDestroyPipeline(c->device, r->ssao_pipe, NULL);
        g_vk.vkDestroyShaderModule(c->device, r->ssao_f_mod, NULL);
        r->ssao_pipe = np; r->ssao_f_mod = nm;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_MBLUR_FRAG) {
        VkPipeline np = 0;
        if ((rc = vl_r2_build_fs_pipe(c, r->fs_v_mod, nm, r->mblur_layout, r->fs_hdr_rp, &np)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        g_vk.vkDestroyPipeline(c->device, r->mblur_pipe, NULL);
        g_vk.vkDestroyShaderModule(c->device, r->mblur_f_mod, NULL);
        r->mblur_pipe = np; r->mblur_f_mod = nm;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_COMP_R2_FRAG) {
        VkPipeline np = 0, npf = 0;
        if ((rc = vl_r2_build_fs_pipe(c, r->fs_v_mod, nm, r->comp_r2_layout, r->fs_rgba_rp, &np)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        if ((rc = vl_r2_build_fs_pipe(c, r->fs_v_mod, nm, r->comp_r2_layout, r->final_rp, &npf)) != VL_VK_OK) {
            g_vk.vkDestroyPipeline(c->device, np, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        g_vk.vkDestroyPipeline(c->device, r->comp_r2_pipe, NULL);
        g_vk.vkDestroyPipeline(c->device, r->comp_r2_final_pipe, NULL);
        g_vk.vkDestroyShaderModule(c->device, r->comp_r2_f_mod, NULL);
        r->comp_r2_pipe = np; r->comp_r2_final_pipe = npf; r->comp_r2_f_mod = nm;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_SMAA_FRAG) {
        VkPipeline np = 0;
        if ((rc = vl_r2_build_fs_pipe(c, r->fs_v_mod, nm, r->smaa_layout, r->final_rp, &np)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        g_vk.vkDestroyPipeline(c->device, r->smaa_pipe, NULL);
        g_vk.vkDestroyShaderModule(c->device, r->smaa_f_mod, NULL);
        r->smaa_pipe = np; r->smaa_f_mod = nm;
        return VL_VK_OK;
    }
    if (slot_kind == VL_R2_RELOAD_UI_RICH_VERT || slot_kind == VL_R2_RELOAD_UI_RICH_FRAG) {
        VkShaderModule nv = (slot_kind == VL_R2_RELOAD_UI_RICH_VERT) ? nm : r->ui_rich_v_mod;
        VkShaderModule nf = (slot_kind == VL_R2_RELOAD_UI_RICH_FRAG) ? nm : r->ui_rich_f_mod;
        VkPipeline np = 0;
        if ((rc = vl_r2_build_ui_rich_pipe(c, nv, nf, r->ui_rich_layout, r->ui_overlay_rp, &np)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
        g_vk.vkDestroyPipeline(c->device, r->ui_rich_pipe, NULL);
        if (slot_kind == VL_R2_RELOAD_UI_RICH_VERT) { g_vk.vkDestroyShaderModule(c->device, r->ui_rich_v_mod, NULL); r->ui_rich_v_mod = nm; }
        else { g_vk.vkDestroyShaderModule(c->device, r->ui_rich_f_mod, NULL); r->ui_rich_f_mod = nm; }
        r->ui_rich_pipe = np;
        return VL_VK_OK;
    }
    g_vk.vkDestroyShaderModule(c->device, nm, NULL);
    vl_set_err("unsupported shader reload slot");
    return VL_VK_ERR_INVALID_ARG;
}

/* =========================================================================
 * Indirect Frustum Cull + vkCmdDrawIndexedIndirect
 * ========================================================================= */

int32_t vl_vk_set_indirect_cull_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = vl_r2_state(c);
    if (!r) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    if (!r->icull_dsl) {
        VkDescriptorSetLayoutBinding b[4] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 4, 1, &r->icull_dsl, &r->icull_ds, &r->icull_layout)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpci.stage.module = nm; cpci.stage.pName = "main";
    cpci.layout = r->icull_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
    }
    if (r->icull_pipe) g_vk.vkDestroyPipeline(c->device, r->icull_pipe, NULL);
    if (r->icull_mod)  g_vk.vkDestroyShaderModule(c->device, r->icull_mod, NULL);
    r->icull_mod = nm; r->icull_pipe = np; r->has_icull_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_indirect_draw(uint64_t handle,
                                     const float* clear_rgba4,
                                     const uint8_t* scene_ubo, uint32_t scene_ubo_len,
                                     const uint8_t* cull_ubo, uint32_t cull_ubo_len,
                                     const uint8_t* spheres, uint32_t count,
                                     const uint8_t* v3d, uint32_t v3d_bytes,
                                     const uint32_t* i3d, uint32_t i3d_count,
                                     uint32_t* out_vis,
                                     uint32_t* out_cmd5,
                                     uint8_t* out_rgba, uint32_t out_rgba_len,
                                     VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = (VLR2State*)c->r2;
    if (!r || !r->has_icull_pipeline || !c->has_gfx_shaders) return VL_VK_ERR_PIPELINE;
    if (!cull_ubo || cull_ubo_len < 112u || !scene_ubo || scene_ubo_len < 176u || !out_cmd5) return VL_VK_ERR_INVALID_ARG;
    if (count == 0 || !spheres || !out_vis || (uint64_t)count * VL_CULL_SPHERE_STRIDE > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) return VL_VK_ERR_INVALID_ARG;
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, NULL, 0);
    if (vrc != VL_VK_OK) return vrc;

    uint64_t t0 = vl_now_us();
    int rc;
    VkDeviceSize sph_bytes = (VkDeviceSize)count * VL_CULL_SPHERE_STRIDE;
    VkDeviceSize vis_bytes = (VkDeviceSize)count * 4ULL;
    if ((rc = vl_ensure_buffer(c, &r->icull_ubo_buf, cull_ubo_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->icull_sph_buf, sph_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->icull_vis_buf, vis_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->icull_cmd_buf, VL_R2_INDIRECT_CMD_SIZE,
                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &c->ubo_buf, scene_ubo_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;

    memcpy(r->icull_ubo_buf.mapped, cull_ubo, cull_ubo_len);
    memcpy(r->icull_sph_buf.mapped, spheres, (size_t)sph_bytes);
    memset(r->icull_vis_buf.mapped, 0, (size_t)vis_bytes);
    uint32_t init_cmd[5] = { i3d_count, 0u, 0u, 0u, 0u };
    memcpy(r->icull_cmd_buf.mapped, init_cmd, sizeof(init_cmd));
    memcpy(c->ubo_buf.mapped, scene_ubo, scene_ubo_len);
    vl_update_ubo_descriptor(c, scene_ubo_len);
    memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
    memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);

    VkDescriptorBufferInfo bi0 = { r->icull_ubo_buf.buf, 0, cull_ubo_len };
    VkDescriptorBufferInfo bi1 = { r->icull_sph_buf.buf, 0, sph_bytes };
    VkDescriptorBufferInfo bi2 = { r->icull_vis_buf.buf, 0, vis_bytes };
    VkDescriptorBufferInfo bi3 = { r->icull_cmd_buf.buf, 0, VL_R2_INDIRECT_CMD_SIZE };
    VkWriteDescriptorSet ws[4];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 4; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].dstSet = r->icull_ds; ws[i].descriptorCount = 1; ws[i].dstBinding = (uint32_t)i; }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bi1;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    g_vk.vkUpdateDescriptorSets(c->device, 4, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    /* 1) Compute cull writes IndirectCmdSSBO.instance_count atomically */
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->icull_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->icull_layout, 0, 1, &r->icull_ds, 0, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (count + 63u) / 64u, 1, 1);

    /* 2) Barrier: compute write -> indirect draw read & host read */
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_HOST_BIT,
                              0, 1, &mb, 0, NULL, 0, NULL);

    /* 3) Render pass executing vkCmdDrawIndexedIndirect from GPU-written command buffer */
    VkClearValue clears[2];
    memset(clears, 0, sizeof(clears));
    if (clear_rgba4) memcpy(clears[0].color.float32, clear_rgba4, 16); else clears[0].color.float32[3] = 1.0f;
    clears[1].depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = c->offscreen_rp; rpbi.framebuffer = c->offscreen_fb;
    rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
    rpbi.clearValueCount = 2; rpbi.pClearValues = clears;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->width, c->height} };
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->pipe3d_offscreen);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->gfx3d_layout, 0, 1, &c->gfx_ds, 0, NULL);
    VkDeviceSize zero = 0;
    g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
    g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
    g_vk.vkCmdDrawIndexedIndirect(c->cmd_buf, r->icull_cmd_buf.buf, 0, 1, VL_R2_INDIRECT_CMD_SIZE);
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    VkImageMemoryBarrier bar = {0};
    bar.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    bar.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    bar.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    bar.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.image = c->color_img;
    bar.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bar.subresourceRange.levelCount = 1; bar.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bar);
    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent.width = c->width; region.imageExtent.height = c->height; region.imageExtent.depth = 1;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1, &region);
    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hbar, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_vis, r->icull_vis_buf.mapped, (size_t)vis_bytes);
    memcpy(out_cmd5, r->icull_cmd_buf.mapped, VL_R2_INDIRECT_CMD_SIZE);
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    if (out_stats) {
        out_stats->draw_calls = 1u;
        out_stats->triangles = (i3d_count / 3u) * out_cmd5[1];
        out_stats->vertices_3d = v3d_bytes / VL_VERTEX3D_STRIDE;
        out_stats->vertices_2d = 0;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

/* =========================================================================
 * 4-Bone Skeletal Skinning + 4 Morph Targets
 * ========================================================================= */

int32_t vl_vk_set_morph_skin_pipeline(uint64_t handle,
                                      const uint8_t* sv_spv, uint32_t sv_len,
                                      const uint8_t* sf_spv, uint32_t sf_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = vl_r2_state(c);
    if (!r) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule mv = 0, mf = 0;
    int rc = vl_create_shader_mod(c->device, sv_spv, sv_len, &mv);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, sf_spv, sf_len, &mf);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, mv, NULL); return rc; }

    if (!r->mskin_dsl) {
        VkDescriptorSetLayoutBinding b[4] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 4, 1, &r->mskin_dsl, &r->mskin_ds, &r->mskin_layout)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
            return rc;
        }
    }

    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = mv; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = mf; st[1].pName = "main";
    VkVertexInputBindingDescription bd = { 0, VL_SKIN_VERTEX_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription attrs[6] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT,   12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT,      24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
        { 4, 0, VK_FORMAT_R32G32B32A32_UINT,  48 },
        { 5, 0, VK_FORMAT_R32G32B32A32_SFLOAT,64 },
    };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd;
    vi.vertexAttributeDescriptionCount = 6; vi.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = VK_TRUE; ds.depthWriteEnable = VK_TRUE; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cba = {0};
    cba.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    uint32_t dyn_s[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_s;
    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2; gpci.pStages = st;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = r->mskin_layout; gpci.renderPass = c->offscreen_rp;
    VkPipeline np = 0;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    if (r->mskin_pipe)  g_vk.vkDestroyPipeline(c->device, r->mskin_pipe, NULL);
    if (r->mskin_v_mod) g_vk.vkDestroyShaderModule(c->device, r->mskin_v_mod, NULL);
    if (r->mskin_f_mod) g_vk.vkDestroyShaderModule(c->device, r->mskin_f_mod, NULL);
    r->mskin_v_mod = mv; r->mskin_f_mod = mf; r->mskin_pipe = np; r->has_mskin_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_render_skinned_morph(uint64_t handle,
                                   const float* clear_rgba4,
                                   const uint8_t* uniforms, uint32_t uniforms_len,
                                   const uint8_t* bones, uint32_t bones_bytes,
                                   const uint8_t* morph_weights, uint32_t morph_weights_len,
                                   const uint8_t* morph_deltas, uint32_t morph_deltas_bytes,
                                   const uint8_t* sv3d, uint32_t sv3d_bytes,
                                   const uint32_t* i3d, uint32_t i3d_count,
                                   uint8_t* out_rgba, uint32_t out_rgba_len,
                                   VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = (VLR2State*)c->r2;
    if (!r || !r->has_mskin_pipeline) return VL_VK_ERR_PIPELINE;
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) return VL_VK_ERR_INVALID_ARG;
    if (!uniforms || uniforms_len < 176u || !bones || bones_bytes < 64u || (bones_bytes % 64u) != 0 ||
        !morph_weights || morph_weights_len < VL_R2_MORPH_UBO_SIZE || !morph_deltas || morph_deltas_bytes < 64u) {
        return VL_VK_ERR_INVALID_ARG;
    }
    int vrc = vl_validate_draw_inputs(VL_SKIN_VERTEX_STRIDE, sv3d, sv3d_bytes, i3d, i3d_count, NULL, 0);
    if (vrc != VL_VK_OK) return vrc;
    uint64_t vert_count = (uint64_t)(sv3d_bytes / VL_SKIN_VERTEX_STRIDE);
    uint64_t min_morph_bytes = vert_count * 64ULL;
    if ((uint64_t)morph_deltas_bytes < min_morph_bytes) {
        vl_set_err("morph_deltas buffer smaller than vertex_count * 64 bytes");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint64_t t0 = vl_now_us();
    int rc;
    if ((rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->mskin_bone_buf, bones_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->mskin_weights_buf, VL_R2_MORPH_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->mskin_deltas_buf, morph_deltas_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->mskin_v_buf, sv3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;

    memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
    memcpy(r->mskin_bone_buf.mapped, bones, bones_bytes);
    memcpy(r->mskin_weights_buf.mapped, morph_weights, VL_R2_MORPH_UBO_SIZE);
    memcpy(r->mskin_deltas_buf.mapped, morph_deltas, morph_deltas_bytes);
    memcpy(r->mskin_v_buf.mapped, sv3d, sv3d_bytes);
    memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);

    VkDescriptorBufferInfo bi0 = { c->ubo_buf.buf, 0, uniforms_len };
    VkDescriptorBufferInfo bi1 = { r->mskin_bone_buf.buf, 0, bones_bytes };
    VkDescriptorBufferInfo bi2 = { r->mskin_weights_buf.buf, 0, VL_R2_MORPH_UBO_SIZE };
    VkDescriptorBufferInfo bi3 = { r->mskin_deltas_buf.buf, 0, morph_deltas_bytes };
    VkWriteDescriptorSet ws[4];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 4; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].dstSet = r->mskin_ds; ws[i].descriptorCount = 1; ws[i].dstBinding = (uint32_t)i; }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bi1;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    g_vk.vkUpdateDescriptorSets(c->device, 4, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    VkClearValue clears[2];
    memset(clears, 0, sizeof(clears));
    if (clear_rgba4) memcpy(clears[0].color.float32, clear_rgba4, 16); else clears[0].color.float32[3] = 1.0f;
    clears[1].depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = c->offscreen_rp; rpbi.framebuffer = c->offscreen_fb;
    rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
    rpbi.clearValueCount = 2; rpbi.pClearValues = clears;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->width, c->height} };
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->mskin_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, r->mskin_layout, 0, 1, &r->mskin_ds, 0, NULL);
    VkDeviceSize zero = 0;
    g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &r->mskin_v_buf.buf, &zero);
    g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
    g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    VkImageMemoryBarrier bar = {0};
    bar.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    bar.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    bar.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    bar.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT;
    bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
    bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bar.image = c->color_img;
    bar.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bar.subresourceRange.levelCount = 1; bar.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bar);
    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent.width = c->width; region.imageExtent.height = c->height; region.imageExtent.depth = 1;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1, &region);
    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hbar, 0, NULL, 0, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    if (out_stats) {
        out_stats->draw_calls = 1u;
        out_stats->triangles = i3d_count / 3u;
        out_stats->vertices_3d = sv3d_bytes / VL_SKIN_VERTEX_STRIDE;
        out_stats->vertices_2d = 0;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

/* =========================================================================
 * Live Clustered Forward Light Grid Compute (compute_cluster_lights_spv)
 * ========================================================================= */

int32_t vl_vk_set_cluster_lights_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = vl_r2_state(c);
    if (!r) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    if (!r->clight_dsl) {
        VkDescriptorSetLayoutBinding b[4] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 4, 1, &r->clight_dsl, &r->clight_ds, &r->clight_layout)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpci.stage.module = nm; cpci.stage.pName = "main";
    cpci.layout = r->clight_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
    }
    if (r->clight_pipe) g_vk.vkDestroyPipeline(c->device, r->clight_pipe, NULL);
    if (r->clight_mod)  g_vk.vkDestroyShaderModule(c->device, r->clight_mod, NULL);
    r->clight_mod = nm; r->clight_pipe = np; r->has_clight_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_cluster_lights(uint64_t handle,
                                      const uint8_t* cluster_centers, uint32_t cluster_count,
                                      const uint8_t* point_lights, uint32_t light_count,
                                      uint32_t* out_masks) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = (VLR2State*)c->r2;
    if (!r || !r->has_clight_pipeline) return VL_VK_ERR_PIPELINE;
    if (cluster_count == 0) return VL_VK_OK;
    if (!cluster_centers || !out_masks || (light_count > 0 && !point_lights)) return VL_VK_ERR_INVALID_ARG;
    if ((uint64_t)cluster_count * 16ULL > (uint64_t)INT32_MAX ||
        (uint64_t)light_count * 16ULL > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    uint32_t cfg[4] = { cluster_count, light_count, 0u, 0u };
    VkDeviceSize cbytes = (VkDeviceSize)cluster_count * 16ULL;
    VkDeviceSize lbytes = (light_count > 0) ? ((VkDeviceSize)light_count * 16ULL) : 16ULL;
    VkDeviceSize mbytes = (VkDeviceSize)cluster_count * 4ULL;
    int rc;
    if ((rc = vl_ensure_buffer(c, &r->clight_ubo_buf, 16, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->clight_centers_buf, cbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->clight_lights_buf, lbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->clight_masks_buf, mbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    memcpy(r->clight_ubo_buf.mapped, cfg, 16);
    memcpy(r->clight_centers_buf.mapped, cluster_centers, (size_t)cbytes);
    if (light_count > 0) memcpy(r->clight_lights_buf.mapped, point_lights, (size_t)lbytes);
    else memset(r->clight_lights_buf.mapped, 0, 16);
    memset(r->clight_masks_buf.mapped, 0, (size_t)mbytes);

    VkDescriptorBufferInfo bi0 = { r->clight_ubo_buf.buf, 0, 16 };
    VkDescriptorBufferInfo bi1 = { r->clight_centers_buf.buf, 0, cbytes };
    VkDescriptorBufferInfo bi2 = { r->clight_lights_buf.buf, 0, lbytes };
    VkDescriptorBufferInfo bi3 = { r->clight_masks_buf.buf, 0, mbytes };
    VkWriteDescriptorSet ws[4];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 4; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].dstSet = r->clight_ds; ws[i].descriptorCount = 1; ws[i].dstBinding = (uint32_t)i; }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bi1;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    g_vk.vkUpdateDescriptorSets(c->device, 4, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->clight_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->clight_layout, 0, 1, &r->clight_ds, 0, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (cluster_count + 63u) / 64u, 1, 1);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_masks, r->clight_masks_buf.mapped, (size_t)mbytes);
    return VL_VK_OK;
}

/* =========================================================================
 * Live Solari ReSTIR GI Compute (compute_solari_restir_spv)
 * ========================================================================= */

int32_t vl_vk_set_solari_restir_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = vl_r2_state(c);
    if (!r) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    if (!r->restir_dsl) {
        VkDescriptorSetLayoutBinding b[5] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        };
        if ((rc = vl_r2_create_dsl_and_layout(c, b, 5, 1, &r->restir_dsl, &r->restir_ds, &r->restir_layout)) != VL_VK_OK) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return rc;
        }
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpci.stage.module = nm; cpci.stage.pName = "main";
    cpci.layout = r->restir_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
    }
    if (r->restir_pipe) g_vk.vkDestroyPipeline(c->device, r->restir_pipe, NULL);
    if (r->restir_mod)  g_vk.vkDestroyShaderModule(c->device, r->restir_mod, NULL);
    r->restir_mod = nm; r->restir_pipe = np; r->has_restir_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_solari_restir(uint64_t handle,
                                     const uint8_t* cfg_ubo32,
                                     uint32_t px_count,
                                     uint32_t light_count,
                                     const uint8_t* lights_buf,
                                     const uint8_t* gbuf,
                                     const uint8_t* prev_res,
                                     uint8_t* out_res) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLR2State* r = (VLR2State*)c->r2;
    if (!r || !r->has_restir_pipeline) return VL_VK_ERR_PIPELINE;
    if (px_count == 0) return VL_VK_OK;
    if (!cfg_ubo32 || !gbuf || !prev_res || !out_res || (light_count > 0 && !lights_buf)) return VL_VK_ERR_INVALID_ARG;
    if ((uint64_t)px_count * VL_R2_SOLARI_RES_SIZE > (uint64_t)INT32_MAX ||
        (uint64_t)light_count * 32ULL > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    VkDeviceSize lbytes = (light_count > 0) ? ((VkDeviceSize)light_count * 32ULL) : 32ULL;
    VkDeviceSize gbytes = (VkDeviceSize)px_count * 32ULL;
    VkDeviceSize rbytes = (VkDeviceSize)px_count * VL_R2_SOLARI_RES_SIZE;
    int rc;
    if ((rc = vl_ensure_buffer(c, &r->restir_ubo_buf, 32, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->restir_lights_buf, lbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->restir_gbuf_buf, gbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->restir_prev_buf, rbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &r->restir_out_buf, rbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    memcpy(r->restir_ubo_buf.mapped, cfg_ubo32, 32);
    if (light_count > 0) memcpy(r->restir_lights_buf.mapped, lights_buf, (size_t)lbytes);
    else memset(r->restir_lights_buf.mapped, 0, 32);
    memcpy(r->restir_gbuf_buf.mapped, gbuf, (size_t)gbytes);
    memcpy(r->restir_prev_buf.mapped, prev_res, (size_t)rbytes);
    memset(r->restir_out_buf.mapped, 0, (size_t)rbytes);

    VkDescriptorBufferInfo bi0 = { r->restir_ubo_buf.buf, 0, 32 };
    VkDescriptorBufferInfo bi1 = { r->restir_lights_buf.buf, 0, lbytes };
    VkDescriptorBufferInfo bi2 = { r->restir_gbuf_buf.buf, 0, gbytes };
    VkDescriptorBufferInfo bi3 = { r->restir_prev_buf.buf, 0, rbytes };
    VkDescriptorBufferInfo bi4 = { r->restir_out_buf.buf, 0, rbytes };
    VkWriteDescriptorSet ws[5];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 5; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].dstSet = r->restir_ds; ws[i].descriptorCount = 1; ws[i].dstBinding = (uint32_t)i; }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bi1;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo = &bi4;
    g_vk.vkUpdateDescriptorSets(c->device, 5, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->restir_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, r->restir_layout, 0, 1, &r->restir_ds, 0, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (px_count + 63u) / 64u, 1, 1);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_res, r->restir_out_buf.mapped, (size_t)rbytes);
    return VL_VK_OK;
}
