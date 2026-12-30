/*
 * vl_vulkan_solaris_outdoor.inc - Textured Texture2DArray, Patch UVs, Alpha-Cutout
 *                                 2048x2048 Directional Shadow Map, and Outdoor IBL/Fog
 *                                 backend for SOLARIS HYBRID (`flags & 1u`).
 *
 * Included by vl_vulkan_solaris.inc after VLSolarisState is defined.
 */

#define VL_SOL_OUTDOOR_UBO_SIZE    128u
#define VL_SOL_SHADOW_SIZE         2048u
#define VL_SOL_PATCH_UV_STRIDE     8u
#define VL_SOL_MAX_UV_FLOATS       (65536u * VL_SOL_PATCH_UV_STRIDE)
#define VL_SOL_MAX_TEX_DIM         2048u
#define VL_SOL_MAX_TEX_LAYERS      64u

#ifndef VK_IMAGE_VIEW_TYPE_2D_ARRAY
#define VK_IMAGE_VIEW_TYPE_2D_ARRAY 5
#endif
#ifndef VK_ACCESS_DEPTH_STENCIL_ATT_WRITE
#define VK_ACCESS_DEPTH_STENCIL_ATT_WRITE 0x00000400u
#endif

static void vl_sol_outdoor_destroy_tex(VLContext* c, VkImage* img, VkDeviceMemory* mem, VkImageView* view, VkSampler* samp) {
    if (*samp) { g_vk.vkDestroySampler(c->device, *samp, NULL); *samp = VK_NULL_HANDLE; }
    if (*view) { g_vk.vkDestroyImageView(c->device, *view, NULL); *view = VK_NULL_HANDLE; }
    if (*img)  { g_vk.vkDestroyImage(c->device, *img, NULL); *img = VK_NULL_HANDLE; }
    if (*mem)  { g_vk.vkFreeMemory(c->device, *mem, NULL); *mem = VK_NULL_HANDLE; }
}

static void vl_sol_outdoor_destroy_uvs(VLContext* c, VLSolarisState* s) {
    if (s->patch_uv_buf) { g_vk.vkDestroyBuffer(c->device, s->patch_uv_buf, NULL); s->patch_uv_buf = VK_NULL_HANDLE; }
    if (s->patch_uv_mem) { g_vk.vkFreeMemory(c->device, s->patch_uv_mem, NULL); s->patch_uv_mem = VK_NULL_HANDLE; }
    s->patch_uv_size = 0u;
    s->has_uvs = 0;
}

static void vl_sol_outdoor_cleanup(VLContext* c, VLSolarisState* s) {
    vl_sol_outdoor_destroy_uvs(c, s);
    vl_sol_outdoor_destroy_tex(c, &s->tex_arr_img, &s->tex_arr_mem, &s->tex_arr_view, &s->tex_arr_samp);
    vl_sol_outdoor_destroy_tex(c, &s->dummy_tex_img, &s->dummy_tex_mem, &s->dummy_tex_view, &s->dummy_tex_samp);
    if (s->sh_fb)        { g_vk.vkDestroyFramebuffer(c->device, s->sh_fb, NULL); s->sh_fb = VK_NULL_HANDLE; }
    if (s->sh_pipe)      { g_vk.vkDestroyPipeline(c->device, s->sh_pipe, NULL); s->sh_pipe = VK_NULL_HANDLE; }
    if (s->sh_vert_mod)  { g_vk.vkDestroyShaderModule(c->device, s->sh_vert_mod, NULL); s->sh_vert_mod = VK_NULL_HANDLE; }
    if (s->sh_frag_mod)  { g_vk.vkDestroyShaderModule(c->device, s->sh_frag_mod, NULL); s->sh_frag_mod = VK_NULL_HANDLE; }
    if (s->sh_rp)        { g_vk.vkDestroyRenderPass(c->device, s->sh_rp, NULL); s->sh_rp = VK_NULL_HANDLE; }
    vl_sol_outdoor_destroy_tex(c, &s->sh_z_img, &s->sh_z_mem, &s->sh_z_view, &s->sh_samp);
    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        vl_destroy_buffer(c->device, &s->out_ubo_buf[f]);
    }
    s->has_tex_arr = 0;
    s->has_shadow_pipe = 0;
    s->has_shadow_target = 0;
    s->has_outdoor_res = 0;
    s->has_user_outdoor_ubo = 0;
}

static int vl_sol_upload_2d_array_internal(VLContext* c, uint32_t w, uint32_t h, uint32_t layers,
                                           const uint8_t* rgba, uint32_t byte_len,
                                           VkImage* out_img, VkDeviceMemory* out_mem,
                                           VkImageView* out_view, VkSampler* out_samp) {
    uint64_t need = (uint64_t)w * (uint64_t)h * (uint64_t)layers * 4ULL;
    if (w == 0u || h == 0u || layers == 0u || w > VL_SOL_MAX_TEX_DIM || h > VL_SOL_MAX_TEX_DIM ||
        layers > VL_SOL_MAX_TEX_LAYERS || !rgba || (uint64_t)byte_len < need) {
        vl_set_err("solaris invalid Texture2DArray arguments");
        return VL_VK_ERR_INVALID_ARG;
    }

    VLBuffer staging = {0};
    int rc = vl_ensure_buffer(c, &staging, (VkDeviceSize)need, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(staging.mapped, rgba, (size_t)need);

    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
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
    if (g_vk.vkCreateImage(c->device, &ici, NULL, out_img) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_set_err("solaris tex array vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, *out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0u);
    if (mt < 0) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, out_mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, *out_img, *out_mem, 0u) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);

    VkImageMemoryBarrier b0 = {0};
    b0.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b0.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b0.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b0.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b0.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.image = *out_img;
    b0.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = 1u;
    b0.subresourceRange.layerCount = layers;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              0u, 0u, NULL, 0u, NULL, 1u, &b0);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bic.imageSubresource.layerCount = layers;
    bic.imageExtent.width = w;
    bic.imageExtent.height = h;
    bic.imageExtent.depth = 1u;
    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, staging.buf, *out_img, VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier b1 = b0;
    b1.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    b1.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b1.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              0u, 0u, NULL, 0u, NULL, 1u, &b1);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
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
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
        return VL_VK_ERR_DEVICE_LOST;
    }
    vl_destroy_buffer(c->device, &staging);

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = *out_img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    ivci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = layers;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, out_view) != VK_SUCCESS) {
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
        return VL_VK_ERR_INTERNAL;
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
    sci.maxLod = 1.0f;
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, out_samp) != VK_SUCCESS) {
        vl_sol_outdoor_destroy_tex(c, out_img, out_mem, out_view, out_samp);
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_sol_ensure_outdoor_resources(VLContext* c, VLSolarisState* s) {
    if (s->has_outdoor_res && s->has_shadow_target) return VL_VK_OK;
    int rc;

    if (!s->dummy_tex_view) {
        const uint8_t white4[4] = { 255u, 255u, 255u, 255u };
        if ((rc = vl_sol_upload_2d_array_internal(c, 1u, 1u, 1u, white4, 4u,
                                                  &s->dummy_tex_img, &s->dummy_tex_mem,
                                                  &s->dummy_tex_view, &s->dummy_tex_samp)) != VL_VK_OK) {
            return rc;
        }
    }

    if (!s->patch_uv_buf) {
        float dummy_uv[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, -1.0f, 0.0f };
        VLBuffer staging = {0};
        if ((rc = vl_ensure_buffer(c, &staging, sizeof(dummy_uv), VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) != VL_VK_OK) return rc;
        memcpy(staging.mapped, dummy_uv, sizeof(dummy_uv));
        rc = vl_s3d_create_devlocal_buf(c, sizeof(dummy_uv),
                                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                        &s->patch_uv_buf, &s->patch_uv_mem);
        if (rc != VL_VK_OK) { vl_destroy_buffer(c->device, &staging); return rc; }
        g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
        g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);
        VLAeBufferCopy reg = { 0, 0, sizeof(dummy_uv) };
        s->fn_copy_buf(c->cmd_buf, staging.buf, s->patch_uv_buf, 1u, &reg);
        g_vk.vkEndCommandBuffer(c->cmd_buf);
        g_vk.vkResetFences(c->device, 1u, &c->fence);
        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &c->cmd_buf;
        g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence);
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL);
        vl_destroy_buffer(c->device, &staging);
        s->patch_uv_size = sizeof(dummy_uv);
    }

    for (uint32_t f = 0u; f < VL_SOL_FRAMES; f++) {
        if ((rc = vl_ensure_buffer(c, &s->out_ubo_buf[f], VL_SOL_OUTDOOR_UBO_SIZE,
                                   VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) {
            return rc;
        }
        memset(s->out_ubo_buf[f].mapped, 0, VL_SOL_OUTDOOR_UBO_SIZE);
    }

    if (!s->has_shadow_target) {
        if ((rc = vl_sol_create_img2d(c, VL_SOL_SHADOW_SIZE, VL_SOL_SHADOW_SIZE, VK_FORMAT_D32_SFLOAT,
                                      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                      VK_IMAGE_ASPECT_DEPTH_BIT,
                                      &s->sh_z_img, &s->sh_z_mem, &s->sh_z_view)) != VL_VK_OK) {
            return rc;
        }
        /* Transition shadow map to SHADER_READ_ONLY immediately so binding is valid when flags == 0. */
        g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
        VkCommandBufferBeginInfo bi = {0};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
        g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);
        VkImageMemoryBarrier sb = {0};
        sb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        sb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        sb.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        sb.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
        sb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        sb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        sb.image = s->sh_z_img;
        sb.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        sb.subresourceRange.levelCount = 1u;
        sb.subresourceRange.layerCount = 1u;
        g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                  VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &sb);
        g_vk.vkEndCommandBuffer(c->cmd_buf);
        g_vk.vkResetFences(c->device, 1u, &c->fence);
        VkSubmitInfo si = {0};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1u;
        si.pCommandBuffers = &c->cmd_buf;
        g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence);
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL);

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
        if (g_vk.vkCreateSampler(c->device, &sci, NULL, &s->sh_samp) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }

        VkAttachmentDescription att = {0};
        att.format = VK_FORMAT_D32_SFLOAT;
        att.samples = VK_SAMPLE_COUNT_1_BIT;
        att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
        VkAttachmentReference dep_ref = { 0u, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
        VkSubpassDescription sub = {0};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.pDepthStencilAttachment = &dep_ref;
        VkSubpassDependency deps[2];
        memset(deps, 0, sizeof(deps));
        deps[0].srcSubpass = VK_SUBPASS_EXTERNAL; deps[0].dstSubpass = 0u;
        deps[0].srcStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
        deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATT_WRITE;
        deps[1].srcSubpass = 0u; deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
        deps[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT;
        deps[1].dstStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
        deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATT_WRITE;
        deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        VkRenderPassCreateInfo rpci = {0};
        rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        rpci.attachmentCount = 1u; rpci.pAttachments = &att;
        rpci.subpassCount = 1u; rpci.pSubpasses = &sub;
        rpci.dependencyCount = 2u; rpci.pDependencies = deps;
        if (g_vk.vkCreateRenderPass(c->device, &rpci, NULL, &s->sh_rp) != VK_SUCCESS) {
            return VL_VK_ERR_PIPELINE;
        }
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = s->sh_rp;
        fbci.attachmentCount = 1u; fbci.pAttachments = &s->sh_z_view;
        fbci.width = VL_SOL_SHADOW_SIZE; fbci.height = VL_SOL_SHADOW_SIZE; fbci.layers = 1u;
        if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &s->sh_fb) != VK_SUCCESS) {
            return VL_VK_ERR_INTERNAL;
        }
        s->has_shadow_target = 1;
    }

    s->has_outdoor_res = 1;
    return VL_VK_OK;
}

static int vl_sol_make_shadow_pipe(VLContext* c, VLSolarisState* s,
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
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vm; stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fm; stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1u; vp.scissorCount = 1u;
    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.depthBiasEnable = VK_TRUE;
    rs.depthBiasConstantFactor = 1.5f;
    rs.depthBiasSlopeFactor = 1.75f;
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2u; dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2u; gpci.pStages = stages;
    gpci.pVertexInputState = &vi; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb; gpci.pDynamicState = &dyn;
    gpci.layout = s->hw_layout; gpci.renderPass = s->sh_rp; gpci.subpass = 0u;
    VkPipeline pipe = VK_NULL_HANDLE;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &gpci, NULL, &pipe) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, vm, NULL);
        g_vk.vkDestroyShaderModule(c->device, fm, NULL);
        vl_set_err("solaris shadow vkCreateGraphicsPipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    *out_vm = vm; *out_fm = fm; *out_pipe = pipe;
    return VL_VK_OK;
}

static void vl_sol_build_auto_light_vp(const uint8_t* ubo_256b, float out_m16[16]) {
    float eye[3], ahead[3], sun[3], player[3];
    memcpy(eye, ubo_256b + 16u, 12u);
    memcpy(ahead, ubo_256b + 64u, 12u);
    memcpy(sun, ubo_256b + 80u, 12u);
    memcpy(player, ubo_256b + 96u, 12u);

    float sl = sqrtf(sun[0]*sun[0] + sun[1]*sun[1] + sun[2]*sun[2]);
    if (sl < 1e-4f) { sun[0] = 0.45f; sun[1] = 0.78f; sun[2] = 0.42f; sl = sqrtf(sun[0]*sun[0] + sun[1]*sun[1] + sun[2]*sun[2]); }
    float sd[3] = { sun[0]/sl, sun[1]/sl, sun[2]/sl };
    float pl2 = player[0]*player[0] + player[1]*player[1] + player[2]*player[2];
    float center[3];
    if (pl2 > 1e-4f) {
        center[0] = player[0]; center[1] = player[1]; center[2] = player[2];
    } else {
        center[0] = eye[0] + ahead[0] * 14.0f;
        center[1] = eye[1] + ahead[1] * 14.0f;
        center[2] = eye[2] + ahead[2] * 14.0f;
    }
    float leye[3] = { center[0] + sd[0]*45.0f, center[1] + sd[1]*45.0f, center[2] + sd[2]*45.0f };
    float f[3] = { -sd[0], -sd[1], -sd[2] };
    float wup[3] = { 0.0f, 1.0f, 0.0f };
    if (fabsf(f[1]) > 0.92f) { wup[0] = 0.0f; wup[1] = 0.0f; wup[2] = 1.0f; }
    float r[3] = { f[1]*wup[2] - f[2]*wup[1], f[2]*wup[0] - f[0]*wup[2], f[0]*wup[1] - f[1]*wup[0] };
    float rl = sqrtf(r[0]*r[0] + r[1]*r[1] + r[2]*r[2]);
    if (rl < 1e-5f) rl = 1.0f;
    r[0] /= rl; r[1] /= rl; r[2] /= rl;
    float u[3] = { r[1]*f[2] - r[2]*f[1], r[2]*f[0] - r[0]*f[2], r[0]*f[1] - r[1]*f[0] };
    float half = 28.0f, zn = 1.0f, zf = 120.0f, dz = zf - zn;
    float er = leye[0]*r[0] + leye[1]*r[1] + leye[2]*r[2];
    float eu = leye[0]*u[0] + leye[1]*u[1] + leye[2]*u[2];
    float ef = leye[0]*f[0] + leye[1]*f[1] + leye[2]*f[2];
    out_m16[0]  = r[0]/half;  out_m16[1]  = -u[0]/half; out_m16[2]  = f[0]/dz;  out_m16[3]  = 0.0f;
    out_m16[4]  = r[1]/half;  out_m16[5]  = -u[1]/half; out_m16[6]  = f[1]/dz;  out_m16[7]  = 0.0f;
    out_m16[8]  = r[2]/half;  out_m16[9]  = -u[2]/half; out_m16[10] = f[2]/dz;  out_m16[11] = 0.0f;
    out_m16[12] = -er/half;   out_m16[13] = eu/half;    out_m16[14] = (-ef - zn)/dz; out_m16[15] = 1.0f;
}

static void vl_sol_upload_outdoor_ubo(VLSolarisState* s, uint32_t slot, const uint8_t* ubo_256b) {
    uint8_t buf[VL_SOL_OUTDOOR_UBO_SIZE];
    if (s->has_user_outdoor_ubo) {
        memcpy(buf, s->user_outdoor_ubo, VL_SOL_OUTDOOR_UBO_SIZE);
    } else {
        memset(buf, 0, sizeof(buf));
        float lvp[16];
        vl_sol_build_auto_light_vp(ubo_256b, lvp);
        memcpy(buf, lvp, 64u);
        float sh_p[4] = { 0.0025f, 1.0f / (float)VL_SOL_SHADOW_SIZE, 1.0f / (float)VL_SOL_SHADOW_SIZE, 0.85f };
        memcpy(buf + 64u, sh_p, 16u);
        float fog_p[4] = { 0.5f, 1.0f, 8.0f, 0.0f };
        memcpy(buf + 80u, fog_p, 16u);
        float ibl_p[4] = { 0.14f, 0.17f, 0.10f, 0.72f };
        memcpy(buf + 96u, ibl_p, 16u);
    }
    uint32_t flags[4];
    memcpy(flags, buf + 112u, 16u);
    if (!s->has_user_outdoor_ubo) flags[1] = s->has_shadow_pipe ? 1u : 0u;
    if (!s->has_shadow_pipe) flags[1] = 0u;
    flags[2] = s->has_tex_arr ? 1u : 0u;
    flags[3] = s->has_uvs ? 1u : 0u;
    memcpy(buf + 112u, flags, 16u);
    memcpy(s->out_ubo_buf[slot].mapped, buf, VL_SOL_OUTDOOR_UBO_SIZE);
}

static void vl_sol_record_shadow_pass(VLSolarisState* s, VkCommandBuffer cmd, uint32_t slot,
                                      uint32_t dot_draw, uint32_t hw_draw_off, uint32_t hw_draw_cnt,
                                      uint32_t ubo_flags) {
    if ((ubo_flags & 1u) == 0u || !s->has_shadow_pipe || !s->has_shadow_target) return;
    VkClearValue cv = {0};
    cv.depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = s->sh_rp;
    rpbi.framebuffer = s->sh_fb;
    rpbi.renderArea.extent.width = VL_SOL_SHADOW_SIZE;
    rpbi.renderArea.extent.height = VL_SOL_SHADOW_SIZE;
    rpbi.clearValueCount = 1u;
    rpbi.pClearValues = &cv;
    g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0u);
    VkViewport vp = { 0.0f, 0.0f, (float)VL_SOL_SHADOW_SIZE, (float)VL_SOL_SHADOW_SIZE, 0.0f, 1.0f };
    VkRect2D sc = { { 0, 0 }, { VL_SOL_SHADOW_SIZE, VL_SOL_SHADOW_SIZE } };
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->sh_pipe);
    g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
    g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->hw_layout, 0u, 1u, &s->hw_ds[slot], 0u, NULL);
    if (hw_draw_cnt > 0u) {
        uint32_t pc[2] = { 0u, hw_draw_off };
        g_vk.vkCmdPushConstants(cmd, s->hw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, VL_SOL_PUSH_SIZE, pc);
        g_vk.vkCmdDraw(cmd, VL_SOL_HW_VERTS_PER_PATCH, hw_draw_cnt, 0u, 0u);
    }
    if (dot_draw > 0u) {
        uint32_t pc[2] = { 0u, 0u };
        g_vk.vkCmdPushConstants(cmd, s->hw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, VL_SOL_PUSH_SIZE, pc);
        g_vk.vkCmdDraw(cmd, VL_SOL_HW_VERTS_PER_PATCH, dot_draw, 0u, 0u);
    }
    g_vk.vkCmdEndRenderPass(cmd);
}

int32_t vl_vk_solaris_set_shadow_pipelines(uint64_t handle,
                                           const uint8_t* sh_vert_spv, uint32_t sh_vert_len,
                                           const uint8_t* sh_frag_spv, uint32_t sh_frag_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!sh_vert_spv || sh_vert_len < 20u || !sh_frag_spv || sh_frag_len < 20u) return VL_VK_ERR_INVALID_ARG;
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);
    int rc;
    if ((rc = vl_sol_ensure_descriptors(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_sync(c, s)) != VL_VK_OK) return rc;
    if ((rc = vl_sol_ensure_outdoor_resources(c, s)) != VL_VK_OK) return rc;
    VkShaderModule vm = 0, fm = 0;
    VkPipeline p = 0;
    if ((rc = vl_sol_make_shadow_pipe(c, s, sh_vert_spv, sh_vert_len, sh_frag_spv, sh_frag_len, &vm, &fm, &p)) != VL_VK_OK) return rc;
    if (s->sh_pipe)     g_vk.vkDestroyPipeline(c->device, s->sh_pipe, NULL);
    if (s->sh_vert_mod) g_vk.vkDestroyShaderModule(c->device, s->sh_vert_mod, NULL);
    if (s->sh_frag_mod) g_vk.vkDestroyShaderModule(c->device, s->sh_frag_mod, NULL);
    s->sh_vert_mod = vm; s->sh_frag_mod = fm; s->sh_pipe = p;
    s->has_shadow_pipe = 1;
    vl_sol_update_desc_sets(c, s);
    return VL_VK_OK;
}

int32_t vl_vk_solaris_upload_patch_uvs(uint64_t handle, const float* uv_f32, uint32_t float_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!uv_f32 || float_len < VL_SOL_PATCH_UV_STRIDE || float_len > VL_SOL_MAX_UV_FLOATS) {
        vl_set_err("solaris invalid patch_uvs length");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);
    int rc = vl_sol_ensure_outdoor_resources(c, s);
    if (rc != VL_VK_OK) return rc;
    vl_sol_outdoor_destroy_uvs(c, s);

    VkDeviceSize byte_size = (VkDeviceSize)((uint64_t)float_len * sizeof(float));
    VLBuffer staging = {0};
    if ((rc = vl_ensure_buffer(c, &staging, byte_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) != VL_VK_OK) return rc;
    memcpy(staging.mapped, uv_f32, (size_t)byte_size);
    rc = vl_s3d_create_devlocal_buf(c, byte_size,
                                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                    &s->patch_uv_buf, &s->patch_uv_mem);
    if (rc != VL_VK_OK) { vl_destroy_buffer(c->device, &staging); return rc; }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &bi);
    VLAeBufferCopy reg = { 0, 0, byte_size };
    s->fn_copy_buf(c->cmd_buf, staging.buf, s->patch_uv_buf, 1u, &reg);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              0u, 1u, &mb, 0u, NULL, 0u, NULL);
    g_vk.vkEndCommandBuffer(c->cmd_buf);
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u; si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &staging);
        vl_sol_outdoor_destroy_uvs(c, s);
        return VL_VK_ERR_DEVICE_LOST;
    }
    vl_destroy_buffer(c->device, &staging);
    s->patch_uv_size = byte_size;
    s->has_uvs = 1;
    vl_sol_update_desc_sets(c, s);
    return VL_VK_OK;
}

int32_t vl_vk_solaris_upload_texture_array(uint64_t handle,
                                           uint32_t width, uint32_t height, uint32_t layers,
                                           const uint8_t* rgba_pixels, uint32_t byte_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    vl_sol_load_fns(c, s);
    g_vk.vkDeviceWaitIdle(c->device);
    VkImage img = 0; VkDeviceMemory mem = 0; VkImageView view = 0; VkSampler samp = 0;
    int rc = vl_sol_upload_2d_array_internal(c, width, height, layers, rgba_pixels, byte_len,
                                             &img, &mem, &view, &samp);
    if (rc != VL_VK_OK) return rc;
    vl_sol_outdoor_destroy_tex(c, &s->tex_arr_img, &s->tex_arr_mem, &s->tex_arr_view, &s->tex_arr_samp);
    s->tex_arr_img = img; s->tex_arr_mem = mem; s->tex_arr_view = view; s->tex_arr_samp = samp;
    s->has_tex_arr = 1;
    vl_sol_update_desc_sets(c, s);
    return VL_VK_OK;
}

int32_t vl_vk_solaris_set_outdoor_params(uint64_t handle, const uint8_t* params_128b, uint32_t byte_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!params_128b || byte_len < VL_SOL_OUTDOOR_UBO_SIZE) return VL_VK_ERR_INVALID_ARG;
    VLSolarisState* s = vl_sol_state(c);
    if (!s) return VL_VK_ERR_OUT_OF_MEMORY;
    memcpy(s->user_outdoor_ubo, params_128b, VL_SOL_OUTDOOR_UBO_SIZE);
    s->has_user_outdoor_ubo = 1;
    return VL_VK_OK;
}
