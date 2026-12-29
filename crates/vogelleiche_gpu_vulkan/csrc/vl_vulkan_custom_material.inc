/*
 * vl_vulkan_custom_material.inc - Dynamic Custom Material Pipeline & 2D-Array/3D/Cube Texture Engine.
 *
 * Included by vl_vulkan.c. Implements Bevy 0.19 Material / AsBindGroup / specialize() parity:
 *   - vl_vk_upload_texture_array       (VK_IMAGE_VIEW_TYPE_2D_ARRAY + custom VkSampler)
 *   - vl_vk_upload_texture_3d          (VK_IMAGE_TYPE_3D / VK_IMAGE_VIEW_TYPE_3D + custom VkSampler)
 *   - vl_vk_destroy_custom_texture
 *   - vl_vk_create_custom_material_pipeline  (arbitrary vertex+fragment SPIR-V, custom entry names,
 *                                             custom vertex layout, Blend/Cull/Depth/Topology,
 *                                             Bevy Group 0 View/Globals/Lights + Group 1 Mesh +
 *                                             arbitrary Group 2 Material bindings)
 *   - vl_vk_draw_custom_material_offscreen   (real GPU draw + RGBA readback)
 *   - vl_vk_destroy_custom_material_pipeline
 */

#ifndef VK_DESCRIPTOR_TYPE_SAMPLER
#define VK_DESCRIPTOR_TYPE_SAMPLER          0
#endif
#ifndef VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
#define VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE    2
#endif
#ifndef VK_IMAGE_TYPE_3D
#define VK_IMAGE_TYPE_3D                    2
#endif
#ifndef VK_IMAGE_VIEW_TYPE_3D
#define VK_IMAGE_VIEW_TYPE_3D               2
#endif
#ifndef VK_IMAGE_VIEW_TYPE_CUBE
#define VK_IMAGE_VIEW_TYPE_CUBE             3
#endif
#ifndef VK_IMAGE_VIEW_TYPE_2D_ARRAY
#define VK_IMAGE_VIEW_TYPE_2D_ARRAY         5
#endif
#ifndef VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT
#define VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT 0x00000010u
#endif
#ifndef VK_FORMAT_R16_UNORM
#define VK_FORMAT_R16_UNORM                 70
#endif
#ifndef VK_FORMAT_R16G16B16A16_UNORM
#define VK_FORMAT_R16G16B16A16_UNORM        91
#endif
#ifndef VK_FORMAT_R32_UINT
#define VK_FORMAT_R32_UINT                  98
#endif
#ifndef VK_FORMAT_R32_SINT
#define VK_FORMAT_R32_SINT                  99
#endif
#ifndef VK_CULL_MODE_FRONT_BIT
#define VK_CULL_MODE_FRONT_BIT              1u
#endif
#ifndef VK_CULL_MODE_BACK_BIT
#define VK_CULL_MODE_BACK_BIT               2u
#endif
#ifndef VK_COMPARE_OP_LESS
#define VK_COMPARE_OP_LESS                  1
#endif
#ifndef VK_COMPARE_OP_GREATER
#define VK_COMPARE_OP_GREATER               4
#endif
#ifndef VK_COMPARE_OP_GREATER_OR_EQUAL
#define VK_COMPARE_OP_GREATER_OR_EQUAL      6
#endif
#ifndef VK_COMPARE_OP_ALWAYS
#define VK_COMPARE_OP_ALWAYS                7
#endif
#ifndef VK_PRIMITIVE_TOPOLOGY_LINE_LIST
#define VK_PRIMITIVE_TOPOLOGY_LINE_LIST     1
#endif
#ifndef VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
#define VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP 4
#endif

#define VL_CM_MAX_TEXTURES     64u
#define VL_CM_MAX_PIPELINES    32u
#define VL_CM_MAX_ATTRS        8u
#define VL_CM_MAX_BINDINGS     16u

/* Binding kind codes for Group 2 custom materials */
#define VL_CM_BIND_UNIFORM     0u
#define VL_CM_BIND_STORAGE     1u
#define VL_CM_BIND_TEXTURE     2u
#define VL_CM_BIND_SAMPLER     3u
#define VL_CM_BIND_COMBINED    4u

/* Vertex attribute format codes */
#define VL_CM_VATTR_VEC2F      0u
#define VL_CM_VATTR_VEC3F      1u
#define VL_CM_VATTR_VEC4F      2u
#define VL_CM_VATTR_U32        3u
#define VL_CM_VATTR_I32        4u
#define VL_CM_VATTR_VEC4U      5u

typedef struct {
    uint32_t location;
    uint32_t format_code;
    uint32_t offset;
} VLCustomVertexAttr;

typedef struct {
    uint32_t binding;
    uint32_t kind;
} VLCustomBindEntry;

typedef struct {
    uint32_t blend_mode;     /* 0=Opaque, 1=AlphaBlend, 2=Premultiplied, 3=Additive */
    uint32_t cull_mode;      /* 0=None, 1=Front, 2=Back */
    uint32_t depth_test;     /* 0/1 */
    uint32_t depth_write;    /* 0/1 */
    uint32_t depth_compare;  /* 0=Less, 1=LessOrEqual, 2=Greater, 3=GreaterOrEqual, 4=Always */
    uint32_t topology;       /* 0=TriangleList, 1=TriangleStrip, 2=LineList */
    uint32_t depth_only;     /* 0/1 */
    uint32_t vertex_stride;
} VLCustomMatDesc;

typedef struct {
    int            in_use;
    uint32_t       view_type;
    uint32_t       width;
    uint32_t       height;
    uint32_t       depth;
    uint32_t       layers;
    VkImage        img;
    VkDeviceMemory mem;
    VkImageView    view;
    VkSampler      sampler;
} VLCustomTex;

typedef struct {
    int                   in_use;
    uint32_t              vertex_stride;
    uint32_t              depth_only;
    VkShaderModule        vert_mod;
    VkShaderModule        frag_mod;
    VkDescriptorSetLayout g2_dsl;
    VkDescriptorSet       g2_ds;
    VkPipelineLayout      layout;
    VkPipeline            pipe;
} VLCustomPipe;

typedef struct {
    int                   initialized;
    VkDescriptorPool      pool;
    VkDescriptorSetLayout g0_dsl;
    VkDescriptorSet       g0_ds;
    VkDescriptorSetLayout g1_dsl;
    VkDescriptorSet       g1_ds;
    VLBuffer              view_ubo;
    VLBuffer              globals_ubo;
    VLBuffer              lights_ubo;
    VLBuffer              mesh_ubo;
    VLBuffer              mat_ubo;
    VLBuffer              vbuf;
    VLBuffer              ibuf;
    VLCustomTex           textures[VL_CM_MAX_TEXTURES + 1u];
    VLCustomPipe          pipes[VL_CM_MAX_PIPELINES + 1u];
} VLCustomMatState;

static VLCustomMatState g_cm_state[VL_MAX_CONTEXTS];

static VLCustomMatState* vl_cm_get_state(VLContext* c) {
    ptrdiff_t idx = c - g_ctxs;
    if (idx < 0 || idx >= VL_MAX_CONTEXTS) return NULL;
    return &g_cm_state[idx];
}

static uint32_t vl_cm_map_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return VK_FORMAT_R8G8B8A8_SRGB;
        case 1u: return VK_FORMAT_R8G8B8A8_UNORM;
        case 2u: return VK_FORMAT_R8_UNORM;
        case 3u: return VK_FORMAT_D32_SFLOAT;
        case 4u: return VK_FORMAT_R16G16B16A16_SFLOAT;
        case 5u: return VK_FORMAT_R16_UNORM;
        case 6u: return VK_FORMAT_R16G16B16A16_UNORM;
        default: return VK_FORMAT_R8G8B8A8_UNORM;
    }
}

static uint32_t vl_cm_fmt_bpp(uint32_t fmt) {
    switch (fmt) {
        case 2u: return 1u;
        case 5u: return 2u;
        case 4u:
        case 6u: return 8u;
        default: return 4u;
    }
}

static uint32_t vl_cm_map_vattr_fmt(uint32_t code) {
    switch (code) {
        case VL_CM_VATTR_VEC2F: return VK_FORMAT_R32G32_SFLOAT;
        case VL_CM_VATTR_VEC3F: return VK_FORMAT_R32G32B32_SFLOAT;
        case VL_CM_VATTR_VEC4F: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case VL_CM_VATTR_U32:   return VK_FORMAT_R32_UINT;
        case VL_CM_VATTR_I32:   return VK_FORMAT_R32_SINT;
        case VL_CM_VATTR_VEC4U: return VK_FORMAT_R32G32B32A32_UINT;
        default:                return VK_FORMAT_R32G32B32_SFLOAT;
    }
}

static int vl_cm_ensure_init(VLContext* c, VLCustomMatState* st) {
    if (st->initialized) return VL_VK_OK;

    VkDescriptorPoolSize sizes[5] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         128u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,          64u },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,          256u },
        { VK_DESCRIPTOR_TYPE_SAMPLER,                128u },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 128u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.flags = 0x01u; /* FREE_DESCRIPTOR_SET_BIT */
    dpci.maxSets = 96u;
    dpci.poolSizeCount = 5u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &st->pool) != VK_SUCCESS) {
        vl_set_err("custom_material vkCreateDescriptorPool failed");
        return VL_VK_ERR_INTERNAL;
    }

    /* Group 0: View(0), Globals(1), Lights(2) */
    VkDescriptorSetLayoutBinding g0b[3] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    VkDescriptorSetLayoutCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dci.bindingCount = 3u;
    dci.pBindings = g0b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->g0_dsl) != VK_SUCCESS) {
        vl_set_err("custom_material g0 dsl failed");
        return VL_VK_ERR_INTERNAL;
    }

    /* Group 1: Mesh(0) */
    VkDescriptorSetLayoutBinding g1b[1] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
    };
    dci.bindingCount = 1u;
    dci.pBindings = g1b;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dci, NULL, &st->g1_dsl) != VK_SUCCESS) {
        vl_set_err("custom_material g1 dsl failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkDescriptorSetAllocateInfo ai = {0};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = st->pool;
    ai.descriptorSetCount = 1u;
    ai.pSetLayouts = &st->g0_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->g0_ds) != VK_SUCCESS) {
        vl_set_err("custom_material alloc g0_ds failed");
        return VL_VK_ERR_INTERNAL;
    }
    ai.pSetLayouts = &st->g1_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &ai, &st->g1_ds) != VK_SUCCESS) {
        vl_set_err("custom_material alloc g1_ds failed");
        return VL_VK_ERR_INTERNAL;
    }

    st->initialized = 1;
    return VL_VK_OK;
}

static void vl_cm_destroy_tex_slot(VLContext* c, VLCustomTex* t) {
    if (t->sampler) { g_vk.vkDestroySampler(c->device, t->sampler, NULL); t->sampler = VK_NULL_HANDLE; }
    if (t->view)    { g_vk.vkDestroyImageView(c->device, t->view, NULL); t->view = VK_NULL_HANDLE; }
    if (t->img)     { g_vk.vkDestroyImage(c->device, t->img, NULL); t->img = VK_NULL_HANDLE; }
    if (t->mem)     { g_vk.vkFreeMemory(c->device, t->mem, NULL); t->mem = VK_NULL_HANDLE; }
    memset(t, 0, sizeof(*t));
}

static void vl_cm_destroy_pipe_slot(VLContext* c, VLCustomPipe* p) {
    if (p->pipe)     { g_vk.vkDestroyPipeline(c->device, p->pipe, NULL); p->pipe = VK_NULL_HANDLE; }
    if (p->layout)   { g_vk.vkDestroyPipelineLayout(c->device, p->layout, NULL); p->layout = VK_NULL_HANDLE; }
    if (p->g2_dsl)   { g_vk.vkDestroyDescriptorSetLayout(c->device, p->g2_dsl, NULL); p->g2_dsl = VK_NULL_HANDLE; }
    if (p->vert_mod) { g_vk.vkDestroyShaderModule(c->device, p->vert_mod, NULL); p->vert_mod = VK_NULL_HANDLE; }
    if (p->frag_mod) { g_vk.vkDestroyShaderModule(c->device, p->frag_mod, NULL); p->frag_mod = VK_NULL_HANDLE; }
    memset(p, 0, sizeof(*p));
}

static void vl_cleanup_custom_mat_slot(VLContext* c) {
    VLCustomMatState* st = vl_cm_get_state(c);
    if (!st || !st->initialized) return;
    for (uint32_t i = 1; i <= VL_CM_MAX_PIPELINES; i++) {
        if (st->pipes[i].in_use) vl_cm_destroy_pipe_slot(c, &st->pipes[i]);
    }
    for (uint32_t i = 1; i <= VL_CM_MAX_TEXTURES; i++) {
        if (st->textures[i].in_use) vl_cm_destroy_tex_slot(c, &st->textures[i]);
    }
    vl_destroy_buffer(c->device, &st->view_ubo);
    vl_destroy_buffer(c->device, &st->globals_ubo);
    vl_destroy_buffer(c->device, &st->lights_ubo);
    vl_destroy_buffer(c->device, &st->mesh_ubo);
    vl_destroy_buffer(c->device, &st->mat_ubo);
    vl_destroy_buffer(c->device, &st->vbuf);
    vl_destroy_buffer(c->device, &st->ibuf);
    if (st->g0_dsl) g_vk.vkDestroyDescriptorSetLayout(c->device, st->g0_dsl, NULL);
    if (st->g1_dsl) g_vk.vkDestroyDescriptorSetLayout(c->device, st->g1_dsl, NULL);
    if (st->pool)   g_vk.vkDestroyDescriptorPool(c->device, st->pool, NULL);
    memset(st, 0, sizeof(*st));
}

static int vl_cm_upload_tex_generic(VLContext* c, VLCustomMatState* st,
                                    uint32_t img_type, uint32_t view_type, uint32_t img_flags,
                                    uint32_t w, uint32_t h, uint32_t depth, uint32_t layers,
                                    uint32_t fmt_code,
                                    uint32_t mag_f, uint32_t min_f, uint32_t mip_f,
                                    uint32_t addr_u, uint32_t addr_v, uint32_t addr_w,
                                    const uint8_t* pixels, uint32_t pixel_len,
                                    uint32_t* out_tex_id) {
    if (!pixels || !out_tex_id || w == 0 || h == 0 || depth == 0 || layers == 0) {
        vl_set_err("invalid custom texture arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t bpp = vl_cm_fmt_bpp(fmt_code);
    uint64_t need = (uint64_t)w * (uint64_t)h * (uint64_t)depth * (uint64_t)layers * (uint64_t)bpp;
    if (need == 0 || need > (uint64_t)pixel_len) {
        vl_set_err("custom texture pixel buffer too small");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint32_t slot = 0;
    for (uint32_t i = 1; i <= VL_CM_MAX_TEXTURES; i++) {
        if (!st->textures[i].in_use) { slot = i; break; }
    }
    if (slot == 0) {
        vl_set_err("custom texture table full (max 64)");
        return VL_VK_ERR_CAPACITY;
    }

    int rc = vl_ensure_staging_upload(c, (VkDeviceSize)need);
    if (rc != VL_VK_OK) return rc;
    memcpy(c->staging_upload_mapped, pixels, (size_t)need);

    VLCustomTex* t = &st->textures[slot];
    memset(t, 0, sizeof(*t));
    uint32_t vk_fmt = vl_cm_map_fmt(fmt_code);

    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.flags = img_flags;
    ici.imageType = img_type;
    ici.format = vk_fmt;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = depth;
    ici.mipLevels = 1u;
    ici.arrayLayers = layers;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &t->img) != VK_SUCCESS) {
        vl_set_err("custom texture vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, t->img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) {
        vl_cm_destroy_tex_slot(c, t);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &t->mem) != VK_SUCCESS ||
        g_vk.vkBindImageMemory(c->device, t->img, t->mem, 0) != VK_SUCCESS) {
        vl_cm_destroy_tex_slot(c, t);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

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
    b0.subresourceRange.aspectMask = (fmt_code == 3u) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = 1u;
    b0.subresourceRange.layerCount = layers;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              0, 0, NULL, 0, NULL, 1, &b0);

    VkBufferImageCopy bic = {0};
    bic.imageSubresource.aspectMask = b0.subresourceRange.aspectMask;
    bic.imageSubresource.layerCount = layers;
    bic.imageExtent.width = w;
    bic.imageExtent.height = h;
    bic.imageExtent.depth = depth;
    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, c->staging_upload_buf, t->img, VK_IMAGE_LAYOUT_TRANSFER_DST, 1u, &bic);

    VkImageMemoryBarrier b1 = b0;
    b1.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    b1.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b1.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                              0, 0, NULL, 0, NULL, 1, &b1);

    g_vk.vkEndCommandBuffer(c->cmd_buf);
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_cm_destroy_tex_slot(c, t);
        return VL_VK_ERR_DEVICE_LOST;
    }

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = t->img;
    ivci.viewType = view_type;
    ivci.format = vk_fmt;
    ivci.subresourceRange.aspectMask = b0.subresourceRange.aspectMask;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = layers;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &t->view) != VK_SUCCESS) {
        vl_cm_destroy_tex_slot(c, t);
        return VL_VK_ERR_INTERNAL;
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = vl_map_filter(mag_f);
    sci.minFilter = vl_map_filter(min_f);
    sci.mipmapMode = mip_f == 0u ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sci.addressModeU = vl_map_addr(addr_u);
    sci.addressModeV = vl_map_addr(addr_v);
    sci.addressModeW = vl_map_addr(addr_w);
    sci.maxLod = 1.0f;
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &t->sampler) != VK_SUCCESS) {
        vl_cm_destroy_tex_slot(c, t);
        return VL_VK_ERR_INTERNAL;
    }

    t->in_use = 1;
    t->view_type = view_type;
    t->width = w;
    t->height = h;
    t->depth = depth;
    t->layers = layers;
    *out_tex_id = slot;
    return VL_VK_OK;
}

int32_t vl_vk_upload_texture_array(uint64_t handle,
                                   uint32_t w, uint32_t h, uint32_t layers, uint32_t fmt_code,
                                   uint32_t mag_f, uint32_t min_f, uint32_t mip_f,
                                   uint32_t addr_u, uint32_t addr_v,
                                   const uint8_t* pixels, uint32_t pixel_len,
                                   uint32_t* out_tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLCustomMatState* st = vl_cm_get_state(c);
    int rc = vl_cm_ensure_init(c, st);
    if (rc != VL_VK_OK) return rc;
    return vl_cm_upload_tex_generic(c, st, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D_ARRAY, 0u,
                                    w, h, 1u, layers, fmt_code,
                                    mag_f, min_f, mip_f, addr_u, addr_v, addr_u,
                                    pixels, pixel_len, out_tex_id);
}

int32_t vl_vk_upload_texture_3d(uint64_t handle,
                                uint32_t w, uint32_t h, uint32_t depth, uint32_t fmt_code,
                                uint32_t mag_f, uint32_t min_f,
                                uint32_t addr_u, uint32_t addr_v, uint32_t addr_w,
                                const uint8_t* pixels, uint32_t pixel_len,
                                uint32_t* out_tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLCustomMatState* st = vl_cm_get_state(c);
    int rc = vl_cm_ensure_init(c, st);
    if (rc != VL_VK_OK) return rc;
    return vl_cm_upload_tex_generic(c, st, VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D, 0u,
                                    w, h, depth, 1u, fmt_code,
                                    mag_f, min_f, 0u, addr_u, addr_v, addr_w,
                                    pixels, pixel_len, out_tex_id);
}

int32_t vl_vk_destroy_custom_texture(uint64_t handle, uint32_t tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLCustomMatState* st = vl_cm_get_state(c);
    if (!st || !st->initialized || tex_id == 0 || tex_id > VL_CM_MAX_TEXTURES || !st->textures[tex_id].in_use) {
        return VL_VK_ERR_INVALID_ARG;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_cm_destroy_tex_slot(c, &st->textures[tex_id]);
    return VL_VK_OK;
}

int32_t vl_vk_create_custom_material_pipeline(uint64_t handle,
                                              const uint8_t* vert_spv, uint32_t vert_len,
                                              const uint8_t* vert_entry, uint32_t vert_entry_len,
                                              const uint8_t* frag_spv, uint32_t frag_len,
                                              const uint8_t* frag_entry, uint32_t frag_entry_len,
                                              const VLCustomMatDesc* desc,
                                              const VLCustomVertexAttr* attrs, uint32_t attr_count,
                                              const VLCustomBindEntry* g2_binds, uint32_t g2_count,
                                              uint32_t* out_pipe_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!desc || !out_pipe_id || !vert_spv || vert_len == 0 ||
        attr_count == 0 || attr_count > VL_CM_MAX_ATTRS || g2_count > VL_CM_MAX_BINDINGS) {
        vl_set_err("invalid custom material pipeline arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    *out_pipe_id = 0;

    VLCustomMatState* st = vl_cm_get_state(c);
    int rc = vl_cm_ensure_init(c, st);
    if (rc != VL_VK_OK) return rc;

    uint32_t slot = 0;
    for (uint32_t i = 1; i <= VL_CM_MAX_PIPELINES; i++) {
        if (!st->pipes[i].in_use) { slot = i; break; }
    }
    if (slot == 0) {
        vl_set_err("custom material pipeline table full (max 32)");
        return VL_VK_ERR_CAPACITY;
    }

    VLCustomPipe* p = &st->pipes[slot];
    memset(p, 0, sizeof(*p));

    rc = vl_create_shader_mod(c->device, vert_spv, vert_len, &p->vert_mod);
    if (rc != VL_VK_OK) return rc;
    if (!desc->depth_only && frag_spv && frag_len > 0) {
        rc = vl_create_shader_mod(c->device, frag_spv, frag_len, &p->frag_mod);
        if (rc != VL_VK_OK) { vl_cm_destroy_pipe_slot(c, p); return rc; }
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
    VkDescriptorSetLayoutCreateInfo dslci = {0};
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = g2_count;
    dslci.pBindings = g2_count > 0 ? b2 : NULL;
    if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &p->g2_dsl) != VK_SUCCESS) {
        vl_cm_destroy_pipe_slot(c, p);
        vl_set_err("custom material g2 dsl failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetAllocateInfo dsai = {0};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = st->pool;
    dsai.descriptorSetCount = 1u;
    dsai.pSetLayouts = &p->g2_dsl;
    if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &p->g2_ds) != VK_SUCCESS) {
        vl_cm_destroy_pipe_slot(c, p);
        vl_set_err("custom material alloc g2_ds failed");
        return VL_VK_ERR_PIPELINE;
    }

    VkDescriptorSetLayout set_layouts[3] = { st->g0_dsl, st->g1_dsl, p->g2_dsl };
    VkPipelineLayoutCreateInfo plci = {0};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 3u;
    plci.pSetLayouts = set_layouts;
    if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &p->layout) != VK_SUCCESS) {
        vl_cm_destroy_pipe_slot(c, p);
        vl_set_err("custom material pipeline layout failed");
        return VL_VK_ERR_PIPELINE;
    }

    char v_name[64];
    char f_name[64];
    uint32_t vn = (vert_entry && vert_entry_len > 0) ? (vert_entry_len < 63u ? vert_entry_len : 63u) : 0u;
    if (vn > 0) { memcpy(v_name, vert_entry, vn); v_name[vn] = '\0'; } else { strcpy(v_name, "main"); }
    uint32_t fn = (frag_entry && frag_entry_len > 0) ? (frag_entry_len < 63u ? frag_entry_len : 63u) : 0u;
    if (fn > 0) { memcpy(f_name, frag_entry, fn); f_name[fn] = '\0'; } else { strcpy(f_name, "main"); }

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = p->vert_mod;
    stages[0].pName = v_name;
    uint32_t stage_count = 1u;
    if (p->frag_mod) {
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = p->frag_mod;
        stages[1].pName = f_name;
        stage_count = 2u;
    }

    VkVertexInputBindingDescription vbind = { 0u, desc->vertex_stride, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription vattrs[VL_CM_MAX_ATTRS];
    for (uint32_t i = 0; i < attr_count; i++) {
        vattrs[i].location = attrs[i].location;
        vattrs[i].binding = 0u;
        vattrs[i].format = vl_cm_map_vattr_fmt(attrs[i].format_code);
        vattrs[i].offset = attrs[i].offset;
    }
    VkPipelineVertexInputStateCreateInfo vi = {0};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi.vertexBindingDescriptionCount = 1u;
    vi.pVertexBindingDescriptions = &vbind;
    vi.vertexAttributeDescriptionCount = attr_count;
    vi.pVertexAttributeDescriptions = vattrs;

    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = (desc->topology == 1u) ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                : (desc->topology == 2u) ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST
                : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1u;
    vp.scissorCount = 1u;

    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = (desc->cull_mode == 1u) ? VK_CULL_MODE_FRONT_BIT
                : (desc->cull_mode == 2u) ? VK_CULL_MODE_BACK_BIT
                : VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds = {0};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds.depthTestEnable = desc->depth_test ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = desc->depth_write ? VK_TRUE : VK_FALSE;
    switch (desc->depth_compare) {
        case 0u: ds.depthCompareOp = VK_COMPARE_OP_LESS; break;
        case 2u: ds.depthCompareOp = VK_COMPARE_OP_GREATER; break;
        case 3u: ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL; break;
        case 4u: ds.depthCompareOp = VK_COMPARE_OP_ALWAYS; break;
        default: ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL; break;
    }

    VkPipelineColorBlendAttachmentState cba = {0};
    cba.colorWriteMask = desc->depth_only ? 0u : VK_COLOR_COMPONENT_RGBA;
    if (desc->blend_mode == 1u) { /* AlphaBlend */
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (desc->blend_mode == 2u) { /* Premultiplied */
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (desc->blend_mode == 3u) { /* Additive */
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    VkPipelineColorBlendStateCreateInfo cb = {0};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb.attachmentCount = 1u;
    cb.pAttachments = &cba;

    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2u;
    dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = stage_count;
    gpci.pStages = stages;
    gpci.pVertexInputState = &vi;
    gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp;
    gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms;
    gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb;
    gpci.pDynamicState = &dyn;
    gpci.layout = p->layout;
    gpci.renderPass = c->offscreen_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1u, &gpci, NULL, &p->pipe) != VK_SUCCESS) {
        vl_cm_destroy_pipe_slot(c, p);
        vl_set_err("custom material vkCreateGraphicsPipelines failed");
        return VL_VK_ERR_PIPELINE;
    }

    p->in_use = 1;
    p->vertex_stride = desc->vertex_stride;
    p->depth_only = desc->depth_only;
    *out_pipe_id = slot;
    return VL_VK_OK;
}

int32_t vl_vk_draw_custom_material_offscreen(uint64_t handle, uint32_t pipe_id,
                                             const float* clear_rgba4,
                                             const uint8_t* view_ubo, uint32_t view_len,
                                             const uint8_t* globals_ubo, uint32_t globals_len,
                                             const uint8_t* lights_ubo, uint32_t lights_len,
                                             const uint8_t* mesh_ubo, uint32_t mesh_len,
                                             const uint8_t* mat_ubo, uint32_t mat_len,
                                             const uint32_t* tex_bindings, const uint32_t* tex_ids, uint32_t tex_count,
                                             const uint32_t* samp_bindings, const uint32_t* samp_tex_ids, uint32_t samp_count,
                                             const uint8_t* verts, uint32_t verts_bytes,
                                             const uint32_t* indices, uint32_t index_count,
                                             uint8_t* out_rgba, uint32_t out_rgba_len,
                                             VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLCustomMatState* st = vl_cm_get_state(c);
    if (!st || !st->initialized || pipe_id == 0 || pipe_id > VL_CM_MAX_PIPELINES || !st->pipes[pipe_id].in_use) {
        vl_set_err("invalid custom material pipeline id");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || (uint64_t)out_rgba_len < expected || !verts || verts_bytes == 0 || !indices || index_count == 0) {
        vl_set_err("invalid draw buffers for custom material");
        return VL_VK_ERR_INVALID_ARG;
    }

    VLCustomPipe* p = &st->pipes[pipe_id];
    uint64_t t0 = vl_now_us();

    static const uint8_t dummy_zero[256] = {0};
    uint32_t vlen = (view_ubo && view_len > 0) ? view_len : 256u;
    uint32_t glen = (globals_ubo && globals_len > 0) ? globals_len : 16u;
    uint32_t llen = (lights_ubo && lights_len > 0) ? lights_len : 64u;
    uint32_t mlen = (mesh_ubo && mesh_len > 0) ? mesh_len : 144u;
    uint32_t ulen = (mat_ubo && mat_len > 0) ? mat_len : 64u;

    int rc = vl_ensure_buffer(c, &st->view_ubo, vlen, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->view_ubo.mapped, (view_ubo && view_len > 0) ? view_ubo : dummy_zero, vlen);

    rc = vl_ensure_buffer(c, &st->globals_ubo, glen, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->globals_ubo.mapped, (globals_ubo && globals_len > 0) ? globals_ubo : dummy_zero, glen);

    rc = vl_ensure_buffer(c, &st->lights_ubo, llen, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->lights_ubo.mapped, (lights_ubo && lights_len > 0) ? lights_ubo : dummy_zero, llen);

    rc = vl_ensure_buffer(c, &st->mesh_ubo, mlen, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->mesh_ubo.mapped, (mesh_ubo && mesh_len > 0) ? mesh_ubo : dummy_zero, mlen);

    rc = vl_ensure_buffer(c, &st->mat_ubo, ulen, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->mat_ubo.mapped, (mat_ubo && mat_len > 0) ? mat_ubo : dummy_zero, ulen);

    rc = vl_ensure_buffer(c, &st->vbuf, verts_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->vbuf.mapped, verts, verts_bytes);

    VkDeviceSize ibytes = (VkDeviceSize)index_count * 4ULL;
    rc = vl_ensure_buffer(c, &st->ibuf, ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(st->ibuf.mapped, indices, (size_t)ibytes);

    /* Update Group 0 & Group 1 descriptors */
    VkDescriptorBufferInfo bi_v = { st->view_ubo.buf, 0, vlen };
    VkDescriptorBufferInfo bi_g = { st->globals_ubo.buf, 0, glen };
    VkDescriptorBufferInfo bi_l = { st->lights_ubo.buf, 0, llen };
    VkDescriptorBufferInfo bi_m = { st->mesh_ubo.buf, 0, mlen };
    VkWriteDescriptorSet w01[4];
    memset(w01, 0, sizeof(w01));
    w01[0].sType = w01[1].sType = w01[2].sType = w01[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w01[0].dstSet = st->g0_ds; w01[0].dstBinding = 0u; w01[0].descriptorCount = 1u; w01[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w01[0].pBufferInfo = &bi_v;
    w01[1].dstSet = st->g0_ds; w01[1].dstBinding = 1u; w01[1].descriptorCount = 1u; w01[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w01[1].pBufferInfo = &bi_g;
    w01[2].dstSet = st->g0_ds; w01[2].dstBinding = 2u; w01[2].descriptorCount = 1u; w01[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w01[2].pBufferInfo = &bi_l;
    w01[3].dstSet = st->g1_ds; w01[3].dstBinding = 0u; w01[3].descriptorCount = 1u; w01[3].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w01[3].pBufferInfo = &bi_m;
    g_vk.vkUpdateDescriptorSets(c->device, 4u, w01, 0, NULL);

    /* Update Group 2 custom material descriptors */
    VkWriteDescriptorSet w2[VL_CM_MAX_BINDINGS];
    VkDescriptorBufferInfo bi_mat = { st->mat_ubo.buf, 0, ulen };
    VkDescriptorImageInfo ii_arr[VL_CM_MAX_BINDINGS];
    memset(w2, 0, sizeof(w2));
    memset(ii_arr, 0, sizeof(ii_arr));
    uint32_t wc = 0u;
    if (mat_ubo && mat_len > 0) {
        w2[wc].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w2[wc].dstSet = p->g2_ds;
        w2[wc].dstBinding = 0u;
        w2[wc].descriptorCount = 1u;
        w2[wc].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        w2[wc].pBufferInfo = &bi_mat;
        wc++;
    }
    for (uint32_t i = 0; i < tex_count && wc < VL_CM_MAX_BINDINGS; i++) {
        uint32_t tid = tex_ids[i];
        if (tid == 0 || tid > VL_CM_MAX_TEXTURES || !st->textures[tid].in_use) continue;
        ii_arr[wc].imageView = st->textures[tid].view;
        ii_arr[wc].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
        w2[wc].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w2[wc].dstSet = p->g2_ds;
        w2[wc].dstBinding = tex_bindings[i];
        w2[wc].descriptorCount = 1u;
        w2[wc].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        w2[wc].pImageInfo = &ii_arr[wc];
        wc++;
    }
    for (uint32_t i = 0; i < samp_count && wc < VL_CM_MAX_BINDINGS; i++) {
        uint32_t tid = samp_tex_ids[i];
        if (tid == 0 || tid > VL_CM_MAX_TEXTURES || !st->textures[tid].in_use) continue;
        ii_arr[wc].sampler = st->textures[tid].sampler;
        w2[wc].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w2[wc].dstSet = p->g2_ds;
        w2[wc].dstBinding = samp_bindings[i];
        w2[wc].descriptorCount = 1u;
        w2[wc].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        w2[wc].pImageInfo = &ii_arr[wc];
        wc++;
    }
    if (wc > 0) {
        g_vk.vkUpdateDescriptorSets(c->device, wc, w2, 0, NULL);
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi);

    VkClearValue clears[2];
    memset(clears, 0, sizeof(clears));
    if (clear_rgba4) {
        clears[0].color.float32[0] = clear_rgba4[0];
        clears[0].color.float32[1] = clear_rgba4[1];
        clears[0].color.float32[2] = clear_rgba4[2];
        clears[0].color.float32[3] = clear_rgba4[3];
    } else {
        clears[0].color.float32[3] = 1.0f;
    }
    clears[1].depthStencil.depth = 1.0f;

    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = c->offscreen_rp;
    rpbi.framebuffer = c->offscreen_fb;
    rpbi.renderArea.extent.width = c->width;
    rpbi.renderArea.extent.height = c->height;
    rpbi.clearValueCount = 2u;
    rpbi.pClearValues = clears;
    g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);

    VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {c->width, c->height} };
    g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1u, &vp);
    g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1u, &sc);

    VkDescriptorSet sets[3] = { st->g0_ds, st->g1_ds, p->g2_ds };
    VkDeviceSize zero = 0;
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, p->pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, p->layout, 0u, 3u, sets, 0u, NULL);
    g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0u, 1u, &st->vbuf.buf, &zero);
    g_vk.vkCmdBindIndexBuffer(c->cmd_buf, st->ibuf.buf, 0u, VK_INDEX_TYPE_UINT32);
    g_vk.vkCmdDrawIndexed(c->cmd_buf, index_count, 1u, 0u, 0, 0u);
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
    bar.subresourceRange.levelCount = 1u;
    bar.subresourceRange.layerCount = 1u;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1u, &bar);
    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1u;
    region.imageExtent.width = c->width;
    region.imageExtent.height = c->height;
    region.imageExtent.depth = 1u;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1u, &region);
    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1u, &hbar, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1u, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1u, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1u, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    if (out_stats) {
        out_stats->draw_calls = 1u;
        out_stats->triangles = index_count / 3u;
        out_stats->vertices_3d = p->vertex_stride > 0 ? verts_bytes / p->vertex_stride : 0u;
        out_stats->vertices_2d = 0u;
        out_stats->gpu_time_us = vl_now_us() - t0;
    }
    return VL_VK_OK;
}

int32_t vl_vk_destroy_custom_material_pipeline(uint64_t handle, uint32_t pipe_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLCustomMatState* st = vl_cm_get_state(c);
    if (!st || !st->initialized || pipe_id == 0 || pipe_id > VL_CM_MAX_PIPELINES || !st->pipes[pipe_id].in_use) {
        return VL_VK_ERR_INVALID_ARG;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_cm_destroy_pipe_slot(c, &st->pipes[pipe_id]);
    return VL_VK_OK;
}
