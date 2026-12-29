/*
 * vl_vulkan_bloodtide.inc - Pure-Blood Bloodtide Fluid Flux (2.5D SWE) compute backend.
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_set_bloodtide_pipelines
 *   - vl_vk_init_bloodtide_grid
 *   - vl_vk_step_bloodtide
 *   - vl_vk_readback_bloodtide_state
 *   - vl_vk_render_bloodtide_frame
 */

#define VL_BT_UBO_SIZE   64u
#define VL_BT_MAX_DIM    2048u
#define VL_BT_MAX_STEPS  4096u

typedef struct {
    VkDescriptorPool      desc_pool;
    VkDescriptorSetLayout dsl;
    VkDescriptorSet       ds[2]; /* ping-pong (state_in/flux_in) <-> (state_out/flux_out) */
    VkPipelineLayout      layout;

    VkShaderModule        flux_mod;
    VkShaderModule        depth_mod;
    VkShaderModule        render_mod;

    VkPipeline            flux_pipe;
    VkPipeline            depth_pipe;
    VkPipeline            render_pipe;
    int                   has_pipelines;

    uint32_t              width;
    uint32_t              height;
    uint32_t              ping_pong;
    int                   has_grid;

    VLBuffer              ubo_buf;
    VLBuffer              terrain_buf;
    VLBuffer              state_buf[2];
    VLBuffer              flux_buf[2];
    VLBuffer              out_rgba_buf;
    uint32_t              out_w;
    uint32_t              out_h;
} VLBloodtideState;

static VLBloodtideState* vl_bt_state(VLContext* c) {
    if (!c->bloodtide) {
        c->bloodtide = calloc(1, sizeof(VLBloodtideState));
    }
    return (VLBloodtideState*)c->bloodtide;
}

static void vl_cleanup_bloodtide_slot(VLContext* c) {
    VLBloodtideState* b = (VLBloodtideState*)c->bloodtide;
    if (!b) return;
    vl_destroy_buffer(c->device, &b->ubo_buf);
    vl_destroy_buffer(c->device, &b->terrain_buf);
    vl_destroy_buffer(c->device, &b->state_buf[0]);
    vl_destroy_buffer(c->device, &b->state_buf[1]);
    vl_destroy_buffer(c->device, &b->flux_buf[0]);
    vl_destroy_buffer(c->device, &b->flux_buf[1]);
    vl_destroy_buffer(c->device, &b->out_rgba_buf);
    if (b->flux_pipe)   g_vk.vkDestroyPipeline(c->device, b->flux_pipe, NULL);
    if (b->depth_pipe)  g_vk.vkDestroyPipeline(c->device, b->depth_pipe, NULL);
    if (b->render_pipe) g_vk.vkDestroyPipeline(c->device, b->render_pipe, NULL);
    if (b->flux_mod)    g_vk.vkDestroyShaderModule(c->device, b->flux_mod, NULL);
    if (b->depth_mod)   g_vk.vkDestroyShaderModule(c->device, b->depth_mod, NULL);
    if (b->render_mod)  g_vk.vkDestroyShaderModule(c->device, b->render_mod, NULL);
    if (b->layout)      g_vk.vkDestroyPipelineLayout(c->device, b->layout, NULL);
    if (b->dsl)         g_vk.vkDestroyDescriptorSetLayout(c->device, b->dsl, NULL);
    if (b->desc_pool)   g_vk.vkDestroyDescriptorPool(c->device, b->desc_pool, NULL);
    free(b);
    c->bloodtide = NULL;
}

static void vl_bt_cmd_barrier(VkCommandBuffer cmd, VkFlags src_stage, VkFlags dst_stage,
                              VkFlags src_access, VkFlags dst_access) {
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = src_access;
    mb.dstAccessMask = dst_access;
    g_vk.vkCmdPipelineBarrier(cmd, src_stage, dst_stage, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
}

static int vl_bt_ensure_descriptors(VLContext* c, VLBloodtideState* b) {
    if (b->dsl && b->layout && b->desc_pool) return VL_VK_OK;

    VkDescriptorPoolSize pool_sizes[2] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 12u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 2u;
    dpci.poolSizeCount = 2u;
    dpci.pPoolSizes = pool_sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &b->desc_pool) != VK_SUCCESS) {
        vl_set_err("bloodtide vkCreateDescriptorPool failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkDescriptorSetLayoutBinding binds[7];
    memset(binds, 0, sizeof(binds));
    binds[0].binding = 0u;
    binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binds[0].descriptorCount = 1u;
    binds[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    for (uint32_t i = 1u; i <= 6u; i++) {
        binds[i].binding = i;
        binds[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        binds[i].descriptorCount = 1u;
        binds[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = 7u;
    dslci.pBindings = binds;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &b->dsl) != VK_SUCCESS) {
        vl_set_err("bloodtide vkCreateDescriptorSetLayout failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[2] = { b->dsl, b->dsl };
    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = b->desc_pool;
    dsai.descriptorSetCount = 2u;
    dsai.pSetLayouts = set_layouts;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, b->ds) != VK_SUCCESS) {
        vl_set_err("bloodtide vkAllocateDescriptorSets failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0u, 8u };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &b->dsl;
    plci.pushConstantRangeCount = 1u;
    plci.pPushConstantRanges = &pcr;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &b->layout) != VK_SUCCESS) {
        vl_set_err("bloodtide vkCreatePipelineLayout failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static int vl_bt_make_compute_pipe(VLContext* c, VkPipelineLayout layout,
                                   VkShaderModule mod, VkPipeline* out_pipe) {
    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = mod;
    cpci.stage.pName = "main";
    cpci.layout = layout;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, out_pipe) != VK_SUCCESS) {
        vl_set_err("bloodtide vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static void vl_bt_update_desc_sets(VLContext* c, VLBloodtideState* b) {
    uint64_t cells = (uint64_t)b->width * (uint64_t)b->height;
    VkDeviceSize terr_bytes  = (VkDeviceSize)(cells * 4ULL);
    VkDeviceSize state_bytes = (VkDeviceSize)(cells * 16ULL);
    VkDeviceSize out_bytes   = b->out_rgba_buf.size;

    for (uint32_t s = 0u; s < 2u; s++) {
        uint32_t in_i  = s;
        uint32_t out_i = s ^ 1u;
        VkDescriptorBufferInfo bi[7] = {
            { b->ubo_buf.buf,           0, VL_BT_UBO_SIZE },
            { b->terrain_buf.buf,       0, terr_bytes },
            { b->state_buf[in_i].buf,   0, state_bytes },
            { b->state_buf[out_i].buf,  0, state_bytes },
            { b->flux_buf[in_i].buf,    0, state_bytes },
            { b->flux_buf[out_i].buf,   0, state_bytes },
            { b->out_rgba_buf.buf,      0, out_bytes },
        };
        VkWriteDescriptorSet ws[7];
        memset(ws, 0, sizeof(ws));
        for (uint32_t i = 0u; i < 7u; i++) {
            ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            ws[i].dstSet = b->ds[s];
            ws[i].dstBinding = i;
            ws[i].descriptorCount = 1u;
            ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            ws[i].pBufferInfo = &bi[i];
        }
        g_vk.vkUpdateDescriptorSets(c->device, 7u, ws, 0u, NULL);
    }
}

int32_t vl_vk_set_bloodtide_pipelines(uint64_t handle,
                                      const uint8_t* flux_spv, uint32_t flux_len,
                                      const uint8_t* depth_spv, uint32_t depth_len,
                                      const uint8_t* render_spv, uint32_t render_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!flux_spv || !depth_spv || !render_spv) {
        vl_set_err("null SPIR-V pointer passed to vl_vk_set_bloodtide_pipelines");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLBloodtideState* b = vl_bt_state(c);
    if (!b) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_bt_ensure_descriptors(c, b);
    if (rc != VL_VK_OK) return rc;

    VkShaderModule fm = VK_NULL_HANDLE, dm = VK_NULL_HANDLE, rm = VK_NULL_HANDLE;
    VkPipeline fp = VK_NULL_HANDLE, dp = VK_NULL_HANDLE, rp = VK_NULL_HANDLE;
    if ((rc = vl_create_shader_mod(c->device, flux_spv, flux_len, &fm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, depth_spv, depth_len, &dm)) != VL_VK_OK) goto fail;
    if ((rc = vl_create_shader_mod(c->device, render_spv, render_len, &rm)) != VL_VK_OK) goto fail;

    if ((rc = vl_bt_make_compute_pipe(c, b->layout, fm, &fp)) != VL_VK_OK) goto fail;
    if ((rc = vl_bt_make_compute_pipe(c, b->layout, dm, &dp)) != VL_VK_OK) goto fail;
    if ((rc = vl_bt_make_compute_pipe(c, b->layout, rm, &rp)) != VL_VK_OK) goto fail;

    if (b->flux_pipe)   g_vk.vkDestroyPipeline(c->device, b->flux_pipe, NULL);
    if (b->depth_pipe)  g_vk.vkDestroyPipeline(c->device, b->depth_pipe, NULL);
    if (b->render_pipe) g_vk.vkDestroyPipeline(c->device, b->render_pipe, NULL);
    if (b->flux_mod)    g_vk.vkDestroyShaderModule(c->device, b->flux_mod, NULL);
    if (b->depth_mod)   g_vk.vkDestroyShaderModule(c->device, b->depth_mod, NULL);
    if (b->render_mod)  g_vk.vkDestroyShaderModule(c->device, b->render_mod, NULL);

    b->flux_mod = fm;   b->flux_pipe = fp;
    b->depth_mod = dm;  b->depth_pipe = dp;
    b->render_mod = rm; b->render_pipe = rp;
    b->has_pipelines = 1;
    return VL_VK_OK;

fail:
    if (fp) g_vk.vkDestroyPipeline(c->device, fp, NULL);
    if (dp) g_vk.vkDestroyPipeline(c->device, dp, NULL);
    if (rp) g_vk.vkDestroyPipeline(c->device, rp, NULL);
    if (fm) g_vk.vkDestroyShaderModule(c->device, fm, NULL);
    if (dm) g_vk.vkDestroyShaderModule(c->device, dm, NULL);
    if (rm) g_vk.vkDestroyShaderModule(c->device, rm, NULL);
    return rc;
}

int32_t vl_vk_init_bloodtide_grid(uint64_t handle,
                                  uint32_t width, uint32_t height,
                                  const float* terrain_f32, uint32_t terrain_len,
                                  const float* init_state_v4, uint32_t init_state_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (width == 0u || height == 0u || width > VL_BT_MAX_DIM || height > VL_BT_MAX_DIM) {
        vl_set_err("bloodtide grid dimensions out of bounds");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint64_t cells = (uint64_t)width * (uint64_t)height;
    if (cells > (uint64_t)(INT32_MAX / 16)) {
        vl_set_err("bloodtide grid exceeds buffer safety limit");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!terrain_f32 || (uint64_t)terrain_len < cells) {
        vl_set_err("bloodtide terrain_f32 buffer shorter than width * height");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!init_state_v4 || (uint64_t)init_state_len < cells * 4ULL) {
        vl_set_err("bloodtide init_state_v4 buffer shorter than width * height * 4");
        return VL_VK_ERR_INVALID_ARG;
    }

    VLBloodtideState* b = vl_bt_state(c);
    if (!b) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_bt_ensure_descriptors(c, b);
    if (rc != VL_VK_OK) return rc;

    VkDeviceSize terr_bytes  = (VkDeviceSize)(cells * 4ULL);
    VkDeviceSize state_bytes = (VkDeviceSize)(cells * 16ULL);
    VkDeviceSize min_out     = b->out_rgba_buf.size ? b->out_rgba_buf.size : 16u;

    if ((rc = vl_ensure_buffer(c, &b->ubo_buf, VL_BT_UBO_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->terrain_buf, terr_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->state_buf[0], state_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->state_buf[1], state_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->flux_buf[0], state_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->flux_buf[1], state_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &b->out_rgba_buf, min_out, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    memcpy(b->terrain_buf.mapped, terrain_f32, (size_t)terr_bytes);
    memcpy(b->state_buf[0].mapped, init_state_v4, (size_t)state_bytes);
    memset(b->state_buf[1].mapped, 0, (size_t)state_bytes);
    memset(b->flux_buf[0].mapped, 0, (size_t)state_bytes);
    memset(b->flux_buf[1].mapped, 0, (size_t)state_bytes);

    b->width = width;
    b->height = height;
    b->ping_pong = 0u;
    b->has_grid = 1;
    vl_bt_update_desc_sets(c, b);
    return VL_VK_OK;
}

static int vl_bt_upload_ubo(VLBloodtideState* b, const uint8_t* ubo_64b, uint32_t ubo_len) {
    if (!ubo_64b || ubo_len < VL_BT_UBO_SIZE) {
        vl_set_err("BloodtideUniforms must be at least 64 bytes");
        return VL_VK_ERR_INVALID_ARG;
    }
    float dt = 0.0f, dx = 0.0f;
    memcpy(&dt, ubo_64b + 16u, 4u);
    memcpy(&dx, ubo_64b + 20u, 4u);
    if (!(dt >= 0.0f && dt <= 1.0f) || !(dx > 0.0f && dx <= 1000.0f)) {
        vl_set_err("invalid dt/dx in BloodtideUniforms");
        return VL_VK_ERR_INVALID_ARG;
    }
    memcpy(b->ubo_buf.mapped, ubo_64b, VL_BT_UBO_SIZE);
    /* Pin dimensions in shader view to allocated SSBO grid bounds. */
    memcpy((uint8_t*)b->ubo_buf.mapped + 0u, &b->width, 4u);
    memcpy((uint8_t*)b->ubo_buf.mapped + 4u, &b->height, 4u);
    return VL_VK_OK;
}

int32_t vl_vk_step_bloodtide(uint64_t handle,
                             const uint8_t* ubo_64b, uint32_t ubo_len,
                             uint32_t steps,
                             VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLBloodtideState* b = (VLBloodtideState*)c->bloodtide;
    if (!b || !b->has_pipelines || !b->has_grid) {
        vl_set_err("bloodtide pipelines or grid not initialized");
        return VL_VK_ERR_PIPELINE;
    }
    if (steps > VL_BT_MAX_STEPS) {
        vl_set_err("bloodtide steps exceeds safety limit");
        return VL_VK_ERR_INVALID_ARG;
    }
    int rc = vl_bt_upload_ubo(b, ubo_64b, ubo_len);
    if (rc != VL_VK_OK) return rc;
    if (steps == 0u) {
        if (out_stats) {
            memset(out_stats, 0, sizeof(*out_stats));
        }
        return VL_VK_OK;
    }

    uint64_t t0 = vl_now_us();
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("bloodtide step vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    uint32_t gx = (b->width + 7u) / 8u;
    uint32_t gy = (b->height + 7u) / 8u;
    uint32_t pp = b->ping_pong;

    for (uint32_t i = 0u; i < steps; i++) {
        VkDescriptorSet ds = b->ds[pp];
        /* Pass 1: flux_in + state_in -> flux_out */
        g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->flux_pipe);
        g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->layout, 0u, 1u, &ds, 0u, NULL);
        g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
        vl_bt_cmd_barrier(c->cmd_buf,
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                          VK_ACCESS_SHADER_WRITE_BIT,
                          VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

        /* Pass 2: state_in + flux_out -> state_out */
        g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->depth_pipe);
        g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->layout, 0u, 1u, &ds, 0u, NULL);
        g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
        vl_bt_cmd_barrier(c->cmd_buf,
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                          VK_ACCESS_SHADER_WRITE_BIT,
                          VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

        pp ^= 1u;
    }

    vl_bt_cmd_barrier(c->cmd_buf,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_HOST_BIT,
                      VK_ACCESS_SHADER_WRITE_BIT,
                      VK_ACCESS_HOST_READ_BIT);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("bloodtide step vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("bloodtide step submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    b->ping_pong = pp;
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = steps * 2u;
        st.vertices_3d = b->width * b->height;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}

int32_t vl_vk_readback_bloodtide_state(uint64_t handle,
                                       float* out_state_v4, uint32_t out_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLBloodtideState* b = (VLBloodtideState*)c->bloodtide;
    if (!b || !b->has_grid) {
        vl_set_err("bloodtide grid not initialized");
        return VL_VK_ERR_PIPELINE;
    }
    uint64_t need = (uint64_t)b->width * (uint64_t)b->height * 4ULL;
    if (!out_state_v4 || (uint64_t)out_len < need) {
        vl_set_err("bloodtide readback buffer shorter than width * height * 4");
        return VL_VK_ERR_INVALID_ARG;
    }
    memcpy(out_state_v4, b->state_buf[b->ping_pong].mapped, (size_t)(need * 4ULL));
    return VL_VK_OK;
}

int32_t vl_vk_render_bloodtide_frame(uint64_t handle,
                                     const uint8_t* ubo_64b, uint32_t ubo_len,
                                     uint8_t* out_rgba, uint32_t out_rgba_len,
                                     VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLBloodtideState* b = (VLBloodtideState*)c->bloodtide;
    if (!b || !b->has_pipelines || !b->has_grid) {
        vl_set_err("bloodtide pipelines or grid not initialized");
        return VL_VK_ERR_PIPELINE;
    }
    int rc = vl_bt_upload_ubo(b, ubo_64b, ubo_len);
    if (rc != VL_VK_OK) return rc;

    uint32_t w = c->width;
    uint32_t h = c->height;
    uint64_t expected = (uint64_t)w * (uint64_t)h * 4ULL;
    if (w == 0u || h == 0u || expected > (uint64_t)INT32_MAX) {
        vl_set_err("invalid render dimensions for bloodtide frame");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!out_rgba || (uint64_t)out_rgba_len < expected) {
        vl_set_err("output RGBA buffer too small for bloodtide frame");
        return VL_VK_ERR_INVALID_ARG;
    }

    int resized = (b->out_rgba_buf.size < expected);
    if ((rc = vl_ensure_buffer(c, &b->out_rgba_buf, (VkDeviceSize)expected,
                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) {
        return rc;
    }
    if (resized || b->out_w != w || b->out_h != h) {
        b->out_w = w;
        b->out_h = h;
        vl_bt_update_desc_sets(c, b);
    }

    uint64_t t0 = vl_now_us();
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("bloodtide render vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkDescriptorSet ds = b->ds[b->ping_pong];
    uint32_t pc[2] = { w, h };
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->render_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, b->layout, 0u, 1u, &ds, 0u, NULL);
    g_vk.vkCmdPushConstants(c->cmd_buf, b->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0u, 8u, pc);
    g_vk.vkCmdDispatch(c->cmd_buf, (w + 7u) / 8u, (h + 7u) / 8u, 1u);

    vl_bt_cmd_barrier(c->cmd_buf,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_HOST_BIT,
                      VK_ACCESS_SHADER_WRITE_BIT,
                      VK_ACCESS_HOST_READ_BIT);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("bloodtide render vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("bloodtide render submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(out_rgba, b->out_rgba_buf.mapped, (size_t)expected);
    if (out_stats) {
        VLRenderStats st = {0};
        st.draw_calls = 1u;
        st.vertices_3d = b->width * b->height;
        st.gpu_time_us = vl_now_us() - t0;
        *out_stats = st;
    }
    return VL_VK_OK;
}
