/*
 * vl_vulkan_p34.inc - Phase 2/3/4 Vulkan extensions included by vl_vulkan.c.
 *
 * Implements:
 *   - HDR16F (R16G16B16A16_SFLOAT w/ RGBA8 fallback) + Bloom extract/blur +
 *     FXAA + ACES/AgX tonemap + Vignette + SDF/R8 glyph atlas UI pass
 *   - Hardware instanced 3D rendering (GpuInstanceData 80B, STEP_INSTANCE)
 *   - Skeletal skinning (GpuSkinVertex3d 80B + GpuBonePalette SSBO 0:1)
 *   - Compute particles (GpuParticle 64B SSBO, 16B push constant)
 *   - Compute frustum culling (GpuCullUniforms 112B, GpuCullSphere 16B, u32[])
 */

static uint32_t vl_pick_hdr_format(VkPhysicalDevice pd) {
    VkFormatProperties fp = {0};
    g_vk.vkGetPhysicalDeviceFormatProperties(pd, VK_FORMAT_R16G16B16A16_SFLOAT, &fp);
    /* COLOR_ATTACHMENT (0x80) | SAMPLED_IMAGE (0x01) | SAMPLED_IMAGE_FILTER_LINEAR (0x1000) */
    if ((fp.optimalTilingFeatures & 0x1081u) == 0x1081u) {
        return VK_FORMAT_R16G16B16A16_SFLOAT;
    }
    return VK_FORMAT_R8G8B8A8_UNORM;
}

static void vl_destroy_p3_targets(VLContext* c) {
    if (c->comp_fb)        { g_vk.vkDestroyFramebuffer(c->device, c->comp_fb, NULL); c->comp_fb = VK_NULL_HANDLE; }
    if (c->bloom_b_fb)     { g_vk.vkDestroyFramebuffer(c->device, c->bloom_b_fb, NULL); c->bloom_b_fb = VK_NULL_HANDLE; }
    if (c->bloom_a_fb)     { g_vk.vkDestroyFramebuffer(c->device, c->bloom_a_fb, NULL); c->bloom_a_fb = VK_NULL_HANDLE; }
    if (c->hdr_fb)         { g_vk.vkDestroyFramebuffer(c->device, c->hdr_fb, NULL); c->hdr_fb = VK_NULL_HANDLE; }
    if (c->bloom_b_view)   { g_vk.vkDestroyImageView(c->device, c->bloom_b_view, NULL); c->bloom_b_view = VK_NULL_HANDLE; }
    if (c->bloom_b_img)    { g_vk.vkDestroyImage(c->device, c->bloom_b_img, NULL); c->bloom_b_img = VK_NULL_HANDLE; }
    if (c->bloom_b_mem)    { g_vk.vkFreeMemory(c->device, c->bloom_b_mem, NULL); c->bloom_b_mem = VK_NULL_HANDLE; }
    if (c->bloom_a_view)   { g_vk.vkDestroyImageView(c->device, c->bloom_a_view, NULL); c->bloom_a_view = VK_NULL_HANDLE; }
    if (c->bloom_a_img)    { g_vk.vkDestroyImage(c->device, c->bloom_a_img, NULL); c->bloom_a_img = VK_NULL_HANDLE; }
    if (c->bloom_a_mem)    { g_vk.vkFreeMemory(c->device, c->bloom_a_mem, NULL); c->bloom_a_mem = VK_NULL_HANDLE; }
    if (c->hdr_depth_view) { g_vk.vkDestroyImageView(c->device, c->hdr_depth_view, NULL); c->hdr_depth_view = VK_NULL_HANDLE; }
    if (c->hdr_depth_img)  { g_vk.vkDestroyImage(c->device, c->hdr_depth_img, NULL); c->hdr_depth_img = VK_NULL_HANDLE; }
    if (c->hdr_depth_mem)  { g_vk.vkFreeMemory(c->device, c->hdr_depth_mem, NULL); c->hdr_depth_mem = VK_NULL_HANDLE; }
    if (c->hdr_view)       { g_vk.vkDestroyImageView(c->device, c->hdr_view, NULL); c->hdr_view = VK_NULL_HANDLE; }
    if (c->hdr_img)        { g_vk.vkDestroyImage(c->device, c->hdr_img, NULL); c->hdr_img = VK_NULL_HANDLE; }
    if (c->hdr_mem)        { g_vk.vkFreeMemory(c->device, c->hdr_mem, NULL); c->hdr_mem = VK_NULL_HANDLE; }
    c->hdr_w = 0; c->hdr_h = 0; c->bloom_w = 0; c->bloom_h = 0;
}

static void vl_cleanup_p34_slot(VLContext* c) {
    /* Phase 3 */
    if (c->ui_sdf_comp_pipe) g_vk.vkDestroyPipeline(c->device, c->ui_sdf_comp_pipe, NULL);
    if (c->pbr_hdr_pipe)     g_vk.vkDestroyPipeline(c->device, c->pbr_hdr_pipe, NULL);
    if (c->comp_fxaa_pipe)   g_vk.vkDestroyPipeline(c->device, c->comp_fxaa_pipe, NULL);
    if (c->bloom_blur_pipe)  g_vk.vkDestroyPipeline(c->device, c->bloom_blur_pipe, NULL);
    if (c->bloom_ext_pipe)   g_vk.vkDestroyPipeline(c->device, c->bloom_ext_pipe, NULL);
    if (c->comp_fxaa_layout) g_vk.vkDestroyPipelineLayout(c->device, c->comp_fxaa_layout, NULL);
    if (c->bloom_layout)     g_vk.vkDestroyPipelineLayout(c->device, c->bloom_layout, NULL);
    if (c->comp_fxaa_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, c->comp_fxaa_dsl, NULL);
    if (c->bloom_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, c->bloom_dsl, NULL);
    if (c->ui_sdf_f_mod)     g_vk.vkDestroyShaderModule(c->device, c->ui_sdf_f_mod, NULL);
    if (c->ui_sdf_v_mod)     g_vk.vkDestroyShaderModule(c->device, c->ui_sdf_v_mod, NULL);
    if (c->comp_fxaa_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->comp_fxaa_f_mod, NULL);
    if (c->bloom_blur_f_mod) g_vk.vkDestroyShaderModule(c->device, c->bloom_blur_f_mod, NULL);
    if (c->bloom_ext_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->bloom_ext_f_mod, NULL);
    if (c->fs_tri_v_mod)     g_vk.vkDestroyShaderModule(c->device, c->fs_tri_v_mod, NULL);
    vl_destroy_p3_targets(c);
    if (c->comp_rp)     g_vk.vkDestroyRenderPass(c->device, c->comp_rp, NULL);
    if (c->bloom_rp)    g_vk.vkDestroyRenderPass(c->device, c->bloom_rp, NULL);
    if (c->hdr_rp)      g_vk.vkDestroyRenderPass(c->device, c->hdr_rp, NULL);
    if (c->hdr_sampler) g_vk.vkDestroySampler(c->device, c->hdr_sampler, NULL);
    vl_destroy_buffer(c->device, &c->post_ubo_buf);
    vl_destroy_buffer(c->device, &c->post_h_ubo_buf);
    vl_destroy_buffer(c->device, &c->post_v_ubo_buf);

    /* Phase 4 */
    if (c->inst_pipe)   g_vk.vkDestroyPipeline(c->device, c->inst_pipe, NULL);
    if (c->inst_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->inst_f_mod, NULL);
    if (c->inst_v_mod)  g_vk.vkDestroyShaderModule(c->device, c->inst_v_mod, NULL);
    vl_destroy_buffer(c->device, &c->inst_buf);

    if (c->skin_pipe)   g_vk.vkDestroyPipeline(c->device, c->skin_pipe, NULL);
    if (c->skin_layout) g_vk.vkDestroyPipelineLayout(c->device, c->skin_layout, NULL);
    if (c->skin_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, c->skin_dsl, NULL);
    if (c->skin_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->skin_f_mod, NULL);
    if (c->skin_v_mod)  g_vk.vkDestroyShaderModule(c->device, c->skin_v_mod, NULL);
    vl_destroy_buffer(c->device, &c->skin_v_buf);
    vl_destroy_buffer(c->device, &c->bone_buf);

    if (c->part_pipe)   g_vk.vkDestroyPipeline(c->device, c->part_pipe, NULL);
    if (c->part_layout) g_vk.vkDestroyPipelineLayout(c->device, c->part_layout, NULL);
    if (c->part_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, c->part_dsl, NULL);
    if (c->part_mod)    g_vk.vkDestroyShaderModule(c->device, c->part_mod, NULL);
    vl_destroy_buffer(c->device, &c->part_buf);

    if (c->cull_pipe)   g_vk.vkDestroyPipeline(c->device, c->cull_pipe, NULL);
    if (c->cull_layout) g_vk.vkDestroyPipelineLayout(c->device, c->cull_layout, NULL);
    if (c->cull_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, c->cull_dsl, NULL);
    if (c->cull_mod)    g_vk.vkDestroyShaderModule(c->device, c->cull_mod, NULL);
    vl_destroy_buffer(c->device, &c->cull_ubo_buf);
    vl_destroy_buffer(c->device, &c->cull_sph_buf);
    vl_destroy_buffer(c->device, &c->cull_out_buf);
}

static int vl_create_color_only_rp(VkDevice dev, uint32_t fmt, uint32_t final_layout, VkRenderPass* out_rp) {
    VkAttachmentDescription att = {0};
    att.format = fmt;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = final_layout;
    VkAttachmentReference cref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &cref;
    VkSubpassDependency dep = {0};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL; dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1; rpci.pAttachments = &att;
    rpci.subpassCount = 1; rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1; rpci.pDependencies = &dep;
    if (g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("color-only vkCreateRenderPass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_ensure_p3_targets(VLContext* c) {
    uint32_t w = c->width, h = c->height;
    uint32_t bw = w > 1u ? (w / 2u) : 1u;
    uint32_t bh = h > 1u ? (h / 2u) : 1u;
    if (c->hdr_fb && c->hdr_w == w && c->hdr_h == h && c->bloom_w == bw && c->bloom_h == bh) {
        return VL_VK_OK;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_destroy_p3_targets(c);

    int rc = vl_create_image_2d(c, w, h, c->hdr_format,
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT,
                                &c->hdr_img, &c->hdr_mem, &c->hdr_view);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_image_2d(c, w, h, c->depth_format,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            VK_IMAGE_ASPECT_DEPTH_BIT,
                            &c->hdr_depth_img, &c->hdr_depth_mem, &c->hdr_depth_view);
    if (rc != VL_VK_OK) { vl_destroy_p3_targets(c); return rc; }
    rc = vl_create_image_2d(c, bw, bh, c->hdr_format,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &c->bloom_a_img, &c->bloom_a_mem, &c->bloom_a_view);
    if (rc != VL_VK_OK) { vl_destroy_p3_targets(c); return rc; }
    rc = vl_create_image_2d(c, bw, bh, c->hdr_format,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            &c->bloom_b_img, &c->bloom_b_mem, &c->bloom_b_view);
    if (rc != VL_VK_OK) { vl_destroy_p3_targets(c); return rc; }

    VkImageView hv[2] = { c->hdr_view, c->hdr_depth_view };
    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = c->hdr_rp; fbci.attachmentCount = 2; fbci.pAttachments = hv;
    fbci.width = w; fbci.height = h; fbci.layers = 1;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->hdr_fb) != VK_SUCCESS) {
        vl_destroy_p3_targets(c); return VL_VK_ERR_INTERNAL;
    }

    fbci.renderPass = c->bloom_rp; fbci.attachmentCount = 1; fbci.width = bw; fbci.height = bh;
    fbci.pAttachments = &c->bloom_a_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->bloom_a_fb) != VK_SUCCESS) {
        vl_destroy_p3_targets(c); return VL_VK_ERR_INTERNAL;
    }
    fbci.pAttachments = &c->bloom_b_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->bloom_b_fb) != VK_SUCCESS) {
        vl_destroy_p3_targets(c); return VL_VK_ERR_INTERNAL;
    }

    fbci.renderPass = c->comp_rp; fbci.width = w; fbci.height = h;
    fbci.pAttachments = &c->color_view;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->comp_fb) != VK_SUCCESS) {
        vl_destroy_p3_targets(c); return VL_VK_ERR_INTERNAL;
    }

    c->hdr_w = w; c->hdr_h = h; c->bloom_w = bw; c->bloom_h = bh;
    return VL_VK_OK;
}

uint32_t vl_vk_hdr_format(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    return c ? c->hdr_format : 0u;
}

static int vl_build_fs_tri_pipe(VLContext* c, VkShaderModule fs_mod, VkPipelineLayout layout,
                                VkRenderPass rp, VkPipeline* out_pipe) {
    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = c->fs_tri_v_mod; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs_mod; st[1].pName = "main";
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
        vl_set_err("fullscreen post-process pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_p3_pipelines(uint64_t handle,
                               const uint8_t* fs_v, uint32_t fs_v_len,
                               const uint8_t* bext_f, uint32_t bext_f_len,
                               const uint8_t* bblur_f, uint32_t bblur_f_len,
                               const uint8_t* comp_f, uint32_t comp_f_len,
                               const uint8_t* ui_v, uint32_t ui_v_len,
                               const uint8_t* ui_f, uint32_t ui_f_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_gfx_shaders || !c->v3d_mod || !c->f3d_mod) {
        vl_set_err("call set_pipelines (Wave 1 PBR 3D) before set_p3_pipelines");
        return VL_VK_ERR_PIPELINE;
    }
    g_vk.vkDeviceWaitIdle(c->device);

    if (c->hdr_format == 0) c->hdr_format = vl_pick_hdr_format(c->phys);
    int rc = vl_ensure_default_white_tex(c);
    if (rc != VL_VK_OK) return rc;

    if (!c->hdr_sampler) {
        VkSamplerCreateInfo sci = {0};
        sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sci.magFilter = VK_FILTER_LINEAR; sci.minFilter = VK_FILTER_LINEAR;
        sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        sci.maxLod = 1.0f; sci.maxAnisotropy = 1.0f;
        if (g_vk.vkCreateSampler(c->device, &sci, NULL, &c->hdr_sampler) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
    }
    if (!c->hdr_rp) {
        rc = vl_create_render_pass(c->device, c->hdr_format, c->depth_format,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &c->hdr_rp);
        if (rc != VL_VK_OK) return rc;
    }
    if (!c->bloom_rp) {
        rc = vl_create_color_only_rp(c->device, c->hdr_format, VK_IMAGE_LAYOUT_SHADER_READ_ONLY, &c->bloom_rp);
        if (rc != VL_VK_OK) return rc;
    }
    if (!c->comp_rp) {
        rc = vl_create_color_only_rp(c->device, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT, &c->comp_rp);
        if (rc != VL_VK_OK) return rc;
    }
    rc = vl_ensure_p3_targets(c);
    if (rc != VL_VK_OK) return rc;

    VkShaderModule mfsv = 0, mbex = 0, mbbl = 0, mcmp = 0, muiv = 0, muif = 0;
    if ((rc = vl_create_shader_mod(c->device, fs_v, fs_v_len, &mfsv)) != VL_VK_OK) return rc;
    if ((rc = vl_create_shader_mod(c->device, bext_f, bext_f_len, &mbex)) != VL_VK_OK) goto fail_p3_mods;
    if ((rc = vl_create_shader_mod(c->device, bblur_f, bblur_f_len, &mbbl)) != VL_VK_OK) goto fail_p3_mods;
    if ((rc = vl_create_shader_mod(c->device, comp_f, comp_f_len, &mcmp)) != VL_VK_OK) goto fail_p3_mods;
    if ((rc = vl_create_shader_mod(c->device, ui_v, ui_v_len, &muiv)) != VL_VK_OK) goto fail_p3_mods;
    if ((rc = vl_create_shader_mod(c->device, ui_f, ui_f_len, &muif)) != VL_VK_OK) goto fail_p3_mods;

    if (!c->spr_dsl) {
        VkDescriptorSetLayoutBinding spb = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL };
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 1; dslci.pBindings = &spb;
        VkDescriptorSetLayout nd = 0;
        VkPipelineLayout nl = 0;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &nd) != VK_SUCCESS) goto fail_p3_mods;
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &nd;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &nl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            goto fail_p3_mods;
        }
        c->spr_dsl = nd; c->spr_layout = nl;
    }

    if (!c->bloom_dsl) {
        VkDescriptorSetLayout nbd = 0, ncd = 0;
        VkPipelineLayout nbl = 0, ncl = 0;
        VkDescriptorSet d1 = 0, d2 = 0, d3 = 0, d4 = 0;
        VkDescriptorSetLayoutBinding bb[2] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 2; dslci.pBindings = bb;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &nbd) != VK_SUCCESS) goto fail_p3_mods;
        VkDescriptorSetLayout sets3[3] = { nbd, nbd, nbd };
        VkDescriptorSet out3[3] = {0};
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool; dsai.descriptorSetCount = 3; dsai.pSetLayouts = sets3;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, out3) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nbd, NULL); goto fail_p3_mods;
        }
        d1 = out3[0]; d2 = out3[1]; d3 = out3[2];
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &nbd;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &nbl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nbd, NULL); goto fail_p3_mods;
        }

        VkDescriptorSetLayoutBinding cb[3] = {
            { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        dslci.bindingCount = 3; dslci.pBindings = cb;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &ncd) != VK_SUCCESS) {
            g_vk.vkDestroyPipelineLayout(c->device, nbl, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, nbd, NULL); goto fail_p3_mods;
        }
        dsai.descriptorSetCount = 1; dsai.pSetLayouts = &ncd;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &d4) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ncd, NULL);
            g_vk.vkDestroyPipelineLayout(c->device, nbl, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, nbd, NULL); goto fail_p3_mods;
        }
        plci.pSetLayouts = &ncd;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &ncl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ncd, NULL);
            g_vk.vkDestroyPipelineLayout(c->device, nbl, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, nbd, NULL); goto fail_p3_mods;
        }
        c->bloom_dsl = nbd; c->bloom_layout = nbl;
        c->bloom_ext_ds = d1; c->bloom_blur_h_ds = d2; c->bloom_blur_v_ds = d3;
        c->comp_fxaa_dsl = ncd; c->comp_fxaa_layout = ncl; c->comp_fxaa_ds = d4;
    }

    if (c->fs_tri_v_mod)     g_vk.vkDestroyShaderModule(c->device, c->fs_tri_v_mod, NULL);
    if (c->bloom_ext_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->bloom_ext_f_mod, NULL);
    if (c->bloom_blur_f_mod) g_vk.vkDestroyShaderModule(c->device, c->bloom_blur_f_mod, NULL);
    if (c->comp_fxaa_f_mod)  g_vk.vkDestroyShaderModule(c->device, c->comp_fxaa_f_mod, NULL);
    if (c->ui_sdf_v_mod)     g_vk.vkDestroyShaderModule(c->device, c->ui_sdf_v_mod, NULL);
    if (c->ui_sdf_f_mod)     g_vk.vkDestroyShaderModule(c->device, c->ui_sdf_f_mod, NULL);
    c->fs_tri_v_mod = mfsv; c->bloom_ext_f_mod = mbex; c->bloom_blur_f_mod = mbbl;
    c->comp_fxaa_f_mod = mcmp; c->ui_sdf_v_mod = muiv; c->ui_sdf_f_mod = muif;

    c->has_p3_pipelines = 0;
    if (c->bloom_ext_pipe)   { g_vk.vkDestroyPipeline(c->device, c->bloom_ext_pipe, NULL); c->bloom_ext_pipe = 0; }
    if (c->bloom_blur_pipe)  { g_vk.vkDestroyPipeline(c->device, c->bloom_blur_pipe, NULL); c->bloom_blur_pipe = 0; }
    if (c->comp_fxaa_pipe)   { g_vk.vkDestroyPipeline(c->device, c->comp_fxaa_pipe, NULL); c->comp_fxaa_pipe = 0; }
    if (c->pbr_hdr_pipe)     { g_vk.vkDestroyPipeline(c->device, c->pbr_hdr_pipe, NULL); c->pbr_hdr_pipe = 0; }
    if (c->ui_sdf_comp_pipe) { g_vk.vkDestroyPipeline(c->device, c->ui_sdf_comp_pipe, NULL); c->ui_sdf_comp_pipe = 0; }

    rc = vl_build_fs_tri_pipe(c, c->bloom_ext_f_mod, c->bloom_layout, c->bloom_rp, &c->bloom_ext_pipe);
    if (rc != VL_VK_OK) return rc;
    rc = vl_build_fs_tri_pipe(c, c->bloom_blur_f_mod, c->bloom_layout, c->bloom_rp, &c->bloom_blur_pipe);
    if (rc != VL_VK_OK) return rc;
    rc = vl_build_fs_tri_pipe(c, c->comp_fxaa_f_mod, c->comp_fxaa_layout, c->comp_rp, &c->comp_fxaa_pipe);
    if (rc != VL_VK_OK) return rc;

    /* PBR 3D pipeline targeting HDR render pass */
    VkPipeline dummy2d = 0;
    rc = vl_build_gfx_pipelines(c, c->hdr_rp, &c->pbr_hdr_pipe, &dummy2d);
    if (rc != VL_VK_OK) return rc;
    if (dummy2d) g_vk.vkDestroyPipeline(c->device, dummy2d, NULL);

    /* UI SDF pipeline targeting composite render pass (alpha-blended GpuVertex2d) */
    VkPipelineShaderStageCreateInfo ust[2];
    memset(ust, 0, sizeof(ust));
    ust[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ust[0].stage = VK_SHADER_STAGE_VERTEX_BIT; ust[0].module = c->ui_sdf_v_mod; ust[0].pName = "main";
    ust[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ust[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; ust[1].module = c->ui_sdf_f_mod; ust[1].pName = "main";
    VkVertexInputBindingDescription b2d = { 0, VL_VERTEX2D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription a2d[3] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT, 0 },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, 8 },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 16 },
    };
    VkPipelineVertexInputStateCreateInfo vi2d = {0};
    vi2d.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi2d.vertexBindingDescriptionCount = 1; vi2d.pVertexBindingDescriptions = &b2d;
    vi2d.vertexAttributeDescriptionCount = 3; vi2d.pVertexAttributeDescriptions = a2d;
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
    gpci.stageCount = 2; gpci.pStages = ust;
    gpci.pVertexInputState = &vi2d; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = c->spr_layout; gpci.renderPass = c->comp_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &c->ui_sdf_comp_pipe) != VK_SUCCESS) {
        vl_set_err("UI SDF pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }

    for (uint32_t i = 0; i <= VL_MAX_TEXTURES; i++) {
        if (c->textures[i].in_use) vl_update_sprite_ds(c, &c->textures[i]);
    }
    c->has_p3_pipelines = 1;
    return VL_VK_OK;

fail_p3_mods:
    if (mfsv) g_vk.vkDestroyShaderModule(c->device, mfsv, NULL);
    if (mbex) g_vk.vkDestroyShaderModule(c->device, mbex, NULL);
    if (mbbl) g_vk.vkDestroyShaderModule(c->device, mbbl, NULL);
    if (mcmp) g_vk.vkDestroyShaderModule(c->device, mcmp, NULL);
    if (muiv) g_vk.vkDestroyShaderModule(c->device, muiv, NULL);
    if (muif) g_vk.vkDestroyShaderModule(c->device, muif, NULL);
    return rc != VL_VK_OK ? rc : VL_VK_ERR_PIPELINE;
}

int32_t vl_vk_render_hdr_post(uint64_t handle,
                              const float* clear_rgba4,
                              const uint8_t* uniforms, uint32_t uniforms_len,
                              const uint8_t* post_ubo, uint32_t post_ubo_len,
                              const uint8_t* v3d, uint32_t v3d_bytes,
                              const uint32_t* i3d, uint32_t i3d_count,
                              const VLDrawRange* d3d, uint32_t d3d_count,
                              const uint8_t* v2d, uint32_t v2d_bytes,
                              const uint32_t* i2d, uint32_t i2d_count,
                              const VLSpriteDraw* ui_draws, uint32_t ui_draw_count,
                              uint8_t* out_rgba, uint32_t out_rgba_len,
                              VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_p3_pipelines) {
        vl_set_err("P3 HDR post-process pipelines not configured");
        return VL_VK_ERR_PIPELINE;
    }
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!post_ubo || post_ubo_len < 64u) {
        vl_set_err("HDR post-process requires 64-byte GpuPostProcessUniforms");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (v3d_bytes >= VL_VERTEX3D_STRIDE && (!uniforms || uniforms_len < 176u)) {
        vl_set_err("HDR 3D draw requires 176-byte GpuSceneUniforms");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (ui_draw_count > 0 && !ui_draws) return VL_VK_ERR_INVALID_ARG;
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count);
    if (vrc != VL_VK_OK) return vrc;
    if (v2d_bytes > 0 || i2d_count > 0) {
        vrc = vl_validate_draw_inputs(VL_VERTEX2D_STRIDE, v2d, v2d_bytes, i2d, i2d_count, NULL, 0);
        if (vrc != VL_VK_OK) return vrc;
    }
    int rc = vl_ensure_p3_targets(c);
    if (rc != VL_VK_OK) return rc;

    uint64_t t0 = vl_now_us();
    VLRenderStats stats = {0};
    VkDeviceSize zero = 0;

    int do_3d = (v3d && v3d_bytes >= VL_VERTEX3D_STRIDE && i3d && i3d_count > 0);
    int do_ui = (v2d && v2d_bytes >= VL_VERTEX2D_STRIDE && i2d && i2d_count > 0 && ui_draws && ui_draw_count > 0);

    if (do_3d) {
        if ((rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
        vl_update_ubo_descriptor(c, uniforms_len);
        if ((rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
        if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);
    }
    if (do_ui) {
        if ((rc = vl_ensure_buffer(c, &c->v2d_buf, v2d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->v2d_buf.mapped, v2d, v2d_bytes);
        if ((rc = vl_ensure_buffer(c, &c->i2d_buf, (VkDeviceSize)i2d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
        memcpy(c->i2d_buf.mapped, i2d, (size_t)i2d_count * 4u);
    }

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

    /* Update post-process descriptor sets */
    VkDescriptorImageInfo hdr_ii = { c->hdr_sampler, c->hdr_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo ba_ii = { c->hdr_sampler, c->bloom_a_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorImageInfo bb_ii = { c->hdr_sampler, c->bloom_b_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkDescriptorBufferInfo pu_bi = { c->post_ubo_buf.buf, 0, 64 };
    VkDescriptorBufferInfo ph_bi = { c->post_h_ubo_buf.buf, 0, 64 };
    VkDescriptorBufferInfo pv_bi = { c->post_v_ubo_buf.buf, 0, 64 };
    VkWriteDescriptorSet ws[9];
    memset(ws, 0, sizeof(ws));
    for (int i = 0; i < 9; i++) { ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; ws[i].descriptorCount = 1; }
    ws[0].dstSet = c->bloom_ext_ds; ws[0].dstBinding = 0; ws[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[0].pImageInfo = &hdr_ii;
    ws[1].dstSet = c->bloom_ext_ds; ws[1].dstBinding = 1; ws[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[1].pBufferInfo = &pu_bi;
    ws[2].dstSet = c->bloom_blur_h_ds; ws[2].dstBinding = 0; ws[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[2].pImageInfo = &ba_ii;
    ws[3].dstSet = c->bloom_blur_h_ds; ws[3].dstBinding = 1; ws[3].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[3].pBufferInfo = &ph_bi;
    ws[4].dstSet = c->bloom_blur_v_ds; ws[4].dstBinding = 0; ws[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[4].pImageInfo = &bb_ii;
    ws[5].dstSet = c->bloom_blur_v_ds; ws[5].dstBinding = 1; ws[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[5].pBufferInfo = &pv_bi;
    ws[6].dstSet = c->comp_fxaa_ds; ws[6].dstBinding = 0; ws[6].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[6].pImageInfo = &hdr_ii;
    ws[7].dstSet = c->comp_fxaa_ds; ws[7].dstBinding = 1; ws[7].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; ws[7].pImageInfo = &ba_ii;
    ws[8].dstSet = c->comp_fxaa_ds; ws[8].dstBinding = 2; ws[8].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[8].pBufferInfo = &pu_bi;
    g_vk.vkUpdateDescriptorSets(c->device, 9, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("HDR post-process vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    VkClearValue hc[2];
    memset(hc, 0, sizeof(hc));
    if (clear_rgba4) { memcpy(hc[0].color.float32, clear_rgba4, 16); } else { hc[0].color.float32[3] = 1.0f; }
    hc[1].depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = c->hdr_rp; rpbi.framebuffer = c->hdr_fb;
    rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
    rpbi.clearValueCount = 2; rpbi.pClearValues = hc;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->width, c->height} };
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
    if (do_3d) {
        g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->pbr_hdr_pipe);
        g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->gfx3d_layout, 0, 1, &c->gfx_ds, 0, NULL);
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

    /* Passes 2-4: half-res bloom extract -> H blur -> V blur */
    VkClearValue bc = {0};
    VkViewport bvp = { 0.0f, 0.0f, (float)c->bloom_w, (float)c->bloom_h, 0.0f, 1.0f };
    VkRect2D bsc = { {0, 0}, {c->bloom_w, c->bloom_h} };
    rpbi.renderPass = c->bloom_rp; rpbi.clearValueCount = 1; rpbi.pClearValues = &bc;
    rpbi.renderArea.extent.width = c->bloom_w; rpbi.renderArea.extent.height = c->bloom_h;

    rpbi.framebuffer = c->bloom_a_fb;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_ext_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_ext_ds, 0, NULL);
    g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    rpbi.framebuffer = c->bloom_b_fb;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_blur_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_blur_h_ds, 0, NULL);
    g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    rpbi.framebuffer = c->bloom_a_fb;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &bvp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &bsc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_blur_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->bloom_layout, 0, 1, &c->bloom_blur_v_ds, 0, NULL);
    g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    /* Pass 5: composite (Bloom + FXAA + ACES/AgX + vignette) + SDF/Glyph UI */
    rpbi.renderPass = c->comp_rp; rpbi.framebuffer = c->comp_fb;
    rpbi.renderArea.extent.width = c->width; rpbi.renderArea.extent.height = c->height;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp); g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->comp_fxaa_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->comp_fxaa_layout, 0, 1, &c->comp_fxaa_ds, 0, NULL);
    g_vk.vkCmdDraw(c->cmd_buf, 3, 1, 0, 0);
    stats.draw_calls += 4u;

    if (do_ui) {
        g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->ui_sdf_comp_pipe);
        g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v2d_buf.buf, &zero);
        g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i2d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
        for (uint32_t i = 0; i < ui_draw_count; i++) {
            VLSpriteDraw sd = ui_draws[i];
            if (sd.index_count == 0 || (uint64_t)sd.index_offset + sd.index_count > i2d_count) continue;
            VLTexture* st = (sd.tex_id <= VL_MAX_TEXTURES && c->textures[sd.tex_id].in_use)
                            ? &c->textures[sd.tex_id] : &c->textures[0];
            if (!st->sprite_ds) continue;
            VkRect2D usc = sc;
            if (sd.has_scissor) {
                uint32_t sx = sd.sx < c->width ? sd.sx : c->width;
                uint32_t sy = sd.sy < c->height ? sd.sy : c->height;
                uint32_t sw = ((uint64_t)sx + (uint64_t)sd.sw <= (uint64_t)c->width) ? sd.sw : (c->width - sx);
                uint32_t sh = ((uint64_t)sy + (uint64_t)sd.sh <= (uint64_t)c->height) ? sd.sh : (c->height - sy);
                usc.offset.x = (int32_t)sx; usc.offset.y = (int32_t)sy;
                usc.extent.width = sw; usc.extent.height = sh;
            }
            g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &usc);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->spr_layout, 0, 1, &st->sprite_ds, 0, NULL);
            g_vk.vkCmdDrawIndexed(c->cmd_buf, sd.index_count, 1, sd.index_offset, 0, 0);
            stats.triangles += sd.index_count / 3u;
            stats.draw_calls += 1u;
        }
        stats.vertices_2d = v2d_bytes / VL_VERTEX2D_STRIDE;
    }
    g_vk.vkCmdEndRenderPass(c->cmd_buf);

    /* Readback */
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
        vl_set_err("HDR post-process vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("HDR post-process submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

/* =========================================================================
 * Phase 4: Hardware Instancing, Skinning, Compute Particles & Frustum Culling
 * ========================================================================= */

int32_t vl_vk_set_instanced_pipeline(uint64_t handle,
                                     const uint8_t* iv_spv, uint32_t iv_len,
                                     const uint8_t* if_spv, uint32_t if_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->gfx3d_layout) {
        vl_set_err("call set_pipelines before set_instanced_pipeline");
        return VL_VK_ERR_PIPELINE;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule mv = 0, mf = 0;
    int rc = vl_create_shader_mod(c->device, iv_spv, iv_len, &mv);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, if_spv, if_len, &mf);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, mv, NULL); return rc; }

    VkPipelineShaderStageCreateInfo st[2];
    memset(st, 0, sizeof(st));
    st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = mv; st[0].pName = "main";
    st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = mf; st[1].pName = "main";

    VkVertexInputBindingDescription binds[2] = {
        { 0, VL_VERTEX3D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX },
        { 1, VL_INSTANCE_STRIDE, VK_VERTEX_INPUT_RATE_INSTANCE },
    };
    VkVertexInputAttributeDescription attrs[9] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT,   12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT,      24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
        { 4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 },
        { 5, 1, VK_FORMAT_R32G32B32A32_SFLOAT,16 },
        { 6, 1, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
        { 7, 1, VK_FORMAT_R32G32B32A32_SFLOAT,48 },
        { 8, 1, VK_FORMAT_R32G32B32A32_SFLOAT,64 },
    };
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 2; vi.pVertexBindingDescriptions = binds;
    vi.vertexAttributeDescriptionCount = 9; vi.pVertexAttributeDescriptions = attrs;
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
    gpci.layout = c->gfx3d_layout; gpci.renderPass = c->offscreen_rp;
    VkPipeline np = 0;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mv, NULL);
        g_vk.vkDestroyShaderModule(c->device, mf, NULL);
        vl_set_err("instanced pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    if (c->inst_pipe)  g_vk.vkDestroyPipeline(c->device, c->inst_pipe, NULL);
    if (c->inst_v_mod) g_vk.vkDestroyShaderModule(c->device, c->inst_v_mod, NULL);
    if (c->inst_f_mod) g_vk.vkDestroyShaderModule(c->device, c->inst_f_mod, NULL);
    c->inst_v_mod = mv; c->inst_f_mod = mf; c->inst_pipe = np; c->has_inst_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_render_instanced(uint64_t handle,
                               const float* clear_rgba4,
                               const uint8_t* uniforms, uint32_t uniforms_len,
                               const uint8_t* v3d, uint32_t v3d_bytes,
                               const uint32_t* i3d, uint32_t i3d_count,
                               const uint8_t* inst_data, uint32_t inst_count,
                               uint8_t* out_rgba, uint32_t out_rgba_len,
                               VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_inst_pipeline) return VL_VK_ERR_PIPELINE;
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) return VL_VK_ERR_INVALID_ARG;
    if (!uniforms || uniforms_len < 176u || !inst_data || inst_count == 0 ||
        (uint64_t)inst_count * VL_INSTANCE_STRIDE > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, NULL, 0);
    if (vrc != VL_VK_OK) return vrc;

    uint64_t t0 = vl_now_us();
    int rc;
    if ((rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
    vl_update_ubo_descriptor(c, uniforms_len);
    if ((rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
    if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);
    VkDeviceSize ibytes = (VkDeviceSize)inst_count * VL_INSTANCE_STRIDE;
    if ((rc = vl_ensure_buffer(c, &c->inst_buf, ibytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->inst_buf.mapped, inst_data, (size_t)ibytes);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("instanced vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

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
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->inst_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->gfx3d_layout, 0, 1, &c->gfx_ds, 0, NULL);
    VkBuffer vbs[2] = { c->v3d_buf.buf, c->inst_buf.buf };
    VkDeviceSize offs[2] = { 0, 0 };
    g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 2, vbs, offs);
    g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
    g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, inst_count, 0, 0, 0);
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
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("draw vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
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
        out_stats->draw_calls = 1;
        out_stats->triangles = (i3d_count / 3u) * inst_count;
        out_stats->vertices_3d = v3d_bytes / VL_VERTEX3D_STRIDE;
        out_stats->vertices_2d = 0;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_skinned_pipeline(uint64_t handle,
                                   const uint8_t* sv_spv, uint32_t sv_len,
                                   const uint8_t* sf_spv, uint32_t sf_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule mv = 0, mf = 0;
    int rc = vl_create_shader_mod(c->device, sv_spv, sv_len, &mv);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, sf_spv, sf_len, &mf);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, mv, NULL); return rc; }

    if (!c->skin_dsl) {
        VkDescriptorSetLayout nd = 0; VkDescriptorSet ns = 0; VkPipelineLayout nl = 0;
        VkDescriptorSetLayoutBinding b[2] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL },
        };
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 2; dslci.pBindings = b;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &nd) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool; dsai.descriptorSetCount = 1; dsai.pSetLayouts = &nd;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &ns) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &nd;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &nl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        c->skin_dsl = nd; c->skin_ds = ns; c->skin_layout = nl;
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
    gpci.layout = c->skin_layout; gpci.renderPass = c->offscreen_rp;
    VkPipeline np = 0;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, mv, NULL); g_vk.vkDestroyShaderModule(c->device, mf, NULL);
        vl_set_err("skinned pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }
    if (c->skin_pipe)  g_vk.vkDestroyPipeline(c->device, c->skin_pipe, NULL);
    if (c->skin_v_mod) g_vk.vkDestroyShaderModule(c->device, c->skin_v_mod, NULL);
    if (c->skin_f_mod) g_vk.vkDestroyShaderModule(c->device, c->skin_f_mod, NULL);
    c->skin_v_mod = mv; c->skin_f_mod = mf; c->skin_pipe = np; c->has_skin_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_render_skinned(uint64_t handle,
                             const float* clear_rgba4,
                             const uint8_t* uniforms, uint32_t uniforms_len,
                             const uint8_t* bones, uint32_t bones_bytes,
                             const uint8_t* sv3d, uint32_t sv3d_bytes,
                             const uint32_t* i3d, uint32_t i3d_count,
                             uint8_t* out_rgba, uint32_t out_rgba_len,
                             VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_skin_pipeline) return VL_VK_ERR_PIPELINE;
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) return VL_VK_ERR_INVALID_ARG;
    if (!uniforms || uniforms_len < 176u || !bones || bones_bytes < 64u ||
        (bones_bytes % 64u) != 0 || bones_bytes > (uint32_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;
    int vrc = vl_validate_draw_inputs(VL_SKIN_VERTEX_STRIDE, sv3d, sv3d_bytes, i3d, i3d_count, NULL, 0);
    if (vrc != VL_VK_OK) return vrc;

    uint64_t t0 = vl_now_us();
    int rc;
    if ((rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
    if ((rc = vl_ensure_buffer(c, &c->bone_buf, bones_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->bone_buf.mapped, bones, bones_bytes);
    if ((rc = vl_ensure_buffer(c, &c->skin_v_buf, sv3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->skin_v_buf.mapped, sv3d, sv3d_bytes);
    if ((rc = vl_ensure_buffer(c, &c->i3d_buf, (VkDeviceSize)i3d_count * 4ULL, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->i3d_buf.mapped, i3d, (size_t)i3d_count * 4u);

    VkDescriptorBufferInfo ubi = { c->ubo_buf.buf, 0, uniforms_len };
    VkDescriptorBufferInfo bbi = { c->bone_buf.buf, 0, bones_bytes };
    VkWriteDescriptorSet ws[2];
    memset(ws, 0, sizeof(ws));
    ws[0].sType = ws[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    ws[0].dstSet = ws[1].dstSet = c->skin_ds;
    ws[0].descriptorCount = ws[1].descriptorCount = 1;
    ws[0].dstBinding = 0; ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &ubi;
    ws[1].dstBinding = 1; ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bbi;
    g_vk.vkUpdateDescriptorSets(c->device, 2, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("skinned vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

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
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->skin_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->skin_layout, 0, 1, &c->skin_ds, 0, NULL);
    VkDeviceSize zero = 0;
    g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->skin_v_buf.buf, &zero);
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
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("draw vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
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
        out_stats->draw_calls = 1;
        out_stats->triangles = i3d_count / 3u;
        out_stats->vertices_3d = sv3d_bytes / VL_SKIN_VERTEX_STRIDE;
        out_stats->vertices_2d = 0;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

int32_t vl_vk_set_particle_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    if (!c->part_dsl) {
        VkDescriptorSetLayout nd = 0; VkDescriptorSet ns = 0; VkPipelineLayout nl = 0;
        VkDescriptorSetLayoutBinding b = { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL };
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 1; dslci.pBindings = &b;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &nd) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool; dsai.descriptorSetCount = 1; dsai.pSetLayouts = &nd;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &ns) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 16 };
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &nd;
        plci.pushConstantRangeCount = 1; plci.pPushConstantRanges = &pcr;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &nl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        c->part_dsl = nd; c->part_ds = ns; c->part_layout = nl;
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpci.stage.module = nm; cpci.stage.pName = "main";
    cpci.layout = c->part_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
    }
    if (c->part_pipe) g_vk.vkDestroyPipeline(c->device, c->part_pipe, NULL);
    if (c->part_mod)  g_vk.vkDestroyShaderModule(c->device, c->part_mod, NULL);
    c->part_mod = nm; c->part_pipe = np; c->has_part_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_particles(uint64_t handle, uint8_t* data, uint32_t count,
                                 float dt, float gravity, float drag) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_part_pipeline) return VL_VK_ERR_PIPELINE;
    if (count == 0) return VL_VK_OK;
    if (!data || (uint64_t)count * VL_PARTICLE_STRIDE > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    VkDeviceSize bytes = (VkDeviceSize)count * VL_PARTICLE_STRIDE;
    int rc = vl_ensure_buffer(c, &c->part_buf, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(c->part_buf.mapped, data, (size_t)bytes);
    VkDescriptorBufferInfo bi = { c->part_buf.buf, 0, bytes };
    VkWriteDescriptorSet w = {0};
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.dstSet = c->part_ds; w.dstBinding = 0; w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w.pBufferInfo = &bi;
    g_vk.vkUpdateDescriptorSets(c->device, 1, &w, 0, NULL);

    struct { uint32_t count; float dt; float gravity; float drag; } pc = { count, dt, gravity, drag };
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("particles vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->part_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->part_layout, 0, 1, &c->part_ds, 0, NULL);
    g_vk.vkCmdPushConstants(c->cmd_buf, c->part_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, &pc);
    g_vk.vkCmdDispatch(c->cmd_buf, (count + 63u) / 64u, 1, 1);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("compute vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(data, c->part_buf.mapped, (size_t)bytes);
    return VL_VK_OK;
}

int32_t vl_vk_set_cull_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;
    if (!c->cull_dsl) {
        VkDescriptorSetLayout nd = 0; VkDescriptorSet ns = 0; VkPipelineLayout nl = 0;
        VkDescriptorSetLayoutBinding b[3] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        };
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 3; dslci.pBindings = b;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &nd) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool; dsai.descriptorSetCount = 1; dsai.pSetLayouts = &nd;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &ns) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &nd;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &nl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, nd, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
        }
        c->cull_dsl = nd; c->cull_ds = ns; c->cull_layout = nl;
    }
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpci.stage.module = nm; cpci.stage.pName = "main";
    cpci.layout = c->cull_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL); return VL_VK_ERR_PIPELINE;
    }
    if (c->cull_pipe) g_vk.vkDestroyPipeline(c->device, c->cull_pipe, NULL);
    if (c->cull_mod)  g_vk.vkDestroyShaderModule(c->device, c->cull_mod, NULL);
    c->cull_mod = nm; c->cull_pipe = np; c->has_cull_pipeline = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_frustum_cull(uint64_t handle,
                                    const uint8_t* cull_ubo, uint32_t cull_ubo_len,
                                    const uint8_t* spheres, uint32_t count,
                                    uint32_t* out_vis) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_cull_pipeline) return VL_VK_ERR_PIPELINE;
    if (!cull_ubo || cull_ubo_len < 112u) return VL_VK_ERR_INVALID_ARG;
    if (count == 0) return VL_VK_OK;
    if (!spheres || !out_vis || (uint64_t)count * VL_CULL_SPHERE_STRIDE > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    VkDeviceSize sph_bytes = (VkDeviceSize)count * VL_CULL_SPHERE_STRIDE;
    VkDeviceSize out_bytes = (VkDeviceSize)count * 4ULL;
    int rc;
    if ((rc = vl_ensure_buffer(c, &c->cull_ubo_buf, cull_ubo_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->cull_ubo_buf.mapped, cull_ubo, cull_ubo_len);
    if ((rc = vl_ensure_buffer(c, &c->cull_sph_buf, sph_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    memcpy(c->cull_sph_buf.mapped, spheres, (size_t)sph_bytes);
    if ((rc = vl_ensure_buffer(c, &c->cull_out_buf, out_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    memset(c->cull_out_buf.mapped, 0, (size_t)out_bytes);

    VkDescriptorBufferInfo bi0 = { c->cull_ubo_buf.buf, 0, cull_ubo_len };
    VkDescriptorBufferInfo bi1 = { c->cull_sph_buf.buf, 0, sph_bytes };
    VkDescriptorBufferInfo bi2 = { c->cull_out_buf.buf, 0, out_bytes };
    VkWriteDescriptorSet ws[3];
    memset(ws, 0, sizeof(ws));
    ws[0].sType = ws[1].sType = ws[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    ws[0].dstSet = ws[1].dstSet = ws[2].dstSet = c->cull_ds;
    ws[0].descriptorCount = ws[1].descriptorCount = ws[2].descriptorCount = 1;
    ws[0].dstBinding = 0; ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].dstBinding = 1; ws[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[1].pBufferInfo = &bi1;
    ws[2].dstBinding = 2; ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    g_vk.vkUpdateDescriptorSets(c->device, 3, ws, 0, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("cull vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->cull_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->cull_layout, 0, 1, &c->cull_ds, 0, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (count + 63u) / 64u, 1, 1);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("compute vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_vis, c->cull_out_buf.mapped, (size_t)out_bytes);
    return VL_VK_OK;
}
