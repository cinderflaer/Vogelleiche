/* vl_vulkan_scene_custom.inc - Shared-pass custom WGSL pipelines for unified HDR16F render graph. */

int32_t vl_vk_scene_create_custom_pipeline(uint64_t handle,
                                           const uint8_t* vert_spv, uint32_t vert_len,
                                           const uint8_t* vert_entry, uint32_t vert_entry_len,
                                           const uint8_t* frag_spv, uint32_t frag_len,
                                           const uint8_t* frag_entry, uint32_t frag_entry_len,
                                           const VLCustomMatDesc* desc,
                                           const VLCustomVertexAttr* attrs, uint32_t attr_count,
                                           const VLCustomBindEntry* g2_binds, uint32_t g2_count,
                                           uint32_t* out_pipe_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c || !out_pipe_id || !desc) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->pipelines_ready) return VL_VK_ERR_INVALID_HANDLE;
    if (attr_count > VL_CM_MAX_ATTRS || g2_count > VL_CM_MAX_BINDINGS) return VL_VK_ERR_INVALID_ARG;
    if (g2_count > 0u) {
        vl_set_err("scene_create_custom_pipeline: group 2 bindings not yet supported");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((attr_count > 0u && !attrs) || !vert_spv || vert_len == 0u || !frag_spv || frag_len == 0u) {
        vl_set_err("scene_create_custom_pipeline: invalid shader/attribute arguments");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint32_t slot = 0u;
    for (uint32_t i = 1u; i <= VL_SG_MAX_CUSTOM_PIPES; i++) {
        if (!st->custom_pipes[i].in_use) { slot = i; break; }
    }
    if (slot == 0u) return VL_VK_ERR_CAPACITY;

    VLSgCustomPipe* p = &st->custom_pipes[slot];
    memset(p, 0, sizeof(*p));
    if (vl_create_shader_mod(c->device, vert_spv, vert_len, &p->vert_mod) != VL_VK_OK) return VL_VK_ERR_SPIRV_INVALID;
    if (vl_create_shader_mod(c->device, frag_spv, frag_len, &p->frag_mod) != VL_VK_OK) {
        vl_sg_destroy_custom_pipe(c->device, p);
        return VL_VK_ERR_SPIRV_INVALID;
    }

    VkDescriptorSetLayoutBinding b2[VL_CM_MAX_BINDINGS];
    memset(b2, 0, sizeof(b2));
    for (uint32_t i = 0; i < g2_count; i++) {
        b2[i].binding = g2_binds[i].binding;
        b2[i].descriptorCount = 1u;
        b2[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        switch (g2_binds[i].kind) {
            case VL_CM_BIND_UNIFORM:  b2[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; break;
            case VL_CM_BIND_STORAGE:  b2[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; break;
            case VL_CM_BIND_TEXTURE:  b2[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; break;
            case VL_CM_BIND_SAMPLER:  b2[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER; break;
            default:                  b2[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; break;
        }
    }
    VkDescriptorSetLayoutCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dci.bindingCount = g2_count;
    dci.pBindings = g2_count ? b2 : NULL;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &p->g2_dsl) != VK_SUCCESS) {
        vl_sg_destroy_custom_pipe(c->device, p);
        return VL_VK_ERR_INTERNAL;
    }
    VkDescriptorSetLayout dsls[2] = { st->custom_g0_dsl, st->custom_g1_dsl };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 2u; plci.pSetLayouts = dsls;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &p->layout) != VK_SUCCESS) {
        vl_sg_destroy_custom_pipe(c->device, p);
        return VL_VK_ERR_INTERNAL;
    }

    char ve[64], fe[64];
    uint32_t vl = vert_entry_len < 63u ? vert_entry_len : 63u;
    uint32_t fl = frag_entry_len < 63u ? frag_entry_len : 63u;
    if (vert_entry && vl > 0u) memcpy(ve, vert_entry, vl); else { strcpy(ve, "main"); vl = 4u; }
    ve[vl] = '\0';
    if (frag_entry && fl > 0u) memcpy(fe, frag_entry, fl); else { strcpy(fe, "main"); fl = 4u; }
    fe[fl] = '\0';

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = p->vert_mod; stages[0].pName = ve;
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = p->frag_mod; stages[1].pName = fe;

    VkVertexInputBindingDescription vbd = { 0u, desc->vertex_stride, 0u };
    VkVertexInputAttributeDescription vattrs[VL_CM_MAX_ATTRS];
    for (uint32_t i = 0; i < attr_count; i++) {
        vattrs[i].location = attrs[i].location;
        vattrs[i].binding = 0u;
        vattrs[i].format = vl_cm_map_vattr_fmt(attrs[i].format_code);
        vattrs[i].offset = attrs[i].offset;
    }
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount = attr_count ? 1u : 0u;
    vi.pVertexBindingDescriptions = attr_count ? &vbd : NULL;
    vi.vertexAttributeDescriptionCount = attr_count;
    vi.pVertexAttributeDescriptions = attr_count ? vattrs : NULL;

    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = (desc->topology == 1u) ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                : (desc->topology == 2u) ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST
                                        : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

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
    rs.cullMode = (desc->cull_mode == 1u) ? VK_CULL_MODE_FRONT_BIT
                : (desc->cull_mode == 2u) ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    ds.depthTestEnable = desc->depth_test ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = desc->depth_write ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = (desc->depth_compare == 0u) ? VK_COMPARE_OP_LESS
                      : (desc->depth_compare == 2u) ? VK_COMPARE_OP_GREATER
                      : (desc->depth_compare == 3u) ? VK_COMPARE_OP_GREATER_OR_EQUAL
                      : (desc->depth_compare == 4u) ? VK_COMPARE_OP_ALWAYS
                                                   : VK_COMPARE_OP_LESS_OR_EQUAL;

    VkPipelineColorBlendAttachmentState cb_att = {0};
    cb_att.colorWriteMask = 0xFu;
    if (desc->blend_mode == 1u) {
        cb_att.blendEnable = VK_TRUE;
        cb_att.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cb_att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb_att.colorBlendOp = VK_BLEND_OP_ADD;
        cb_att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb_att.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (desc->blend_mode == 2u) {
        cb_att.blendEnable = VK_TRUE;
        cb_att.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb_att.colorBlendOp = VK_BLEND_OP_ADD;
        cb_att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cb_att.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (desc->blend_mode == 3u) {
        cb_att.blendEnable = VK_TRUE;
        cb_att.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.colorBlendOp = VK_BLEND_OP_ADD;
        cb_att.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cb_att.alphaBlendOp = VK_BLEND_OP_ADD;
    }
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
    pci.layout = p->layout; pci.renderPass = st->hdr_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &pci, NULL, &p->pipe) != VK_SUCCESS) {
        vl_sg_destroy_custom_pipe(c->device, p);
        return VL_VK_ERR_PIPELINE;
    }
    p->in_use = 1;
    p->vertex_stride = desc->vertex_stride;
    *out_pipe_id = slot;
    return VL_VK_OK;
}

int32_t vl_vk_scene_destroy_custom_pipeline(uint64_t handle, uint32_t pipe_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLSceneGraphState* st = vl_sg_get_state(c);
    if (!st || !st->initialized || pipe_id == 0u || pipe_id > VL_SG_MAX_CUSTOM_PIPES) return VL_VK_ERR_INVALID_ARG;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_sg_destroy_custom_pipe(c->device, &st->custom_pipes[pipe_id]);
    return VL_VK_OK;
}
