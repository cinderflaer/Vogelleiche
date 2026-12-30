/*
 * vl_vulkan_rt_pathtracer.inc - Real-time multi-bounce hardware path tracing (VK_KHR_ray_query)
 *                               + SVGF spatiotemporal denoiser (temporal + A-Trous + tonemap).
 *
 * Included by vl_vulkan.c after vl_vulkan_rt.inc. Reuses `rt->tlas` directly.
 */

#define VL_RTPT_MAX_ATROUS 5u

typedef struct {
    VkDescriptorPool      desc_pool;

    /* Path tracer compute pipeline (7 bindings) */
    VkShaderModule        pt_mod;
    VkDescriptorSetLayout pt_dsl;
    VkDescriptorSet       pt_ds;
    VkPipelineLayout      pt_layout;
    VkPipeline            pt_pipe;

    /* SVGF temporal accumulation pipeline (7 bindings) */
    VkShaderModule        temp_mod;
    VkDescriptorSetLayout temp_dsl;
    VkDescriptorSet       temp_ds;
    VkPipelineLayout      temp_layout;
    VkPipeline            temp_pipe;

    /* SVGF A-Trous edge-stopping wavelet pipeline (6 bindings) */
    VkShaderModule        atrous_mod;
    VkDescriptorSetLayout atrous_dsl;
    VkDescriptorSet       atrous_ds[VL_RTPT_MAX_ATROUS];
    VkPipelineLayout      atrous_layout;
    VkPipeline            atrous_pipe;

    /* ACES / AgX tonemap pipeline (3 bindings) */
    VkShaderModule        tm_mod;
    VkDescriptorSetLayout tm_dsl;
    VkDescriptorSet       tm_ds;
    VkPipelineLayout      tm_layout;
    VkPipeline            tm_pipe;

    /* Persistent buffers */
    VLBuffer              pt_ubo_buf;
    VLBuffer              svgf_temp_ubo_buf;
    VLBuffer              svgf_atrous_ubo_buf[VL_RTPT_MAX_ATROUS];
    VLBuffer              svgf_tm_ubo_buf;
    VLBuffer              tri_nrm_buf;
    VLBuffer              mat_buf;
    VLBuffer              raw_rad_buf;
    VLBuffer              gbuf_nd_buf[2];
    VLBuffer              gbuf_alb_buf;
    VLBuffer              accum_buf[2];
    VLBuffer              var_buf;
    VLBuffer              atrous_buf[2];
    VLBuffer              out_rgba_buf;

    uint32_t              buf_w;
    uint32_t              buf_h;
    uint32_t              ping;
    int                   has_history;
    int                   initialized;
} VLRtPtState;

static VLRtPtState* vl_rtpt_state(VLContext* c) {
    if (!c->rt_pathtracer) {
        c->rt_pathtracer = calloc(1, sizeof(VLRtPtState));
    }
    return (VLRtPtState*)c->rt_pathtracer;
}

static void vl_cleanup_rt_pathtracer_slot(VLContext* c) {
    VLRtPtState* st = (VLRtPtState*)c->rt_pathtracer;
    if (!st) return;

    vl_destroy_buffer(c->device, &st->pt_ubo_buf);
    vl_destroy_buffer(c->device, &st->svgf_temp_ubo_buf);
    vl_destroy_buffer(c->device, &st->svgf_tm_ubo_buf);
    for (uint32_t i = 0u; i < VL_RTPT_MAX_ATROUS; i++) {
        vl_destroy_buffer(c->device, &st->svgf_atrous_ubo_buf[i]);
    }
    vl_destroy_buffer(c->device, &st->tri_nrm_buf);
    vl_destroy_buffer(c->device, &st->mat_buf);
    vl_destroy_buffer(c->device, &st->raw_rad_buf);
    vl_destroy_buffer(c->device, &st->gbuf_nd_buf[0]);
    vl_destroy_buffer(c->device, &st->gbuf_nd_buf[1]);
    vl_destroy_buffer(c->device, &st->gbuf_alb_buf);
    vl_destroy_buffer(c->device, &st->accum_buf[0]);
    vl_destroy_buffer(c->device, &st->accum_buf[1]);
    vl_destroy_buffer(c->device, &st->var_buf);
    vl_destroy_buffer(c->device, &st->atrous_buf[0]);
    vl_destroy_buffer(c->device, &st->atrous_buf[1]);
    vl_destroy_buffer(c->device, &st->out_rgba_buf);

    if (st->pt_pipe)       g_vk.vkDestroyPipeline(c->device, st->pt_pipe, NULL);
    if (st->pt_mod)        g_vk.vkDestroyShaderModule(c->device, st->pt_mod, NULL);
    if (st->pt_layout)     g_vk.vkDestroyPipelineLayout(c->device, st->pt_layout, NULL);
    if (st->pt_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->pt_dsl, NULL);

    if (st->temp_pipe)     g_vk.vkDestroyPipeline(c->device, st->temp_pipe, NULL);
    if (st->temp_mod)      g_vk.vkDestroyShaderModule(c->device, st->temp_mod, NULL);
    if (st->temp_layout)   g_vk.vkDestroyPipelineLayout(c->device, st->temp_layout, NULL);
    if (st->temp_dsl)      g_vk.vkDestroyDescriptorSetLayout(c->device, st->temp_dsl, NULL);

    if (st->atrous_pipe)   g_vk.vkDestroyPipeline(c->device, st->atrous_pipe, NULL);
    if (st->atrous_mod)    g_vk.vkDestroyShaderModule(c->device, st->atrous_mod, NULL);
    if (st->atrous_layout) g_vk.vkDestroyPipelineLayout(c->device, st->atrous_layout, NULL);
    if (st->atrous_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, st->atrous_dsl, NULL);

    if (st->tm_pipe)       g_vk.vkDestroyPipeline(c->device, st->tm_pipe, NULL);
    if (st->tm_mod)        g_vk.vkDestroyShaderModule(c->device, st->tm_mod, NULL);
    if (st->tm_layout)     g_vk.vkDestroyPipelineLayout(c->device, st->tm_layout, NULL);
    if (st->tm_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, st->tm_dsl, NULL);

    if (st->desc_pool)     g_vk.vkDestroyDescriptorPool(c->device, st->desc_pool, NULL);

    free(st);
    c->rt_pathtracer = NULL;
}

static int vl_rtpt_ensure_pool(VLContext* c, VLRtPtState* st) {
    if (st->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 12u },
        { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 2u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 48u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 12u;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &st->desc_pool) != VK_SUCCESS) {
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    return VL_VK_OK;
}

static int vl_rtpt_create_pipe(VLContext* c, VLRtPtState* st,
                               const uint8_t* spv, uint32_t spv_len,
                               const VkDescriptorSetLayoutBinding* binds, uint32_t nbinds,
                               VkShaderModule* out_mod, VkDescriptorSetLayout* out_dsl,
                               VkDescriptorSet* out_sets, uint32_t nsets,
                               VkPipelineLayout* out_layout, VkPipeline* out_pipe) {
    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, spv, spv_len, &nm);
    if (rc != VL_VK_OK) return rc;

    if (!*out_dsl) {
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = nbinds;
        dslci.pBindings = binds;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, out_dsl) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        for (uint32_t i = 0u; i < nsets; i++) {
            VkDescriptorSetAllocateInfo dsai = {0};
            dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            dsai.descriptorPool = st->desc_pool;
            dsai.descriptorSetCount = 1u;
            dsai.pSetLayouts = out_dsl;
            if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &out_sets[i]) != VK_SUCCESS) {
                g_vk.vkDestroyShaderModule(c->device, nm, NULL);
                return VL_VK_ERR_OUT_OF_MEMORY;
            }
        }
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1u;
        plci.pSetLayouts = out_dsl;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, out_layout) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_PIPELINE;
        }
    }

    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = nm;
    cpci.stage.pName = "main";
    cpci.layout = *out_layout;
    VkPipeline np = 0;
    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1u, &cpci, NULL, &np) != VK_SUCCESS) {
        g_vk.vkDestroyShaderModule(c->device, nm, NULL);
        return VL_VK_ERR_PIPELINE;
    }
    if (*out_pipe) g_vk.vkDestroyPipeline(c->device, *out_pipe, NULL);
    if (*out_mod)  g_vk.vkDestroyShaderModule(c->device, *out_mod, NULL);
    *out_mod = nm;
    *out_pipe = np;
    return VL_VK_OK;
}

static void vl_rtpt_compute_barrier(VkCommandBuffer cmd, VkFlags dst_stage, VkFlags dst_access) {
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = dst_access;
    g_vk.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, dst_stage, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
}

int32_t vl_vk_rt_pt_init(uint64_t handle,
                         const uint8_t* pt_spv, uint32_t pt_len,
                         const uint8_t* temp_spv, uint32_t temp_len,
                         const uint8_t* atrous_spv, uint32_t atrous_len,
                         const uint8_t* tm_spv, uint32_t tm_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    if (!pt_spv || pt_len == 0u || !temp_spv || temp_len == 0u ||
        !atrous_spv || atrous_len == 0u || !tm_spv || tm_len == 0u) {
        return VL_VK_ERR_INVALID_ARG;
    }

    VLRtPtState* st = vl_rtpt_state(c);
    if (!st) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_rtpt_ensure_pool(c, st);
    if (rc != VL_VK_OK) return rc;

    VkDescriptorSetLayoutBinding temp_binds[7] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, temp_spv, temp_len, temp_binds, 7u,
            &st->temp_mod, &st->temp_dsl, &st->temp_ds, 1u, &st->temp_layout, &st->temp_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding atrous_binds[6] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, atrous_spv, atrous_len, atrous_binds, 6u,
            &st->atrous_mod, &st->atrous_dsl, st->atrous_ds, VL_RTPT_MAX_ATROUS, &st->atrous_layout, &st->atrous_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding tm_binds[3] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, tm_spv, tm_len, tm_binds, 3u,
            &st->tm_mod, &st->tm_dsl, &st->tm_ds, 1u, &st->tm_layout, &st->tm_pipe)) != VL_VK_OK) {
        return rc;
    }

    VkDescriptorSetLayoutBinding pt_binds[7] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 6u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    if ((rc = vl_rtpt_create_pipe(c, st, pt_spv, pt_len, pt_binds, 7u,
            &st->pt_mod, &st->pt_dsl, &st->pt_ds, 1u, &st->pt_layout, &st->pt_pipe)) != VL_VK_OK) {
        return rc;
    }

    st->has_history = 0;
    st->initialized = 1;
    return VL_VK_OK;
}

int32_t vl_vk_rt_pt_render_frame(uint64_t handle,
                                 const uint8_t* pt_ubo, uint32_t pt_ubo_len,
                                 const uint8_t* svgf_ubo, uint32_t svgf_ubo_len,
                                 const float* tri_nrm_v4, uint32_t tri_count,
                                 const float* mat_v4, uint32_t mat_vec4_count,
                                 uint32_t width, uint32_t height,
                                 uint32_t atrous_iters,
                                 float* out_raw_rad_v4,
                                 float* out_denoised_rad_v4,
                                 uint8_t* out_rgba8, uint32_t out_rgba_len,
                                 VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = (VLRTState*)c->rt;
    VLRtPtState* st = (VLRtPtState*)c->rt_pathtracer;
    if (!rt || !rt->tlas || !st || !st->initialized) return VL_VK_ERR_PIPELINE;
    if (!pt_ubo || pt_ubo_len < 144u || !svgf_ubo || svgf_ubo_len < 48u ||
        !tri_nrm_v4 || tri_count == 0u || !mat_v4 || mat_vec4_count < 2u ||
        width == 0u || height == 0u || !out_rgba8) {
        return VL_VK_ERR_INVALID_ARG;
    }
    uint64_t px_count = (uint64_t)width * (uint64_t)height;
    if (px_count * 16ULL > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < px_count * 4ULL) {
        return VL_VK_ERR_INVALID_ARG;
    }
    if (atrous_iters == 0u) atrous_iters = 1u;
    if (atrous_iters > VL_RTPT_MAX_ATROUS) atrous_iters = VL_RTPT_MAX_ATROUS;

    uint64_t t0 = vl_now_us();
    VkDeviceSize pbytes = (VkDeviceSize)(px_count * 16ULL);
    VkDeviceSize rbytes = (VkDeviceSize)(px_count * 4ULL);
    VkDeviceSize tbytes = (VkDeviceSize)tri_count * 16ULL;
    VkDeviceSize mbytes = (VkDeviceSize)mat_vec4_count * 16ULL;
    int rc;

    if (st->buf_w != width || st->buf_h != height) {
        st->buf_w = width;
        st->buf_h = height;
        st->has_history = 0;
        st->ping = 0u;
    }

    if ((rc = vl_ensure_buffer(c, &st->pt_ubo_buf, 144u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->svgf_temp_ubo_buf, 48u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->svgf_tm_ubo_buf, 48u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    for (uint32_t i = 0u; i < atrous_iters; i++) {
        if ((rc = vl_ensure_buffer(c, &st->svgf_atrous_ubo_buf[i], 48u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    }
    if ((rc = vl_ensure_buffer(c, &st->tri_nrm_buf, tbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->mat_buf, mbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->raw_rad_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_nd_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_nd_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->gbuf_alb_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->accum_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->accum_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->var_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->atrous_buf[0], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->atrous_buf[1], pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &st->out_rgba_buf, rbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    uint32_t cur_i = st->ping & 1u;
    uint32_t prv_i = cur_i ^ 1u;
    if (!st->has_history) {
        memset(st->accum_buf[prv_i].mapped, 0, (size_t)pbytes);
        memset(st->gbuf_nd_buf[prv_i].mapped, 0, (size_t)pbytes);
    }

    memcpy(st->pt_ubo_buf.mapped, pt_ubo, 144u);
    uint8_t temp_ubo[48];
    memcpy(temp_ubo, svgf_ubo, 48u);
    if (!st->has_history) {
        uint32_t rst = 1u;
        memcpy(temp_ubo + 12u, &rst, 4u);
    }
    memcpy(st->svgf_temp_ubo_buf.mapped, temp_ubo, 48u);
    memcpy(st->svgf_tm_ubo_buf.mapped, svgf_ubo, 48u);
    for (uint32_t i = 0u; i < atrous_iters; i++) {
        uint8_t au[48];
        memcpy(au, svgf_ubo, 48u);
        uint32_t sw = 1u << i;
        memcpy(au + 8u, &sw, 4u);
        memcpy(st->svgf_atrous_ubo_buf[i].mapped, au, 48u);
    }
    memcpy(st->tri_nrm_buf.mapped, tri_nrm_v4, (size_t)tbytes);
    memcpy(st->mat_buf.mapped, mat_v4, (size_t)mbytes);

    /* Update descriptor sets */
    VL_VkWriteDescriptorSetASKHR asw = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, NULL, 1u, &rt->tlas };
    VkDescriptorBufferInfo bi_pt_ubo = { st->pt_ubo_buf.buf, 0, 144u };
    VkDescriptorBufferInfo bi_tri    = { st->tri_nrm_buf.buf, 0, tbytes };
    VkDescriptorBufferInfo bi_mat    = { st->mat_buf.buf, 0, mbytes };
    VkDescriptorBufferInfo bi_raw    = { st->raw_rad_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_nd_cur = { st->gbuf_nd_buf[cur_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_nd_prv = { st->gbuf_nd_buf[prv_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_alb    = { st->gbuf_alb_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_acc_prv = { st->accum_buf[prv_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_acc_cur = { st->accum_buf[cur_i].buf, 0, pbytes };
    VkDescriptorBufferInfo bi_var    = { st->var_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi_tu     = { st->svgf_temp_ubo_buf.buf, 0, 48u };
    VkDescriptorBufferInfo bi_tmu    = { st->svgf_tm_ubo_buf.buf, 0, 48u };
    VkDescriptorBufferInfo bi_rgba   = { st->out_rgba_buf.buf, 0, rbytes };

    VkWriteDescriptorSet pt_ws[7];
    memset(pt_ws, 0, sizeof(pt_ws));
    for (uint32_t i = 0u; i < 7u; i++) {
        pt_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        pt_ws[i].dstSet = st->pt_ds;
        pt_ws[i].dstBinding = i;
        pt_ws[i].descriptorCount = 1u;
    }
    pt_ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pt_ws[0].pBufferInfo = &bi_pt_ubo;
    pt_ws[1].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; pt_ws[1].pNext = &asw;
    pt_ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[2].pBufferInfo = &bi_tri;
    pt_ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[3].pBufferInfo = &bi_mat;
    pt_ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[4].pBufferInfo = &bi_raw;
    pt_ws[5].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[5].pBufferInfo = &bi_nd_cur;
    pt_ws[6].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; pt_ws[6].pBufferInfo = &bi_alb;
    g_vk.vkUpdateDescriptorSets(c->device, 7u, pt_ws, 0u, NULL);

    VkWriteDescriptorSet tp_ws[7];
    memset(tp_ws, 0, sizeof(tp_ws));
    for (uint32_t i = 0u; i < 7u; i++) {
        tp_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        tp_ws[i].dstSet = st->temp_ds;
        tp_ws[i].dstBinding = i;
        tp_ws[i].descriptorCount = 1u;
        tp_ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    tp_ws[0].pBufferInfo = &bi_tu;
    tp_ws[1].pBufferInfo = &bi_raw;
    tp_ws[2].pBufferInfo = &bi_nd_cur;
    tp_ws[3].pBufferInfo = &bi_acc_prv;
    tp_ws[4].pBufferInfo = &bi_nd_prv;
    tp_ws[5].pBufferInfo = &bi_acc_cur;
    tp_ws[6].pBufferInfo = &bi_var;
    g_vk.vkUpdateDescriptorSets(c->device, 7u, tp_ws, 0u, NULL);

    VkDescriptorBufferInfo bi_au[VL_RTPT_MAX_ATROUS];
    VkDescriptorBufferInfo bi_ain[VL_RTPT_MAX_ATROUS];
    VkDescriptorBufferInfo bi_aout[VL_RTPT_MAX_ATROUS];
    for (uint32_t p = 0u; p < atrous_iters; p++) {
        bi_au[p].buffer = st->svgf_atrous_ubo_buf[p].buf; bi_au[p].offset = 0; bi_au[p].range = 48u;
        bi_ain[p].buffer = (p == 0u) ? st->accum_buf[cur_i].buf : st->atrous_buf[(p - 1u) & 1u].buf;
        bi_ain[p].offset = 0; bi_ain[p].range = pbytes;
        bi_aout[p].buffer = st->atrous_buf[p & 1u].buf;
        bi_aout[p].offset = 0; bi_aout[p].range = pbytes;

        VkWriteDescriptorSet aw[6];
        memset(aw, 0, sizeof(aw));
        for (uint32_t i = 0u; i < 6u; i++) {
            aw[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            aw[i].dstSet = st->atrous_ds[p];
            aw[i].dstBinding = i;
            aw[i].descriptorCount = 1u;
            aw[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        }
        aw[0].pBufferInfo = &bi_au[p];
        aw[1].pBufferInfo = &bi_ain[p];
        aw[2].pBufferInfo = &bi_nd_cur;
        aw[3].pBufferInfo = &bi_alb;
        aw[4].pBufferInfo = &bi_var;
        aw[5].pBufferInfo = &bi_aout[p];
        g_vk.vkUpdateDescriptorSets(c->device, 6u, aw, 0u, NULL);
    }

    uint32_t final_atrous_idx = (atrous_iters - 1u) & 1u;
    VkDescriptorBufferInfo bi_tm_in = { st->atrous_buf[final_atrous_idx].buf, 0, pbytes };
    VkWriteDescriptorSet tm_ws[3];
    memset(tm_ws, 0, sizeof(tm_ws));
    for (uint32_t i = 0u; i < 3u; i++) {
        tm_ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        tm_ws[i].dstSet = st->tm_ds;
        tm_ws[i].dstBinding = i;
        tm_ws[i].descriptorCount = 1u;
        tm_ws[i].descriptorType = (i == 0u) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    tm_ws[0].pBufferInfo = &bi_tmu;
    tm_ws[1].pBufferInfo = &bi_tm_in;
    tm_ws[2].pBufferInfo = &bi_rgba;
    g_vk.vkUpdateDescriptorSets(c->device, 3u, tm_ws, 0u, NULL);

    uint32_t gx = (width + 7u) / 8u;
    uint32_t gy = (height + 7u) / 8u;
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    /* 1. Multi-bounce hardware path tracing pass */
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->pt_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->pt_layout, 0u, 1u, &st->pt_ds, 0u, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
    vl_rtpt_compute_barrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    /* 2. SVGF temporal accumulation pass */
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->temp_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->temp_layout, 0u, 1u, &st->temp_ds, 0u, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
    vl_rtpt_compute_barrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);

    /* 3. SVGF A-Trous edge-stopping wavelet filter passes */
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->atrous_pipe);
    for (uint32_t p = 0u; p < atrous_iters; p++) {
        g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->atrous_layout, 0u, 1u, &st->atrous_ds[p], 0u, NULL);
        g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
        vl_rtpt_compute_barrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    }

    /* 4. ACES / AgX tonemap pass */
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->tm_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, st->tm_layout, 0u, 1u, &st->tm_ds, 0u, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, gx, gy, 1u);
    vl_rtpt_compute_barrier(c->cmd_buf, VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(out_rgba8, st->out_rgba_buf.mapped, (size_t)rbytes);
    if (out_raw_rad_v4)      memcpy(out_raw_rad_v4, st->raw_rad_buf.mapped, (size_t)pbytes);
    if (out_denoised_rad_v4) memcpy(out_denoised_rad_v4, st->atrous_buf[final_atrous_idx].mapped, (size_t)pbytes);

    st->has_history = 1;
    st->ping ^= 1u;

    if (out_stats) {
        out_stats->draw_calls = 3u + atrous_iters;
        out_stats->triangles = tri_count;
        out_stats->vertices_3d = tri_count * 3u;
        out_stats->vertices_2d = 0u;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}
