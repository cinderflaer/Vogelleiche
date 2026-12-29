/*
 * vl_vulkan_rt.inc - Hardware Ray Tracing (VK_KHR_acceleration_structure + VK_KHR_ray_query)
 *
 * Included by vl_vulkan.c. Implements:
 *   - vl_vk_supports_hardware_ray_tracing
 *   - vl_vk_rt_create_blas / vl_vk_rt_destroy_blas
 *   - vl_vk_rt_build_tlas
 *   - vl_vk_rt_set_shadow_pipeline / vl_vk_rt_dispatch_shadow_rays
 *   - vl_vk_rt_set_gi_pipeline / vl_vk_rt_dispatch_gi_rays
 */

typedef uint64_t VkAccelerationStructureKHR;
typedef uint64_t VkDeviceAddress;

#define VL_MAX_RT_BLAS 256u

#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR      1000150000
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR      1000150002
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR  1000150004
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR  1000150005
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR                 1000150006
#define VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR     1000150007
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR              1000150017
#define VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR         1000150020
#define VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO                          1000244001
#define VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO                          1000060000

#define VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR                         1000150000
#define VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT                             0x00020000u
#define VK_BUFFER_USAGE_AS_BUILD_INPUT_READ_ONLY_BIT_KHR                      0x00080000u
#define VK_BUFFER_USAGE_AS_STORAGE_BIT_KHR                                    0x00100000u
#define VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT                                 0x00000002u
#define VK_PIPELINE_STAGE_AS_BUILD_BIT_KHR                                    0x02000000u
#define VK_ACCESS_AS_READ_BIT_KHR                                             0x00200000u
#define VK_ACCESS_AS_WRITE_BIT_KHR                                            0x00400000u

#define VK_AS_TYPE_TOP_LEVEL_KHR          0u
#define VK_AS_TYPE_BOTTOM_LEVEL_KHR       1u
#define VK_AS_BUILD_TYPE_DEVICE_KHR       1u
#define VK_AS_BUILD_MODE_BUILD_KHR        0u
#define VK_AS_BUILD_PREFER_FAST_TRACE_BIT 0x00000004u
#define VK_GEOMETRY_TYPE_TRIANGLES_KHR    0u
#define VK_GEOMETRY_TYPE_INSTANCES_KHR    2u
#define VK_GEOMETRY_OPAQUE_BIT_KHR        0x00000001u

typedef union {
    VkDeviceAddress deviceAddress;
    void*           hostAddress;
} VL_VkDeviceOrHostAddressKHR;

typedef union {
    VkDeviceAddress deviceAddress;
    const void*     hostAddress;
} VL_VkDeviceOrHostAddressConstKHR;

typedef struct {
    uint32_t                         sType;
    const void*                      pNext;
    uint32_t                         vertexFormat;
    VL_VkDeviceOrHostAddressConstKHR vertexData;
    VkDeviceSize                     vertexStride;
    uint32_t                         maxVertex;
    uint32_t                         indexType;
    VL_VkDeviceOrHostAddressConstKHR indexData;
    VL_VkDeviceOrHostAddressConstKHR transformData;
} VL_VkASGeometryTrianglesKHR;
_Static_assert(sizeof(VL_VkASGeometryTrianglesKHR) == 64, "VkAccelerationStructureGeometryTrianglesDataKHR mismatch");

typedef struct {
    uint32_t                         sType;
    const void*                      pNext;
    VkBool32                         arrayOfPointers;
    VL_VkDeviceOrHostAddressConstKHR data;
} VL_VkASGeometryInstancesKHR;
_Static_assert(sizeof(VL_VkASGeometryInstancesKHR) == 32, "VkAccelerationStructureGeometryInstancesDataKHR mismatch");

typedef union {
    VL_VkASGeometryTrianglesKHR triangles;
    uint8_t                     pad_aabbs[64];
    VL_VkASGeometryInstancesKHR instances;
} VL_VkASGeometryDataKHR;

typedef struct {
    uint32_t               sType;
    const void*            pNext;
    uint32_t               geometryType;
    VL_VkASGeometryDataKHR geometry;
    VkFlags                flags;
} VL_VkASGeometryKHR;
_Static_assert(sizeof(VL_VkASGeometryKHR) == 96, "VkAccelerationStructureGeometryKHR mismatch");

typedef struct {
    uint32_t                  sType;
    const void*               pNext;
    uint32_t                  type;
    VkFlags                   flags;
    uint32_t                  mode;
    VkAccelerationStructureKHR srcAccelerationStructure;
    VkAccelerationStructureKHR dstAccelerationStructure;
    uint32_t                  geometryCount;
    const VL_VkASGeometryKHR* pGeometries;
    const VL_VkASGeometryKHR* const* ppGeometries;
    VL_VkDeviceOrHostAddressKHR scratchData;
} VL_VkASBuildGeometryInfoKHR;
_Static_assert(sizeof(VL_VkASBuildGeometryInfoKHR) == 80, "VkAccelerationStructureBuildGeometryInfoKHR mismatch");

typedef struct {
    uint32_t     sType;
    void*        pNext;
    VkDeviceSize accelerationStructureSize;
    VkDeviceSize updateScratchSize;
    VkDeviceSize buildScratchSize;
} VL_VkASBuildSizesInfoKHR;
_Static_assert(sizeof(VL_VkASBuildSizesInfoKHR) == 40, "VkAccelerationStructureBuildSizesInfoKHR mismatch");

typedef struct {
    uint32_t primitiveCount;
    uint32_t primitiveOffset;
    uint32_t firstVertex;
    uint32_t transformOffset;
} VL_VkASBuildRangeInfoKHR;
_Static_assert(sizeof(VL_VkASBuildRangeInfoKHR) == 16, "VkAccelerationStructureBuildRangeInfoKHR mismatch");

typedef struct {
    uint32_t                   sType;
    const void*                pNext;
    VkFlags                    createFlags;
    VkBuffer                   buffer;
    VkDeviceSize               offset;
    VkDeviceSize               size;
    uint32_t                   type;
    VkDeviceAddress            deviceAddress;
} VL_VkASCreateInfoKHR;
_Static_assert(sizeof(VL_VkASCreateInfoKHR) == 64, "VkAccelerationStructureCreateInfoKHR mismatch");

typedef struct {
    uint32_t                   sType;
    const void*                pNext;
    VkAccelerationStructureKHR accelerationStructure;
} VL_VkASDeviceAddressInfoKHR;
_Static_assert(sizeof(VL_VkASDeviceAddressInfoKHR) == 24, "VkAccelerationStructureDeviceAddressInfoKHR mismatch");

typedef struct {
    uint32_t                          sType;
    const void*                       pNext;
    uint32_t                          accelerationStructureCount;
    const VkAccelerationStructureKHR* pAccelerationStructures;
} VL_VkWriteDescriptorSetASKHR;
_Static_assert(sizeof(VL_VkWriteDescriptorSetASKHR) == 32, "VkWriteDescriptorSetAccelerationStructureKHR mismatch");

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkBuffer buffer;
} VL_VkBufferDeviceAddressInfo;
_Static_assert(sizeof(VL_VkBufferDeviceAddressInfo) == 24, "VkBufferDeviceAddressInfo mismatch");

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags  flags;
    uint32_t deviceMask;
} VL_VkMemoryAllocateFlagsInfo;
_Static_assert(sizeof(VL_VkMemoryAllocateFlagsInfo) == 24, "VkMemoryAllocateFlagsInfo mismatch");

typedef VkDeviceAddress (*PFN_vkGetBufferDeviceAddress)(VkDevice, const VL_VkBufferDeviceAddressInfo*);
typedef VkResult (*PFN_vkCreateAccelerationStructureKHR)(VkDevice, const VL_VkASCreateInfoKHR*, const void*, VkAccelerationStructureKHR*);
typedef void (*PFN_vkDestroyAccelerationStructureKHR)(VkDevice, VkAccelerationStructureKHR, const void*);
typedef void (*PFN_vkGetAccelerationStructureBuildSizesKHR)(VkDevice, uint32_t, const VL_VkASBuildGeometryInfoKHR*, const uint32_t*, VL_VkASBuildSizesInfoKHR*);
typedef VkDeviceAddress (*PFN_vkGetAccelerationStructureDeviceAddressKHR)(VkDevice, const VL_VkASDeviceAddressInfoKHR*);
typedef void (*PFN_vkCmdBuildAccelerationStructuresKHR)(VkCommandBuffer, uint32_t, const VL_VkASBuildGeometryInfoKHR*, const VL_VkASBuildRangeInfoKHR* const*);

typedef struct {
    int                        in_use;
    uint32_t                   gen;
    VLBuffer                   as_buf;
    VkAccelerationStructureKHR as;
    VkDeviceAddress            addr;
} VLRTBlas;

typedef struct {
    int funcs_loaded;
    PFN_vkGetBufferDeviceAddress                  vkGetBufferDeviceAddress;
    PFN_vkCreateAccelerationStructureKHR          vkCreateAccelerationStructureKHR;
    PFN_vkDestroyAccelerationStructureKHR         vkDestroyAccelerationStructureKHR;
    PFN_vkGetAccelerationStructureBuildSizesKHR   vkGetAccelerationStructureBuildSizesKHR;
    PFN_vkGetAccelerationStructureDeviceAddressKHR vkGetAccelerationStructureDeviceAddressKHR;
    PFN_vkCmdBuildAccelerationStructuresKHR       vkCmdBuildAccelerationStructuresKHR;

    VLRTBlas                   blas[VL_MAX_RT_BLAS];
    VLBuffer                   tlas_buf;
    VkAccelerationStructureKHR tlas;
    VLBuffer                   tlas_inst_buf;
    VLBuffer                   scratch_buf;
    uint32_t                   tlas_inst_count;

    VkDescriptorPool      desc_pool;

    /* Hardware RayQuery shadow pipeline */
    VkShaderModule        sh_mod;
    VkDescriptorSetLayout sh_dsl;
    VkDescriptorSet       sh_ds;
    VkPipelineLayout      sh_layout;
    VkPipeline            sh_pipe;
    VLBuffer              sh_ubo_buf;
    VLBuffer              sh_orig_buf;
    VLBuffer              sh_dir_buf;
    VLBuffer              sh_hits_buf;
    int                   has_sh_pipe;

    /* Hardware RayQuery Solari GI visibility pipeline */
    VkShaderModule        gi_mod;
    VkDescriptorSetLayout gi_dsl;
    VkDescriptorSet       gi_ds;
    VkPipelineLayout      gi_layout;
    VkPipeline            gi_pipe;
    VLBuffer              gi_ubo_buf;
    VLBuffer              gi_pos_buf;
    VLBuffer              gi_nrm_buf;
    VLBuffer              gi_lights_buf;
    VLBuffer              gi_out_buf;
    int                   has_gi_pipe;
} VLRTState;

static VLRTState* vl_rt_state(VLContext* c) {
    if (!c->rt) {
        c->rt = calloc(1, sizeof(VLRTState));
    }
    return (VLRTState*)c->rt;
}

static int vl_rt_ensure_funcs(VLContext* c, VLRTState* rt) {
    if (rt->funcs_loaded) return VL_VK_OK;
    rt->vkGetBufferDeviceAddress = (PFN_vkGetBufferDeviceAddress)g_vk.gipa(c->instance, "vkGetBufferDeviceAddress");
    if (!rt->vkGetBufferDeviceAddress) {
        rt->vkGetBufferDeviceAddress = (PFN_vkGetBufferDeviceAddress)g_vk.gipa(c->instance, "vkGetBufferDeviceAddressKHR");
    }
    rt->vkCreateAccelerationStructureKHR = (PFN_vkCreateAccelerationStructureKHR)g_vk.gipa(c->instance, "vkCreateAccelerationStructureKHR");
    rt->vkDestroyAccelerationStructureKHR = (PFN_vkDestroyAccelerationStructureKHR)g_vk.gipa(c->instance, "vkDestroyAccelerationStructureKHR");
    rt->vkGetAccelerationStructureBuildSizesKHR = (PFN_vkGetAccelerationStructureBuildSizesKHR)g_vk.gipa(c->instance, "vkGetAccelerationStructureBuildSizesKHR");
    rt->vkGetAccelerationStructureDeviceAddressKHR = (PFN_vkGetAccelerationStructureDeviceAddressKHR)g_vk.gipa(c->instance, "vkGetAccelerationStructureDeviceAddressKHR");
    rt->vkCmdBuildAccelerationStructuresKHR = (PFN_vkCmdBuildAccelerationStructuresKHR)g_vk.gipa(c->instance, "vkCmdBuildAccelerationStructuresKHR");
    if (!rt->vkGetBufferDeviceAddress || !rt->vkCreateAccelerationStructureKHR ||
        !rt->vkDestroyAccelerationStructureKHR || !rt->vkGetAccelerationStructureBuildSizesKHR ||
        !rt->vkGetAccelerationStructureDeviceAddressKHR || !rt->vkCmdBuildAccelerationStructuresKHR) {
        vl_set_err("required VK_KHR_acceleration_structure/BDA functions missing");
        return VL_VK_ERR_UNAVAILABLE;
    }
    rt->funcs_loaded = 1;
    return VL_VK_OK;
}

static void vl_cleanup_rt_slot(VLContext* c) {
    VLRTState* rt = (VLRTState*)c->rt;
    if (!rt) return;
    if (rt->tlas && rt->vkDestroyAccelerationStructureKHR) {
        rt->vkDestroyAccelerationStructureKHR(c->device, rt->tlas, NULL);
    }
    vl_destroy_buffer(c->device, &rt->tlas_buf);
    vl_destroy_buffer(c->device, &rt->tlas_inst_buf);
    vl_destroy_buffer(c->device, &rt->scratch_buf);
    for (uint32_t i = 0u; i < VL_MAX_RT_BLAS; i++) {
        if (rt->blas[i].in_use) {
            if (rt->blas[i].as && rt->vkDestroyAccelerationStructureKHR) {
                rt->vkDestroyAccelerationStructureKHR(c->device, rt->blas[i].as, NULL);
            }
            vl_destroy_buffer(c->device, &rt->blas[i].as_buf);
            rt->blas[i].in_use = 0;
        }
    }
    vl_destroy_buffer(c->device, &rt->sh_ubo_buf);
    vl_destroy_buffer(c->device, &rt->sh_orig_buf);
    vl_destroy_buffer(c->device, &rt->sh_dir_buf);
    vl_destroy_buffer(c->device, &rt->sh_hits_buf);
    vl_destroy_buffer(c->device, &rt->gi_ubo_buf);
    vl_destroy_buffer(c->device, &rt->gi_pos_buf);
    vl_destroy_buffer(c->device, &rt->gi_nrm_buf);
    vl_destroy_buffer(c->device, &rt->gi_lights_buf);
    vl_destroy_buffer(c->device, &rt->gi_out_buf);
    if (rt->sh_pipe)   g_vk.vkDestroyPipeline(c->device, rt->sh_pipe, NULL);
    if (rt->sh_mod)    g_vk.vkDestroyShaderModule(c->device, rt->sh_mod, NULL);
    if (rt->sh_layout) g_vk.vkDestroyPipelineLayout(c->device, rt->sh_layout, NULL);
    if (rt->sh_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, rt->sh_dsl, NULL);
    if (rt->gi_pipe)   g_vk.vkDestroyPipeline(c->device, rt->gi_pipe, NULL);
    if (rt->gi_mod)    g_vk.vkDestroyShaderModule(c->device, rt->gi_mod, NULL);
    if (rt->gi_layout) g_vk.vkDestroyPipelineLayout(c->device, rt->gi_layout, NULL);
    if (rt->gi_dsl)    g_vk.vkDestroyDescriptorSetLayout(c->device, rt->gi_dsl, NULL);
    if (rt->desc_pool) g_vk.vkDestroyDescriptorPool(c->device, rt->desc_pool, NULL);
    free(rt);
    c->rt = NULL;
}

static int vl_rt_create_bda_buffer(VLContext* c, VkDeviceSize size, VkFlags usage,
                                   VkFlags mem_props_flags, VLBuffer* out_b) {
    memset(out_b, 0, sizeof(*out_b));
    if (size == 0) size = 16;
    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = size;
    bci.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (g_vk.vkCreateBuffer(c->device, &bci, NULL, &out_b->buf) != VK_SUCCESS) {
        vl_set_err("rt vkCreateBuffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetBufferMemoryRequirements(c->device, out_b->buf, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, mem_props_flags);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt < 0) {
        g_vk.vkDestroyBuffer(c->device, out_b->buf, NULL);
        out_b->buf = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VL_VkMemoryAllocateFlagsInfo afi = {0};
    afi.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
    afi.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.pNext = &afi;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &out_b->mem) != VK_SUCCESS) {
        g_vk.vkDestroyBuffer(c->device, out_b->buf, NULL);
        out_b->buf = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindBufferMemory(c->device, out_b->buf, out_b->mem, 0) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, out_b->mem, NULL);
        g_vk.vkDestroyBuffer(c->device, out_b->buf, NULL);
        out_b->mem = VK_NULL_HANDLE;
        out_b->buf = VK_NULL_HANDLE;
        return VL_VK_ERR_INTERNAL;
    }
    if ((mem_props_flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0u) {
        if (g_vk.vkMapMemory(c->device, out_b->mem, 0, size, 0, &out_b->mapped) != VK_SUCCESS) {
            vl_destroy_buffer(c->device, out_b);
            return VL_VK_ERR_INTERNAL;
        }
    }
    out_b->size = size;
    out_b->usage = bci.usage;
    return VL_VK_OK;
}

static VkDeviceAddress vl_rt_bda(VLContext* c, VLRTState* rt, VkBuffer buf) {
    VL_VkBufferDeviceAddressInfo info = {0};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
    info.buffer = buf;
    return rt->vkGetBufferDeviceAddress(c->device, &info);
}

static int vl_rt_ensure_desc_pool(VLContext* c, VLRTState* rt) {
    if (rt->desc_pool) return VL_VK_OK;
    VkDescriptorPoolSize sizes[3] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4u },
        { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 4u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 4u;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = sizes;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &rt->desc_pool) != VK_SUCCESS) {
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    return VL_VK_OK;
}

static int vl_rt_submit_build(VLContext* c, VLRTState* rt,
                              const VL_VkASBuildGeometryInfoKHR* bgi,
                              const VL_VkASBuildRangeInfoKHR* range) {
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;

    const VL_VkASBuildRangeInfoKHR* ranges[1] = { range };
    rt->vkCmdBuildAccelerationStructuresKHR(c->cmd_buf, 1u, bgi, ranges);

    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_AS_WRITE_BIT_KHR;
    mb.dstAccessMask = VK_ACCESS_AS_READ_BIT_KHR | VK_ACCESS_SHADER_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_AS_BUILD_BIT_KHR,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_AS_BUILD_BIT_KHR,
                              0u, 1u, &mb, 0u, NULL, 0u, NULL);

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
    return VL_VK_OK;
}

uint32_t vl_vk_supports_hardware_ray_tracing(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    return (c && c->supports_hw_rt) ? 1u : 0u;
}

int32_t vl_vk_rt_create_blas(uint64_t handle,
                             const float* verts_xyz_f32, uint32_t vert_count,
                             const uint32_t* indices_u32, uint32_t index_count,
                             uint64_t* out_blas_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) {
        vl_set_err("hardware ray tracing not supported on this device");
        return VL_VK_ERR_UNAVAILABLE;
    }
    if (!verts_xyz_f32 || vert_count < 3u || !indices_u32 || index_count < 3u || (index_count % 3u) != 0u || !out_blas_id) {
        vl_set_err("invalid triangle mesh inputs to vl_vk_rt_create_blas");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((uint64_t)vert_count * 12ULL > (uint64_t)INT32_MAX ||
        (uint64_t)index_count * 4ULL > (uint64_t)INT32_MAX) {
        return VL_VK_ERR_INVALID_ARG;
    }
    VLRTState* rt = vl_rt_state(c);
    if (!rt) return VL_VK_ERR_OUT_OF_MEMORY;
    int rc = vl_rt_ensure_funcs(c, rt);
    if (rc != VL_VK_OK) return rc;

    int slot = -1;
    for (uint32_t i = 0u; i < VL_MAX_RT_BLAS; i++) {
        if (!rt->blas[i].in_use) { slot = (int)i; break; }
    }
    if (slot < 0) return VL_VK_ERR_CAPACITY;

    VkDeviceSize vbytes = (VkDeviceSize)vert_count * 12ULL;
    VkDeviceSize ibytes = (VkDeviceSize)index_count * 4ULL;
    VLBuffer vbuf = {0}, ibuf = {0};
    VkFlags host_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if ((rc = vl_rt_create_bda_buffer(c, vbytes, VK_BUFFER_USAGE_AS_BUILD_INPUT_READ_ONLY_BIT_KHR, host_flags, &vbuf)) != VL_VK_OK) return rc;
    if ((rc = vl_rt_create_bda_buffer(c, ibytes, VK_BUFFER_USAGE_AS_BUILD_INPUT_READ_ONLY_BIT_KHR, host_flags, &ibuf)) != VL_VK_OK) {
        vl_destroy_buffer(c->device, &vbuf);
        return rc;
    }
    memcpy(vbuf.mapped, verts_xyz_f32, (size_t)vbytes);
    memcpy(ibuf.mapped, indices_u32, (size_t)ibytes);

    VL_VkASGeometryKHR geom;
    memset(&geom, 0, sizeof(geom));
    geom.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geom.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    geom.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
    geom.geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
    geom.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
    geom.geometry.triangles.vertexData.deviceAddress = vl_rt_bda(c, rt, vbuf.buf);
    geom.geometry.triangles.vertexStride = 12u;
    geom.geometry.triangles.maxVertex = vert_count - 1u;
    geom.geometry.triangles.indexType = VK_INDEX_TYPE_UINT32;
    geom.geometry.triangles.indexData.deviceAddress = vl_rt_bda(c, rt, ibuf.buf);

    VL_VkASBuildGeometryInfoKHR bgi;
    memset(&bgi, 0, sizeof(bgi));
    bgi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    bgi.type = VK_AS_TYPE_BOTTOM_LEVEL_KHR;
    bgi.flags = VK_AS_BUILD_PREFER_FAST_TRACE_BIT;
    bgi.mode = VK_AS_BUILD_MODE_BUILD_KHR;
    bgi.geometryCount = 1u;
    bgi.pGeometries = &geom;

    uint32_t prim_count = index_count / 3u;
    VL_VkASBuildSizesInfoKHR sizes;
    memset(&sizes, 0, sizeof(sizes));
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
    rt->vkGetAccelerationStructureBuildSizesKHR(c->device, VK_AS_BUILD_TYPE_DEVICE_KHR, &bgi, &prim_count, &sizes);

    VLBuffer as_buf = {0};
    VkDeviceSize scratch_sz = sizes.buildScratchSize < 256 ? 256 : sizes.buildScratchSize;
    scratch_sz = (scratch_sz + 255u) & ~((VkDeviceSize)255u);
    if ((rc = vl_rt_create_bda_buffer(c, sizes.accelerationStructureSize, VK_BUFFER_USAGE_AS_STORAGE_BIT_KHR, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &as_buf)) != VL_VK_OK) {
        vl_destroy_buffer(c->device, &vbuf);
        vl_destroy_buffer(c->device, &ibuf);
        return rc;
    }
    if (rt->scratch_buf.size < scratch_sz) {
        vl_destroy_buffer(c->device, &rt->scratch_buf);
        if ((rc = vl_rt_create_bda_buffer(c, scratch_sz + 256u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &rt->scratch_buf)) != VL_VK_OK) {
            vl_destroy_buffer(c->device, &as_buf);
            vl_destroy_buffer(c->device, &vbuf);
            vl_destroy_buffer(c->device, &ibuf);
            return rc;
        }
    }

    VL_VkASCreateInfoKHR asci;
    memset(&asci, 0, sizeof(asci));
    asci.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    asci.buffer = as_buf.buf;
    asci.size = sizes.accelerationStructureSize;
    asci.type = VK_AS_TYPE_BOTTOM_LEVEL_KHR;
    VkAccelerationStructureKHR blas = 0;
    if (rt->vkCreateAccelerationStructureKHR(c->device, &asci, NULL, &blas) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, &as_buf);
        vl_destroy_buffer(c->device, &vbuf);
        vl_destroy_buffer(c->device, &ibuf);
        return VL_VK_ERR_INTERNAL;
    }

    VkDeviceAddress sc_addr = (vl_rt_bda(c, rt, rt->scratch_buf.buf) + 255ULL) & ~255ULL;
    bgi.dstAccelerationStructure = blas;
    bgi.scratchData.deviceAddress = sc_addr;
    VL_VkASBuildRangeInfoKHR range = { prim_count, 0u, 0u, 0u };
    rc = vl_rt_submit_build(c, rt, &bgi, &range);

    vl_destroy_buffer(c->device, &vbuf);
    vl_destroy_buffer(c->device, &ibuf);
    if (rc != VL_VK_OK) {
        rt->vkDestroyAccelerationStructureKHR(c->device, blas, NULL);
        vl_destroy_buffer(c->device, &as_buf);
        return rc;
    }

    VL_VkASDeviceAddressInfoKHR dai = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, NULL, blas };
    uint32_t gen = rt->blas[slot].gen + 1u;
    if (gen == 0u) gen = 1u;
    rt->blas[slot].in_use = 1;
    rt->blas[slot].gen = gen;
    rt->blas[slot].as_buf = as_buf;
    rt->blas[slot].as = blas;
    rt->blas[slot].addr = rt->vkGetAccelerationStructureDeviceAddressKHR(c->device, &dai);
    *out_blas_id = ((uint64_t)gen << 32) | (uint64_t)((uint32_t)slot + 1u);
    return VL_VK_OK;
}

static VLRTBlas* vl_rt_get_blas(VLRTState* rt, uint64_t id) {
    uint32_t lo = (uint32_t)(id & 0xFFFFFFFFu);
    uint32_t hi = (uint32_t)(id >> 32);
    if (lo == 0u || lo > VL_MAX_RT_BLAS) return NULL;
    VLRTBlas* b = &rt->blas[lo - 1u];
    if (!b->in_use || b->gen != hi) return NULL;
    return b;
}

int32_t vl_vk_rt_destroy_blas(uint64_t handle, uint64_t blas_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    VLRTState* rt = (VLRTState*)c->rt;
    if (!rt) return VL_VK_ERR_INVALID_HANDLE;
    VLRTBlas* b = vl_rt_get_blas(rt, blas_id);
    if (!b) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);
    if (b->as && rt->vkDestroyAccelerationStructureKHR) {
        rt->vkDestroyAccelerationStructureKHR(c->device, b->as, NULL);
    }
    vl_destroy_buffer(c->device, &b->as_buf);
    b->as = 0;
    b->addr = 0;
    b->in_use = 0;
    return VL_VK_OK;
}

int32_t vl_vk_rt_build_tlas(uint64_t handle, const uint8_t* instances_64b, uint32_t inst_len, uint32_t inst_count) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) {
        vl_set_err("hardware ray tracing not supported on this device");
        return VL_VK_ERR_UNAVAILABLE;
    }
    if (inst_count == 0u || !instances_64b || (uint64_t)inst_len < (uint64_t)inst_count * 64ULL ||
        (uint64_t)inst_count * 64ULL > (uint64_t)INT32_MAX) {
        vl_set_err("invalid TLAS instances buffer");
        return VL_VK_ERR_INVALID_ARG;
    }
    VLRTState* rt = vl_rt_state(c);
    if (!rt) return VL_VK_ERR_OUT_OF_MEMORY;
    int rc = vl_rt_ensure_funcs(c, rt);
    if (rc != VL_VK_OK) return rc;

    VkDeviceSize ibytes = (VkDeviceSize)inst_count * 64ULL;
    VkFlags host_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    if (rt->tlas_inst_buf.size < ibytes) {
        vl_destroy_buffer(c->device, &rt->tlas_inst_buf);
        if ((rc = vl_rt_create_bda_buffer(c, ibytes, VK_BUFFER_USAGE_AS_BUILD_INPUT_READ_ONLY_BIT_KHR, host_flags, &rt->tlas_inst_buf)) != VL_VK_OK) {
            return rc;
        }
    }

    /* Resolve logical blas_id@56 -> real VkDeviceAddress while preserving exact 64B layout */
    uint8_t* dst = (uint8_t*)rt->tlas_inst_buf.mapped;
    for (uint32_t i = 0u; i < inst_count; i++) {
        const uint8_t* src_i = instances_64b + (size_t)i * 64u;
        uint8_t* dst_i = dst + (size_t)i * 64u;
        memcpy(dst_i, src_i, 64u);
        uint64_t blas_id = 0;
        memcpy(&blas_id, src_i + 56u, 8u);
        VLRTBlas* bl = vl_rt_get_blas(rt, blas_id);
        if (!bl) {
            vl_set_err("TLAS instance references unknown blas_id");
            return VL_VK_ERR_INVALID_HANDLE;
        }
        /* Zero material_id->SBT offset (0) with default flags (0), keep custom_index|mask@48 intact */
        uint32_t sbt_flags = 0u;
        memcpy(dst_i + 52u, &sbt_flags, 4u);
        memcpy(dst_i + 56u, &bl->addr, 8u);
    }

    VL_VkASGeometryKHR geom;
    memset(&geom, 0, sizeof(geom));
    geom.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geom.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geom.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geom.geometry.instances.arrayOfPointers = VK_FALSE;
    geom.geometry.instances.data.deviceAddress = vl_rt_bda(c, rt, rt->tlas_inst_buf.buf);

    VL_VkASBuildGeometryInfoKHR bgi;
    memset(&bgi, 0, sizeof(bgi));
    bgi.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    bgi.type = VK_AS_TYPE_TOP_LEVEL_KHR;
    bgi.flags = VK_AS_BUILD_PREFER_FAST_TRACE_BIT;
    bgi.mode = VK_AS_BUILD_MODE_BUILD_KHR;
    bgi.geometryCount = 1u;
    bgi.pGeometries = &geom;

    VL_VkASBuildSizesInfoKHR sizes;
    memset(&sizes, 0, sizeof(sizes));
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
    rt->vkGetAccelerationStructureBuildSizesKHR(c->device, VK_AS_BUILD_TYPE_DEVICE_KHR, &bgi, &inst_count, &sizes);

    VkDeviceSize scratch_sz = sizes.buildScratchSize < 256 ? 256 : sizes.buildScratchSize;
    scratch_sz = (scratch_sz + 255u) & ~((VkDeviceSize)255u);
    if (rt->scratch_buf.size < scratch_sz) {
        vl_destroy_buffer(c->device, &rt->scratch_buf);
        if ((rc = vl_rt_create_bda_buffer(c, scratch_sz + 256u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &rt->scratch_buf)) != VL_VK_OK) {
            return rc;
        }
    }

    g_vk.vkDeviceWaitIdle(c->device);
    if (rt->tlas) {
        rt->vkDestroyAccelerationStructureKHR(c->device, rt->tlas, NULL);
        rt->tlas = 0;
    }
    if (rt->tlas_buf.size < sizes.accelerationStructureSize) {
        vl_destroy_buffer(c->device, &rt->tlas_buf);
        if ((rc = vl_rt_create_bda_buffer(c, sizes.accelerationStructureSize, VK_BUFFER_USAGE_AS_STORAGE_BIT_KHR, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &rt->tlas_buf)) != VL_VK_OK) {
            return rc;
        }
    }

    VL_VkASCreateInfoKHR asci;
    memset(&asci, 0, sizeof(asci));
    asci.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    asci.buffer = rt->tlas_buf.buf;
    asci.size = sizes.accelerationStructureSize;
    asci.type = VK_AS_TYPE_TOP_LEVEL_KHR;
    if (rt->vkCreateAccelerationStructureKHR(c->device, &asci, NULL, &rt->tlas) != VK_SUCCESS) {
        return VL_VK_ERR_INTERNAL;
    }

    VkDeviceAddress sc_addr = (vl_rt_bda(c, rt, rt->scratch_buf.buf) + 255ULL) & ~255ULL;
    bgi.dstAccelerationStructure = rt->tlas;
    bgi.scratchData.deviceAddress = sc_addr;
    VL_VkASBuildRangeInfoKHR range = { inst_count, 0u, 0u, 0u };
    rc = vl_rt_submit_build(c, rt, &bgi, &range);
    if (rc != VL_VK_OK) return rc;
    rt->tlas_inst_count = inst_count;
    return VL_VK_OK;
}

static int vl_rt_make_pipe(VLContext* c, VLRTState* rt, const uint8_t* spv, uint32_t spv_len,
                           const VkDescriptorSetLayoutBinding* binds, uint32_t nbinds,
                           VkShaderModule* out_mod, VkDescriptorSetLayout* out_dsl,
                           VkDescriptorSet* out_ds, VkPipelineLayout* out_layout,
                           VkPipeline* out_pipe) {
    int rc = vl_rt_ensure_desc_pool(c, rt);
    if (rc != VL_VK_OK) return rc;
    VkShaderModule nm = 0;
    if ((rc = vl_create_shader_mod(c->device, spv, spv_len, &nm)) != VL_VK_OK) return rc;
    if (!*out_dsl) {
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = nbinds;
        dslci.pBindings = binds;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, out_dsl) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_PIPELINE;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = rt->desc_pool;
        dsai.descriptorSetCount = 1u;
        dsai.pSetLayouts = out_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, out_ds) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            return VL_VK_ERR_OUT_OF_MEMORY;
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

int32_t vl_vk_rt_set_shadow_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = vl_rt_state(c);
    if (!rt) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkDescriptorSetLayoutBinding b[5] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    int rc = vl_rt_make_pipe(c, rt, spv, spv_len, b, 5u, &rt->sh_mod, &rt->sh_dsl, &rt->sh_ds, &rt->sh_layout, &rt->sh_pipe);
    if (rc == VL_VK_OK) rt->has_sh_pipe = 1;
    return rc;
}

int32_t vl_vk_rt_dispatch_shadow_rays(uint64_t handle,
                                      const float* origins_tmin_v4,
                                      const float* dirs_tmax_v4,
                                      uint32_t ray_count,
                                      float* out_hits_v4) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = (VLRTState*)c->rt;
    if (!rt || !rt->has_sh_pipe || !rt->tlas) return VL_VK_ERR_PIPELINE;
    if (ray_count == 0u) return VL_VK_OK;
    if (!origins_tmin_v4 || !dirs_tmax_v4 || !out_hits_v4) return VL_VK_ERR_INVALID_ARG;
    if ((uint64_t)ray_count * 16ULL > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    VkDeviceSize bytes = (VkDeviceSize)ray_count * 16ULL;
    int rc;
    if ((rc = vl_ensure_buffer(c, &rt->sh_ubo_buf, 16u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->sh_orig_buf, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->sh_dir_buf, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->sh_hits_buf, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    uint32_t ubo[4] = { ray_count, 0u, 0u, 0u };
    memcpy(rt->sh_ubo_buf.mapped, ubo, 16u);
    memcpy(rt->sh_orig_buf.mapped, origins_tmin_v4, (size_t)bytes);
    memcpy(rt->sh_dir_buf.mapped, dirs_tmax_v4, (size_t)bytes);
    memset(rt->sh_hits_buf.mapped, 0, (size_t)bytes);

    VL_VkWriteDescriptorSetASKHR asw = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, NULL, 1u, &rt->tlas };
    VkDescriptorBufferInfo bi0 = { rt->sh_ubo_buf.buf, 0, 16u };
    VkDescriptorBufferInfo bi2 = { rt->sh_orig_buf.buf, 0, bytes };
    VkDescriptorBufferInfo bi3 = { rt->sh_dir_buf.buf, 0, bytes };
    VkDescriptorBufferInfo bi4 = { rt->sh_hits_buf.buf, 0, bytes };
    VkWriteDescriptorSet ws[5];
    memset(ws, 0, sizeof(ws));
    for (uint32_t i = 0u; i < 5u; i++) {
        ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[i].dstSet = rt->sh_ds;
        ws[i].dstBinding = i;
        ws[i].descriptorCount = 1u;
    }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; ws[1].pNext = &asw;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo = &bi4;
    g_vk.vkUpdateDescriptorSets(c->device, 5u, ws, 0u, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, rt->sh_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, rt->sh_layout, 0u, 1u, &rt->sh_ds, 0u, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (ray_count + 63u) / 64u, 1u, 1u);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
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
    memcpy(out_hits_v4, rt->sh_hits_buf.mapped, (size_t)bytes);
    return VL_VK_OK;
}

int32_t vl_vk_rt_set_gi_pipeline(uint64_t handle, const uint8_t* spv, uint32_t spv_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = vl_rt_state(c);
    if (!rt) return VL_VK_ERR_OUT_OF_MEMORY;
    g_vk.vkDeviceWaitIdle(c->device);
    VkDescriptorSetLayoutBinding b[6] = {
        { 0u, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 1u, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 2u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 3u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 4u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
        { 5u, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u, VK_SHADER_STAGE_COMPUTE_BIT, NULL },
    };
    int rc = vl_rt_make_pipe(c, rt, spv, spv_len, b, 6u, &rt->gi_mod, &rt->gi_dsl, &rt->gi_ds, &rt->gi_layout, &rt->gi_pipe);
    if (rc == VL_VK_OK) rt->has_gi_pipe = 1;
    return rc;
}

int32_t vl_vk_rt_dispatch_gi_rays(uint64_t handle,
                                  const float* gbuf_pos_v4,
                                  const float* gbuf_nrm_v4,
                                  uint32_t px_count,
                                  const float* lights_v4,
                                  uint32_t light_count,
                                  float* out_rad_v4) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->supports_hw_rt) return VL_VK_ERR_UNAVAILABLE;
    VLRTState* rt = (VLRTState*)c->rt;
    if (!rt || !rt->has_gi_pipe || !rt->tlas) return VL_VK_ERR_PIPELINE;
    if (px_count == 0u) return VL_VK_OK;
    if (!gbuf_pos_v4 || !gbuf_nrm_v4 || !out_rad_v4 || (light_count > 0u && !lights_v4)) return VL_VK_ERR_INVALID_ARG;
    if ((uint64_t)px_count * 16ULL > (uint64_t)INT32_MAX ||
        (uint64_t)light_count * 16ULL > (uint64_t)INT32_MAX) return VL_VK_ERR_INVALID_ARG;

    VkDeviceSize pbytes = (VkDeviceSize)px_count * 16ULL;
    VkDeviceSize lbytes = light_count > 0u ? (VkDeviceSize)light_count * 16ULL : 16u;
    int rc;
    if ((rc = vl_ensure_buffer(c, &rt->gi_ubo_buf, 16u, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->gi_pos_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->gi_nrm_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->gi_lights_buf, lbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;
    if ((rc = vl_ensure_buffer(c, &rt->gi_out_buf, pbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != VL_VK_OK) return rc;

    uint32_t ubo[4] = { px_count, light_count, 0u, 0u };
    memcpy(rt->gi_ubo_buf.mapped, ubo, 16u);
    memcpy(rt->gi_pos_buf.mapped, gbuf_pos_v4, (size_t)pbytes);
    memcpy(rt->gi_nrm_buf.mapped, gbuf_nrm_v4, (size_t)pbytes);
    if (light_count > 0u) memcpy(rt->gi_lights_buf.mapped, lights_v4, (size_t)lbytes);
    else memset(rt->gi_lights_buf.mapped, 0, 16u);
    memset(rt->gi_out_buf.mapped, 0, (size_t)pbytes);

    VL_VkWriteDescriptorSetASKHR asw = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, NULL, 1u, &rt->tlas };
    VkDescriptorBufferInfo bi0 = { rt->gi_ubo_buf.buf, 0, 16u };
    VkDescriptorBufferInfo bi2 = { rt->gi_pos_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi3 = { rt->gi_nrm_buf.buf, 0, pbytes };
    VkDescriptorBufferInfo bi4 = { rt->gi_lights_buf.buf, 0, lbytes };
    VkDescriptorBufferInfo bi5 = { rt->gi_out_buf.buf, 0, pbytes };
    VkWriteDescriptorSet ws[6];
    memset(ws, 0, sizeof(ws));
    for (uint32_t i = 0u; i < 6u; i++) {
        ws[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        ws[i].dstSet = rt->gi_ds;
        ws[i].dstBinding = i;
        ws[i].descriptorCount = 1u;
    }
    ws[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; ws[0].pBufferInfo = &bi0;
    ws[1].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; ws[1].pNext = &asw;
    ws[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[2].pBufferInfo = &bi2;
    ws[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[3].pBufferInfo = &bi3;
    ws[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[4].pBufferInfo = &bi4;
    ws[5].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; ws[5].pBufferInfo = &bi5;
    g_vk.vkUpdateDescriptorSets(c->device, 6u, ws, 0u, NULL);

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0u);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) return VL_VK_ERR_INTERNAL;
    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, rt->gi_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, rt->gi_layout, 0u, 1u, &rt->gi_ds, 0u, NULL);
    g_vk.vkCmdDispatch(c->cmd_buf, (px_count + 63u) / 64u, 1u, 1u);
    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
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
    memcpy(out_rad_v4, rt->gi_out_buf.mapped, (size_t)pbytes);
    return VL_VK_OK;
}
