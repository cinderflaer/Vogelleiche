/*
 * vl_vulkan_aaa_pipeline.inc - AAA HDR16F Atmosphere + 4-Mip Karis Bloom + ColorGrading/AgX/ACES/FXAA
 *                              Composite Pipeline & Generic GPU Screenshot Readback.
 *
 * Included by vl_vulkan.c. Keeps vl_vulkan.c modular (strictly <= 2000 LOC per file).
 */

#ifndef VL_VK_ERR_INVALID_SPIRV
#define VL_VK_ERR_INVALID_SPIRV VL_VK_ERR_SPIRV_INVALID
#endif
#ifndef VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
#define VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL VK_IMAGE_LAYOUT_COLOR_ATTACHMENT
#endif
#ifndef VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
#define VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL VK_IMAGE_LAYOUT_SHADER_READ_ONLY
#endif
#ifndef VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
#define VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL VK_IMAGE_LAYOUT_TRANSFER_SRC
#endif
#ifndef VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
#define VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE
#endif
#ifndef VK_ACCESS_COLOR_ATTACHMENT_READ_BIT
#define VK_ACCESS_COLOR_ATTACHMENT_READ_BIT 0x00000080u
#endif
#ifndef VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
#define VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI
#endif
#ifndef VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO
#define VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI
#endif

#ifndef VK_SUBPASS_CONTENTS_INLINE
#define VK_SUBPASS_CONTENTS_INLINE 0
#endif

#define VL_AAA_BLOOM_MIPS 4u

typedef struct {
    VkImage        img;
    VkDeviceMemory mem;
    VkImageView    view;
    VkFramebuffer  fb;
    uint32_t       w;
    uint32_t       h;
} VLAaaTarget;

typedef struct {
    int                   initialized;
    int                   pipelines_ready;
    int                   has_rendered;
    uint32_t              w;
    uint32_t              h;
    VkSampler             lin_sampler;
    VkRenderPass          hdr_clear_rp;
    VkRenderPass          hdr_load_rp;
    VkRenderPass          sdr_rp;
    VLAaaTarget           hdr;
    VLAaaTarget           bloom[VL_AAA_BLOOM_MIPS];
    VLAaaTarget           sdr;
    VkDescriptorPool      pool;
    VkDescriptorSetLayout atmo_dsl;
    VkDescriptorSetLayout bloom_dsl;
    VkDescriptorSetLayout post_dsl;
    VkPipelineLayout      atmo_pl;
    VkPipelineLayout      bloom_pl;
    VkPipelineLayout      post_pl;
    VkPipeline            atmo_pipe;
    VkPipeline            bloom_down_pipe;
    VkPipeline            bloom_up_pipe;
    VkPipeline            post_pipe;
    VkDescriptorSet       atmo_ds;
    VkDescriptorSet       down_ds[VL_AAA_BLOOM_MIPS];
    VkDescriptorSet       up_ds[VL_AAA_BLOOM_MIPS - 1u];
    VkDescriptorSet       post_ds;
    VLBuffer              atmo_ubo;
    VLBuffer              down_ubo[VL_AAA_BLOOM_MIPS];
    VLBuffer              up_ubo[VL_AAA_BLOOM_MIPS - 1u];
    VLBuffer              post_ubo;
} VLAaaState;

static VLAaaState g_aaa_state[VL_MAX_CONTEXTS];

static VLAaaState* vl_aaa_get_state(VLContext* c) {
    ptrdiff_t idx = c - g_ctxs;
    if (idx < 0 || idx >= VL_MAX_CONTEXTS) return NULL;
    return &g_aaa_state[idx];
}

static void vl_aaa_destroy_target(VkDevice dev, VLAaaTarget* t) {
    if (t->fb)   { g_vk.vkDestroyFramebuffer(dev, t->fb, NULL); t->fb = VK_NULL_HANDLE; }
    if (t->view) { g_vk.vkDestroyImageView(dev, t->view, NULL); t->view = VK_NULL_HANDLE; }
    if (t->img)  { g_vk.vkDestroyImage(dev, t->img, NULL); t->img = VK_NULL_HANDLE; }
    if (t->mem)  { g_vk.vkFreeMemory(dev, t->mem, NULL); t->mem = VK_NULL_HANDLE; }
    t->w = 0;
    t->h = 0;
}

static void vl_cleanup_aaa_slot(VLContext* c) {
    VLAaaState* st = vl_aaa_get_state(c);
    if (!st || !st->initialized) return;
    if (c->device) {
        g_vk.vkDeviceWaitIdle(c->device);
        if (st->atmo_pipe)       g_vk.vkDestroyPipeline(c->device, st->atmo_pipe, NULL);
        if (st->bloom_down_pipe) g_vk.vkDestroyPipeline(c->device, st->bloom_down_pipe, NULL);
        if (st->bloom_up_pipe)   g_vk.vkDestroyPipeline(c->device, st->bloom_up_pipe, NULL);
        if (st->post_pipe)       g_vk.vkDestroyPipeline(c->device, st->post_pipe, NULL);
        if (st->atmo_pl)         g_vk.vkDestroyPipelineLayout(c->device, st->atmo_pl, NULL);
        if (st->bloom_pl)        g_vk.vkDestroyPipelineLayout(c->device, st->bloom_pl, NULL);
        if (st->post_pl)         g_vk.vkDestroyPipelineLayout(c->device, st->post_pl, NULL);
        if (st->atmo_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->atmo_dsl, NULL);
        if (st->bloom_dsl)       g_vk.vkDestroyDescriptorSetLayout(c->device, st->bloom_dsl, NULL);
        if (st->post_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->post_dsl, NULL);
        if (st->pool)            g_vk.vkDestroyDescriptorPool(c->device, st->pool, NULL);
        vl_aaa_destroy_target(c->device, &st->hdr);
        for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS; i++) {
            vl_aaa_destroy_target(c->device, &st->bloom[i]);
            vl_destroy_buffer(c->device, &st->down_ubo[i]);
        }
        for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
            vl_destroy_buffer(c->device, &st->up_ubo[i]);
        }
        vl_aaa_destroy_target(c->device, &st->sdr);
        vl_destroy_buffer(c->device, &st->atmo_ubo);
        vl_destroy_buffer(c->device, &st->post_ubo);
        if (st->hdr_clear_rp) g_vk.vkDestroyRenderPass(c->device, st->hdr_clear_rp, NULL);
        if (st->hdr_load_rp)  g_vk.vkDestroyRenderPass(c->device, st->hdr_load_rp, NULL);
        if (st->sdr_rp)       g_vk.vkDestroyRenderPass(c->device, st->sdr_rp, NULL);
        if (st->lin_sampler)  g_vk.vkDestroySampler(c->device, st->lin_sampler, NULL);
    }
    memset(st, 0, sizeof(*st));
}

static int vl_aaa_create_rp(VLContext* c, uint32_t fmt, uint32_t load_op,
                            uint32_t init_layout, uint32_t final_layout,
                            VkRenderPass* out_rp) {
    VkAttachmentDescription att = {0};
    att.format = fmt;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = load_op;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = init_layout;
    att.finalLayout = final_layout;

    VkAttachmentReference ref = { 0u, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1u;
    sub.pColorAttachments = &ref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1u;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1u;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2u;
    rpci.pDependencies = deps;

    if (g_vk.vkCreateRenderPass(c->device, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("aaa vkCreateRenderPass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_aaa_create_target(VLContext* c, uint32_t w, uint32_t h, uint32_t fmt,
                                VkFlags usage, VkRenderPass rp, VLAaaTarget* t) {
    if (w < 1u) w = 1u;
    if (h < 1u) h = 1u;
    int rc = vl_create_image_2d(c, w, h, fmt, usage, VK_IMAGE_ASPECT_COLOR_BIT,
                                &t->img, &t->mem, &t->view);
    if (rc != VL_VK_OK) return rc;
    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = rp;
    fbci.attachmentCount = 1u;
    fbci.pAttachments = &t->view;
    fbci.width = w;
    fbci.height = h;
    fbci.layers = 1u;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &t->fb) != VK_SUCCESS) {
        vl_aaa_destroy_target(c->device, t);
        vl_set_err("aaa vkCreateFramebuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    t->w = w;
    t->h = h;
    return VL_VK_OK;
}

static int vl_aaa_create_fs_pipe(VLContext* c, VkShaderModule vs, const uint8_t* fs_spv,
                                 uint32_t fs_len, VkPipelineLayout pl, VkRenderPass rp,
                                 int additive_blend, VkPipeline* out_pipe) {
    if (!fs_spv || fs_len < 20u || (fs_len & 3u) != 0u) {
        vl_set_err("aaa invalid fragment SPIR-V");
        return VL_VK_ERR_INVALID_SPIRV;
    }
    VkShaderModuleCreateInfo smci = {0};
    smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smci.codeSize = fs_len;
    smci.pCode = (const uint32_t*)fs_spv;
    VkShaderModule fs = VK_NULL_HANDLE;
    if (g_vk.vkCreateShaderModule(c->device, &smci, NULL, &fs) != VK_SUCCESS) {
        vl_set_err("aaa vkCreateShaderModule(fs) failed");
        return VL_VK_ERR_INVALID_SPIRV;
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
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState cb_att = {0};
    cb_att.colorWriteMask = 0xFu;
    if (additive_blend) {
        cb_att.blendEnable = VK_TRUE;
        cb_att.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.colorBlendOp = VK_BLEND_OP_ADD;
        cb_att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        cb_att.alphaBlendOp = VK_BLEND_OP_ADD;
    }

    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1u;
    cb.pAttachments = &cb_att;

    VkGraphicsPipelineCreateInfo pci = {0};
    pci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pci.stageCount = 2u;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vps;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = pl;
    pci.renderPass = rp;
    pci.subpass = 0u;

    VkResult res = g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &pci, NULL, out_pipe);
    g_vk.vkDestroyShaderModule(c->device, fs, NULL);
    if (res != VK_SUCCESS) {
        vl_set_err("aaa vkCreateGraphicsPipelines failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static void vl_aaa_write_ubo_tex_samp(VLContext* c, VkDescriptorSet ds, VkBuffer ubo,
                                      uint32_t ubo_sz, VkImageView tex_view, VkSampler samp) {
    VkDescriptorBufferInfo bi = { ubo, 0, ubo_sz };
    VkDescriptorImageInfo ti = { VK_NULL_HANDLE, tex_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo si = { samp, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
    VkWriteDescriptorSet w[3];
    memset(w, 0, sizeof(w));
    w[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[0].dstSet = ds;
    w[0].dstBinding = 0u;
    w[0].descriptorCount = 1u;
    w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    w[0].pBufferInfo = &bi;
    w[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[1].dstSet = ds;
    w[1].dstBinding = 1u;
    w[1].descriptorCount = 1u;
    w[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    w[1].pImageInfo = &ti;
    w[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[2].dstSet = ds;
    w[2].dstBinding = 2u;
    w[2].descriptorCount = 1u;
    w[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    w[2].pImageInfo = &si;
    g_vk.vkUpdateDescriptorSets(c->device, 3u, w, 0u, NULL);
}

static void vl_aaa_write_post_ds(VLContext* c, VLAaaState* st) {
    VkDescriptorBufferInfo bi = { st->post_ubo.buf, 0, 128u };
    VkDescriptorImageInfo ti0 = { VK_NULL_HANDLE, st->hdr.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo ti1 = { VK_NULL_HANDLE, st->bloom[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    VkDescriptorImageInfo si = { st->lin_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED };
    VkWriteDescriptorSet w[4];
    memset(w, 0, sizeof(w));
    w[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[0].dstSet = st->post_ds;
    w[0].dstBinding = 0u;
    w[0].descriptorCount = 1u;
    w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    w[0].pBufferInfo = &bi;
    w[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[1].dstSet = st->post_ds;
    w[1].dstBinding = 1u;
    w[1].descriptorCount = 1u;
    w[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    w[1].pImageInfo = &ti0;
    w[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[2].dstSet = st->post_ds;
    w[2].dstBinding = 2u;
    w[2].descriptorCount = 1u;
    w[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    w[2].pImageInfo = &ti1;
    w[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w[3].dstSet = st->post_ds;
    w[3].dstBinding = 3u;
    w[3].descriptorCount = 1u;
    w[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
    w[3].pImageInfo = &si;
    g_vk.vkUpdateDescriptorSets(c->device, 4u, w, 0u, NULL);
}

static int vl_aaa_ensure_resources(VLContext* c, VLAaaState* st) {
    if (st->initialized && st->w == c->width && st->h == c->height) return VL_VK_OK;
    if (st->initialized) {
        vl_cleanup_aaa_slot(c);
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.maxLod = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &st->lin_sampler) != VK_SUCCESS) {
        vl_set_err("aaa vkCreateSampler failed");
        return VL_VK_ERR_INTERNAL;
    }

    int rc = vl_aaa_create_rp(c, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_CLEAR,
                              VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                              &st->hdr_clear_rp);
    if (rc != VL_VK_OK) return rc;
    rc = vl_aaa_create_rp(c, VK_FORMAT_R16G16B16A16_SFLOAT, VK_ATTACHMENT_LOAD_OP_LOAD,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                          &st->hdr_load_rp);
    if (rc != VL_VK_OK) return rc;
    rc = vl_aaa_create_rp(c, VK_FORMAT_R8G8B8A8_UNORM, VK_ATTACHMENT_LOAD_OP_CLEAR,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          &st->sdr_rp);
    if (rc != VL_VK_OK) return rc;

    VkFlags hdr_use = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    rc = vl_aaa_create_target(c, c->width, c->height, VK_FORMAT_R16G16B16A16_SFLOAT,
                              hdr_use, st->hdr_clear_rp, &st->hdr);
    if (rc != VL_VK_OK) return rc;

    uint32_t mw = c->width;
    uint32_t mh = c->height;
    for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS; i++) {
        mw = mw > 1u ? (mw >> 1u) : 1u;
        mh = mh > 1u ? (mh >> 1u) : 1u;
        rc = vl_aaa_create_target(c, mw, mh, VK_FORMAT_R16G16B16A16_SFLOAT,
                                  hdr_use, st->hdr_clear_rp, &st->bloom[i]);
        if (rc != VL_VK_OK) return rc;
        rc = vl_ensure_buffer(c, &st->down_ubo[i], 256u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
    }
    for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
        rc = vl_ensure_buffer(c, &st->up_ubo[i], 256u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
    }
    rc = vl_ensure_buffer(c, &st->atmo_ubo, 256u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    rc = vl_ensure_buffer(c, &st->post_ubo, 256u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;

    VkFlags sdr_use = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    rc = vl_aaa_create_target(c, c->width, c->height, VK_FORMAT_R8G8B8A8_UNORM,
                              sdr_use, st->sdr_rp, &st->sdr);
    if (rc != VL_VK_OK) return rc;

    VkDescriptorPoolSize ps[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 16u },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  16u },
        { VK_DESCRIPTOR_TYPE_SAMPLER,        16u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 16u;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = ps;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &st->pool) != VK_SUCCESS) {
        vl_set_err("aaa vkCreateDescriptorPool failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkDescriptorSetLayoutBinding ab[1] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    VkDescriptorSetLayoutCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dci.bindingCount = 1u;
    dci.pBindings = ab;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->atmo_dsl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkDescriptorSetLayoutBinding bb[3] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 3u;
    dci.pBindings = bb;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->bloom_dsl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkDescriptorSetLayoutBinding pb[4] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_SAMPLER,        1u, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 4u;
    dci.pBindings = pb;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->post_dsl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &st->atmo_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &st->atmo_pl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    plci.pSetLayouts = &st->bloom_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &st->bloom_pl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    plci.pSetLayouts = &st->post_dsl;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &st->post_pl) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkDescriptorSetAllocateInfo ai = {0};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = st->pool;
    ai.descriptorSetCount = 1u;
    ai.pSetLayouts = &st->atmo_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->atmo_ds) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    ai.pSetLayouts = &st->bloom_dsl;
    for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS; i++) {
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->down_ds[i]) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    }
    for (uint32_t i = 0; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
        if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->up_ds[i]) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    }
    ai.pSetLayouts = &st->post_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->post_ds) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    /* Bind static descriptor targets */
    VkDescriptorBufferInfo abi = { st->atmo_ubo.buf, 0, 96u };
    VkWriteDescriptorSet aw = {0};
    aw.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    aw.dstSet = st->atmo_ds;
    aw.dstBinding = 0u;
    aw.descriptorCount = 1u;
    aw.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    aw.pBufferInfo = &abi;
    g_vk.vkUpdateDescriptorSets(c->device, 1u, &aw, 0u, NULL);

    vl_aaa_write_ubo_tex_samp(c, st->down_ds[0], st->down_ubo[0].buf, 32u, st->hdr.view, st->lin_sampler);
    for (uint32_t i = 1u; i < VL_AAA_BLOOM_MIPS; i++) {
        vl_aaa_write_ubo_tex_samp(c, st->down_ds[i], st->down_ubo[i].buf, 32u, st->bloom[i - 1u].view, st->lin_sampler);
    }
    for (uint32_t i = 0u; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
        uint32_t src_mip = (VL_AAA_BLOOM_MIPS - 1u) - i;
        vl_aaa_write_ubo_tex_samp(c, st->up_ds[i], st->up_ubo[i].buf, 16u, st->bloom[src_mip].view, st->lin_sampler);
    }
    vl_aaa_write_post_ds(c, st);

    st->w = c->width;
    st->h = c->height;
    st->initialized = 1;
    return VL_VK_OK;
}

int32_t vl_vk_aaa_init_pipelines(
    uint64_t handle,
    const uint8_t* fs_vert_spv, uint32_t fs_vert_len,
    const uint8_t* bloom_down_spv, uint32_t bloom_down_len,
    const uint8_t* bloom_up_spv, uint32_t bloom_up_len,
    const uint8_t* post_comp_spv, uint32_t post_comp_len,
    const uint8_t* atmo_sky_spv, uint32_t atmo_sky_len
) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLAaaState* st = vl_aaa_get_state(c);
    if (!st) return VL_VK_ERR_INVALID_HANDLE;

    int rc = vl_aaa_ensure_resources(c, st);
    if (rc != VL_VK_OK) return rc;

    if (!fs_vert_spv || fs_vert_len < 20u || (fs_vert_len & 3u) != 0u) {
        vl_set_err("aaa invalid vertex SPIR-V");
        return VL_VK_ERR_INVALID_SPIRV;
    }
    VkShaderModuleCreateInfo vs_ci = {0};
    vs_ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    vs_ci.codeSize = fs_vert_len;
    vs_ci.pCode = (const uint32_t*)fs_vert_spv;
    VkShaderModule vs = VK_NULL_HANDLE;
    if (g_vk.vkCreateShaderModule(c->device, &vs_ci, NULL, &vs) != VK_SUCCESS) {
        vl_set_err("aaa vkCreateShaderModule(vs) failed");
        return VL_VK_ERR_INVALID_SPIRV;
    }

    if (st->atmo_pipe)       { g_vk.vkDestroyPipeline(c->device, st->atmo_pipe, NULL); st->atmo_pipe = VK_NULL_HANDLE; }
    if (st->bloom_down_pipe) { g_vk.vkDestroyPipeline(c->device, st->bloom_down_pipe, NULL); st->bloom_down_pipe = VK_NULL_HANDLE; }
    if (st->bloom_up_pipe)   { g_vk.vkDestroyPipeline(c->device, st->bloom_up_pipe, NULL); st->bloom_up_pipe = VK_NULL_HANDLE; }
    if (st->post_pipe)       { g_vk.vkDestroyPipeline(c->device, st->post_pipe, NULL); st->post_pipe = VK_NULL_HANDLE; }

    rc = vl_aaa_create_fs_pipe(c, vs, atmo_sky_spv, atmo_sky_len, st->atmo_pl, st->hdr_clear_rp, 0, &st->atmo_pipe);
    if (rc == VL_VK_OK)
        rc = vl_aaa_create_fs_pipe(c, vs, bloom_down_spv, bloom_down_len, st->bloom_pl, st->hdr_clear_rp, 0, &st->bloom_down_pipe);
    if (rc == VL_VK_OK)
        rc = vl_aaa_create_fs_pipe(c, vs, bloom_up_spv, bloom_up_len, st->bloom_pl, st->hdr_load_rp, 1, &st->bloom_up_pipe);
    if (rc == VL_VK_OK)
        rc = vl_aaa_create_fs_pipe(c, vs, post_comp_spv, post_comp_len, st->post_pl, st->sdr_rp, 0, &st->post_pipe);

    g_vk.vkDestroyShaderModule(c->device, vs, NULL);
    if (rc != VL_VK_OK) return rc;
    st->pipelines_ready = 1;
    return VL_VK_OK;
}

static void vl_aaa_record_fs_pass(VkCommandBuffer cmd, VkRenderPass rp, VkFramebuffer fb,
                                  uint32_t w, uint32_t h, int clear_att,
                                  VkPipeline pipe, VkPipelineLayout pl, VkDescriptorSet ds) {
    VkClearValue cv = {{{ 0.0f, 0.0f, 0.0f, 1.0f }}};
    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = rp;
    rpbi.framebuffer = fb;
    rpbi.renderArea.extent.width = w;
    rpbi.renderArea.extent.height = h;
    rpbi.clearValueCount = clear_att ? 1u : 0u;
    rpbi.pClearValues = clear_att ? &cv : NULL;

    g_vk.vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp = { 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {w, h} };
    g_vk.vkCmdSetViewport(cmd, 0u, 1u, &vp);
    g_vk.vkCmdSetScissor(cmd, 0u, 1u, &sc);
    g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0u, 1u, &ds, 0u, NULL);
    g_vk.vkCmdDraw(cmd, 3u, 1u, 0u, 0u);
    g_vk.vkCmdEndRenderPass(cmd);
}

int32_t vl_vk_aaa_render_hdr_atmo_post(
    uint64_t handle,
    const uint8_t* atmo_ubo_96b, uint32_t atmo_len,
    const uint8_t* post_ubo_128b, uint32_t post_len,
    float bloom_threshold, float bloom_softness,
    uint8_t* out_rgba, uint32_t out_rgba_len,
    VLRenderStats* out_stats
) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLAaaState* st = vl_aaa_get_state(c);
    if (!st || !st->initialized || !st->pipelines_ready) {
        vl_set_err("aaa pipelines not initialized");
        return VL_VK_ERR_INTERNAL;
    }
    uint32_t expected = c->width * c->height * 4u;
    if (!out_rgba || out_rgba_len < expected || !atmo_ubo_96b || atmo_len < 96u || !post_ubo_128b || post_len < 128u) {
        vl_set_err("aaa invalid buffer size");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint64_t t0 = vl_now_us();
    memcpy(st->atmo_ubo.mapped, atmo_ubo_96b, 96u);

    /* Fill Bloom downsample UBOs */
    for (uint32_t i = 0u; i < VL_AAA_BLOOM_MIPS; i++) {
        uint32_t sw = (i == 0u) ? st->hdr.w : st->bloom[i - 1u].w;
        uint32_t sh = (i == 0u) ? st->hdr.h : st->bloom[i - 1u].h;
        float u[8] = {
            1.0f / (float)sw, 1.0f / (float)sh, bloom_threshold, bloom_softness,
            (i == 0u) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f
        };
        memcpy(st->down_ubo[i].mapped, u, sizeof(u));
    }
    /* Fill Bloom upsample UBOs */
    for (uint32_t i = 0u; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
        uint32_t src_mip = (VL_AAA_BLOOM_MIPS - 1u) - i;
        float u[4] = {
            1.0f / (float)st->bloom[src_mip].w, 1.0f / (float)st->bloom[src_mip].h, 1.25f, 0.85f
        };
        memcpy(st->up_ubo[i].mapped, u, sizeof(u));
    }
    /* Patch inv_w, inv_h into post UBO vec4 7 (.z, .w) */
    uint8_t post_copy[128];
    memcpy(post_copy, post_ubo_128b, 128u);
    float inv_w = 1.0f / (float)c->width;
    float inv_h = 1.0f / (float)c->height;
    memcpy(post_copy + 120u, &inv_w, 4u);
    memcpy(post_copy + 124u, &inv_h, 4u);
    memcpy(st->post_ubo.mapped, post_copy, 128u);

    int rc = vl_ensure_buffer(c, &c->readback_buf, expected, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbi = {0};
    cbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    /* Pass 1: Physically-Based Rayleigh + Mie Atmosphere into HDR16F */
    vl_aaa_record_fs_pass(c->cmd_buf, st->hdr_clear_rp, st->hdr.fb, st->hdr.w, st->hdr.h, 1,
                          st->atmo_pipe, st->atmo_pl, st->atmo_ds);

    /* Pass 2..5: 4-Level Karis Bloom Downsample */
    for (uint32_t i = 0u; i < VL_AAA_BLOOM_MIPS; i++) {
        vl_aaa_record_fs_pass(c->cmd_buf, st->hdr_clear_rp, st->bloom[i].fb,
                              st->bloom[i].w, st->bloom[i].h, 1,
                              st->bloom_down_pipe, st->bloom_pl, st->down_ds[i]);
    }
    /* Pass 6..8: 9-Tap Tent Filter Additive Upsample */
    for (uint32_t i = 0u; i < VL_AAA_BLOOM_MIPS - 1u; i++) {
        uint32_t dst_mip = (VL_AAA_BLOOM_MIPS - 2u) - i;
        vl_aaa_record_fs_pass(c->cmd_buf, st->hdr_load_rp, st->bloom[dst_mip].fb,
                              st->bloom[dst_mip].w, st->bloom[dst_mip].h, 0,
                              st->bloom_up_pipe, st->bloom_pl, st->up_ds[i]);
    }
    /* Pass 9: FXAA + Bloom + Full ColorGrading + AgX/ACES/Reinhard Tonemap Composite */
    vl_aaa_record_fs_pass(c->cmd_buf, st->sdr_rp, st->sdr.fb, st->sdr.w, st->sdr.h, 1,
                          st->post_pipe, st->post_pl, st->post_ds);

    VkBufferImageCopy reg = {0};
    reg.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    reg.imageSubresource.layerCount = 1u;
    reg.imageExtent.width = st->sdr.w;
    reg.imageExtent.height = st->sdr.h;
    reg.imageExtent.depth = 1u;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, st->sdr.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                c->readback_buf.buf, 1u, &reg);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("aaa submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    st->has_rendered = 1;
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    if (out_stats) {
        memset(out_stats, 0, sizeof(*out_stats));
        out_stats->draw_calls = 1u + VL_AAA_BLOOM_MIPS + (VL_AAA_BLOOM_MIPS - 1u) + 1u;
        out_stats->triangles = out_stats->draw_calls;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

int32_t vl_vk_capture_screenshot(uint64_t handle, uint8_t* out_rgba, uint32_t out_rgba_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    uint32_t expected = c->width * c->height * 4u;
    if (!out_rgba || out_rgba_len < expected) {
        vl_set_err("capture_screenshot buffer too small");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLAaaState* st = vl_aaa_get_state(c);
    VkImage src_img = (st && st->initialized && st->has_rendered) ? st->sdr.img : c->color_img;
    if (!src_img) {
        vl_set_err("capture_screenshot no framebuffer image");
        return VL_VK_ERR_INTERNAL;
    }
    int rc = vl_ensure_buffer(c, &c->readback_buf, expected, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) return rc;

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbi = {0};
    cbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkBufferImageCopy reg = {0};
    reg.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    reg.imageSubresource.layerCount = 1u;
    reg.imageExtent.width = c->width;
    reg.imageExtent.height = c->height;
    reg.imageExtent.depth = 1u;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, src_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                c->readback_buf.buf, 1u, &reg);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("capture_screenshot submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    return VL_VK_OK;
}

typedef struct {
    VLContext*     owner;
    VkDevice       device;
    VkImage        img;
    VkDeviceMemory mem;
    VLBuffer       staging;
    uint32_t       w;
    uint32_t       h;
    uint32_t       fmt;
} VLRgbaBlitState;

static VLRgbaBlitState g_rgba_blit[16];

static VLRgbaBlitState* vl_rgba_blit_state(VLContext* c) {
    for (int i = 0; i < 16; i++) {
        if (g_rgba_blit[i].owner == c && g_rgba_blit[i].device == c->device) {
            return &g_rgba_blit[i];
        }
    }
    for (int i = 0; i < 16; i++) {
        if (g_rgba_blit[i].owner == NULL) {
            memset(&g_rgba_blit[i], 0, sizeof(VLRgbaBlitState));
            g_rgba_blit[i].owner = c;
            g_rgba_blit[i].device = c->device;
            return &g_rgba_blit[i];
        }
    }
    return &g_rgba_blit[0];
}

int32_t vl_vk_window_present_rgba(uint64_t handle, uint64_t win_handle,
                                  uint32_t width, uint32_t height,
                                  const uint8_t* rgba_ptr, uint32_t rgba_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLWindow* win = vl_get_win(win_handle);
    if (!win) return VL_VK_ERR_INVALID_HANDLE;
    if (!rgba_ptr || width == 0u || height == 0u) return VL_VK_ERR_INVALID_ARG;
    uint64_t needed64 = (uint64_t)width * (uint64_t)height * 4ULL;
    if (needed64 > (uint64_t)rgba_len || needed64 > 0xFFFFFFFFULL) return VL_VK_ERR_INVALID_ARG;
    uint32_t needed = (uint32_t)needed64;

    if (!win->swapchain ||
        (win->width > 0u && win->height > 0u && (win->width != win->sc_w || win->height != win->sc_h))) {
        int rc = vl_create_swapchain_resources(c, win);
        if (rc != VL_VK_OK) return rc;
    }

    uint32_t up_fmt = (win->sc_format == VK_FORMAT_B8G8R8A8_SRGB || win->sc_format == VK_FORMAT_R8G8B8A8_SRGB)
        ? VK_FORMAT_R8G8B8A8_SRGB
        : VK_FORMAT_R8G8B8A8_UNORM;

    VLRgbaBlitState* bs = vl_rgba_blit_state(c);
    if (bs->owner != c || bs->device != c->device) {
        memset(bs, 0, sizeof(*bs));
        bs->owner = c;
        bs->device = c->device;
    }

    uint32_t img_idx = 0u;
    VkResult acq = win->vkAcquireNextImageKHR(c->device, win->swapchain, UINT64_MAX,
                                              win->sem_acquire, VK_NULL_HANDLE, &img_idx);
    if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
        int rc = vl_create_swapchain_resources(c, win);
        if (rc != VL_VK_OK) return rc;
        acq = win->vkAcquireNextImageKHR(c->device, win->swapchain, UINT64_MAX,
                                         win->sem_acquire, VK_NULL_HANDLE, &img_idx);
    }
    if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) return VL_VK_ERR_SWAPCHAIN;

    g_vk.vkWaitForFences(c->device, 1u, &win->sc_fence, VK_TRUE, UINT64_MAX);
    g_vk.vkResetFences(c->device, 1u, &win->sc_fence);

    if (!bs->img || bs->w != width || bs->h != height || bs->fmt != up_fmt) {
        if (bs->img) { g_vk.vkDestroyImage(c->device, bs->img, NULL); bs->img = VK_NULL_HANDLE; }
        if (bs->mem) { g_vk.vkFreeMemory(c->device, bs->mem, NULL); bs->mem = VK_NULL_HANDLE; }
        VkImageView dummy_view = VK_NULL_HANDLE;
        int irc = vl_create_image_2d(c, width, height, up_fmt,
                                     VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                     VK_IMAGE_ASPECT_COLOR_BIT,
                                     &bs->img, &bs->mem, &dummy_view);
        if (dummy_view) g_vk.vkDestroyImageView(c->device, dummy_view, NULL);
        if (irc != VL_VK_OK) return irc;
        bs->w = width;
        bs->h = height;
        bs->fmt = up_fmt;
    }
    int brc = vl_ensure_buffer(c, &bs->staging, needed, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    if (brc != VL_VK_OK) return brc;
    memcpy(bs->staging.mapped, rgba_ptr, (size_t)needed);

    g_vk.vkResetCommandBuffer(win->sc_cmd, 0u);
    VkCommandBufferBeginInfo bi = {0};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (g_vk.vkBeginCommandBuffer(win->sc_cmd, &bi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    VkImageMemoryBarrier pre[2];
    memset(pre, 0, sizeof(pre));
    pre[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    pre[0].srcAccessMask = 0u;
    pre[0].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    pre[0].oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    pre[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    pre[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    pre[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    pre[0].image = bs->img;
    pre[0].subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    pre[0].subresourceRange.levelCount = 1u;
    pre[0].subresourceRange.layerCount = 1u;

    pre[1] = pre[0];
    pre[1].image = win->sc_imgs[img_idx];
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 2u, pre);

    VkBufferImageCopy copy_reg = {0};
    copy_reg.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy_reg.imageSubresource.layerCount = 1u;
    copy_reg.imageExtent.width = width;
    copy_reg.imageExtent.height = height;
    copy_reg.imageExtent.depth = 1u;
    g_vk.vkCmdCopyBufferToImage(win->sc_cmd, bs->staging.buf, bs->img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &copy_reg);

    VkImageMemoryBarrier mid = {0};
    mid.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    mid.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mid.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    mid.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    mid.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    mid.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    mid.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    mid.image = bs->img;
    mid.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    mid.subresourceRange.levelCount = 1u;
    mid.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &mid);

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
                        bs->img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        win->sc_imgs[img_idx], VK_IMAGE_LAYOUT_TRANSFER_DST,
                        1u, &blit, VK_FILTER_LINEAR);

    VkImageMemoryBarrier post = {0};
    post.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    post.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    post.dstAccessMask = 0u;
    post.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    post.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    post.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    post.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    post.image = win->sc_imgs[img_idx];
    post.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    post.subresourceRange.levelCount = 1u;
    post.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(win->sc_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0u, 0u, NULL, 0u, NULL, 1u, &post);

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
    return VL_VK_OK;
}
