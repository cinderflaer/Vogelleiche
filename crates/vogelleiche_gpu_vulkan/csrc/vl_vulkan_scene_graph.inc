/*
 * vl_vulkan_scene_graph.inc - Unified Multi-Pass HDR16F Scene Render Graph Backend.
 *
 * Included by vl_vulkan.c. Executes all 4 passes in ONE Vulkan command buffer
 * (zero CPU readback between passes, zero per-draw clear):
 *   Pass 1: D32_SFLOAT Depth Prepass (instanced + 65-bone LBS skinned + AlphaMask discard)
 *   Pass 2: 4-Cascade 2048x2048 CSM Depth Array Atlas (AlphaMask discard + instanced + skinned)
 *   Pass 3: Main HDR16F (RGBA16F) Scene Pass (4-map PBR + cotangent TBN + 16-tap Vogel-disk PCF
 *           + GPU instancing + 65-bone skinning + Rayleigh/Mie sky + shared-pass custom WGSL)
 *   Pass 4: 4-Mip Karis Bloom + ColorGrading + AgX/ACES/Reinhard + FXAA
 *           -> offscreen RGBA8 readback OR direct Vulkan Swapchain present (zero CPU readback).
 */

#ifndef VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT
#define VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI
#endif

#define VL_SG_MAX_TEXTURES     256u
#define VL_SG_MAX_MATERIALS    256u
#define VL_SG_MAX_CUSTOM_PIPES 16u
#define VL_SG_MAX_CUSTOM_DRAWS 16u
#define VL_SG_CSM_RES          2048u
#define VL_SG_CSM_LAYERS       4u
#define VL_SG_FRAME_UBO_SIZE   608u
#define VL_SG_PUSH_SIZE        64u
#define VL_SG_BLOOM_MIPS       4u

typedef struct {
    uint32_t instance_base;
    uint32_t bone_offset;
    uint32_t skin_enabled;
    uint32_t cascade_idx;
    float    alpha_cutoff;
    uint32_t flags;
    float    metallic;
    float    roughness;
    float    emissive_r;
    float    emissive_g;
    float    emissive_b;
    float    uv_scale;
    float    base_r;
    float    base_g;
    float    base_b;
    float    base_a;
} VLSgPush;

_Static_assert(sizeof(VLSgPush) == 64, "VLSgPush must be 64 bytes");

typedef struct {
    uint32_t albedo_tex;
    uint32_t normal_tex;
    uint32_t mr_tex;
    uint32_t emissive_tex;
    uint32_t flags;
    uint32_t double_sided;
    float    alpha_cutoff;
    float    metallic;
    float    roughness;
    float    emissive_r;
    float    emissive_g;
    float    emissive_b;
    float    uv_scale;
    float    base_r;
    float    base_g;
    float    base_b;
    float    base_a;
    uint32_t _pad;
} VLSgMatDesc;

typedef struct {
    uint32_t vert_byte_offset;
    uint32_t index_offset;
    uint32_t index_count;
} VLSgMeshSpan;

typedef struct {
    uint32_t mesh_idx;
    uint32_t material_idx;
    uint32_t instance_offset;
    uint32_t instance_count;
    uint32_t bone_offset;
    uint32_t skin_enabled;
    uint32_t casts_shadows;
    uint32_t visible;
} VLSgDrawCmd;

typedef struct {
    uint32_t depth_prepass_draws;
    uint32_t csm_draws;
    uint32_t main_draws;
    uint32_t custom_draws;
    uint32_t total_instances;
    uint32_t skinned_draws;
    uint32_t bloom_passes;
    uint32_t _pad;
    uint64_t gpu_time_us;
} VLSgStats;

typedef struct {
    int            in_use;
    uint32_t       width;
    uint32_t       height;
    VkImage        img;
    VkDeviceMemory mem;
    VkImageView    view;
    VkSampler      sampler;
} VLSgTex;

typedef struct {
    int                   in_use;
    uint32_t              vertex_stride;
    VkShaderModule        vert_mod;
    VkShaderModule        frag_mod;
    VkDescriptorSetLayout g2_dsl;
    VkPipelineLayout      layout;
    VkPipeline            pipe;
} VLSgCustomPipe;

typedef struct {
    VkDescriptorSet g0_ds;
    VkDescriptorSet g1_ds;
    VkDescriptorSet g2_ds;
    VLBuffer        view_ubo;
    VLBuffer        globals_ubo;
    VLBuffer        lights_ubo;
    VLBuffer        mesh_ubo;
    VLBuffer        mat_ubo;
    VLBuffer        vbuf;
    VLBuffer        ibuf;
} VLSgCustomSlot;

typedef struct {
    int                   initialized;
    int                   pipelines_ready;
    uint32_t              w;
    uint32_t              h;

    VkDescriptorPool      pool;
    VkSampler             lin_sampler;
    VkSampler             near_sampler;
    VkSampler             csm_sampler;

    /* Fallback 1x1 textures */
    VLSgTex               def_white;
    VLSgTex               def_normal;
    VLSgTex               def_black;
    VLSgTex               textures[VL_SG_MAX_TEXTURES + 1u];

    /* Pass 1: Prepass depth (D32_SFLOAT) */
    VkImage               prepass_img;
    VkDeviceMemory        prepass_mem;
    VkImageView           prepass_view;
    VkRenderPass          prepass_rp;
    VkFramebuffer         prepass_fb;

    /* Pass 2: 4-cascade 2048x2048 CSM depth array */
    VkImage               csm_img;
    VkDeviceMemory        csm_mem;
    VkImageView           csm_array_view;
    VkImageView           csm_layer_view[VL_SG_CSM_LAYERS];
    VkRenderPass          csm_rp;
    VkFramebuffer         csm_fb[VL_SG_CSM_LAYERS];

    /* Pass 3: Main HDR16F color + D32_SFLOAT depth */
    VkImage               hdr_img;
    VkDeviceMemory        hdr_mem;
    VkImageView           hdr_view;
    VkImage               scene_depth_img;
    VkDeviceMemory        scene_depth_mem;
    VkImageView           scene_depth_view;
    VkRenderPass          hdr_rp;
    VkFramebuffer         hdr_fb;

    /* Pass 4: 4-mip Karis Bloom + SDR offscreen */
    VkRenderPass          bloom_rp;
    VkRenderPass          bloom_load_rp;
    VkRenderPass          sdr_rp;
    VLAaaTarget           bloom[VL_SG_BLOOM_MIPS];
    VLAaaTarget           sdr;

    /* Cached direct-swapchain render pass / pipeline / framebuffers */
    VkSwapchainKHR        cached_sc;
    uint32_t              cached_sc_fmt;
    uint32_t              cached_sc_w;
    uint32_t              cached_sc_h;
    uint32_t              cached_sc_count;
    VkRenderPass          sc_rp;
    VkPipeline            sc_post_pipe;
    VkFramebuffer         sc_fbs[VL_MAX_SWAPCHAIN_IMAGES];

    /* Descriptor layouts & sets for passes 1-3 */
    VkDescriptorSetLayout g0_dsl;
    VkDescriptorSetLayout mat_dsl;
    VkDescriptorSet       g0_ds;
    VkDescriptorSet       mat_ds[VL_SG_MAX_MATERIALS];
    VkPipelineLayout      scene_pl;

    /* Pass 1-3 pipelines */
    VkPipeline            depth_pipe;
    VkPipeline            depth_pipe_2s;
    VkPipeline            csm_pipe;
    VkPipeline            csm_pipe_2s;
    VkPipeline            pbr_pipe;
    VkPipeline            pbr_pipe_2s;
    VkPipeline            sky_pipe;

    /* Pass 4 bloom + post pipelines & descriptors */
    VkShaderModule        fs_vert_mod;
    VkShaderModule        post_frag_mod;
    VkDescriptorSetLayout bloom_dsl;
    VkDescriptorSetLayout post_dsl;
    VkPipelineLayout      bloom_pl;
    VkPipelineLayout      post_pl;
    VkPipeline            bloom_down_pipe;
    VkPipeline            bloom_up_pipe;
    VkPipeline            post_pipe;
    VkDescriptorSet       down_ds[VL_SG_BLOOM_MIPS];
    VkDescriptorSet       up_ds[VL_SG_BLOOM_MIPS - 1u];
    VkDescriptorSet       post_ds;

    /* Shared-pass custom WGSL layouts & slots */
    VkDescriptorSetLayout custom_g0_dsl;
    VkDescriptorSetLayout custom_g1_dsl;
    VLSgCustomPipe        custom_pipes[VL_SG_MAX_CUSTOM_PIPES + 1u];
    VLSgCustomSlot        custom_slots[VL_SG_MAX_CUSTOM_DRAWS];

    /* Dynamic GPU buffers */
    VLBuffer              frame_ubo;
    VLBuffer              inst_ssbo;
    VLBuffer              bone_ssbo;
    VLBuffer              vbuf;
    VLBuffer              ibuf;
    VLBuffer              down_ubo[VL_SG_BLOOM_MIPS];
    VLBuffer              up_ubo[VL_SG_BLOOM_MIPS - 1u];
    VLBuffer              post_ubo;
} VLSceneGraphState;

static VLSceneGraphState g_sg_state[VL_MAX_CONTEXTS];

static VLSceneGraphState* vl_sg_get_state(VLContext* c) {
    ptrdiff_t idx = c - g_ctxs;
    if (idx < 0 || idx >= VL_MAX_CONTEXTS) return NULL;
    return &g_sg_state[idx];
}

static void vl_sg_destroy_tex(VkDevice dev, VLSgTex* t) {
    if (t->sampler) { g_vk.vkDestroySampler(dev, t->sampler, NULL); t->sampler = VK_NULL_HANDLE; }
    if (t->view)    { g_vk.vkDestroyImageView(dev, t->view, NULL); t->view = VK_NULL_HANDLE; }
    if (t->img)     { g_vk.vkDestroyImage(dev, t->img, NULL); t->img = VK_NULL_HANDLE; }
    if (t->mem)     { g_vk.vkFreeMemory(dev, t->mem, NULL); t->mem = VK_NULL_HANDLE; }
    memset(t, 0, sizeof(*t));
}

static void vl_sg_destroy_custom_pipe(VkDevice dev, VLSgCustomPipe* p) {
    if (p->pipe)     { g_vk.vkDestroyPipeline(dev, p->pipe, NULL); p->pipe = VK_NULL_HANDLE; }
    if (p->layout)   { g_vk.vkDestroyPipelineLayout(dev, p->layout, NULL); p->layout = VK_NULL_HANDLE; }
    if (p->g2_dsl)   { g_vk.vkDestroyDescriptorSetLayout(dev, p->g2_dsl, NULL); p->g2_dsl = VK_NULL_HANDLE; }
    if (p->vert_mod) { g_vk.vkDestroyShaderModule(dev, p->vert_mod, NULL); p->vert_mod = VK_NULL_HANDLE; }
    if (p->frag_mod) { g_vk.vkDestroyShaderModule(dev, p->frag_mod, NULL); p->frag_mod = VK_NULL_HANDLE; }
    memset(p, 0, sizeof(*p));
}

static void vl_sg_destroy_sc_cache(VkDevice dev, VLSceneGraphState* st) {
    for (uint32_t i = 0; i < VL_MAX_SWAPCHAIN_IMAGES; i++) {
        if (st->sc_fbs[i]) { g_vk.vkDestroyFramebuffer(dev, st->sc_fbs[i], NULL); st->sc_fbs[i] = VK_NULL_HANDLE; }
    }
    if (st->sc_post_pipe) { g_vk.vkDestroyPipeline(dev, st->sc_post_pipe, NULL); st->sc_post_pipe = VK_NULL_HANDLE; }
    if (st->sc_rp)        { g_vk.vkDestroyRenderPass(dev, st->sc_rp, NULL); st->sc_rp = VK_NULL_HANDLE; }
    st->cached_sc = VK_NULL_HANDLE;
    st->cached_sc_fmt = 0u;
    st->cached_sc_w = 0u;
    st->cached_sc_h = 0u;
    st->cached_sc_count = 0u;
}

static void vl_sg_destroy_sized_targets(VkDevice dev, VLSceneGraphState* st) {
    if (st->prepass_fb)   { g_vk.vkDestroyFramebuffer(dev, st->prepass_fb, NULL); st->prepass_fb = VK_NULL_HANDLE; }
    if (st->prepass_view) { g_vk.vkDestroyImageView(dev, st->prepass_view, NULL); st->prepass_view = VK_NULL_HANDLE; }
    if (st->prepass_img)  { g_vk.vkDestroyImage(dev, st->prepass_img, NULL); st->prepass_img = VK_NULL_HANDLE; }
    if (st->prepass_mem)  { g_vk.vkFreeMemory(dev, st->prepass_mem, NULL); st->prepass_mem = VK_NULL_HANDLE; }
    if (st->hdr_fb)           { g_vk.vkDestroyFramebuffer(dev, st->hdr_fb, NULL); st->hdr_fb = VK_NULL_HANDLE; }
    if (st->hdr_view)         { g_vk.vkDestroyImageView(dev, st->hdr_view, NULL); st->hdr_view = VK_NULL_HANDLE; }
    if (st->hdr_img)          { g_vk.vkDestroyImage(dev, st->hdr_img, NULL); st->hdr_img = VK_NULL_HANDLE; }
    if (st->hdr_mem)          { g_vk.vkFreeMemory(dev, st->hdr_mem, NULL); st->hdr_mem = VK_NULL_HANDLE; }
    if (st->scene_depth_view) { g_vk.vkDestroyImageView(dev, st->scene_depth_view, NULL); st->scene_depth_view = VK_NULL_HANDLE; }
    if (st->scene_depth_img)  { g_vk.vkDestroyImage(dev, st->scene_depth_img, NULL); st->scene_depth_img = VK_NULL_HANDLE; }
    if (st->scene_depth_mem)  { g_vk.vkFreeMemory(dev, st->scene_depth_mem, NULL); st->scene_depth_mem = VK_NULL_HANDLE; }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        vl_aaa_destroy_target(dev, &st->bloom[i]);
    }
    vl_aaa_destroy_target(dev, &st->sdr);
    st->w = 0u;
    st->h = 0u;
}

static void vl_cleanup_scene_graph_slot(VLContext* c) {
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->initialized) return;
    VkDevice dev = c->device;
    if (dev) {
        g_vk.vkDeviceWaitIdle(dev);
        vl_sg_destroy_sc_cache(dev, st);
        vl_sg_destroy_sized_targets(dev, st);
        for (uint32_t i = 0; i < VL_SG_CSM_LAYERS; i++) {
            if (st->csm_fb[i])         { g_vk.vkDestroyFramebuffer(dev, st->csm_fb[i], NULL); st->csm_fb[i] = VK_NULL_HANDLE; }
            if (st->csm_layer_view[i]) { g_vk.vkDestroyImageView(dev, st->csm_layer_view[i], NULL); st->csm_layer_view[i] = VK_NULL_HANDLE; }
        }
        if (st->csm_array_view) { g_vk.vkDestroyImageView(dev, st->csm_array_view, NULL); }
        if (st->csm_img)        { g_vk.vkDestroyImage(dev, st->csm_img, NULL); }
        if (st->csm_mem)        { g_vk.vkFreeMemory(dev, st->csm_mem, NULL); }
        if (st->depth_pipe)     g_vk.vkDestroyPipeline(dev, st->depth_pipe, NULL);
        if (st->depth_pipe_2s)  g_vk.vkDestroyPipeline(dev, st->depth_pipe_2s, NULL);
        if (st->csm_pipe)       g_vk.vkDestroyPipeline(dev, st->csm_pipe, NULL);
        if (st->csm_pipe_2s)    g_vk.vkDestroyPipeline(dev, st->csm_pipe_2s, NULL);
        if (st->pbr_pipe)       g_vk.vkDestroyPipeline(dev, st->pbr_pipe, NULL);
        if (st->pbr_pipe_2s)    g_vk.vkDestroyPipeline(dev, st->pbr_pipe_2s, NULL);
        if (st->sky_pipe)       g_vk.vkDestroyPipeline(dev, st->sky_pipe, NULL);
        if (st->bloom_down_pipe) g_vk.vkDestroyPipeline(dev, st->bloom_down_pipe, NULL);
        if (st->bloom_up_pipe)   g_vk.vkDestroyPipeline(dev, st->bloom_up_pipe, NULL);
        if (st->post_pipe)       g_vk.vkDestroyPipeline(dev, st->post_pipe, NULL);
        if (st->fs_vert_mod)     g_vk.vkDestroyShaderModule(dev, st->fs_vert_mod, NULL);
        if (st->post_frag_mod)   g_vk.vkDestroyShaderModule(dev, st->post_frag_mod, NULL);
        if (st->scene_pl)       g_vk.vkDestroyPipelineLayout(dev, st->scene_pl, NULL);
        if (st->bloom_pl)       g_vk.vkDestroyPipelineLayout(dev, st->bloom_pl, NULL);
        if (st->post_pl)        g_vk.vkDestroyPipelineLayout(dev, st->post_pl, NULL);
        if (st->g0_dsl)         g_vk.vkDestroyDescriptorSetLayout(dev, st->g0_dsl, NULL);
        if (st->mat_dsl)        g_vk.vkDestroyDescriptorSetLayout(dev, st->mat_dsl, NULL);
        if (st->bloom_dsl)      g_vk.vkDestroyDescriptorSetLayout(dev, st->bloom_dsl, NULL);
        if (st->post_dsl)       g_vk.vkDestroyDescriptorSetLayout(dev, st->post_dsl, NULL);
        if (st->custom_g0_dsl)  g_vk.vkDestroyDescriptorSetLayout(dev, st->custom_g0_dsl, NULL);
        if (st->custom_g1_dsl)  g_vk.vkDestroyDescriptorSetLayout(dev, st->custom_g1_dsl, NULL);
        if (st->prepass_rp)     g_vk.vkDestroyRenderPass(dev, st->prepass_rp, NULL);
        if (st->csm_rp)         g_vk.vkDestroyRenderPass(dev, st->csm_rp, NULL);
        if (st->hdr_rp)         g_vk.vkDestroyRenderPass(dev, st->hdr_rp, NULL);
        if (st->bloom_rp)       g_vk.vkDestroyRenderPass(dev, st->bloom_rp, NULL);
        if (st->bloom_load_rp)  g_vk.vkDestroyRenderPass(dev, st->bloom_load_rp, NULL);
        if (st->sdr_rp)         g_vk.vkDestroyRenderPass(dev, st->sdr_rp, NULL);
        for (uint32_t i = 1; i <= VL_SG_MAX_CUSTOM_PIPES; i++) {
            if (st->custom_pipes[i].in_use) vl_sg_destroy_custom_pipe(dev, &st->custom_pipes[i]);
        }
        for (uint32_t i = 0; i < VL_SG_MAX_CUSTOM_DRAWS; i++) {
            VLSgCustomSlot* sl = &st->custom_slots[i];
            vl_destroy_buffer(dev, &sl->view_ubo);
            vl_destroy_buffer(dev, &sl->globals_ubo);
            vl_destroy_buffer(dev, &sl->lights_ubo);
            vl_destroy_buffer(dev, &sl->mesh_ubo);
            vl_destroy_buffer(dev, &sl->mat_ubo);
            vl_destroy_buffer(dev, &sl->vbuf);
            vl_destroy_buffer(dev, &sl->ibuf);
        }
        vl_sg_destroy_tex(dev, &st->def_white);
        vl_sg_destroy_tex(dev, &st->def_normal);
        vl_sg_destroy_tex(dev, &st->def_black);
        for (uint32_t i = 1; i <= VL_SG_MAX_TEXTURES; i++) {
            if (st->textures[i].in_use) vl_sg_destroy_tex(dev, &st->textures[i]);
        }
        vl_destroy_buffer(dev, &st->frame_ubo);
        vl_destroy_buffer(dev, &st->inst_ssbo);
        vl_destroy_buffer(dev, &st->bone_ssbo);
        vl_destroy_buffer(dev, &st->vbuf);
        vl_destroy_buffer(dev, &st->ibuf);
        for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) vl_destroy_buffer(dev, &st->down_ubo[i]);
        for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS - 1u; i++) vl_destroy_buffer(dev, &st->up_ubo[i]);
        vl_destroy_buffer(dev, &st->post_ubo);
        if (st->lin_sampler)  g_vk.vkDestroySampler(dev, st->lin_sampler, NULL);
        if (st->near_sampler) g_vk.vkDestroySampler(dev, st->near_sampler, NULL);
        if (st->csm_sampler)  g_vk.vkDestroySampler(dev, st->csm_sampler, NULL);
        if (st->pool)         g_vk.vkDestroyDescriptorPool(dev, st->pool, NULL);
    }
    memset(st, 0, sizeof(*st));
}

static int vl_sg_upload_tex_into(VLContext* c, VLSgTex* t, uint32_t w, uint32_t h,
                                 uint32_t fmt_code, uint32_t linear_filter, uint32_t repeat_addr,
                                 const uint8_t* pixels, uint32_t pixel_len) {
    if (!pixels || w == 0u || h == 0u) return VL_VK_ERR_INVALID_ARG;
    uint32_t bpp = vl_cm_fmt_bpp(fmt_code);
    uint64_t need = (uint64_t)w * (uint64_t)h * (uint64_t)bpp;
    if (need == 0u || need > (uint64_t)pixel_len) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_ensure_staging_upload(c, (VkDeviceSize)need);
    if (rc != VL_VK_OK) return rc;
    memcpy(c->staging_upload_mapped, pixels, (size_t)need);

    uint32_t vk_fmt = vl_cm_map_fmt(fmt_code);
    rc = vl_create_image_2d(c, w, h, vk_fmt,
                            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT, &t->img, &t->mem, &t->view);
    if (rc != VL_VK_OK) return rc;

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi);

    VkImageMemoryBarrier b0 = {0};
    b0.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b0.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b0.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b0.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b0.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.image = t->img;
    b0.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = 1u;
    b0.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1u, &b0);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = w;
    bic.imageExtent.height = h;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, c->staging_upload_buf, t->img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier b1 = b0;
    b1.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    b1.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b1.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1u, &b1);

    g_vk.vkEndCommandBuffer(c->cmd_buf);
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_sg_destroy_tex(c->device, t);
        return VL_VK_ERR_DEVICE_LOST;
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = linear_filter ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    sci.minFilter = linear_filter ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = repeat_addr ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeV = sci.addressModeU;
    sci.addressModeW = sci.addressModeU;
    sci.maxLod = 1.0f;
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &t->sampler) != VK_SUCCESS) {
        vl_sg_destroy_tex(c->device, t);
        return VL_VK_ERR_INTERNAL;
    }
    t->in_use = 1;
    t->width = w;
    t->height = h;
    return VL_VK_OK;
}

static int vl_sg_create_depth_rp(VkDevice dev, VkRenderPass* out_rp) {
    VkAttachmentDescription att = {0};
    att.format = VK_FORMAT_D32_SFLOAT;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;

    VkAttachmentReference ref = { 0u, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.pDepthStencilAttachment = &ref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAG_TESTS_BIT;
    deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1u;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1u;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2u;
    rpci.pDependencies = deps;
    return g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) == VK_SUCCESS ? VL_VK_OK : VL_VK_ERR_INTERNAL;
}

static int vl_sg_create_hdr_rp(VkDevice dev, VkRenderPass* out_rp) {
    VkAttachmentDescription atts[2];
    memset(atts, 0, sizeof(atts));
    atts[0].format = VK_FORMAT_R16G16B16A16_SFLOAT;
    atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;

    atts[1].format = VK_FORMAT_D32_SFLOAT;
    atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT;

    VkAttachmentReference cref = { 0u, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkAttachmentReference dref = { 1u, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1u;
    sub.pColorAttachments = &cref;
    sub.pDepthStencilAttachment = &dref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAG_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    deps[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT;
    deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 2u;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1u;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2u;
    rpci.pDependencies = deps;
    return g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) == VK_SUCCESS ? VL_VK_OK : VL_VK_ERR_INTERNAL;
}

static int vl_sg_create_csm_atlas(VLContext* c, VLSceneGraphState* st) {
    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_D32_SFLOAT;
    ici.extent.width = VL_SG_CSM_RES;
    ici.extent.height = VL_SG_CSM_RES;
    ici.extent.depth = 1u;
    ici.mipLevels = 1u;
    ici.arrayLayers = VL_SG_CSM_LAYERS;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &st->csm_img) != VK_SUCCESS) {
        vl_set_err("scene_graph csm vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, st->csm_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) return VL_VK_ERR_OUT_OF_MEMORY;
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &st->csm_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, st->csm_img, st->csm_mem, 0) != VK_SUCCESS) {
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkImageViewCreateInfo avci = {0};
    avci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    avci.image = st->csm_img;
    avci.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    avci.format = VK_FORMAT_D32_SFLOAT;
    avci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    avci.subresourceRange.levelCount = 1u;
    avci.subresourceRange.layerCount = VL_SG_CSM_LAYERS;
    if (g_vk.vkCreateImageView(c->device, &avci, NULL, &st->csm_array_view) != VK_SUCCESS) {
        return VL_VK_ERR_INTERNAL;
    }

    for (uint32_t i = 0; i < VL_SG_CSM_LAYERS; i++) {
        VkImageViewCreateInfo lvci = {0};
        lvci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        lvci.image = st->csm_img;
        lvci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        lvci.format = VK_FORMAT_D32_SFLOAT;
        lvci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        lvci.subresourceRange.levelCount = 1u;
        lvci.subresourceRange.baseArrayLayer = i;
        lvci.subresourceRange.layerCount = 1u;
        if (g_vk.vkCreateImageView(c->device, &lvci, NULL, &st->csm_layer_view[i]) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = st->csm_rp;
        fbci.attachmentCount = 1u;
        fbci.pAttachments = &st->csm_layer_view[i];
        fbci.width = VL_SG_CSM_RES;
        fbci.height = VL_SG_CSM_RES;
        fbci.layers = 1u;
        if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &st->csm_fb[i]) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
    }
    return VL_VK_OK;
}

static int vl_sg_create_scene_pipe(VLContext* c, VLSceneGraphState* st,
                                   const uint8_t* vs_spv, uint32_t vs_len,
                                   const uint8_t* fs_spv, uint32_t fs_len,
                                   int has_color, int depth_bias, uint32_t cull_mode,
                                   VkPipeline* out_pipe) {
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
    if (vl_create_shader_mod(c->device, vs_spv, vs_len, &vs) != VL_VK_OK) return VL_VK_ERR_SPIRV_INVALID;
    if (vl_create_shader_mod(c->device, fs_spv, fs_len, &fs) != VL_VK_OK) {
        g_vk.vkDestroyShaderModule(c->device, vs, NULL);
        return VL_VK_ERR_SPIRV_INVALID;
    }

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs;
    stages[1].pName = "main";

    VkVertexInputBindingDescription vbd = { 0u, 80u, 0u };
    VkVertexInputAttributeDescription attrs[6] = {
        { 0u, 0u, VK_FORMAT_R32G32B32_SFLOAT,    0u },
        { 1u, 0u, VK_FORMAT_R32G32B32_SFLOAT,   12u },
        { 2u, 0u, VK_FORMAT_R32G32_SFLOAT,      24u },
        { 3u, 0u, VK_FORMAT_R32G32B32A32_SFLOAT,32u },
        { 4u, 0u, VK_FORMAT_R32G32B32A32_UINT,  48u },
        { 5u, 0u, VK_FORMAT_R32G32B32A32_SFLOAT,64u },
    };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount = 1u;
    vi.pVertexBindingDescriptions = &vbd;
    vi.vertexAttributeDescriptionCount = 6u;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport vp = { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {1u, 1u} };
    VkPipelineViewportStateCreateInfo vps = {0};
    vps.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vps.viewportCount = 1u;
    vps.pViewports = &vp;
    vps.scissorCount = 1u;
    vps.pScissors = &sc;

    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 2u;
    dyn.pDynamicStates = dyn_states;

    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = cull_mode;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;
    if (depth_bias) {
        rs.depthBiasEnable = VK_TRUE;
        rs.depthBiasConstantFactor = 1.25f;
        rs.depthBiasSlopeFactor = 1.75f;
    }

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

    VkPipelineColorBlendAttachmentState cb_att = {0};
    cb_att.colorWriteMask = 0xFu;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = has_color ? 1u : 0u;
    cb.pAttachments = has_color ? &cb_att : NULL;

    VkGraphicsPipelineCreateInfo pci = {0};
    pci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pci.stageCount = 2u;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vps;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = st->scene_pl;
    pci.renderPass = has_color ? st->hdr_rp : (depth_bias ? st->csm_rp : st->prepass_rp);

    VkResult res = g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &pci, NULL, out_pipe);
    g_vk.vkDestroyShaderModule(c->device, vs, NULL);
    g_vk.vkDestroyShaderModule(c->device, fs, NULL);
    return res == VK_SUCCESS ? VL_VK_OK : VL_VK_ERR_PIPELINE;
}

static int vl_sg_create_sky_pipe(VLContext* c, VLSceneGraphState* st,
                                 const uint8_t* vs_spv, uint32_t vs_len,
                                 const uint8_t* fs_spv, uint32_t fs_len) {
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
    if (vl_create_shader_mod(c->device, vs_spv, vs_len, &vs) != VL_VK_OK) return VL_VK_ERR_SPIRV_INVALID;
    if (vl_create_shader_mod(c->device, fs_spv, fs_len, &fs) != VL_VK_OK) {
        g_vk.vkDestroyShaderModule(c->device, vs, NULL);
        return VL_VK_ERR_SPIRV_INVALID;
    }
    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp = { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {1u, 1u} };
    VkPipelineViewportStateCreateInfo vps = {0};
    vps.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vps.viewportCount = 1u; vps.pViewports = &vp; vps.scissorCount = 1u; vps.pScissors = &sc;
    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 2u; dyn.pDynamicStates = dyn_states;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_FALSE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState cb_att = {0};
    cb_att.colorWriteMask = 0xFu;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1u; cb.pAttachments = &cb_att;

    VkGraphicsPipelineCreateInfo pci = {0};
    pci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pci.stageCount = 2u; pci.pStages = stages;
    pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vps; pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms; pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb; pci.pDynamicState = &dyn;
    pci.layout = st->scene_pl; pci.renderPass = st->hdr_rp;

    VkResult res = g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &pci, NULL, &st->sky_pipe);
    g_vk.vkDestroyShaderModule(c->device, vs, NULL);
    g_vk.vkDestroyShaderModule(c->device, fs, NULL);
    return res == VK_SUCCESS ? VL_VK_OK : VL_VK_ERR_PIPELINE;
}

static int vl_sg_ensure_targets(VLContext* c, VLSceneGraphState* st, uint32_t w, uint32_t h) {
    if (w < 1u) w = 1u;
    if (h < 1u) h = 1u;
    if (st->w == w && st->h == h && st->hdr_fb) return VL_VK_OK;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sg_destroy_sized_targets(c->device, st);

    int rc = vl_create_image_2d(c, w, h, VK_FORMAT_D32_SFLOAT,
                                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_DEPTH_BIT, &st->prepass_img, &st->prepass_mem, &st->prepass_view);
    if (rc != VL_VK_OK) return rc;
    VkFramebufferCreateInfo pfb = {0};
    pfb.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    pfb.renderPass = st->prepass_rp;
    pfb.attachmentCount = 1u;
    pfb.pAttachments = &st->prepass_view;
    pfb.width = w; pfb.height = h; pfb.layers = 1u;
    if (g_vk.vkCreateFramebuffer(c->device, &pfb, NULL, &st->prepass_fb) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    rc = vl_create_image_2d(c, w, h, VK_FORMAT_R16G16B16A16_SFLOAT,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT, &st->hdr_img, &st->hdr_mem, &st->hdr_view);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_image_2d(c, w, h, VK_FORMAT_D32_SFLOAT,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            VK_IMAGE_ASPECT_DEPTH_BIT, &st->scene_depth_img, &st->scene_depth_mem, &st->scene_depth_view);
    if (rc != VL_VK_OK) return rc;

    VkImageView hatts[2] = { st->hdr_view, st->scene_depth_view };
    VkFramebufferCreateInfo hfb = {0};
    hfb.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    hfb.renderPass = st->hdr_rp;
    hfb.attachmentCount = 2u; hfb.pAttachments = hatts;
    hfb.width = w; hfb.height = h; hfb.layers = 1u;
    if (g_vk.vkCreateFramebuffer(c->device, &hfb, NULL, &st->hdr_fb) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    uint32_t mw = w, mh = h;
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        mw = (mw > 1u) ? (mw >> 1) : 1u;
        mh = (mh > 1u) ? (mh >> 1) : 1u;
        rc = vl_aaa_create_target(c, mw, mh, VK_FORMAT_R16G16B16A16_SFLOAT,
                                  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                  st->bloom_rp, &st->bloom[i]);
        if (rc != VL_VK_OK) return rc;
    }
    rc = vl_aaa_create_target(c, w, h, VK_FORMAT_R8G8B8A8_UNORM,
                              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                              st->sdr_rp, &st->sdr);
    if (rc != VL_VK_OK) return rc;

    /* Update bloom & post descriptor sets to reference resized targets. */
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        VkImageView src_v = (i == 0u) ? st->hdr_view : st->bloom[i - 1u].view;
        vl_aaa_write_ubo_tex_samp(c, st->down_ds[i], st->down_ubo[i].buf, 32u, src_v, st->lin_sampler);
    }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS - 1u; i++) {
        uint32_t src_mip = (VL_SG_BLOOM_MIPS - 1u) - i;
        vl_aaa_write_ubo_tex_samp(c, st->up_ds[i], st->up_ubo[i].buf, 16u, st->bloom[src_mip].view, st->lin_sampler);
    }
    VkDescriptorBufferInfo pbi = { st->post_ubo.buf, 0, 128u };
    VkDescriptorImageInfo hti = { VK_NULL_HANDLE, st->hdr_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo bti = { VK_NULL_HANDLE, st->bloom[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo lsi = { st->lin_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
    VkWriteDescriptorSet pw[4];
    memset(pw, 0, sizeof(pw));
    pw[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; pw[0].dstSet = st->post_ds; pw[0].dstBinding = 0u;
    pw[0].descriptorCount = 1u; pw[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pw[0].pBufferInfo = &pbi;
    pw[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; pw[1].dstSet = st->post_ds; pw[1].dstBinding = 1u;
    pw[1].descriptorCount = 1u; pw[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; pw[1].pImageInfo = &hti;
    pw[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; pw[2].dstSet = st->post_ds; pw[2].dstBinding = 2u;
    pw[2].descriptorCount = 1u; pw[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; pw[2].pImageInfo = &bti;
    pw[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; pw[3].dstSet = st->post_ds; pw[3].dstBinding = 3u;
    pw[3].descriptorCount = 1u; pw[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER; pw[3].pImageInfo = &lsi;
    g_vk.vkUpdateDescriptorSets(c->device, 4u, pw, 0u, NULL);

    st->w = w;
    st->h = h;
    return VL_VK_OK;
}

static int vl_sg_ensure_sc_resources(VLContext* c, VLSceneGraphState* st, VLWindow* w) {
    if (st->cached_sc == w->swapchain && st->cached_sc_fmt == w->sc_format &&
        st->cached_sc_w == w->sc_w && st->cached_sc_h == w->sc_h &&
        st->cached_sc_count == w->sc_img_count && st->sc_post_pipe) {
        return VL_VK_OK;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sg_destroy_sc_cache(c->device, st);

    int rc = vl_aaa_create_rp(c, w->sc_format, VK_ATTACHMENT_LOAD_OP_CLEAR,
                              VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, &st->sc_rp);
    if (rc != VL_VK_OK) return rc;

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = st->fs_vert_mod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = st->post_frag_mod;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp = { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {1u, 1u} };
    VkPipelineViewportStateCreateInfo vps = {0};
    vps.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vps.viewportCount = 1u; vps.pViewports = &vp; vps.scissorCount = 1u; vps.pScissors = &sc;
    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 2u; dyn.pDynamicStates = dyn_states;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState cb_att = {0}; cb_att.colorWriteMask = 0xFu;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1u; cb.pAttachments = &cb_att;

    VkGraphicsPipelineCreateInfo pci = {0};
    pci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pci.stageCount = 2u; pci.pStages = stages;
    pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vps; pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms; pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn; pci.layout = st->post_pl; pci.renderPass = st->sc_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &pci, NULL, &st->sc_post_pipe) != VK_SUCCESS) {
        vl_sg_destroy_sc_cache(c->device, st);
        return VL_VK_ERR_PIPELINE;
    }

    for (uint32_t i = 0; i < w->sc_img_count; i++) {
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = st->sc_rp;
        fbci.attachmentCount = 1u;
        fbci.pAttachments = &w->sc_views[i];
        fbci.width = w->sc_w;
        fbci.height = w->sc_h;
        fbci.layers = 1u;
        if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &st->sc_fbs[i]) != VK_SUCCESS) {
            vl_sg_destroy_sc_cache(c->device, st);
            return VL_VK_ERR_INTERNAL;
        }
    }
    st->cached_sc = w->swapchain;
    st->cached_sc_fmt = w->sc_format;
    st->cached_sc_w = w->sc_w;
    st->cached_sc_h = w->sc_h;
    st->cached_sc_count = w->sc_img_count;
    return VL_VK_OK;
}

int32_t vl_vk_scene_init(uint64_t handle,
                         const uint8_t* depth_vs, uint32_t depth_vs_len,
                         const uint8_t* csm_vs, uint32_t csm_vs_len,
                         const uint8_t* mask_fs, uint32_t mask_fs_len,
                         const uint8_t* pbr_vs, uint32_t pbr_vs_len,
                         const uint8_t* pbr_fs, uint32_t pbr_fs_len,
                         const uint8_t* sky_vs, uint32_t sky_vs_len,
                         const uint8_t* sky_fs, uint32_t sky_fs_len,
                         const uint8_t* fs_vs, uint32_t fs_vs_len,
                         const uint8_t* bdown_fs, uint32_t bdown_fs_len,
                         const uint8_t* bup_fs, uint32_t bup_fs_len,
                         const uint8_t* post_fs, uint32_t post_fs_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st) return VL_VK_ERR_INTERNAL;
    if (st->pipelines_ready) return VL_VK_OK;

    vl_cleanup_scene_graph_slot(c);

    VkDescriptorPoolSize sizes[5] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         512u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         128u },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1280u },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,          256u },
        { VK_DESCRIPTOR_TYPE_SAMPLER,                128u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.flags = 0x01u; /* FREE_DESCRIPTOR_SET_BIT */
    dpci.maxSets = 400u;
    dpci.poolSizeCount = 5u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &st->pool) != VK_SUCCESS) {
        return VL_VK_ERR_INTERNAL;
    }
    st->initialized = 1;

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR; sci.minFilter = VK_FILTER_LINEAR;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.maxLod = 1.0f; sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &st->lin_sampler) != VK_SUCCESS) goto fail_init;

    sci.magFilter = VK_FILTER_NEAREST; sci.minFilter = VK_FILTER_NEAREST;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &st->near_sampler) != VK_SUCCESS) goto fail_init;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &st->csm_sampler) != VK_SUCCESS) goto fail_init;

    static const uint8_t px_white[4]  = { 255, 255, 255, 255 };
    static const uint8_t px_normal[4] = { 128, 128, 255, 255 };
    static const uint8_t px_black[4]  = { 0,   0,   0,   255 };
    if (vl_sg_upload_tex_into(c, &st->def_white,  1u, 1u, 1u, 0u, 1u, px_white,  4u) != VL_VK_OK) goto fail_init;
    if (vl_sg_upload_tex_into(c, &st->def_normal, 1u, 1u, 1u, 0u, 1u, px_normal, 4u) != VL_VK_OK) goto fail_init;
    if (vl_sg_upload_tex_into(c, &st->def_black,  1u, 1u, 1u, 0u, 1u, px_black,  4u) != VL_VK_OK) goto fail_init;

    if (vl_sg_create_depth_rp(c->device, &st->prepass_rp) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_depth_rp(c->device, &st->csm_rp) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_hdr_rp(c->device, &st->hdr_rp) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_rp(c, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_CLEAR,
                         VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &st->bloom_rp) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_rp(c, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_LOAD,
                         VK_IMAGE_LAYOUT_SHADER_READ_ONLY, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &st->bloom_load_rp) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_rp(c, VK_FORMAT_R8G8B8A8_UNORM, VK_ATTACHMENT_LOAD_OP_CLEAR,
                         VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_SRC, &st->sdr_rp) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_csm_atlas(c, st) != VL_VK_OK) goto fail_init;

    /* Set 0 layout: FrameUBO(0), InstanceSSBO(1), BoneSSBO(2), CSM(3), PrepassDepth(4) */
    uint32_t vf = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutBinding g0b[5] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1u, vf, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1u, VK_SHADER_STAGE_VERTEX_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1u, VK_SHADER_STAGE_VERTEX_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    VkDescriptorSetLayoutCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dci.bindingCount = 5u; dci.pBindings = g0b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->g0_dsl) != VK_SUCCESS) goto fail_init;

    /* Set 1 layout: Albedo(0), Normal(1), MR(2), Emissive(3) */
    VkDescriptorSetLayoutBinding m1b[4] = {
        { 0u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 4u; dci.pBindings = m1b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->mat_dsl) != VK_SUCCESS) goto fail_init;

    /* Custom WGSL shared Group 0 (View/Globals/Lights/CSM/PrepassDepth) + Group 1 (Mesh) */
    VkDescriptorSetLayoutBinding cg0b[5] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1u, vf, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1u, vf, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1u, vf, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 5u; dci.pBindings = cg0b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->custom_g0_dsl) != VK_SUCCESS) goto fail_init;
    VkDescriptorSetLayoutBinding cg1b[1] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, vf, NULL },
    };
    dci.bindingCount = 1u; dci.pBindings = cg1b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->custom_g1_dsl) != VK_SUCCESS) goto fail_init;

    VkDescriptorSetLayout scene_sets[2] = { st->g0_dsl, st->mat_dsl };
    VkPushConstantRange pcr = { vf, 0u, VL_SG_PUSH_SIZE };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 2u; plci.pSetLayouts = scene_sets;
    plci.pushConstantRangeCount = 1u; plci.pPushConstantRanges = &pcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &st->scene_pl) != VK_SUCCESS) goto fail_init;

    /* Pass 4 layouts */
    VkDescriptorSetLayoutBinding bb[3] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 3u; dci.pBindings = bb;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->bloom_dsl) != VK_SUCCESS) goto fail_init;
    VkDescriptorSetLayoutBinding pb[4] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 4u; dci.pBindings = pb;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->post_dsl) != VK_SUCCESS) goto fail_init;

    VkPipelineLayoutCreateInfo bplci = {0};
    bplci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    bplci.setLayoutCount = 1u; bplci.pSetLayouts = &st->bloom_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &bplci, NULL, &st->bloom_pl) != VK_SUCCESS) goto fail_init;
    bplci.pSetLayouts = &st->post_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &bplci, NULL, &st->post_pl) != VK_SUCCESS) goto fail_init;

    /* Allocate descriptor sets */
    VkDescriptorSetAllocateInfo ai = {0};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = st->pool; ai.descriptorSetCount = 1u; ai.pSetLayouts = &st->g0_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->g0_ds) != VK_SUCCESS) goto fail_init;
    for (uint32_t i = 0; i < VL_SG_MAX_MATERIALS; i++) {
        ai.pSetLayouts = &st->mat_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->mat_ds[i]) != VK_SUCCESS) goto fail_init;
    }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        ai.pSetLayouts = &st->bloom_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->down_ds[i]) != VK_SUCCESS) goto fail_init;
        if (vl_ensure_buffer(c, &st->down_ubo[i], 32u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != VL_VK_OK) goto fail_init;
    }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS - 1u; i++) {
        ai.pSetLayouts = &st->bloom_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->up_ds[i]) != VK_SUCCESS) goto fail_init;
        if (vl_ensure_buffer(c, &st->up_ubo[i], 16u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != VL_VK_OK) goto fail_init;
    }
    ai.pSetLayouts = &st->post_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->post_ds) != VK_SUCCESS) goto fail_init;
    if (vl_ensure_buffer(c, &st->post_ubo, 128u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != VL_VK_OK) goto fail_init;

    for (uint32_t i = 0; i < VL_SG_MAX_CUSTOM_DRAWS; i++) {
        ai.pSetLayouts = &st->custom_g0_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->custom_slots[i].g0_ds) != VK_SUCCESS) goto fail_init;
        ai.pSetLayouts = &st->custom_g1_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->custom_slots[i].g1_ds) != VK_SUCCESS) goto fail_init;
    }

    if (vl_ensure_buffer(c, &st->frame_ubo, VL_SG_FRAME_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != VL_VK_OK) goto fail_init;
    if (vl_ensure_buffer(c, &st->inst_ssbo, 96u * 64u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != VL_VK_OK) goto fail_init;
    if (vl_ensure_buffer(c, &st->bone_ssbo, 64u * 65u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != VL_VK_OK) goto fail_init;

    if (vl_sg_create_scene_pipe(c, st, depth_vs, depth_vs_len, mask_fs, mask_fs_len, 0, 0, VK_CULL_MODE_BACK_BIT, &st->depth_pipe) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_scene_pipe(c, st, depth_vs, depth_vs_len, mask_fs, mask_fs_len, 0, 0, VK_CULL_MODE_NONE,     &st->depth_pipe_2s) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_scene_pipe(c, st, csm_vs,   csm_vs_len,   mask_fs, mask_fs_len, 0, 1, VK_CULL_MODE_NONE,     &st->csm_pipe) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_scene_pipe(c, st, csm_vs,   csm_vs_len,   mask_fs, mask_fs_len, 0, 1, VK_CULL_MODE_NONE,     &st->csm_pipe_2s) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_scene_pipe(c, st, pbr_vs,   pbr_vs_len,   pbr_fs,  pbr_fs_len,  1, 0, VK_CULL_MODE_BACK_BIT, &st->pbr_pipe) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_scene_pipe(c, st, pbr_vs,   pbr_vs_len,   pbr_fs,  pbr_fs_len,  1, 0, VK_CULL_MODE_NONE,     &st->pbr_pipe_2s) != VL_VK_OK) goto fail_init;
    if (vl_sg_create_sky_pipe(c, st, sky_vs, sky_vs_len, sky_fs, sky_fs_len) != VL_VK_OK) goto fail_init;

    if (vl_create_shader_mod(c->device, fs_vs, fs_vs_len, &st->fs_vert_mod) != VL_VK_OK) goto fail_init;
    if (vl_create_shader_mod(c->device, post_fs, post_fs_len, &st->post_frag_mod) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_fs_pipe(c, st->fs_vert_mod, bdown_fs, bdown_fs_len, st->bloom_pl, st->bloom_rp, 0, &st->bloom_down_pipe) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_fs_pipe(c, st->fs_vert_mod, bup_fs,   bup_fs_len,   st->bloom_pl, st->bloom_load_rp, 1, &st->bloom_up_pipe) != VL_VK_OK) goto fail_init;
    if (vl_aaa_create_fs_pipe(c, st->fs_vert_mod, post_fs,  post_fs_len,  st->post_pl,  st->sdr_rp,   0, &st->post_pipe) != VL_VK_OK) goto fail_init;

    if (vl_sg_ensure_targets(c, st, c->width, c->height) != VL_VK_OK) goto fail_init;

    st->pipelines_ready = 1;
    return VL_VK_OK;

fail_init:
    vl_cleanup_scene_graph_slot(c);
    vl_set_err("scene_graph init failed");
    return VL_VK_ERR_INTERNAL;
}

int32_t vl_vk_scene_upload_texture(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt_code,
                                   uint32_t linear_filter, uint32_t repeat_addr,
                                   const uint8_t* pixels, uint32_t pixel_len,
                                   uint32_t* out_tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c || !out_tex_id) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->pipelines_ready) return VL_VK_ERR_INVALID_HANDLE;
    uint32_t slot = 0u;
    for (uint32_t i = 1u; i <= VL_SG_MAX_TEXTURES; i++) {
        if (!st->textures[i].in_use) { slot = i; break; }
    }
    if (slot == 0u) return VL_VK_ERR_CAPACITY;
    int rc = vl_sg_upload_tex_into(c, &st->textures[slot], w, h, fmt_code, linear_filter, repeat_addr, pixels, pixel_len);
    if (rc != VL_VK_OK) return rc;
    *out_tex_id = slot;
    return VL_VK_OK;
}

int32_t vl_vk_scene_destroy_texture(uint64_t handle, uint32_t tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->initialized || tex_id == 0u || tex_id > VL_SG_MAX_TEXTURES) return VL_VK_ERR_INVALID_ARG;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sg_destroy_tex(c->device, &st->textures[tex_id]);
    return VL_VK_OK;
}

#include "vl_vulkan_scene_custom.inc"


static VLSgTex* vl_sg_resolve_tex(VLSceneGraphState* st, uint32_t id, VLSgTex* fallback) {
    if (id > 0u && id <= VL_SG_MAX_TEXTURES && st->textures[id].in_use) {
        return &st->textures[id];
    }
    return fallback;
}

/* Records all 4 passes into `cmd`. If `sc_fb != VK_NULL_HANDLE`, Pass 4 renders directly
 * into the swapchain framebuffer (zero CPU readback); otherwise into `st->sdr.fb`. */
static int vl_sg_execute_frame(VLContext* c, VLSceneGraphState* st,
                               VkCommandBuffer cmd, VkFramebuffer sc_fb, uint32_t out_w, uint32_t out_h,
                               const uint8_t* frame_ubo, uint32_t frame_ubo_len,
                               const uint8_t* post_ubo, uint32_t post_ubo_len,
                               const float* bloom_params4, /* thresh, soft, enable_bloom, enable_sky */
                               const uint32_t* pass_flags, /* enable_prepass, enable_csm */
                               const VLSgMatDesc* mats, uint32_t mat_count,
                               const VLSgMeshSpan* meshes, uint32_t mesh_count,
                               const uint8_t* verts, uint32_t verts_len,
                               const uint32_t* indices, uint32_t index_count,
                               const uint8_t* instances, uint32_t instances_len,
                               const uint8_t* bones, uint32_t bones_len,
                               const VLSgDrawCmd* draws, uint32_t draw_count,
                               const uint32_t* custom_pipe_ids,
                               const uint8_t* custom_vbuf, uint32_t custom_vbuf_len,
                               const uint32_t* custom_ibuf, uint32_t custom_ibuf_len,
                               const uint32_t* custom_meta, /* 6 u32s per custom draw: voff, vlen, ioff, icount, view_len, mat_len */
                               const uint8_t* custom_ubos, uint32_t custom_ubos_len,
                               uint32_t custom_count,
                               VLSgStats* out_stats) {
    if (!frame_ubo || !post_ubo || !bloom_params4 || !pass_flags ||
        frame_ubo_len < VL_SG_FRAME_UBO_SIZE || post_ubo_len < 128u || mat_count > VL_SG_MAX_MATERIALS) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((mat_count > 0u && !mats) || (mesh_count > 0u && !meshes) || (draw_count > 0u && !draws)) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (custom_count > VL_SG_MAX_CUSTOM_DRAWS) return VL_VK_ERR_CAPACITY;
    if (custom_count > 0u && (!custom_pipe_ids || !custom_meta)) return VL_VK_ERR_INVALID_ARG;
    uint64_t uploaded_vbytes = (verts && verts_len > 0u) ? (uint64_t)verts_len : 0u;
    uint64_t uploaded_icount = (indices && index_count > 0u) ? (uint64_t)index_count : 0u;
    if ((uint64_t)index_count > (UINT32_MAX / 4u)) return VL_VK_ERR_INVALID_ARG;

    int rc = vl_sg_ensure_targets(c, st, out_w, out_h);
    if (rc != VL_VK_OK) return rc;

    /* Upload frame/instance/bone/geometry buffers BEFORE recording commands. */
    memcpy(st->frame_ubo.mapped, frame_ubo, VL_SG_FRAME_UBO_SIZE);

    uint32_t inst_bytes = instances_len > 96u ? instances_len : 96u;
    rc = vl_ensure_buffer(c, &st->inst_ssbo, inst_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    if (instances && instances_len > 0u) memcpy(st->inst_ssbo.mapped, instances, instances_len);
    else memset(st->inst_ssbo.mapped, 0, 96u);

    uint32_t bone_bytes = bones_len > 64u ? bones_len : 64u;
    rc = vl_ensure_buffer(c, &st->bone_ssbo, bone_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    if (bones && bones_len > 0u) memcpy(st->bone_ssbo.mapped, bones, bones_len);
    else memset(st->bone_ssbo.mapped, 0, 64u);

    if (verts && verts_len > 0u) {
        rc = vl_ensure_buffer(c, &st->vbuf, verts_len, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(st->vbuf.mapped, verts, verts_len);
    }
    if (indices && index_count > 0u) {
        uint32_t ib_bytes = index_count * 4u;
        rc = vl_ensure_buffer(c, &st->ibuf, ib_bytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(st->ibuf.mapped, indices, ib_bytes);
    }

    /* Update Set 0 descriptor set (FrameUBO, InstanceSSBO, BoneSSBO, CSM array, PrepassDepth). */
    VkDescriptorBufferInfo fbi = { st->frame_ubo.buf, 0, VL_SG_FRAME_UBO_SIZE };
    VkDescriptorBufferInfo ibi = { st->inst_ssbo.buf, 0, inst_bytes };
    VkDescriptorBufferInfo bbi = { st->bone_ssbo.buf, 0, bone_bytes };
    VkDescriptorImageInfo csm_ii = { st->csm_sampler, st->csm_array_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo pre_ii = { st->near_sampler, st->prepass_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkWriteDescriptorSet gw[5];
    memset(gw, 0, sizeof(gw));
    gw[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; gw[0].dstSet = st->g0_ds; gw[0].dstBinding = 0u;
    gw[0].descriptorCount = 1u; gw[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; gw[0].pBufferInfo = &fbi;
    gw[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; gw[1].dstSet = st->g0_ds; gw[1].dstBinding = 1u;
    gw[1].descriptorCount = 1u; gw[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; gw[1].pBufferInfo = &ibi;
    gw[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; gw[2].dstSet = st->g0_ds; gw[2].dstBinding = 2u;
    gw[2].descriptorCount = 1u; gw[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; gw[2].pBufferInfo = &bbi;
    gw[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; gw[3].dstSet = st->g0_ds; gw[3].dstBinding = 3u;
    gw[3].descriptorCount = 1u; gw[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; gw[3].pImageInfo = &csm_ii;
    gw[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; gw[4].dstSet = st->g0_ds; gw[4].dstBinding = 4u;
    gw[4].descriptorCount = 1u; gw[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; gw[4].pImageInfo = &pre_ii;
    g_vk.vkUpdateDescriptorSets(c->device, 5u, gw, 0u, NULL);

    /* Update Set 1 descriptor set for every active material (independent 4-texture PBR). */
    for (uint32_t m = 0; m < mat_count; m++) {
        VLSgTex* ta = vl_sg_resolve_tex(st, mats[m].albedo_tex,   &st->def_white);
        VLSgTex* tn = vl_sg_resolve_tex(st, mats[m].normal_tex,   &st->def_normal);
        VLSgTex* tm = vl_sg_resolve_tex(st, mats[m].mr_tex,       &st->def_white);
        VLSgTex* te = vl_sg_resolve_tex(st, mats[m].emissive_tex, &st->def_white);
        VkDescriptorImageInfo mii[4] = {
            { ta->sampler, ta->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY },
            { tn->sampler, tn->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY },
            { tm->sampler, tm->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY },
            { te->sampler, te->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY },
        };
        VkWriteDescriptorSet mw[4];
        memset(mw, 0, sizeof(mw));
        for (uint32_t k = 0; k < 4u; k++) {
            mw[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            mw[k].dstSet = st->mat_ds[m];
            mw[k].dstBinding = k;
            mw[k].descriptorCount = 1u;
            mw[k].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            mw[k].pImageInfo = &mii[k];
        }
        g_vk.vkUpdateDescriptorSets(c->device, 4u, mw, 0u, NULL);
    }

    /* Update Pass 4 bloom & post UBOs. */
    float thresh = bloom_params4[0];
    float soft   = bloom_params4[1];
    int en_bloom = bloom_params4[2] > 0.5f;
    int en_sky   = bloom_params4[3] > 0.5f;
    int en_pre   = pass_flags[0] != 0u;
    int en_csm   = pass_flags[1] != 0u;

    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        uint32_t sw = (i == 0u) ? st->w : st->bloom[i - 1u].w;
        uint32_t sh = (i == 0u) ? st->h : st->bloom[i - 1u].h;
        float du[8] = { 1.0f / (float)sw, 1.0f / (float)sh, thresh, soft, (i == 0u) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
        memcpy(st->down_ubo[i].mapped, du, sizeof(du));
    }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS - 1u; i++) {
        uint32_t smip = (VL_SG_BLOOM_MIPS - 1u) - i;
        float uu[4] = { 1.0f / (float)st->bloom[smip].w, 1.0f / (float)st->bloom[smip].h, 1.0f, 0.85f };
        memcpy(st->up_ubo[i].mapped, uu, sizeof(uu));
    }
    uint8_t post_copy[128];
    memcpy(post_copy, post_ubo, 128u);
    float inv_w = 1.0f / (float)st->w;
    float inv_h = 1.0f / (float)st->h;
    if (!en_bloom) {
        float zero = 0.0f;
        memcpy(post_copy + 4u, &zero, 4u);
    }
    memcpy(post_copy + 120u, &inv_w, 4u);
    memcpy(post_copy + 124u, &inv_h, 4u);
    memcpy(st->post_ubo.mapped, post_copy, 128u);

    /* Upload custom WGSL draw slots BEFORE command recording. */
    uint64_t ubo_cursor = 0u;
    for (uint32_t ci = 0; ci < custom_count; ci++) {
        uint32_t pid = custom_pipe_ids[ci];
        if (pid == 0u || pid > VL_SG_MAX_CUSTOM_PIPES || !st->custom_pipes[pid].in_use) continue;
        VLSgCustomSlot* sl = &st->custom_slots[ci];
        const uint32_t* m = &custom_meta[ci * 6u];
        uint64_t voff = m[0], vlen = m[1], ioff = m[2], icnt = m[3];
        uint64_t u_vlen = m[4], u_mlen = m[5];
        if (vlen > 0u) {
            if (!custom_vbuf || voff > (uint64_t)custom_vbuf_len || vlen > (uint64_t)custom_vbuf_len - voff) {
                return VL_VK_ERR_INVALID_ARG;
            }
            rc = vl_ensure_buffer(c, &sl->vbuf, (uint32_t)vlen, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
            if (rc != VL_VK_OK) return rc;
            memcpy(sl->vbuf.mapped, custom_vbuf + voff, (size_t)vlen);
        }
        if (icnt > 0u) {
            if (!custom_ibuf || ioff > (uint64_t)custom_ibuf_len || icnt > (uint64_t)custom_ibuf_len - ioff || icnt > (UINT32_MAX / 4u)) {
                return VL_VK_ERR_INVALID_ARG;
            }
            rc = vl_ensure_buffer(c, &sl->ibuf, (uint32_t)(icnt * 4u), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
            if (rc != VL_VK_OK) return rc;
            memcpy(sl->ibuf.mapped, custom_ibuf + ioff, (size_t)(icnt * 4u));
        }
        int use_custom_view = (u_vlen > 0u && custom_ubos &&
                               ubo_cursor <= (uint64_t)custom_ubos_len &&
                               u_vlen <= (uint64_t)custom_ubos_len - ubo_cursor);
        uint32_t view_sz = use_custom_view ? (uint32_t)u_vlen : VL_SG_FRAME_UBO_SIZE;
        rc = vl_ensure_buffer(c, &sl->view_ubo, view_sz, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        if (use_custom_view) {
            memcpy(sl->view_ubo.mapped, custom_ubos + ubo_cursor, (size_t)u_vlen);
            ubo_cursor += u_vlen;
        } else {
            memcpy(sl->view_ubo.mapped, frame_ubo, VL_SG_FRAME_UBO_SIZE);
        }
        rc = vl_ensure_buffer(c, &sl->globals_ubo, 64u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memset(sl->globals_ubo.mapped, 0, 64u);
        rc = vl_ensure_buffer(c, &sl->lights_ubo, 64u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memset(sl->lights_ubo.mapped, 0, 64u);
        int use_custom_mesh = (u_mlen > 0u && custom_ubos &&
                               ubo_cursor <= (uint64_t)custom_ubos_len &&
                               u_mlen <= (uint64_t)custom_ubos_len - ubo_cursor);
        uint32_t mesh_sz = use_custom_mesh ? (uint32_t)u_mlen : 64u;
        rc = vl_ensure_buffer(c, &sl->mesh_ubo, mesh_sz, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        if (use_custom_mesh) {
            memcpy(sl->mesh_ubo.mapped, custom_ubos + ubo_cursor, (size_t)u_mlen);
            ubo_cursor += u_mlen;
        } else {
            float idm[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
            memcpy(sl->mesh_ubo.mapped, idm, 64u);
        }
        VkDescriptorBufferInfo cb0 = { sl->view_ubo.buf, 0, view_sz };
        VkDescriptorBufferInfo cb1 = { sl->globals_ubo.buf, 0, 64u };
        VkDescriptorBufferInfo cb2 = { sl->lights_ubo.buf, 0, 64u };
        VkDescriptorBufferInfo cm0 = { sl->mesh_ubo.buf, 0, mesh_sz };
        VkWriteDescriptorSet cw[6];
        memset(cw, 0, sizeof(cw));
        cw[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[0].dstSet = sl->g0_ds; cw[0].dstBinding = 0u;
        cw[0].descriptorCount = 1u; cw[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; cw[0].pBufferInfo = &cb0;
        cw[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[1].dstSet = sl->g0_ds; cw[1].dstBinding = 1u;
        cw[1].descriptorCount = 1u; cw[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; cw[1].pBufferInfo = &cb1;
        cw[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[2].dstSet = sl->g0_ds; cw[2].dstBinding = 2u;
        cw[2].descriptorCount = 1u; cw[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; cw[2].pBufferInfo = &cb2;
        cw[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[3].dstSet = sl->g0_ds; cw[3].dstBinding = 3u;
        cw[3].descriptorCount = 1u; cw[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; cw[3].pImageInfo = &csm_ii;
        cw[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[4].dstSet = sl->g0_ds; cw[4].dstBinding = 4u;
        cw[4].descriptorCount = 1u; cw[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; cw[4].pImageInfo = &pre_ii;
        cw[5].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; cw[5].dstSet = sl->g1_ds; cw[5].dstBinding = 0u;
        cw[5].descriptorCount = 1u; cw[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; cw[5].pBufferInfo = &cm0;
        g_vk.vkUpdateDescriptorSets(c->device, 6u, cw, 0u, NULL);
    }

    VLSgStats stats;
    memset(&stats, 0, sizeof(stats));
    uint64_t t0 = vl_now_us();

    VkClearValue dclear;
    memset(&dclear, 0, sizeof(dclear));
    dclear.depthStencil.depth = 1.0f;

    /* ---- PASS 1: D32_SFLOAT Depth Prepass (always transitions prepass_img -> SHADER_READ_ONLY) ---- */
    {
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = st->prepass_rp;
        rpbi.framebuffer = st->prepass_fb;
        rpbi.renderArea.extent.width = st->w;
        rpbi.renderArea.extent.height = st->h;
        rpbi.clearValueCount = 1u; rpbi.pClearValues = &dclear;
        g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
            if (en_pre && st->vbuf.buf && st->ibuf.buf) {
            VkViewport vp = { 0.0f, 0.0f, (float)st->w, (float)st->h, 0.0f, 1.0f };
            VkRect2D sc = { {0, 0}, { st->w, st->h } };
            g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
            g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
            g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 0u, 1u, &st->g0_ds, 0u, NULL);
            g_vk.vkCmdBindIndexBuffer(cmd, st->ibuf.buf, 0, VK_INDEX_TYPE_UINT32);
            for (uint32_t d = 0; d < draw_count; d++) {
                const VLSgDrawCmd* dc = &draws[d];
                if (!dc->visible || dc->instance_count == 0u || dc->mesh_idx >= mesh_count || dc->material_idx >= mat_count) continue;
                const VLSgMatDesc* mat = &mats[dc->material_idx];
                const VLSgMeshSpan* ms = &meshes[dc->mesh_idx];
                if (ms->index_count == 0u || (uint64_t)ms->vert_byte_offset >= uploaded_vbytes ||
                    (uint64_t)ms->index_offset > uploaded_icount ||
                    (uint64_t)ms->index_count > uploaded_icount - (uint64_t)ms->index_offset) continue;
                g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mat->double_sided ? st->depth_pipe_2s : st->depth_pipe);
                g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 1u, 1u, &st->mat_ds[dc->material_idx], 0u, NULL);
                VkDeviceSize voff = ms->vert_byte_offset;
                g_vk.vkCmdBindVertexBuffers(cmd, 0u, 1u, &st->vbuf.buf, &voff);
                VLSgPush pc = {
                    dc->instance_offset, dc->bone_offset, dc->skin_enabled, 0u,
                    mat->alpha_cutoff, mat->flags, mat->metallic, mat->roughness,
                    mat->emissive_r, mat->emissive_g, mat->emissive_b, mat->uv_scale,
                    mat->base_r, mat->base_g, mat->base_b, mat->base_a,
                };
                g_vk.vkCmdPushConstants(cmd, st->scene_pl, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, sizeof(pc), &pc);
                g_vk.vkCmdDrawIndexed(cmd, ms->index_count, dc->instance_count, ms->index_offset, 0, 0u);
                stats.depth_prepass_draws++;
            }
        }
        g_vk.vkCmdEndRenderPass(cmd);
    }

    /* ---- PASS 2: 4-Cascade 2048x2048 CSM Shadow Atlas (always transitions layers -> SHADER_READ_ONLY) ---- */
    {
        VkViewport cvp = { 0.0f, 0.0f, (float)VL_SG_CSM_RES, (float)VL_SG_CSM_RES, 0.0f, 1.0f };
        VkRect2D csc = { {0, 0}, { VL_SG_CSM_RES, VL_SG_CSM_RES } };
        for (uint32_t cas = 0; cas < VL_SG_CSM_LAYERS; cas++) {
            VkRenderPassBeginInfo rpbi = {0};
            rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpbi.renderPass = st->csm_rp;
            rpbi.framebuffer = st->csm_fb[cas];
            rpbi.renderArea.extent.width = VL_SG_CSM_RES;
            rpbi.renderArea.extent.height = VL_SG_CSM_RES;
            rpbi.clearValueCount = 1u; rpbi.pClearValues = &dclear;
            g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
            if (en_csm && st->vbuf.buf && st->ibuf.buf) {
                g_vk.vkCmdSetViewport(cmd, 0u, 1u, &cvp);
                g_vk.vkCmdSetScissor(cmd, 0u, 1u, &csc);
                g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->csm_pipe);
                g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 0u, 1u, &st->g0_ds, 0u, NULL);
                g_vk.vkCmdBindIndexBuffer(cmd, st->ibuf.buf, 0, VK_INDEX_TYPE_UINT32);
                for (uint32_t d = 0; d < draw_count; d++) {
                    const VLSgDrawCmd* dc = &draws[d];
                    if (!dc->visible || !dc->casts_shadows || dc->instance_count == 0u || dc->mesh_idx >= mesh_count || dc->material_idx >= mat_count) continue;
                    const VLSgMatDesc* mat = &mats[dc->material_idx];
                    const VLSgMeshSpan* ms = &meshes[dc->mesh_idx];
                    if (ms->index_count == 0u || (uint64_t)ms->vert_byte_offset >= uploaded_vbytes ||
                        (uint64_t)ms->index_offset > uploaded_icount ||
                        (uint64_t)ms->index_count > uploaded_icount - (uint64_t)ms->index_offset) continue;
                    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 1u, 1u, &st->mat_ds[dc->material_idx], 0u, NULL);
                    VkDeviceSize voff = ms->vert_byte_offset;
                    g_vk.vkCmdBindVertexBuffers(cmd, 0u, 1u, &st->vbuf.buf, &voff);
                    VLSgPush pc = {
                        dc->instance_offset, dc->bone_offset, dc->skin_enabled, cas,
                        mat->alpha_cutoff, mat->flags, mat->metallic, mat->roughness,
                        mat->emissive_r, mat->emissive_g, mat->emissive_b, mat->uv_scale,
                        mat->base_r, mat->base_g, mat->base_b, mat->base_a,
                    };
                    g_vk.vkCmdPushConstants(cmd, st->scene_pl, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, sizeof(pc), &pc);
                    g_vk.vkCmdDrawIndexed(cmd, ms->index_count, dc->instance_count, ms->index_offset, 0, 0u);
                    stats.csm_draws++;
                }
            }
            g_vk.vkCmdEndRenderPass(cmd);
        }
    }

    /* ---- PASS 3: Main HDR16F Scene Pass (PBR + Instancing + Skinning + Sky + Custom WGSL) ---- */
    {
        VkClearValue hclears[2];
        memset(hclears, 0, sizeof(hclears));
        hclears[0].color.float32[0] = 0.04f;
        hclears[0].color.float32[1] = 0.06f;
        hclears[0].color.float32[2] = 0.10f;
        hclears[0].color.float32[3] = 1.0f;
        hclears[1].depthStencil.depth = 1.0f;
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = st->hdr_rp;
        rpbi.framebuffer = st->hdr_fb;
        rpbi.renderArea.extent.width = st->w;
        rpbi.renderArea.extent.height = st->h;
        rpbi.clearValueCount = 2u; rpbi.pClearValues = hclears;
        g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
        VkViewport vp = { 0.0f, 0.0f, (float)st->w, (float)st->h, 0.0f, 1.0f };
        VkRect2D sc = { {0, 0}, { st->w, st->h } };
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 0u, 1u, &st->g0_ds, 0u, NULL);
        if (st->vbuf.buf && st->ibuf.buf) {
        g_vk.vkCmdBindIndexBuffer(cmd, st->ibuf.buf, 0, VK_INDEX_TYPE_UINT32);
        for (uint32_t d = 0; d < draw_count; d++) {
            const VLSgDrawCmd* dc = &draws[d];
            if (!dc->visible || dc->instance_count == 0u || dc->mesh_idx >= mesh_count || dc->material_idx >= mat_count) continue;
            const VLSgMatDesc* mat = &mats[dc->material_idx];
            const VLSgMeshSpan* ms = &meshes[dc->mesh_idx];
            if (ms->index_count == 0u || (uint64_t)ms->vert_byte_offset >= uploaded_vbytes ||
                (uint64_t)ms->index_offset > uploaded_icount ||
                (uint64_t)ms->index_count > uploaded_icount - (uint64_t)ms->index_offset) continue;
            g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mat->double_sided ? st->pbr_pipe_2s : st->pbr_pipe);
            g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->scene_pl, 1u, 1u, &st->mat_ds[dc->material_idx], 0u, NULL);
            VkDeviceSize voff = ms->vert_byte_offset;
            g_vk.vkCmdBindVertexBuffers(cmd, 0u, 1u, &st->vbuf.buf, &voff);
            VLSgPush pc = {
                dc->instance_offset, dc->bone_offset, dc->skin_enabled, 0u,
                mat->alpha_cutoff, mat->flags, mat->metallic, mat->roughness,
                mat->emissive_r, mat->emissive_g, mat->emissive_b, mat->uv_scale,
                mat->base_r, mat->base_g, mat->base_b, mat->base_a,
            };
            g_vk.vkCmdPushConstants(cmd, st->scene_pl, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, sizeof(pc), &pc);
            g_vk.vkCmdDrawIndexed(cmd, ms->index_count, dc->instance_count, ms->index_offset, 0, 0u);
            stats.main_draws++;
            stats.total_instances += dc->instance_count;
            if (dc->skin_enabled) stats.skinned_draws++;
        }
        }

        if (en_sky) {
            g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->sky_pipe);
            g_vk.vkCmdDraw(cmd, 3u, 1u, 0u, 0u);
        }

        /* Shared-pass custom WGSL material draws inside the SAME HDR16F + Depth32F pass! */
        for (uint32_t ci = 0; ci < custom_count; ci++) {
            uint32_t pid = custom_pipe_ids[ci];
            if (pid == 0u || pid > VL_SG_MAX_CUSTOM_PIPES || !st->custom_pipes[pid].in_use) continue;
            VLSgCustomPipe* p = &st->custom_pipes[pid];
            VLSgCustomSlot* sl = &st->custom_slots[ci];
            uint32_t icnt = custom_meta[ci * 6u + 3u];
            if (icnt == 0u || !sl->vbuf.buf || !sl->ibuf.buf) continue;
            VkDescriptorSet sets[2] = { sl->g0_ds, sl->g1_ds };
            g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p->pipe);
            g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p->layout, 0u, 2u, sets, 0u, NULL);
            VkDeviceSize zero = 0;
            g_vk.vkCmdBindVertexBuffers(cmd, 0u, 1u, &sl->vbuf.buf, &zero);
            g_vk.vkCmdBindIndexBuffer(cmd, sl->ibuf.buf, 0, VK_INDEX_TYPE_UINT32);
            g_vk.vkCmdDrawIndexed(cmd, icnt, 1u, 0u, 0, 0u);
            stats.custom_draws++;
        }
        g_vk.vkCmdEndRenderPass(cmd);
    }

    /* ---- PASS 4: 4-Mip Karis Bloom + ColorGrading + AgX/ACES/Reinhard + FXAA ---- */
    VkClearValue zclear;
    memset(&zclear, 0, sizeof(zclear));
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS; i++) {
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = st->bloom_rp;
        rpbi.framebuffer = st->bloom[i].fb;
        rpbi.renderArea.extent.width = st->bloom[i].w;
        rpbi.renderArea.extent.height = st->bloom[i].h;
        rpbi.clearValueCount = 1u; rpbi.pClearValues = &zclear;
        g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
        VkViewport vp = { 0.0f, 0.0f, (float)st->bloom[i].w, (float)st->bloom[i].h, 0.0f, 1.0f };
        VkRect2D sc = { {0, 0}, { st->bloom[i].w, st->bloom[i].h } };
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->bloom_down_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->bloom_pl, 0u, 1u, &st->down_ds[i], 0u, NULL);
        g_vk.vkCmdDraw(cmd, 3u, 1u, 0u, 0u);
        g_vk.vkCmdEndRenderPass(cmd);
        stats.bloom_passes++;
    }
    for (uint32_t i = 0; i < VL_SG_BLOOM_MIPS - 1u; i++) {
        uint32_t dmip = (VL_SG_BLOOM_MIPS - 2u) - i;
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = st->bloom_load_rp;
        rpbi.framebuffer = st->bloom[dmip].fb;
        rpbi.renderArea.extent.width = st->bloom[dmip].w;
        rpbi.renderArea.extent.height = st->bloom[dmip].h;
        rpbi.clearValueCount = 0u; rpbi.pClearValues = NULL;
        g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
        VkViewport vp = { 0.0f, 0.0f, (float)st->bloom[dmip].w, (float)st->bloom[dmip].h, 0.0f, 1.0f };
        VkRect2D sc = { {0, 0}, { st->bloom[dmip].w, st->bloom[dmip].h } };
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->bloom_up_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->bloom_pl, 0u, 1u, &st->up_ds[i], 0u, NULL);
        g_vk.vkCmdDraw(cmd, 3u, 1u, 0u, 0u);
        g_vk.vkCmdEndRenderPass(cmd);
        stats.bloom_passes++;
    }

    {
        VkRenderPassBeginInfo rpbi = {0};
        rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpbi.renderPass = sc_fb ? st->sc_rp : st->sdr_rp;
        rpbi.framebuffer = sc_fb ? sc_fb : st->sdr.fb;
        rpbi.renderArea.extent.width = st->w;
        rpbi.renderArea.extent.height = st->h;
        rpbi.clearValueCount = 1u; rpbi.pClearValues = &zclear;
        g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);
        VkViewport vp = { 0.0f, 0.0f, (float)st->w, (float)st->h, 0.0f, 1.0f };
        VkRect2D sc = { {0, 0}, { st->w, st->h } };
        g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
        g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, sc_fb ? st->sc_post_pipe : st->post_pipe);
        g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, st->post_pl, 0u, 1u, &st->post_ds, 0u, NULL);
        g_vk.vkCmdDraw(cmd, 3u, 1u, 0u, 0u);
        g_vk.vkCmdEndRenderPass(cmd);
    }

    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

int32_t vl_vk_scene_render_offscreen(uint64_t handle,
                                     const uint8_t* frame_ubo, uint32_t frame_ubo_len,
                                     const uint8_t* post_ubo, uint32_t post_ubo_len,
                                     const float* bloom_params4,
                                     const uint32_t* pass_flags,
                                     const VLSgMatDesc* mats, uint32_t mat_count,
                                     const VLSgMeshSpan* meshes, uint32_t mesh_count,
                                     const uint8_t* verts, uint32_t verts_len,
                                     const uint32_t* indices, uint32_t index_count,
                                     const uint8_t* instances, uint32_t instances_len,
                                     const uint8_t* bones, uint32_t bones_len,
                                     const VLSgDrawCmd* draws, uint32_t draw_count,
                                     const uint32_t* custom_pipe_ids,
                                     const uint8_t* custom_vbuf, uint32_t custom_vbuf_len,
                                     const uint32_t* custom_ibuf, uint32_t custom_ibuf_len,
                                     const uint32_t* custom_meta,
                                     const uint8_t* custom_ubos, uint32_t custom_ubos_len,
                                     uint32_t custom_count,
                                     uint8_t* out_rgba, uint32_t out_rgba_len,
                                     VLSgStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c || !out_rgba) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->pipelines_ready) return VL_VK_ERR_INVALID_HANDLE;
    uint32_t need = c->width * c->height * 4u;
    if (out_rgba_len < need) return VL_VK_ERR_INVALID_ARG;

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);

    uint64_t t0 = vl_now_us();
    VLSgStats stats;
    memset(&stats, 0, sizeof(stats));
    int rc = vl_sg_execute_frame(c, st, c->cmd_buf, VK_NULL_HANDLE, c->width, c->height,
                                 frame_ubo, frame_ubo_len, post_ubo, post_ubo_len,
                                 bloom_params4, pass_flags,
                                 mats, mat_count, meshes, mesh_count,
                                 verts, verts_len, indices, index_count,
                                 instances, instances_len, bones, bones_len,
                                 draws, draw_count,
                                 custom_pipe_ids, custom_vbuf, custom_vbuf_len,
                                 custom_ibuf, custom_ibuf_len, custom_meta,
                                 custom_ubos, custom_ubos_len, custom_count,
                                 &stats);
    if (rc != VL_VK_OK) {
        g_vk.vkEndCommandBuffer(c->cmd_buf);
        return rc;
    }

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = 1u;
    bic.imageExtent.width = st->w;
    bic.imageExtent.height = st->h;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, st->sdr.img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1u, &bic);

    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1u, &hbar, 0u, NULL, 0u, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, need);
    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

int32_t vl_vk_scene_present_to_window(uint64_t ctx_handle, uint64_t win_handle,
                                      const uint8_t* frame_ubo, uint32_t frame_ubo_len,
                                      const uint8_t* post_ubo, uint32_t post_ubo_len,
                                      const float* bloom_params4,
                                      const uint32_t* pass_flags,
                                      const VLSgMatDesc* mats, uint32_t mat_count,
                                      const VLSgMeshSpan* meshes, uint32_t mesh_count,
                                      const uint8_t* verts, uint32_t verts_len,
                                      const uint32_t* indices, uint32_t index_count,
                                      const uint8_t* instances, uint32_t instances_len,
                                      const uint8_t* bones, uint32_t bones_len,
                                      const VLSgDrawCmd* draws, uint32_t draw_count,
                                      const uint32_t* custom_pipe_ids,
                                      const uint8_t* custom_vbuf, uint32_t custom_vbuf_len,
                                      const uint32_t* custom_ibuf, uint32_t custom_ibuf_len,
                                      const uint32_t* custom_meta,
                                      const uint8_t* custom_ubos, uint32_t custom_ubos_len,
                                      uint32_t custom_count,
                                      VLSgStats* out_stats) {
    VLContext* c = vl_get_ctx(ctx_handle);
    VLWindow* w = vl_get_win(win_handle);
    if (!c || !w) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->pipelines_ready) return VL_VK_ERR_INVALID_HANDLE;
    if (!w->swapchain) return VL_VK_ERR_SWAPCHAIN;

    g_vk.vkWaitForFences(c->device, 1u, &w->sc_fence, VK_TRUE, 5000000000ULL);
    uint32_t img_idx = 0u;
    VkResult ar = w->vkAcquireNextImageKHR(c->device, w->swapchain, 5000000000ULL,
                                           w->sem_acquire, VK_NULL_HANDLE, &img_idx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) {
        int rrc = vl_create_swapchain_resources(c, w);
        if (rrc != VL_VK_OK) return rrc;
        return VL_VK_ERR_OUT_OF_DATE;
    } else if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) {
        return VL_VK_ERR_SWAPCHAIN;
    }

    int rc = vl_sg_ensure_sc_resources(c, st, w);
    if (rc != VL_VK_OK) return rc;

    g_vk.vkResetCommandBuffer(w->sc_cmd, 0);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(w->sc_cmd, &bi);

    uint64_t t0 = vl_now_us();
    VLSgStats stats;
    memset(&stats, 0, sizeof(stats));
    rc = vl_sg_execute_frame(c, st, w->sc_cmd, st->sc_fbs[img_idx], w->sc_w, w->sc_h,
                             frame_ubo, frame_ubo_len, post_ubo, post_ubo_len,
                             bloom_params4, pass_flags,
                             mats, mat_count, meshes, mesh_count,
                             verts, verts_len, indices, index_count,
                             instances, instances_len, bones, bones_len,
                             draws, draw_count,
                             custom_pipe_ids, custom_vbuf, custom_vbuf_len,
                             custom_ibuf, custom_ibuf_len, custom_meta,
                             custom_ubos, custom_ubos_len, custom_count,
                             &stats);
    if (g_vk.vkEndCommandBuffer(w->sc_cmd) != VK_SUCCESS || rc != VL_VK_OK) {
        return rc != VL_VK_OK ? rc : VL_VK_ERR_INTERNAL;
    }

    g_vk.vkResetFences(c->device, 1u, &w->sc_fence);
    VkFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = 1u; si.pWaitSemaphores = &w->sem_acquire;
    si.pWaitDstStageMask = &wait_stage;
    si.commandBufferCount = 1u; si.pCommandBuffers = &w->sc_cmd;
    si.signalSemaphoreCount = 1u; si.pSignalSemaphores = &w->sem_present;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, w->sc_fence) != VK_SUCCESS) {
        return VL_VK_ERR_INTERNAL;
    }

    VkPresentInfoKHR pi = {0};
    pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    pi.waitSemaphoreCount = 1u; pi.pWaitSemaphores = &w->sem_present;
    pi.swapchainCount = 1u; pi.pSwapchains = &w->swapchain;
    pi.pImageIndices = &img_idx;
    VkResult pr = w->vkQueuePresentKHR(c->queue, &pi);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
        int rrc = vl_create_swapchain_resources(c, w);
        if (rrc != VL_VK_OK) return rrc;
    } else if (pr != VK_SUCCESS) {
        return VL_VK_ERR_SWAPCHAIN;
    }

    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}
