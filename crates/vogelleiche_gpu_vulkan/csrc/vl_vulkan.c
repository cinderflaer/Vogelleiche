/*
 * vl_vulkan.c - Self-contained Vulkan 1.2+ native backend for Vogelleiche.
 *
 * Zero build-time Vulkan / X11 / Wayland SDK headers required:
 *   - Dynamically loads libvulkan.so.1 via dlopen()
 *   - Dynamically loads libX11.so.6 (X11/XWayland) and libwayland-client.so.0
 *     (native Wayland) on demand when creating an interactive window
 *   - Generation-tagged handle tables (no raw C pointers exposed to Blood)
 *   - Bounds-checked entry points and clean error teardown on every path
 */

#define _POSIX_C_SOURCE 200809L

#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Multi-platform Vulkan loader/WSI declarations (Phase 4).
 * Linux x86_64/arm64 is actively tested on real hardware; Win32, macOS
 * (MoltenVK), and Android hooks below compile cleanly via #ifdef guards
 * and are NOT yet runtime-tested on those hosts.
 */
#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  #define VL_VK_WIN32_SURFACE_EXT "VK_KHR_win32_surface"
  typedef struct { uint32_t sType; const void* pNext; uint32_t flags; void* hinstance; void* hwnd; } VkWin32SurfaceCreateInfoKHR;
#elif defined(__APPLE__)
  #define VL_VK_METAL_SURFACE_EXT "VK_EXT_metal_surface"
  typedef struct { uint32_t sType; const void* pNext; uint32_t flags; const void* pLayer; } VkMetalSurfaceCreateInfoEXT;
#elif defined(__ANDROID__)
  #define VL_VK_ANDROID_SURFACE_EXT "VK_KHR_android_surface"
  typedef struct { uint32_t sType; const void* pNext; uint32_t flags; void* window; } VkAndroidSurfaceCreateInfoKHR;
#endif

/* =========================================================================
 * Public C ABI result codes & structs (shared with Blood ffi.blood)
 * ========================================================================= */

#define VL_VK_OK                    0
#define VL_VK_ERR_UNAVAILABLE      -1
#define VL_VK_ERR_INVALID_ARG      -2
#define VL_VK_ERR_INVALID_HANDLE   -3
#define VL_VK_ERR_OUT_OF_MEMORY    -4
#define VL_VK_ERR_DEVICE_LOST      -5
#define VL_VK_ERR_SPIRV_INVALID    -6
#define VL_VK_ERR_PIPELINE         -7
#define VL_VK_ERR_NO_SURFACE       -8
#define VL_VK_ERR_SWAPCHAIN        -9
#define VL_VK_ERR_OUT_OF_DATE      -10
#define VL_VK_ERR_CAPACITY         -11
#define VL_VK_ERR_INTERNAL         -12

#define VL_MAX_CONTEXTS            16
#define VL_MAX_WINDOWS             16
#define VL_MAX_DIM                 16384u
#define VL_MAX_ERROR_LEN           512
#define VL_MAX_EVENT_QUEUE         256
#define VL_MAX_FRAMES_IN_FLIGHT    1
#define VL_MAX_SWAPCHAIN_IMAGES    8
#define VL_MAX_TEXTURES            64
#define VL_DEFAULT_SHADOW_SIZE     1024u

#define VL_PREF_NONE               0u
#define VL_PREF_LOW_POWER          1u
#define VL_PREF_HIGH_PERFORMANCE   2u

#define VL_DEV_OTHER               0u
#define VL_DEV_INTEGRATED          1u
#define VL_DEV_DISCRETE            2u
#define VL_DEV_VIRTUAL             3u
#define VL_DEV_CPU                 4u

#define VL_EVT_RESIZED             1u
#define VL_EVT_CLOSE_REQUESTED     2u
#define VL_EVT_FOCUSED             3u
#define VL_EVT_CURSOR_MOVED        4u
#define VL_EVT_MOUSE_BUTTON        5u
#define VL_EVT_MOUSE_WHEEL         6u
#define VL_EVT_KEY                 7u
#define VL_EVT_REDRAW              8u
#define VL_EVT_MOUSE_MOTION        9u
#define VL_EVT_CURSOR_ENTERED      10u
#define VL_EVT_CURSOR_LEFT         11u

#define VL_CURSOR_GRAB_NONE        0u
#define VL_CURSOR_GRAB_CONFINED    1u
#define VL_CURSOR_GRAB_LOCKED      2u

#define VL_PRESENT_FIFO            0u
#define VL_PRESENT_MAILBOX         1u
#define VL_PRESENT_IMMEDIATE       2u
#define VL_PRESENT_FIFO_RELAXED    3u

#define VL_WIN_BACKEND_NONE        0u
#define VL_WIN_BACKEND_X11         1u
#define VL_WIN_BACKEND_WAYLAND     2u

/* Matches contract: GpuVertex3d = 48B, GpuVertex2d = 32B */
#define VL_VERTEX3D_STRIDE         48u
#define VL_VERTEX2D_STRIDE         32u
#define VL_INSTANCE_STRIDE         80u
#define VL_SKIN_VERTEX_STRIDE      80u
#define VL_PARTICLE_STRIDE         64u
#define VL_CULL_SPHERE_STRIDE      16u
#define VL_SPIRV_MAGIC             0x07230203u

typedef struct {
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t device_type;
    uint32_t api_version;
    uint32_t driver_version;
    uint32_t is_discrete;
    uint32_t is_hardware;
    uint32_t _pad;
    uint64_t vram_mb;
    char     name[256];
} VLDeviceInfo;

typedef struct {
    uint32_t draw_calls;
    uint32_t triangles;
    uint32_t vertices_3d;
    uint32_t vertices_2d;
    uint64_t gpu_time_us;
} VLRenderStats;

typedef struct {
    uint32_t kind;
    uint32_t state;
    uint32_t code;
    uint32_t repeat;
    int32_t  a;
    int32_t  b;
    float    x;
    float    y;
} VLWindowEvent;

typedef struct {
    uint32_t first_index;
    uint32_t index_count;
    int32_t  vertex_offset;
    uint32_t material_flags;
} VLDrawRange;

typedef struct {
    uint32_t tex_id;
    uint32_t index_offset;
    uint32_t index_count;
    uint32_t has_scissor;
    uint32_t sx;
    uint32_t sy;
    uint32_t sw;
    uint32_t sh;
} VLSpriteDraw;

_Static_assert(sizeof(VLDeviceInfo) == 296, "VLDeviceInfo layout mismatch");
_Static_assert(sizeof(VLRenderStats) == 24, "VLRenderStats layout mismatch");
_Static_assert(sizeof(VLWindowEvent) == 32, "VLWindowEvent layout mismatch");
_Static_assert(sizeof(VLDrawRange) == 16, "VLDrawRange layout mismatch");
_Static_assert(sizeof(VLSpriteDraw) == 32, "VLSpriteDraw layout mismatch");

/* =========================================================================
 * Self-contained Vulkan 1.0 - 1.2 ABI definitions (LP64)
 * ========================================================================= */

typedef uint32_t VkBool32;
typedef uint32_t VkFlags;
typedef uint64_t VkDeviceSize;
typedef uint32_t VkSampleMask;
typedef int32_t  VkResult;

typedef void*    VkInstance;
typedef void*    VkPhysicalDevice;
typedef void*    VkDevice;
typedef void*    VkQueue;
typedef void*    VkCommandBuffer;

typedef uint64_t VkDeviceMemory;
typedef uint64_t VkBuffer;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkShaderModule;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkRenderPass;
typedef uint64_t VkPipeline;
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkFramebuffer;
typedef uint64_t VkCommandPool;
typedef uint64_t VkFence;
typedef uint64_t VkSemaphore;
typedef uint64_t VkSurfaceKHR;
typedef uint64_t VkSwapchainKHR;
typedef uint64_t VkSampler;
typedef uint64_t VkDebugUtilsMessengerEXT;

#define VK_NULL_HANDLE              0
#define VK_TRUE                     1u
#define VK_FALSE                    0u
#define VK_QUEUE_FAMILY_IGNORED     (~0u)
#define VK_WHOLE_SIZE               (~0ULL)
#define VK_SUBPASS_EXTERNAL         (~0u)
#define VK_API_VERSION_1_2          ((1u << 22) | (2u << 12))

/* VkResult */
#define VK_SUCCESS                  0
#define VK_NOT_READY                1
#define VK_TIMEOUT                  2
#define VK_SUBOPTIMAL_KHR           1000001003
#define VK_ERROR_OUT_OF_HOST_MEMORY -1
#define VK_ERROR_OUT_OF_DEVICE_MEM  -2
#define VK_ERROR_DEVICE_LOST        -4
#define VK_ERROR_OUT_OF_DATE_KHR    -1000001004
#define VK_ERROR_SURFACE_LOST_KHR   -1000000000

/* VkStructureType */
#define VK_STRUCTURE_TYPE_APPLICATION_INFO                  0
#define VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO              1
#define VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO          2
#define VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO                3
#define VK_STRUCTURE_TYPE_SUBMIT_INFO                       4
#define VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO              5
#define VK_STRUCTURE_TYPE_FENCE_CREATE_INFO                 8
#define VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO             9
#define VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO                12
#define VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO                 14
#define VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO            15
#define VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO         16
#define VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO 18
#define VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI    19
#define VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI  20
#define VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI        22
#define VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI   23
#define VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI     24
#define VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI   25
#define VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI     26
#define VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI         27
#define VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO     28
#define VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO      29
#define VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO       30
#define VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO               31
#define VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO 32
#define VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO       33
#define VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO      34
#define VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET              35
#define VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO           37
#define VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO           38
#define VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO          39
#define VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO      40
#define VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO         42
#define VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO            43
#define VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER              45
#define VK_STRUCTURE_TYPE_MEMORY_BARRIER                    46
#define VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR         1000001000
#define VK_STRUCTURE_TYPE_PRESENT_INFO_KHR                  1000001001
#define VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR      1000004000
#define VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR   1000006000
#define VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CI_EXT      1000128004

/* Formats */
#define VK_FORMAT_UNDEFINED           0
#define VK_FORMAT_R8_UNORM            9
#define VK_FORMAT_R32G32_SFLOAT       103
#define VK_FORMAT_R32G32B32_SFLOAT    106
#define VK_FORMAT_R32G32B32A32_UINT   107
#define VK_FORMAT_R32G32B32A32_SFLOAT 109
#define VK_FORMAT_R16G16B16A16_SFLOAT 97
#define VK_FORMAT_R8G8B8A8_UNORM      37
#define VK_FORMAT_R8G8B8A8_SRGB       43
#define VK_FORMAT_B8G8R8A8_UNORM      44
#define VK_FORMAT_B8G8R8A8_SRGB       50
#define VK_FORMAT_D16_UNORM           124
#define VK_FORMAT_D32_SFLOAT          126
#define VK_FORMAT_D24_UNORM_S8_UINT   129

/* Flags & enums */
#define VK_QUEUE_GRAPHICS_BIT                 0x01u
#define VK_QUEUE_COMPUTE_BIT                  0x02u
#define VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT   0x01u
#define VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT   0x02u
#define VK_MEMORY_PROPERTY_HOST_COHERENT_BIT  0x04u
#define VK_MEMORY_HEAP_DEVICE_LOCAL_BIT       0x01u

#define VK_BUFFER_USAGE_TRANSFER_SRC_BIT      0x01u
#define VK_BUFFER_USAGE_TRANSFER_DST_BIT      0x02u
#define VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT    0x10u
#define VK_BUFFER_USAGE_STORAGE_BUFFER_BIT    0x20u
#define VK_BUFFER_USAGE_INDEX_BUFFER_BIT      0x40u
#define VK_BUFFER_USAGE_VERTEX_BUFFER_BIT     0x80u
#define VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT   0x100u

#define VK_IMAGE_USAGE_TRANSFER_SRC_BIT             0x01u
#define VK_IMAGE_USAGE_TRANSFER_DST_BIT             0x02u
#define VK_IMAGE_USAGE_SAMPLED_BIT                  0x04u
#define VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT         0x10u
#define VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT 0x20u
#define VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT     0x40u

#define VK_IMAGE_TYPE_2D                   1
#define VK_IMAGE_VIEW_TYPE_2D              1
#define VK_IMAGE_TILING_OPTIMAL            0
#define VK_IMAGE_LAYOUT_UNDEFINED          0
#define VK_IMAGE_LAYOUT_COLOR_ATTACHMENT   2
#define VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT  3
#define VK_IMAGE_LAYOUT_SHADER_READ_ONLY   5
#define VK_IMAGE_LAYOUT_TRANSFER_SRC       6
#define VK_IMAGE_LAYOUT_TRANSFER_DST       7
#define VK_IMAGE_LAYOUT_PRESENT_SRC_KHR    1000001002
#define VK_IMAGE_ASPECT_COLOR_BIT          0x01u
#define VK_IMAGE_ASPECT_DEPTH_BIT          0x02u
#define VK_SAMPLE_COUNT_1_BIT              1u
#define VK_SAMPLE_COUNT_4_BIT              4u
#define VK_SHARING_MODE_EXCLUSIVE          0

#define VK_ATTACHMENT_LOAD_OP_LOAD         0
#define VK_ATTACHMENT_LOAD_OP_CLEAR        1
#define VK_ATTACHMENT_LOAD_OP_DONT_CARE    2
#define VK_ATTACHMENT_STORE_OP_STORE       0
#define VK_ATTACHMENT_STORE_OP_DONT_CARE   1
#define VK_PIPELINE_BIND_POINT_GRAPHICS    0
#define VK_PIPELINE_BIND_POINT_COMPUTE     1

#define VK_SHADER_STAGE_VERTEX_BIT         0x01u
#define VK_SHADER_STAGE_FRAGMENT_BIT       0x10u
#define VK_SHADER_STAGE_COMPUTE_BIT        0x20u

#define VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER 1
#define VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER  6
#define VK_DESCRIPTOR_TYPE_STORAGE_BUFFER  7
#define VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC 8

#define VK_FILTER_NEAREST                  0
#define VK_FILTER_LINEAR                   1
#define VK_SAMPLER_MIPMAP_MODE_NEAREST     0
#define VK_SAMPLER_MIPMAP_MODE_LINEAR      1
#define VK_SAMPLER_ADDRESS_MODE_REPEAT     0
#define VK_SAMPLER_ADDRESS_MODE_MIRROR     1
#define VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE 2

#define VK_VERTEX_INPUT_RATE_VERTEX        0
#define VK_VERTEX_INPUT_RATE_INSTANCE      1
#define VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST 3
#define VK_POLYGON_MODE_FILL               0
#define VK_CULL_MODE_NONE                  0u
#define VK_FRONT_FACE_COUNTER_CLOCKWISE    0
#define VK_COMPARE_OP_LESS_OR_EQUAL        3
#define VK_BLEND_FACTOR_ZERO               0
#define VK_BLEND_FACTOR_ONE                1
#define VK_BLEND_FACTOR_SRC_ALPHA          6
#define VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA 7
#define VK_BLEND_OP_ADD                    0
#define VK_COLOR_COMPONENT_RGBA            0x0Fu
#define VK_DYNAMIC_STATE_VIEWPORT          0
#define VK_DYNAMIC_STATE_SCISSOR           1
#define VK_INDEX_TYPE_UINT32               1

#define VK_COMMAND_POOL_CREATE_RESET_CB_BIT 0x02u
#define VK_COMMAND_BUFFER_LEVEL_PRIMARY     0
#define VK_COMMAND_BUFFER_USAGE_ONE_TIME    0x01u
#define VK_FENCE_CREATE_SIGNALED_BIT        0x01u

#define VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT        0x00000001u
#define VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT      0x00000002u
#define VK_PIPELINE_STAGE_VERTEX_SHADER_BIT      0x00000008u
#define VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT    0x00000080u
#define VK_PIPELINE_STAGE_EARLY_FRAG_TESTS_BIT   0x00000100u
#define VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT    0x00000200u
#define VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT     0x00000800u
#define VK_PIPELINE_STAGE_TRANSFER_BIT           0x00001000u
#define VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT     0x00002000u
#define VK_PIPELINE_STAGE_HOST_BIT               0x00004000u
#define VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT   0x00000400u

#define VK_ACCESS_INDIRECT_COMMAND_READ_BIT      0x00000001u
#define VK_ACCESS_SHADER_READ_BIT                0x00000020u
#define VK_ACCESS_SHADER_WRITE_BIT               0x00000040u
#define VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT     0x00000100u
#define VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT    0x00000400u
#define VK_ACCESS_TRANSFER_READ_BIT              0x00000800u
#define VK_ACCESS_TRANSFER_WRITE_BIT             0x00001000u
#define VK_ACCESS_HOST_READ_BIT                  0x00002000u

#define VK_COLOR_SPACE_SRGB_NONLINEAR_KHR        0
#define VK_PRESENT_MODE_IMMEDIATE_KHR            0
#define VK_PRESENT_MODE_MAILBOX_KHR              1
#define VK_PRESENT_MODE_FIFO_KHR                 2
#define VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR        0x01u

typedef struct {
    uint32_t sType;
    const void* pNext;
    const char* pApplicationName;
    uint32_t applicationVersion;
    const char* pEngineName;
    uint32_t engineVersion;
    uint32_t apiVersion;
} VkApplicationInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    const VkApplicationInfo* pApplicationInfo;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
} VkInstanceCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
    uint32_t queueCount;
    const float* pQueuePriorities;
} VkDeviceQueueCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueCreateInfoCount;
    const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
    const void* pEnabledFeatures;
} VkDeviceCreateInfo;

typedef struct {
    uint32_t apiVersion;
    uint32_t driverVersion;
    uint32_t vendorID;
    uint32_t deviceID;
    uint32_t deviceType;
    char     deviceName[256];
    uint8_t  pipelineCacheUUID[16];
    uint8_t  rest[4096]; /* covers limits + sparseProperties safely */
} VL_VkPhysicalDeviceProperties;

typedef struct {
    VkFlags  propertyFlags;
    uint32_t heapIndex;
} VkMemoryType;

typedef struct {
    VkDeviceSize size;
    VkFlags      flags;
} VkMemoryHeap;

typedef struct {
    uint32_t     memoryTypeCount;
    VkMemoryType memoryTypes[32];
    uint32_t     memoryHeapCount;
    VkMemoryHeap memoryHeaps[16];
} VkPhysicalDeviceMemoryProperties;

_Static_assert(offsetof(VkPhysicalDeviceMemoryProperties, memoryHeapCount) == 260,
               "VkPhysicalDeviceMemoryProperties offset mismatch");
_Static_assert(offsetof(VkPhysicalDeviceMemoryProperties, memoryHeaps) == 264,
               "VkPhysicalDeviceMemoryProperties heaps offset mismatch");
_Static_assert(sizeof(VkPhysicalDeviceMemoryProperties) == 520,
               "VkPhysicalDeviceMemoryProperties size mismatch");

typedef struct {
    uint32_t width;
    uint32_t height;
} VkExtent2D;

typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t depth;
} VkExtent3D;

typedef struct {
    int32_t x;
    int32_t y;
} VkOffset2D;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
} VkOffset3D;

typedef struct {
    VkOffset2D offset;
    VkExtent2D extent;
} VkRect2D;

typedef struct {
    float x, y, width, height, minDepth, maxDepth;
} VkViewport;

typedef struct {
    VkFlags    queueFlags;
    uint32_t   queueCount;
    uint32_t   timestampValidBits;
    VkExtent3D minImageTransferGranularity;
} VkQueueFamilyProperties;

typedef struct {
    char     extensionName[256];
    uint32_t specVersion;
} VkExtensionProperties;

typedef struct {
    char     layerName[256];
    uint32_t specVersion;
    uint32_t implementationVersion;
    char     description[256];
} VkLayerProperties;

typedef struct {
    VkFlags  linearTilingFeatures;
    VkFlags  optimalTilingFeatures;
    VkFlags  bufferFeatures;
} VkFormatProperties;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t magFilter;
    uint32_t minFilter;
    uint32_t mipmapMode;
    uint32_t addressModeU;
    uint32_t addressModeV;
    uint32_t addressModeW;
    float    mipLodBias;
    VkBool32 anisotropyEnable;
    float    maxAnisotropy;
    VkBool32 compareEnable;
    uint32_t compareOp;
    float    minLod;
    float    maxLod;
    uint32_t borderColor;
    VkBool32 unnormalizedCoordinates;
} VkSamplerCreateInfo;

typedef struct {
    VkSampler   sampler;
    VkImageView imageView;
    uint32_t    imageLayout;
} VkDescriptorImageInfo;

typedef VkBool32 (*PFN_vkDebugUtilsMessengerCallbackEXT)(
    uint32_t messageSeverity, uint32_t messageTypes, const void* pCallbackData, void* pUserData);

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t messageSeverity;
    uint32_t messageType;
    PFN_vkDebugUtilsMessengerCallbackEXT pfnUserCallback;
    void* pUserData;
} VkDebugUtilsMessengerCreateInfoEXT;

typedef struct {
    VkDeviceSize size;
    VkDeviceSize alignment;
    uint32_t     memoryTypeBits;
} VkMemoryRequirements;

typedef struct {
    uint32_t     sType;
    const void*  pNext;
    VkDeviceSize allocationSize;
    uint32_t     memoryTypeIndex;
} VkMemoryAllocateInfo;

typedef struct {
    uint32_t        sType;
    const void*     pNext;
    VkFlags         flags;
    VkDeviceSize    size;
    VkFlags         usage;
    uint32_t        sharingMode;
    uint32_t        queueFamilyIndexCount;
    const uint32_t* pQueueFamilyIndices;
} VkBufferCreateInfo;

typedef struct {
    uint32_t        sType;
    const void*     pNext;
    VkFlags         flags;
    uint32_t        imageType;
    uint32_t        format;
    VkExtent3D      extent;
    uint32_t        mipLevels;
    uint32_t        arrayLayers;
    uint32_t        samples;
    uint32_t        tiling;
    VkFlags         usage;
    uint32_t        sharingMode;
    uint32_t        queueFamilyIndexCount;
    const uint32_t* pQueueFamilyIndices;
    uint32_t        initialLayout;
} VkImageCreateInfo;

typedef struct {
    uint32_t r, g, b, a;
} VkComponentMapping;

typedef struct {
    VkFlags  aspectMask;
    uint32_t baseMipLevel;
    uint32_t levelCount;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImageSubresourceRange;

typedef struct {
    VkFlags  aspectMask;
    uint32_t mipLevel;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImageSubresourceLayers;

typedef struct {
    uint32_t                sType;
    const void*             pNext;
    VkFlags                 flags;
    VkImage                 image;
    uint32_t                viewType;
    uint32_t                format;
    VkComponentMapping      components;
    VkImageSubresourceRange subresourceRange;
} VkImageViewCreateInfo;

typedef struct {
    uint32_t        sType;
    const void*     pNext;
    VkFlags         flags;
    size_t          codeSize;
    const uint32_t* pCode;
} VkShaderModuleCreateInfo;

typedef struct {
    uint32_t    sType;
    const void* pNext;
    VkFlags     flags;
    uint32_t    stage;
    VkShaderModule module;
    const char* pName;
    const void* pSpecializationInfo;
} VkPipelineShaderStageCreateInfo;

typedef struct {
    uint32_t binding;
    uint32_t stride;
    uint32_t inputRate;
} VkVertexInputBindingDescription;

typedef struct {
    uint32_t location;
    uint32_t binding;
    uint32_t format;
    uint32_t offset;
} VkVertexInputAttributeDescription;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t vertexBindingDescriptionCount;
    const VkVertexInputBindingDescription* pVertexBindingDescriptions;
    uint32_t vertexAttributeDescriptionCount;
    const VkVertexInputAttributeDescription* pVertexAttributeDescriptions;
} VkPipelineVertexInputStateCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t topology;
    VkBool32 primitiveRestartEnable;
} VkPipelineInputAssemblyStateCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t viewportCount;
    const VkViewport* pViewports;
    uint32_t scissorCount;
    const VkRect2D* pScissors;
} VkPipelineViewportStateCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthClampEnable;
    VkBool32 rasterizerDiscardEnable;
    uint32_t polygonMode;
    VkFlags  cullMode;
    uint32_t frontFace;
    VkBool32 depthBiasEnable;
    float    depthBiasConstantFactor;
    float    depthBiasClamp;
    float    depthBiasSlopeFactor;
    float    lineWidth;
} VkPipelineRasterizationStateCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t rasterizationSamples;
    VkBool32 sampleShadingEnable;
    float    minSampleShading;
    const VkSampleMask* pSampleMask;
    VkBool32 alphaToCoverageEnable;
    VkBool32 alphaToOneEnable;
} VkPipelineMultisampleStateCreateInfo;

typedef struct {
    uint32_t failOp, passOp, depthFailOp, compareOp;
    uint32_t compareMask, writeMask, reference;
} VkStencilOpState;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthTestEnable;
    VkBool32 depthWriteEnable;
    uint32_t depthCompareOp;
    VkBool32 depthBoundsTestEnable;
    VkBool32 stencilTestEnable;
    VkStencilOpState front;
    VkStencilOpState back;
    float minDepthBounds;
    float maxDepthBounds;
} VkPipelineDepthStencilStateCreateInfo;

typedef struct {
    VkBool32 blendEnable;
    uint32_t srcColorBlendFactor;
    uint32_t dstColorBlendFactor;
    uint32_t colorBlendOp;
    uint32_t srcAlphaBlendFactor;
    uint32_t dstAlphaBlendFactor;
    uint32_t alphaBlendOp;
    VkFlags  colorWriteMask;
} VkPipelineColorBlendAttachmentState;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 logicOpEnable;
    uint32_t logicOp;
    uint32_t attachmentCount;
    const VkPipelineColorBlendAttachmentState* pAttachments;
    float blendConstants[4];
} VkPipelineColorBlendStateCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t dynamicStateCount;
    const uint32_t* pDynamicStates;
} VkPipelineDynamicStateCreateInfo;

typedef struct {
    uint32_t binding;
    uint32_t descriptorType;
    uint32_t descriptorCount;
    VkFlags  stageFlags;
    const void* pImmutableSamplers;
} VkDescriptorSetLayoutBinding;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t bindingCount;
    const VkDescriptorSetLayoutBinding* pBindings;
} VkDescriptorSetLayoutCreateInfo;

typedef struct {
    uint32_t type;
    uint32_t descriptorCount;
} VkDescriptorPoolSize;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t maxSets;
    uint32_t poolSizeCount;
    const VkDescriptorPoolSize* pPoolSizes;
} VkDescriptorPoolCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkDescriptorPool descriptorPool;
    uint32_t descriptorSetCount;
    const VkDescriptorSetLayout* pSetLayouts;
} VkDescriptorSetAllocateInfo;

typedef struct {
    VkBuffer buffer;
    VkDeviceSize offset;
    VkDeviceSize range;
} VkDescriptorBufferInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkDescriptorSet dstSet;
    uint32_t dstBinding;
    uint32_t dstArrayElement;
    uint32_t descriptorCount;
    uint32_t descriptorType;
    const void* pImageInfo;
    const VkDescriptorBufferInfo* pBufferInfo;
    const void* pTexelBufferView;
} VkWriteDescriptorSet;

typedef struct {
    VkFlags  stageFlags;
    uint32_t offset;
    uint32_t size;
} VkPushConstantRange;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t setLayoutCount;
    const VkDescriptorSetLayout* pSetLayouts;
    uint32_t pushConstantRangeCount;
    const VkPushConstantRange* pPushConstantRanges;
} VkPipelineLayoutCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t stageCount;
    const VkPipelineShaderStageCreateInfo* pStages;
    const VkPipelineVertexInputStateCreateInfo* pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo* pInputAssemblyState;
    const void* pTessellationState;
    const VkPipelineViewportStateCreateInfo* pViewportState;
    const VkPipelineRasterizationStateCreateInfo* pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo* pMultisampleState;
    const VkPipelineDepthStencilStateCreateInfo* pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo* pColorBlendState;
    const VkPipelineDynamicStateCreateInfo* pDynamicState;
    VkPipelineLayout layout;
    VkRenderPass renderPass;
    uint32_t subpass;
    VkPipeline basePipelineHandle;
    int32_t basePipelineIndex;
} VkGraphicsPipelineCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkPipelineShaderStageCreateInfo stage;
    VkPipelineLayout layout;
    VkPipeline basePipelineHandle;
    int32_t basePipelineIndex;
} VkComputePipelineCreateInfo;

typedef struct {
    VkFlags  flags;
    uint32_t format;
    uint32_t samples;
    uint32_t loadOp;
    uint32_t storeOp;
    uint32_t stencilLoadOp;
    uint32_t stencilStoreOp;
    uint32_t initialLayout;
    uint32_t finalLayout;
} VkAttachmentDescription;

typedef struct {
    uint32_t attachment;
    uint32_t layout;
} VkAttachmentReference;

typedef struct {
    VkFlags flags;
    uint32_t pipelineBindPoint;
    uint32_t inputAttachmentCount;
    const VkAttachmentReference* pInputAttachments;
    uint32_t colorAttachmentCount;
    const VkAttachmentReference* pColorAttachments;
    const VkAttachmentReference* pResolveAttachments;
    const VkAttachmentReference* pDepthStencilAttachment;
    uint32_t preserveAttachmentCount;
    const uint32_t* pPreserveAttachments;
} VkSubpassDescription;

typedef struct {
    uint32_t srcSubpass;
    uint32_t dstSubpass;
    VkFlags  srcStageMask;
    VkFlags  dstStageMask;
    VkFlags  srcAccessMask;
    VkFlags  dstAccessMask;
    VkFlags  dependencyFlags;
} VkSubpassDependency;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t attachmentCount;
    const VkAttachmentDescription* pAttachments;
    uint32_t subpassCount;
    const VkSubpassDescription* pSubpasses;
    uint32_t dependencyCount;
    const VkSubpassDependency* pDependencies;
} VkRenderPassCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkRenderPass renderPass;
    uint32_t attachmentCount;
    const VkImageView* pAttachments;
    uint32_t width;
    uint32_t height;
    uint32_t layers;
} VkFramebufferCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
} VkCommandPoolCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkCommandPool commandPool;
    uint32_t level;
    uint32_t commandBufferCount;
} VkCommandBufferAllocateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    const void* pInheritanceInfo;
} VkCommandBufferBeginInfo;

typedef union {
    float    float32[4];
    int32_t  int32[4];
    uint32_t uint32[4];
} VkClearColorValue;

typedef struct {
    float    depth;
    uint32_t stencil;
} VkClearDepthStencilValue;

typedef union {
    VkClearColorValue        color;
    VkClearDepthStencilValue depthStencil;
} VkClearValue;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkRenderPass renderPass;
    VkFramebuffer framebuffer;
    VkRect2D renderArea;
    uint32_t clearValueCount;
    const VkClearValue* pClearValues;
} VkRenderPassBeginInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
} VkMemoryBarrier;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags srcAccessMask;
    VkFlags dstAccessMask;
    uint32_t oldLayout;
    uint32_t newLayout;
    uint32_t srcQueueFamilyIndex;
    uint32_t dstQueueFamilyIndex;
    VkImage image;
    VkImageSubresourceRange subresourceRange;
} VkImageMemoryBarrier;

typedef struct {
    VkDeviceSize bufferOffset;
    uint32_t     bufferRowLength;
    uint32_t     bufferImageHeight;
    VkImageSubresourceLayers imageSubresource;
    VkOffset3D   imageOffset;
    VkExtent3D   imageExtent;
} VkBufferImageCopy;

typedef struct {
    VkImageSubresourceLayers srcSubresource;
    VkOffset3D               srcOffsets[2];
    VkImageSubresourceLayers dstSubresource;
    VkOffset3D               dstOffsets[2];
} VkImageBlit;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
} VkFenceCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
} VkSemaphoreCreateInfo;

typedef struct {
    uint32_t sType;
    const void* pNext;
    uint32_t waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    const VkFlags* pWaitDstStageMask;
    uint32_t commandBufferCount;
    const VkCommandBuffer* pCommandBuffers;
    uint32_t signalSemaphoreCount;
    const VkSemaphore* pSignalSemaphores;
} VkSubmitInfo;

/* WSI / Swapchain */
typedef struct {
    uint32_t format;
    uint32_t colorSpace;
} VkSurfaceFormatKHR;

typedef struct {
    uint32_t   minImageCount;
    uint32_t   maxImageCount;
    VkExtent2D currentExtent;
    VkExtent2D minImageExtent;
    VkExtent2D maxImageExtent;
    uint32_t   maxImageArrayLayers;
    VkFlags    supportedTransforms;
    uint32_t   currentTransform;
    VkFlags    supportedCompositeAlpha;
    VkFlags    supportedUsageFlags;
} VkSurfaceCapabilitiesKHR;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    VkSurfaceKHR surface;
    uint32_t minImageCount;
    uint32_t imageFormat;
    uint32_t imageColorSpace;
    VkExtent2D imageExtent;
    uint32_t imageArrayLayers;
    VkFlags imageUsage;
    uint32_t imageSharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t* pQueueFamilyIndices;
    uint32_t preTransform;
    uint32_t compositeAlpha;
    uint32_t presentMode;
    VkBool32 clipped;
    VkSwapchainKHR oldSwapchain;
} VkSwapchainCreateInfoKHR;

typedef struct {
    uint32_t sType;
    const void* pNext;
    uint32_t waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    uint32_t swapchainCount;
    const VkSwapchainKHR* pSwapchains;
    const uint32_t* pImageIndices;
    VkResult* pResults;
} VkPresentInfoKHR;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    void* dpy;
    unsigned long window;
} VkXlibSurfaceCreateInfoKHR;

typedef struct {
    uint32_t sType;
    const void* pNext;
    VkFlags flags;
    void* display;
    void* surface;
} VkWaylandSurfaceCreateInfoKHR;

/* Function pointer typedefs */
typedef void* (*PFN_vkGetInstanceProcAddr)(VkInstance, const char*);
typedef VkResult (*PFN_vkCreateInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*);
typedef void (*PFN_vkDestroyInstance)(VkInstance, const void*);
typedef VkResult (*PFN_vkEnumerateInstanceExtensionProperties)(const char*, uint32_t*, VkExtensionProperties*);
typedef VkResult (*PFN_vkEnumerateInstanceLayerProperties)(uint32_t*, VkLayerProperties*);
typedef void (*PFN_vkGetPhysicalDeviceFormatProperties)(VkPhysicalDevice, uint32_t, VkFormatProperties*);
typedef VkResult (*PFN_vkCreateSampler)(VkDevice, const VkSamplerCreateInfo*, const void*, VkSampler*);
typedef void (*PFN_vkDestroySampler)(VkDevice, VkSampler, const void*);
typedef void (*PFN_vkCmdCopyBufferToImage)(VkCommandBuffer, VkBuffer, VkImage, uint32_t, uint32_t, const VkBufferImageCopy*);
typedef void (*PFN_vkCmdBlitImage)(VkCommandBuffer, VkImage, uint32_t, VkImage, uint32_t, uint32_t, const VkImageBlit*, uint32_t);
typedef VkResult (*PFN_vkCreateDebugUtilsMessengerEXT)(VkInstance, const VkDebugUtilsMessengerCreateInfoEXT*, const void*, VkDebugUtilsMessengerEXT*);
typedef void (*PFN_vkDestroyDebugUtilsMessengerEXT)(VkInstance, VkDebugUtilsMessengerEXT, const void*);
typedef VkResult (*PFN_vkEnumeratePhysicalDevices)(VkInstance, uint32_t*, VkPhysicalDevice*);
typedef void (*PFN_vkGetPhysicalDeviceProperties)(VkPhysicalDevice, VL_VkPhysicalDeviceProperties*);
typedef void (*PFN_vkGetPhysicalDeviceFeatures)(VkPhysicalDevice, void*);
typedef void (*PFN_vkGetPhysicalDeviceMemoryProperties)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*);
typedef void (*PFN_vkGetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*);
typedef VkResult (*PFN_vkCreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*);
typedef void (*PFN_vkDestroyDevice)(VkDevice, const void*);
typedef void (*PFN_vkGetDeviceQueue)(VkDevice, uint32_t, uint32_t, VkQueue*);
typedef VkResult (*PFN_vkDeviceWaitIdle)(VkDevice);
typedef VkResult (*PFN_vkQueueSubmit)(VkQueue, uint32_t, const VkSubmitInfo*, VkFence);
typedef VkResult (*PFN_vkQueueWaitIdle)(VkQueue);
typedef VkResult (*PFN_vkAllocateMemory)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*);
typedef void (*PFN_vkFreeMemory)(VkDevice, VkDeviceMemory, const void*);
typedef VkResult (*PFN_vkMapMemory)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**);
typedef void (*PFN_vkUnmapMemory)(VkDevice, VkDeviceMemory);
typedef VkResult (*PFN_vkCreateBuffer)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*);
typedef void (*PFN_vkDestroyBuffer)(VkDevice, VkBuffer, const void*);
typedef void (*PFN_vkGetBufferMemoryRequirements)(VkDevice, VkBuffer, VkMemoryRequirements*);
typedef VkResult (*PFN_vkBindBufferMemory)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize);
typedef VkResult (*PFN_vkCreateImage)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*);
typedef void (*PFN_vkDestroyImage)(VkDevice, VkImage, const void*);
typedef void (*PFN_vkGetImageMemoryRequirements)(VkDevice, VkImage, VkMemoryRequirements*);
typedef VkResult (*PFN_vkBindImageMemory)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize);
typedef VkResult (*PFN_vkCreateImageView)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*);
typedef void (*PFN_vkDestroyImageView)(VkDevice, VkImageView, const void*);
typedef VkResult (*PFN_vkCreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*);
typedef void (*PFN_vkDestroyShaderModule)(VkDevice, VkShaderModule, const void*);
typedef VkResult (*PFN_vkCreateDescriptorSetLayout)(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const void*, VkDescriptorSetLayout*);
typedef void (*PFN_vkDestroyDescriptorSetLayout)(VkDevice, VkDescriptorSetLayout, const void*);
typedef VkResult (*PFN_vkCreateDescriptorPool)(VkDevice, const VkDescriptorPoolCreateInfo*, const void*, VkDescriptorPool*);
typedef void (*PFN_vkDestroyDescriptorPool)(VkDevice, VkDescriptorPool, const void*);
typedef VkResult (*PFN_vkAllocateDescriptorSets)(VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*);
typedef void (*PFN_vkUpdateDescriptorSets)(VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*);
typedef VkResult (*PFN_vkCreatePipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*);
typedef void (*PFN_vkDestroyPipelineLayout)(VkDevice, VkPipelineLayout, const void*);
typedef VkResult (*PFN_vkCreateGraphicsPipelines)(VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*);
typedef VkResult (*PFN_vkCreateComputePipelines)(VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*, const void*, VkPipeline*);
typedef void (*PFN_vkDestroyPipeline)(VkDevice, VkPipeline, const void*);
typedef VkResult (*PFN_vkCreateRenderPass)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*);
typedef void (*PFN_vkDestroyRenderPass)(VkDevice, VkRenderPass, const void*);
typedef VkResult (*PFN_vkCreateFramebuffer)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*);
typedef void (*PFN_vkDestroyFramebuffer)(VkDevice, VkFramebuffer, const void*);
typedef VkResult (*PFN_vkCreateCommandPool)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*);
typedef void (*PFN_vkDestroyCommandPool)(VkDevice, VkCommandPool, const void*);
typedef VkResult (*PFN_vkAllocateCommandBuffers)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*);
typedef void (*PFN_vkFreeCommandBuffers)(VkDevice, VkCommandPool, uint32_t, const VkCommandBuffer*);
typedef VkResult (*PFN_vkResetCommandBuffer)(VkCommandBuffer, VkFlags);
typedef VkResult (*PFN_vkBeginCommandBuffer)(VkCommandBuffer, const VkCommandBufferBeginInfo*);
typedef VkResult (*PFN_vkEndCommandBuffer)(VkCommandBuffer);
typedef void (*PFN_vkCmdBeginRenderPass)(VkCommandBuffer, const VkRenderPassBeginInfo*, uint32_t);
typedef void (*PFN_vkCmdEndRenderPass)(VkCommandBuffer);
typedef void (*PFN_vkCmdBindPipeline)(VkCommandBuffer, uint32_t, VkPipeline);
typedef void (*PFN_vkCmdSetViewport)(VkCommandBuffer, uint32_t, uint32_t, const VkViewport*);
typedef void (*PFN_vkCmdSetScissor)(VkCommandBuffer, uint32_t, uint32_t, const VkRect2D*);
typedef void (*PFN_vkCmdBindVertexBuffers)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*, const VkDeviceSize*);
typedef void (*PFN_vkCmdBindIndexBuffer)(VkCommandBuffer, VkBuffer, VkDeviceSize, uint32_t);
typedef void (*PFN_vkCmdBindDescriptorSets)(VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet*, uint32_t, const uint32_t*);
typedef void (*PFN_vkCmdPushConstants)(VkCommandBuffer, VkPipelineLayout, VkFlags, uint32_t, uint32_t, const void*);
typedef void (*PFN_vkCmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void (*PFN_vkCmdDrawIndexed)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
typedef void (*PFN_vkCmdDrawIndexedIndirect)(VkCommandBuffer, VkBuffer, VkDeviceSize, uint32_t, uint32_t);
typedef void (*PFN_vkCmdDispatch)(VkCommandBuffer, uint32_t, uint32_t, uint32_t);
typedef void (*PFN_vkCmdPipelineBarrier)(VkCommandBuffer, VkFlags, VkFlags, VkFlags, uint32_t, const VkMemoryBarrier*, uint32_t, const void*, uint32_t, const VkImageMemoryBarrier*);
typedef void (*PFN_vkCmdCopyImageToBuffer)(VkCommandBuffer, VkImage, uint32_t, VkBuffer, uint32_t, const VkBufferImageCopy*);
typedef VkResult (*PFN_vkCreateFence)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*);
typedef void (*PFN_vkDestroyFence)(VkDevice, VkFence, const void*);
typedef VkResult (*PFN_vkWaitForFences)(VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t);
typedef VkResult (*PFN_vkResetFences)(VkDevice, uint32_t, const VkFence*);
typedef VkResult (*PFN_vkCreateSemaphore)(VkDevice, const VkSemaphoreCreateInfo*, const void*, VkSemaphore*);
typedef void (*PFN_vkDestroySemaphore)(VkDevice, VkSemaphore, const void*);
typedef VkResult (*PFN_vkCreateXlibSurfaceKHR)(VkInstance, const VkXlibSurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
typedef VkResult (*PFN_vkCreateWaylandSurfaceKHR)(VkInstance, const VkWaylandSurfaceCreateInfoKHR*, const void*, VkSurfaceKHR*);
typedef void (*PFN_vkDestroySurfaceKHR)(VkInstance, VkSurfaceKHR, const void*);
typedef VkResult (*PFN_vkGetPhysicalDeviceSurfaceSupportKHR)(VkPhysicalDevice, uint32_t, VkSurfaceKHR, VkBool32*);
typedef VkResult (*PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)(VkPhysicalDevice, VkSurfaceKHR, VkSurfaceCapabilitiesKHR*);
typedef VkResult (*PFN_vkGetPhysicalDeviceSurfaceFormatsKHR)(VkPhysicalDevice, VkSurfaceKHR, uint32_t*, VkSurfaceFormatKHR*);
typedef VkResult (*PFN_vkGetPhysicalDeviceSurfacePresentModesKHR)(VkPhysicalDevice, VkSurfaceKHR, uint32_t*, uint32_t*);
typedef VkResult (*PFN_vkCreateSwapchainKHR)(VkDevice, const VkSwapchainCreateInfoKHR*, const void*, VkSwapchainKHR*);
typedef void (*PFN_vkDestroySwapchainKHR)(VkDevice, VkSwapchainKHR, const void*);
typedef VkResult (*PFN_vkGetSwapchainImagesKHR)(VkDevice, VkSwapchainKHR, uint32_t*, VkImage*);
typedef VkResult (*PFN_vkAcquireNextImageKHR)(VkDevice, VkSwapchainKHR, uint64_t, VkSemaphore, VkFence, uint32_t*);
typedef VkResult (*PFN_vkQueuePresentKHR)(VkQueue, const VkPresentInfoKHR*);

/* =========================================================================
 * Minimal Xlib ABI (loaded dynamically via dlopen("libX11.so.6"))
 * ========================================================================= */

#define VL_X_KeyPress          2
#define VL_X_KeyRelease        3
#define VL_X_ButtonPress       4
#define VL_X_ButtonRelease     5
#define VL_X_MotionNotify      6
#define VL_X_EnterNotify       7
#define VL_X_LeaveNotify       8
#define VL_X_FocusIn           9
#define VL_X_FocusOut          10
#define VL_X_Expose            12
#define VL_X_ConfigureNotify   22
#define VL_X_ClientMessage     33

#define VL_X_KeyPressMask      (1L << 0)
#define VL_X_KeyReleaseMask    (1L << 1)
#define VL_X_ButtonPressMask   (1L << 2)
#define VL_X_ButtonReleaseMask (1L << 3)
#define VL_X_EnterWindowMask   (1L << 4)
#define VL_X_LeaveWindowMask   (1L << 5)
#define VL_X_PointerMotionMask (1L << 6)
#define VL_X_ExposureMask      (1L << 15)
#define VL_X_StructureNotify   (1L << 17)
#define VL_X_SubstructureRedirectMask (1L << 20)
#define VL_X_SubstructureNotifyMask   (1L << 19)
#define VL_X_FocusChangeMask   (1L << 21)

#define VL_X_GrabModeAsync     1
#define VL_X_CurrentTime       0UL

typedef struct {
    unsigned long pixel;
    unsigned short red, green, blue;
    char flags;
    char pad;
} VL_XColor;

typedef unsigned long XID;
typedef unsigned long Atom;
typedef unsigned long KeySym;
typedef struct _VL_XDisplay VL_XDisplay;

typedef struct {
    int type; unsigned long serial; int send_event; VL_XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x, y, x_root, y_root; unsigned int state; unsigned int keycode; int same_screen;
} VL_XKeyEvent;

typedef struct {
    int type; unsigned long serial; int send_event; VL_XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x, y, x_root, y_root; unsigned int state; unsigned int button; int same_screen;
} VL_XButtonEvent;

typedef struct {
    int type; unsigned long serial; int send_event; VL_XDisplay* display;
    XID window; XID root; XID subwindow; unsigned long time;
    int x, y, x_root, y_root; unsigned int state; char is_hint; int same_screen;
} VL_XMotionEvent;

typedef struct {
    int type; unsigned long serial; int send_event; VL_XDisplay* display;
    XID event; XID window; int x, y, width, height, border_width;
    XID above; int override_redirect;
} VL_XConfigureEvent;

typedef struct {
    int type; unsigned long serial; int send_event; VL_XDisplay* display;
    XID window; Atom message_type; int format;
    union { char b[20]; short s[10]; long l[5]; } data;
} VL_XClientMessageEvent;

typedef union {
    int type;
    VL_XKeyEvent xkey;
    VL_XButtonEvent xbutton;
    VL_XMotionEvent xmotion;
    VL_XConfigureEvent xconfigure;
    VL_XClientMessageEvent xclient;
    long pad[24];
} VL_XEvent;

typedef VL_XDisplay* (*PFN_XOpenDisplay)(const char*);
typedef int (*PFN_XCloseDisplay)(VL_XDisplay*);
typedef int (*PFN_XDefaultScreen)(VL_XDisplay*);
typedef XID (*PFN_XRootWindow)(VL_XDisplay*, int);
typedef unsigned long (*PFN_XBlackPixel)(VL_XDisplay*, int);
typedef XID (*PFN_XCreateSimpleWindow)(VL_XDisplay*, XID, int, int, unsigned int, unsigned int, unsigned int, unsigned long, unsigned long);
typedef int (*PFN_XDestroyWindow)(VL_XDisplay*, XID);
typedef int (*PFN_XSelectInput)(VL_XDisplay*, XID, long);
typedef int (*PFN_XStoreName)(VL_XDisplay*, XID, const char*);
typedef Atom (*PFN_XInternAtom)(VL_XDisplay*, const char*, int);
typedef int (*PFN_XSetWMProtocols)(VL_XDisplay*, XID, Atom*, int);
typedef int (*PFN_XMapWindow)(VL_XDisplay*, XID);
typedef int (*PFN_XFlush)(VL_XDisplay*);
typedef int (*PFN_XPending)(VL_XDisplay*);
typedef int (*PFN_XNextEvent)(VL_XDisplay*, VL_XEvent*);
typedef KeySym (*PFN_XLookupKeysym)(VL_XKeyEvent*, int);
typedef int (*PFN_XGrabPointer)(VL_XDisplay*, XID, int, unsigned int, int, int, XID, XID, unsigned long);
typedef int (*PFN_XUngrabPointer)(VL_XDisplay*, unsigned long);
typedef int (*PFN_XWarpPointer)(VL_XDisplay*, XID, XID, int, int, unsigned int, unsigned int, int, int);
typedef XID (*PFN_XCreateBitmapFromData)(VL_XDisplay*, XID, const char*, unsigned int, unsigned int);
typedef XID (*PFN_XCreatePixmapCursor)(VL_XDisplay*, XID, XID, VL_XColor*, VL_XColor*, unsigned int, unsigned int);
typedef int (*PFN_XFreePixmap)(VL_XDisplay*, XID);
typedef int (*PFN_XFreeCursor)(VL_XDisplay*, XID);
typedef int (*PFN_XDefineCursor)(VL_XDisplay*, XID, XID);
typedef int (*PFN_XUndefineCursor)(VL_XDisplay*, XID);
typedef int (*PFN_XSendEvent)(VL_XDisplay*, XID, int, long, VL_XEvent*);

typedef struct {
    void* lib;
    int loaded;
    PFN_XOpenDisplay XOpenDisplay;
    PFN_XCloseDisplay XCloseDisplay;
    PFN_XDefaultScreen XDefaultScreen;
    PFN_XRootWindow XRootWindow;
    PFN_XBlackPixel XBlackPixel;
    PFN_XCreateSimpleWindow XCreateSimpleWindow;
    PFN_XDestroyWindow XDestroyWindow;
    PFN_XSelectInput XSelectInput;
    PFN_XStoreName XStoreName;
    PFN_XInternAtom XInternAtom;
    PFN_XSetWMProtocols XSetWMProtocols;
    PFN_XMapWindow XMapWindow;
    PFN_XFlush XFlush;
    PFN_XPending XPending;
    PFN_XNextEvent XNextEvent;
    PFN_XLookupKeysym XLookupKeysym;
    /* Optional extended X11 symbols for cursor grab/hide/fullscreen */
    PFN_XGrabPointer XGrabPointer;
    PFN_XUngrabPointer XUngrabPointer;
    PFN_XWarpPointer XWarpPointer;
    PFN_XCreateBitmapFromData XCreateBitmapFromData;
    PFN_XCreatePixmapCursor XCreatePixmapCursor;
    PFN_XFreePixmap XFreePixmap;
    PFN_XFreeCursor XFreeCursor;
    PFN_XDefineCursor XDefineCursor;
    PFN_XUndefineCursor XUndefineCursor;
    PFN_XSendEvent XSendEvent;
} VLXlib;

/* =========================================================================
 * Minimal Wayland client ABI (loaded dynamically via dlopen)
 * ========================================================================= */

struct wl_proxy;
struct wl_display;
struct wl_message { const char* name; const char* signature; const struct wl_interface** types; };
struct wl_interface { const char* name; int version; int method_count; const struct wl_message* methods; int event_count; const struct wl_message* events; };

typedef struct wl_display* (*PFN_wl_display_connect)(const char*);
typedef void (*PFN_wl_display_disconnect)(struct wl_display*);
typedef int (*PFN_wl_display_roundtrip)(struct wl_display*);
typedef int (*PFN_wl_display_dispatch_pending)(struct wl_display*);
typedef int (*PFN_wl_display_flush)(struct wl_display*);
typedef int (*PFN_wl_display_get_fd)(struct wl_display*);
typedef int (*PFN_wl_display_prepare_read)(struct wl_display*);
typedef int (*PFN_wl_display_read_events)(struct wl_display*);
typedef void (*PFN_wl_display_cancel_read)(struct wl_display*);
typedef int (*PFN_wl_proxy_add_listener)(struct wl_proxy*, void(**)(void), void*);
typedef void (*PFN_wl_proxy_destroy)(struct wl_proxy*);
typedef struct wl_proxy* (*PFN_wl_proxy_marshal_constructor)(struct wl_proxy*, uint32_t, const struct wl_interface*, ...);
typedef struct wl_proxy* (*PFN_wl_proxy_marshal_constructor_versioned)(struct wl_proxy*, uint32_t, const struct wl_interface*, uint32_t, ...);
typedef void (*PFN_wl_proxy_marshal)(struct wl_proxy*, uint32_t, ...);

typedef struct {
    void* lib;
    int loaded;
    const struct wl_interface* wl_registry_interface;
    const struct wl_interface* wl_compositor_interface;
    const struct wl_interface* wl_surface_interface;
    const struct wl_interface* wl_seat_interface;
    const struct wl_interface* wl_pointer_interface;
    const struct wl_interface* wl_keyboard_interface;
    PFN_wl_display_connect wl_display_connect;
    PFN_wl_display_disconnect wl_display_disconnect;
    PFN_wl_display_roundtrip wl_display_roundtrip;
    PFN_wl_display_dispatch_pending wl_display_dispatch_pending;
    PFN_wl_display_flush wl_display_flush;
    PFN_wl_display_get_fd wl_display_get_fd;
    PFN_wl_display_prepare_read wl_display_prepare_read;
    PFN_wl_display_read_events wl_display_read_events;
    PFN_wl_display_cancel_read wl_display_cancel_read;
    PFN_wl_proxy_add_listener wl_proxy_add_listener;
    PFN_wl_proxy_destroy wl_proxy_destroy;
    PFN_wl_proxy_marshal_constructor wl_proxy_marshal_constructor;
    PFN_wl_proxy_marshal_constructor_versioned wl_proxy_marshal_constructor_versioned;
    PFN_wl_proxy_marshal wl_proxy_marshal;
} VLWayland;

/* =========================================================================
 * Global loader & error state
 * ========================================================================= */

typedef struct {
    void* lib;
    int loaded;
    PFN_vkGetInstanceProcAddr gipa;
    PFN_vkCreateInstance vkCreateInstance;
    PFN_vkDestroyInstance vkDestroyInstance;
    PFN_vkEnumerateInstanceExtensionProperties vkEnumerateInstanceExtensionProperties;
    PFN_vkEnumerateInstanceLayerProperties vkEnumerateInstanceLayerProperties;
    PFN_vkGetPhysicalDeviceFormatProperties vkGetPhysicalDeviceFormatProperties;
    PFN_vkCreateSampler vkCreateSampler;
    PFN_vkDestroySampler vkDestroySampler;
    PFN_vkCmdCopyBufferToImage vkCmdCopyBufferToImage;
    PFN_vkCmdBlitImage vkCmdBlitImage;
    PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties;
    PFN_vkGetPhysicalDeviceFeatures vkGetPhysicalDeviceFeatures;
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties;
    PFN_vkCreateDevice vkCreateDevice;
    PFN_vkDestroyDevice vkDestroyDevice;
    PFN_vkGetDeviceQueue vkGetDeviceQueue;
    PFN_vkDeviceWaitIdle vkDeviceWaitIdle;
    PFN_vkQueueSubmit vkQueueSubmit;
    PFN_vkQueueWaitIdle vkQueueWaitIdle;
    PFN_vkAllocateMemory vkAllocateMemory;
    PFN_vkFreeMemory vkFreeMemory;
    PFN_vkMapMemory vkMapMemory;
    PFN_vkUnmapMemory vkUnmapMemory;
    PFN_vkCreateBuffer vkCreateBuffer;
    PFN_vkDestroyBuffer vkDestroyBuffer;
    PFN_vkGetBufferMemoryRequirements vkGetBufferMemoryRequirements;
    PFN_vkBindBufferMemory vkBindBufferMemory;
    PFN_vkCreateImage vkCreateImage;
    PFN_vkDestroyImage vkDestroyImage;
    PFN_vkGetImageMemoryRequirements vkGetImageMemoryRequirements;
    PFN_vkBindImageMemory vkBindImageMemory;
    PFN_vkCreateImageView vkCreateImageView;
    PFN_vkDestroyImageView vkDestroyImageView;
    PFN_vkCreateShaderModule vkCreateShaderModule;
    PFN_vkDestroyShaderModule vkDestroyShaderModule;
    PFN_vkCreateDescriptorSetLayout vkCreateDescriptorSetLayout;
    PFN_vkDestroyDescriptorSetLayout vkDestroyDescriptorSetLayout;
    PFN_vkCreateDescriptorPool vkCreateDescriptorPool;
    PFN_vkDestroyDescriptorPool vkDestroyDescriptorPool;
    PFN_vkAllocateDescriptorSets vkAllocateDescriptorSets;
    PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets;
    PFN_vkCreatePipelineLayout vkCreatePipelineLayout;
    PFN_vkDestroyPipelineLayout vkDestroyPipelineLayout;
    PFN_vkCreateGraphicsPipelines vkCreateGraphicsPipelines;
    PFN_vkCreateComputePipelines vkCreateComputePipelines;
    PFN_vkDestroyPipeline vkDestroyPipeline;
    PFN_vkCreateRenderPass vkCreateRenderPass;
    PFN_vkDestroyRenderPass vkDestroyRenderPass;
    PFN_vkCreateFramebuffer vkCreateFramebuffer;
    PFN_vkDestroyFramebuffer vkDestroyFramebuffer;
    PFN_vkCreateCommandPool vkCreateCommandPool;
    PFN_vkDestroyCommandPool vkDestroyCommandPool;
    PFN_vkAllocateCommandBuffers vkAllocateCommandBuffers;
    PFN_vkFreeCommandBuffers vkFreeCommandBuffers;
    PFN_vkResetCommandBuffer vkResetCommandBuffer;
    PFN_vkBeginCommandBuffer vkBeginCommandBuffer;
    PFN_vkEndCommandBuffer vkEndCommandBuffer;
    PFN_vkCmdBeginRenderPass vkCmdBeginRenderPass;
    PFN_vkCmdEndRenderPass vkCmdEndRenderPass;
    PFN_vkCmdBindPipeline vkCmdBindPipeline;
    PFN_vkCmdSetViewport vkCmdSetViewport;
    PFN_vkCmdSetScissor vkCmdSetScissor;
    PFN_vkCmdBindVertexBuffers vkCmdBindVertexBuffers;
    PFN_vkCmdBindIndexBuffer vkCmdBindIndexBuffer;
    PFN_vkCmdBindDescriptorSets vkCmdBindDescriptorSets;
    PFN_vkCmdPushConstants vkCmdPushConstants;
    PFN_vkCmdDraw vkCmdDraw;
    PFN_vkCmdDrawIndexed vkCmdDrawIndexed;
    PFN_vkCmdDrawIndexedIndirect vkCmdDrawIndexedIndirect;
    PFN_vkCmdDispatch vkCmdDispatch;
    PFN_vkCmdPipelineBarrier vkCmdPipelineBarrier;
    PFN_vkCmdCopyImageToBuffer vkCmdCopyImageToBuffer;
    PFN_vkCreateFence vkCreateFence;
    PFN_vkDestroyFence vkDestroyFence;
    PFN_vkWaitForFences vkWaitForFences;
    PFN_vkResetFences vkResetFences;
    PFN_vkCreateSemaphore vkCreateSemaphore;
    PFN_vkDestroySemaphore vkDestroySemaphore;
} VLVkFuncs;

typedef struct {
    VkBuffer       buf;
    VkDeviceMemory mem;
    void*          mapped;
    VkDeviceSize   size;
    VkFlags        usage;
} VLBuffer;

typedef struct {
    int             in_use;
    uint32_t        width;
    uint32_t        height;
    uint32_t        mip_levels;
    uint32_t        format;
    VkImage         img;
    VkDeviceMemory  mem;
    VkImageView     view;
    VkSampler       sampler;
    VkDescriptorSet sprite_ds;
} VLTexture;

typedef struct {
    int            in_use;
    uint32_t       gen;

    VkInstance     instance;
    VkPhysicalDevice phys;
    VkDevice       device;
    VkQueue        queue;
    uint32_t       queue_family;
    int            has_surface_ext;
    int            has_xlib_ext;
    int            has_wayland_ext;
    int            has_swapchain_ext;

    VLDeviceInfo   info;
    VkPhysicalDeviceMemoryProperties mem_props;
    uint32_t       depth_format;

    VkCommandPool  cmd_pool;
    VkCommandBuffer cmd_buf;
    VkFence        fence;
    VkDescriptorPool desc_pool;

    /* Offscreen render target */
    uint32_t       width;
    uint32_t       height;
    VkImage        color_img;
    VkDeviceMemory color_mem;
    VkImageView    color_view;
    VkImage        depth_img;
    VkDeviceMemory depth_mem;
    VkImageView    depth_view;
    VkRenderPass   offscreen_rp;
    VkFramebuffer  offscreen_fb;
    VLBuffer       readback_buf;

    /* Reusable dynamic GPU buffers */
    VLBuffer       ubo_buf;
    VLBuffer       v3d_buf;
    VLBuffer       i3d_buf;
    VLBuffer       v2d_buf;
    VLBuffer       i2d_buf;
    VLBuffer       compute_buf;

    /* Graphics shader modules & pipeline state */
    VkShaderModule v3d_mod;
    VkShaderModule f3d_mod;
    VkShaderModule v2d_mod;
    VkShaderModule f2d_mod;
    VkDescriptorSetLayout gfx_dsl;
    VkDescriptorSet       gfx_ds;
    VkPipelineLayout      gfx3d_layout;
    VkPipelineLayout      gfx2d_layout;
    VkPipeline            pipe3d_offscreen;
    VkPipeline            pipe2d_offscreen;
    int                   has_gfx_shaders;
    VkBuffer              bound_ubo_buf;
    VkDeviceSize          bound_ubo_size;

    /* Compute pipeline */
    VkShaderModule        comp_mod;
    VkDescriptorSetLayout comp_dsl;
    VkDescriptorSet       comp_ds;
    VkPipelineLayout      comp_layout;
    VkPipeline            comp_pipe;
    VkBuffer              bound_comp_buf;
    VkDeviceSize          bound_comp_size;
    int                   has_compute;

    /* Optional validation layer messenger */
    VkDebugUtilsMessengerEXT debug_messenger;
    PFN_vkDestroyDebugUtilsMessengerEXT vkDestroyDebugUtilsMessengerEXT;
    uint32_t              validation_errors;
    int                   validation_active;
    uint32_t              supports_msaa4;
    uint32_t              supports_hw_rt;
    uint64_t              min_ubo_align;
    void*                 r2;
    void*                 mote;
    void*                 rt;
    void*                 rt_pathtracer;
    void*                 bloodtide;
    void*                 aether;
    void*                 svg3d;
    void*                 solaris;

    /* Phase 2: Textures, Shadow Map, Textured PBR & 2D Sprite Pipelines */
    VLTexture             textures[VL_MAX_TEXTURES + 1]; /* index 0 = 1x1 white fallback */
    VkBuffer              staging_upload_buf;
    VkDeviceMemory        staging_upload_mem;
    void*                 staging_upload_mapped;
    VkDeviceSize          staging_upload_size;
    VLBuffer              shadow_ubo_buf;

    uint32_t              shadow_size;
    VkImage               shadow_img;
    VkDeviceMemory        shadow_mem;
    VkImageView           shadow_view;
    VkSampler             shadow_sampler;
    VkRenderPass          shadow_rp;
    VkFramebuffer         shadow_fb;

    VkShaderModule        sh_v_mod;
    VkShaderModule        pbr_p2_v_mod;
    VkShaderModule        pbr_p2_f_mod;
    VkShaderModule        spr_v_mod;
    VkShaderModule        spr_f_mod;
    VkDescriptorSetLayout sh_dsl;
    VkDescriptorSet       sh_ds;
    VkPipelineLayout      sh_layout;
    VkPipeline            sh_pipe;
    VkDescriptorSetLayout pbr_p2_dsl;
    VkDescriptorSet       pbr_p2_ds;
    VkPipelineLayout      pbr_p2_layout;
    VkPipeline            pbr_p2_pipe;
    VkDescriptorSetLayout spr_dsl;
    VkPipelineLayout      spr_layout;
    VkPipeline            spr_pipe;
    int                   has_p2_pipelines;

    /* Phase 3: HDR16F + Bloom + FXAA + UI SDF */
    uint32_t              hdr_format;
    uint32_t              hdr_w;
    uint32_t              hdr_h;
    uint32_t              bloom_w;
    uint32_t              bloom_h;
    VkImage               hdr_img;
    VkDeviceMemory        hdr_mem;
    VkImageView           hdr_view;
    VkSampler             hdr_sampler;
    VkImage               hdr_depth_img;
    VkDeviceMemory        hdr_depth_mem;
    VkImageView           hdr_depth_view;
    VkRenderPass          hdr_rp;
    VkFramebuffer         hdr_fb;
    VkImage               bloom_a_img, bloom_b_img;
    VkDeviceMemory        bloom_a_mem, bloom_b_mem;
    VkImageView           bloom_a_view, bloom_b_view;
    VkRenderPass          bloom_rp;
    VkFramebuffer         bloom_a_fb, bloom_b_fb;
    VkRenderPass          comp_rp;
    VkFramebuffer         comp_fb;
    VkShaderModule        fs_tri_v_mod, bloom_ext_f_mod, bloom_blur_f_mod, comp_fxaa_f_mod;
    VkShaderModule        ui_sdf_v_mod, ui_sdf_f_mod;
    VkDescriptorSetLayout bloom_dsl, comp_fxaa_dsl;
    VkDescriptorSet       bloom_ext_ds, bloom_blur_h_ds, bloom_blur_v_ds, comp_fxaa_ds;
    VkPipelineLayout      bloom_layout, comp_fxaa_layout;
    VkPipeline            bloom_ext_pipe, bloom_blur_pipe, comp_fxaa_pipe;
    VkPipeline            pbr_hdr_pipe, ui_sdf_comp_pipe;
    VLBuffer              post_ubo_buf, post_h_ubo_buf, post_v_ubo_buf;
    int                   has_p3_pipelines;

    /* Phase 4: Instancing, Skinning, Compute Particles & Frustum Culling */
    VkShaderModule        inst_v_mod, inst_f_mod;
    VkPipeline            inst_pipe;
    int                   has_inst_pipeline;
    VLBuffer              inst_buf;

    VkShaderModule        skin_v_mod, skin_f_mod;
    VkDescriptorSetLayout skin_dsl;
    VkDescriptorSet       skin_ds;
    VkPipelineLayout      skin_layout;
    VkPipeline            skin_pipe;
    int                   has_skin_pipeline;
    VLBuffer              skin_v_buf, bone_buf;

    VkShaderModule        part_mod;
    VkDescriptorSetLayout part_dsl;
    VkDescriptorSet       part_ds;
    VkPipelineLayout      part_layout;
    VkPipeline            part_pipe;
    int                   has_part_pipeline;
    VLBuffer              part_buf;

    VkShaderModule        cull_mod;
    VkDescriptorSetLayout cull_dsl;
    VkDescriptorSet       cull_ds;
    VkPipelineLayout      cull_layout;
    VkPipeline            cull_pipe;
    int                   has_cull_pipeline;
    VLBuffer              cull_ubo_buf, cull_sph_buf, cull_out_buf;
} VLContext;

int32_t vl_vk_window_destroy(uint64_t win_handle);
static void vl_destroy_p3_targets(VLContext* c);
static void vl_cleanup_p34_slot(VLContext* c);
static void vl_cleanup_r2_slot(VLContext* c);
static void vl_cleanup_mote_slot(VLContext* c);
static void vl_cleanup_rt_slot(VLContext* c);
static void vl_cleanup_rt_pathtracer_slot(VLContext* c);
static void vl_cleanup_bloodtide_slot(VLContext* c);
static void vl_cleanup_aether_slot(VLContext* c);
static void vl_cleanup_svg3d_slot(VLContext* c);
static void vl_cleanup_solaris_slot(VLContext* c);
static void vl_cleanup_custom_mat_slot(VLContext* c);

typedef struct {
    int            in_use;
    uint32_t       gen;
    uint64_t       ctx_handle;
    uint32_t       backend;
    uint32_t       width;
    uint32_t       height;
    int            vsync;
    int            prefer_immediate;
    int            closed;

    /* X11 state */
    VL_XDisplay*   x_dpy;
    XID            x_win;
    Atom           x_wm_delete;
    XID            x_blank_cursor;
    int            x_warping;

    /* Cursor / input / present state (shared across X11 & Wayland) */
    uint32_t       cursor_visible;
    uint32_t       cursor_grab_mode;
    uint32_t       present_mode_req;
    int            fullscreen;
    int            has_last_cursor;
    float          last_cursor_x;
    float          last_cursor_y;
    uint32_t       kb_mods;

    /* Wayland state */
    struct wl_display*  wl_dpy;
    struct wl_proxy*    wl_registry;
    struct wl_proxy*    wl_compositor;
    struct wl_proxy*    wl_surface;
    struct wl_proxy*    wl_seat;
    struct wl_proxy*    wl_pointer;
    struct wl_proxy*    wl_keyboard;
    struct wl_proxy*    xdg_wm_base;
    struct wl_proxy*    xdg_surface;
    struct wl_proxy*    xdg_toplevel;
    struct wl_proxy*    wl_rel_ptr_mgr;
    struct wl_proxy*    wl_rel_ptr;
    struct wl_proxy*    wl_ptr_constraints;
    struct wl_proxy*    wl_locked_ptr;
    struct wl_proxy*    wl_confined_ptr;
    uint32_t            wl_pointer_serial;
    int                 wl_configured;
    int                 wl_pending_w;
    int                 wl_pending_h;

    /* Event ring buffer */
    VLWindowEvent  events[VL_MAX_EVENT_QUEUE];
    uint32_t       evt_head;
    uint32_t       evt_tail;

    /* Swapchain */
    VkSurfaceKHR   surface;
    VkSwapchainKHR swapchain;
    uint32_t       sc_format;
    uint32_t       sc_colorspace;
    uint32_t       sc_w;
    uint32_t       sc_h;
    uint32_t       sc_img_count;
    VkImage        sc_imgs[VL_MAX_SWAPCHAIN_IMAGES];
    VkImageView    sc_views[VL_MAX_SWAPCHAIN_IMAGES];
    VkFramebuffer  sc_fbs[VL_MAX_SWAPCHAIN_IMAGES];
    VkImage        sc_depth_img;
    VkDeviceMemory sc_depth_mem;
    VkImageView    sc_depth_view;
    VkRenderPass   sc_rp;
    VkPipeline     pipe3d_sc;
    VkPipeline     pipe2d_sc;
    VkSemaphore    sem_acquire;
    VkSemaphore    sem_present;
    VkFence        sc_fence;
    VkCommandBuffer sc_cmd;

    /* WSI function pointers (loaded per instance) */
    PFN_vkCreateXlibSurfaceKHR vkCreateXlibSurfaceKHR;
    PFN_vkCreateWaylandSurfaceKHR vkCreateWaylandSurfaceKHR;
    PFN_vkDestroySurfaceKHR vkDestroySurfaceKHR;
    PFN_vkGetPhysicalDeviceSurfaceSupportKHR vkGetPhysicalDeviceSurfaceSupportKHR;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR vkGetPhysicalDeviceSurfaceCapabilitiesKHR;
    PFN_vkGetPhysicalDeviceSurfaceFormatsKHR vkGetPhysicalDeviceSurfaceFormatsKHR;
    PFN_vkGetPhysicalDeviceSurfacePresentModesKHR vkGetPhysicalDeviceSurfacePresentModesKHR;
    PFN_vkCreateSwapchainKHR vkCreateSwapchainKHR;
    PFN_vkDestroySwapchainKHR vkDestroySwapchainKHR;
    PFN_vkGetSwapchainImagesKHR vkGetSwapchainImagesKHR;
    PFN_vkAcquireNextImageKHR vkAcquireNextImageKHR;
    PFN_vkQueuePresentKHR vkQueuePresentKHR;
} VLWindow;

static VLVkFuncs g_vk = {0};
static VLXlib    g_xlib = {0};
static VLWayland g_wl = {0};
static VLContext g_ctxs[VL_MAX_CONTEXTS];
static VLWindow  g_wins[VL_MAX_WINDOWS];
static char      g_last_error[VL_MAX_ERROR_LEN];

static void vl_set_err(const char* msg) {
    if (!msg) {
        g_last_error[0] = '\0';
        return;
    }
    size_t n = strlen(msg);
    if (n >= VL_MAX_ERROR_LEN) n = VL_MAX_ERROR_LEN - 1;
    memcpy(g_last_error, msg, n);
    g_last_error[n] = '\0';
}

static uint64_t vl_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000L);
}

static uint64_t vl_make_handle(uint32_t idx, uint32_t gen) {
    return ((uint64_t)(gen ? gen : 1u) << 32) | (uint64_t)(idx + 1u);
}

static VLContext* vl_get_ctx(uint64_t handle) {
    uint32_t lo = (uint32_t)(handle & 0xFFFFFFFFu);
    uint32_t hi = (uint32_t)(handle >> 32);
    if (lo == 0 || lo > VL_MAX_CONTEXTS) return NULL;
    VLContext* c = &g_ctxs[lo - 1u];
    if (!c->in_use || c->gen != hi) return NULL;
    return c;
}

static VLWindow* vl_get_win(uint64_t handle) {
    uint32_t lo = (uint32_t)(handle & 0xFFFFFFFFu);
    uint32_t hi = (uint32_t)(handle >> 32);
    if (lo == 0 || lo > VL_MAX_WINDOWS) return NULL;
    VLWindow* w = &g_wins[lo - 1u];
    if (!w->in_use || w->gen != hi) return NULL;
    return w;
}

static void vl_push_event(VLWindow* w, const VLWindowEvent* ev) {
    uint32_t next = (w->evt_head + 1u) % VL_MAX_EVENT_QUEUE;
    if (next == w->evt_tail) {
        /* Drop oldest when saturated */
        w->evt_tail = (w->evt_tail + 1u) % VL_MAX_EVENT_QUEUE;
    }
    w->events[w->evt_head] = *ev;
    w->evt_head = next;
}

/* =========================================================================
 * Dynamic loader helpers
 * ========================================================================= */

static int vl_load_vulkan(void) {
    if (g_vk.loaded == 1) return VL_VK_OK;
    if (g_vk.loaded == -1) return VL_VK_ERR_UNAVAILABLE;

    const char* env_loader = getenv("VL_VULKAN_LOADER");
#if defined(_WIN32)
    /* Platform note: Windows vulkan-1.dll dynamic loading (untested on Linux host) */
    HMODULE hmod = env_loader && env_loader[0] ? LoadLibraryA(env_loader) : LoadLibraryA("vulkan-1.dll");
    g_vk.lib = (void*)hmod;
#elif defined(__APPLE__)
    const char* candidates[5];
    int count = 0;
    if (env_loader && env_loader[0]) candidates[count++] = env_loader;
    candidates[count++] = "libMoltenVK.dylib";
    candidates[count++] = "libvulkan.1.dylib";
    candidates[count++] = "/usr/local/lib/libMoltenVK.dylib";
    candidates[count++] = "/opt/homebrew/lib/libMoltenVK.dylib";
    for (int i = 0; i < count; i++) {
        g_vk.lib = dlopen(candidates[i], RTLD_NOW | RTLD_LOCAL);
        if (g_vk.lib) break;
    }
#else
    const char* candidates[6];
    int count = 0;
    if (env_loader && env_loader[0]) candidates[count++] = env_loader;
    candidates[count++] = "libvulkan.so.1";
    candidates[count++] = "libvulkan.so";
    candidates[count++] = "/usr/lib/libvulkan.so.1";
    candidates[count++] = "/usr/lib/x86_64-linux-gnu/libvulkan.so.1";
    candidates[count++] = "/usr/lib/aarch64-linux-gnu/libvulkan.so.1";

    for (int i = 0; i < count; i++) {
        g_vk.lib = dlopen(candidates[i], RTLD_NOW | RTLD_LOCAL);
        if (g_vk.lib) break;
    }
#endif
    if (!g_vk.lib) {
        g_vk.loaded = -1;
        vl_set_err("libvulkan.so.1 not found via dlopen (set VL_VULKAN_LOADER or LD_LIBRARY_PATH)");
        return VL_VK_ERR_UNAVAILABLE;
    }

    g_vk.gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_vk.lib, "vkGetInstanceProcAddr");
    if (!g_vk.gipa) {
        dlclose(g_vk.lib);
        g_vk.lib = NULL;
        g_vk.loaded = -1;
        vl_set_err("vkGetInstanceProcAddr missing from Vulkan loader");
        return VL_VK_ERR_UNAVAILABLE;
    }

#define LOAD_VK(fn) \
    do { \
        g_vk.fn = (PFN_##fn)dlsym(g_vk.lib, #fn); \
        if (!g_vk.fn) g_vk.fn = (PFN_##fn)g_vk.gipa(NULL, #fn); \
        if (!g_vk.fn) { vl_set_err("missing Vulkan symbol: " #fn); dlclose(g_vk.lib); g_vk.lib = NULL; g_vk.loaded = -1; return VL_VK_ERR_UNAVAILABLE; } \
    } while (0)

    LOAD_VK(vkCreateInstance);
    LOAD_VK(vkDestroyInstance);
    LOAD_VK(vkEnumerateInstanceExtensionProperties);
    LOAD_VK(vkEnumerateInstanceLayerProperties);
    LOAD_VK(vkGetPhysicalDeviceFormatProperties);
    LOAD_VK(vkCreateSampler);
    LOAD_VK(vkDestroySampler);
    LOAD_VK(vkCmdCopyBufferToImage);
    LOAD_VK(vkCmdBlitImage);
    LOAD_VK(vkEnumeratePhysicalDevices);
    LOAD_VK(vkGetPhysicalDeviceProperties);
    LOAD_VK(vkGetPhysicalDeviceFeatures);
    LOAD_VK(vkGetPhysicalDeviceMemoryProperties);
    LOAD_VK(vkGetPhysicalDeviceQueueFamilyProperties);
    LOAD_VK(vkCreateDevice);
    LOAD_VK(vkDestroyDevice);
    LOAD_VK(vkGetDeviceQueue);
    LOAD_VK(vkDeviceWaitIdle);
    LOAD_VK(vkQueueSubmit);
    LOAD_VK(vkQueueWaitIdle);
    LOAD_VK(vkAllocateMemory);
    LOAD_VK(vkFreeMemory);
    LOAD_VK(vkMapMemory);
    LOAD_VK(vkUnmapMemory);
    LOAD_VK(vkCreateBuffer);
    LOAD_VK(vkDestroyBuffer);
    LOAD_VK(vkGetBufferMemoryRequirements);
    LOAD_VK(vkBindBufferMemory);
    LOAD_VK(vkCreateImage);
    LOAD_VK(vkDestroyImage);
    LOAD_VK(vkGetImageMemoryRequirements);
    LOAD_VK(vkBindImageMemory);
    LOAD_VK(vkCreateImageView);
    LOAD_VK(vkDestroyImageView);
    LOAD_VK(vkCreateShaderModule);
    LOAD_VK(vkDestroyShaderModule);
    LOAD_VK(vkCreateDescriptorSetLayout);
    LOAD_VK(vkDestroyDescriptorSetLayout);
    LOAD_VK(vkCreateDescriptorPool);
    LOAD_VK(vkDestroyDescriptorPool);
    LOAD_VK(vkAllocateDescriptorSets);
    LOAD_VK(vkUpdateDescriptorSets);
    LOAD_VK(vkCreatePipelineLayout);
    LOAD_VK(vkDestroyPipelineLayout);
    LOAD_VK(vkCreateGraphicsPipelines);
    LOAD_VK(vkCreateComputePipelines);
    LOAD_VK(vkDestroyPipeline);
    LOAD_VK(vkCreateRenderPass);
    LOAD_VK(vkDestroyRenderPass);
    LOAD_VK(vkCreateFramebuffer);
    LOAD_VK(vkDestroyFramebuffer);
    LOAD_VK(vkCreateCommandPool);
    LOAD_VK(vkDestroyCommandPool);
    LOAD_VK(vkAllocateCommandBuffers);
    LOAD_VK(vkFreeCommandBuffers);
    LOAD_VK(vkResetCommandBuffer);
    LOAD_VK(vkBeginCommandBuffer);
    LOAD_VK(vkEndCommandBuffer);
    LOAD_VK(vkCmdBeginRenderPass);
    LOAD_VK(vkCmdEndRenderPass);
    LOAD_VK(vkCmdBindPipeline);
    LOAD_VK(vkCmdSetViewport);
    LOAD_VK(vkCmdSetScissor);
    LOAD_VK(vkCmdBindVertexBuffers);
    LOAD_VK(vkCmdBindIndexBuffer);
    LOAD_VK(vkCmdBindDescriptorSets);
    LOAD_VK(vkCmdPushConstants);
    LOAD_VK(vkCmdDraw);
    LOAD_VK(vkCmdDrawIndexed);
    LOAD_VK(vkCmdDrawIndexedIndirect);
    LOAD_VK(vkCmdDispatch);
    LOAD_VK(vkCmdPipelineBarrier);
    LOAD_VK(vkCmdCopyImageToBuffer);
    LOAD_VK(vkCreateFence);
    LOAD_VK(vkDestroyFence);
    LOAD_VK(vkWaitForFences);
    LOAD_VK(vkResetFences);
    LOAD_VK(vkCreateSemaphore);
    LOAD_VK(vkDestroySemaphore);
#undef LOAD_VK

    g_vk.loaded = 1;
    return VL_VK_OK;
}

static int vl_load_xlib(void) {
    if (g_xlib.loaded == 1) return 1;
    if (g_xlib.loaded == -1) return 0;
    g_xlib.lib = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!g_xlib.lib) g_xlib.lib = dlopen("libX11.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_xlib.lib) {
        g_xlib.loaded = -1;
        return 0;
    }
#define LOAD_X(fn) \
    do { g_xlib.fn = (PFN_##fn)dlsym(g_xlib.lib, #fn); if (!g_xlib.fn) { dlclose(g_xlib.lib); g_xlib.lib = NULL; g_xlib.loaded = -1; return 0; } } while (0)
    LOAD_X(XOpenDisplay);
    LOAD_X(XCloseDisplay);
    LOAD_X(XDefaultScreen);
    LOAD_X(XRootWindow);
    LOAD_X(XBlackPixel);
    LOAD_X(XCreateSimpleWindow);
    LOAD_X(XDestroyWindow);
    LOAD_X(XSelectInput);
    LOAD_X(XStoreName);
    LOAD_X(XInternAtom);
    LOAD_X(XSetWMProtocols);
    LOAD_X(XMapWindow);
    LOAD_X(XFlush);
    LOAD_X(XPending);
    LOAD_X(XNextEvent);
    LOAD_X(XLookupKeysym);
#undef LOAD_X
#define LOAD_X_OPT(fn) do { g_xlib.fn = (PFN_##fn)dlsym(g_xlib.lib, #fn); } while (0)
    LOAD_X_OPT(XGrabPointer);
    LOAD_X_OPT(XUngrabPointer);
    LOAD_X_OPT(XWarpPointer);
    LOAD_X_OPT(XCreateBitmapFromData);
    LOAD_X_OPT(XCreatePixmapCursor);
    LOAD_X_OPT(XFreePixmap);
    LOAD_X_OPT(XFreeCursor);
    LOAD_X_OPT(XDefineCursor);
    LOAD_X_OPT(XUndefineCursor);
    LOAD_X_OPT(XSendEvent);
#undef LOAD_X_OPT
    g_xlib.loaded = 1;
    return 1;
}

static int vl_load_wayland(void) {
    if (g_wl.loaded == 1) return 1;
    if (g_wl.loaded == -1) return 0;
    g_wl.lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!g_wl.lib) g_wl.lib = dlopen("libwayland-client.so", RTLD_NOW | RTLD_LOCAL);
    if (!g_wl.lib) {
        g_wl.loaded = -1;
        return 0;
    }
#define LOAD_WL_SYM(fn) \
    do { g_wl.fn = (PFN_##fn)dlsym(g_wl.lib, #fn); if (!g_wl.fn) { dlclose(g_wl.lib); g_wl.lib = NULL; g_wl.loaded = -1; return 0; } } while (0)
    LOAD_WL_SYM(wl_display_connect);
    LOAD_WL_SYM(wl_display_disconnect);
    LOAD_WL_SYM(wl_display_roundtrip);
    LOAD_WL_SYM(wl_display_dispatch_pending);
    LOAD_WL_SYM(wl_display_flush);
    LOAD_WL_SYM(wl_proxy_add_listener);
    LOAD_WL_SYM(wl_proxy_destroy);
    LOAD_WL_SYM(wl_proxy_marshal_constructor);
    LOAD_WL_SYM(wl_proxy_marshal_constructor_versioned);
    LOAD_WL_SYM(wl_proxy_marshal);
#undef LOAD_WL_SYM
    g_wl.wl_display_get_fd = (PFN_wl_display_get_fd)dlsym(g_wl.lib, "wl_display_get_fd");
    g_wl.wl_display_prepare_read = (PFN_wl_display_prepare_read)dlsym(g_wl.lib, "wl_display_prepare_read");
    g_wl.wl_display_read_events = (PFN_wl_display_read_events)dlsym(g_wl.lib, "wl_display_read_events");
    g_wl.wl_display_cancel_read = (PFN_wl_display_cancel_read)dlsym(g_wl.lib, "wl_display_cancel_read");
#define LOAD_WL_IF(name) \
    do { g_wl.name = (const struct wl_interface*)dlsym(g_wl.lib, #name); if (!g_wl.name) { dlclose(g_wl.lib); g_wl.lib = NULL; g_wl.loaded = -1; return 0; } } while (0)
    LOAD_WL_IF(wl_registry_interface);
    LOAD_WL_IF(wl_compositor_interface);
    LOAD_WL_IF(wl_surface_interface);
    LOAD_WL_IF(wl_seat_interface);
    LOAD_WL_IF(wl_pointer_interface);
    LOAD_WL_IF(wl_keyboard_interface);
#undef LOAD_WL_IF
    g_wl.loaded = 1;
    return 1;
}

/* =========================================================================
 * Physical device scoring & helpers
 * ========================================================================= */

static int vl_has_ext(const VkExtensionProperties* exts, uint32_t count, const char* name) {
    for (uint32_t i = 0; i < count; i++) {
        if (strcmp(exts[i].extensionName, name) == 0) return 1;
    }
    return 0;
}

static uint64_t vl_calc_vram_mb(const VkPhysicalDeviceMemoryProperties* mp) {
    uint64_t bytes = 0;
    for (uint32_t i = 0; i < mp->memoryHeapCount && i < 16u; i++) {
        if (mp->memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
            bytes += mp->memoryHeaps[i].size;
        }
    }
    return bytes / (1024ULL * 1024ULL);
}

static void vl_fill_dev_info(VkPhysicalDevice pd, VLDeviceInfo* out) {
    memset(out, 0, sizeof(*out));
    VL_VkPhysicalDeviceProperties props;
    memset(&props, 0, sizeof(props));
    g_vk.vkGetPhysicalDeviceProperties(pd, &props);
    VkPhysicalDeviceMemoryProperties mp;
    memset(&mp, 0, sizeof(mp));
    g_vk.vkGetPhysicalDeviceMemoryProperties(pd, &mp);

    out->vendor_id = props.vendorID;
    out->device_id = props.deviceID;
    out->device_type = props.deviceType;
    out->api_version = props.apiVersion;
    out->driver_version = props.driverVersion;
    out->is_discrete = (props.deviceType == VL_DEV_DISCRETE) ? 1u : 0u;
    out->is_hardware = (props.deviceType == VL_DEV_DISCRETE ||
                        props.deviceType == VL_DEV_INTEGRATED ||
                        props.deviceType == VL_DEV_VIRTUAL) ? 1u : 0u;
    out->vram_mb = vl_calc_vram_mb(&mp);
    strncpy(out->name, props.deviceName, sizeof(out->name) - 1);
    out->name[sizeof(out->name) - 1] = '\0';
}

static int64_t vl_score_device(const VLDeviceInfo* info, uint32_t pref) {
    int64_t score = 0;
    if (pref == VL_PREF_LOW_POWER) {
        if (info->device_type == VL_DEV_INTEGRATED) score += 100000;
        else if (info->device_type == VL_DEV_DISCRETE) score += 50000;
        else if (info->device_type == VL_DEV_VIRTUAL) score += 10000;
        else if (info->device_type == VL_DEV_CPU) score += 1000;
    } else {
        /* HighPerformance or None: discrete -> integrated -> virtual -> CPU */
        if (info->device_type == VL_DEV_DISCRETE) score += 100000;
        else if (info->device_type == VL_DEV_INTEGRATED) score += 50000;
        else if (info->device_type == VL_DEV_VIRTUAL) score += 10000;
        else if (info->device_type == VL_DEV_CPU) score += 1000;
    }
    score += (int64_t)(info->vram_mb > 65536ULL ? 65536ULL : info->vram_mb);
    return score;
}

static int vl_find_memory_type(const VkPhysicalDeviceMemoryProperties* mp,
                               uint32_t type_bits,
                               VkFlags required) {
    for (uint32_t i = 0; i < mp->memoryTypeCount && i < 32u; i++) {
        if ((type_bits & (1u << i)) &&
            (mp->memoryTypes[i].propertyFlags & required) == required) {
            return (int)i;
        }
    }
    return -1;
}

static int vl_find_queue_family(VkPhysicalDevice pd, uint32_t* out_idx) {
    uint32_t count = 0;
    g_vk.vkGetPhysicalDeviceQueueFamilyProperties(pd, &count, NULL);
    if (count == 0) return 0;
    if (count > 32) count = 32;
    VkQueueFamilyProperties qfs[32];
    g_vk.vkGetPhysicalDeviceQueueFamilyProperties(pd, &count, qfs);
    for (uint32_t i = 0; i < count; i++) {
        if ((qfs[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) ==
            (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) {
            *out_idx = i;
            return 1;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        if (qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            *out_idx = i;
            return 1;
        }
    }
    return 0;
}

static VkBool32 vl_debug_callback(uint32_t sev, uint32_t types, const void* cb_data, void* user_data) {
    (void)types;
    uint32_t* err_count = (uint32_t*)user_data;
    /* VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT = 0x1000 */
    if (err_count && (sev & 0x1000u)) {
        (*err_count)++;
        if (cb_data) {
            /* VkDebugUtilsMessengerCallbackDataEXT (LP64): sType(0), pNext(8), flags(16), pMessageIdName(24), messageIdNumber(32), pMessage(40) */
            const uint8_t* raw = (const uint8_t*)cb_data;
            const char* msg_id = NULL;
            const char* msg = NULL;
            memcpy(&msg_id, raw + 24, sizeof(msg_id));
            memcpy(&msg, raw + 40, sizeof(msg));
            fprintf(stderr, "[VK_VALIDATION_ERROR] %s: %s\n",
                    msg_id ? msg_id : "(unknown)", msg ? msg : "(no message)");
        }
    }
    return VK_FALSE;
}

static int vl_has_layer(const VkLayerProperties* layers, uint32_t count, const char* name) {
    for (uint32_t i = 0; i < count; i++) {
        if (strcmp(layers[i].layerName, name) == 0) return 1;
    }
    return 0;
}

static int vl_create_instance_ex(VkInstance* out_inst, int* has_surf, int* has_xlib, int* has_wl,
                                 int want_val, int* enabled_val) {
    uint32_t ext_count = 0;
    g_vk.vkEnumerateInstanceExtensionProperties(NULL, &ext_count, NULL);
    VkExtensionProperties* exts = NULL;
    if (ext_count > 0) {
        exts = (VkExtensionProperties*)calloc(ext_count, sizeof(*exts));
        if (!exts) {
            vl_set_err("OOM enumerating instance extensions");
            return VL_VK_ERR_OUT_OF_MEMORY;
        }
        g_vk.vkEnumerateInstanceExtensionProperties(NULL, &ext_count, exts);
    }

    const char* want[5];
    uint32_t nwant = 0;
    *has_surf = 0;
    *has_xlib = 0;
    *has_wl = 0;
    if (enabled_val) *enabled_val = 0;

    if (exts && vl_has_ext(exts, ext_count, "VK_KHR_surface")) {
        want[nwant++] = "VK_KHR_surface";
        *has_surf = 1;
        if (vl_has_ext(exts, ext_count, "VK_KHR_xlib_surface")) {
            want[nwant++] = "VK_KHR_xlib_surface";
            *has_xlib = 1;
        }
        if (vl_has_ext(exts, ext_count, "VK_KHR_wayland_surface")) {
            want[nwant++] = "VK_KHR_wayland_surface";
            *has_wl = 1;
        }
    }

    const char* layers_req[1] = { "VK_LAYER_KHRONOS_validation" };
    uint32_t nlayers = 0;
    if (want_val) {
        uint32_t lcount = 0;
        g_vk.vkEnumerateInstanceLayerProperties(&lcount, NULL);
        if (lcount > 0) {
            VkLayerProperties* lprops = (VkLayerProperties*)calloc(lcount, sizeof(*lprops));
            if (lprops) {
                g_vk.vkEnumerateInstanceLayerProperties(&lcount, lprops);
                if (vl_has_layer(lprops, lcount, "VK_LAYER_KHRONOS_validation")) {
                    nlayers = 1;
                    if (exts && vl_has_ext(exts, ext_count, "VK_EXT_debug_utils")) {
                        want[nwant++] = "VK_EXT_debug_utils";
                    }
                    if (enabled_val) *enabled_val = 1;
                }
                free(lprops);
            }
        }
    }
    free(exts);

    VkApplicationInfo app = {0};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "Vogelleiche";
    app.applicationVersion = 1;
    app.pEngineName = "Vogelleiche";
    app.engineVersion = 1;
    app.apiVersion = VK_API_VERSION_1_2;

    VkInstanceCreateInfo ci = {0};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;
    ci.enabledLayerCount = nlayers;
    ci.ppEnabledLayerNames = nlayers ? layers_req : NULL;
    ci.enabledExtensionCount = nwant;
    ci.ppEnabledExtensionNames = nwant ? want : NULL;

    VkResult r = g_vk.vkCreateInstance(&ci, NULL, out_inst);
    if (r != VK_SUCCESS) {
        char buf[128];
        snprintf(buf, sizeof(buf), "vkCreateInstance failed (%d)", (int)r);
        vl_set_err(buf);
        return VL_VK_ERR_UNAVAILABLE;
    }
    return VL_VK_OK;
}

static int vl_create_instance(VkInstance* out_inst, int* has_surf, int* has_xlib, int* has_wl) {
    return vl_create_instance_ex(out_inst, has_surf, has_xlib, has_wl, 0, NULL);
}

/* =========================================================================
 * Buffer & Image allocation helpers
 * ========================================================================= */

static void vl_destroy_buffer(VkDevice dev, VLBuffer* b) {
    if (b->mapped) {
        g_vk.vkUnmapMemory(dev, b->mem);
        b->mapped = NULL;
    }
    if (b->buf != VK_NULL_HANDLE) {
        g_vk.vkDestroyBuffer(dev, b->buf, NULL);
        b->buf = VK_NULL_HANDLE;
    }
    if (b->mem != VK_NULL_HANDLE) {
        g_vk.vkFreeMemory(dev, b->mem, NULL);
        b->mem = VK_NULL_HANDLE;
    }
    b->size = 0;
    b->usage = 0;
}

static int vl_ensure_buffer(VLContext* c, VLBuffer* b, VkDeviceSize needed, VkFlags usage) {
    if (needed == 0) needed = 256;
    if (b->buf != VK_NULL_HANDLE && b->size >= needed && (b->usage & usage) == usage) {
        return VL_VK_OK;
    }
    vl_destroy_buffer(c->device, b);

    VkDeviceSize alloc_sz = needed < 4096 ? 4096 : ((needed + 4095) & ~(VkDeviceSize)4095);
    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = alloc_sz;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (g_vk.vkCreateBuffer(c->device, &bci, NULL, &b->buf) != VK_SUCCESS) {
        vl_set_err("vkCreateBuffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetBufferMemoryRequirements(c->device, b->buf, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt < 0) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("no HOST_VISIBLE|HOST_COHERENT memory type");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &b->mem) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("vkAllocateMemory for buffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindBufferMemory(c->device, b->buf, b->mem, 0) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("vkBindBufferMemory failed");
        return VL_VK_ERR_INTERNAL;
    }
    if (g_vk.vkMapMemory(c->device, b->mem, 0, alloc_sz, 0, &b->mapped) != VK_SUCCESS) {
        vl_destroy_buffer(c->device, b);
        vl_set_err("vkMapMemory failed");
        return VL_VK_ERR_INTERNAL;
    }
    b->size = alloc_sz;
    b->usage = usage;
    return VL_VK_OK;
}

static int vl_create_image_2d(VLContext* c, uint32_t w, uint32_t h, uint32_t format,
                              VkFlags usage, VkFlags aspect,
                              VkImage* out_img, VkDeviceMemory* out_mem, VkImageView* out_view) {
    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = format;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1;
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (g_vk.vkCreateImage(c->device, &ici, NULL, out_img) != VK_SUCCESS) {
        vl_set_err("vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, *out_img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) {
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        vl_set_err("no compatible memory type for image");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, out_mem) != VK_SUCCESS) {
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        vl_set_err("vkAllocateMemory for image failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindImageMemory(c->device, *out_img, *out_mem, 0) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, *out_mem, NULL);
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        vl_set_err("vkBindImageMemory failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = *out_img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = format;
    ivci.subresourceRange.aspectMask = aspect;
    ivci.subresourceRange.levelCount = 1;
    ivci.subresourceRange.layerCount = 1;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, out_view) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, *out_mem, NULL);
        g_vk.vkDestroyImage(c->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        vl_set_err("vkCreateImageView failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static int vl_create_render_pass(VkDevice dev, uint32_t color_fmt, uint32_t depth_fmt,
                                 uint32_t final_layout, VkRenderPass* out_rp) {
    VkAttachmentDescription atts[2];
    memset(atts, 0, sizeof(atts));
    atts[0].format = color_fmt;
    atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = final_layout;

    atts[1].format = depth_fmt;
    atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT;

    VkAttachmentReference color_ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT };
    VkAttachmentReference depth_ref = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };

    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &color_ref;
    sub.pDepthStencilAttachment = &depth_ref;

    VkSubpassDependency dep = {0};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    dep.srcAccessMask = 0;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 2;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;

    if (g_vk.vkCreateRenderPass(dev, &rpci, NULL, out_rp) != VK_SUCCESS) {
        vl_set_err("vkCreateRenderPass failed");
        return VL_VK_ERR_INTERNAL;
    }
    return VL_VK_OK;
}

static void vl_destroy_offscreen(VLContext* c) {
    if (c->offscreen_fb) { g_vk.vkDestroyFramebuffer(c->device, c->offscreen_fb, NULL); c->offscreen_fb = VK_NULL_HANDLE; }
    if (c->color_view)   { g_vk.vkDestroyImageView(c->device, c->color_view, NULL); c->color_view = VK_NULL_HANDLE; }
    if (c->color_img)    { g_vk.vkDestroyImage(c->device, c->color_img, NULL); c->color_img = VK_NULL_HANDLE; }
    if (c->color_mem)    { g_vk.vkFreeMemory(c->device, c->color_mem, NULL); c->color_mem = VK_NULL_HANDLE; }
    if (c->depth_view)   { g_vk.vkDestroyImageView(c->device, c->depth_view, NULL); c->depth_view = VK_NULL_HANDLE; }
    if (c->depth_img)    { g_vk.vkDestroyImage(c->device, c->depth_img, NULL); c->depth_img = VK_NULL_HANDLE; }
    if (c->depth_mem)    { g_vk.vkFreeMemory(c->device, c->depth_mem, NULL); c->depth_mem = VK_NULL_HANDLE; }
}

static int vl_create_offscreen(VLContext* c, uint32_t w, uint32_t h) {
    vl_destroy_offscreen(c);
    int rc = vl_create_image_2d(c, w, h, VK_FORMAT_R8G8B8A8_UNORM,
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT,
                                &c->color_img, &c->color_mem, &c->color_view);
    if (rc != VL_VK_OK) return rc;

    rc = vl_create_image_2d(c, w, h, c->depth_format,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            VK_IMAGE_ASPECT_DEPTH_BIT,
                            &c->depth_img, &c->depth_mem, &c->depth_view);
    if (rc != VL_VK_OK) { vl_destroy_offscreen(c); return rc; }

    VkImageView views[2] = { c->color_view, c->depth_view };
    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = c->offscreen_rp;
    fbci.attachmentCount = 2;
    fbci.pAttachments = views;
    fbci.width = w;
    fbci.height = h;
    fbci.layers = 1;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->offscreen_fb) != VK_SUCCESS) {
        vl_destroy_offscreen(c);
        vl_set_err("vkCreateFramebuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkDeviceSize rb_bytes = (VkDeviceSize)w * (VkDeviceSize)h * 4ULL;
    rc = vl_ensure_buffer(c, &c->readback_buf, rb_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if (rc != VL_VK_OK) { vl_destroy_offscreen(c); return rc; }

    c->width = w;
    c->height = h;
    return VL_VK_OK;
}

/* =========================================================================
 * SPIR-V validation & pipeline building
 * ========================================================================= */

static int vl_validate_spv(const uint8_t* ptr, uint32_t len) {
    if (!ptr || len < 20u || (len & 3u) != 0u) return 0;
    uint32_t magic = 0;
    memcpy(&magic, ptr, 4);
    return magic == VL_SPIRV_MAGIC;
}

static int vl_create_shader_mod(VkDevice dev, const uint8_t* ptr, uint32_t len, VkShaderModule* out_mod) {
    if (!vl_validate_spv(ptr, len)) {
        vl_set_err("invalid SPIR-V header/size (expected magic 0x07230203, >=20B, 4B aligned)");
        return VL_VK_ERR_SPIRV_INVALID;
    }
    /* Copy into aligned uint32_t buffer so unaligned caller slices are safe */
    uint32_t* aligned = (uint32_t*)malloc(len);
    if (!aligned) {
        vl_set_err("OOM copying SPIR-V module");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    memcpy(aligned, ptr, len);
    VkShaderModuleCreateInfo smci = {0};
    smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smci.codeSize = len;
    smci.pCode = aligned;
    VkResult r = g_vk.vkCreateShaderModule(dev, &smci, NULL, out_mod);
    free(aligned);
    if (r != VK_SUCCESS) {
        vl_set_err("vkCreateShaderModule failed");
        return VL_VK_ERR_SPIRV_INVALID;
    }
    return VL_VK_OK;
}

static int vl_build_gfx_pipelines(VLContext* c, VkRenderPass rp,
                                  VkPipeline* out_p3d, VkPipeline* out_p2d) {
    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = c->v3d_mod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = c->f3d_mod;
    stages[1].pName = "main";

    /* GpuVertex3d (48B): pos@0, normal@12, uv@24, color@32 */
    VkVertexInputBindingDescription b3d = { 0, VL_VERTEX3D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription a3d[4] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT,   12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT,      24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
    };
    VkPipelineVertexInputStateCreateInfo vi3d = {0};
    vi3d.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi3d.vertexBindingDescriptionCount = 1;
    vi3d.pVertexBindingDescriptions = &b3d;
    vi3d.vertexAttributeDescriptionCount = 4;
    vi3d.pVertexAttributeDescriptions = a3d;

    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1;
    vp.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rs = {0};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds3d = {0};
    ds3d.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds3d.depthTestEnable = VK_TRUE;
    ds3d.depthWriteEnable = VK_TRUE;
    ds3d.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

    VkPipelineColorBlendAttachmentState cba3d = {0};
    cba3d.blendEnable = VK_FALSE;
    cba3d.colorWriteMask = VK_COLOR_COMPONENT_RGBA;

    VkPipelineColorBlendStateCreateInfo cb3d = {0};
    cb3d.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb3d.attachmentCount = 1;
    cb3d.pAttachments = &cba3d;

    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2;
    dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2;
    gpci.pStages = stages;
    gpci.pVertexInputState = &vi3d;
    gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp;
    gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms;
    gpci.pDepthStencilState = &ds3d;
    gpci.pColorBlendState = &cb3d;
    gpci.pDynamicState = &dyn;
    gpci.layout = c->gfx3d_layout;
    gpci.renderPass = rp;

    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_p3d) != VK_SUCCESS) {
        vl_set_err("vkCreateGraphicsPipelines (3D) failed");
        return VL_VK_ERR_PIPELINE;
    }

    /* 2D overlay pipeline: GpuVertex2d (32B): pos@0, uv@8, color@16, alpha-blended */
    stages[0].module = c->v2d_mod;
    stages[1].module = c->f2d_mod;

    VkVertexInputBindingDescription b2d = { 0, VL_VERTEX2D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription a2d[3] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT,       0 },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT,       8 },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT,16 },
    };
    VkPipelineVertexInputStateCreateInfo vi2d = {0};
    vi2d.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi2d.vertexBindingDescriptionCount = 1;
    vi2d.pVertexBindingDescriptions = &b2d;
    vi2d.vertexAttributeDescriptionCount = 3;
    vi2d.pVertexAttributeDescriptions = a2d;

    VkPipelineDepthStencilStateCreateInfo ds2d = {0};
    ds2d.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds2d.depthTestEnable = VK_FALSE;
    ds2d.depthWriteEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState cba2d = {0};
    cba2d.blendEnable = VK_TRUE;
    cba2d.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    cba2d.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba2d.colorBlendOp = VK_BLEND_OP_ADD;
    cba2d.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cba2d.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba2d.alphaBlendOp = VK_BLEND_OP_ADD;
    cba2d.colorWriteMask = VK_COLOR_COMPONENT_RGBA;

    VkPipelineColorBlendStateCreateInfo cb2d = {0};
    cb2d.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb2d.attachmentCount = 1;
    cb2d.pAttachments = &cba2d;

    gpci.pVertexInputState = &vi2d;
    gpci.pDepthStencilState = &ds2d;
    gpci.pColorBlendState = &cb2d;
    gpci.layout = c->gfx2d_layout;

    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, out_p2d) != VK_SUCCESS) {
        g_vk.vkDestroyPipeline(c->device, *out_p3d, NULL);
        *out_p3d = VK_NULL_HANDLE;
        vl_set_err("vkCreateGraphicsPipelines (2D) failed");
        return VL_VK_ERR_PIPELINE;
    }
    return VL_VK_OK;
}

static void vl_update_ubo_descriptor(VLContext* c, VkDeviceSize range) {
    if (c->bound_ubo_buf == c->ubo_buf.buf && c->bound_ubo_size == range) return;
    VkDescriptorBufferInfo dbi = { c->ubo_buf.buf, 0, range };
    VkWriteDescriptorSet w = {0};
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.dstSet = c->gfx_ds;
    w.dstBinding = 0;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    w.pBufferInfo = &dbi;
    g_vk.vkUpdateDescriptorSets(c->device, 1, &w, 0, NULL);
    c->bound_ubo_buf = c->ubo_buf.buf;
    c->bound_ubo_size = range;
}

static void vl_update_compute_descriptor(VLContext* c, VkDeviceSize range) {
    if (c->bound_comp_buf == c->compute_buf.buf && c->bound_comp_size == range) return;
    VkDescriptorBufferInfo dbi = { c->compute_buf.buf, 0, range };
    VkWriteDescriptorSet w = {0};
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.dstSet = c->comp_ds;
    w.dstBinding = 0;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    w.pBufferInfo = &dbi;
    g_vk.vkUpdateDescriptorSets(c->device, 1, &w, 0, NULL);
    c->bound_comp_buf = c->compute_buf.buf;
    c->bound_comp_size = range;
}

static int vl_record_draw_pass(VLContext* c, VkCommandBuffer cmd,
                               VkRenderPass rp, VkFramebuffer fb,
                               uint32_t w, uint32_t h,
                               VkPipeline p3d, VkPipeline p2d,
                               const float clear_rgba[4],
                               const uint8_t* uniforms, uint32_t uniforms_len,
                               const uint8_t* v3d, uint32_t v3d_bytes,
                               const uint32_t* i3d, uint32_t i3d_count,
                               const VLDrawRange* d3d, uint32_t d3d_count,
                               const uint8_t* v2d, uint32_t v2d_bytes,
                               const uint32_t* i2d, uint32_t i2d_count,
                               const VLDrawRange* d2d, uint32_t d2d_count,
                               VLRenderStats* out_stats) {
    VLRenderStats stats = {0};
    VkDeviceSize zero = 0;

    int do_3d = (v3d && v3d_bytes >= VL_VERTEX3D_STRIDE && (i3d_count == 0 || i3d));
    int do_2d = (v2d && v2d_bytes >= VL_VERTEX2D_STRIDE && (i2d_count == 0 || i2d));

    if (do_3d) {
        if (uniforms && uniforms_len > 0) {
            int rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
            if (rc != VL_VK_OK) return rc;
            memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
            vl_update_ubo_descriptor(c, uniforms_len);
        }
        int rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
        if (i3d_count > 0) {
            VkDeviceSize ib = (VkDeviceSize)i3d_count * 4ULL;
            rc = vl_ensure_buffer(c, &c->i3d_buf, ib, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
            if (rc != VL_VK_OK) return rc;
            memcpy(c->i3d_buf.mapped, i3d, ib);
        }
    }

    if (do_2d) {
        int rc = vl_ensure_buffer(c, &c->v2d_buf, v2d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->v2d_buf.mapped, v2d, v2d_bytes);
        if (i2d_count > 0) {
            VkDeviceSize ib = (VkDeviceSize)i2d_count * 4ULL;
            rc = vl_ensure_buffer(c, &c->i2d_buf, ib, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
            if (rc != VL_VK_OK) return rc;
            memcpy(c->i2d_buf.mapped, i2d, ib);
        }
    }

    VkClearValue clears[2];
    memset(clears, 0, sizeof(clears));
    if (clear_rgba) {
        clears[0].color.float32[0] = clear_rgba[0];
        clears[0].color.float32[1] = clear_rgba[1];
        clears[0].color.float32[2] = clear_rgba[2];
        clears[0].color.float32[3] = clear_rgba[3];
    } else {
        clears[0].color.float32[3] = 1.0f;
    }
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0;

    VkRenderPassBeginInfo rpbi = {0};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = rp;
    rpbi.framebuffer = fb;
    rpbi.renderArea.extent.width = w;
    rpbi.renderArea.extent.height = h;
    rpbi.clearValueCount = 2;
    rpbi.pClearValues = clears;

    g_vk.vkCmdBeginRenderPass(cmd, &rpbi, 0);

    VkViewport vp = { 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
    VkRect2D sc = { {0, 0}, {w, h} };
    g_vk.vkCmdSetViewport(cmd, 0, 1, &vp);
    g_vk.vkCmdSetScissor(cmd, 0, 1, &sc);

    if (do_3d && p3d) {
        uint32_t vcount = v3d_bytes / VL_VERTEX3D_STRIDE;
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p3d);
        if (uniforms && uniforms_len > 0) {
            g_vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, c->gfx3d_layout,
                                         0, 1, &c->gfx_ds, 0, NULL);
        }
        g_vk.vkCmdBindVertexBuffers(cmd, 0, 1, &c->v3d_buf.buf, &zero);
        if (i3d_count > 0) {
            g_vk.vkCmdBindIndexBuffer(cmd, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
            if (d3d && d3d_count > 0) {
                for (uint32_t i = 0; i < d3d_count; i++) {
                    VLDrawRange d = d3d[i];
                    if (d.index_count == 0) continue;
                    if ((uint64_t)d.first_index + (uint64_t)d.index_count > (uint64_t)i3d_count) continue;
                    if (d.vertex_offset < 0 || (uint32_t)d.vertex_offset >= vcount) continue;
                    g_vk.vkCmdDrawIndexed(cmd, d.index_count, 1, d.first_index, d.vertex_offset, 0);
                    stats.triangles += d.index_count / 3u;
                    stats.draw_calls += 1u;
                }
            } else {
                g_vk.vkCmdDrawIndexed(cmd, i3d_count, 1, 0, 0, 0);
                stats.triangles += i3d_count / 3u;
                stats.draw_calls += 1u;
            }
        } else {
            g_vk.vkCmdDraw(cmd, vcount, 1, 0, 0);
            stats.triangles += vcount / 3u;
            stats.draw_calls += 1u;
        }
        stats.vertices_3d = vcount;
    }

    if (do_2d && p2d) {
        uint32_t vcount = v2d_bytes / VL_VERTEX2D_STRIDE;
        g_vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p2d);
        g_vk.vkCmdBindVertexBuffers(cmd, 0, 1, &c->v2d_buf.buf, &zero);
        if (i2d_count > 0) {
            g_vk.vkCmdBindIndexBuffer(cmd, c->i2d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
            if (d2d && d2d_count > 0) {
                for (uint32_t i = 0; i < d2d_count; i++) {
                    VLDrawRange d = d2d[i];
                    if (d.index_count == 0) continue;
                    if ((uint64_t)d.first_index + (uint64_t)d.index_count > (uint64_t)i2d_count) continue;
                    if (d.vertex_offset < 0 || (uint32_t)d.vertex_offset >= vcount) continue;
                    g_vk.vkCmdDrawIndexed(cmd, d.index_count, 1, d.first_index, d.vertex_offset, 0);
                    stats.triangles += d.index_count / 3u;
                    stats.draw_calls += 1u;
                }
            } else {
                g_vk.vkCmdDrawIndexed(cmd, i2d_count, 1, 0, 0, 0);
                stats.triangles += i2d_count / 3u;
                stats.draw_calls += 1u;
            }
        } else {
            g_vk.vkCmdDraw(cmd, vcount, 1, 0, 0);
            stats.triangles += vcount / 3u;
            stats.draw_calls += 1u;
        }
        stats.vertices_2d = vcount;
    }

    g_vk.vkCmdEndRenderPass(cmd);
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

/* =========================================================================
 * Wayland minimal xdg-shell protocol tables & listeners
 * ========================================================================= */

static const struct wl_interface wl_if_xdg_surface;
static const struct wl_interface wl_if_xdg_toplevel;

static const struct wl_interface* wl_types_null[4] = { NULL, NULL, NULL, NULL };
static const struct wl_interface* wl_types_get_xdg_surface[2] = { &wl_if_xdg_surface, NULL };
static const struct wl_interface* wl_types_get_toplevel[1] = { &wl_if_xdg_toplevel };

static const struct wl_message xdg_wm_base_reqs[] = {
    { "destroy", "", wl_types_null },
    { "create_positioner", "n", wl_types_null },
    { "get_xdg_surface", "no", wl_types_get_xdg_surface },
    { "pong", "u", wl_types_null },
};
static const struct wl_message xdg_wm_base_evts[] = {
    { "ping", "u", wl_types_null },
};
static const struct wl_interface wl_if_xdg_wm_base = {
    "xdg_wm_base", 2, 4, xdg_wm_base_reqs, 1, xdg_wm_base_evts
};

static const struct wl_message xdg_surface_reqs[] = {
    { "destroy", "", wl_types_null },
    { "get_toplevel", "n", wl_types_get_toplevel },
    { "get_popup", "n?oo", wl_types_null },
    { "set_window_geometry", "iiii", wl_types_null },
    { "ack_configure", "u", wl_types_null },
};
static const struct wl_message xdg_surface_evts[] = {
    { "configure", "u", wl_types_null },
};
static const struct wl_interface wl_if_xdg_surface = {
    "xdg_surface", 2, 5, xdg_surface_reqs, 1, xdg_surface_evts
};

static const struct wl_message xdg_toplevel_reqs[] = {
    { "destroy", "", wl_types_null },
    { "set_parent", "?o", wl_types_null },
    { "set_title", "s", wl_types_null },
    { "set_app_id", "s", wl_types_null },
    { "show_window_menu", "ouii", wl_types_null },
    { "move", "ou", wl_types_null },
    { "resize", "ouu", wl_types_null },
    { "set_max_size", "ii", wl_types_null },
    { "set_min_size", "ii", wl_types_null },
    { "set_maximized", "", wl_types_null },
    { "unset_maximized", "", wl_types_null },
    { "set_fullscreen", "?o", wl_types_null },
    { "unset_fullscreen", "", wl_types_null },
    { "set_minimized", "", wl_types_null },
};
static const struct wl_message xdg_toplevel_evts[] = {
    { "configure", "iia", wl_types_null },
    { "close", "", wl_types_null },
};
static const struct wl_interface wl_if_xdg_toplevel = {
    "xdg_toplevel", 2, 14, xdg_toplevel_reqs, 2, xdg_toplevel_evts
};

/* zwp_relative_pointer_v1 + manager (version 1) */
static const struct wl_message zwp_rel_ptr_reqs[] = {
    { "destroy", "", wl_types_null },
};
static const struct wl_message zwp_rel_ptr_evts[] = {
    { "relative_motion", "uuffff", wl_types_null },
};
static const struct wl_interface wl_if_zwp_rel_ptr = {
    "zwp_relative_pointer_v1", 1, 1, zwp_rel_ptr_reqs, 1, zwp_rel_ptr_evts
};
static const struct wl_interface* wl_types_get_rel_ptr[2] = { &wl_if_zwp_rel_ptr, NULL };
static const struct wl_message zwp_rel_ptr_mgr_reqs[] = {
    { "destroy", "", wl_types_null },
    { "get_relative_pointer", "no", wl_types_get_rel_ptr },
};
static const struct wl_interface wl_if_zwp_rel_ptr_mgr = {
    "zwp_relative_pointer_manager_v1", 1, 2, zwp_rel_ptr_mgr_reqs, 0, NULL
};

/* zwp_pointer_constraints_v1 + locked/confined pointer (version 1) */
static const struct wl_message zwp_locked_ptr_reqs[] = {
    { "destroy", "", wl_types_null },
    { "set_cursor_position_hint", "ff", wl_types_null },
    { "set_region", "?o", wl_types_null },
};
static const struct wl_message zwp_locked_ptr_evts[] = {
    { "locked", "", wl_types_null },
    { "unlocked", "", wl_types_null },
};
static const struct wl_interface wl_if_zwp_locked_ptr = {
    "zwp_locked_pointer_v1", 1, 3, zwp_locked_ptr_reqs, 2, zwp_locked_ptr_evts
};
static const struct wl_message zwp_confined_ptr_reqs[] = {
    { "destroy", "", wl_types_null },
    { "set_region", "?o", wl_types_null },
};
static const struct wl_message zwp_confined_ptr_evts[] = {
    { "confined", "", wl_types_null },
    { "unconfined", "", wl_types_null },
};
static const struct wl_interface wl_if_zwp_confined_ptr = {
    "zwp_confined_pointer_v1", 1, 2, zwp_confined_ptr_reqs, 2, zwp_confined_ptr_evts
};
static const struct wl_interface* wl_types_lock_ptr[5] = { &wl_if_zwp_locked_ptr, NULL, NULL, NULL, NULL };
static const struct wl_interface* wl_types_confine_ptr[5] = { &wl_if_zwp_confined_ptr, NULL, NULL, NULL, NULL };
static const struct wl_message zwp_ptr_constraints_reqs[] = {
    { "destroy", "", wl_types_null },
    { "lock_pointer", "noo?ou", wl_types_lock_ptr },
    { "confine_pointer", "noo?ou", wl_types_confine_ptr },
};
static const struct wl_interface wl_if_zwp_ptr_constraints = {
    "zwp_pointer_constraints_v1", 1, 3, zwp_ptr_constraints_reqs, 0, NULL
};

static void wl_on_rel_motion(void* data, struct wl_proxy* p,
                             uint32_t ut_hi, uint32_t ut_lo,
                             int32_t dx, int32_t dy,
                             int32_t dx_unaccel, int32_t dy_unaccel) {
    (void)p; (void)ut_hi; (void)ut_lo; (void)dx; (void)dy;
    VLWindow* w = (VLWindow*)data;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_MOUSE_MOTION;
    ev.x = (float)dx_unaccel / 256.0f;
    ev.y = (float)dy_unaccel / 256.0f;
    vl_push_event(w, &ev);
}
static const struct {
    void (*relative_motion)(void*, struct wl_proxy*, uint32_t, uint32_t, int32_t, int32_t, int32_t, int32_t);
} g_wl_rel_ptr_listener = { wl_on_rel_motion };

static void wl_on_ptr_enter(void* data, struct wl_proxy* p, uint32_t serial,
                            struct wl_proxy* surf, int32_t sx, int32_t sy) {
    (void)surf;
    VLWindow* w = (VLWindow*)data;
    w->wl_pointer_serial = serial;
    if (!w->cursor_visible) {
        g_wl.wl_proxy_marshal(p, 0, serial, NULL, 0, 0); /* set_cursor(NULL) hides cursor */
    }
    float fx = (float)sx / 256.0f;
    float fy = (float)sy / 256.0f;
    w->last_cursor_x = fx;
    w->last_cursor_y = fy;
    w->has_last_cursor = 1;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_CURSOR_ENTERED;
    vl_push_event(w, &ev);
    ev.kind = VL_EVT_CURSOR_MOVED;
    ev.x = fx;
    ev.y = fy;
    vl_push_event(w, &ev);
}
static void wl_on_ptr_leave(void* data, struct wl_proxy* p, uint32_t serial, struct wl_proxy* surf) {
    (void)p; (void)serial; (void)surf;
    VLWindow* w = (VLWindow*)data;
    w->has_last_cursor = 0;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_CURSOR_LEFT;
    vl_push_event(w, &ev);
}
static void wl_on_ptr_motion(void* data, struct wl_proxy* p, uint32_t time_ms, int32_t sx, int32_t sy) {
    (void)p; (void)time_ms;
    VLWindow* w = (VLWindow*)data;
    float fx = (float)sx / 256.0f;
    float fy = (float)sy / 256.0f;
    if (!w->wl_rel_ptr && w->has_last_cursor) {
        float dx = fx - w->last_cursor_x;
        float dy = fy - w->last_cursor_y;
        if (dx != 0.0f || dy != 0.0f) {
            VLWindowEvent mev = {0};
            mev.kind = VL_EVT_MOUSE_MOTION;
            mev.x = dx;
            mev.y = dy;
            vl_push_event(w, &mev);
        }
    }
    w->last_cursor_x = fx;
    w->last_cursor_y = fy;
    w->has_last_cursor = 1;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_CURSOR_MOVED;
    ev.x = fx;
    ev.y = fy;
    vl_push_event(w, &ev);
}
static void wl_on_ptr_button(void* data, struct wl_proxy* p, uint32_t serial,
                             uint32_t time_ms, uint32_t button, uint32_t state) {
    (void)p; (void)serial; (void)time_ms;
    VLWindow* w = (VLWindow*)data;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_MOUSE_BUTTON;
    ev.code = button;
    ev.state = state ? 1u : 0u;
    vl_push_event(w, &ev);
}
static void wl_on_ptr_axis(void* data, struct wl_proxy* p, uint32_t time_ms, uint32_t axis, int32_t value) {
    (void)p; (void)time_ms;
    VLWindow* w = (VLWindow*)data;
    float v = -((float)value / 256.0f) / 10.0f;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_MOUSE_WHEEL;
    if (axis == 0u) ev.y = v; else ev.x = v;
    vl_push_event(w, &ev);
}
static void wl_on_ptr_frame(void* data, struct wl_proxy* p) { (void)data; (void)p; }
static void wl_on_ptr_axis_source(void* data, struct wl_proxy* p, uint32_t s) { (void)data; (void)p; (void)s; }
static void wl_on_ptr_axis_stop(void* data, struct wl_proxy* p, uint32_t t, uint32_t a) { (void)data; (void)p; (void)t; (void)a; }
static void wl_on_ptr_axis_discrete(void* data, struct wl_proxy* p, uint32_t a, int32_t d) { (void)data; (void)p; (void)a; (void)d; }
static const struct {
    void (*enter)(void*, struct wl_proxy*, uint32_t, struct wl_proxy*, int32_t, int32_t);
    void (*leave)(void*, struct wl_proxy*, uint32_t, struct wl_proxy*);
    void (*motion)(void*, struct wl_proxy*, uint32_t, int32_t, int32_t);
    void (*button)(void*, struct wl_proxy*, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*axis)(void*, struct wl_proxy*, uint32_t, uint32_t, int32_t);
    void (*frame)(void*, struct wl_proxy*);
    void (*axis_source)(void*, struct wl_proxy*, uint32_t);
    void (*axis_stop)(void*, struct wl_proxy*, uint32_t, uint32_t);
    void (*axis_discrete)(void*, struct wl_proxy*, uint32_t, int32_t);
} g_wl_pointer_listener = {
    wl_on_ptr_enter, wl_on_ptr_leave, wl_on_ptr_motion,
    wl_on_ptr_button, wl_on_ptr_axis, wl_on_ptr_frame,
    wl_on_ptr_axis_source, wl_on_ptr_axis_stop, wl_on_ptr_axis_discrete
};

static void wl_on_kb_keymap(void* data, struct wl_proxy* p, uint32_t fmt, int32_t fd, uint32_t sz) {
    (void)data; (void)p; (void)fmt; (void)sz;
    if (fd >= 0) close(fd);
}
static void wl_on_kb_enter(void* data, struct wl_proxy* p, uint32_t serial, struct wl_proxy* surf, void* keys) {
    (void)p; (void)serial; (void)surf; (void)keys;
    VLWindow* w = (VLWindow*)data;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_FOCUSED;
    ev.state = 1u;
    vl_push_event(w, &ev);
}
static void wl_on_kb_leave(void* data, struct wl_proxy* p, uint32_t serial, struct wl_proxy* surf) {
    (void)p; (void)serial; (void)surf;
    VLWindow* w = (VLWindow*)data;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_FOCUSED;
    ev.state = 0u;
    vl_push_event(w, &ev);
}
static void wl_on_kb_key(void* data, struct wl_proxy* p, uint32_t serial, uint32_t time_ms, uint32_t key, uint32_t state) {
    (void)p; (void)serial; (void)time_ms;
    VLWindow* w = (VLWindow*)data;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_KEY;
    ev.code = 0x80000000u | key; /* evdev scancode flag */
    ev.state = state ? 1u : 0u;
    ev.a = (int32_t)w->kb_mods;
    vl_push_event(w, &ev);
}
static void wl_on_kb_modifiers(void* data, struct wl_proxy* p, uint32_t serial,
                               uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    (void)p; (void)serial; (void)latched; (void)group;
    VLWindow* w = (VLWindow*)data;
    w->kb_mods = depressed | locked;
}
static void wl_on_kb_repeat(void* data, struct wl_proxy* p, int32_t rate, int32_t delay) {
    (void)data; (void)p; (void)rate; (void)delay;
}
static const struct {
    void (*keymap)(void*, struct wl_proxy*, uint32_t, int32_t, uint32_t);
    void (*enter)(void*, struct wl_proxy*, uint32_t, struct wl_proxy*, void*);
    void (*leave)(void*, struct wl_proxy*, uint32_t, struct wl_proxy*);
    void (*key)(void*, struct wl_proxy*, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*modifiers)(void*, struct wl_proxy*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    void (*repeat_info)(void*, struct wl_proxy*, int32_t, int32_t);
} g_wl_keyboard_listener = {
    wl_on_kb_keymap, wl_on_kb_enter, wl_on_kb_leave,
    wl_on_kb_key, wl_on_kb_modifiers, wl_on_kb_repeat
};

static void wl_bind_rel_pointer_if_ready(VLWindow* w) {
    if (!w->wl_rel_ptr && w->wl_rel_ptr_mgr && w->wl_pointer) {
        w->wl_rel_ptr = g_wl.wl_proxy_marshal_constructor(
            w->wl_rel_ptr_mgr, 1, &wl_if_zwp_rel_ptr, NULL, w->wl_pointer);
        if (w->wl_rel_ptr) {
            g_wl.wl_proxy_add_listener(w->wl_rel_ptr, (void(**)(void))&g_wl_rel_ptr_listener, w);
        }
    }
}

static void wl_on_seat_capabilities(void* data, struct wl_proxy* seat, uint32_t caps) {
    VLWindow* w = (VLWindow*)data;
    if ((caps & 1u) && !w->wl_pointer) {
        w->wl_pointer = g_wl.wl_proxy_marshal_constructor(seat, 0, g_wl.wl_pointer_interface, NULL);
        if (w->wl_pointer) {
            g_wl.wl_proxy_add_listener(w->wl_pointer, (void(**)(void))&g_wl_pointer_listener, w);
            wl_bind_rel_pointer_if_ready(w);
        }
    } else if (!(caps & 1u) && w->wl_pointer) {
        if (w->wl_rel_ptr) { g_wl.wl_proxy_marshal(w->wl_rel_ptr, 0); g_wl.wl_proxy_destroy(w->wl_rel_ptr); w->wl_rel_ptr = NULL; }
        g_wl.wl_proxy_marshal(w->wl_pointer, 1); /* release */
        g_wl.wl_proxy_destroy(w->wl_pointer);
        w->wl_pointer = NULL;
    }
    if ((caps & 2u) && !w->wl_keyboard) {
        w->wl_keyboard = g_wl.wl_proxy_marshal_constructor(seat, 1, g_wl.wl_keyboard_interface, NULL);
        if (w->wl_keyboard) {
            g_wl.wl_proxy_add_listener(w->wl_keyboard, (void(**)(void))&g_wl_keyboard_listener, w);
        }
    } else if (!(caps & 2u) && w->wl_keyboard) {
        g_wl.wl_proxy_marshal(w->wl_keyboard, 0); /* release */
        g_wl.wl_proxy_destroy(w->wl_keyboard);
        w->wl_keyboard = NULL;
    }
}
static void wl_on_seat_name(void* data, struct wl_proxy* seat, const char* name) {
    (void)data; (void)seat; (void)name;
}
static const struct {
    void (*capabilities)(void*, struct wl_proxy*, uint32_t);
    void (*name)(void*, struct wl_proxy*, const char*);
} g_wl_seat_listener = { wl_on_seat_capabilities, wl_on_seat_name };

static void wl_on_xdg_wm_base_ping(void* data, struct wl_proxy* proxy, uint32_t serial) {
    (void)data;
    g_wl.wl_proxy_marshal(proxy, 3, serial); /* pong */
}
static const struct { void (*ping)(void*, struct wl_proxy*, uint32_t); } g_wl_wm_base_listener = {
    wl_on_xdg_wm_base_ping
};

static void wl_on_xdg_surface_configure(void* data, struct wl_proxy* proxy, uint32_t serial) {
    VLWindow* w = (VLWindow*)data;
    g_wl.wl_proxy_marshal(proxy, 4, serial); /* ack_configure */
    w->wl_configured = 1;
    if (w->wl_pending_w > 0 && w->wl_pending_h > 0 &&
        ((uint32_t)w->wl_pending_w != w->width || (uint32_t)w->wl_pending_h != w->height)) {
        w->width = (uint32_t)w->wl_pending_w;
        w->height = (uint32_t)w->wl_pending_h;
        VLWindowEvent ev = {0};
        ev.kind = VL_EVT_RESIZED;
        ev.a = w->wl_pending_w;
        ev.b = w->wl_pending_h;
        vl_push_event(w, &ev);
    }
}
static const struct { void (*configure)(void*, struct wl_proxy*, uint32_t); } g_wl_xdg_surface_listener = {
    wl_on_xdg_surface_configure
};

static void wl_on_toplevel_configure(void* data, struct wl_proxy* proxy, int32_t width, int32_t height, void* states) {
    (void)proxy; (void)states;
    VLWindow* w = (VLWindow*)data;
    if (width > 0 && height > 0) {
        w->wl_pending_w = width;
        w->wl_pending_h = height;
    }
}
static void wl_on_toplevel_close(void* data, struct wl_proxy* proxy) {
    (void)proxy;
    VLWindow* w = (VLWindow*)data;
    w->closed = 1;
    VLWindowEvent ev = {0};
    ev.kind = VL_EVT_CLOSE_REQUESTED;
    vl_push_event(w, &ev);
}
static const struct {
    void (*configure)(void*, struct wl_proxy*, int32_t, int32_t, void*);
    void (*close)(void*, struct wl_proxy*);
} g_wl_toplevel_listener = {
    wl_on_toplevel_configure,
    wl_on_toplevel_close
};

static void wl_on_registry_global(void* data, struct wl_proxy* reg, uint32_t name, const char* iface, uint32_t ver) {
    VLWindow* w = (VLWindow*)data;
    if (strcmp(iface, "wl_compositor") == 0 && !w->wl_compositor) {
        uint32_t v = ver < 4u ? ver : 4u;
        w->wl_compositor = g_wl.wl_proxy_marshal_constructor_versioned(reg, 0, g_wl.wl_compositor_interface, v, name, "wl_compositor", v, NULL);
    } else if (strcmp(iface, "xdg_wm_base") == 0 && !w->xdg_wm_base) {
        uint32_t v = ver < 2u ? ver : 2u;
        w->xdg_wm_base = g_wl.wl_proxy_marshal_constructor_versioned(reg, 0, &wl_if_xdg_wm_base, v, name, "xdg_wm_base", v, NULL);
    } else if (strcmp(iface, "wl_seat") == 0 && !w->wl_seat) {
        uint32_t v = ver < 5u ? ver : 5u;
        w->wl_seat = g_wl.wl_proxy_marshal_constructor_versioned(reg, 0, g_wl.wl_seat_interface, v, name, "wl_seat", v, NULL);
        if (w->wl_seat) {
            g_wl.wl_proxy_add_listener(w->wl_seat, (void(**)(void))&g_wl_seat_listener, w);
        }
    } else if (strcmp(iface, "zwp_relative_pointer_manager_v1") == 0 && !w->wl_rel_ptr_mgr) {
        w->wl_rel_ptr_mgr = g_wl.wl_proxy_marshal_constructor_versioned(reg, 0, &wl_if_zwp_rel_ptr_mgr, 1u, name, "zwp_relative_pointer_manager_v1", 1u, NULL);
        wl_bind_rel_pointer_if_ready(w);
    } else if (strcmp(iface, "zwp_pointer_constraints_v1") == 0 && !w->wl_ptr_constraints) {
        w->wl_ptr_constraints = g_wl.wl_proxy_marshal_constructor_versioned(reg, 0, &wl_if_zwp_ptr_constraints, 1u, name, "zwp_pointer_constraints_v1", 1u, NULL);
    }
}
static void wl_on_registry_remove(void* data, struct wl_proxy* reg, uint32_t name) {
    (void)data; (void)reg; (void)name;
}
static const struct {
    void (*global)(void*, struct wl_proxy*, uint32_t, const char*, uint32_t);
    void (*global_remove)(void*, struct wl_proxy*, uint32_t);
} g_wl_registry_listener = {
    wl_on_registry_global,
    wl_on_registry_remove
};

/* =========================================================================
 * Swapchain management
 * ========================================================================= */

static void vl_destroy_swapchain_resources(VLContext* c, VLWindow* w) {
    if (w->pipe3d_sc) { g_vk.vkDestroyPipeline(c->device, w->pipe3d_sc, NULL); w->pipe3d_sc = VK_NULL_HANDLE; }
    if (w->pipe2d_sc) { g_vk.vkDestroyPipeline(c->device, w->pipe2d_sc, NULL); w->pipe2d_sc = VK_NULL_HANDLE; }
    for (uint32_t i = 0; i < w->sc_img_count; i++) {
        if (w->sc_fbs[i])   { g_vk.vkDestroyFramebuffer(c->device, w->sc_fbs[i], NULL); w->sc_fbs[i] = VK_NULL_HANDLE; }
        if (w->sc_views[i]) { g_vk.vkDestroyImageView(c->device, w->sc_views[i], NULL); w->sc_views[i] = VK_NULL_HANDLE; }
    }
    w->sc_img_count = 0;
    if (w->sc_depth_view) { g_vk.vkDestroyImageView(c->device, w->sc_depth_view, NULL); w->sc_depth_view = VK_NULL_HANDLE; }
    if (w->sc_depth_img)  { g_vk.vkDestroyImage(c->device, w->sc_depth_img, NULL); w->sc_depth_img = VK_NULL_HANDLE; }
    if (w->sc_depth_mem)  { g_vk.vkFreeMemory(c->device, w->sc_depth_mem, NULL); w->sc_depth_mem = VK_NULL_HANDLE; }
    if (w->sc_rp)         { g_vk.vkDestroyRenderPass(c->device, w->sc_rp, NULL); w->sc_rp = VK_NULL_HANDLE; }
    if (w->swapchain)     { w->vkDestroySwapchainKHR(c->device, w->swapchain, NULL); w->swapchain = VK_NULL_HANDLE; }
}

static int vl_create_swapchain_resources(VLContext* c, VLWindow* w) {
    g_vk.vkDeviceWaitIdle(c->device);
    vl_destroy_swapchain_resources(c, w);

    VkSurfaceCapabilitiesKHR caps;
    memset(&caps, 0, sizeof(caps));
    if (w->vkGetPhysicalDeviceSurfaceCapabilitiesKHR(c->phys, w->surface, &caps) != VK_SUCCESS) {
        vl_set_err("vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    uint32_t fmt_count = 0;
    if (w->vkGetPhysicalDeviceSurfaceFormatsKHR(c->phys, w->surface, &fmt_count, NULL) != VK_SUCCESS || fmt_count == 0) {
        vl_set_err("no surface formats available");
        return VL_VK_ERR_SWAPCHAIN;
    }
    if (fmt_count > 64) fmt_count = 64;
    VkSurfaceFormatKHR fmts[64];
    if (w->vkGetPhysicalDeviceSurfaceFormatsKHR(c->phys, w->surface, &fmt_count, fmts) != VK_SUCCESS || fmt_count == 0) {
        vl_set_err("vkGetPhysicalDeviceSurfaceFormatsKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    VkSurfaceFormatKHR chosen = fmts[0];
    for (uint32_t i = 0; i < fmt_count; i++) {
        if ((fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM || fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) &&
            fmts[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosen = fmts[i];
            break;
        }
    }

    uint32_t pm_count = 0;
    uint32_t present_mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!w->vsync && w->vkGetPhysicalDeviceSurfacePresentModesKHR(c->phys, w->surface, &pm_count, NULL) == VK_SUCCESS && pm_count > 0) {
        if (pm_count > 16) pm_count = 16;
        uint32_t pms[16];
        if (w->vkGetPhysicalDeviceSurfacePresentModesKHR(c->phys, w->surface, &pm_count, pms) == VK_SUCCESS) {
        if (w->prefer_immediate) {
            for (uint32_t i = 0; i < pm_count; i++) {
                if (pms[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) { present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR; break; }
                if (pms[i] == VK_PRESENT_MODE_MAILBOX_KHR) present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
            }
        } else {
            for (uint32_t i = 0; i < pm_count; i++) {
                if (pms[i] == VK_PRESENT_MODE_MAILBOX_KHR) { present_mode = VK_PRESENT_MODE_MAILBOX_KHR; break; }
                if (pms[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
            }
        }
        }
    }

    uint32_t tw = caps.currentExtent.width != 0xFFFFFFFFu ? caps.currentExtent.width : w->width;
    uint32_t th = caps.currentExtent.height != 0xFFFFFFFFu ? caps.currentExtent.height : w->height;
    if (tw < caps.minImageExtent.width) tw = caps.minImageExtent.width;
    if (tw > caps.maxImageExtent.width) tw = caps.maxImageExtent.width;
    if (th < caps.minImageExtent.height) th = caps.minImageExtent.height;
    if (th > caps.maxImageExtent.height) th = caps.maxImageExtent.height;
    if (tw == 0 || th == 0) return VL_VK_ERR_OUT_OF_DATE;

    uint32_t img_count = caps.minImageCount + 1u;
    if (caps.maxImageCount > 0 && img_count > caps.maxImageCount) img_count = caps.maxImageCount;
    if (img_count > VL_MAX_SWAPCHAIN_IMAGES) img_count = VL_MAX_SWAPCHAIN_IMAGES;

    VkSwapchainCreateInfoKHR scci = {0};
    scci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    scci.surface = w->surface;
    scci.minImageCount = img_count;
    scci.imageFormat = chosen.format;
    scci.imageColorSpace = chosen.colorSpace;
    scci.imageExtent.width = tw;
    scci.imageExtent.height = th;
    scci.imageArrayLayers = 1;
    scci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) {
        scci.imageUsage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    scci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    scci.preTransform = caps.currentTransform;
    scci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    scci.presentMode = present_mode;
    scci.clipped = VK_TRUE;

    if (w->vkCreateSwapchainKHR(c->device, &scci, NULL, &w->swapchain) != VK_SUCCESS) {
        vl_set_err("vkCreateSwapchainKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    w->sc_format = chosen.format;
    w->sc_colorspace = chosen.colorSpace;
    w->sc_w = tw;
    w->sc_h = th;
    w->width = tw;
    w->height = th;

    uint32_t actual = VL_MAX_SWAPCHAIN_IMAGES;
    if (w->vkGetSwapchainImagesKHR(c->device, w->swapchain, &actual, w->sc_imgs) != VK_SUCCESS || actual == 0) {
        vl_destroy_swapchain_resources(c, w);
        vl_set_err("vkGetSwapchainImagesKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }
    if (actual > VL_MAX_SWAPCHAIN_IMAGES) actual = VL_MAX_SWAPCHAIN_IMAGES;
    w->sc_img_count = actual;

    int rc = vl_create_render_pass(c->device, w->sc_format, c->depth_format,
                                   VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, &w->sc_rp);
    if (rc != VL_VK_OK) { vl_destroy_swapchain_resources(c, w); return rc; }

    rc = vl_create_image_2d(c, tw, th, c->depth_format,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            VK_IMAGE_ASPECT_DEPTH_BIT,
                            &w->sc_depth_img, &w->sc_depth_mem, &w->sc_depth_view);
    if (rc != VL_VK_OK) { vl_destroy_swapchain_resources(c, w); return rc; }

    for (uint32_t i = 0; i < w->sc_img_count; i++) {
        VkImageViewCreateInfo ivci = {0};
        ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivci.image = w->sc_imgs[i];
        ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivci.format = w->sc_format;
        ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivci.subresourceRange.levelCount = 1;
        ivci.subresourceRange.layerCount = 1;
        if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &w->sc_views[i]) != VK_SUCCESS) {
            vl_destroy_swapchain_resources(c, w);
            vl_set_err("swapchain vkCreateImageView failed");
            return VL_VK_ERR_SWAPCHAIN;
        }
        VkImageView views[2] = { w->sc_views[i], w->sc_depth_view };
        VkFramebufferCreateInfo fbci = {0};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = w->sc_rp;
        fbci.attachmentCount = 2;
        fbci.pAttachments = views;
        fbci.width = tw;
        fbci.height = th;
        fbci.layers = 1;
        if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &w->sc_fbs[i]) != VK_SUCCESS) {
            vl_destroy_swapchain_resources(c, w);
            vl_set_err("swapchain vkCreateFramebuffer failed");
            return VL_VK_ERR_SWAPCHAIN;
        }
    }

    if (c->has_gfx_shaders) {
        rc = vl_build_gfx_pipelines(c, w->sc_rp, &w->pipe3d_sc, &w->pipe2d_sc);
        if (rc != VL_VK_OK) { vl_destroy_swapchain_resources(c, w); return rc; }
    }
    return VL_VK_OK;
}

/* =========================================================================
 * Public C API implementation
 * ========================================================================= */

const char* vl_vk_last_error(void) {
    return g_last_error;
}

uint32_t vl_vk_copy_last_error(uint8_t* out_buf, uint32_t out_len) {
    if (!out_buf || out_len == 0) return 0;
    size_t n = strlen(g_last_error);
    if (n > (size_t)out_len) n = (size_t)out_len;
    memcpy(out_buf, g_last_error, n);
    return (uint32_t)n;
}

uint32_t vl_vk_copy_device_name(uint64_t handle, uint8_t* out_buf, uint32_t out_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c || !out_buf || out_len == 0) return 0;
    size_t n = strlen(c->info.name);
    if (n > (size_t)out_len) n = (size_t)out_len;
    memcpy(out_buf, c->info.name, n);
    return (uint32_t)n;
}

int32_t vl_vk_get_device_info_flat(uint64_t handle, uint32_t* out_fields7, uint64_t* out_vram_mb) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!out_fields7 || !out_vram_mb) return VL_VK_ERR_INVALID_ARG;
    out_fields7[0] = c->info.vendor_id;
    out_fields7[1] = c->info.device_id;
    out_fields7[2] = c->info.device_type;
    out_fields7[3] = c->info.api_version;
    out_fields7[4] = c->info.driver_version;
    out_fields7[5] = c->info.is_discrete;
    out_fields7[6] = c->info.is_hardware;
    *out_vram_mb = c->info.vram_mb;
    return VL_VK_OK;
}

int32_t vl_vk_is_available(void) {
    if (vl_load_vulkan() != VL_VK_OK) return 0;
    VkInstance inst = NULL;
    int hs = 0, hx = 0, hw = 0;
    if (vl_create_instance(&inst, &hs, &hx, &hw) != VL_VK_OK) return 0;
    uint32_t count = 0;
    VkResult r = g_vk.vkEnumeratePhysicalDevices(inst, &count, NULL);
    g_vk.vkDestroyInstance(inst, NULL);
    return (r == VK_SUCCESS && count > 0) ? 1 : 0;
}

int32_t vl_vk_enumerate_devices(VLDeviceInfo* out_devs, int32_t max_devs) {
    if (max_devs < 0 || (max_devs > 0 && !out_devs)) {
        vl_set_err("invalid arguments to vl_vk_enumerate_devices");
        return VL_VK_ERR_INVALID_ARG;
    }
    int rc = vl_load_vulkan();
    if (rc != VL_VK_OK) return rc;

    VkInstance inst = NULL;
    int hs = 0, hx = 0, hw = 0;
    rc = vl_create_instance(&inst, &hs, &hx, &hw);
    if (rc != VL_VK_OK) return rc;

    uint32_t count = 0;
    if (g_vk.vkEnumeratePhysicalDevices(inst, &count, NULL) != VK_SUCCESS || count == 0) {
        g_vk.vkDestroyInstance(inst, NULL);
        return 0;
    }
    uint32_t cap = count > 32u ? 32u : count;
    VkPhysicalDevice pds[32];
    if (g_vk.vkEnumeratePhysicalDevices(inst, &cap, pds) != VK_SUCCESS) {
        g_vk.vkDestroyInstance(inst, NULL);
        vl_set_err("vkEnumeratePhysicalDevices failed");
        return VL_VK_ERR_UNAVAILABLE;
    }

    int32_t written = 0;
    for (uint32_t i = 0; i < cap && written < max_devs; i++) {
        vl_fill_dev_info(pds[i], &out_devs[written]);
        written++;
    }
    g_vk.vkDestroyInstance(inst, NULL);
    return max_devs == 0 ? (int32_t)cap : written;
}

static void vl_destroy_texture_slot(VLContext* c, VLTexture* t) {
    VkDescriptorSet saved_ds = t->sprite_ds;
    if (t->sampler) { g_vk.vkDestroySampler(c->device, t->sampler, NULL); t->sampler = VK_NULL_HANDLE; }
    if (t->view)    { g_vk.vkDestroyImageView(c->device, t->view, NULL); t->view = VK_NULL_HANDLE; }
    if (t->img)     { g_vk.vkDestroyImage(c->device, t->img, NULL); t->img = VK_NULL_HANDLE; }
    if (t->mem)     { g_vk.vkFreeMemory(c->device, t->mem, NULL); t->mem = VK_NULL_HANDLE; }
    memset(t, 0, sizeof(*t));
    t->sprite_ds = saved_ds;
}

static void vl_destroy_shadow_target(VLContext* c) {
    if (c->shadow_fb)      { g_vk.vkDestroyFramebuffer(c->device, c->shadow_fb, NULL); c->shadow_fb = VK_NULL_HANDLE; }
    if (c->shadow_sampler) { g_vk.vkDestroySampler(c->device, c->shadow_sampler, NULL); c->shadow_sampler = VK_NULL_HANDLE; }
    if (c->shadow_view)    { g_vk.vkDestroyImageView(c->device, c->shadow_view, NULL); c->shadow_view = VK_NULL_HANDLE; }
    if (c->shadow_img)     { g_vk.vkDestroyImage(c->device, c->shadow_img, NULL); c->shadow_img = VK_NULL_HANDLE; }
    if (c->shadow_mem)     { g_vk.vkFreeMemory(c->device, c->shadow_mem, NULL); c->shadow_mem = VK_NULL_HANDLE; }
    if (c->shadow_rp)      { g_vk.vkDestroyRenderPass(c->device, c->shadow_rp, NULL); c->shadow_rp = VK_NULL_HANDLE; }
    c->shadow_size = 0;
}

static void vl_cleanup_ctx_slot(VLContext* c) {
    if (c->device) {
        g_vk.vkDeviceWaitIdle(c->device);
        /* Phase 2 cleanup */
        if (c->spr_pipe)       g_vk.vkDestroyPipeline(c->device, c->spr_pipe, NULL);
        if (c->spr_layout)     g_vk.vkDestroyPipelineLayout(c->device, c->spr_layout, NULL);
        if (c->spr_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, c->spr_dsl, NULL);
        if (c->pbr_p2_pipe)    g_vk.vkDestroyPipeline(c->device, c->pbr_p2_pipe, NULL);
        if (c->pbr_p2_layout)  g_vk.vkDestroyPipelineLayout(c->device, c->pbr_p2_layout, NULL);
        if (c->pbr_p2_dsl)     g_vk.vkDestroyDescriptorSetLayout(c->device, c->pbr_p2_dsl, NULL);
        if (c->sh_pipe)        g_vk.vkDestroyPipeline(c->device, c->sh_pipe, NULL);
        if (c->sh_layout)      g_vk.vkDestroyPipelineLayout(c->device, c->sh_layout, NULL);
        if (c->sh_dsl)         g_vk.vkDestroyDescriptorSetLayout(c->device, c->sh_dsl, NULL);
        if (c->sh_v_mod)       g_vk.vkDestroyShaderModule(c->device, c->sh_v_mod, NULL);
        if (c->pbr_p2_v_mod)   g_vk.vkDestroyShaderModule(c->device, c->pbr_p2_v_mod, NULL);
        if (c->pbr_p2_f_mod)   g_vk.vkDestroyShaderModule(c->device, c->pbr_p2_f_mod, NULL);
        if (c->spr_v_mod)      g_vk.vkDestroyShaderModule(c->device, c->spr_v_mod, NULL);
        if (c->spr_f_mod)      g_vk.vkDestroyShaderModule(c->device, c->spr_f_mod, NULL);
        vl_destroy_shadow_target(c);
        for (uint32_t i = 0; i <= VL_MAX_TEXTURES; i++) {
            if (c->textures[i].in_use) vl_destroy_texture_slot(c, &c->textures[i]);
        }
        if (c->staging_upload_mapped) g_vk.vkUnmapMemory(c->device, c->staging_upload_mem);
        if (c->staging_upload_buf)    g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL);
        if (c->staging_upload_mem)    g_vk.vkFreeMemory(c->device, c->staging_upload_mem, NULL);
        vl_destroy_buffer(c->device, &c->shadow_ubo_buf);
        /* Phase 3 & 4 + R2 + Mote + RT cleanup */
        vl_cleanup_rt_pathtracer_slot(c);
        vl_cleanup_rt_slot(c);
        vl_cleanup_mote_slot(c);
        vl_cleanup_bloodtide_slot(c);
        vl_cleanup_aether_slot(c);
        vl_cleanup_svg3d_slot(c);
        vl_cleanup_solaris_slot(c);
        vl_cleanup_custom_mat_slot(c);
        vl_cleanup_r2_slot(c);
        vl_cleanup_p34_slot(c);
        /* Wave 1 cleanup */
        if (c->comp_pipe)      g_vk.vkDestroyPipeline(c->device, c->comp_pipe, NULL);
        if (c->comp_layout)    g_vk.vkDestroyPipelineLayout(c->device, c->comp_layout, NULL);
        if (c->comp_dsl)       g_vk.vkDestroyDescriptorSetLayout(c->device, c->comp_dsl, NULL);
        if (c->comp_mod)       g_vk.vkDestroyShaderModule(c->device, c->comp_mod, NULL);
        if (c->pipe3d_offscreen) g_vk.vkDestroyPipeline(c->device, c->pipe3d_offscreen, NULL);
        if (c->pipe2d_offscreen) g_vk.vkDestroyPipeline(c->device, c->pipe2d_offscreen, NULL);
        if (c->gfx3d_layout)   g_vk.vkDestroyPipelineLayout(c->device, c->gfx3d_layout, NULL);
        if (c->gfx2d_layout)   g_vk.vkDestroyPipelineLayout(c->device, c->gfx2d_layout, NULL);
        if (c->gfx_dsl)        g_vk.vkDestroyDescriptorSetLayout(c->device, c->gfx_dsl, NULL);
        if (c->v3d_mod)        g_vk.vkDestroyShaderModule(c->device, c->v3d_mod, NULL);
        if (c->f3d_mod)        g_vk.vkDestroyShaderModule(c->device, c->f3d_mod, NULL);
        if (c->v2d_mod)        g_vk.vkDestroyShaderModule(c->device, c->v2d_mod, NULL);
        if (c->f2d_mod)        g_vk.vkDestroyShaderModule(c->device, c->f2d_mod, NULL);
        vl_destroy_offscreen(c);
        if (c->offscreen_rp)   g_vk.vkDestroyRenderPass(c->device, c->offscreen_rp, NULL);
        vl_destroy_buffer(c->device, &c->readback_buf);
        vl_destroy_buffer(c->device, &c->ubo_buf);
        vl_destroy_buffer(c->device, &c->v3d_buf);
        vl_destroy_buffer(c->device, &c->i3d_buf);
        vl_destroy_buffer(c->device, &c->v2d_buf);
        vl_destroy_buffer(c->device, &c->i2d_buf);
        vl_destroy_buffer(c->device, &c->compute_buf);
        if (c->desc_pool)      g_vk.vkDestroyDescriptorPool(c->device, c->desc_pool, NULL);
        if (c->fence)          g_vk.vkDestroyFence(c->device, c->fence, NULL);
        if (c->cmd_pool)       g_vk.vkDestroyCommandPool(c->device, c->cmd_pool, NULL);
        g_vk.vkDestroyDevice(c->device, NULL);
    }
    if (c->instance) {
        if (c->debug_messenger && c->vkDestroyDebugUtilsMessengerEXT) {
            c->vkDestroyDebugUtilsMessengerEXT(c->instance, c->debug_messenger, NULL);
        }
        g_vk.vkDestroyInstance(c->instance, NULL);
    }
    uint32_t next_gen = c->gen + 1u;
    if (next_gen == 0) next_gen = 1u;
    memset(c, 0, sizeof(*c));
    c->gen = next_gen;
}

int32_t vl_vk_create_context_ex(uint32_t pref_mode, uint32_t width, uint32_t height,
                               uint32_t enable_validation, uint64_t* out_handle) {
    if (!out_handle || width == 0 || height == 0 || width > VL_MAX_DIM || height > VL_MAX_DIM) {
        vl_set_err("invalid dimensions or null out_handle");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((uint64_t)width * (uint64_t)height * 4ULL > (uint64_t)INT32_MAX) {
        vl_set_err("offscreen framebuffer byte size exceeds INT32_MAX");
        return VL_VK_ERR_INVALID_ARG;
    }
    *out_handle = 0;

    int rc = vl_load_vulkan();
    if (rc != VL_VK_OK) return rc;

    int slot = -1;
    for (int i = 0; i < VL_MAX_CONTEXTS; i++) {
        if (!g_ctxs[i].in_use) { slot = i; break; }
    }
    if (slot < 0) {
        vl_set_err("context handle table full (max 16)");
        return VL_VK_ERR_CAPACITY;
    }

    VLContext* c = &g_ctxs[slot];
    uint32_t gen = c->gen ? c->gen : 1u;
    memset(c, 0, sizeof(*c));
    c->gen = gen;
    c->in_use = 1;

    const char* env_val = getenv("VL_VK_VALIDATION");
    int want_val = (enable_validation != 0) || (env_val && strcmp(env_val, "1") == 0);
    int enabled_val = 0;

    rc = vl_create_instance_ex(&c->instance, &c->has_surface_ext, &c->has_xlib_ext, &c->has_wayland_ext,
                               want_val, &enabled_val);
    if (rc != VL_VK_OK) { vl_cleanup_ctx_slot(c); return rc; }

    if (enabled_val) {
        PFN_vkCreateDebugUtilsMessengerEXT create_dbg =
            (PFN_vkCreateDebugUtilsMessengerEXT)g_vk.gipa(c->instance, "vkCreateDebugUtilsMessengerEXT");
        c->vkDestroyDebugUtilsMessengerEXT =
            (PFN_vkDestroyDebugUtilsMessengerEXT)g_vk.gipa(c->instance, "vkDestroyDebugUtilsMessengerEXT");
        if (create_dbg) {
            VkDebugUtilsMessengerCreateInfoEXT dci_m = {0};
            dci_m.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CI_EXT;
            dci_m.messageSeverity = 0x1000u; /* ERROR */
            dci_m.messageType = 0x07u;       /* GENERAL | VALIDATION | PERFORMANCE */
            dci_m.pfnUserCallback = vl_debug_callback;
            dci_m.pUserData = &c->validation_errors;
            create_dbg(c->instance, &dci_m, NULL, &c->debug_messenger);
            if (c->debug_messenger) {
                c->validation_active = 1;
            }
        }
    }

    uint32_t pd_count = 0;
    if (g_vk.vkEnumeratePhysicalDevices(c->instance, &pd_count, NULL) != VK_SUCCESS || pd_count == 0) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("no Vulkan physical devices found");
        return VL_VK_ERR_UNAVAILABLE;
    }
    if (pd_count > 32) pd_count = 32;
    VkPhysicalDevice pds[32];
    if (g_vk.vkEnumeratePhysicalDevices(c->instance, &pd_count, pds) != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkEnumeratePhysicalDevices failed");
        return VL_VK_ERR_UNAVAILABLE;
    }

    int best_idx = -1;
    int64_t best_score = -1;
    uint32_t best_qf = 0;
    VLDeviceInfo best_info;
    memset(&best_info, 0, sizeof(best_info));

    for (uint32_t i = 0; i < pd_count; i++) {
        uint32_t qf = 0;
        if (!vl_find_queue_family(pds[i], &qf)) continue;
        VLDeviceInfo info;
        vl_fill_dev_info(pds[i], &info);
        int64_t sc = vl_score_device(&info, pref_mode);
        if (sc > best_score) {
            best_score = sc;
            best_idx = (int)i;
            best_qf = qf;
            best_info = info;
        }
    }
    if (best_idx < 0) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("no Vulkan device with graphics queue found");
        return VL_VK_ERR_UNAVAILABLE;
    }

    c->phys = pds[best_idx];
    c->queue_family = best_qf;
    c->info = best_info;
    g_vk.vkGetPhysicalDeviceMemoryProperties(c->phys, &c->mem_props);
    {
        VL_VkPhysicalDeviceProperties props;
        memset(&props, 0, sizeof(props));
        g_vk.vkGetPhysicalDeviceProperties(c->phys, &props);
        const uint8_t* pb = (const uint8_t*)&props;
        uint32_t color_sc = 0, depth_sc = 0;
        uint64_t ubo_align = 256;
        /* Verified against vulkan_core.h LP64: minUniformBufferOffsetAlignment@616, color@672, depth@676 */
        memcpy(&ubo_align, pb + 616, sizeof(ubo_align));
        memcpy(&color_sc, pb + 672, sizeof(color_sc));
        memcpy(&depth_sc, pb + 676, sizeof(depth_sc));
        c->min_ubo_align = ubo_align > 0 ? ubo_align : 256;
        c->supports_msaa4 = ((color_sc & depth_sc) & VK_SAMPLE_COUNT_4_BIT) ? 1u : 0u;
    }
    c->depth_format = VK_FORMAT_D32_SFLOAT;

    const char* dev_exts[5];
    uint32_t dev_ext_count = 0;
    if (c->has_surface_ext) {
        dev_exts[dev_ext_count++] = "VK_KHR_swapchain";
    }

    /* Probe hardware Ray Tracing (VK_KHR_acceleration_structure + VK_KHR_ray_query) */
    typedef VkResult (*PFN_vlEnumDevExt)(VkPhysicalDevice, const char*, uint32_t*, VkExtensionProperties*);
    typedef void (*PFN_vlGetFeats2)(VkPhysicalDevice, void*);
    typedef struct { uint32_t sType; void* pNext; uint32_t bda, bda_cr, bda_md; } VL_BdaF;
    typedef struct { uint32_t sType; void* pNext; uint32_t as, as_cr, as_ind, as_host, as_uab; } VL_AsF;
    typedef struct { uint32_t sType; void* pNext; uint32_t rq; } VL_RqF;
    typedef struct { uint32_t sType; void* pNext; uint32_t feats[55]; } VL_F2;
    int rt_ok = 0;
    VL_BdaF bda_f = { 1000257000u, NULL, 0, 0, 0 };
    VL_AsF  as_f  = { 1000150013u, NULL, 0, 0, 0, 0, 0 };
    VL_RqF  rq_f  = { 1000348013u, NULL, 0 };
    PFN_vlEnumDevExt enum_dev_ext = (PFN_vlEnumDevExt)g_vk.gipa(c->instance, "vkEnumerateDeviceExtensionProperties");
    PFN_vlGetFeats2  get_feats2   = (PFN_vlGetFeats2)g_vk.gipa(c->instance, "vkGetPhysicalDeviceFeatures2");
    if (enum_dev_ext && get_feats2 && best_info.api_version >= ((1u << 22) | (2u << 12))) {
        uint32_t ec = 0;
        if (enum_dev_ext(c->phys, NULL, &ec, NULL) == VK_SUCCESS && ec > 0) {
            VkExtensionProperties* eps = (VkExtensionProperties*)calloc(ec, sizeof(VkExtensionProperties));
            if (eps && enum_dev_ext(c->phys, NULL, &ec, eps) == VK_SUCCESS) {
                int h_bda = 0, h_dho = 0, h_as = 0, h_rq = 0;
                for (uint32_t ei = 0; ei < ec; ei++) {
                    if (strcmp(eps[ei].extensionName, "VK_KHR_buffer_device_address") == 0) h_bda = 1;
                    else if (strcmp(eps[ei].extensionName, "VK_KHR_deferred_host_operations") == 0) h_dho = 1;
                    else if (strcmp(eps[ei].extensionName, "VK_KHR_acceleration_structure") == 0) h_as = 1;
                    else if (strcmp(eps[ei].extensionName, "VK_KHR_ray_query") == 0) h_rq = 1;
                }
                if (h_bda && h_dho && h_as && h_rq) {
                    VL_F2 f2;
                    memset(&f2, 0, sizeof(f2));
                    f2.sType = 1000059000u;
                    f2.pNext = &bda_f;
                    bda_f.pNext = &as_f;
                    as_f.pNext = &rq_f;
                    get_feats2(c->phys, &f2);
                    if (bda_f.bda && as_f.as && rq_f.rq) {
                        rt_ok = 1;
                        bda_f.bda_cr = 0; bda_f.bda_md = 0;
                        as_f.as_cr = 0; as_f.as_ind = 0; as_f.as_host = 0; as_f.as_uab = 0;
                        dev_exts[dev_ext_count++] = "VK_KHR_buffer_device_address";
                        dev_exts[dev_ext_count++] = "VK_KHR_deferred_host_operations";
                        dev_exts[dev_ext_count++] = "VK_KHR_acceleration_structure";
                        dev_exts[dev_ext_count++] = "VK_KHR_ray_query";
                    }
                }
            }
            free(eps);
        }
    }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {0};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = c->queue_family;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;

    uint32_t enabled_feats[55]; /* VkPhysicalDeviceFeatures = 220B (55 * u32) */
    uint32_t avail_feats[55];
    memset(enabled_feats, 0, sizeof(enabled_feats));
    memset(avail_feats, 0, sizeof(avail_feats));
    g_vk.vkGetPhysicalDeviceFeatures(c->phys, avail_feats);
    /* Verified against vulkan_core.h LP64: vertexPipelineStoresAndAtomics at offset 100 (index 25) */
    if (avail_feats[25]) {
        enabled_feats[25] = VK_TRUE;
    }

    VkDeviceCreateInfo dci = {0};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.pNext = rt_ok ? &bda_f : NULL;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = dev_ext_count;
    dci.ppEnabledExtensionNames = dev_ext_count > 0 ? dev_exts : NULL;
    dci.pEnabledFeatures = avail_feats[25] ? enabled_feats : NULL;

    VkResult r = g_vk.vkCreateDevice(c->phys, &dci, NULL, &c->device);
    if (r != VK_SUCCESS && rt_ok) {
        /* Fallback without hardware ray tracing */
        rt_ok = 0;
        dev_ext_count = c->has_surface_ext ? 1u : 0u;
        dci.pNext = NULL;
        dci.enabledExtensionCount = dev_ext_count;
        dci.ppEnabledExtensionNames = dev_ext_count > 0 ? dev_exts : NULL;
        r = g_vk.vkCreateDevice(c->phys, &dci, NULL, &c->device);
    }
    if (r != VK_SUCCESS && c->has_surface_ext) {
        /* Retry headless without swapchain extension */
        dci.enabledExtensionCount = 0;
        dci.ppEnabledExtensionNames = NULL;
        r = g_vk.vkCreateDevice(c->phys, &dci, NULL, &c->device);
        c->has_swapchain_ext = 0;
    } else if (r == VK_SUCCESS) {
        c->has_swapchain_ext = c->has_surface_ext;
    }
    c->supports_hw_rt = rt_ok ? 1u : 0u;
    if (r != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkCreateDevice failed");
        return VL_VK_ERR_UNAVAILABLE;
    }

    g_vk.vkGetDeviceQueue(c->device, c->queue_family, 0, &c->queue);

    VkCommandPoolCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_CB_BIT;
    cpci.queueFamilyIndex = c->queue_family;
    if (g_vk.vkCreateCommandPool(c->device, &cpci, NULL, &c->cmd_pool) != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkCreateCommandPool failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = c->cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    if (g_vk.vkAllocateCommandBuffers(c->device, &cbai, &c->cmd_buf) != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkAllocateCommandBuffers failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkFenceCreateInfo fci = {0};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (g_vk.vkCreateFence(c->device, &fci, NULL, &c->fence) != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkCreateFence failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkDescriptorPoolSize dps[4] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 128 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 64 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 512 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, VL_MAX_TEXTURES + 1u },
    };
    VkDescriptorPoolCreateInfo dpci = {0};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 384;
    dpci.poolSizeCount = 4;
    dpci.pPoolSizes = dps;
    if (g_vk.vkCreateDescriptorPool(c->device, &dpci, NULL, &c->desc_pool) != VK_SUCCESS) {
        vl_cleanup_ctx_slot(c);
        vl_set_err("vkCreateDescriptorPool failed");
        return VL_VK_ERR_INTERNAL;
    }

    rc = vl_create_render_pass(c->device, VK_FORMAT_R8G8B8A8_UNORM, c->depth_format,
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT, &c->offscreen_rp);
    if (rc != VL_VK_OK) { vl_cleanup_ctx_slot(c); return rc; }

    rc = vl_create_offscreen(c, width, height);
    if (rc != VL_VK_OK) { vl_cleanup_ctx_slot(c); return rc; }

    *out_handle = vl_make_handle((uint32_t)slot, c->gen);
    return VL_VK_OK;
}

int32_t vl_vk_create_context(uint32_t pref_mode, uint32_t width, uint32_t height, uint64_t* out_handle) {
    return vl_vk_create_context_ex(pref_mode, width, height, 0, out_handle);
}

uint32_t vl_vk_validation_error_count(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    return c ? c->validation_errors : 0u;
}

int32_t vl_vk_get_device_info(uint64_t handle, VLDeviceInfo* out_info) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!out_info) return VL_VK_ERR_INVALID_ARG;
    *out_info = c->info;
    return VL_VK_OK;
}

int32_t vl_vk_resize_offscreen(uint64_t handle, uint32_t width, uint32_t height) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (width == 0 || height == 0 || width > VL_MAX_DIM || height > VL_MAX_DIM ||
        (uint64_t)width * (uint64_t)height * 4ULL > (uint64_t)INT32_MAX) {
        vl_set_err("invalid offscreen resize dimensions");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (width == c->width && height == c->height) return VL_VK_OK;
    g_vk.vkDeviceWaitIdle(c->device);
    vl_destroy_p3_targets(c);
    return vl_create_offscreen(c, width, height);
}

int32_t vl_vk_set_pipelines(uint64_t handle,
                            const uint8_t* v3d_spv, uint32_t v3d_len,
                            const uint8_t* f3d_spv, uint32_t f3d_len,
                            const uint8_t* v2d_spv, uint32_t v2d_len,
                            const uint8_t* f2d_spv, uint32_t f2d_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);

    VkShaderModule nv3 = 0, nf3 = 0, nv2 = 0, nf2 = 0;
    int rc = vl_create_shader_mod(c->device, v3d_spv, v3d_len, &nv3);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, f3d_spv, f3d_len, &nf3);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, nv3, NULL); return rc; }
    rc = vl_create_shader_mod(c->device, v2d_spv, v2d_len, &nv2);
    if (rc != VL_VK_OK) {
        g_vk.vkDestroyShaderModule(c->device, nv3, NULL);
        g_vk.vkDestroyShaderModule(c->device, nf3, NULL);
        return rc;
    }
    rc = vl_create_shader_mod(c->device, f2d_spv, f2d_len, &nf2);
    if (rc != VL_VK_OK) {
        g_vk.vkDestroyShaderModule(c->device, nv3, NULL);
        g_vk.vkDestroyShaderModule(c->device, nf3, NULL);
        g_vk.vkDestroyShaderModule(c->device, nv2, NULL);
        return rc;
    }

    if (!c->gfx_dsl) {
        VkDescriptorSetLayout ndsl = VK_NULL_HANDLE;
        VkDescriptorSet nds = VK_NULL_HANDLE;
        VkPipelineLayout npl3 = VK_NULL_HANDLE;
        VkPipelineLayout npl2 = VK_NULL_HANDLE;
        VkDescriptorSetLayoutBinding b = {0};
        b.binding = 0;
        b.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        b.descriptorCount = 1;
        b.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 1;
        dslci.pBindings = &b;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &ndsl) != VK_SUCCESS) {
            vl_set_err("vkCreateDescriptorSetLayout (gfx) failed");
            goto fail_mods;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool;
        dsai.descriptorSetCount = 1;
        dsai.pSetLayouts = &ndsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &nds) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ndsl, NULL);
            vl_set_err("vkAllocateDescriptorSets (gfx) failed");
            goto fail_mods;
        }
        VkPipelineLayoutCreateInfo pl3 = {0};
        pl3.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pl3.setLayoutCount = 1;
        pl3.pSetLayouts = &ndsl;
        if (g_vk.vkCreatePipelineLayout(c->device, &pl3, NULL, &npl3) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ndsl, NULL);
            vl_set_err("vkCreatePipelineLayout (3D) failed");
            goto fail_mods;
        }
        VkPipelineLayoutCreateInfo pl2 = {0};
        pl2.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        if (g_vk.vkCreatePipelineLayout(c->device, &pl2, NULL, &npl2) != VK_SUCCESS) {
            g_vk.vkDestroyPipelineLayout(c->device, npl3, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, ndsl, NULL);
            vl_set_err("vkCreatePipelineLayout (2D) failed");
            goto fail_mods;
        }
        c->gfx_dsl = ndsl;
        c->gfx_ds = nds;
        c->gfx3d_layout = npl3;
        c->gfx2d_layout = npl2;
    }

    if (c->pipe3d_offscreen) { g_vk.vkDestroyPipeline(c->device, c->pipe3d_offscreen, NULL); c->pipe3d_offscreen = VK_NULL_HANDLE; }
    if (c->pipe2d_offscreen) { g_vk.vkDestroyPipeline(c->device, c->pipe2d_offscreen, NULL); c->pipe2d_offscreen = VK_NULL_HANDLE; }
    if (c->v3d_mod) g_vk.vkDestroyShaderModule(c->device, c->v3d_mod, NULL);
    if (c->f3d_mod) g_vk.vkDestroyShaderModule(c->device, c->f3d_mod, NULL);
    if (c->v2d_mod) g_vk.vkDestroyShaderModule(c->device, c->v2d_mod, NULL);
    if (c->f2d_mod) g_vk.vkDestroyShaderModule(c->device, c->f2d_mod, NULL);

    c->v3d_mod = nv3;
    c->f3d_mod = nf3;
    c->v2d_mod = nv2;
    c->f2d_mod = nf2;
    c->has_gfx_shaders = 1;

    rc = vl_build_gfx_pipelines(c, c->offscreen_rp, &c->pipe3d_offscreen, &c->pipe2d_offscreen);
    if (rc != VL_VK_OK) {
        c->has_gfx_shaders = 0;
        return rc;
    }

    /* Rebuild pipelines for any active windows attached to this context */
    for (int i = 0; i < VL_MAX_WINDOWS; i++) {
        VLWindow* w = &g_wins[i];
        if (w->in_use && w->ctx_handle == handle && w->sc_rp) {
            if (w->pipe3d_sc) { g_vk.vkDestroyPipeline(c->device, w->pipe3d_sc, NULL); w->pipe3d_sc = VK_NULL_HANDLE; }
            if (w->pipe2d_sc) { g_vk.vkDestroyPipeline(c->device, w->pipe2d_sc, NULL); w->pipe2d_sc = VK_NULL_HANDLE; }
            rc = vl_build_gfx_pipelines(c, w->sc_rp, &w->pipe3d_sc, &w->pipe2d_sc);
            if (rc != VL_VK_OK) return rc;
        }
    }
    return VL_VK_OK;

fail_mods:
    g_vk.vkDestroyShaderModule(c->device, nv3, NULL);
    g_vk.vkDestroyShaderModule(c->device, nf3, NULL);
    g_vk.vkDestroyShaderModule(c->device, nv2, NULL);
    g_vk.vkDestroyShaderModule(c->device, nf2, NULL);
    return VL_VK_ERR_PIPELINE;
}

static uint32_t vl_utf8_trunc_len(const uint8_t* ptr, uint32_t len, uint32_t max_bytes) {
    uint32_t n = len < max_bytes ? len : max_bytes;
    if (len > max_bytes) {
        while (n > 0 && (ptr[n] & 0xC0u) == 0x80u) n--;
    }
    return n;
}

static int vl_validate_draw_inputs(uint32_t stride,
                                   const uint8_t* verts, uint32_t vbytes,
                                   const uint32_t* indices, uint32_t icount,
                                   const VLDrawRange* draws, uint32_t dcount) {
    if (vbytes > (uint32_t)INT32_MAX || icount > (uint32_t)(INT32_MAX / 4)) {
        vl_set_err("vertex or index buffer exceeds INT32_MAX");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((vbytes > 0 && !verts) || (icount > 0 && !indices) || (dcount > 0 && !draws)) {
        vl_set_err("null draw buffer with nonzero count");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((vbytes % stride) != 0) {
        vl_set_err("vertex byte size not multiple of stride");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t vcount = vbytes / stride;
    if (icount > 0 && vcount == 0) {
        vl_set_err("index buffer provided with empty vertex buffer");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (draws && dcount > 0) {
        for (uint32_t di = 0; di < dcount; di++) {
            VLDrawRange d = draws[di];
            if (d.index_count == 0) continue;
            if ((uint64_t)d.first_index + (uint64_t)d.index_count > (uint64_t)icount) {
                vl_set_err("draw range index slice out of bounds");
                return VL_VK_ERR_INVALID_ARG;
            }
            if (d.vertex_offset < 0 || (uint32_t)d.vertex_offset >= vcount) {
                vl_set_err("draw range vertex_offset out of bounds");
                return VL_VK_ERR_INVALID_ARG;
            }
            uint32_t end = d.first_index + d.index_count;
            for (uint32_t k = d.first_index; k < end; k++) {
                if ((uint64_t)indices[k] + (uint64_t)d.vertex_offset >= (uint64_t)vcount) {
                    vl_set_err("draw index out of vertex bounds");
                    return VL_VK_ERR_INVALID_ARG;
                }
            }
        }
    } else if (icount > 0) {
        for (uint32_t k = 0; k < icount; k++) {
            if (indices[k] >= vcount) {
                vl_set_err("index out of vertex bounds");
                return VL_VK_ERR_INVALID_ARG;
            }
        }
    }
    return VL_VK_OK;
}

int32_t vl_vk_render_frame(uint64_t handle,
                           const float* clear_rgba4,
                           const uint8_t* uniforms, uint32_t uniforms_len,
                           const uint8_t* v3d, uint32_t v3d_bytes,
                           const uint32_t* i3d, uint32_t i3d_count,
                           const VLDrawRange* d3d, uint32_t d3d_count,
                           const uint8_t* v2d, uint32_t v2d_bytes,
                           const uint32_t* i2d, uint32_t i2d_count,
                           const VLDrawRange* d2d, uint32_t d2d_count,
                           uint8_t* out_rgba, uint32_t out_rgba_len,
                           VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_gfx_shaders) {
        vl_set_err("graphics pipelines not configured");
        return VL_VK_ERR_PIPELINE;
    }
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) {
        vl_set_err("out_rgba buffer too small or null");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (uniforms_len > 0 && !uniforms) {
        vl_set_err("null uniforms pointer with nonzero length");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (v3d_bytes >= VL_VERTEX3D_STRIDE && (!uniforms || uniforms_len < 176u)) {
        vl_set_err("3D draw requires at least 176-byte GpuSceneUniforms");
        return VL_VK_ERR_INVALID_ARG;
    }
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count);
    if (vrc != VL_VK_OK) return vrc;
    vrc = vl_validate_draw_inputs(VL_VERTEX2D_STRIDE, v2d, v2d_bytes, i2d, i2d_count, d2d, d2d_count);
    if (vrc != VL_VK_OK) return vrc;

    uint64_t t0 = vl_now_us();
    g_vk.vkResetFences(c->device, 1, &c->fence);
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);

    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VLRenderStats stats = {0};
    int rc = vl_record_draw_pass(c, c->cmd_buf, c->offscreen_rp, c->offscreen_fb,
                                 c->width, c->height, c->pipe3d_offscreen, c->pipe2d_offscreen,
                                 clear_rgba4, uniforms, uniforms_len,
                                 v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count,
                                 v2d, v2d_bytes, i2d, i2d_count, d2d, d2d_count, &stats);
    if (rc != VL_VK_OK) {
        g_vk.vkEndCommandBuffer(c->cmd_buf);
        return rc;
    }

    /* Transition color image to TRANSFER_SRC_OPTIMAL and copy to readback buffer */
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
    bar.subresourceRange.levelCount = 1;
    bar.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf,
                              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT,
                              0, 0, NULL, 0, NULL, 1, &bar);

    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent.width = c->width;
    region.imageExtent.height = c->height;
    region.imageExtent.depth = 1;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1, &region);

    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf,
                              VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT,
                              0, 1, &hbar, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c->cmd_buf;
    VkResult sr = g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence);
    if (sr == VK_ERROR_DEVICE_LOST) {
        vl_set_err("vkQueueSubmit: device lost");
        return VL_VK_ERR_DEVICE_LOST;
    }
    if (sr != VK_SUCCESS) {
        vl_set_err("vkQueueSubmit failed");
        return VL_VK_ERR_INTERNAL;
    }
    if (g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("vkWaitForFences timed out or failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

int32_t vl_vk_set_compute_pipeline(uint64_t handle, const uint8_t* comp_spv, uint32_t comp_len) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);

    VkShaderModule nm = 0;
    int rc = vl_create_shader_mod(c->device, comp_spv, comp_len, &nm);
    if (rc != VL_VK_OK) return rc;

    if (!c->comp_dsl) {
        VkDescriptorSetLayout ndsl = VK_NULL_HANDLE;
        VkDescriptorSet nds = VK_NULL_HANDLE;
        VkPipelineLayout npl = VK_NULL_HANDLE;
        VkDescriptorSetLayoutBinding b = {0};
        b.binding = 0;
        b.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        b.descriptorCount = 1;
        b.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        VkDescriptorSetLayoutCreateInfo dslci = {0};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 1;
        dslci.pBindings = &b;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &dslci, NULL, &ndsl) != VK_SUCCESS) {
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            vl_set_err("vkCreateDescriptorSetLayout (compute) failed");
            return VL_VK_ERR_PIPELINE;
        }
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool;
        dsai.descriptorSetCount = 1;
        dsai.pSetLayouts = &ndsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &nds) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ndsl, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            vl_set_err("vkAllocateDescriptorSets (compute) failed");
            return VL_VK_ERR_PIPELINE;
        }
        VkPushConstantRange pcr = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 8 };
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1;
        plci.pSetLayouts = &ndsl;
        plci.pushConstantRangeCount = 1;
        plci.pPushConstantRanges = &pcr;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &npl) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, ndsl, NULL);
            g_vk.vkDestroyShaderModule(c->device, nm, NULL);
            vl_set_err("vkCreatePipelineLayout (compute) failed");
            return VL_VK_ERR_PIPELINE;
        }
        c->comp_dsl = ndsl;
        c->comp_ds = nds;
        c->comp_layout = npl;
    }

    if (c->comp_pipe) { g_vk.vkDestroyPipeline(c->device, c->comp_pipe, NULL); c->comp_pipe = VK_NULL_HANDLE; }
    if (c->comp_mod) g_vk.vkDestroyShaderModule(c->device, c->comp_mod, NULL);
    c->comp_mod = nm;

    VkComputePipelineCreateInfo cpci = {0};
    cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    cpci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    cpci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cpci.stage.module = c->comp_mod;
    cpci.stage.pName = "main";
    cpci.layout = c->comp_layout;

    if (g_vk.vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &cpci, NULL, &c->comp_pipe) != VK_SUCCESS) {
        c->has_compute = 0;
        vl_set_err("vkCreateComputePipelines failed");
        return VL_VK_ERR_PIPELINE;
    }
    c->has_compute = 1;
    return VL_VK_OK;
}

int32_t vl_vk_dispatch_compute_scale(uint64_t handle, float* data, uint32_t count, float factor) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_compute) {
        vl_set_err("compute pipeline not configured");
        return VL_VK_ERR_PIPELINE;
    }
    if (count == 0) return VL_VK_OK;
    if (!data || count > (uint32_t)(INT32_MAX / 4)) {
        vl_set_err("invalid compute buffer or count");
        return VL_VK_ERR_INVALID_ARG;
    }

    VkDeviceSize bytes = (VkDeviceSize)count * 4ULL;
    int rc = vl_ensure_buffer(c, &c->compute_buf, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    if (rc != VL_VK_OK) return rc;
    memcpy(c->compute_buf.mapped, data, (size_t)bytes);
    vl_update_compute_descriptor(c, bytes);

    struct { uint32_t count; float factor; } pc = { count, factor };

    g_vk.vkResetFences(c->device, 1, &c->fence);
    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);

    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("vkBeginCommandBuffer (compute) failed");
        return VL_VK_ERR_INTERNAL;
    }

    g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->comp_pipe);
    g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_COMPUTE, c->comp_layout,
                                 0, 1, &c->comp_ds, 0, NULL);
    g_vk.vkCmdPushConstants(c->cmd_buf, c->comp_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, &pc);

    uint32_t groups = (count + 63u) / 64u;
    g_vk.vkCmdDispatch(c->cmd_buf, groups, 1, 1);

    VkMemoryBarrier mb = {0};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf,
                              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT,
                              0, 1, &mb, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("vkEndCommandBuffer (compute) failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS) {
        vl_set_err("vkQueueSubmit (compute) failed");
        return VL_VK_ERR_INTERNAL;
    }
    if (g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("vkWaitForFences (compute) failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    memcpy(data, c->compute_buf.mapped, (size_t)bytes);
    return VL_VK_OK;
}

static void vl_cleanup_aaa_slot(VLContext* c);
static void vl_cleanup_scene_graph_slot(VLContext* c);

int32_t vl_vk_destroy_context(uint64_t handle) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    /* Destroy any windows still bound to this context */
    for (int i = 0; i < VL_MAX_WINDOWS; i++) {
        if (g_wins[i].in_use && g_wins[i].ctx_handle == handle) {
            vl_vk_window_destroy(vl_make_handle((uint32_t)i, g_wins[i].gen));
        }
    }
    vl_cleanup_scene_graph_slot(c);
    vl_cleanup_aaa_slot(c);
    vl_cleanup_ctx_slot(c);
    return VL_VK_OK;
}

/* =========================================================================
 * Interactive Window & Swapchain Presentation
 * ========================================================================= */

static int vl_load_wsi_funcs(VLContext* c, VLWindow* w) {
    w->vkCreateXlibSurfaceKHR = (PFN_vkCreateXlibSurfaceKHR)g_vk.gipa(c->instance, "vkCreateXlibSurfaceKHR");
    w->vkCreateWaylandSurfaceKHR = (PFN_vkCreateWaylandSurfaceKHR)g_vk.gipa(c->instance, "vkCreateWaylandSurfaceKHR");
    w->vkDestroySurfaceKHR = (PFN_vkDestroySurfaceKHR)g_vk.gipa(c->instance, "vkDestroySurfaceKHR");
    w->vkGetPhysicalDeviceSurfaceSupportKHR = (PFN_vkGetPhysicalDeviceSurfaceSupportKHR)g_vk.gipa(c->instance, "vkGetPhysicalDeviceSurfaceSupportKHR");
    w->vkGetPhysicalDeviceSurfaceCapabilitiesKHR = (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)g_vk.gipa(c->instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    w->vkGetPhysicalDeviceSurfaceFormatsKHR = (PFN_vkGetPhysicalDeviceSurfaceFormatsKHR)g_vk.gipa(c->instance, "vkGetPhysicalDeviceSurfaceFormatsKHR");
    w->vkGetPhysicalDeviceSurfacePresentModesKHR = (PFN_vkGetPhysicalDeviceSurfacePresentModesKHR)g_vk.gipa(c->instance, "vkGetPhysicalDeviceSurfacePresentModesKHR");
    w->vkCreateSwapchainKHR = (PFN_vkCreateSwapchainKHR)g_vk.gipa(c->instance, "vkCreateSwapchainKHR");
    w->vkDestroySwapchainKHR = (PFN_vkDestroySwapchainKHR)g_vk.gipa(c->instance, "vkDestroySwapchainKHR");
    w->vkGetSwapchainImagesKHR = (PFN_vkGetSwapchainImagesKHR)g_vk.gipa(c->instance, "vkGetSwapchainImagesKHR");
    w->vkAcquireNextImageKHR = (PFN_vkAcquireNextImageKHR)g_vk.gipa(c->instance, "vkAcquireNextImageKHR");
    w->vkQueuePresentKHR = (PFN_vkQueuePresentKHR)g_vk.gipa(c->instance, "vkQueuePresentKHR");
    if (!w->vkDestroySurfaceKHR || !w->vkGetPhysicalDeviceSurfaceSupportKHR ||
        !w->vkGetPhysicalDeviceSurfaceCapabilitiesKHR || !w->vkGetPhysicalDeviceSurfaceFormatsKHR ||
        !w->vkGetPhysicalDeviceSurfacePresentModesKHR || !w->vkCreateSwapchainKHR ||
        !w->vkDestroySwapchainKHR || !w->vkGetSwapchainImagesKHR ||
        !w->vkAcquireNextImageKHR || !w->vkQueuePresentKHR) {
        vl_set_err("required WSI/swapchain Vulkan functions missing");
        return VL_VK_ERR_NO_SURFACE;
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_create(uint64_t ctx_handle, const uint8_t* title_ptr, uint32_t title_len,
                            uint32_t width, uint32_t height, uint32_t vsync,
                            uint64_t* out_win_handle) {
    VLContext* c = vl_get_ctx(ctx_handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!out_win_handle || width == 0 || height == 0 || width > VL_MAX_DIM || height > VL_MAX_DIM) {
        vl_set_err("invalid window arguments");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (!c->has_swapchain_ext) {
        vl_set_err("Vulkan device does not support VK_KHR_swapchain");
        return VL_VK_ERR_NO_SURFACE;
    }
    *out_win_handle = 0;

    char title_buf[256];
    if (title_ptr && title_len > 0) {
        uint32_t n = vl_utf8_trunc_len(title_ptr, title_len, 255u);
        memcpy(title_buf, title_ptr, n);
        title_buf[n] = '\0';
    } else {
        strcpy(title_buf, "Vogelleiche Vulkan");
    }

    int slot = -1;
    for (int i = 0; i < VL_MAX_WINDOWS; i++) {
        if (!g_wins[i].in_use) { slot = i; break; }
    }
    if (slot < 0) {
        vl_set_err("window handle table full (max 16)");
        return VL_VK_ERR_CAPACITY;
    }

    VLWindow* w = &g_wins[slot];
    uint32_t gen = w->gen ? w->gen : 1u;
    memset(w, 0, sizeof(*w));
    w->gen = gen;
    w->in_use = 1;
    w->ctx_handle = ctx_handle;
    w->width = width;
    w->height = height;
    w->vsync = vsync ? 1 : 0;
    w->cursor_visible = 1u;
    w->cursor_grab_mode = VL_CURSOR_GRAB_NONE;
    w->present_mode_req = vsync ? VL_PRESENT_FIFO : VL_PRESENT_MAILBOX;

    int rc = vl_load_wsi_funcs(c, w);
    if (rc != VL_VK_OK) {
        w->in_use = 0;
        return rc;
    }

    const char* backend_pref = getenv("VL_WINDOW_BACKEND");
    int try_wl_first = (backend_pref && strcmp(backend_pref, "wayland") == 0);
    int force_x11 = (backend_pref && strcmp(backend_pref, "x11") == 0);

    const char* disp = getenv("DISPLAY");
    const char* wldisp = getenv("WAYLAND_DISPLAY");
    const char* win_title = title_buf;

    /* X11 / XWayland path */
    if (!try_wl_first && disp && disp[0] && c->has_xlib_ext && w->vkCreateXlibSurfaceKHR && vl_load_xlib()) {
        w->x_dpy = g_xlib.XOpenDisplay(NULL);
        if (w->x_dpy) {
            int scr = g_xlib.XDefaultScreen(w->x_dpy);
            XID root = g_xlib.XRootWindow(w->x_dpy, scr);
            unsigned long blk = g_xlib.XBlackPixel(w->x_dpy, scr);
            w->x_win = g_xlib.XCreateSimpleWindow(w->x_dpy, root, 0, 0, width, height, 0, blk, blk);
            if (w->x_win) {
                g_xlib.XSelectInput(w->x_dpy, w->x_win,
                                    VL_X_KeyPressMask | VL_X_KeyReleaseMask |
                                    VL_X_ButtonPressMask | VL_X_ButtonReleaseMask |
                                    VL_X_EnterWindowMask | VL_X_LeaveWindowMask |
                                    VL_X_PointerMotionMask | VL_X_ExposureMask |
                                    VL_X_StructureNotify | VL_X_FocusChangeMask);
                g_xlib.XStoreName(w->x_dpy, w->x_win, win_title);
                w->x_wm_delete = g_xlib.XInternAtom(w->x_dpy, "WM_DELETE_WINDOW", 0);
                g_xlib.XSetWMProtocols(w->x_dpy, w->x_win, &w->x_wm_delete, 1);
                g_xlib.XMapWindow(w->x_dpy, w->x_win);
                g_xlib.XFlush(w->x_dpy);

                VkXlibSurfaceCreateInfoKHR sci = {0};
                sci.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
                sci.dpy = w->x_dpy;
                sci.window = w->x_win;
                if (w->vkCreateXlibSurfaceKHR(c->instance, &sci, NULL, &w->surface) == VK_SUCCESS) {
                    w->backend = VL_WIN_BACKEND_X11;
                } else {
                    g_xlib.XDestroyWindow(w->x_dpy, w->x_win);
                    w->x_win = 0;
                    g_xlib.XCloseDisplay(w->x_dpy);
                    w->x_dpy = NULL;
                }
            } else {
                g_xlib.XCloseDisplay(w->x_dpy);
                w->x_dpy = NULL;
            }
        }
    }

    /* Native Wayland path */
    if (w->backend == VL_WIN_BACKEND_NONE && !force_x11 &&
        wldisp && wldisp[0] && c->has_wayland_ext && w->vkCreateWaylandSurfaceKHR && vl_load_wayland()) {
        w->wl_dpy = g_wl.wl_display_connect(NULL);
        if (w->wl_dpy) {
            w->wl_registry = g_wl.wl_proxy_marshal_constructor((struct wl_proxy*)w->wl_dpy, 1, g_wl.wl_registry_interface, NULL);
            if (w->wl_registry) {
                g_wl.wl_proxy_add_listener(w->wl_registry, (void(**)(void))&g_wl_registry_listener, w);
                g_wl.wl_display_roundtrip(w->wl_dpy);
            }
            if (w->wl_compositor && w->xdg_wm_base) {
                g_wl.wl_proxy_add_listener(w->xdg_wm_base, (void(**)(void))&g_wl_wm_base_listener, w);
                w->wl_surface = g_wl.wl_proxy_marshal_constructor(w->wl_compositor, 0, g_wl.wl_surface_interface, NULL);
                if (w->wl_surface) {
                    w->xdg_surface = g_wl.wl_proxy_marshal_constructor(w->xdg_wm_base, 2, &wl_if_xdg_surface, NULL, w->wl_surface);
                }
                if (w->xdg_surface) {
                    g_wl.wl_proxy_add_listener(w->xdg_surface, (void(**)(void))&g_wl_xdg_surface_listener, w);
                    w->xdg_toplevel = g_wl.wl_proxy_marshal_constructor(w->xdg_surface, 1, &wl_if_xdg_toplevel, NULL);
                }
                if (w->xdg_toplevel) {
                    g_wl.wl_proxy_add_listener(w->xdg_toplevel, (void(**)(void))&g_wl_toplevel_listener, w);
                    g_wl.wl_proxy_marshal(w->xdg_toplevel, 2, win_title);
                    g_wl.wl_proxy_marshal(w->wl_surface, 6); /* commit */
                    g_wl.wl_display_roundtrip(w->wl_dpy);

                    VkWaylandSurfaceCreateInfoKHR wci = {0};
                    wci.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
                    wci.display = w->wl_dpy;
                    wci.surface = w->wl_surface;
                    if (w->vkCreateWaylandSurfaceKHR(c->instance, &wci, NULL, &w->surface) == VK_SUCCESS) {
                        w->backend = VL_WIN_BACKEND_WAYLAND;
                    }
                }
            }
            if (w->backend == VL_WIN_BACKEND_NONE) {
                if (w->xdg_toplevel) { g_wl.wl_proxy_marshal(w->xdg_toplevel, 0); g_wl.wl_proxy_destroy(w->xdg_toplevel); }
                if (w->xdg_surface)  { g_wl.wl_proxy_marshal(w->xdg_surface, 0); g_wl.wl_proxy_destroy(w->xdg_surface); }
                if (w->wl_surface)   g_wl.wl_proxy_destroy(w->wl_surface);
                if (w->xdg_wm_base)  { g_wl.wl_proxy_marshal(w->xdg_wm_base, 0); g_wl.wl_proxy_destroy(w->xdg_wm_base); }
                if (w->wl_compositor) g_wl.wl_proxy_destroy(w->wl_compositor);
                if (w->wl_registry)  g_wl.wl_proxy_destroy(w->wl_registry);
                g_wl.wl_display_disconnect(w->wl_dpy);
                w->wl_dpy = NULL;
            }
        }
    }

    if (w->backend == VL_WIN_BACKEND_NONE || w->surface == VK_NULL_HANDLE) {
        w->in_use = 0;
        vl_set_err("could not open X11/XWayland or Wayland Vulkan window surface");
        return VL_VK_ERR_NO_SURFACE;
    }

    VkBool32 supported = VK_FALSE;
    w->vkGetPhysicalDeviceSurfaceSupportKHR(c->phys, c->queue_family, w->surface, &supported);
    if (!supported) {
        vl_vk_window_destroy(vl_make_handle((uint32_t)slot, w->gen));
        vl_set_err("selected Vulkan queue family does not support presentation");
        return VL_VK_ERR_NO_SURFACE;
    }

    VkSemaphoreCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fci = {0};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VkCommandBufferAllocateInfo cbai = {0};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = c->cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;

    if (g_vk.vkCreateSemaphore(c->device, &sci, NULL, &w->sem_acquire) != VK_SUCCESS ||
        g_vk.vkCreateSemaphore(c->device, &sci, NULL, &w->sem_present) != VK_SUCCESS ||
        g_vk.vkCreateFence(c->device, &fci, NULL, &w->sc_fence) != VK_SUCCESS ||
        g_vk.vkAllocateCommandBuffers(c->device, &cbai, &w->sc_cmd) != VK_SUCCESS) {
        vl_vk_window_destroy(vl_make_handle((uint32_t)slot, w->gen));
        vl_set_err("failed allocating swapchain sync objects");
        return VL_VK_ERR_INTERNAL;
    }

    rc = vl_create_swapchain_resources(c, w);
    if (rc != VL_VK_OK && rc != VL_VK_ERR_OUT_OF_DATE) {
        vl_vk_window_destroy(vl_make_handle((uint32_t)slot, w->gen));
        return rc;
    }

    *out_win_handle = vl_make_handle((uint32_t)slot, w->gen);
    return VL_VK_OK;
}

uint32_t vl_vk_window_backend(uint64_t win_handle) {
    VLWindow* w = vl_get_win(win_handle);
    return w ? w->backend : VL_WIN_BACKEND_NONE;
}

int32_t vl_vk_window_get_size(uint64_t win_handle, uint32_t* out_w, uint32_t* out_h) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    uint32_t cur_w = (w->sc_w > 0u) ? w->sc_w : w->width;
    uint32_t cur_h = (w->sc_h > 0u) ? w->sc_h : w->height;
    if (out_w) *out_w = cur_w;
    if (out_h) *out_h = cur_h;
    return VL_VK_OK;
}

int32_t vl_vk_window_set_title(uint64_t win_handle, const uint8_t* title_ptr, uint32_t title_len) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    char t[256];
    if (title_ptr && title_len > 0) {
        uint32_t n = vl_utf8_trunc_len(title_ptr, title_len, 255u);
        memcpy(t, title_ptr, n);
        t[n] = '\0';
    } else {
        t[0] = '\0';
    }
    if (w->backend == VL_WIN_BACKEND_X11 && w->x_dpy && w->x_win) {
        g_xlib.XStoreName(w->x_dpy, w->x_win, t);
        g_xlib.XFlush(w->x_dpy);
    } else if (w->backend == VL_WIN_BACKEND_WAYLAND && w->xdg_toplevel) {
        g_wl.wl_proxy_marshal(w->xdg_toplevel, 2, t);
        g_wl.wl_display_flush(w->wl_dpy);
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_poll_events(uint64_t win_handle, VLWindowEvent* out_events, int32_t max_events) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    if (max_events < 0 || (max_events > 0 && !out_events)) return VL_VK_ERR_INVALID_ARG;

    if (w->backend == VL_WIN_BACKEND_X11 && w->x_dpy) {
        while (g_xlib.XPending(w->x_dpy) > 0) {
            VL_XEvent xev;
            memset(&xev, 0, sizeof(xev));
            g_xlib.XNextEvent(w->x_dpy, &xev);
            VLWindowEvent ev = {0};
            switch (xev.type) {
                case VL_X_ConfigureNotify:
                    if (xev.xconfigure.width > 0 && xev.xconfigure.height > 0 &&
                        ((uint32_t)xev.xconfigure.width != w->width || (uint32_t)xev.xconfigure.height != w->height)) {
                        w->width = (uint32_t)xev.xconfigure.width;
                        w->height = (uint32_t)xev.xconfigure.height;
                        ev.kind = VL_EVT_RESIZED;
                        ev.a = xev.xconfigure.width;
                        ev.b = xev.xconfigure.height;
                        vl_push_event(w, &ev);
                    }
                    break;
                case VL_X_ClientMessage:
                    if ((Atom)xev.xclient.data.l[0] == w->x_wm_delete) {
                        w->closed = 1;
                        ev.kind = VL_EVT_CLOSE_REQUESTED;
                        vl_push_event(w, &ev);
                    }
                    break;
                case VL_X_FocusIn:
                    ev.kind = VL_EVT_FOCUSED; ev.state = 1; vl_push_event(w, &ev); break;
                case VL_X_FocusOut:
                    ev.kind = VL_EVT_FOCUSED; ev.state = 0; vl_push_event(w, &ev); break;
                case VL_X_EnterNotify:
                    w->has_last_cursor = 0;
                    ev.kind = VL_EVT_CURSOR_ENTERED; vl_push_event(w, &ev); break;
                case VL_X_LeaveNotify:
                    w->has_last_cursor = 0;
                    ev.kind = VL_EVT_CURSOR_LEFT; vl_push_event(w, &ev); break;
                case VL_X_MotionNotify: {
                    float mx = (float)xev.xmotion.x;
                    float my = (float)xev.xmotion.y;
                    if (w->cursor_grab_mode == VL_CURSOR_GRAB_LOCKED) {
                        int cx = (int)(w->width / 2u);
                        int cy = (int)(w->height / 2u);
                        if (w->x_warping && xev.xmotion.x == cx && xev.xmotion.y == cy) {
                            w->x_warping = 0;
                            break;
                        }
                        float dx = mx - (float)cx;
                        float dy = my - (float)cy;
                        if (dx != 0.0f || dy != 0.0f) {
                            VLWindowEvent mev = {0};
                            mev.kind = VL_EVT_MOUSE_MOTION;
                            mev.x = dx;
                            mev.y = dy;
                            vl_push_event(w, &mev);
                            if (g_xlib.XWarpPointer) {
                                w->x_warping = 1;
                                g_xlib.XWarpPointer(w->x_dpy, 0, w->x_win, 0, 0, 0, 0, cx, cy);
                                g_xlib.XFlush(w->x_dpy);
                            }
                        }
                    } else {
                        if (w->has_last_cursor) {
                            float dx = mx - w->last_cursor_x;
                            float dy = my - w->last_cursor_y;
                            if (dx != 0.0f || dy != 0.0f) {
                                VLWindowEvent mev = {0};
                                mev.kind = VL_EVT_MOUSE_MOTION;
                                mev.x = dx;
                                mev.y = dy;
                                vl_push_event(w, &mev);
                            }
                        }
                        w->last_cursor_x = mx;
                        w->last_cursor_y = my;
                        w->has_last_cursor = 1;
                        ev.kind = VL_EVT_CURSOR_MOVED;
                        ev.x = mx;
                        ev.y = my;
                        vl_push_event(w, &ev);
                    }
                    break;
                }
                case VL_X_ButtonPress:
                case VL_X_ButtonRelease:
                    if (xev.xbutton.button == 4 || xev.xbutton.button == 5) {
                        if (xev.type == VL_X_ButtonPress) {
                            ev.kind = VL_EVT_MOUSE_WHEEL;
                            ev.y = (xev.xbutton.button == 4) ? 1.0f : -1.0f;
                            vl_push_event(w, &ev);
                        }
                    } else if (xev.xbutton.button == 6 || xev.xbutton.button == 7) {
                        if (xev.type == VL_X_ButtonPress) {
                            ev.kind = VL_EVT_MOUSE_WHEEL;
                            ev.x = (xev.xbutton.button == 6) ? 1.0f : -1.0f;
                            vl_push_event(w, &ev);
                        }
                    } else {
                        ev.kind = VL_EVT_MOUSE_BUTTON;
                        ev.code = xev.xbutton.button;
                        ev.state = (xev.type == VL_X_ButtonPress) ? 1u : 0u;
                        vl_push_event(w, &ev);
                    }
                    break;
                case VL_X_KeyPress:
                case VL_X_KeyRelease: {
                    KeySym ks = g_xlib.XLookupKeysym(&xev.xkey, 0);
                    ev.kind = VL_EVT_KEY;
                    ev.code = (uint32_t)ks;
                    ev.state = (xev.type == VL_X_KeyPress) ? 1u : 0u;
                    ev.a = (int32_t)xev.xkey.state; /* ShiftMask=1, LockMask=2 */
                    vl_push_event(w, &ev);
                    break;
                }
                case VL_X_Expose:
                    ev.kind = VL_EVT_REDRAW;
                    vl_push_event(w, &ev);
                    break;
                default:
                    break;
            }
        }
    } else if (w->backend == VL_WIN_BACKEND_WAYLAND && w->wl_dpy) {
        g_wl.wl_display_dispatch_pending(w->wl_dpy);
        g_wl.wl_display_flush(w->wl_dpy);
        if (g_wl.wl_display_get_fd && g_wl.wl_display_prepare_read &&
            g_wl.wl_display_read_events && g_wl.wl_display_cancel_read) {
            if (g_wl.wl_display_prepare_read(w->wl_dpy) == 0) {
                struct pollfd pfd;
                pfd.fd = g_wl.wl_display_get_fd(w->wl_dpy);
                pfd.events = POLLIN;
                pfd.revents = 0;
                if (poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) {
                    g_wl.wl_display_read_events(w->wl_dpy);
                    g_wl.wl_display_dispatch_pending(w->wl_dpy);
                } else {
                    g_wl.wl_display_cancel_read(w->wl_dpy);
                }
            } else {
                g_wl.wl_display_dispatch_pending(w->wl_dpy);
            }
        }
    }

    int32_t n = 0;
    while (n < max_events && w->evt_tail != w->evt_head) {
        out_events[n++] = w->events[w->evt_tail];
        w->evt_tail = (w->evt_tail + 1u) % VL_MAX_EVENT_QUEUE;
    }
    return n;
}

int32_t vl_vk_window_present_frame(uint64_t win_handle,
                                   const float* clear_rgba4,
                                   const uint8_t* uniforms, uint32_t uniforms_len,
                                   const uint8_t* v3d, uint32_t v3d_bytes,
                                   const uint32_t* i3d, uint32_t i3d_count,
                                   const VLDrawRange* d3d, uint32_t d3d_count,
                                   const uint8_t* v2d, uint32_t v2d_bytes,
                                   const uint32_t* i2d, uint32_t i2d_count,
                                   const VLDrawRange* d2d, uint32_t d2d_count,
                                   VLRenderStats* out_stats) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    VLContext* c = vl_get_ctx(w->ctx_handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (w->closed) return VL_VK_ERR_OUT_OF_DATE;

    if (!w->swapchain || w->sc_w != w->width || w->sc_h != w->height) {
        int rc = vl_create_swapchain_resources(c, w);
        if (rc != VL_VK_OK) return rc;
    }
    if (!c->has_gfx_shaders || !w->pipe3d_sc) {
        vl_set_err("graphics pipelines not configured for window");
        return VL_VK_ERR_PIPELINE;
    }
    if (uniforms_len > 0 && !uniforms) {
        vl_set_err("null uniforms pointer with nonzero length");
        return VL_VK_ERR_INVALID_ARG;
    }
    if (v3d_bytes >= VL_VERTEX3D_STRIDE && (!uniforms || uniforms_len < 176u)) {
        vl_set_err("3D draw requires at least 176-byte GpuSceneUniforms");
        return VL_VK_ERR_INVALID_ARG;
    }
    int vrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count);
    if (vrc != VL_VK_OK) return vrc;
    vrc = vl_validate_draw_inputs(VL_VERTEX2D_STRIDE, v2d, v2d_bytes, i2d, i2d_count, d2d, d2d_count);
    if (vrc != VL_VK_OK) return vrc;

    uint64_t t0 = vl_now_us();
    if (g_vk.vkWaitForFences(c->device, 1, &w->sc_fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("window vkWaitForFences timed out or failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    uint32_t img_idx = 0;
    VkResult ar = w->vkAcquireNextImageKHR(c->device, w->swapchain, 5000000000ULL,
                                           w->sem_acquire, VK_NULL_HANDLE, &img_idx);
    if (ar == VK_ERROR_OUT_OF_DATE_KHR) {
        int rc = vl_create_swapchain_resources(c, w);
        return rc == VL_VK_OK ? VL_VK_ERR_OUT_OF_DATE : rc;
    }
    if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR) {
        vl_set_err("vkAcquireNextImageKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }
    if (img_idx >= w->sc_img_count) return VL_VK_ERR_SWAPCHAIN;

    g_vk.vkResetCommandBuffer(w->sc_cmd, 0);

    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(w->sc_cmd, &cbbi) != VK_SUCCESS) {
        vl_set_err("window vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VLRenderStats stats = {0};
    int rc = vl_record_draw_pass(c, w->sc_cmd, w->sc_rp, w->sc_fbs[img_idx],
                                 w->sc_w, w->sc_h, w->pipe3d_sc, w->pipe2d_sc,
                                 clear_rgba4, uniforms, uniforms_len,
                                 v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count,
                                 v2d, v2d_bytes, i2d, i2d_count, d2d, d2d_count, &stats);
    if (g_vk.vkEndCommandBuffer(w->sc_cmd) != VK_SUCCESS || rc != VL_VK_OK) {
        if (rc == VL_VK_OK) {
            vl_set_err("window vkEndCommandBuffer failed");
            rc = VL_VK_ERR_INTERNAL;
        }
        return rc;
    }

    g_vk.vkResetFences(c->device, 1, &w->sc_fence);
    VkFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT;
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &w->sem_acquire;
    si.pWaitDstStageMask = &wait_stage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &w->sc_cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &w->sem_present;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, w->sc_fence) != VK_SUCCESS) {
        g_vk.vkDeviceWaitIdle(c->device);
        g_vk.vkDestroyFence(c->device, w->sc_fence, NULL);
        w->sc_fence = VK_NULL_HANDLE;
        VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, NULL, VK_FENCE_CREATE_SIGNALED_BIT };
        g_vk.vkCreateFence(c->device, &fci, NULL, &w->sc_fence);
        vl_create_swapchain_resources(c, w);
        vl_set_err("window vkQueueSubmit failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkPresentInfoKHR pi = {0};
    pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &w->sem_present;
    pi.swapchainCount = 1;
    pi.pSwapchains = &w->swapchain;
    pi.pImageIndices = &img_idx;
    VkResult pr = w->vkQueuePresentKHR(c->queue, &pi);
    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR) {
        int rrc = vl_create_swapchain_resources(c, w);
        if (rrc != VL_VK_OK) return rrc;
    } else if (pr != VK_SUCCESS) {
        vl_set_err("vkQueuePresentKHR failed");
        return VL_VK_ERR_SWAPCHAIN;
    }

    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

int32_t vl_vk_window_set_cursor_options(uint64_t win_handle, uint32_t visible, uint32_t grab_mode) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    if (grab_mode > VL_CURSOR_GRAB_LOCKED) return VL_VK_ERR_INVALID_ARG;
    w->cursor_visible = visible ? 1u : 0u;
    w->cursor_grab_mode = grab_mode;

    if (w->backend == VL_WIN_BACKEND_X11 && w->x_dpy && w->x_win) {
        if (!w->cursor_visible) {
            if (!w->x_blank_cursor && g_xlib.XCreateBitmapFromData && g_xlib.XCreatePixmapCursor) {
                static const char zero_bits[1] = { 0 };
                XID bm = g_xlib.XCreateBitmapFromData(w->x_dpy, w->x_win, zero_bits, 1, 1);
                if (bm) {
                    VL_XColor black;
                    memset(&black, 0, sizeof(black));
                    w->x_blank_cursor = g_xlib.XCreatePixmapCursor(w->x_dpy, bm, bm, &black, &black, 0, 0);
                    if (g_xlib.XFreePixmap) g_xlib.XFreePixmap(w->x_dpy, bm);
                }
            }
            if (w->x_blank_cursor && g_xlib.XDefineCursor) {
                g_xlib.XDefineCursor(w->x_dpy, w->x_win, w->x_blank_cursor);
            }
        } else if (g_xlib.XUndefineCursor) {
            g_xlib.XUndefineCursor(w->x_dpy, w->x_win);
        }
        if (grab_mode == VL_CURSOR_GRAB_NONE) {
            if (g_xlib.XUngrabPointer) g_xlib.XUngrabPointer(w->x_dpy, VL_X_CurrentTime);
            w->x_warping = 0;
        } else {
            if (g_xlib.XGrabPointer) {
                unsigned int mask = (unsigned int)(VL_X_ButtonPressMask | VL_X_ButtonReleaseMask | VL_X_PointerMotionMask);
                g_xlib.XGrabPointer(w->x_dpy, w->x_win, 1, mask,
                                    VL_X_GrabModeAsync, VL_X_GrabModeAsync,
                                    w->x_win, w->cursor_visible ? 0 : w->x_blank_cursor,
                                    VL_X_CurrentTime);
            }
            if (grab_mode == VL_CURSOR_GRAB_LOCKED && g_xlib.XWarpPointer) {
                w->x_warping = 1;
                g_xlib.XWarpPointer(w->x_dpy, 0, w->x_win, 0, 0, 0, 0, (int)(w->width / 2u), (int)(w->height / 2u));
            }
        }
        g_xlib.XFlush(w->x_dpy);
    } else if (w->backend == VL_WIN_BACKEND_WAYLAND && w->wl_dpy) {
        if (w->wl_locked_ptr) {
            g_wl.wl_proxy_marshal(w->wl_locked_ptr, 0);
            g_wl.wl_proxy_destroy(w->wl_locked_ptr);
            w->wl_locked_ptr = NULL;
        }
        if (w->wl_confined_ptr) {
            g_wl.wl_proxy_marshal(w->wl_confined_ptr, 0);
            g_wl.wl_proxy_destroy(w->wl_confined_ptr);
            w->wl_confined_ptr = NULL;
        }
        if (w->wl_pointer && !w->cursor_visible) {
            g_wl.wl_proxy_marshal(w->wl_pointer, 0, w->wl_pointer_serial, NULL, 0, 0);
        }
        if (w->wl_ptr_constraints && w->wl_surface && w->wl_pointer) {
            if (grab_mode == VL_CURSOR_GRAB_LOCKED) {
                w->wl_locked_ptr = g_wl.wl_proxy_marshal_constructor(
                    w->wl_ptr_constraints, 1, &wl_if_zwp_locked_ptr,
                    NULL, w->wl_surface, w->wl_pointer, NULL, 2u /* PERSISTENT */);
            } else if (grab_mode == VL_CURSOR_GRAB_CONFINED) {
                w->wl_confined_ptr = g_wl.wl_proxy_marshal_constructor(
                    w->wl_ptr_constraints, 2, &wl_if_zwp_confined_ptr,
                    NULL, w->wl_surface, w->wl_pointer, NULL, 2u /* PERSISTENT */);
            }
        }
        g_wl.wl_display_flush(w->wl_dpy);
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_set_fullscreen(uint64_t win_handle, uint32_t fullscreen) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    w->fullscreen = fullscreen ? 1 : 0;
    if (w->backend == VL_WIN_BACKEND_X11 && w->x_dpy && w->x_win && g_xlib.XSendEvent) {
        Atom wm_state = g_xlib.XInternAtom(w->x_dpy, "_NET_WM_STATE", 0);
        Atom wm_fs = g_xlib.XInternAtom(w->x_dpy, "_NET_WM_STATE_FULLSCREEN", 0);
        int scr = g_xlib.XDefaultScreen(w->x_dpy);
        XID root = g_xlib.XRootWindow(w->x_dpy, scr);
        VL_XEvent xev;
        memset(&xev, 0, sizeof(xev));
        xev.type = VL_X_ClientMessage;
        xev.xclient.window = w->x_win;
        xev.xclient.message_type = wm_state;
        xev.xclient.format = 32;
        xev.xclient.data.l[0] = w->fullscreen ? 1L : 0L; /* _NET_WM_STATE_ADD / REMOVE */
        xev.xclient.data.l[1] = (long)wm_fs;
        xev.xclient.data.l[2] = 0;
        xev.xclient.data.l[3] = 1L;
        g_xlib.XSendEvent(w->x_dpy, root, 0, VL_X_SubstructureRedirectMask | VL_X_SubstructureNotifyMask, &xev);
        g_xlib.XFlush(w->x_dpy);
    } else if (w->backend == VL_WIN_BACKEND_WAYLAND && w->xdg_toplevel) {
        if (w->fullscreen) {
            g_wl.wl_proxy_marshal(w->xdg_toplevel, 11, NULL); /* set_fullscreen(NULL) */
        } else {
            g_wl.wl_proxy_marshal(w->xdg_toplevel, 12);       /* unset_fullscreen() */
        }
        g_wl.wl_display_flush(w->wl_dpy);
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_set_present_mode(uint64_t win_handle, uint32_t mode) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    VLContext* c = vl_get_ctx(w->ctx_handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    w->present_mode_req = mode;
    if (mode == VL_PRESENT_FIFO || mode == VL_PRESENT_FIFO_RELAXED) {
        w->vsync = 1;
        w->prefer_immediate = 0;
    } else if (mode == VL_PRESENT_IMMEDIATE) {
        w->vsync = 0;
        w->prefer_immediate = 1;
    } else {
        w->vsync = 0;
        w->prefer_immediate = 0;
    }
    if (w->swapchain) {
        return vl_create_swapchain_resources(c, w);
    }
    return VL_VK_OK;
}

int32_t vl_vk_window_destroy(uint64_t win_handle) {
    VLWindow* w = vl_get_win(win_handle);
    if (!w) return VL_VK_ERR_INVALID_HANDLE;
    VLContext* c = vl_get_ctx(w->ctx_handle);
    if (c && c->device) {
        g_vk.vkDeviceWaitIdle(c->device);
        vl_destroy_swapchain_resources(c, w);
        if (w->sc_cmd && c->cmd_pool) {
            g_vk.vkFreeCommandBuffers(c->device, c->cmd_pool, 1, &w->sc_cmd);
            w->sc_cmd = NULL;
        }
        if (w->sem_acquire) g_vk.vkDestroySemaphore(c->device, w->sem_acquire, NULL);
        if (w->sem_present) g_vk.vkDestroySemaphore(c->device, w->sem_present, NULL);
        if (w->sc_fence)    g_vk.vkDestroyFence(c->device, w->sc_fence, NULL);
        if (w->surface && w->vkDestroySurfaceKHR) w->vkDestroySurfaceKHR(c->instance, w->surface, NULL);
    }
    if (w->backend == VL_WIN_BACKEND_X11) {
        if (w->x_dpy && w->cursor_grab_mode != VL_CURSOR_GRAB_NONE && g_xlib.XUngrabPointer) {
            g_xlib.XUngrabPointer(w->x_dpy, VL_X_CurrentTime);
        }
        if (w->x_dpy && w->x_blank_cursor && g_xlib.XFreeCursor) {
            g_xlib.XFreeCursor(w->x_dpy, w->x_blank_cursor);
        }
        if (w->x_dpy && w->x_win) g_xlib.XDestroyWindow(w->x_dpy, w->x_win);
        if (w->x_dpy) g_xlib.XCloseDisplay(w->x_dpy);
    } else if (w->backend == VL_WIN_BACKEND_WAYLAND && w->wl_dpy) {
        if (w->wl_locked_ptr)    { g_wl.wl_proxy_marshal(w->wl_locked_ptr, 0); g_wl.wl_proxy_destroy(w->wl_locked_ptr); }
        if (w->wl_confined_ptr)  { g_wl.wl_proxy_marshal(w->wl_confined_ptr, 0); g_wl.wl_proxy_destroy(w->wl_confined_ptr); }
        if (w->wl_rel_ptr)       { g_wl.wl_proxy_marshal(w->wl_rel_ptr, 0); g_wl.wl_proxy_destroy(w->wl_rel_ptr); }
        if (w->wl_rel_ptr_mgr)   { g_wl.wl_proxy_marshal(w->wl_rel_ptr_mgr, 0); g_wl.wl_proxy_destroy(w->wl_rel_ptr_mgr); }
        if (w->wl_ptr_constraints) { g_wl.wl_proxy_marshal(w->wl_ptr_constraints, 0); g_wl.wl_proxy_destroy(w->wl_ptr_constraints); }
        if (w->wl_pointer)       { g_wl.wl_proxy_marshal(w->wl_pointer, 1); g_wl.wl_proxy_destroy(w->wl_pointer); }
        if (w->wl_keyboard)      { g_wl.wl_proxy_marshal(w->wl_keyboard, 0); g_wl.wl_proxy_destroy(w->wl_keyboard); }
        if (w->wl_seat)          g_wl.wl_proxy_destroy(w->wl_seat);
        if (w->xdg_toplevel) { g_wl.wl_proxy_marshal(w->xdg_toplevel, 0); g_wl.wl_proxy_destroy(w->xdg_toplevel); }
        if (w->xdg_surface)  { g_wl.wl_proxy_marshal(w->xdg_surface, 0); g_wl.wl_proxy_destroy(w->xdg_surface); }
        if (w->wl_surface)   g_wl.wl_proxy_destroy(w->wl_surface);
        if (w->xdg_wm_base)  { g_wl.wl_proxy_marshal(w->xdg_wm_base, 0); g_wl.wl_proxy_destroy(w->xdg_wm_base); }
        if (w->wl_compositor) g_wl.wl_proxy_destroy(w->wl_compositor);
        if (w->wl_registry)  g_wl.wl_proxy_destroy(w->wl_registry);
        g_wl.wl_display_disconnect(w->wl_dpy);
    }
    uint32_t next_gen = w->gen + 1u;
    if (next_gen == 0) next_gen = 1u;
    memset(w, 0, sizeof(*w));
    w->gen = next_gen;
    return VL_VK_OK;
}

/* =========================================================================
 * Phase 2: Textures, Samplers, Mipmaps, Shadow Mapping & Textured 2D Sprites
 * ========================================================================= */

static uint32_t vl_map_tex_format(uint32_t fmt) {
    switch (fmt) {
        case 0: return VK_FORMAT_R8G8B8A8_SRGB;
        case 1: return VK_FORMAT_R8G8B8A8_UNORM;
        case 2: return VK_FORMAT_R8_UNORM;
        case 3: return VK_FORMAT_D32_SFLOAT;
        case 4: return VK_FORMAT_R16G16B16A16_SFLOAT;
        default: return VK_FORMAT_R8G8B8A8_SRGB;
    }
}

static uint32_t vl_tex_bpp(uint32_t fmt) {
    if (fmt == 2u) return 1u;
    if (fmt == 4u) return 8u;
    return 4u;
}

static uint32_t vl_map_filter(uint32_t f) {
    return f == 0u ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
}

static uint32_t vl_map_addr(uint32_t a) {
    switch (a) {
        case 0: return VK_SAMPLER_ADDRESS_MODE_CLAMP_EDGE;
        case 1: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case 2: return VK_SAMPLER_ADDRESS_MODE_MIRROR;
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

static uint32_t vl_calc_mip_levels(uint32_t w, uint32_t h) {
    uint32_t m = w > h ? w : h;
    uint32_t levels = 1;
    while (m > 1) { m >>= 1; levels++; }
    return levels;
}

static int vl_ensure_staging_upload(VLContext* c, VkDeviceSize needed) {
    if (c->staging_upload_buf && c->staging_upload_size >= needed) return VL_VK_OK;
    if (c->staging_upload_mapped) {
        g_vk.vkUnmapMemory(c->device, c->staging_upload_mem);
        c->staging_upload_mapped = NULL;
    }
    if (c->staging_upload_buf) { g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL); c->staging_upload_buf = VK_NULL_HANDLE; }
    if (c->staging_upload_mem) { g_vk.vkFreeMemory(c->device, c->staging_upload_mem, NULL); c->staging_upload_mem = VK_NULL_HANDLE; }
    c->staging_upload_size = 0;

    VkDeviceSize alloc_sz = needed < 4096 ? 4096 : ((needed + 4095) & ~(VkDeviceSize)4095);
    VkBufferCreateInfo bci = {0};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = alloc_sz;
    bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (g_vk.vkCreateBuffer(c->device, &bci, NULL, &c->staging_upload_buf) != VK_SUCCESS) {
        vl_set_err("staging upload vkCreateBuffer failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryRequirements req;
    g_vk.vkGetBufferMemoryRequirements(c->device, c->staging_upload_buf, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mt < 0) {
        g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL);
        c->staging_upload_buf = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &c->staging_upload_mem) != VK_SUCCESS) {
        g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL);
        c->staging_upload_buf = VK_NULL_HANDLE;
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindBufferMemory(c->device, c->staging_upload_buf, c->staging_upload_mem, 0) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, c->staging_upload_mem, NULL);
        g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL);
        c->staging_upload_mem = VK_NULL_HANDLE;
        c->staging_upload_buf = VK_NULL_HANDLE;
        vl_set_err("staging vkBindBufferMemory failed");
        return VL_VK_ERR_INTERNAL;
    }
    if (g_vk.vkMapMemory(c->device, c->staging_upload_mem, 0, alloc_sz, 0, &c->staging_upload_mapped) != VK_SUCCESS) {
        g_vk.vkFreeMemory(c->device, c->staging_upload_mem, NULL);
        g_vk.vkDestroyBuffer(c->device, c->staging_upload_buf, NULL);
        c->staging_upload_mem = VK_NULL_HANDLE;
        c->staging_upload_buf = VK_NULL_HANDLE;
        return VL_VK_ERR_INTERNAL;
    }
    c->staging_upload_size = alloc_sz;
    return VL_VK_OK;
}

static void vl_update_sprite_ds(VLContext* c, VLTexture* t) {
    if (!c->spr_dsl || !t->view || !t->sampler) return;
    if (!t->sprite_ds) {
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool;
        dsai.descriptorSetCount = 1;
        dsai.pSetLayouts = &c->spr_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &t->sprite_ds) != VK_SUCCESS) {
            return;
        }
    }
    VkDescriptorImageInfo dii = { t->sampler, t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
    VkWriteDescriptorSet w = {0};
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.dstSet = t->sprite_ds;
    w.dstBinding = 0;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &dii;
    g_vk.vkUpdateDescriptorSets(c->device, 1, &w, 0, NULL);
}

static int vl_upload_texture_slot(VLContext* c, VLTexture* t,
                                  uint32_t w, uint32_t h, uint32_t fmt_code, uint32_t gen_mips,
                                  uint32_t mag_f, uint32_t min_f, uint32_t mip_f,
                                  uint32_t addr_u, uint32_t addr_v,
                                  const uint8_t* pixels, uint32_t pixel_len) {
    if (fmt_code > 4u) {
        vl_set_err("unsupported texture format code");
        return VL_VK_ERR_INVALID_ARG;
    }
    uint32_t bpp = vl_tex_bpp(fmt_code);
    uint64_t expected = (uint64_t)w * (uint64_t)h * (uint64_t)bpp;
    if (w == 0 || h == 0 || w > VL_MAX_DIM || h > VL_MAX_DIM || !pixels ||
        expected > (uint64_t)INT32_MAX || (uint64_t)pixel_len < expected) {
        vl_set_err("invalid texture dimensions or pixel buffer");
        return VL_VK_ERR_INVALID_ARG;
    }

    uint32_t vk_fmt = vl_map_tex_format(fmt_code);
    VkFormatProperties fp = {0};
    g_vk.vkGetPhysicalDeviceFormatProperties(c->phys, vk_fmt, &fp);
    /* VK_FORMAT_FEATURE_BLIT_SRC_BIT (0x400) | BLIT_DST_BIT (0x800) | SAMPLED_IMAGE_FILTER_LINEAR_BIT (0x1000) */
    int can_blit = ((fp.optimalTilingFeatures & 0x1C00u) == 0x1C00u) && (fmt_code != 3u);
    uint32_t mips = (gen_mips && can_blit && (w > 1 || h > 1)) ? vl_calc_mip_levels(w, h) : 1u;

    vl_destroy_texture_slot(c, t);
    int rc = vl_ensure_staging_upload(c, (VkDeviceSize)expected);
    if (rc != VL_VK_OK) return rc;
    memcpy(c->staging_upload_mapped, pixels, (size_t)expected);

    VkImageCreateInfo ici = {0};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = vk_fmt;
    ici.extent.width = w;
    ici.extent.height = h;
    ici.extent.depth = 1;
    ici.mipLevels = mips;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                (mips > 1u ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0u);
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (g_vk.vkCreateImage(c->device, &ici, NULL, &t->img) != VK_SUCCESS) {
        vl_set_err("texture vkCreateImage failed");
        return VL_VK_ERR_OUT_OF_MEMORY;
    }

    VkMemoryRequirements req;
    g_vk.vkGetImageMemoryRequirements(c->device, t->img, &req);
    int mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt < 0) mt = vl_find_memory_type(&c->mem_props, req.memoryTypeBits, 0);
    if (mt < 0) { vl_destroy_texture_slot(c, t); return VL_VK_ERR_OUT_OF_MEMORY; }
    VkMemoryAllocateInfo mai = {0};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (uint32_t)mt;
    if (g_vk.vkAllocateMemory(c->device, &mai, NULL, &t->mem) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        return VL_VK_ERR_OUT_OF_MEMORY;
    }
    if (g_vk.vkBindImageMemory(c->device, t->img, t->mem, 0) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture vkBindImageMemory failed");
        return VL_VK_ERR_INTERNAL;
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkImageMemoryBarrier b0 = {0};
    b0.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b0.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b0.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b0.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    b0.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b0.image = t->img;
    b0.subresourceRange.aspectMask = (fmt_code == 3u) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    b0.subresourceRange.levelCount = mips;
    b0.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b0);

    VkBufferImageCopy reg = {0};
    reg.imageSubresource.aspectMask = b0.subresourceRange.aspectMask;
    reg.imageSubresource.layerCount = 1;
    reg.imageExtent.width = w;
    reg.imageExtent.height = h;
    reg.imageExtent.depth = 1;
    g_vk.vkCmdCopyBufferToImage(c->cmd_buf, c->staging_upload_buf, t->img,
                                VK_IMAGE_LAYOUT_TRANSFER_DST, 1, &reg);

    /* Generate mipmaps via vkCmdBlitImage */
    int32_t mw = (int32_t)w;
    int32_t mh = (int32_t)h;
    for (uint32_t lvl = 1; lvl < mips; lvl++) {
        VkImageMemoryBarrier bm = {0};
        bm.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        bm.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        bm.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        bm.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
        bm.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
        bm.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bm.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bm.image = t->img;
        bm.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        bm.subresourceRange.baseMipLevel = lvl - 1u;
        bm.subresourceRange.levelCount = 1;
        bm.subresourceRange.layerCount = 1;
        g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                  VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bm);

        int32_t nw = mw > 1 ? (mw / 2) : 1;
        int32_t nh = mh > 1 ? (mh / 2) : 1;
        VkImageBlit blit = {0};
        blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.srcSubresource.mipLevel = lvl - 1u;
        blit.srcSubresource.layerCount = 1;
        blit.srcOffsets[1].x = mw; blit.srcOffsets[1].y = mh; blit.srcOffsets[1].z = 1;
        blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.dstSubresource.mipLevel = lvl;
        blit.dstSubresource.layerCount = 1;
        blit.dstOffsets[1].x = nw; blit.dstOffsets[1].y = nh; blit.dstOffsets[1].z = 1;
        g_vk.vkCmdBlitImage(c->cmd_buf, t->img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                            t->img, VK_IMAGE_LAYOUT_TRANSFER_DST, 1, &blit, VK_FILTER_LINEAR);

        bm.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        bm.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        bm.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC;
        bm.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
        g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                  VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &bm);
        mw = nw; mh = nh;
    }

    VkImageMemoryBarrier bf = {0};
    bf.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    bf.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    bf.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    bf.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST;
    bf.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;
    bf.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bf.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bf.image = t->img;
    bf.subresourceRange.aspectMask = b0.subresourceRange.aspectMask;
    bf.subresourceRange.baseMipLevel = mips - 1u;
    bf.subresourceRange.levelCount = 1;
    bf.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &bf);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture upload submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }

    VkImageViewCreateInfo ivci = {0};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = t->img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = vk_fmt;
    ivci.subresourceRange.aspectMask = b0.subresourceRange.aspectMask;
    ivci.subresourceRange.levelCount = mips;
    ivci.subresourceRange.layerCount = 1;
    if (g_vk.vkCreateImageView(c->device, &ivci, NULL, &t->view) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture vkCreateImageView failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkSamplerCreateInfo sci = {0};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = vl_map_filter(mag_f);
    sci.minFilter = vl_map_filter(min_f);
    sci.mipmapMode = mip_f == 0u ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sci.addressModeU = vl_map_addr(addr_u);
    sci.addressModeV = vl_map_addr(addr_v);
    sci.addressModeW = vl_map_addr(addr_u);
    sci.maxLod = (float)(mips > 0 ? mips - 1u : 0u);
    sci.maxAnisotropy = 1.0f;
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &t->sampler) != VK_SUCCESS) {
        vl_destroy_texture_slot(c, t);
        vl_set_err("texture vkCreateSampler failed");
        return VL_VK_ERR_INTERNAL;
    }

    t->in_use = 1;
    t->width = w;
    t->height = h;
    t->mip_levels = mips;
    t->format = fmt_code;
    vl_update_sprite_ds(c, t);
    return VL_VK_OK;
}

static int vl_ensure_default_white_tex(VLContext* c) {
    if (c->textures[0].in_use) return VL_VK_OK;
    static const uint8_t white[4] = { 255, 255, 255, 255 };
    return vl_upload_texture_slot(c, &c->textures[0], 1, 1, 1 /* Rgba8Unorm */, 0,
                                  1, 1, 0, 0, 0, white, 4);
}

int32_t vl_vk_upload_texture(uint64_t handle,
                             uint32_t w, uint32_t h, uint32_t fmt_code, uint32_t gen_mips,
                             uint32_t mag_f, uint32_t min_f, uint32_t mip_f,
                             uint32_t addr_u, uint32_t addr_v,
                             const uint8_t* pixels, uint32_t pixel_len,
                             uint32_t* out_tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!out_tex_id) return VL_VK_ERR_INVALID_ARG;
    *out_tex_id = 0;

    uint32_t slot = 0;
    for (uint32_t i = 1; i <= VL_MAX_TEXTURES; i++) {
        if (!c->textures[i].in_use) { slot = i; break; }
    }
    if (slot == 0) {
        vl_set_err("texture table full (max 64)");
        return VL_VK_ERR_CAPACITY;
    }

    int rc = vl_upload_texture_slot(c, &c->textures[slot], w, h, fmt_code, gen_mips,
                                    mag_f, min_f, mip_f, addr_u, addr_v, pixels, pixel_len);
    if (rc != VL_VK_OK) return rc;
    *out_tex_id = slot;
    return VL_VK_OK;
}

int32_t vl_vk_destroy_texture(uint64_t handle, uint32_t tex_id) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (tex_id == 0 || tex_id > VL_MAX_TEXTURES || !c->textures[tex_id].in_use) {
        return VL_VK_ERR_INVALID_ARG;
    }
    g_vk.vkDeviceWaitIdle(c->device);
    vl_destroy_texture_slot(c, &c->textures[tex_id]);
    return VL_VK_OK;
}

static int vl_create_shadow_target(VLContext* c, uint32_t size) {
    vl_destroy_shadow_target(c);
    if (size < 64u || size > 4096u) size = VL_DEFAULT_SHADOW_SIZE;

    int rc = vl_create_image_2d(c, size, size, c->depth_format,
                                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_DEPTH_BIT,
                                &c->shadow_img, &c->shadow_mem, &c->shadow_view);
    if (rc != VL_VK_OK) return rc;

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
    if (g_vk.vkCreateSampler(c->device, &sci, NULL, &c->shadow_sampler) != VK_SUCCESS) {
        vl_destroy_shadow_target(c);
        return VL_VK_ERR_INTERNAL;
    }

    VkAttachmentDescription depth_att = {0};
    depth_att.format = c->depth_format;
    depth_att.samples = VK_SAMPLE_COUNT_1_BIT;
    depth_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth_att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth_att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depth_att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth_att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depth_att.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY;

    VkAttachmentReference depth_ref = { 0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATT };
    VkSubpassDescription sub = {0};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.pDepthStencilAttachment = &depth_ref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAG_TESTS_BIT;
    deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT;

    deps[1].srcSubpass = 0;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAG_TESTS_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci = {0};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1;
    rpci.pAttachments = &depth_att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2;
    rpci.pDependencies = deps;
    if (g_vk.vkCreateRenderPass(c->device, &rpci, NULL, &c->shadow_rp) != VK_SUCCESS) {
        vl_destroy_shadow_target(c);
        vl_set_err("shadow vkCreateRenderPass failed");
        return VL_VK_ERR_INTERNAL;
    }

    VkFramebufferCreateInfo fbci = {0};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = c->shadow_rp;
    fbci.attachmentCount = 1;
    fbci.pAttachments = &c->shadow_view;
    fbci.width = size;
    fbci.height = size;
    fbci.layers = 1;
    if (g_vk.vkCreateFramebuffer(c->device, &fbci, NULL, &c->shadow_fb) != VK_SUCCESS) {
        vl_destroy_shadow_target(c);
        vl_set_err("shadow vkCreateFramebuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    c->shadow_size = size;
    return VL_VK_OK;
}

int32_t vl_vk_set_p2_pipelines(uint64_t handle,
                               const uint8_t* shadow_v_spv, uint32_t shadow_v_len,
                               const uint8_t* pbr_v_spv, uint32_t pbr_v_len,
                               const uint8_t* pbr_f_spv, uint32_t pbr_f_len,
                               const uint8_t* spr_v_spv, uint32_t spr_v_len,
                               const uint8_t* spr_f_spv, uint32_t spr_f_len,
                               uint32_t shadow_size) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    g_vk.vkDeviceWaitIdle(c->device);

    int rc = vl_ensure_default_white_tex(c);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shadow_target(c, shadow_size ? shadow_size : VL_DEFAULT_SHADOW_SIZE);
    if (rc != VL_VK_OK) return rc;

    VkShaderModule nsv = 0, npv = 0, npf = 0, nspv = 0, nspf = 0;
    rc = vl_create_shader_mod(c->device, shadow_v_spv, shadow_v_len, &nsv);
    if (rc != VL_VK_OK) return rc;
    rc = vl_create_shader_mod(c->device, pbr_v_spv, pbr_v_len, &npv);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, nsv, NULL); return rc; }
    rc = vl_create_shader_mod(c->device, pbr_f_spv, pbr_f_len, &npf);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, nsv, NULL); g_vk.vkDestroyShaderModule(c->device, npv, NULL); return rc; }
    rc = vl_create_shader_mod(c->device, spr_v_spv, spr_v_len, &nspv);
    if (rc != VL_VK_OK) { g_vk.vkDestroyShaderModule(c->device, nsv, NULL); g_vk.vkDestroyShaderModule(c->device, npv, NULL); g_vk.vkDestroyShaderModule(c->device, npf, NULL); return rc; }
    rc = vl_create_shader_mod(c->device, spr_f_spv, spr_f_len, &nspf);
    if (rc != VL_VK_OK) {
        g_vk.vkDestroyShaderModule(c->device, nsv, NULL);
        g_vk.vkDestroyShaderModule(c->device, npv, NULL);
        g_vk.vkDestroyShaderModule(c->device, npf, NULL);
        g_vk.vkDestroyShaderModule(c->device, nspv, NULL);
        return rc;
    }

    if (!c->sh_dsl) {
        VkDescriptorSetLayout n_sh_dsl = 0, n_pbr_dsl = 0, n_spr_dsl = 0;
        VkDescriptorSet n_sh_ds = 0, n_pbr_ds = 0;
        VkPipelineLayout n_sh_l = 0, n_pbr_l = 0, n_spr_l = 0;

        VkDescriptorSetLayoutBinding sb = { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL };
        VkDescriptorSetLayoutCreateInfo sdslci = {0};
        sdslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        sdslci.bindingCount = 1; sdslci.pBindings = &sb;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &sdslci, NULL, &n_sh_dsl) != VK_SUCCESS) goto fail_p2;
        VkDescriptorSetAllocateInfo dsai = {0};
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = c->desc_pool; dsai.descriptorSetCount = 1; dsai.pSetLayouts = &n_sh_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &n_sh_ds) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
            goto fail_p2;
        }
        VkPipelineLayoutCreateInfo plci = {0};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1; plci.pSetLayouts = &n_sh_dsl;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &n_sh_l) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
            goto fail_p2;
        }

        VkDescriptorSetLayoutBinding pb[5] = {
            { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
            { 4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
        };
        VkDescriptorSetLayoutCreateInfo pdslci = {0};
        pdslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        pdslci.bindingCount = 5; pdslci.pBindings = pb;
        if (g_vk.vkCreateDescriptorSetLayout(c->device, &pdslci, NULL, &n_pbr_dsl) != VK_SUCCESS) {
            g_vk.vkDestroyPipelineLayout(c->device, n_sh_l, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
            goto fail_p2;
        }
        dsai.pSetLayouts = &n_pbr_dsl;
        if (g_vk.vkAllocateDescriptorSets(c->device, &dsai, &n_pbr_ds) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_pbr_dsl, NULL);
            g_vk.vkDestroyPipelineLayout(c->device, n_sh_l, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
            goto fail_p2;
        }
        plci.pSetLayouts = &n_pbr_dsl;
        if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &n_pbr_l) != VK_SUCCESS) {
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_pbr_dsl, NULL);
            g_vk.vkDestroyPipelineLayout(c->device, n_sh_l, NULL);
            g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
            goto fail_p2;
        }

        if (!c->spr_dsl) {
            VkDescriptorSetLayoutBinding spb = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL };
            VkDescriptorSetLayoutCreateInfo spdslci = {0};
            spdslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            spdslci.bindingCount = 1; spdslci.pBindings = &spb;
            if (g_vk.vkCreateDescriptorSetLayout(c->device, &spdslci, NULL, &n_spr_dsl) != VK_SUCCESS) {
                g_vk.vkDestroyPipelineLayout(c->device, n_pbr_l, NULL);
                g_vk.vkDestroyDescriptorSetLayout(c->device, n_pbr_dsl, NULL);
                g_vk.vkDestroyPipelineLayout(c->device, n_sh_l, NULL);
                g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
                goto fail_p2;
            }
            plci.pSetLayouts = &n_spr_dsl;
            if (g_vk.vkCreatePipelineLayout(c->device, &plci, NULL, &n_spr_l) != VK_SUCCESS) {
                g_vk.vkDestroyDescriptorSetLayout(c->device, n_spr_dsl, NULL);
                g_vk.vkDestroyPipelineLayout(c->device, n_pbr_l, NULL);
                g_vk.vkDestroyDescriptorSetLayout(c->device, n_pbr_dsl, NULL);
                g_vk.vkDestroyPipelineLayout(c->device, n_sh_l, NULL);
                g_vk.vkDestroyDescriptorSetLayout(c->device, n_sh_dsl, NULL);
                goto fail_p2;
            }
            c->spr_dsl = n_spr_dsl; c->spr_layout = n_spr_l;
        }

        c->sh_dsl = n_sh_dsl; c->sh_ds = n_sh_ds; c->sh_layout = n_sh_l;
        c->pbr_p2_dsl = n_pbr_dsl; c->pbr_p2_ds = n_pbr_ds; c->pbr_p2_layout = n_pbr_l;
    }

    if (c->sh_pipe)     { g_vk.vkDestroyPipeline(c->device, c->sh_pipe, NULL); c->sh_pipe = VK_NULL_HANDLE; }
    if (c->pbr_p2_pipe) { g_vk.vkDestroyPipeline(c->device, c->pbr_p2_pipe, NULL); c->pbr_p2_pipe = VK_NULL_HANDLE; }
    if (c->spr_pipe)    { g_vk.vkDestroyPipeline(c->device, c->spr_pipe, NULL); c->spr_pipe = VK_NULL_HANDLE; }
    if (c->sh_v_mod)     g_vk.vkDestroyShaderModule(c->device, c->sh_v_mod, NULL);
    if (c->pbr_p2_v_mod) g_vk.vkDestroyShaderModule(c->device, c->pbr_p2_v_mod, NULL);
    if (c->pbr_p2_f_mod) g_vk.vkDestroyShaderModule(c->device, c->pbr_p2_f_mod, NULL);
    if (c->spr_v_mod)    g_vk.vkDestroyShaderModule(c->device, c->spr_v_mod, NULL);
    if (c->spr_f_mod)    g_vk.vkDestroyShaderModule(c->device, c->spr_f_mod, NULL);

    c->sh_v_mod = nsv; c->pbr_p2_v_mod = npv; c->pbr_p2_f_mod = npf; c->spr_v_mod = nspv; c->spr_f_mod = nspf;

    /* Shadow depth-only pipeline */
    VkPipelineShaderStageCreateInfo sh_st = {0};
    sh_st.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    sh_st.stage = VK_SHADER_STAGE_VERTEX_BIT; sh_st.module = c->sh_v_mod; sh_st.pName = "main";
    VkVertexInputBindingDescription b3d = { 0, VL_VERTEX3D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription a_pos = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 };
    VkPipelineVertexInputStateCreateInfo vi_sh = {0};
    vi_sh.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi_sh.vertexBindingDescriptionCount = 1; vi_sh.pVertexBindingDescriptions = &b3d;
    vi_sh.vertexAttributeDescriptionCount = 1; vi_sh.pVertexAttributeDescriptions = &a_pos;
    VkPipelineInputAssemblyStateCreateInfo ia = {0};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CI;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {0};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CI;
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs_sh = {0};
    rs_sh.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CI;
    rs_sh.polygonMode = VK_POLYGON_MODE_FILL; rs_sh.cullMode = VK_CULL_MODE_NONE;
    rs_sh.depthBiasEnable = VK_TRUE; rs_sh.depthBiasConstantFactor = 1.25f; rs_sh.depthBiasSlopeFactor = 1.75f;
    rs_sh.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {0};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CI;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds_on = {0};
    ds_on.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    ds_on.depthTestEnable = VK_TRUE; ds_on.depthWriteEnable = VK_TRUE; ds_on.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    uint32_t dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn = {0};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CI;
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci = {0};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 1; gpci.pStages = &sh_st;
    gpci.pVertexInputState = &vi_sh; gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp; gpci.pRasterizationState = &rs_sh;
    gpci.pMultisampleState = &ms; gpci.pDepthStencilState = &ds_on;
    gpci.pDynamicState = &dyn; gpci.layout = c->sh_layout; gpci.renderPass = c->shadow_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &c->sh_pipe) != VK_SUCCESS) {
        vl_set_err("shadow pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }

    /* Textured PBR 3D pipeline */
    VkPipelineShaderStageCreateInfo pbr_st[2];
    memset(pbr_st, 0, sizeof(pbr_st));
    pbr_st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pbr_st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; pbr_st[0].module = c->pbr_p2_v_mod; pbr_st[0].pName = "main";
    pbr_st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pbr_st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; pbr_st[1].module = c->pbr_p2_f_mod; pbr_st[1].pName = "main";
    VkVertexInputAttributeDescription a3d[4] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT,    0 },
        { 1, 0, VK_FORMAT_R32G32B32_SFLOAT,   12 },
        { 2, 0, VK_FORMAT_R32G32_SFLOAT,      24 },
        { 3, 0, VK_FORMAT_R32G32B32A32_SFLOAT,32 },
    };
    VkPipelineVertexInputStateCreateInfo vi3d = {0};
    vi3d.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi3d.vertexBindingDescriptionCount = 1; vi3d.pVertexBindingDescriptions = &b3d;
    vi3d.vertexAttributeDescriptionCount = 4; vi3d.pVertexAttributeDescriptions = a3d;
    VkPipelineRasterizationStateCreateInfo rs_main = rs_sh;
    rs_main.depthBiasEnable = VK_FALSE;
    VkPipelineColorBlendAttachmentState cba_opaque = {0};
    cba_opaque.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb_opaque = {0};
    cb_opaque.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb_opaque.attachmentCount = 1; cb_opaque.pAttachments = &cba_opaque;

    gpci.stageCount = 2; gpci.pStages = pbr_st;
    gpci.pVertexInputState = &vi3d; gpci.pRasterizationState = &rs_main;
    gpci.pColorBlendState = &cb_opaque; gpci.layout = c->pbr_p2_layout; gpci.renderPass = c->offscreen_rp;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &c->pbr_p2_pipe) != VK_SUCCESS) {
        vl_set_err("textured PBR pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }

    /* Textured 2D sprite pipeline (alpha-blended) */
    VkPipelineShaderStageCreateInfo spr_st[2];
    memset(spr_st, 0, sizeof(spr_st));
    spr_st[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    spr_st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; spr_st[0].module = c->spr_v_mod; spr_st[0].pName = "main";
    spr_st[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    spr_st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; spr_st[1].module = c->spr_f_mod; spr_st[1].pName = "main";
    VkVertexInputBindingDescription b2d = { 0, VL_VERTEX2D_STRIDE, VK_VERTEX_INPUT_RATE_VERTEX };
    VkVertexInputAttributeDescription a2d[3] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT,       0 },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT,       8 },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT,16 },
    };
    VkPipelineVertexInputStateCreateInfo vi2d = {0};
    vi2d.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CI;
    vi2d.vertexBindingDescriptionCount = 1; vi2d.pVertexBindingDescriptions = &b2d;
    vi2d.vertexAttributeDescriptionCount = 3; vi2d.pVertexAttributeDescriptions = a2d;
    VkPipelineDepthStencilStateCreateInfo ds_off = {0};
    ds_off.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CI;
    VkPipelineColorBlendAttachmentState cba_alpha = {0};
    cba_alpha.blendEnable = VK_TRUE;
    cba_alpha.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    cba_alpha.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba_alpha.colorBlendOp = VK_BLEND_OP_ADD;
    cba_alpha.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cba_alpha.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba_alpha.alphaBlendOp = VK_BLEND_OP_ADD;
    cba_alpha.colorWriteMask = VK_COLOR_COMPONENT_RGBA;
    VkPipelineColorBlendStateCreateInfo cb_alpha = {0};
    cb_alpha.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CI;
    cb_alpha.attachmentCount = 1; cb_alpha.pAttachments = &cba_alpha;

    gpci.pStages = spr_st; gpci.pVertexInputState = &vi2d;
    gpci.pDepthStencilState = &ds_off; gpci.pColorBlendState = &cb_alpha;
    gpci.layout = c->spr_layout;
    if (g_vk.vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &gpci, NULL, &c->spr_pipe) != VK_SUCCESS) {
        vl_set_err("textured sprite pipeline creation failed");
        return VL_VK_ERR_PIPELINE;
    }

    for (uint32_t i = 0; i <= VL_MAX_TEXTURES; i++) {
        if (c->textures[i].in_use) vl_update_sprite_ds(c, &c->textures[i]);
    }
    c->has_p2_pipelines = 1;
    return VL_VK_OK;

fail_p2:
    g_vk.vkDestroyShaderModule(c->device, nsv, NULL);
    g_vk.vkDestroyShaderModule(c->device, npv, NULL);
    g_vk.vkDestroyShaderModule(c->device, npf, NULL);
    g_vk.vkDestroyShaderModule(c->device, nspv, NULL);
    g_vk.vkDestroyShaderModule(c->device, nspf, NULL);
    vl_set_err("failed allocating P2 descriptor/pipeline layouts");
    return VL_VK_ERR_PIPELINE;
}

int32_t vl_vk_render_frame_p2(uint64_t handle,
                              const float* clear_rgba4,
                              const uint8_t* uniforms, uint32_t uniforms_len,
                              const uint8_t* shadow_ubo, uint32_t shadow_ubo_len,
                              const uint8_t* v3d, uint32_t v3d_bytes,
                              const uint32_t* i3d, uint32_t i3d_count,
                              const VLDrawRange* d3d, uint32_t d3d_count,
                              uint32_t albedo_tex_id, uint32_t mr_tex_id,
                              const uint8_t* v2d, uint32_t v2d_bytes,
                              const uint32_t* i2d, uint32_t i2d_count,
                              const VLSpriteDraw* spr_draws, uint32_t spr_draw_count,
                              uint8_t* out_rgba, uint32_t out_rgba_len,
                              VLRenderStats* out_stats) {
    VLContext* c = vl_get_ctx(handle);
    if (!c) return VL_VK_ERR_INVALID_HANDLE;
    if (!c->has_p2_pipelines) {
        vl_set_err("P2 pipelines not configured");
        return VL_VK_ERR_PIPELINE;
    }
    uint64_t expected = (uint64_t)c->width * (uint64_t)c->height * 4ULL;
    if (!out_rgba || expected > (uint64_t)INT32_MAX || (uint64_t)out_rgba_len < expected) {
        vl_set_err("out_rgba buffer too small or null");
        return VL_VK_ERR_INVALID_ARG;
    }
    if ((spr_draw_count > 0 && !spr_draws) || (uniforms_len > 0 && !uniforms) ||
        (shadow_ubo_len > 0 && !shadow_ubo)) {
        vl_set_err("null P2 draw/uniform buffer with nonzero count");
        return VL_VK_ERR_INVALID_ARG;
    }
    int pvrc = vl_validate_draw_inputs(VL_VERTEX3D_STRIDE, v3d, v3d_bytes, i3d, i3d_count, d3d, d3d_count);
    if (pvrc != VL_VK_OK) return pvrc;
    if (v2d_bytes > 0 || i2d_count > 0) {
        pvrc = vl_validate_draw_inputs(VL_VERTEX2D_STRIDE, v2d, v2d_bytes, i2d, i2d_count, NULL, 0);
        if (pvrc != VL_VK_OK) return pvrc;
    }

    uint64_t t0 = vl_now_us();
    VLRenderStats stats = {0};
    VkDeviceSize zero = 0;

    int do_3d = (v3d && v3d_bytes >= VL_VERTEX3D_STRIDE && i3d && i3d_count > 0);
    int do_spr = (v2d && v2d_bytes >= VL_VERTEX2D_STRIDE && i2d && i2d_count > 0 && spr_draws && spr_draw_count > 0);

    if (do_3d) {
        if (!uniforms || uniforms_len < 176 || !shadow_ubo || shadow_ubo_len < 80) {
            vl_set_err("P2 3D draw requires 176B scene UBO and 80B shadow UBO");
            return VL_VK_ERR_INVALID_ARG;
        }
        int rc = vl_ensure_buffer(c, &c->ubo_buf, uniforms_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->ubo_buf.mapped, uniforms, uniforms_len);
        rc = vl_ensure_buffer(c, &c->shadow_ubo_buf, shadow_ubo_len, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->shadow_ubo_buf.mapped, shadow_ubo, shadow_ubo_len);
        rc = vl_ensure_buffer(c, &c->v3d_buf, v3d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->v3d_buf.mapped, v3d, v3d_bytes);
        VkDeviceSize ib = (VkDeviceSize)i3d_count * 4ULL;
        rc = vl_ensure_buffer(c, &c->i3d_buf, ib, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->i3d_buf.mapped, i3d, (size_t)ib);

        /* Bind shadow UBO (0:0) */
        VkDescriptorBufferInfo sh_bi = { c->shadow_ubo_buf.buf, 0, shadow_ubo_len };
        VkWriteDescriptorSet sw = {0};
        sw.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        sw.dstSet = c->sh_ds; sw.dstBinding = 0; sw.descriptorCount = 1;
        sw.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; sw.pBufferInfo = &sh_bi;
        g_vk.vkUpdateDescriptorSets(c->device, 1, &sw, 0, NULL);

        /* Bind PBR P2 descriptor set (0:0..0:4) */
        VLTexture* atex = (albedo_tex_id <= VL_MAX_TEXTURES && c->textures[albedo_tex_id].in_use)
                          ? &c->textures[albedo_tex_id] : &c->textures[0];
        VLTexture* mtex = (mr_tex_id <= VL_MAX_TEXTURES && c->textures[mr_tex_id].in_use)
                          ? &c->textures[mr_tex_id] : &c->textures[0];
        VkDescriptorBufferInfo u_bi = { c->ubo_buf.buf, 0, uniforms_len };
        VkDescriptorImageInfo a_ii = { atex->sampler, atex->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
        VkDescriptorImageInfo m_ii = { mtex->sampler, mtex->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
        VkDescriptorImageInfo s_ii = { c->shadow_sampler, c->shadow_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY };
        VkWriteDescriptorSet pw[5];
        memset(pw, 0, sizeof(pw));
        pw[0].sType = pw[1].sType = pw[2].sType = pw[3].sType = pw[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        pw[0].dstSet = pw[1].dstSet = pw[2].dstSet = pw[3].dstSet = pw[4].dstSet = c->pbr_p2_ds;
        pw[0].descriptorCount = pw[1].descriptorCount = pw[2].descriptorCount = pw[3].descriptorCount = pw[4].descriptorCount = 1;
        pw[0].dstBinding = 0; pw[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pw[0].pBufferInfo = &u_bi;
        pw[1].dstBinding = 1; pw[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; pw[1].pBufferInfo = &sh_bi;
        pw[2].dstBinding = 2; pw[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pw[2].pImageInfo = &a_ii;
        pw[3].dstBinding = 3; pw[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pw[3].pImageInfo = &m_ii;
        pw[4].dstBinding = 4; pw[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; pw[4].pImageInfo = &s_ii;
        g_vk.vkUpdateDescriptorSets(c->device, 5, pw, 0, NULL);
    }

    if (do_spr) {
        int rc = vl_ensure_buffer(c, &c->v2d_buf, v2d_bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->v2d_buf.mapped, v2d, v2d_bytes);
        VkDeviceSize ib = (VkDeviceSize)i2d_count * 4ULL;
        rc = vl_ensure_buffer(c, &c->i2d_buf, ib, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        if (rc != VL_VK_OK) return rc;
        memcpy(c->i2d_buf.mapped, i2d, (size_t)ib);
    }

    g_vk.vkResetCommandBuffer(c->cmd_buf, 0);
    VkCommandBufferBeginInfo cbbi = {0};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cbbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME;
    if (g_vk.vkBeginCommandBuffer(c->cmd_buf, &cbbi) != VK_SUCCESS) {
        vl_set_err("P2 frame vkBeginCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }

    /* Pass 1: Shadow map depth pass */
    {
        VkClearValue scv = {0};
        scv.depthStencil.depth = 1.0f;
        VkRenderPassBeginInfo srpbi = {0};
        srpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        srpbi.renderPass = c->shadow_rp;
        srpbi.framebuffer = c->shadow_fb;
        srpbi.renderArea.extent.width = c->shadow_size;
        srpbi.renderArea.extent.height = c->shadow_size;
        srpbi.clearValueCount = 1;
        srpbi.pClearValues = &scv;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &srpbi, 0);

        VkViewport svp = { 0.0f, 0.0f, (float)c->shadow_size, (float)c->shadow_size, 0.0f, 1.0f };
        VkRect2D ssc = { {0, 0}, {c->shadow_size, c->shadow_size} };
        g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &svp);
        g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &ssc);

        if (do_3d) {
            uint32_t vcount = v3d_bytes / VL_VERTEX3D_STRIDE;
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->sh_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->sh_layout, 0, 1, &c->sh_ds, 0, NULL);
            g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
            g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
            if (d3d && d3d_count > 0) {
                for (uint32_t i = 0; i < d3d_count; i++) {
                    VLDrawRange d = d3d[i];
                    if (d.index_count == 0 || (uint64_t)d.first_index + d.index_count > i3d_count) continue;
                    if (d.vertex_offset < 0 || (uint32_t)d.vertex_offset >= vcount) continue;
                    g_vk.vkCmdDrawIndexed(c->cmd_buf, d.index_count, 1, d.first_index, d.vertex_offset, 0);
                }
            } else {
                g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
            }
        }
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
    }

    /* Pass 2: Textured PBR 3D + Textured 2D Sprites with Scissor */
    {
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
        rpbi.clearValueCount = 2;
        rpbi.pClearValues = clears;
        g_vk.vkCmdBeginRenderPass(c->cmd_buf, &rpbi, 0);

        VkViewport vp = { 0.0f, 0.0f, (float)c->width, (float)c->height, 0.0f, 1.0f };
        VkRect2D full_sc = { {0, 0}, {c->width, c->height} };
        g_vk.vkCmdSetViewport(c->cmd_buf, 0, 1, &vp);
        g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &full_sc);

        if (do_3d) {
            uint32_t vcount = v3d_bytes / VL_VERTEX3D_STRIDE;
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->pbr_p2_pipe);
            g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->pbr_p2_layout, 0, 1, &c->pbr_p2_ds, 0, NULL);
            g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v3d_buf.buf, &zero);
            g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i3d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
            if (d3d && d3d_count > 0) {
                for (uint32_t i = 0; i < d3d_count; i++) {
                    VLDrawRange d = d3d[i];
                    if (d.index_count == 0 || (uint64_t)d.first_index + d.index_count > i3d_count) continue;
                    if (d.vertex_offset < 0 || (uint32_t)d.vertex_offset >= vcount) continue;
                    g_vk.vkCmdDrawIndexed(c->cmd_buf, d.index_count, 1, d.first_index, d.vertex_offset, 0);
                    stats.triangles += d.index_count / 3u;
                    stats.draw_calls += 1u;
                }
            } else {
                g_vk.vkCmdDrawIndexed(c->cmd_buf, i3d_count, 1, 0, 0, 0);
                stats.triangles += i3d_count / 3u;
                stats.draw_calls += 1u;
            }
            stats.vertices_3d = vcount;
        }

        if (do_spr) {
            uint32_t vcount = v2d_bytes / VL_VERTEX2D_STRIDE;
            g_vk.vkCmdBindPipeline(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->spr_pipe);
            g_vk.vkCmdBindVertexBuffers(c->cmd_buf, 0, 1, &c->v2d_buf.buf, &zero);
            g_vk.vkCmdBindIndexBuffer(c->cmd_buf, c->i2d_buf.buf, 0, VK_INDEX_TYPE_UINT32);
            for (uint32_t i = 0; i < spr_draw_count; i++) {
                VLSpriteDraw sd = spr_draws[i];
                if (sd.index_count == 0 || (uint64_t)sd.index_offset + sd.index_count > i2d_count) continue;
                VLTexture* st = (sd.tex_id <= VL_MAX_TEXTURES && c->textures[sd.tex_id].in_use)
                                ? &c->textures[sd.tex_id] : &c->textures[0];
                if (!st->sprite_ds) continue;
                VkRect2D sc = full_sc;
                if (sd.has_scissor) {
                    uint32_t sx = sd.sx < c->width ? sd.sx : c->width;
                    uint32_t sy = sd.sy < c->height ? sd.sy : c->height;
                    uint32_t sw = ((uint64_t)sx + (uint64_t)sd.sw <= (uint64_t)c->width) ? sd.sw : (c->width - sx);
                    uint32_t sh = ((uint64_t)sy + (uint64_t)sd.sh <= (uint64_t)c->height) ? sd.sh : (c->height - sy);
                    sc.offset.x = (int32_t)sx;
                    sc.offset.y = (int32_t)sy;
                    sc.extent.width = sw;
                    sc.extent.height = sh;
                }
                g_vk.vkCmdSetScissor(c->cmd_buf, 0, 1, &sc);
                g_vk.vkCmdBindDescriptorSets(c->cmd_buf, VK_PIPELINE_BIND_POINT_GRAPHICS, c->spr_layout, 0, 1, &st->sprite_ds, 0, NULL);
                g_vk.vkCmdDrawIndexed(c->cmd_buf, sd.index_count, 1, sd.index_offset, 0, 0);
                stats.triangles += sd.index_count / 3u;
                stats.draw_calls += 1u;
            }
            stats.vertices_2d = vcount;
        }
        g_vk.vkCmdEndRenderPass(c->cmd_buf);
    }

    /* Readback color image */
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
    bar.subresourceRange.levelCount = 1;
    bar.subresourceRange.layerCount = 1;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bar);
    VkBufferImageCopy region = {0};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent.width = c->width;
    region.imageExtent.height = c->height;
    region.imageExtent.depth = 1;
    g_vk.vkCmdCopyImageToBuffer(c->cmd_buf, c->color_img, VK_IMAGE_LAYOUT_TRANSFER_SRC,
                                c->readback_buf.buf, 1, &region);
    VkMemoryBarrier hbar = {0};
    hbar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    hbar.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    hbar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    g_vk.vkCmdPipelineBarrier(c->cmd_buf, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &hbar, 0, NULL, 0, NULL);

    if (g_vk.vkEndCommandBuffer(c->cmd_buf) != VK_SUCCESS) {
        vl_set_err("P2 frame vkEndCommandBuffer failed");
        return VL_VK_ERR_INTERNAL;
    }
    g_vk.vkResetFences(c->device, 1, &c->fence);
    VkSubmitInfo si = {0};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c->cmd_buf;
    if (g_vk.vkQueueSubmit(c->queue, 1, &si, c->fence) != VK_SUCCESS ||
        g_vk.vkWaitForFences(c->device, 1, &c->fence, VK_TRUE, 5000000000ULL) != VK_SUCCESS) {
        vl_set_err("P2 frame submit/wait failed");
        return VL_VK_ERR_DEVICE_LOST;
    }
    memcpy(out_rgba, c->readback_buf.mapped, (size_t)expected);
    stats.gpu_time_us = vl_now_us() - t0;
    if (out_stats) *out_stats = stats;
    return VL_VK_OK;
}

#include "vl_vulkan_p34.inc"
#include "vl_vulkan_r2.inc"
#include "vl_vulkan_mote.inc"
#include "vl_vulkan_rt.inc"
#include "vl_vulkan_rt_pathtracer.inc"
#include "vl_vulkan_bloodtide.inc"

#include "vl_vulkan_aether.inc"
#include "vl_vulkan_svg3d.inc"
#include "vl_vulkan_solaris.inc"
#include "vl_vulkan_custom_material.inc"
#include "vl_vulkan_aaa_pipeline.inc"
#include "vl_vulkan_scene_graph.inc"
