/* Interposed Vulkan tests (linked with -rdynamic).
 * Usage: test_interpose FONT.ttf [LAVAPIPE_LIBRARY] */
#include "interpose.h"
#include "../src/backend.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct listed {
    bool real;
    VkPhysicalDeviceType type;
    uint32_t api;
    uint32_t max_viewport;
    bool backed_by_real;
    const char *name;
} listed;

typedef struct list {
    const char *name;
    bool cpu;
    int count;
    listed devices[12];
} list;

#define REAL_AS(t) {.real = true, .type = VK_PHYSICAL_DEVICE_TYPE_##t, .api = VK_API_VERSION_1_3}
#define NAMED(t, v) {.type = VK_PHYSICAL_DEVICE_TYPE_##t, .api = (v)}

static const list LISTS[] = {
    {"integrated-before-cpu", false, 2, {REAL_AS(INTEGRATED_GPU), NAMED(CPU, VK_API_VERSION_1_3)}},
    {"integrated-before-discrete-below-1.3",
     false,
     2,
     {NAMED(DISCRETE_GPU, VK_API_VERSION_1_2), REAL_AS(INTEGRATED_GPU)}},
    {"virtual-before-cpu",
     false,
     3,
     {NAMED(CPU, VK_API_VERSION_1_3), REAL_AS(VIRTUAL_GPU), NAMED(CPU, VK_API_VERSION_1_3)}},
    {"discrete-before-integrated",
     false,
     3,
     {NAMED(INTEGRATED_GPU, VK_API_VERSION_1_3), REAL_AS(DISCRETE_GPU), NAMED(VIRTUAL_GPU, VK_API_VERSION_1_3)}},
    {"cpu-asked-for", true, 2, {NAMED(DISCRETE_GPU, VK_API_VERSION_1_3), REAL_AS(CPU)}},
};

static const list *active_list = NULL;
static VkPhysicalDevice real_device = VK_NULL_HANDLE;
static char fake_handles[12];
static bool incomplete_devices_once;
static VkResult fail_create_image = VK_SUCCESS;
static uint32_t fail_create_image_width;
static bool drop_list_on_image_fail;
static uint32_t image_side_limit;
static const char *image_side_limit_name;
static uint32_t image_side_limit_for_name;
static uint32_t track_create_image_width;
static uint32_t track_create_image_height;
static atomic_uint tracked_image_creates;
static bool fake_timestamp_wrap;
static uint32_t wrapped_queries_seen;
static bool track_desc_pool;
static uint32_t desc_pool_calls;
static uint32_t last_pool_max_sets;
static uint32_t last_pool_sampled_images;
static bool hide_bindless;
static bool hide_dual_src_blend;
static VkDeviceSize fake_max_buffer_size;
static uint32_t fake_max_storage_range;
static const char *storage_range_limit_name;
static uint32_t storage_range_limit_for_name;
static bool track_material_desc_writes;
static uint32_t material_desc_writes;
static VkDeviceSize last_material_desc_range;
static VkDeviceSize max_buffer_created;
static VkDeviceSize fail_buffer_above;
static uint32_t buffer_create_failures;
static VkPhysicalDevice fail_pipe_physical;
static VkDevice fail_pipe_device;
static const char *fail_pipe_entry;
static int fail_pipe_blend; /* 0: any, 1: OVER, 2: PUNCH */
static atomic_uint fail_pipe_hits;

enum { LAYOUT_AUDIT_CAP = 256 };
static pthread_mutex_t layout_audit_lock = PTHREAD_MUTEX_INITIALIZER;
static bool audit_pipeline_layouts;
static struct {
    VkDevice device;
    VkShaderModule module;
    uint32_t required_sets;
} audited_modules[LAYOUT_AUDIT_CAP];
static struct {
    VkDevice device;
    VkPipelineLayout layout;
    uint32_t set_count;
} audited_layouts[LAYOUT_AUDIT_CAP];
static uint32_t audited_pipelines_checked;
static uint32_t audited_layout_failures;

static uint32_t spirv_required_descriptor_sets(const uint32_t *words, size_t code_size) {
    if (words == NULL || code_size < 20 || (code_size & 3u) != 0) {
        return 0;
    }
    size_t count = code_size / 4u;
    if (words[0] != 0x07230203u) {
        return 0;
    }
    bool has_set = false;
    uint32_t max_set = 0;
    for (size_t i = 5; i < count;) {
        uint32_t header = words[i];
        uint32_t wc = header >> 16;
        uint32_t op = header & 0xffffu;
        if (wc == 0 || i + wc > count) {
            break;
        }
        /* SpvOpDecorate (71) <Target> SpvDecorationDescriptorSet (34) <Set> */
        if (op == 71u && wc >= 4u && words[i + 2] == 34u) {
            uint32_t set = words[i + 3];
            if (!has_set || set > max_set) {
                max_set = set;
                has_set = true;
            }
        }
        i += wc;
    }
    return has_set ? max_set + 1u : 0u;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateShaderModule(VkDevice device, const VkShaderModuleCreateInfo *info,
                                                    const VkAllocationCallbacks *allocator, VkShaderModule *out) {
    VkResult r = REAL(vkCreateShaderModule)(device, info, allocator, out);
    if (r == VK_SUCCESS && out != NULL && *out != VK_NULL_HANDLE && info != NULL) {
        uint32_t req = spirv_required_descriptor_sets(info->pCode, info->codeSize);
        pthread_mutex_lock(&layout_audit_lock);
        if (audit_pipeline_layouts) {
            bool stored = false;
            for (int i = 0; i < LAYOUT_AUDIT_CAP; i++) {
                if (audited_modules[i].module == VK_NULL_HANDLE ||
                    (audited_modules[i].device == device && audited_modules[i].module == *out)) {
                    audited_modules[i].device = device;
                    audited_modules[i].module = *out;
                    audited_modules[i].required_sets = req;
                    stored = true;
                    break;
                }
            }
            assert(stored);
        }
        pthread_mutex_unlock(&layout_audit_lock);
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyShaderModule(VkDevice device, VkShaderModule module,
                                                 const VkAllocationCallbacks *allocator) {
    if (module != VK_NULL_HANDLE) {
        pthread_mutex_lock(&layout_audit_lock);
        for (int i = 0; i < LAYOUT_AUDIT_CAP; i++) {
            if (audited_modules[i].device == device && audited_modules[i].module == module) {
                audited_modules[i].device = VK_NULL_HANDLE;
                audited_modules[i].module = VK_NULL_HANDLE;
                audited_modules[i].required_sets = 0;
            }
        }
        pthread_mutex_unlock(&layout_audit_lock);
    }
    REAL(vkDestroyShaderModule)(device, module, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreatePipelineLayout(VkDevice device, const VkPipelineLayoutCreateInfo *info,
                                                      const VkAllocationCallbacks *allocator,
                                                      VkPipelineLayout *out) {
    VkResult r = REAL(vkCreatePipelineLayout)(device, info, allocator, out);
    if (r == VK_SUCCESS && out != NULL && *out != VK_NULL_HANDLE && info != NULL) {
        pthread_mutex_lock(&layout_audit_lock);
        if (audit_pipeline_layouts) {
            bool stored = false;
            for (int i = 0; i < LAYOUT_AUDIT_CAP; i++) {
                if (audited_layouts[i].layout == VK_NULL_HANDLE ||
                    (audited_layouts[i].device == device && audited_layouts[i].layout == *out)) {
                    audited_layouts[i].device = device;
                    audited_layouts[i].layout = *out;
                    audited_layouts[i].set_count = info->setLayoutCount;
                    stored = true;
                    break;
                }
            }
            assert(stored);
        }
        pthread_mutex_unlock(&layout_audit_lock);
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyPipelineLayout(VkDevice device, VkPipelineLayout layout,
                                                   const VkAllocationCallbacks *allocator) {
    if (layout != VK_NULL_HANDLE) {
        pthread_mutex_lock(&layout_audit_lock);
        for (int i = 0; i < LAYOUT_AUDIT_CAP; i++) {
            if (audited_layouts[i].device == device && audited_layouts[i].layout == layout) {
                audited_layouts[i].device = VK_NULL_HANDLE;
                audited_layouts[i].layout = VK_NULL_HANDLE;
                audited_layouts[i].set_count = 0;
            }
        }
        pthread_mutex_unlock(&layout_audit_lock);
    }
    REAL(vkDestroyPipelineLayout)(device, layout, allocator);
}

#ifdef UMBER_TEST_WRAP_MALLOC
static atomic_size_t fail_calloc_elem_size;
static atomic_uint fail_calloc_count;
static atomic_uint arm_queue_family_calloc_fail;
static atomic_uint calloc_oom_hits;
#endif

static const listed *lookup_device(VkPhysicalDevice d);

static VkPhysicalDevice real_backing(VkPhysicalDevice d) {
    const listed *l = lookup_device(d);
    return l != NULL && l->backed_by_real ? real_device : d;
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateDeviceExtensionProperties(VkPhysicalDevice d, const char *layer,
                                                                    uint32_t *count, VkExtensionProperties *out) {
    return REAL(vkEnumerateDeviceExtensionProperties)(real_backing(d), layer, count, out);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(VkPhysicalDevice d, const VkDeviceCreateInfo *info,
                                              const VkAllocationCallbacks *allocator, VkDevice *out) {
    VkResult r = REAL(vkCreateDevice)(real_backing(d), info, allocator, out);
    if (r == VK_SUCCESS && fail_pipe_physical != VK_NULL_HANDLE && d == fail_pipe_physical) {
        fail_pipe_device = *out;
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyDevice(VkDevice device, const VkAllocationCallbacks *allocator) {
    if (device != VK_NULL_HANDLE && device == fail_pipe_device) {
        fail_pipe_device = VK_NULL_HANDLE;
    }
    REAL(vkDestroyDevice)(device, allocator);
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties2(VkPhysicalDevice d, VkPhysicalDeviceProperties2 *out) {
    REAL(vkGetPhysicalDeviceProperties2)(real_backing(d), out);
    if (fake_max_buffer_size == 0) {
        return;
    }
    for (VkBaseOutStructure *p = out->pNext; p != NULL; p = p->pNext) {
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES) {
            ((VkPhysicalDeviceMaintenance4Properties *)p)->maxBufferSize = fake_max_buffer_size;
        }
    }
}

VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFeatures2(VkPhysicalDevice d, VkPhysicalDeviceFeatures2 *out) {
    REAL(vkGetPhysicalDeviceFeatures2)(real_backing(d), out);
    if (hide_dual_src_blend) {
        out->features.dualSrcBlend = VK_FALSE;
    }
    if (!hide_bindless) {
        return;
    }
    for (VkBaseOutStructure *p = out->pNext; p != NULL; p = p->pNext) {
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES) {
            VkPhysicalDeviceDescriptorIndexingFeatures *idx = (VkPhysicalDeviceDescriptorIndexingFeatures *)p;
            idx->runtimeDescriptorArray = VK_FALSE;
            idx->shaderSampledImageArrayNonUniformIndexing = VK_FALSE;
            idx->descriptorBindingPartiallyBound = VK_FALSE;
            idx->descriptorBindingSampledImageUpdateAfterBind = VK_FALSE;
            idx->descriptorBindingUpdateUnusedWhilePending = VK_FALSE;
        }
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateDescriptorPool(VkDevice device, const VkDescriptorPoolCreateInfo *info,
                                                      const VkAllocationCallbacks *allocator, VkDescriptorPool *out) {
    if (track_desc_pool) {
        desc_pool_calls++;
        last_pool_max_sets = info->maxSets;
        last_pool_sampled_images = 0;
        for (uint32_t i = 0; i < info->poolSizeCount; i++) {
            if (info->pPoolSizes[i].type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) {
                last_pool_sampled_images += info->pPoolSizes[i].descriptorCount;
            }
        }
    }
    return REAL(vkCreateDescriptorPool)(device, info, allocator, out);
}

static const listed *lookup_device(VkPhysicalDevice d) {
    if (active_list == NULL) {
        return NULL;
    }
    for (int i = 0; i < active_list->count; i++) {
        if (active_list->devices[i].real ? d == real_device : d == (VkPhysicalDevice)&fake_handles[i]) {
            return &active_list->devices[i];
        }
    }
    return NULL;
}

VkResult vkEnumeratePhysicalDevices(VkInstance instance, uint32_t *count, VkPhysicalDevice *out) {
    if (active_list == NULL) {
        return REAL(vkEnumeratePhysicalDevices)(instance, count, out);
    }
    uint32_t one = 1;
    VkResult r = REAL(vkEnumeratePhysicalDevices)(instance, &one, &real_device);
    if (r != VK_SUCCESS && r != VK_INCOMPLETE) {
        return r;
    }
    if (out == NULL) {
        *count = incomplete_devices_once && active_list->count > 8 ? 8u : (uint32_t)active_list->count;
        return VK_SUCCESS;
    }
    if (incomplete_devices_once && active_list->count > 8) {
        incomplete_devices_once = false;
        uint32_t n = *count < 8u ? *count : 8u;
        for (uint32_t i = 0; i < n; i++) {
            out[i] = active_list->devices[i].real ? real_device : (VkPhysicalDevice)&fake_handles[i];
        }
        *count = n;
        return VK_INCOMPLETE;
    }
    uint32_t n = *count < (uint32_t)active_list->count ? *count : (uint32_t)active_list->count;
    for (uint32_t i = 0; i < n; i++) {
        out[i] = active_list->devices[i].real ? real_device : (VkPhysicalDevice)&fake_handles[i];
    }
    *count = n;
    return n < (uint32_t)active_list->count ? VK_INCOMPLETE : VK_SUCCESS;
}

void vkGetPhysicalDeviceProperties(VkPhysicalDevice d, VkPhysicalDeviceProperties *p) {
    const listed *l = lookup_device(d);
    if (l == NULL || l->real || l->backed_by_real) {
        REAL(vkGetPhysicalDeviceProperties)(l != NULL && l->backed_by_real ? real_device : d, p);
        if (l != NULL && l->api != 0 && l->api < VK_API_VERSION_1_3 && l->api < p->apiVersion) {
            p->apiVersion = l->api;
        }
    } else {
        *p = (VkPhysicalDeviceProperties){.apiVersion = l->api};
    }
    if (l != NULL && l->max_viewport != 0) {
        p->limits.maxImageDimension2D = 16384;
        p->limits.maxViewportDimensions[0] = l->max_viewport;
        p->limits.maxViewportDimensions[1] = l->max_viewport;
        p->limits.maxFramebufferWidth = 16384;
        p->limits.maxFramebufferHeight = 16384;
    }
    if (l != NULL && image_side_limit_for_name != 0 && image_side_limit_name != NULL && l->name != NULL &&
        strcmp(l->name, image_side_limit_name) == 0) {
        p->limits.maxImageDimension2D = image_side_limit_for_name;
    }
    if (image_side_limit != 0) {
        p->limits.maxImageDimension2D = image_side_limit;
    }
    if (fake_timestamp_wrap) {
        p->limits.timestampPeriod = 10.0f;
    }
    if (l != NULL && storage_range_limit_for_name != 0 && storage_range_limit_name != NULL && l->name != NULL &&
        strcmp(l->name, storage_range_limit_name) == 0) {
        p->limits.maxStorageBufferRange = storage_range_limit_for_name;
    }
    if (fake_max_storage_range != 0) {
        p->limits.maxStorageBufferRange = fake_max_storage_range;
    }
    if (l == NULL) {
        return;
    }
    p->deviceType = l->type;
    snprintf(p->deviceName, sizeof p->deviceName, "%s",
             l->name != NULL ? l->name : (l->real ? "ranked-real-device" : "ranked-fake-device"));
}

static int fake_memory_mode; /* 0: off, 1: rebar last (idx 3), 2: rebar first (idx 1) */
static bool fail_rebar_alloc;
static VkBufferUsageFlags last_buffer_usage;
static uint32_t storage_mem_type;
static uint32_t transfer_src_mem_type;
static uint32_t transfer_dst_mem_type;
static uint32_t rebar_oom_hits;

void vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice d, VkPhysicalDeviceMemoryProperties *m) {
    if (fake_memory_mode == 1) {
        *m = (VkPhysicalDeviceMemoryProperties){
            .memoryTypeCount = 4,
            .memoryTypes =
                {
                    {VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0},
                    {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 1},
                    {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                         VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
                     1},
                    {VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     0},
                },
            .memoryHeapCount = 2,
            .memoryHeaps = {{256ull << 20, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT}, {1024ull << 20, 0}},
        };
        return;
    }
    if (fake_memory_mode == 2) {
        *m = (VkPhysicalDeviceMemoryProperties){
            .memoryTypeCount = 4,
            .memoryTypes =
                {
                    {VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0},
                    {VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     0},
                    {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                         VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
                     1},
                    {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 1},
                },
            .memoryHeapCount = 2,
            .memoryHeaps = {{256ull << 20, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT}, {1024ull << 20, 0}},
        };
        return;
    }
    const listed *l = lookup_device(d);
    if (l == NULL || l->real || l->backed_by_real) {
        REAL(vkGetPhysicalDeviceMemoryProperties)(real_backing(d), m);
    } else {
        *m = (VkPhysicalDeviceMemoryProperties){0};
    }
}

VkResult vkCreateBuffer(VkDevice device, const VkBufferCreateInfo *info, const VkAllocationCallbacks *allocator,
                        VkBuffer *out) {
    if (fake_max_buffer_size != 0) {
        assert(info->size <= fake_max_buffer_size);
    }
    if (info->size > max_buffer_created) {
        max_buffer_created = info->size;
    }
    if (fail_buffer_above != 0 && info->size > fail_buffer_above) {
        buffer_create_failures++;
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    if (fake_memory_mode != 0) {
        last_buffer_usage = info->usage;
    }
    return REAL(vkCreateBuffer)(device, info, allocator, out);
}

void vkGetBufferMemoryRequirements(VkDevice device, VkBuffer buffer, VkMemoryRequirements *reqs) {
    REAL(vkGetBufferMemoryRequirements)(device, buffer, reqs);
    if (fake_memory_mode != 0) {
        reqs->memoryTypeBits = 0xFu;
    }
}

void vkGetImageMemoryRequirements2(VkDevice device, const VkImageMemoryRequirementsInfo2 *info,
                                   VkMemoryRequirements2 *reqs) {
    REAL(vkGetImageMemoryRequirements2)(device, info, reqs);
    if (fake_memory_mode != 0) {
        reqs->memoryRequirements.memoryTypeBits = 0x1u;
    }
}

void vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice d, uint32_t *count, VkQueueFamilyProperties *out) {
    const listed *l = lookup_device(d);
    if (l == NULL || l->real || l->backed_by_real) {
        REAL(vkGetPhysicalDeviceQueueFamilyProperties)(real_backing(d), count, out);
        if (fake_timestamp_wrap && out != NULL) {
            for (uint32_t i = 0; i < *count; i++) {
                if (out[i].timestampValidBits > 0) {
                    out[i].timestampValidBits = 36;
                }
            }
        }
#ifdef UMBER_TEST_WRAP_MALLOC
        if (out == NULL) {
            uint32_t armed = atomic_load(&arm_queue_family_calloc_fail);
            while (armed > 0 && !atomic_compare_exchange_weak(&arm_queue_family_calloc_fail, &armed, armed - 1)) {
            }
            if (armed > 0) {
                atomic_store(&fail_calloc_elem_size, sizeof(VkQueueFamilyProperties));
                atomic_store(&fail_calloc_count, 1);
            }
        }
#endif
    } else {
        *count = 0;
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetQueryPoolResults(VkDevice device, VkQueryPool queryPool, uint32_t firstQuery,
                                                     uint32_t queryCount, size_t dataSize, void *pData,
                                                     VkDeviceSize stride, VkQueryResultFlags flags) {
    VkResult r = REAL(vkGetQueryPoolResults)(device, queryPool, firstQuery, queryCount, dataSize, pData, stride, flags);
    if (fake_timestamp_wrap && r == VK_SUCCESS && (flags & VK_QUERY_RESULT_64_BIT) != 0 && pData != NULL &&
        stride >= sizeof(uint64_t)) {
        uint64_t mask = (UINT64_C(1) << 36) - 1u;
        uint64_t base = (UINT64_C(1) << 36) - 4u;
        for (uint32_t i = 0; i < queryCount; i++) {
            uint64_t v = (base + 4u * (uint64_t)(firstQuery + i)) & mask;
            memcpy((uint8_t *)pData + (size_t)i * (size_t)stride, &v, sizeof v);
        }
        wrapped_queries_seen = queryCount;
    }
    return r;
}

static bool track_elevation_resources;
static unsigned elevation_float_images, elevation_blits;

VKAPI_ATTR void VKAPI_CALL vkCmdBlitImage(VkCommandBuffer cmd, VkImage src, VkImageLayout src_layout, VkImage dst,
                                          VkImageLayout dst_layout, uint32_t count, const VkImageBlit *regions,
                                          VkFilter filter) {
    if (track_elevation_resources) {
        elevation_blits++;
    }
    REAL(vkCmdBlitImage)(cmd, src, src_layout, dst, dst_layout, count, regions, filter);
}

static bool track_lens_image_ops;
static uint32_t lens_image_creates;
static uint32_t lens_image_destroys;
static uint32_t lens_memory_allocs;
static bool track_rgba_image_ops;
static uint32_t rgba_image_creates;
static uint32_t rgba_image_destroys;

VkResult vkCreateImage(VkDevice d, const VkImageCreateInfo *info, const VkAllocationCallbacks *a, VkImage *image) {
    if (track_lens_image_ops && info->format == VK_FORMAT_R16G16B16A16_SFLOAT) {
        lens_image_creates++;
    }
    if (track_rgba_image_ops && info->format == VK_FORMAT_R8G8B8A8_UNORM &&
        (info->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        rgba_image_creates++;
    }
    if (track_elevation_resources && info->format == VK_FORMAT_R16G16B16A16_SFLOAT) {
        elevation_float_images++;
    }
    if ((track_create_image_width != 0 && info->extent.width == track_create_image_width) ||
        (track_create_image_height != 0 && info->extent.height == track_create_image_height)) {
        tracked_image_creates++;
    }
    if (fail_create_image_width != 0 && info->extent.width == fail_create_image_width) {
        fail_create_image_width = 0;
        if (drop_list_on_image_fail) {
            drop_list_on_image_fail = false;
            active_list = NULL;
        }
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    if (fail_create_image != VK_SUCCESS) {
        VkResult r = fail_create_image;
        fail_create_image = VK_SUCCESS;
        return r;
    }
    return REAL(vkCreateImage)(d, info, a, image);
}

void vkDestroyImage(VkDevice d, VkImage image, const VkAllocationCallbacks *a) {
    if (track_lens_image_ops && image != VK_NULL_HANDLE) {
        lens_image_destroys++;
    }
    if (track_rgba_image_ops && image != VK_NULL_HANDLE) {
        rgba_image_destroys++;
    }
    REAL(vkDestroyImage)(d, image, a);
}

static atomic_uint lens_pipelines;
static atomic_uint blur_pipe_attempts;
static atomic_uint glow_pipe_attempts;
static atomic_bool fail_blur;
static atomic_bool fail_blur_always;
static atomic_uint pipeline_cache_data_calls;
static atomic_bool track_pipeline_cache_data;
static atomic_bool fail_pipeline_cache_data_once;
static atomic_size_t last_cache_data_size;
static atomic_bool track_pipeline_cache_create;
static atomic_uint pipeline_cache_create_calls;
static atomic_size_t last_cache_initial_size;
static atomic_bool last_cache_had_initial_data;
static atomic_int fail_fsync_errno;
static atomic_int fail_excl_fsync_errno;
static atomic_bool track_fsync_inode;
static atomic_bool tracked_fsync_auto_excl;
static atomic_ullong tracked_fsync_dev;
static atomic_ullong tracked_fsync_ino;
static atomic_uint tracked_fsync_successes;
static atomic_uint tracked_fsync_failures;
static atomic_int fail_linkat_empty_errno;
static atomic_int fail_linkat_proc_errno;
static atomic_int fail_linkat_always_errno;
static atomic_uint linkat_total_calls;
static atomic_uint linkat_proc_calls;
static atomic_int tracked_excl_fd = -1;
static atomic_uint open_tmpfile_calls;
static atomic_int fail_tmpfile_always_errno;
static atomic_uint openat_excl_calls;
static atomic_uint tracked_unlink_calls;
static atomic_int fail_flock_always_errno;
static atomic_uint flock_calls;
static atomic_uint flock_busy_hits;
static atomic_bool fail_excl_write_armed;
static atomic_int fail_excl_write_errno;
static atomic_size_t fail_excl_write_after;
static atomic_bool excl_pause_armed;
static atomic_size_t excl_pause_after;
static pthread_mutex_t excl_pause_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t excl_pause_cond = PTHREAD_COND_INITIALIZER;
static bool excl_pause_hit;
static bool excl_pause_release;
static atomic_uint stamp_pipeline_cache_payload;
static pthread_mutex_t cache_capture_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t last_cache_data_bytes[65536];
static uint8_t last_cache_initial_bytes[65536];

#ifdef UMBER_TEST_WRAP_MALLOC
static atomic_size_t fail_malloc_exact_size;
static atomic_bool arm_malloc_fail_on_eexist;
static atomic_size_t fail_malloc_eexist_size;
static atomic_bool arm_malloc_fail_on_link_fallback;
static atomic_bool arm_malloc_fail_on_tmpfile_fallback;
static atomic_uint malloc_oom_hits;
static atomic_size_t track_large_malloc_min;
static atomic_uint large_malloc_hits;

void *__real_malloc(size_t size);
void *__wrap_malloc(size_t size);
void *__wrap_malloc(size_t size) {
    size_t min_sz = atomic_load(&track_large_malloc_min);
    if (min_sz != 0 && size >= min_sz) {
        large_malloc_hits++;
    }
    size_t want = atomic_load(&fail_malloc_exact_size);
    if (want != 0 && size == want && atomic_compare_exchange_strong(&fail_malloc_exact_size, &want, 0)) {
        malloc_oom_hits++;
        return NULL;
    }
    return __real_malloc(size);
}

void *__real_calloc(size_t nmemb, size_t size);
void *__wrap_calloc(size_t nmemb, size_t size);
void *__wrap_calloc(size_t nmemb, size_t size) {
    size_t want = atomic_load(&fail_calloc_elem_size);
    if (want != 0 && size == want) {
        uint32_t left = atomic_load(&fail_calloc_count);
        while (left > 0 && !atomic_compare_exchange_weak(&fail_calloc_count, &left, left - 1)) {
        }
        if (left > 0) {
            calloc_oom_hits++;
            return NULL;
        }
    }
    return __real_calloc(nmemb, size);
}
#endif

#ifdef UMBER_TEST_WRAP_FS
int __real_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...);
int __wrap_open(const char *path, int flags, ...) {
    mode_t mode = 0;
    bool has_mode = (flags & O_CREAT) != 0 || (flags & O_TMPFILE) == O_TMPFILE;
    if (has_mode) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, unsigned int);
        va_end(ap);
    }
    if ((flags & O_TMPFILE) == O_TMPFILE) {
        open_tmpfile_calls++;
        int err = atomic_load(&fail_tmpfile_always_errno);
        if (err != 0) {
#ifdef UMBER_TEST_WRAP_MALLOC
            if (atomic_exchange(&arm_malloc_fail_on_tmpfile_fallback, false)) {
                atomic_store(&fail_malloc_exact_size, atomic_load(&last_cache_data_size) + 64);
            }
#endif
            errno = err;
            return -1;
        }
    }
    return has_mode ? __real_open(path, flags, mode) : __real_open(path, flags);
}

int __real_openat(int dirfd, const char *path, int flags, ...);
int __wrap_openat(int dirfd, const char *path, int flags, ...);
int __wrap_openat(int dirfd, const char *path, int flags, ...) {
    mode_t mode = 0;
    bool has_mode = (flags & O_CREAT) != 0 || (flags & O_TMPFILE) == O_TMPFILE;
    if (has_mode) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, unsigned int);
        va_end(ap);
    }
    bool is_cache_excl = (flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL) && path != NULL &&
                         strncmp(path, "umber-pipelines-", 16) == 0;
    if (is_cache_excl) {
        openat_excl_calls++;
    }
    int fd = has_mode ? __real_openat(dirfd, path, flags, mode) : __real_openat(dirfd, path, flags);
    if (is_cache_excl && fd >= 0) {
        atomic_store(&tracked_excl_fd, fd);
    }
    return fd;
}

ssize_t __real_write(int fd, const void *buf, size_t count);
ssize_t __wrap_write(int fd, const void *buf, size_t count);
ssize_t __wrap_write(int fd, const void *buf, size_t count) {
    if (fd >= 0 && fd == atomic_load(&tracked_excl_fd) && atomic_exchange(&excl_pause_armed, false)) {
        size_t after = atomic_exchange(&excl_pause_after, 0);
        ssize_t written = 0;
        if (after > 0) {
            written = __real_write(fd, buf, after < count ? after : count);
        }
        pthread_mutex_lock(&excl_pause_lock);
        excl_pause_hit = true;
        pthread_cond_broadcast(&excl_pause_cond);
        while (!excl_pause_release) {
            pthread_cond_wait(&excl_pause_cond, &excl_pause_lock);
        }
        pthread_mutex_unlock(&excl_pause_lock);
        if (after > 0) {
            return written;
        }
        return __real_write(fd, buf, count);
    }
    if (fd >= 0 && fd == atomic_load(&tracked_excl_fd) && atomic_load(&fail_excl_write_armed)) {
        size_t after = atomic_exchange(&fail_excl_write_after, 0);
        if (after > 0) {
            return __real_write(fd, buf, after < count ? after : count);
        }
        atomic_store(&fail_excl_write_armed, false);
        atomic_store(&tracked_excl_fd, -1);
        errno = atomic_load(&fail_excl_write_errno);
        return -1;
    }
    return __real_write(fd, buf, count);
}

int __real_flock(int fd, int operation);
int __wrap_flock(int fd, int operation);
int __wrap_flock(int fd, int operation) {
    flock_calls++;
    int err = atomic_load(&fail_flock_always_errno);
    if (err != 0) {
        errno = err;
        return -1;
    }
    int res = __real_flock(fd, operation);
    if (res < 0 && (errno == EWOULDBLOCK || errno == EAGAIN)) {
        flock_busy_hits++;
    }
    return res;
}

int __real_unlink(const char *path);
int __wrap_unlink(const char *path);
int __wrap_unlink(const char *path) {
    tracked_unlink_calls++;
    return __real_unlink(path);
}

int __real_unlinkat(int dirfd, const char *path, int flags);
int __wrap_unlinkat(int dirfd, const char *path, int flags);
int __wrap_unlinkat(int dirfd, const char *path, int flags) {
    tracked_unlink_calls++;
    return __real_unlinkat(dirfd, path, flags);
}
#endif

int fsync(int fd) {
    struct stat fsync_st;
    bool have_st = atomic_load(&track_fsync_inode) && fd >= 0 && fstat(fd, &fsync_st) == 0;
    if (have_st && fd == atomic_load(&tracked_excl_fd) && atomic_exchange(&tracked_fsync_auto_excl, false)) {
        atomic_store(&tracked_fsync_dev, (unsigned long long)fsync_st.st_dev);
        atomic_store(&tracked_fsync_ino, (unsigned long long)fsync_st.st_ino);
    }
    int rc = 0;
    int err = 0;
    bool injected = false;
    if (fd >= 0 && fd == atomic_load(&tracked_excl_fd)) {
        int excl_err = atomic_exchange(&fail_excl_fsync_errno, 0);
        if (excl_err != 0) {
            atomic_store(&tracked_excl_fd, -1);
            rc = -1;
            err = excl_err;
            injected = true;
        }
    }
    if (!injected) {
        int fs_err = atomic_exchange(&fail_fsync_errno, 0);
        if (fs_err != 0) {
            rc = -1;
            err = fs_err;
            injected = true;
        }
    }
    if (!injected) {
        int (*real_fsync)(int) = (int (*)(int))umber_test_next("fsync");
        rc = real_fsync(fd);
        err = errno;
    }
    if (have_st && (unsigned long long)fsync_st.st_dev == atomic_load(&tracked_fsync_dev) &&
        (unsigned long long)fsync_st.st_ino == atomic_load(&tracked_fsync_ino)) {
        if (rc == 0) {
            tracked_fsync_successes++;
        } else {
            tracked_fsync_failures++;
        }
    }
    errno = err;
    return rc;
}

int linkat(int olddirfd, const char *oldpath, int newdirfd, const char *newpath, int flags) {
    linkat_total_calls++;
    int always_err = atomic_load(&fail_linkat_always_errno);
    if ((flags & AT_EMPTY_PATH) != 0) {
        int err = atomic_exchange(&fail_linkat_empty_errno, 0);
        if (err == 0) {
            err = always_err;
        }
        if (err != 0) {
            struct stat dst_st;
            if (fstatat(newdirfd, newpath, &dst_st, AT_SYMLINK_NOFOLLOW) == 0) {
                errno = EEXIST;
                return -1;
            }
            errno = err;
            return -1;
        }
    } else if (strncmp(oldpath, "/proc/self/fd/", 14) == 0) {
        linkat_proc_calls++;
        int err = atomic_exchange(&fail_linkat_proc_errno, 0);
        if (err == 0) {
            err = always_err;
        }
        if (err != 0) {
            struct stat dst_st;
            if (fstatat(newdirfd, newpath, &dst_st, AT_SYMLINK_NOFOLLOW) == 0) {
                errno = EEXIST;
                return -1;
            }
#ifdef UMBER_TEST_WRAP_MALLOC
            if (atomic_exchange(&arm_malloc_fail_on_link_fallback, false)) {
                atomic_store(&fail_malloc_exact_size, atomic_load(&last_cache_data_size) + 64);
            }
#endif
            errno = err;
            return -1;
        }
    }
    int (*real_linkat)(int, const char *, int, const char *, int) =
        (int (*)(int, const char *, int, const char *, int))umber_test_next("linkat");
    int res = real_linkat(olddirfd, oldpath, newdirfd, newpath, flags);
#ifdef UMBER_TEST_WRAP_MALLOC
    if (res < 0 && errno == EEXIST && atomic_exchange(&arm_malloc_fail_on_eexist, false)) {
        atomic_store(&fail_malloc_exact_size, atomic_load(&fail_malloc_eexist_size));
        errno = EEXIST;
    }
#endif
    return res;
}

static size_t copy_last_cache_data(uint8_t *out, size_t cap) {
    pthread_mutex_lock(&cache_capture_lock);
    size_t n = last_cache_data_size;
    if (n <= cap && n <= sizeof last_cache_data_bytes) {
        memcpy(out, last_cache_data_bytes, n);
    }
    pthread_mutex_unlock(&cache_capture_lock);
    return n;
}

static size_t copy_last_cache_initial(uint8_t *out, size_t cap) {
    pthread_mutex_lock(&cache_capture_lock);
    size_t n = last_cache_initial_size;
    if (n <= cap && n <= sizeof last_cache_initial_bytes) {
        memcpy(out, last_cache_initial_bytes, n);
    }
    pthread_mutex_unlock(&cache_capture_lock);
    return n;
}

static void reset_last_cache_initial(void) {
    pthread_mutex_lock(&cache_capture_lock);
    pipeline_cache_create_calls = 0;
    last_cache_initial_size = 0;
    last_cache_had_initial_data = false;
    memset(last_cache_initial_bytes, 0, sizeof last_cache_initial_bytes);
    pthread_mutex_unlock(&cache_capture_lock);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreatePipelineCache(VkDevice device, const VkPipelineCacheCreateInfo *info,
                                                     const VkAllocationCallbacks *allocator, VkPipelineCache *out) {
    VkPipelineCacheCreateInfo fwd = *info;
    if (track_pipeline_cache_create) {
        pthread_mutex_lock(&cache_capture_lock);
        pipeline_cache_create_calls++;
        last_cache_initial_size = info->initialDataSize;
        last_cache_had_initial_data = info->pInitialData != NULL;
        if (info->pInitialData != NULL && info->initialDataSize <= sizeof last_cache_initial_bytes) {
            memcpy(last_cache_initial_bytes, info->pInitialData, info->initialDataSize);
        }
        pthread_mutex_unlock(&cache_capture_lock);
    }
    if (info->pInitialData != NULL && info->initialDataSize >= 40 &&
        memcmp((const uint8_t *)info->pInitialData + info->initialDataSize - 8, "UMBR", 4) == 0) {
        fwd.initialDataSize -= 8;
    }
    return REAL(vkCreatePipelineCache)(device, &fwd, allocator, out);
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPipelineCacheData(VkDevice device, VkPipelineCache cache, size_t *size,
                                                      void *data) {
    if (track_pipeline_cache_data) {
        pipeline_cache_data_calls++;
    }
    if (atomic_exchange(&fail_pipeline_cache_data_once, false)) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (atomic_load(&stamp_pipeline_cache_payload) > 0 && size != NULL) {
        if (data == NULL) {
            VkResult r = REAL(vkGetPipelineCacheData)(device, cache, size, NULL);
            if (r == VK_SUCCESS) {
                *size += 8;
            }
            return r;
        }
        if (*size < 8) {
            return VK_INCOMPLETE;
        }
        size_t real_size = *size - 8;
        VkResult r = REAL(vkGetPipelineCacheData)(device, cache, &real_size, data);
        if (r == VK_SUCCESS) {
            uint32_t tag = atomic_fetch_add(&stamp_pipeline_cache_payload, 1);
            uint8_t trailer[8] = {'U',
                                  'M',
                                  'B',
                                  'R',
                                  (uint8_t)(tag & 0xffu),
                                  (uint8_t)((tag >> 8) & 0xffu),
                                  (uint8_t)((tag >> 16) & 0xffu),
                                  (uint8_t)((tag >> 24) & 0xffu)};
            memcpy((uint8_t *)data + real_size, trailer, sizeof trailer);
            *size = real_size + 8;
            if (track_pipeline_cache_data) {
                pthread_mutex_lock(&cache_capture_lock);
                last_cache_data_size = *size;
                if (*size <= sizeof last_cache_data_bytes) {
                    memcpy(last_cache_data_bytes, data, *size);
                }
                pthread_mutex_unlock(&cache_capture_lock);
            }
        }
        return r;
    }
    VkResult r = REAL(vkGetPipelineCacheData)(device, cache, size, data);
    if (track_pipeline_cache_data && r == VK_SUCCESS && data != NULL && size != NULL) {
        pthread_mutex_lock(&cache_capture_lock);
        last_cache_data_size = *size;
        if (*size <= sizeof last_cache_data_bytes) {
            memcpy(last_cache_data_bytes, data, *size);
        }
        pthread_mutex_unlock(&cache_capture_lock);
    }
    return r;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateGraphicsPipelines(VkDevice device, VkPipelineCache cache, uint32_t count,
                                                         const VkGraphicsPipelineCreateInfo *infos,
                                                         const VkAllocationCallbacks *allocator, VkPipeline *out) {
    for (uint32_t i = 0; i < count; i++) {
        pthread_mutex_lock(&layout_audit_lock);
        if (audit_pipeline_layouts) {
            bool found_layout = false;
            uint32_t layout_sets = 0;
            for (int k = 0; k < LAYOUT_AUDIT_CAP; k++) {
                if (audited_layouts[k].device == device && audited_layouts[k].layout == infos[i].layout) {
                    layout_sets = audited_layouts[k].set_count;
                    found_layout = true;
                    break;
                }
            }
            assert(found_layout);
            for (uint32_t j = 0; j < infos[i].stageCount; j++) {
                bool found_mod = false;
                uint32_t req_sets = 0;
                for (int k = 0; k < LAYOUT_AUDIT_CAP; k++) {
                    if (audited_modules[k].device == device && audited_modules[k].module == infos[i].pStages[j].module) {
                        req_sets = audited_modules[k].required_sets;
                        found_mod = true;
                        break;
                    }
                }
                assert(found_mod);
                audited_pipelines_checked++;
                if (layout_sets < req_sets) {
                    fprintf(stderr,
                            "pipeline layout descriptor-set mismatch for %s: layout has %u sets, module declares %u\n",
                            infos[i].pStages[j].pName, layout_sets, req_sets);
                    audited_layout_failures++;
                }
            }
        }
        pthread_mutex_unlock(&layout_audit_lock);
        for (uint32_t j = 0; j < infos[i].stageCount; j++) {
            const char *entry = infos[i].pStages[j].pName;
            if (fail_pipe_device != VK_NULL_HANDLE && device == fail_pipe_device && fail_pipe_entry != NULL &&
                strcmp(entry, fail_pipe_entry) == 0) {
                bool blend_ok = fail_pipe_blend == 0;
                if (!blend_ok && infos[i].pColorBlendState != NULL && infos[i].pColorBlendState->attachmentCount > 0) {
                    const VkPipelineColorBlendAttachmentState *att = &infos[i].pColorBlendState->pAttachments[0];
                    blend_ok = fail_pipe_blend == 1
                                   ? (att->blendEnable == VK_TRUE && att->srcColorBlendFactor == VK_BLEND_FACTOR_ONE)
                                   : (att->blendEnable == VK_TRUE && att->srcColorBlendFactor == VK_BLEND_FACTOR_ZERO);
                }
                if (blend_ok) {
                    fail_pipe_hits++;
                    out[i] = VK_NULL_HANDLE;
                    return VK_ERROR_INITIALIZATION_FAILED;
                }
            }
            if (strcmp(entry, "material_glow_main") == 0) {
                glow_pipe_attempts++;
            }
            if (strcmp(entry, "down_main") == 0 || strcmp(entry, "blur_main") == 0) {
                lens_pipelines++;
                if (strcmp(entry, "blur_main") == 0) {
                    blur_pipe_attempts++;
                    if (atomic_load(&fail_blur_always) || atomic_exchange(&fail_blur, false)) {
                        out[i] = VK_NULL_HANDLE;
                        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
                    }
                }
            }
        }
    }
    return REAL(vkCreateGraphicsPipelines)(device, cache, count, infos, allocator, out);
}

static void test_lazy_pipelines(bool fail_first_blur) {
    lens_pipelines = 0;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_command commands[] = {
        {.kind = UMBER_FILL, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 1, .x = 4, .y = 4, .w = 24, .h = 24},
    };
    umber_lens lens = {.opacity = 1, .band = 8, .deviation = 4, .reach = 6, .backdrop = 1};
    umber_frame frame = {.commands = commands, .count = 1, .lenses = &lens, .lens_count = 1};
    assert(umber_draw(g, t, &frame, NULL));
    assert(lens_pipelines == 0);
    frame.count = 2;
    fail_blur = fail_first_blur;
    umber_record *record = calloc(1, sizeof *record);
    assert(record != NULL);
    assert(umber_draw(g, t, &frame, record));
    assert(!fail_blur && record->recovered_devices == (uint32_t)fail_first_blur);
    unsigned builds = fail_first_blur ? 4 : 2;
    assert(lens_pipelines == builds);
    assert(umber_draw(g, t, &frame, NULL));
    assert(lens_pipelines == builds);
    free(record);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static struct {
    VkDeviceMemory handle;
    VkDeviceSize size;
} allocations[2048];
static bool count_memory;
static bool deny_allocations;
static uint32_t memory_calls;
static uint32_t dedicated_calls;
static VkDeviceSize live_bytes;
static VkDeviceSize alloc_live_cap;

VKAPI_ATTR VkResult VKAPI_CALL vkAllocateMemory(VkDevice device, const VkMemoryAllocateInfo *info,
                                                const VkAllocationCallbacks *allocator, VkDeviceMemory *out) {
    if (track_lens_image_ops) {
        lens_memory_allocs++;
    }
    if (count_memory) {
        memory_calls++;
        const VkBaseInStructure *next = info->pNext;
        if (next != NULL && next->sType == VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO) {
            dedicated_calls++;
        }
    }
    if (deny_allocations) {
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    if (count_memory && alloc_live_cap > 0 && live_bytes + info->allocationSize > alloc_live_cap) {
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    VkMemoryAllocateInfo forwarded = *info;
    if (fake_memory_mode != 0) {
        uint32_t rebar_index = fake_memory_mode == 1 ? 3u : 1u;
        if (last_buffer_usage != 0) {
            if (fail_rebar_alloc && info->memoryTypeIndex == rebar_index) {
                rebar_oom_hits++;
                return VK_ERROR_OUT_OF_DEVICE_MEMORY;
            }
            if (last_buffer_usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) {
                storage_mem_type = info->memoryTypeIndex;
            } else if (last_buffer_usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) {
                transfer_src_mem_type = info->memoryTypeIndex;
            } else if (last_buffer_usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) {
                transfer_dst_mem_type = info->memoryTypeIndex;
            }
            last_buffer_usage = 0;
        }
        forwarded.memoryTypeIndex = 0;
        info = &forwarded;
    }
    VkResult result = REAL(vkAllocateMemory)(device, info, allocator, out);
    if (count_memory && result == VK_SUCCESS) {
        for (size_t i = 0; i < sizeof allocations / sizeof *allocations; i++) {
            if (allocations[i].handle == VK_NULL_HANDLE) {
                allocations[i].handle = *out;
                allocations[i].size = info->allocationSize;
                live_bytes += info->allocationSize;
                return result;
            }
        }
        assert(false);
    }
    return result;
}

VKAPI_ATTR void VKAPI_CALL vkFreeMemory(VkDevice device, VkDeviceMemory memory,
                                        const VkAllocationCallbacks *allocator) {
    if (count_memory && memory != VK_NULL_HANDLE) {
        size_t i = 0;
        while (i < sizeof allocations / sizeof *allocations && allocations[i].handle != memory) {
            i++;
        }
        assert(i < sizeof allocations / sizeof *allocations);
        live_bytes -= allocations[i].size;
        allocations[i].handle = VK_NULL_HANDLE;
    }
    REAL(vkFreeMemory)(device, memory, allocator);
}

enum { GRID = 16, IMAGES = GRID * GRID, SIDE = 32 };

static void put_image(umber *g, uint32_t index, uint8_t value) {
    uint8_t rgba[SIDE * SIDE * 4];
    for (uint32_t i = 0; i < sizeof rgba; i += 4) {
        rgba[i] = value;
        rgba[i + 1] = 0;
        rgba[i + 2] = 0;
        rgba[i + 3] = 255;
    }
    assert(umber_image(g, index + 1, SIDE, SIDE, rgba));
}

static void check_images(umber *g, umber_target *t, const umber_frame *frame, umber_record *record, bool replaced) {
    umber_target_capture(t);
    assert(umber_draw(g, t, frame, record));
    assert(record->memory_allocated == live_bytes);
    uint8_t rgba[IMAGES * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    for (uint32_t i = 0; i < IMAGES; i++) {
        uint8_t want = (uint8_t)(replaced && i % 2 == 0 ? i + 1 : i);
        assert(rgba[i * 4] == want && rgba[i * 4 + 3] == 255);
    }
}

static void test_image_suballocation(void) {
    count_memory = true;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, GRID, GRID, why, sizeof why);
    umber_record *record = calloc(1, sizeof *record);
    assert(g != NULL && t != NULL && record != NULL);
    umber_command commands[IMAGES];
    umber_frame frame = {.commands = commands, .count = IMAGES};
    uint32_t initial = memory_calls;
    for (uint32_t i = 0; i < IMAGES; i++) {
        put_image(g, i, (uint8_t)i);
        commands[i] = (umber_command){
            .kind = UMBER_IMAGE, .x = i % GRID, .y = i / GRID, .w = 1, .h = 1, .colour = UINT32_MAX, .ref = i + 1};
    }
    uint32_t uploads = memory_calls - initial;
    printf("Image suballocation: %u vkAllocateMemory calls for %u uploads (including staging)\n", uploads, IMAGES);
    fflush(stdout);
    assert(uploads <= IMAGES / 8);
    check_images(g, t, &frame, record, false);

    VkDeviceSize before_drops = live_bytes;
    initial = memory_calls;
    for (uint32_t i = 0; i < IMAGES; i += 2) {
        umber_image_drop(g, i + 1);
        put_image(g, i, (uint8_t)(i + 1));
    }
    printf("Image suballocation: %u vkAllocateMemory calls for %u replacements\n", memory_calls - initial, IMAGES / 2);
    assert(memory_calls == initial);
    check_images(g, t, &frame, record, true);
    for (uint32_t i = 0; i < IMAGES; i++) {
        umber_image_drop(g, i + 1);
    }
    assert(live_bytes < before_drops);

    before_drops = live_bytes;
    uint32_t before_dedicated = dedicated_calls;
    uint8_t *oversize = calloc(1024 * 512, 4);
    assert(oversize != NULL);
    assert(umber_image(g, 1, 1024, 512, oversize));
    assert(dedicated_calls == before_dedicated + 1 && live_bytes > before_drops);
    umber_image_drop(g, 1);
    assert(live_bytes == before_drops);
    free(oversize);
    free(record);
    umber_target_close(t);
    umber_close(g);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_backend_close(b);
    assert(live_bytes == 0);
    count_memory = false;
}

static void test_reclaimed_image_cell(void) {
    count_memory = true;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 2, 1, why, sizeof why);
    umber_record *record = calloc(1, sizeof *record);
    assert(g != NULL && t != NULL && record != NULL);

    enum { BLOCK_CELLS = 64, RESTORED = BLOCK_CELLS + 1, PRESSURE = RESTORED + 1 };
    const umber_command draws[] = {
        {.kind = UMBER_IMAGE, .w = 1, .h = 1, .colour = UINT32_MAX, .ref = 1},
        {.kind = UMBER_IMAGE, .x = 1, .w = 1, .h = 1, .colour = UINT32_MAX, .ref = RESTORED},
    };
    umber_frame frame = {.commands = draws};
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, NULL));
    uint8_t captured[8];
    assert(umber_target_read(t, captured, sizeof captured));

    /* Evict RESTORED from the device while retaining its pixels for frame-time upload. */
    put_image(g, RESTORED - 1, 200);
    uint8_t *oversize = calloc(1024 * 512, 4);
    assert(oversize != NULL);
    deny_allocations = true;
    assert(!umber_image(g, PRESSURE, 1024, 512, oversize));
    deny_allocations = false;
    free(oversize);
    assert(umber_has_image(g, RESTORED));

    uint32_t before_fill = memory_calls;
    for (uint32_t i = 0; i < BLOCK_CELLS; i++) {
        put_image(g, i, 100);
    }
    assert(memory_calls == before_fill + 2); /* A full image block and one staging page. */

    /* The current frame pins the first cell and its pending staging upload. */
    VkDeviceSize held = live_bytes;
    uint32_t before_restore = memory_calls;
    deny_allocations = true;
    frame.count = sizeof draws / sizeof *draws;
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, record));
    deny_allocations = false;
    assert(memory_calls == before_restore + 1 && live_bytes == held);
    assert(record->memory_allocated == held && record->recovered_memory == 1 && record->recovered_devices == 0);
    assert(umber_target_read(t, captured, sizeof captured));
    assert(captured[0] == 100 && captured[3] == 255 && captured[4] == 200 && captured[7] == 255);

    free(record);
    umber_target_close(t);
    umber_close(g);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_backend_close(b);
    assert(live_bytes == 0);
    count_memory = false;
}

static bool lose_fence;
static bool switch_to_cpu_on_loss;
static uint32_t lens_passes;
static unsigned blur_samples;

VkResult vkGetFenceStatus(VkDevice device, VkFence fence) {
    if (!lose_fence) {
        return REAL(vkGetFenceStatus)(device, fence);
    }
    lose_fence = false;
    if (switch_to_cpu_on_loss) {
        active_list = NULL;
    }
    assert(REAL(vkWaitForFences)(device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS);
    return VK_ERROR_DEVICE_LOST;
}

void vkCmdPushConstants(VkCommandBuffer cmd, VkPipelineLayout layout, VkShaderStageFlags stages, uint32_t offset,
                        uint32_t size, const void *values) {
    if (size == 8 * sizeof(float)) {
        const float *constants = values;
        unsigned radius = (unsigned)constants[7];
        lens_passes++;
        if (radius != 0) {
            blur_samples += 1 + 2 * ((radius + 1) / 2);
        }
    }
    REAL(vkCmdPushConstants)(cmd, layout, stages, offset, size, values);
}

static unsigned writes_to_lens_slots;
static unsigned binding0_descriptor_writes;
static unsigned transfer_src_barriers;

void vkCmdPipelineBarrier2(VkCommandBuffer cmd, const VkDependencyInfo *dep) {
    for (uint32_t i = 0; i < dep->imageMemoryBarrierCount; i++) {
        if (dep->pImageMemoryBarriers[i].newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
            transfer_src_barriers++;
        }
    }
    REAL(vkCmdPipelineBarrier2)(cmd, dep);
}

void vkUpdateDescriptorSets(VkDevice device, uint32_t count, const VkWriteDescriptorSet *writes, uint32_t copy_count,
                            const VkCopyDescriptorSet *copies) {
    for (uint32_t i = 0; i < count; i++) {
        if (writes[i].dstBinding == 0 && writes[i].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) {
            binding0_descriptor_writes++;
        }
    }
    if (track_material_desc_writes && count == 2 && writes[0].dstBinding == 0 &&
        writes[0].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER && writes[1].dstBinding == 1 &&
        writes[1].descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER) {
        material_desc_writes++;
        last_material_desc_range = writes[0].pBufferInfo->range;
    }
    if (switch_to_cpu_on_loss && !lose_fence) {
        for (uint32_t i = 0; i < count; i++) {
            if (writes[i].dstBinding == 1 && writes[i].dstArrayElement > UMBER_MAX_IMAGES) {
                writes_to_lens_slots++;
                return; /* A faulty prepare must never send the invalid write to the driver. */
            }
        }
    }
    REAL(vkUpdateDescriptorSets)(device, count, writes, copy_count, copies);
}

static void test_prepare_after_loss(void) {
    active_list = &LISTS[0];
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_lens lens = {.opacity = 1, .deviation = 4, .fallbacks = 1};
    umber_command commands[] = {
        {.kind = UMBER_LENS, .w = 32, .h = 32},
        {.kind = UMBER_FILL, .w = 32, .h = 32, .colour = 0xff102030},
    };
    umber_frame frame = {.commands = commands, .count = 2, .lenses = &lens, .lens_count = 1, .clear = 0xff000000};
    switch_to_cpu_on_loss = true;
    lose_fence = true;
    lens_passes = 0;
    assert(umber_prepare(g, &frame));
    assert(!lose_fence && lens_passes == 3);
    assert(strstr(umber_vulkan_describe(b), "device=ranked-real-device ") == NULL);
    assert(writes_to_lens_slots == 0);
    uint32_t errors, warnings;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    switch_to_cpu_on_loss = false;
    umber_close(g);
    umber_backend_close(b);
}

typedef struct overlay_probe {
    uint32_t calls;
    uint64_t frame;
    uint64_t elapsed_ns;
} overlay_probe;

static uint64_t monotonic_ns(void) {
    struct timespec t;
    assert(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static void record_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    uint64_t start = monotonic_ns();
    overlay_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    }
    assert(view->record->frame == probe->frame);
    assert(view->record->lens_row_count == 1);
    uint32_t outcome = view->record->lens_rows[0].outcome;
    assert(outcome == UMBER_LENS_GLASS || outcome == UMBER_LENS_NO_BACKDROPS);
    uint32_t colour = outcome == UMBER_LENS_GLASS ? 0xff00ff00 : 0xff0000ff;
    umber_command *fill = umber_overlay_command(sink);
    assert(fill != NULL);
    *fill = (umber_command){.kind = UMBER_FILL, .w = 4, .h = 4, .colour = colour};
    probe->elapsed_ns = monotonic_ns() - start;
}

static void test_live_replan(const char *font_path, bool from_cpu) {
    active_list = from_cpu ? NULL : &LISTS[0];
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = !from_cpu};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    umber_lens lens = {.opacity = 1, .deviation = 4, .fallbacks = 1};
    umber_command commands[] = {
        {.kind = UMBER_LENS, .w = 32, .h = 32},
        {.kind = UMBER_FILL, .w = 32, .h = 32, .colour = 0xff102030},
        {.kind = UMBER_TEXT, .x = 8, .w = 22, .h = 30, .text = "M", .length = 1, .p = {18, 400}, .colour = 0xffffffff},
    };
    umber_frame frame = {.commands = commands, .count = 3, .lenses = &lens, .lens_count = 1, .clear = 0xff000000};
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->lens_rows[0].outcome == (from_cpu ? UMBER_LENS_NO_BACKDROPS : UMBER_LENS_GLASS));
    uint64_t expected_frame = rec->frame + 1;
    commands[2].text = "W";
    active_list = from_cpu ? &LISTS[0] : NULL;
    overlay_probe probe = {0};
    assert(umber_overlay(g, record_overlay, &probe));
    lose_fence = true;
    (void)umber_target_ready(t);
    assert(!lose_fence);
    lens_passes = 0;
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->recovered_devices == 1 && rec->lens_row_count == 1);
    assert(rec->lens_rows[0].outcome == (from_cpu ? UMBER_LENS_GLASS : UMBER_LENS_NO_BACKDROPS));
    assert(lens_passes == (from_cpu ? 3u : 0u));
    assert(rec->atlas_misses >= 1 && rec->atlas_hits >= 1);
    assert(rec->runs_shaped >= 1 && rec->glyphs_shaped >= 1);
    assert(rec->glyphs_drawn == 1);
    assert(rec->overlay_commands == 1 && rec->overlay_instances == 1);
    assert(rec->overlay_ns > 0 && rec->overlay_ns >= probe.elapsed_ns);
    uint8_t rgba[32 * 32 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    const uint8_t glass_overlay[] = {0, 255, 0, 255};
    const uint8_t fallback_overlay[] = {255, 0, 0, 255};
    const uint8_t *expected_overlay = rec->lens_rows[0].outcome == UMBER_LENS_GLASS ? glass_overlay : fallback_overlay;
    assert(memcmp(rgba + (2 * 32 + 2) * 4, expected_overlay, 4) == 0);
    assert(probe.calls == 2 && probe.frame == expected_frame && rec->frame == expected_frame);
    const uint8_t *background = rgba + (28 * 32 + 28) * 4;
    const uint8_t fallback[] = {48, 32, 16, 255};
    assert((memcmp(background, fallback, 4) == 0) == !from_cpu);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    active_list = NULL;
}

static void refill_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    overlay_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    }
    assert(view->record->frame == probe->frame);
    umber_command *fill = umber_overlay_command(sink);
    assert(fill != NULL);
    uint32_t colour = probe->calls == 1 ? 0xff0000ff : 0xff00ff00;
    *fill = (umber_command){.kind = UMBER_FILL, .w = 4, .h = 4, .colour = colour};
    umber_command *text = umber_overlay_command(sink);
    assert(text != NULL);
    *text = (umber_command){.kind = UMBER_TEXT,
                            .x = 8,
                            .w = 2000,
                            .h = 1200,
                            .text = "MA",
                            .length = 2,
                            .p = {800, 400},
                            .colour = 0xffffffff};
}

static void test_overlay_atlas_refill(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    /* The previous frame fills the large tile. The overlay pins M before A needs the tile evicted. */
    umber_command text = {
        .kind = UMBER_TEXT, .w = 2000, .h = 1200, .text = "HM", .length = 2, .p = {800, 400}, .colour = 0xffffffff};
    umber_frame preceding = {.commands = &text, .count = 1};
    assert(umber_draw(g, t, &preceding, rec));
    uint64_t expected_frame = rec->frame + 1;
    overlay_probe probe = {0};
    assert(umber_overlay(g, refill_overlay, &probe));
    umber_frame frame = {.clear = 0xff000000};
    uint8_t rgba[32 * 32 * 4];
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) && umber_target_read(t, rgba, sizeof rgba));
    assert(memcmp(rgba + (2 * 32 + 2) * 4, (uint8_t[]){0, 255, 0, 255}, 4) == 0);
    assert(probe.calls == 2 && rec->frame == expected_frame && rec->frame == probe.frame);
    assert(rec->overlay_commands == 2 && rec->atlas_evictions > 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_pending_capture_after_loss(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 8, 8, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_lens lens = {.opacity = 1, .deviation = 4, .fallbacks = 1};
    umber_command commands[] = {
        {.kind = UMBER_LENS, .w = 8, .h = 8},
        {.kind = UMBER_FILL, .w = 8, .h = 8, .colour = 0xff0000ff},
    };
    umber_frame a = {.commands = commands, .count = 2, .lenses = &lens, .lens_count = 1};
    umber_frame next = {.commands = &commands[1], .count = 1};
    uint8_t rgba[8 * 8 * 4];
    umber_target_capture(t);
    lens_passes = 0;
    assert(umber_draw(g, t, &a, NULL));
    umber_target_capture(t);
    active_list = &LISTS[0];
    lose_fence = true;
    assert(umber_target_read(t, rgba, sizeof rgba) && !lose_fence);
    assert(strstr(umber_vulkan_describe(b), "device=ranked-real-device ") != NULL);
    assert(lens_passes == 0 && memcmp(rgba, (uint8_t[]){255, 0, 0, 255}, 4) == 0);
    commands[1].colour = 0xffff0000;
    assert(umber_draw(g, t, &next, NULL));
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(memcmp(rgba, (uint8_t[]){0, 0, 255, 255}, 4) == 0);
    active_list = NULL;
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_cpu_glass(bool opt_in, bool lose_gpu) {
    active_list = lose_gpu ? &LISTS[0] : NULL;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = lose_gpu, .cpu_lenses = opt_in};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    umber_lens lens = {.opacity = 1, .deviation = 4, .fallbacks = 1};
    umber_command commands[] = {
        {.kind = UMBER_LENS, .w = 32, .h = 32},
        {.kind = UMBER_FILL, .w = 32, .h = 32, .colour = 0xff102030},
    };
    umber_frame frame = {.commands = commands, .count = 2, .lenses = &lens, .lens_count = 1, .clear = 0xff000000};
    if (lose_gpu) {
        lens_passes = 0;
        assert(umber_draw(g, t, &frame, rec) && lens_passes == 3);
        active_list = NULL;
        lose_fence = true;
        (void)umber_target_ready(t);
        assert(!lose_fence);
    }
    lens_passes = blur_samples = 0;
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->lens_row_count == 1);
    assert(rec->recovered_devices == (lose_gpu ? 1u : 0u));
    uint8_t rgba[32 * 32 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    if (opt_in) {
        assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS && lens_passes == 3);
        unsigned full_samples = blur_samples;
        lens_passes = blur_samples = 0;
        umber_glass_mode(g, UMBER_GLASS_REDUCED);
        assert(umber_draw(g, t, &frame, rec));
        assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS && lens_passes == 3);
        assert(blur_samples > 0 && blur_samples < full_samples);
        printf("Vulkan blur samples per texel across both passes: full=%u reduced=%u\n", full_samples, blur_samples);
    } else {
        assert(rec->lens_rows[0].outcome == UMBER_LENS_NO_BACKDROPS && lens_passes == 0);
        assert(memcmp(rgba + (16 * 32 + 16) * 4, (uint8_t[]){48, 32, 16, 255}, 4) == 0);
    }
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

enum atlas_change { ATLAS_UNCHANGED, ATLAS_REPLACED, ATLAS_EVICTED, ATLAS_CLOSED };

static void test_capture_after_loss(const char *font_path, enum atlas_change change) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(t != NULL);
    umber_command text = {
        .kind = UMBER_TEXT, .w = 32, .h = 32, .text = "M", .length = 1, .p = {18, 400}, .colour = 0xffffffff};
    umber_frame frame = {.commands = &text, .count = 1};
    uint8_t original[32 * 32 * 4] = {0};
    uint8_t rgba[sizeof original] = {0};
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, NULL) && umber_target_read(t, original, sizeof original));
    assert(memcmp(original, rgba, sizeof rgba) != 0);

    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, NULL));
    if (change == ATLAS_REPLACED) {
        assert(umber_faces(g, &face, 1));
    } else if (change == ATLAS_EVICTED) {
        umber_target *pressure = umber_offscreen_target(b, 32, 32, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(pressure != NULL && rec != NULL);
        umber_command large = {
            .kind = UMBER_TEXT, .w = 2000, .h = 1200, .colour = 0xffffffff, .p = {800, 400}, .length = 2, .text = "HM"};
        umber_frame more = {.commands = &large, .count = 1};
        assert(umber_draw(g, pressure, &more, rec));
        large.text = "MA";
        assert(umber_draw(g, pressure, &more, rec));
        assert(rec->atlas_evictions > 0);
        lose_fence = true;
        (void)umber_target_ready(pressure);
        assert(!lose_fence);
        free(rec);
        umber_target_close(pressure);
    } else if (change == ATLAS_CLOSED) {
        umber_close(g);
        g = NULL;
    }
    umber_backend_info info_before = {0};
    umber_backend_info info_after = {0};
    assert(umber_backend_query_info(b, &info_before) == 1);
    lose_fence = change != ATLAS_EVICTED;
    int done = umber_target_done(t);
    assert(!umber_backend_lost(b));
    assert(done == 0);
    assert(umber_backend_query_info(b, &info_after) == 1);
    assert(info_after.device_generation == info_before.device_generation);
    assert(info_after.recovered_devices == info_before.recovered_devices);
    int cap_w = 0, cap_h = 0;
    assert(umber_target_captured(t, &cap_w, &cap_h) == 1 && cap_w == 32 && cap_h == 32);
    if (change != ATLAS_EVICTED) {
        assert(!lose_fence);
        lose_fence = true;
    }
    if (change == ATLAS_UNCHANGED) {
        assert(umber_target_read(t, rgba, sizeof rgba));
        assert(!lose_fence);
        assert(memcmp(original, rgba, sizeof rgba) == 0);
        assert(umber_backend_query_info(b, &info_after) == 1);
        assert(info_after.device_generation == info_before.device_generation + 1);
        assert(info_after.recovered_devices == info_before.recovered_devices + 1);
    } else {
        int w, h;
        assert(!umber_target_read(t, rgba, sizeof rgba));
        assert(!lose_fence);
        assert(!umber_target_captured(t, &w, &h));
    }
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_instance_extensions(void) {
    /* The loader must reject the unoffered 19th name. A truncated list opens. */
    const char *extensions[19];
    for (int i = 0; i < 18; i++) {
        extensions[i] = VK_KHR_SURFACE_EXTENSION_NAME;
    }
    extensions[18] = "VK_UMBER_unoffered";
    umber_vulkan_options opts = {
        .instance_extensions = extensions,
        .instance_extension_count = 19,
        .cpu = true,
    };
    char why[512] = "";
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "vkCreateInstance") != NULL && strstr(why, "VkResult -7") != NULL);
    extensions[7] = NULL;
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "instance_extensions[7] is NULL") != NULL);
}

static void test_device_ranking(void) {
    for (size_t i = 0; i < sizeof LISTS / sizeof *LISTS; i++) {
        active_list = &LISTS[i];
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = active_list->cpu};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), "device=ranked-real-device ") != NULL);
        umber_backend_close(b);
    }
    active_list = NULL;
}

static void test_per_call_error_clearing(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true};
    image_side_limit = 2048;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    image_side_limit = 0;
    assert(b != NULL);
    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = g != NULL ? umber_offscreen_target(b, 32, 32, why, sizeof why) : NULL;
    assert(t != NULL);

    assert(umber_open(b, &face, 1, why, sizeof why) == NULL);
    assert(strstr(why, "attached core") != NULL);
    uint8_t long_image[2049 * 4] = {0};
    fail_create_image = VK_ERROR_UNKNOWN;
    assert(!umber_image(g, 1, 2049, 1, long_image));
    assert(strstr(umber_error(g), "maxImageDimension2D") != NULL);
    assert(!umber_image(g, 1, 1, 2049, long_image));
    assert(strstr(umber_error(g), "maxImageDimension2D") != NULL);
    assert(fail_create_image == VK_ERROR_UNKNOWN);

    fail_create_image = VK_ERROR_UNKNOWN;
    assert(umber_target_resize(t, 64, 64) == 0);

    uint8_t pixels[8 * 8 * 4] = {0};
    fail_create_image = VK_ERROR_INITIALIZATION_FAILED;
    assert(umber_image(g, 1, 8, 8, pixels) == 0);
    assert(strstr(umber_error(g), "VkResult -3") != NULL);
    assert(strstr(umber_error(g), "VkResult -13") == NULL);

    umber_target_close(t);
    umber_close(g);
    g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_close(g);
    umber_backend_close(b);
}

static PFN_vkGetInstanceProcAddr real_instance_proc;
static bool hide_messenger;

static VKAPI_ATTR VkResult VKAPI_CALL reject_messenger(VkInstance instance,
                                                       const VkDebugUtilsMessengerCreateInfoEXT *info,
                                                       const VkAllocationCallbacks *allocator,
                                                       VkDebugUtilsMessengerEXT *messenger) {
    return VK_ERROR_INITIALIZATION_FAILED;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL validation_proc(VkInstance instance, const char *name) {
    if (strcmp(name, "vkCreateDebugUtilsMessengerEXT") == 0) {
        return hide_messenger ? NULL : (PFN_vkVoidFunction)reject_messenger;
    }
    return real_instance_proc(instance, name);
}

static void test_validation_registration(void) {
    void *loader = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_GLOBAL);
    assert(loader != NULL);
    real_instance_proc = (PFN_vkGetInstanceProcAddr)dlsym(loader, "vkGetInstanceProcAddr");
    assert(real_instance_proc != NULL);
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .validation = true, .cpu = true, .get_instance_proc_addr = validation_proc};
    char why[512] = "";
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "vkCreateDebugUtilsMessengerEXT") != NULL && strstr(why, "VkResult -3") != NULL);
    hide_messenger = true;
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "loader has no vkCreateDebugUtilsMessengerEXT") != NULL);
    assert(dlclose(loader) == 0);
    puts("test_interpose validation registration OK");
}

static void test_buffer_memory_selection(int mode) {
    const uint32_t expected_rebar = mode == 1 ? 3u : 1u;
    const uint32_t expected_cached = 2u;
    const uint32_t expected_fallback = mode == 1 ? 1u : 2u;
    fake_memory_mode = mode;
    fail_rebar_alloc = false;
    last_buffer_usage = 0;
    storage_mem_type = transfer_src_mem_type = transfer_dst_mem_type = UINT32_MAX;
    rebar_oom_hits = 0;

    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 8, 8, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img[4 * 4 * 4];
    memset(img, 0x80, sizeof img);
    assert(umber_image(g, 1, 4, 4, img));
    assert(transfer_src_mem_type == expected_rebar);

    umber_command cmd = {.kind = UMBER_FILL, .w = 8, .h = 8, .colour = 0xff306090u};
    umber_frame frame = {.commands = &cmd, .count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, NULL));
    assert(storage_mem_type == expected_rebar);
    assert(transfer_dst_mem_type == expected_cached);
    uint8_t rgba[8 * 8 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(rgba[0] == 0x90 && rgba[1] == 0x60 && rgba[2] == 0x30 && rgba[3] == 0xff);

    /* When ReBAR allocation fails with OOM, fall back cleanly to another compatible host-visible type. */
    fail_rebar_alloc = true;
    umber_command many[600];
    many[0] = cmd;
    for (size_t i = 1; i < sizeof many / sizeof *many; i++) {
        many[i] = (umber_command){.kind = UMBER_BORDER, .w = 8, .h = 8, .p = {1.0f}, .colour = cmd.colour};
    }
    umber_frame grown = {.commands = many, .count = (uint32_t)(sizeof many / sizeof *many)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &grown, NULL));
    assert(rebar_oom_hits >= 1);
    assert(storage_mem_type == expected_fallback);
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(rgba[0] == 0x90 && rgba[1] == 0x60 && rgba[2] == 0x30 && rgba[3] == 0xff);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fake_memory_mode = 0;
    fail_rebar_alloc = false;
}

static void test_skip_redundant_frame_overhead(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 16, 16, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_PASSES);

    umber_command cmd = {.kind = UMBER_FILL, .w = 16, .h = 16, .colour = 0xff204080u};
    umber_frame frame = {.commands = &cmd, .count = 1};

    binding0_descriptor_writes = 0;
    transfer_src_barriers = 0;
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert(binding0_descriptor_writes == 1);
    assert(transfer_src_barriers == 0);
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        assert(strcmp(rec->passes[p].name, "readback") != 0);
    }

    /* Second non-captured frame with same buffer capacity skips binding 0 write and TRANSFER_SRC barrier. */
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert(binding0_descriptor_writes == 1);
    assert(transfer_src_barriers == 0);

    /* Captured offscreen frame emits the TRANSFER_SRC barrier and readback pass, still skipping binding 0 write. */
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert(binding0_descriptor_writes == 1);
    assert(transfer_src_barriers == 1);
    bool saw_readback = false;
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        saw_readback |= strcmp(rec->passes[p].name, "readback") == 0;
    }
    assert(saw_readback);
    uint8_t rgba[16 * 16 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(rgba[0] == 0x80 && rgba[1] == 0x40 && rgba[2] == 0x20 && rgba[3] == 0xff);

    /* Growing the instance buffer rebinds binding 0 even without capture. */
    umber_command many[600];
    many[0] = cmd;
    for (size_t i = 1; i < sizeof many / sizeof *many; i++) {
        many[i] = (umber_command){.kind = UMBER_BORDER, .w = 16, .h = 16, .p = {1.0f}, .colour = cmd.colour};
    }
    umber_frame grown = {.commands = many, .count = (uint32_t)(sizeof many / sizeof *many)};
    assert(umber_draw(g, t, &grown, rec) && umber_finish(g, rec));
    assert(binding0_descriptor_writes == 2);
    assert(transfer_src_barriers == 1);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);

    /* Two back-to-back uncaptured frames in flight on the same target must satisfy WAW sync validation. */
    umber_vulkan_options opts2 = {.frames_in_flight = 2, .cpu = true, .validation = true};
    umber_backend *b2 = umber_vulkan_open(&opts2, why, sizeof why);
    assert(b2 != NULL);
    umber *g2 = umber_open(b2, NULL, 0, why, sizeof why);
    umber_target *t2 = umber_offscreen_target(b2, 16, 16, why, sizeof why);
    assert(g2 != NULL && t2 != NULL);
    assert(umber_draw(g2, t2, &frame, NULL));
    assert(umber_draw(g2, t2, &frame, NULL));
    assert(umber_finish(g2, NULL));
    umber_vulkan_validation(b2, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t2);
    umber_close(g2);
    umber_backend_close(b2);

    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_timestamp_wraparound(void) {
    fake_timestamp_wrap = true;
    wrapped_queries_seen = 0;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 16, 16, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    umber_command cmd = {.kind = UMBER_FILL, .w = 16, .h = 16, .colour = 0xff204080u};
    umber_frame frame = {.commands = &cmd, .count = 1};

    /* Captured frame with per-pass timestamps wraps across a 36-bit boundary: 4 ticks/pass, 8 ticks total. */
    umber_recording(g, UMBER_RECORD_PASSES);
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert((rec->flags & UMBER_RECORD_GPU_TIMED) != 0);
    assert(wrapped_queries_seen >= 3 && rec->pass_count == wrapped_queries_seen - 1);
    assert(rec->gpu_ns == (uint64_t)(wrapped_queries_seen - 1) * 40u);
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        assert(rec->passes[p].gpu_ns == 40u);
    }

    /* Recording off (2 queries) also wraps cleanly across the 36-bit counter boundary. */
    umber_recording(g, 0);
    wrapped_queries_seen = 0;
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert((rec->flags & UMBER_RECORD_GPU_TIMED) != 0);
    assert(wrapped_queries_seen == 2 && rec->gpu_ns == 40u && rec->pass_count == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fake_timestamp_wrap = false;
}

static void test_paged_descriptor_pool_reuse(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = true, .validation = true, .compat_flags = UMBER_VULKAN_COMPAT_VK11};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        img[4 * i + 0] = 40;
        img[4 * i + 1] = 180;
        img[4 * i + 2] = 240;
        img[4 * i + 3] = 255;
    }
    assert(umber_image(g, 1, 4, 4, img) == 1);

    enum { PAIRS = 512 };
    umber_command cmds[PAIRS * 2];
    for (int i = 0; i < PAIRS; i++) {
        float x = (float)((i % 16) * 4);
        float y = (float)(((i / 16) % 16) * 4);
        cmds[2 * i] =
            (umber_command){.kind = UMBER_IMAGE, .x = x, .y = y, .w = 4, .h = 4, .colour = UINT32_MAX, .ref = 1};
        cmds[2 * i + 1] = (umber_command){.kind = UMBER_FILL, .x = x, .y = y, .w = 2, .h = 2, .colour = 0xff2030e0u};
    }
    umber_frame fr = {.commands = cmds, .count = PAIRS * 2};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    track_desc_pool = true;
    desc_pool_calls = 0;
    last_pool_max_sets = 0;
    last_pool_sampled_images = 0;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    track_desc_pool = false;
    assert(desc_pool_calls == 1 && last_pool_max_sets == 1 && last_pool_sampled_images == 16);

    uint8_t rgba[64 * 64 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(rgba[(0 * 64 + 0) * 4 + 0] == 0xe0 && rgba[(0 * 64 + 0) * 4 + 1] == 0x30 &&
           rgba[(0 * 64 + 0) * 4 + 2] == 0x20);
    assert(rgba[(2 * 64 + 2) * 4 + 0] == 40 && rgba[(2 * 64 + 2) * 4 + 1] == 180 && rgba[(2 * 64 + 2) * 4 + 2] == 240);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_capture_pipeline_mode_recovery(bool start_paged) {
    enum { W = 64, H = 48 };
    hide_bindless = start_paged;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=paged" : "textures=bindless") != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        img[4 * i + 0] = 30;
        img[4 * i + 1] = 200;
        img[4 * i + 2] = 240;
        img[4 * i + 3] = 255;
    }
    assert(umber_image(g, 1, 4, 4, img) == 1);

    umber_lens lens = {.deviation = 3.0f,
                       .reach = 4.0f,
                       .band = 6.0f,
                       .opacity = 1.0f,
                       .tint = {1.0f, 1.0f, 1.0f, 0.2f},
                       .backdrop = 5,
                       .fallbacks = 1};
    umber_command cmds[] = {
        {.kind = UMBER_BORDER,
         .x = 0,
         .y = 0,
         .w = 32,
         .h = 16,
         .colour = 0xff0000ffu,
         .colour2 = 0xff000000u,
         .p = {3.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}},
        {.kind = UMBER_FILL, .x = 36, .y = 2, .w = 24, .h = 12, .colour = 0xff4080c0u},
        {.kind = UMBER_ARC, .x = 4, .y = 20, .w = 14, .h = 14, .p = {3.0f, 0.0f, 0.75f}, .colour = 0xff40e060u},
        {.kind = UMBER_SHADOW, .x = 22, .y = 22, .w = 12, .h = 12, .p = {3.0f}, .colour = 0x90000000u},
        {.kind = UMBER_IMAGE, .x = 40, .y = 20, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 1},
        {.kind = UMBER_LENS, .x = 38, .y = 18, .w = 20, .h = 20, .radii = {4, 4, 4, 4}, .ref = 0},
        {.kind = UMBER_FILL, .x = 38, .y = 18, .w = 20, .h = 20, .colour = 0xffff00ffu},
        {.kind = UMBER_PUNCH, .x = 56, .y = 40, .w = 6, .h = 6},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = (uint32_t)(sizeof cmds / sizeof *cmds),
        .lenses = &lens,
        .lens_count = 1,
        .clear = 0xff201810u,
    };
    uint8_t expected[W * H * 4], recovered[W * H * 4];
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, expected, sizeof expected));
    assert(expected[(1 * W + 30) * 4 + 0] == 12u);

    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL));
    hide_bindless = !start_paged;
    lose_fence = true;
    memset(recovered, 0, sizeof recovered);
    assert(umber_target_read(t, recovered, sizeof recovered) && !lose_fence);
    assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=bindless" : "textures=paged") != NULL);
    assert(recovered[(1 * W + 30) * 4 + 0] == 12u);
    assert(memcmp(recovered, expected, sizeof expected) == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    hide_bindless = false;
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static int find_cache_entries(const char *dir, char *base_out, size_t base_size, char *glass_out, size_t glass_size) {
    if (base_out != NULL && base_size > 0) {
        base_out[0] = '\0';
    }
    if (glass_out != NULL && glass_size > 0) {
        glass_out[0] = '\0';
    }
    DIR *d = opendir(dir);
    if (d == NULL) {
        return 0;
    }
    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strncmp(ent->d_name, "umber-pipelines-", 16) != 0) {
            continue;
        }
        count++;
        size_t len = strlen(ent->d_name);
        bool is_glass = len > 6 && strcmp(ent->d_name + len - 6, "-glass") == 0;
        if (is_glass && glass_out != NULL && glass_size > 0) {
            snprintf(glass_out, glass_size, "%s/%s", dir, ent->d_name);
        } else if (!is_glass && base_out != NULL && base_size > 0) {
            snprintf(base_out, base_size, "%s/%s", dir, ent->d_name);
        }
    }
    closedir(d);
    return count;
}

static bool cache_stat_same(const struct stat *a, const struct stat *b) {
    return a->st_ino == b->st_ino && a->st_size == b->st_size && a->st_mtim.tv_sec == b->st_mtim.tv_sec &&
           a->st_mtim.tv_nsec == b->st_mtim.tv_nsec;
}

static void remove_cache_dir(const char *dir) {
    DIR *d = opendir(dir);
    if (d != NULL) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
                continue;
            }
            char path[768];
            snprintf(path, sizeof path, "%s/%s", dir, ent->d_name);
            assert(unlink(path) == 0);
        }
        closedir(d);
    }
    assert(rmdir(dir) == 0);
}

static uint64_t test_cache_fnv(uint32_t pipelines, const uint8_t *data, size_t size) {
    uint64_t h = 0xcbf29ce484222325ull;
    if (pipelines != 0) {
        uint8_t meta[4] = {
            (uint8_t)(pipelines & 0xffu),
            (uint8_t)((pipelines >> 8) & 0xffu),
            (uint8_t)((pipelines >> 16) & 0xffu),
            (uint8_t)((pipelines >> 24) & 0xffu),
        };
        for (size_t i = 0; i < sizeof meta; i++) {
            h = (h ^ meta[i]) * 0x100000001b3ull;
        }
    }
    for (size_t i = 0; i < size; i++) {
        h = (h ^ data[i]) * 0x100000001b3ull;
    }
    return h;
}

static void check_cold_two_tier_lifecycle(const char *dir, uint32_t compat_flags) {
    char why[512] = "", base_file[512] = "", glass_file[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = true,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
        .pipeline_cache_dir = dir,
    };
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_PUNCH, .element = 2, .x = 2, .y = 2, .w = 6, .h = 6},
        {.kind = UMBER_BORDER,
         .element = 3,
         .x = 1,
         .y = 1,
         .w = 14,
         .h = 14,
         .colour = UINT32_MAX,
         .colour2 = 0xff4080c0u,
         .p = {2.0f, 30.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}},
        {.kind = UMBER_LENS, .element = 4, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 3};
    umber_frame glass_fr = {.commands = cmds, .count = 4, .lenses = &lens, .lens_count = 1};

    pipeline_cache_data_calls = 0;
    pipeline_cache_create_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    last_cache_initial_size = 999;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    assert(pipeline_cache_data_calls == 0);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);

    /* Frame 1: shapes-only publishes base cache (2 queries) and no -glass file. */
    assert(umber_draw(g, t, &shapes_fr, NULL));
    assert(last_cache_initial_size == 0 && !last_cache_had_initial_data);
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    struct stat st_base = {0}, st_now = {0};
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);

    /* Frame 2+: clean shapes, punch, and lit border without glass do zero queries and never write -glass. */
    for (int i = 0; i < 3; i++) {
        assert(umber_draw(g, t, &shapes_fr, NULL));
    }
    assert(umber_draw(g, t, &punch_fr, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(glass_file[0] == '\0' && stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));

    /* Frame 3: glass lens compiles lens pipelines and publishes -glass (+2 queries). */
    assert(umber_draw(g, t, &glass_fr, NULL));
    assert(pipeline_cache_data_calls == 4);
    assert(find_cache_entries(dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(base_file[0] != '\0' && glass_file[0] != '\0');
    struct stat st_glass = {0};
    assert(stat(glass_file, &st_glass) == 0 && st_glass.st_size > 0);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));

    /* Frame 4+: clean glass stays bounded at two immutable files with zero queries. */
    assert(umber_draw(g, t, &glass_fr, NULL));
    assert(umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 4);
    assert(stat(glass_file, &st_now) == 0 && cache_stat_same(&st_glass, &st_now));

    /* Warm start opened while first backend is still alive loads -glass with zero export queries. */
    unsigned before_warm = pipeline_cache_data_calls;
    reset_last_cache_initial();
    umber_backend *b2 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b2 != NULL && strstr(umber_vulkan_describe(b2), "pipeline_cache=loaded") != NULL);
    umber *g2 = umber_open(b2, NULL, 0, why, sizeof why);
    umber_target *t2 = umber_offscreen_target(b2, 32, 32, why, sizeof why);
    assert(g2 != NULL && t2 != NULL);
    assert(umber_draw(g2, t2, &glass_fr, NULL) && umber_finish(g2, NULL));
    assert(pipeline_cache_create_calls == 1 && last_cache_initial_size >= 32 && last_cache_had_initial_data);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b2, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t2);
    umber_close(g2);
    umber_backend_close(b2);
    assert(pipeline_cache_data_calls == before_warm);

    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);
    assert(openat_excl_calls == 0 && tracked_unlink_calls == 0);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    assert(stat(glass_file, &st_now) == 0 && cache_stat_same(&st_glass, &st_now));
}

static void check_cache_upgrade_transient_and_recovery(const char *root) {
    char single_dir[448], upgrade_dir[448], trans_close_dir[448], trans_pipe_dir[448];
    char trans_vk_dir[448], recover_dir[448], base_file[512], glass_file[512], why[512] = "";
    snprintf(single_dir, sizeof single_dir, "%s/single", root);
    snprintf(upgrade_dir, sizeof upgrade_dir, "%s/upgrade", root);
    snprintf(trans_close_dir, sizeof trans_close_dir, "%s/trans-close", root);
    snprintf(trans_pipe_dir, sizeof trans_pipe_dir, "%s/trans-pipe", root);
    snprintf(trans_vk_dir, sizeof trans_vk_dir, "%s/trans-vk", root);
    snprintf(recover_dir, sizeof recover_dir, "%s/recover", root);
    assert(mkdir(single_dir, 0700) == 0 && mkdir(upgrade_dir, 0700) == 0);
    assert(mkdir(trans_close_dir, 0700) == 0 && mkdir(trans_pipe_dir, 0700) == 0);
    assert(mkdir(trans_vk_dir, 0700) == 0 && mkdir(recover_dir, 0700) == 0);

    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = true,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = UMBER_VULKAN_COMPAT_VK11,
    };
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_PUNCH, .element = 2, .x = 2, .y = 2, .w = 6, .h = 6},
        {.kind = UMBER_LENS, .element = 3, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 2};
    umber_frame glass_fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};

    /* Frame 1 with glass writes only the single base file; warm glass start writes nothing. */
    opts.pipeline_cache_dir = single_dir;
    pipeline_cache_data_calls = 0;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(single_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 2);

    pipeline_cache_data_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 0);
    assert(find_cache_entries(single_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* Warm shapes-only base ignores punch and publishes -glass once when glass compiles. */
    opts.pipeline_cache_dir = upgrade_dir;
    pipeline_cache_data_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    pipeline_cache_data_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_draw(g, t, &punch_fr, NULL));
    assert(pipeline_cache_data_calls == 0);
    assert(find_cache_entries(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 2);

    /* Transient ENOSPC on fsync skips steady-state frame retries and succeeds on teardown. */
    opts.pipeline_cache_dir = trans_close_dir;
    pipeline_cache_data_calls = 0;
    openat_excl_calls = 0;
    fail_fsync_errno = ENOSPC;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(fail_fsync_errno == 0 && pipeline_cache_data_calls == 2);
    assert(find_cache_entries(trans_close_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);
    assert(find_cache_entries(trans_close_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* Transient EIO on fsync stays quiet on clean frames, then retries when glass compiles. */
    opts.pipeline_cache_dir = trans_pipe_dir;
    pipeline_cache_data_calls = 0;
    fail_fsync_errno = EIO;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(fail_fsync_errno == 0 && pipeline_cache_data_calls == 2);
    assert(find_cache_entries(trans_pipe_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    assert(umber_draw(g, t, &shapes_fr, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 4);
    assert(find_cache_entries(trans_pipe_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);
    assert(openat_excl_calls == 0);

    /* Transient vkGetPipelineCacheData OOM skips clean-frame retries and flushes on teardown. */
    opts.pipeline_cache_dir = trans_vk_dir;
    pipeline_cache_data_calls = 0;
    fail_pipeline_cache_data_once = true;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(!fail_pipeline_cache_data_once && pipeline_cache_data_calls == 1);
    assert(find_cache_entries(trans_vk_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 1);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 3);
    assert(find_cache_entries(trans_vk_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* Same-device recovery seeds VkPipelineCache with the exact bytes just published (base, then -glass). */
    opts.pipeline_cache_dir = recover_dir;
    pipeline_cache_data_calls = 0;
    pipeline_cache_create_calls = 0;
    last_cache_data_size = 0;
    last_cache_initial_size = 999;
    stamp_pipeline_cache_payload = 1;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    assert(umber_draw(g, t, &shapes_fr, rec));
    assert(pipeline_cache_create_calls == 1 && last_cache_initial_size == 0);
    uint8_t base_payload[65536], glass_payload[65536], seeded_payload[65536];
    size_t base_bytes = copy_last_cache_data(base_payload, sizeof base_payload);
    assert(pipeline_cache_data_calls == 2 && base_bytes >= 40 && base_bytes <= sizeof base_payload);

    lose_fence = true;
    (void)umber_target_ready(t);
    assert(!lose_fence);
    assert(umber_draw(g, t, &shapes_fr, rec));
    assert(rec->recovered_devices == 1 && pipeline_cache_create_calls == 2);
    size_t seeded = copy_last_cache_initial(seeded_payload, sizeof seeded_payload);
    assert(seeded == base_bytes && last_cache_had_initial_data &&
           memcmp(seeded_payload, base_payload, base_bytes) == 0);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    assert(pipeline_cache_data_calls == 2);

    assert(umber_draw(g, t, &glass_fr, rec));
    size_t glass_bytes = copy_last_cache_data(glass_payload, sizeof glass_payload);
    assert(pipeline_cache_data_calls == 4 && glass_bytes == base_bytes);
    assert(memcmp(glass_payload, base_payload, base_bytes) != 0);
    assert(find_cache_entries(recover_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);

    lose_fence = true;
    (void)umber_target_ready(t);
    assert(!lose_fence);
    assert(umber_draw(g, t, &glass_fr, rec) && umber_finish(g, rec));
    assert(rec->recovered_devices == 2 && pipeline_cache_create_calls == 3);
    seeded = copy_last_cache_initial(seeded_payload, sizeof seeded_payload);
    assert(seeded == glass_bytes && last_cache_had_initial_data);
    assert(memcmp(seeded_payload, glass_payload, glass_bytes) == 0);
    assert(memcmp(seeded_payload, base_payload, base_bytes) != 0);
    assert(pipeline_cache_data_calls == 4);
    stamp_pipeline_cache_payload = 0;

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);

    remove_cache_dir(single_dir);
    remove_cache_dir(upgrade_dir);
    remove_cache_dir(trans_close_dir);
    remove_cache_dir(trans_pipe_dir);
    remove_cache_dir(trans_vk_dir);
    remove_cache_dir(recover_dir);
}

static void check_cache_races_config_and_hardening(const char *root) {
    char race_a[448], race_b[448], race_foreign[448], cfg_rp[448], cfg_sets[448];
    char link_eio[448], link_proc[448], special[448], integrity[448];
    char base_file[512], glass_file[528], why[512] = "";
    snprintf(race_a, sizeof race_a, "%s/race-a", root);
    snprintf(race_b, sizeof race_b, "%s/race-b", root);
    snprintf(race_foreign, sizeof race_foreign, "%s/race-foreign", root);
    snprintf(cfg_rp, sizeof cfg_rp, "%s/cfg-rp", root);
    snprintf(cfg_sets, sizeof cfg_sets, "%s/cfg-sets", root);
    snprintf(link_eio, sizeof link_eio, "%s/link-eio", root);
    snprintf(link_proc, sizeof link_proc, "%s/link-proc", root);
    snprintf(special, sizeof special, "%s/special", root);
    snprintf(integrity, sizeof integrity, "%s/integrity", root);
    assert(mkdir(race_a, 0700) == 0 && mkdir(race_b, 0700) == 0 && mkdir(race_foreign, 0700) == 0);
    assert(mkdir(cfg_rp, 0700) == 0 && mkdir(cfg_sets, 0700) == 0);
    assert(mkdir(link_eio, 0700) == 0 && mkdir(link_proc, 0700) == 0);
    assert(mkdir(special, 0700) == 0 && mkdir(integrity, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_PUNCH, .element = 2, .x = 2, .y = 2, .w = 6, .h = 6},
        {.kind = UMBER_LENS, .element = 3, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 2};
    umber_frame glass_fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};
    uint8_t buf_a[65536], buf_b[65536], seeded[65536];

    /* EEXIST race (a): winner A writes shapes+glass to base; loser B adopts winner's mask & bytes, skips -glass. */
    opts.pipeline_cache_dir = race_a;
    stamp_pipeline_cache_payload = 10;
    pipeline_cache_data_calls = 0;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why), *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &glass_fr, NULL) && umber_finish(ga, NULL));
    size_t size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    assert(size_a >= 40 && find_cache_entries(race_a, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(umber_draw(gb, tb, &shapes_fr, NULL));
    size_t size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(size_b == size_a && memcmp(buf_a, buf_b, size_a) != 0);
    unsigned after_b_base = pipeline_cache_data_calls;
    assert(umber_draw(gb, tb, &punch_fr, NULL) && umber_draw(gb, tb, &glass_fr, NULL));
    assert(pipeline_cache_data_calls == after_b_base);
    assert(find_cache_entries(race_a, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    reset_last_cache_initial();
    lose_fence = true;
    (void)umber_target_ready(tb);
    assert(!lose_fence && umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    size_t got_seed = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got_seed == size_a && memcmp(seeded, buf_a, size_a) == 0 &&
           memcmp(seeded, buf_b, size_b) != 0);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(find_cache_entries(race_a, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* EEXIST race (b): winner A writes shapes-only to base; loser B has glass and publishes -glass immediately. */
    opts.pipeline_cache_dir = race_b;
    pipeline_cache_data_calls = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(size_b == size_a && memcmp(buf_a, buf_b, size_a) != 0);
    assert(find_cache_entries(race_b, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    pipeline_cache_data_calls = 0;
    reset_last_cache_initial();
    umber_backend *c = umber_vulkan_open(&opts, why, sizeof why);
    assert(c != NULL && strstr(umber_vulkan_describe(c), "pipeline_cache=loaded") != NULL);
    umber_backend_close(c);
    got_seed = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got_seed == size_b && memcmp(seeded, buf_b, size_b) == 0);
    assert(pipeline_cache_data_calls == 0);
    stamp_pipeline_cache_payload = 0;

    /* EEXIST against a foreign file appearing after open disables caching without overwriting or writing -glass. */
    opts.pipeline_cache_dir = race_foreign;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(gb != NULL && tb != NULL);
    const char *foreign_name = strrchr(base_file, '/');
    assert(foreign_name != NULL);
    char foreign_base[640];
    snprintf(foreign_base, sizeof foreign_base, "%s%s", race_foreign, foreign_name);
    FILE *ff = fopen(foreign_base, "wb");
    assert(ff != NULL && fwrite("foreign", 1, 7, ff) == 7);
    fclose(ff);
    pipeline_cache_data_calls = 0;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(race_foreign, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(glass_file[0] == '\0');
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 2);

    /* Config bits: dynamic/push glass base does not falsely cover renderpass or lens-sets glass variants. */
    const uint32_t alt_modes[2] = {UMBER_VULKAN_COMPAT_RENDERPASS, UMBER_VULKAN_COMPAT_LENS_SETS};
    const char *cfg_dirs[2] = {cfg_rp, cfg_sets};
    for (int i = 0; i < 2; i++) {
        opts.pipeline_cache_dir = cfg_dirs[i];
        opts.compat_flags = 0;
        a = umber_vulkan_open(&opts, why, sizeof why);
        ga = umber_open(a, NULL, 0, why, sizeof why);
        ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
        assert(a != NULL && ga != NULL && ta != NULL && umber_draw(ga, ta, &glass_fr, NULL) && umber_finish(ga, NULL));
        umber_target_close(ta);
        umber_close(ga);
        umber_backend_close(a);
        assert(find_cache_entries(cfg_dirs[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

        pipeline_cache_data_calls = 0;
        opts.compat_flags = alt_modes[i];
        b = umber_vulkan_open(&opts, why, sizeof why);
        gb = umber_open(b, NULL, 0, why, sizeof why);
        tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL));
        assert(pipeline_cache_data_calls == 0);
        assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
        assert(pipeline_cache_data_calls == 2);
        assert(find_cache_entries(cfg_dirs[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
        umber_target_close(tb);
        umber_close(gb);
        umber_backend_close(b);
    }
    opts.compat_flags = 0;

    /* linkat AT_EMPTY_PATH transient EIO skips /proc/self/fd and retries on teardown. */
    opts.pipeline_cache_dir = link_eio;
    pipeline_cache_data_calls = 0;
    linkat_proc_calls = 0;
    fail_linkat_empty_errno = EIO;
    b = umber_vulkan_open(&opts, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL));
    assert(fail_linkat_empty_errno == 0 && linkat_proc_calls == 0 && pipeline_cache_data_calls == 2);
    assert(find_cache_entries(link_eio, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    assert(umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);
    assert(find_cache_entries(link_eio, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* /proc/self/fd ENOENT while directory exists preserves transient retryability. */
    opts.pipeline_cache_dir = link_proc;
    pipeline_cache_data_calls = 0;
    linkat_proc_calls = 0;
    fail_linkat_empty_errno = ENOENT;
    fail_linkat_proc_errno = ENOENT;
    b = umber_vulkan_open(&opts, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL));
    assert(fail_linkat_empty_errno == 0 && fail_linkat_proc_errno == 0 && linkat_proc_calls == 1);
    assert(find_cache_entries(link_proc, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    assert(umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4);
    assert(find_cache_entries(link_proc, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* Dangling symlink and FIFO at -glass refuse cleanly without blocking or falling back to base. */
    opts.pipeline_cache_dir = special;
    b = umber_vulkan_open(&opts, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(find_cache_entries(special, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    snprintf(glass_file, sizeof glass_file, "%s-glass", base_file);
    assert(symlink("/nonexistent-umber-cache-target", glass_file) == 0);
    pipeline_cache_data_calls = 0;
    last_cache_initial_size = 999;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(gb != NULL && tb != NULL && umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(last_cache_initial_size == 0 && pipeline_cache_data_calls == 0);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(unlink(glass_file) == 0 && mkfifo(glass_file, 0600) == 0);
    last_cache_initial_size = 999;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    umber_backend_close(b);
    assert(last_cache_initial_size == 0);

    /* Header pipeline bitmask integrity: flipped bit or unknown bit -> corrupt; legacy 0 -> loaded + upgrades. */
    opts.pipeline_cache_dir = integrity;
    b = umber_vulkan_open(&opts, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(find_cache_entries(integrity, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    uint8_t raw[65536];
    FILE *rf = fopen(base_file, "rb");
    assert(rf != NULL);
    size_t raw_len = fread(raw, 1, sizeof raw, rf);
    fclose(rf);
    assert(raw_len >= 64 + 32);
    uint32_t orig_pipes = 0;
    uint64_t orig_sum = 0;
    memcpy(&orig_pipes, raw + 44, sizeof orig_pipes);
    memcpy(&orig_sum, raw + 56, sizeof orig_sum);
    assert(orig_pipes != 0 && orig_sum == test_cache_fnv(orig_pipes, raw + 64, raw_len - 64));

    /* Flipping a pipeline bit without updating checksum is caught as corrupt. */
    uint32_t tampered = orig_pipes | (1u << 7);
    memcpy(raw + 44, &tampered, sizeof tampered);
    rf = fopen(base_file, "wb");
    assert(rf != NULL && fwrite(raw, 1, raw_len, rf) == raw_len);
    fclose(rf);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=corrupt") != NULL);
    umber_backend_close(b);

    /* Setting an unknown bit even with a recomputed checksum is rejected as corrupt. */
    uint32_t unknown = orig_pipes | (1u << 30);
    uint64_t unknown_sum = test_cache_fnv(unknown, raw + 64, raw_len - 64);
    memcpy(raw + 44, &unknown, sizeof unknown);
    memcpy(raw + 56, &unknown_sum, sizeof unknown_sum);
    rf = fopen(base_file, "wb");
    assert(rf != NULL && fwrite(raw, 1, raw_len, rf) == raw_len);
    fclose(rf);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=corrupt") != NULL);
    umber_backend_close(b);

    /* Legacy zero-word header with payload-only checksum loads cleanly, ignores punch, and upgrades on glass. */
    uint32_t zero_pipes = 0;
    uint64_t legacy_sum = test_cache_fnv(0, raw + 64, raw_len - 64);
    memcpy(raw + 44, &zero_pipes, sizeof zero_pipes);
    memcpy(raw + 56, &legacy_sum, sizeof legacy_sum);
    rf = fopen(base_file, "wb");
    assert(rf != NULL && fwrite(raw, 1, raw_len, rf) == raw_len);
    fclose(rf);
    pipeline_cache_data_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL) && umber_draw(gb, tb, &punch_fr, NULL));
    assert(pipeline_cache_data_calls == 0);
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(integrity, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);

    remove_cache_dir(race_a);
    remove_cache_dir(race_b);
    remove_cache_dir(race_foreign);
    remove_cache_dir(cfg_rp);
    remove_cache_dir(cfg_sets);
    remove_cache_dir(link_eio);
    remove_cache_dir(link_proc);
    remove_cache_dir(special);
    remove_cache_dir(integrity);
}

static void check_cache_cross_config_race(const char *root) {
    char race_rp[448], race_sets[448], glass_eexist[448];
    char base_file[512], glass_file[528], why[512] = "";
    snprintf(race_rp, sizeof race_rp, "%s/cfg-race-rp", root);
    snprintf(race_sets, sizeof race_sets, "%s/cfg-race-sets", root);
    snprintf(glass_eexist, sizeof glass_eexist, "%s/cfg-glass-eexist", root);
    assert(mkdir(race_rp, 0700) == 0 && mkdir(race_sets, 0700) == 0 && mkdir(glass_eexist, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame glass_fr = {.commands = cmds, .count = 2, .lenses = &lens, .lens_count = 1};
    uint8_t buf_a[65536], buf_b[65536], seeded[65536];

    /* Independent-open cross-config race: A (dynamic/push) publishes glass base, B (alt mode) loses base and
     * publishes -glass; reopening both modes must seed each from its own matching file with exact bytes. */
    const uint32_t alt_modes[2] = {UMBER_VULKAN_COMPAT_RENDERPASS, UMBER_VULKAN_COMPAT_LENS_SETS};
    const char *dirs[2] = {race_rp, race_sets};
    stamp_pipeline_cache_payload = 40;
    for (int i = 0; i < 2; i++) {
        opts.pipeline_cache_dir = dirs[i];
        opts.compat_flags = 0;
        umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
        opts.compat_flags = alt_modes[i];
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(a != NULL && b != NULL);
        assert(strstr(umber_vulkan_describe(a), "pipeline_cache=absent") != NULL);
        assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
        umber *ga = umber_open(a, NULL, 0, why, sizeof why);
        umber *gb = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
        umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

        assert(umber_draw(ga, ta, &glass_fr, NULL) && umber_finish(ga, NULL));
        size_t size_a = copy_last_cache_data(buf_a, sizeof buf_a);
        assert(size_a >= 40 &&
               find_cache_entries(dirs[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
        assert(base_file[0] != '\0' && glass_file[0] == '\0');

        assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
        size_t size_b = copy_last_cache_data(buf_b, sizeof buf_b);
        assert(size_b >= 40 && (size_a != size_b || memcmp(buf_a, buf_b, size_a) != 0));
        assert(find_cache_entries(dirs[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);

        umber_target_close(tb);
        umber_close(gb);
        umber_backend_close(b);
        umber_target_close(ta);
        umber_close(ga);
        umber_backend_close(a);

        /* Reopen dynamic/push backend: prefers matching base over non-matching -glass, zero exports. */
        pipeline_cache_data_calls = 0;
        reset_last_cache_initial();
        opts.compat_flags = 0;
        umber_backend *c = umber_vulkan_open(&opts, why, sizeof why);
        assert(c != NULL && strstr(umber_vulkan_describe(c), "pipeline_cache=loaded") != NULL);
        umber *gc = umber_open(c, NULL, 0, why, sizeof why);
        umber_target *tc = umber_offscreen_target(c, 32, 32, why, sizeof why);
        assert(gc != NULL && tc != NULL && umber_draw(gc, tc, &glass_fr, NULL) && umber_finish(gc, NULL));
        size_t got = copy_last_cache_initial(seeded, sizeof seeded);
        assert(pipeline_cache_create_calls == 1 && got == size_a && memcmp(seeded, buf_a, size_a) == 0);
        assert(size_a != size_b || memcmp(seeded, buf_b, size_a) != 0);
        umber_target_close(tc);
        umber_close(gc);
        umber_backend_close(c);
        assert(pipeline_cache_data_calls == 0);

        /* Reopen alt-mode backend: prefers matching -glass, zero exports. */
        pipeline_cache_data_calls = 0;
        reset_last_cache_initial();
        opts.compat_flags = alt_modes[i];
        umber_backend *d = umber_vulkan_open(&opts, why, sizeof why);
        assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
        umber *gd = umber_open(d, NULL, 0, why, sizeof why);
        umber_target *td = umber_offscreen_target(d, 32, 32, why, sizeof why);
        assert(gd != NULL && td != NULL && umber_draw(gd, td, &glass_fr, NULL) && umber_finish(gd, NULL));
        got = copy_last_cache_initial(seeded, sizeof seeded);
        assert(pipeline_cache_create_calls == 1 && got == size_b && memcmp(seeded, buf_b, size_b) == 0);
        assert(size_a != size_b || memcmp(seeded, buf_a, size_b) != 0);
        umber_target_close(td);
        umber_close(gd);
        umber_backend_close(d);
        assert(pipeline_cache_data_calls == 0);

        /* Reopen a third config matching neither file: falls back to -glass, zero exports. */
        pipeline_cache_data_calls = 0;
        reset_last_cache_initial();
        opts.compat_flags = UMBER_VULKAN_COMPAT_VK11;
        umber_backend *e = umber_vulkan_open(&opts, why, sizeof why);
        assert(e != NULL && strstr(umber_vulkan_describe(e), "pipeline_cache=loaded") != NULL);
        umber *ge = umber_open(e, NULL, 0, why, sizeof why);
        umber_target *te = umber_offscreen_target(e, 32, 32, why, sizeof why);
        assert(ge != NULL && te != NULL && umber_draw(ge, te, &glass_fr, NULL) && umber_finish(ge, NULL));
        got = copy_last_cache_initial(seeded, sizeof seeded);
        assert(pipeline_cache_create_calls == 1 && got == size_b && memcmp(seeded, buf_b, size_b) == 0);
        umber_target_close(te);
        umber_close(ge);
        umber_backend_close(e);
        assert(pipeline_cache_data_calls == 0);
    }

    /* When a backend retaining its matching base loses -glass EEXIST to another config, keep the matching base seed. */
    opts.pipeline_cache_dir = glass_eexist;
    opts.compat_flags = 0;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    assert(a != NULL && ga != NULL && ta != NULL && umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_t size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    assert(size_a >= 40);

    opts.compat_flags = UMBER_VULKAN_COMPAT_RENDERPASS;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    umber *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && gb != NULL && tb != NULL && umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    size_t size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(size_b >= 40 && (size_a != size_b || memcmp(buf_a, buf_b, size_a) != 0));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);

    pipeline_cache_data_calls = 0;
    assert(umber_draw(ga, ta, &glass_fr, NULL));
    assert(pipeline_cache_data_calls == 2);
    reset_last_cache_initial();
    lose_fence = true;
    (void)umber_target_ready(ta);
    assert(!lose_fence && umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_t got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && last_cache_had_initial_data && got == size_a &&
           memcmp(seeded, buf_a, size_a) == 0);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(pipeline_cache_data_calls == 2);
    stamp_pipeline_cache_payload = 0;

    remove_cache_dir(race_rp);
    remove_cache_dir(race_sets);
    remove_cache_dir(glass_eexist);
}

static void check_cache_excl_fallback(const char *root) {
    char link_eacces[448], link_android[448], link_exdev[448], link_einval[448], link_einval_proc[448];
    char tmp_notsupp[448], tmp_eisdir[448];
    char race_foreign[448], race_stale[448], race_valid[448], ro_excl[448];
    char write_partial[448], write_zero[448], excl_fsync[448];
    char base_file[512], glass_file[528], why[512] = "";
    snprintf(link_eacces, sizeof link_eacces, "%s/excl-link-eacces", root);
    snprintf(link_android, sizeof link_android, "%s/excl-link-android", root);
    snprintf(link_exdev, sizeof link_exdev, "%s/excl-link-exdev", root);
    snprintf(link_einval, sizeof link_einval, "%s/excl-link-einval", root);
    snprintf(link_einval_proc, sizeof link_einval_proc, "%s/excl-link-einval-proc", root);
    snprintf(tmp_notsupp, sizeof tmp_notsupp, "%s/excl-tmp-notsupp", root);
    snprintf(tmp_eisdir, sizeof tmp_eisdir, "%s/excl-tmp-eisdir", root);
    snprintf(race_foreign, sizeof race_foreign, "%s/excl-race-foreign", root);
    snprintf(race_stale, sizeof race_stale, "%s/excl-race-stale", root);
    snprintf(race_valid, sizeof race_valid, "%s/excl-race-valid", root);
    snprintf(ro_excl, sizeof ro_excl, "%s/excl-ro", root);
    snprintf(write_partial, sizeof write_partial, "%s/excl-write-partial", root);
    snprintf(write_zero, sizeof write_zero, "%s/excl-write-zero", root);
    snprintf(excl_fsync, sizeof excl_fsync, "%s/excl-fsync", root);
    assert(mkdir(link_eacces, 0700) == 0 && mkdir(link_android, 0700) == 0 && mkdir(link_exdev, 0700) == 0);
    assert(mkdir(link_einval, 0700) == 0 && mkdir(link_einval_proc, 0700) == 0);
    assert(mkdir(tmp_notsupp, 0700) == 0 && mkdir(tmp_eisdir, 0700) == 0);
    assert(mkdir(race_foreign, 0700) == 0 && mkdir(race_stale, 0700) == 0 && mkdir(race_valid, 0700) == 0);
    assert(mkdir(ro_excl, 0700) == 0 && mkdir(write_partial, 0700) == 0);
    assert(mkdir(write_zero, 0700) == 0 && mkdir(excl_fsync, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_PUNCH, .element = 2, .x = 2, .y = 2, .w = 6, .h = 6},
        {.kind = UMBER_LENS, .element = 3, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 2};
    umber_frame glass_fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};
    uint8_t buf_a[65536], buf_b[65536], seeded[65536];

    /* 1. linkat EACCES (Android SELinux): base and -glass publish via O_CREAT|O_EXCL, caching no_link, and reload. */
    opts.pipeline_cache_dir = link_eacces;
    stamp_pipeline_cache_payload = 100;
    fail_linkat_always_errno = EACCES;
    pipeline_cache_data_calls = 0;
    open_tmpfile_calls = 0;
    linkat_total_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    assert(umber_draw(g, t, &shapes_fr, NULL));
    assert(pipeline_cache_data_calls == 2 && open_tmpfile_calls == 1 && linkat_total_calls == 2 &&
           openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(find_cache_entries(link_eacces, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    struct stat st_base = {0}, st_now = {0};
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_draw(g, t, &punch_fr, NULL));
    assert(pipeline_cache_data_calls == 2 && openat_excl_calls == 1);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    size_t glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(glass_size >= 40 && pipeline_cache_data_calls == 4);
    assert(open_tmpfile_calls == 1 && linkat_total_calls == 2 && openat_excl_calls == 2 && tracked_unlink_calls == 0);
    assert(find_cache_entries(link_eacces, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    pipeline_cache_data_calls = 0;
    open_tmpfile_calls = 0;
    linkat_total_calls = 0;
    openat_excl_calls = 0;
    reset_last_cache_initial();
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    size_t got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);
    assert(pipeline_cache_data_calls == 0 && open_tmpfile_calls == 0 && linkat_total_calls == 0 &&
           openat_excl_calls == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fail_linkat_always_errno = 0;

    /* 1b. Exact unprivileged Android sequence (AT_EMPTY_PATH ENOENT -> /proc/self/fd EACCES) caches no_link. */
    opts.pipeline_cache_dir = link_android;
    fail_linkat_empty_errno = ENOENT;
    fail_linkat_proc_errno = EACCES;
    linkat_total_calls = 0;
    linkat_proc_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(fail_linkat_empty_errno == 0 && fail_linkat_proc_errno == 0 && linkat_total_calls == 2 &&
           linkat_proc_calls == 1 && openat_excl_calls == 1);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(linkat_total_calls == 2 && openat_excl_calls == 2 && tracked_unlink_calls == 0);
    assert(find_cache_entries(link_android, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    umber_backend_close(b);

    /* 1c. linkat EXDEV also triggers O_CREAT|O_EXCL fallback without /proc/self/fd. */
    opts.pipeline_cache_dir = link_exdev;
    fail_linkat_empty_errno = EXDEV;
    linkat_total_calls = 0;
    linkat_proc_calls = 0;
    openat_excl_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(fail_linkat_empty_errno == 0 && linkat_total_calls == 1 && linkat_proc_calls == 0 && openat_excl_calls == 1);
    assert(find_cache_entries(link_exdev, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 1d. Both linkat calls returning EINVAL fall back to O_CREAT|O_EXCL for base and -glass and reload cleanly. */
    opts.pipeline_cache_dir = link_einval;
    fail_linkat_always_errno = EINVAL;
    open_tmpfile_calls = 0;
    linkat_total_calls = 0;
    linkat_proc_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(open_tmpfile_calls == 1 && linkat_total_calls == 2 && linkat_proc_calls == 1 && openat_excl_calls == 1 &&
           tracked_unlink_calls == 0);
    assert(find_cache_entries(link_einval, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    size_t einval_glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(einval_glass_size >= 40 && open_tmpfile_calls == 1 && linkat_total_calls == 2 && openat_excl_calls == 2 &&
           tracked_unlink_calls == 0);
    assert(find_cache_entries(link_einval, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fail_linkat_always_errno = 0;

    reset_last_cache_initial();
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == einval_glass_size &&
           memcmp(seeded, buf_b, einval_glass_size) == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 1e. AT_EMPTY_PATH EINVAL followed by successful /proc/self/fd linkat stays on the O_TMPFILE path. */
    opts.pipeline_cache_dir = link_einval_proc;
    fail_linkat_empty_errno = EINVAL;
    linkat_total_calls = 0;
    linkat_proc_calls = 0;
    openat_excl_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(fail_linkat_empty_errno == 0 && linkat_total_calls == 2 && linkat_proc_calls == 1 && openat_excl_calls == 0);
    assert(find_cache_entries(link_einval_proc, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 2. O_TMPFILE EOPNOTSUPP and EISDIR: publishes cleanly via O_CREAT|O_EXCL, caches no_link, and reloads. */
    const int tmp_errs[2] = {EOPNOTSUPP, EISDIR};
    const char *tmp_dirs[2] = {tmp_notsupp, tmp_eisdir};
    for (int i = 0; i < 2; i++) {
        opts.pipeline_cache_dir = tmp_dirs[i];
        fail_tmpfile_always_errno = tmp_errs[i];
        open_tmpfile_calls = 0;
        linkat_total_calls = 0;
        openat_excl_calls = 0;
        tracked_unlink_calls = 0;
        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
        g = umber_open(b, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
        assert(open_tmpfile_calls == 1 && linkat_total_calls == 0 && openat_excl_calls == 1);
        assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
        assert(open_tmpfile_calls == 1 && linkat_total_calls == 0 && openat_excl_calls == 2 &&
               tracked_unlink_calls == 0);
        assert(find_cache_entries(tmp_dirs[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);

        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
        umber_backend_close(b);
    }
    fail_tmpfile_always_errno = 0;

    /* 3a. Race / pre-existing foreign file under linkat EACCES: O_CREAT|O_EXCL EEXIST preserves bytes and stops. */
    const char *slash = strrchr(base_file, '/');
    assert(slash != NULL);
    char base_leaf[256];
    snprintf(base_leaf, sizeof base_leaf, "%s", slash);
    opts.pipeline_cache_dir = race_foreign;
    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_linkat_always_errno = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL);
    char target_path[768];
    snprintf(target_path, sizeof target_path, "%s%s", race_foreign, base_leaf);
    static const char foreign_bytes[] = "foreign-excl-preserved\n";
    FILE *ff = fopen(target_path, "wb");
    assert(ff != NULL && fwrite(foreign_bytes, 1, sizeof foreign_bytes - 1, ff) == sizeof foreign_bytes - 1);
    fclose(ff);
    pipeline_cache_data_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2 && openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(find_cache_entries(race_foreign, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(glass_file[0] == '\0');
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 2);
    char check_foreign[64] = "";
    ff = fopen(target_path, "rb");
    assert(ff != NULL && fread(check_foreign, 1, sizeof check_foreign, ff) == sizeof foreign_bytes - 1);
    fclose(ff);
    assert(memcmp(check_foreign, foreign_bytes, sizeof foreign_bytes - 1) == 0);

    /* 3b. Race / pre-existing stale file under linkat EACCES: O_CREAT|O_EXCL EEXIST preserves stale bytes. */
    opts.pipeline_cache_dir = race_stale;
    assert(find_cache_entries(link_eacces, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    uint8_t stale_bytes[65536];
    ff = fopen(base_file, "rb");
    assert(ff != NULL);
    size_t stale_len = fread(stale_bytes, 1, sizeof stale_bytes, ff);
    fclose(ff);
    assert(stale_len >= 64 + 32);
    stale_bytes[24] ^= 0xff;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL);
    snprintf(target_path, sizeof target_path, "%s%s", race_stale, base_leaf);
    ff = fopen(target_path, "wb");
    assert(ff != NULL && fwrite(stale_bytes, 1, stale_len, ff) == stale_len);
    fclose(ff);
    pipeline_cache_data_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2 && openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(find_cache_entries(race_stale, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    uint8_t stale_after[65536];
    ff = fopen(target_path, "rb");
    assert(ff != NULL && fread(stale_after, 1, sizeof stale_after, ff) == stale_len);
    fclose(ff);
    assert(memcmp(stale_after, stale_bytes, stale_len) == 0);

    /* 3c. Concurrent valid race under linkat EACCES: loser gets linkat EEXIST on A's base, reconciles it,
     *     and publishes -glass via O_CREAT|O_EXCL after linkat hits EACCES on the absent -glass name. */
    opts.pipeline_cache_dir = race_valid;
    fail_tmpfile_always_errno = 0;
    fail_linkat_always_errno = EACCES;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why), *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_t size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    assert(size_a >= 40 &&
           find_cache_entries(race_valid, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0);
    open_tmpfile_calls = 0;
    linkat_total_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    size_t size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(size_b == size_a && memcmp(buf_a, buf_b, size_a) != 0);
    assert(open_tmpfile_calls == 2 && linkat_total_calls == 3 && openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(find_cache_entries(race_valid, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    reset_last_cache_initial();
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    umber_backend_close(b);
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == size_b && memcmp(seeded, buf_b, size_b) == 0);
    fail_linkat_always_errno = 0;

    /* 4. Genuinely read-only directory (chmod 0500) disables caching cleanly after fallback openat EACCES. */
    if (geteuid() != 0) {
        assert(chmod(ro_excl, 0500) == 0);
        const int ro_tmp_errs[2] = {0, EOPNOTSUPP};
        for (int i = 0; i < 2; i++) {
            opts.pipeline_cache_dir = ro_excl;
            fail_tmpfile_always_errno = ro_tmp_errs[i];
            pipeline_cache_data_calls = 0;
            openat_excl_calls = 0;
            b = umber_vulkan_open(&opts, why, sizeof why);
            g = umber_open(b, NULL, 0, why, sizeof why);
            t = umber_offscreen_target(b, 32, 32, why, sizeof why);
            assert(b != NULL && g != NULL && t != NULL);
            assert(umber_draw(g, t, &shapes_fr, NULL) && umber_draw(g, t, &shapes_fr, NULL));
            assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
            umber_target_close(t);
            umber_close(g);
            umber_backend_close(b);
            assert(pipeline_cache_data_calls == 2 && openat_excl_calls == 1);
            assert(find_cache_entries(ro_excl, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
        }
        fail_tmpfile_always_errno = 0;
        assert(chmod(ro_excl, 0700) == 0);
    }

    /* 5a. Partial write failure after O_CREAT|O_EXCL: no unlink, subsequent load rejects corrupt without driver seed. */
    opts.pipeline_cache_dir = write_partial;
    fail_linkat_always_errno = EACCES;
    fail_excl_write_errno = ENOSPC;
    fail_excl_write_after = 64 + 8;
    fail_excl_write_armed = true;
    pipeline_cache_data_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(!fail_excl_write_armed && openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(write_partial, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size == 64 + 8);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4 && openat_excl_calls == 2 && tracked_unlink_calls == 0);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));

    reset_last_cache_initial();
    pipeline_cache_data_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=corrupt") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_create_calls == 1 && last_cache_initial_size == 0 && !last_cache_had_initial_data);
    assert(pipeline_cache_data_calls == 0 && tracked_unlink_calls == 0);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fail_linkat_always_errno = 0;

    /* 5b. Zero-byte write failure after O_CREAT|O_EXCL: no unlink, subsequent load rejects foreign without driver seed. */
    opts.pipeline_cache_dir = write_zero;
    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_excl_write_errno = EIO;
    fail_excl_write_after = 0;
    fail_excl_write_armed = true;
    tracked_unlink_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(!fail_excl_write_armed && tracked_unlink_calls == 0);
    assert(find_cache_entries(write_zero, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(tracked_unlink_calls == 0 && stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));

    reset_last_cache_initial();
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_create_calls == 1 && last_cache_initial_size == 0 && !last_cache_had_initial_data);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fail_tmpfile_always_errno = 0;

    /* 5c. fsync failure after O_CREAT|O_EXCL: no unlink, does not claim created, retries via EEXIST on teardown. */
    opts.pipeline_cache_dir = excl_fsync;
    fail_linkat_always_errno = EACCES;
    fail_excl_fsync_errno = EIO;
    pipeline_cache_data_calls = 0;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(b != NULL && g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL));
    assert(fail_excl_fsync_errno == 0 && openat_excl_calls == 1 && tracked_unlink_calls == 0 &&
           pipeline_cache_data_calls == 2);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == 4 && openat_excl_calls == 2 && tracked_unlink_calls == 0);
    fail_linkat_always_errno = 0;
    tracked_excl_fd = -1;
    stamp_pipeline_cache_payload = 0;

    remove_cache_dir(link_eacces);
    remove_cache_dir(link_android);
    remove_cache_dir(link_exdev);
    remove_cache_dir(link_einval);
    remove_cache_dir(link_einval_proc);
    remove_cache_dir(tmp_notsupp);
    remove_cache_dir(tmp_eisdir);
    remove_cache_dir(race_foreign);
    remove_cache_dir(race_stale);
    remove_cache_dir(race_valid);
    remove_cache_dir(ro_excl);
    remove_cache_dir(write_partial);
    remove_cache_dir(write_zero);
    remove_cache_dir(excl_fsync);
}

typedef struct excl_draw_args {
    umber *g;
    umber_target *t;
    const umber_frame *fr;
} excl_draw_args;

static void *excl_draw_thread(void *arg) {
    excl_draw_args *a = arg;
    assert(umber_draw(a->g, a->t, a->fr, NULL));
    assert(umber_finish(a->g, NULL));
    return NULL;
}

static void start_paused_excl_draw(pthread_t *thr, excl_draw_args *args, size_t pause_after_bytes) {
    pthread_mutex_lock(&excl_pause_lock);
    excl_pause_hit = false;
    excl_pause_release = false;
    pthread_mutex_unlock(&excl_pause_lock);
    atomic_store(&excl_pause_after, pause_after_bytes);
    atomic_store(&excl_pause_armed, true);
    assert(pthread_create(thr, NULL, excl_draw_thread, args) == 0);
    pthread_mutex_lock(&excl_pause_lock);
    while (!excl_pause_hit) {
        pthread_cond_wait(&excl_pause_cond, &excl_pause_lock);
    }
    pthread_mutex_unlock(&excl_pause_lock);
}

static void resume_paused_excl_draw(pthread_t thr) {
    pthread_mutex_lock(&excl_pause_lock);
    excl_pause_release = true;
    pthread_cond_broadcast(&excl_pause_cond);
    pthread_mutex_unlock(&excl_pause_lock);
    assert(pthread_join(thr, NULL) == 0);
}

static void check_cache_excl_concurrent_race(const char *root) {
    char flock_td[448], flock_fr[448], noflock_zero[448], noflock_part[448], noflock_fr[448];
    char perm_zero_flock[448], perm_zero_noflock[448];
    char base_file[512], glass_file[528], target_path[768], why[512] = "";
    snprintf(flock_td, sizeof flock_td, "%s/excl-conc-flock-td", root);
    snprintf(flock_fr, sizeof flock_fr, "%s/excl-conc-flock-fr", root);
    snprintf(noflock_zero, sizeof noflock_zero, "%s/excl-conc-noflock-zero", root);
    snprintf(noflock_part, sizeof noflock_part, "%s/excl-conc-noflock-part", root);
    snprintf(noflock_fr, sizeof noflock_fr, "%s/excl-conc-noflock-fr", root);
    snprintf(perm_zero_flock, sizeof perm_zero_flock, "%s/excl-perm-zero-flock", root);
    snprintf(perm_zero_noflock, sizeof perm_zero_noflock, "%s/excl-perm-zero-noflock", root);
    assert(mkdir(flock_td, 0700) == 0 && mkdir(flock_fr, 0700) == 0);
    assert(mkdir(noflock_zero, 0700) == 0 && mkdir(noflock_part, 0700) == 0 && mkdir(noflock_fr, 0700) == 0);
    assert(mkdir(perm_zero_flock, 0700) == 0 && mkdir(perm_zero_noflock, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame glass_fr = {.commands = cmds, .count = 2, .lenses = &lens, .lens_count = 1};
    uint8_t buf_b[65536], seeded[65536];
    struct stat st_mid = {0}, st_base = {0}, st_now = {0};

    stamp_pipeline_cache_payload = 200;

    /* 1a. Cooperating flock (O_TMPFILE EOPNOTSUPP): A pauses at 0 bytes holding LOCK_EX; B hits EWOULDBLOCK on
     *     frame flush, C hits LOCK_SH EWOULDBLOCK on open; after A finishes, B closes and publishes -glass. */
    opts.pipeline_cache_dir = flock_td;
    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_linkat_always_errno = 0;
    fail_flock_always_errno = 0;
    openat_excl_calls = 0;
    flock_busy_hits = 0;
    tracked_unlink_calls = 0;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why), *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

    pthread_t thr;
    excl_draw_args args = {ga, ta, &shapes_fr};
    start_paused_excl_draw(&thr, &args, 0);
    assert(find_cache_entries(flock_td, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_mid) == 0 && st_mid.st_size == 0 && openat_excl_calls == 1);

    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(flock_busy_hits >= 1 && openat_excl_calls == 1 && tracked_unlink_calls == 0);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    assert(find_cache_entries(flock_td, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    /* Opening and closing a third backend while A holds LOCK_EX neither misclassifies foreign nor blocks. */
    unsigned busy_before_c = flock_busy_hits;
    umber_backend *c = umber_vulkan_open(&opts, why, sizeof why);
    assert(c != NULL && flock_busy_hits > busy_before_c);
    assert(strstr(umber_vulkan_describe(c), "pipeline_cache=absent") != NULL);
    umber_backend_close(c);

    resume_paused_excl_draw(thr);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    size_t glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(glass_size >= 40 && tracked_unlink_calls == 0);
    assert(find_cache_entries(flock_td, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    reset_last_cache_initial();
    umber_backend *d = umber_vulkan_open(&opts, why, sizeof why);
    assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
    umber_backend_close(d);
    size_t got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);

    /* 1b. Cooperating flock (linkat EACCES): B settles -glass on the next frame after A releases LOCK_EX,
     *     before teardown, with zero further exports on subsequent frames or close. */
    opts.pipeline_cache_dir = flock_fr;
    fail_tmpfile_always_errno = 0;
    fail_linkat_always_errno = EACCES;
    fail_flock_always_errno = 0;
    openat_excl_calls = 0;
    flock_busy_hits = 0;
    tracked_unlink_calls = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

    args = (excl_draw_args){ga, ta, &shapes_fr};
    start_paused_excl_draw(&thr, &args, 0);
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(flock_busy_hits >= 1 && openat_excl_calls == 1);
    resume_paused_excl_draw(thr);
    assert(find_cache_entries(flock_fr, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);

    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(find_cache_entries(flock_fr, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    unsigned settled_exports = pipeline_cache_data_calls;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    assert(pipeline_cache_data_calls == settled_exports && tracked_unlink_calls == 0);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    reset_last_cache_initial();
    d = umber_vulkan_open(&opts, why, sizeof why);
    assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
    umber_backend_close(d);
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);

    /* 2a. Unlocked / flock EOPNOTSUPP + O_TMPFILE EOPNOTSUPP: A pauses at 0 bytes, B gets EEXIST on 0-byte file,
     *     defers refusal instead of disabling, then publishes -glass cleanly on teardown once A finishes. */
    opts.pipeline_cache_dir = noflock_zero;
    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_linkat_always_errno = 0;
    fail_flock_always_errno = EOPNOTSUPP;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

    args = (excl_draw_args){ga, ta, &shapes_fr};
    start_paused_excl_draw(&thr, &args, 0);
    assert(find_cache_entries(noflock_zero, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_mid) == 0 && st_mid.st_size == 0);

    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(openat_excl_calls == 2 && tracked_unlink_calls == 0);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    assert(find_cache_entries(noflock_zero, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    resume_paused_excl_draw(thr);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(glass_size >= 40 && tracked_unlink_calls == 0);
    assert(find_cache_entries(noflock_zero, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    reset_last_cache_initial();
    d = umber_vulkan_open(&opts, why, sizeof why);
    assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
    umber_backend_close(d);
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);

    /* 2b. Unlocked partial payload (64 + 8 bytes) under linkat EACCES (kernel returns EEXIST before EACCES):
     *     B defers via linkat EEXIST with bounded frame retry cap, stops per-frame retries past cap,
     *     then reconciles base and publishes -glass via O_CREAT|O_EXCL on teardown once A completes. */
    opts.pipeline_cache_dir = noflock_part;
    fail_tmpfile_always_errno = 0;
    fail_linkat_always_errno = EACCES;
    fail_flock_always_errno = EOPNOTSUPP;
    openat_excl_calls = 0;
    linkat_total_calls = 0;
    tracked_unlink_calls = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

    args = (excl_draw_args){ga, ta, &shapes_fr};
    start_paused_excl_draw(&thr, &args, 64 + 8);
    assert(find_cache_entries(noflock_part, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_mid) == 0 && st_mid.st_size == 64 + 8);
    unsigned base_linkats = linkat_total_calls;

    for (unsigned f = 0; f < 5; f++) {
        assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
        assert(linkat_total_calls == base_linkats + 1u + f && openat_excl_calls == 1);
    }
    unsigned capped_exports = pipeline_cache_data_calls;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(linkat_total_calls == base_linkats + 5 && openat_excl_calls == 1 &&
           pipeline_cache_data_calls == capped_exports);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);

    resume_paused_excl_draw(thr);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 64 + 8);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(glass_size >= 40 && tracked_unlink_calls == 0);
    assert(find_cache_entries(noflock_part, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    reset_last_cache_initial();
    d = umber_vulkan_open(&opts, why, sizeof why);
    assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
    umber_backend_close(d);
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);

    /* 2c. Unlocked 0-byte EEXIST settles -glass on the next frame once A finishes, without waiting for teardown. */
    opts.pipeline_cache_dir = noflock_fr;
    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_linkat_always_errno = 0;
    fail_flock_always_errno = EOPNOTSUPP;
    openat_excl_calls = 0;
    tracked_unlink_calls = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);

    args = (excl_draw_args){ga, ta, &shapes_fr};
    start_paused_excl_draw(&thr, &args, 0);
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(openat_excl_calls == 2);
    resume_paused_excl_draw(thr);
    assert(find_cache_entries(noflock_fr, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);

    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    glass_size = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(find_cache_entries(noflock_fr, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && cache_stat_same(&st_base, &st_now));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(tracked_unlink_calls == 0);

    reset_last_cache_initial();
    d = umber_vulkan_open(&opts, why, sizeof why);
    assert(d != NULL && strstr(umber_vulkan_describe(d), "pipeline_cache=loaded") != NULL);
    umber_backend_close(d);
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && got == glass_size && memcmp(seeded, buf_b, glass_size) == 0);

    /* 3. Permanent 0-byte file appearing after open: stops per-frame retries after cap and refuses on teardown
     *    without modifying bytes or writing -glass (with and without flock). */
    const char *slash = strrchr(base_file, '/');
    assert(slash != NULL);
    char base_leaf[256];
    snprintf(base_leaf, sizeof base_leaf, "%s", slash);
    const char *perm_dirs[2] = {perm_zero_flock, perm_zero_noflock};
    const int perm_flock_errs[2] = {0, EOPNOTSUPP};
    for (int mode = 0; mode < 2; mode++) {
        opts.pipeline_cache_dir = perm_dirs[mode];
        fail_tmpfile_always_errno = EOPNOTSUPP;
        fail_linkat_always_errno = 0;
        fail_flock_always_errno = perm_flock_errs[mode];
        openat_excl_calls = 0;
        tracked_unlink_calls = 0;
        b = umber_vulkan_open(&opts, why, sizeof why);
        gb = umber_open(b, NULL, 0, why, sizeof why);
        tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(b != NULL && gb != NULL && tb != NULL);
        snprintf(target_path, sizeof target_path, "%s%s", perm_dirs[mode], base_leaf);
        FILE *zf = fopen(target_path, "wb");
        assert(zf != NULL);
        fclose(zf);
        assert(stat(target_path, &st_base) == 0 && st_base.st_size == 0);
        for (unsigned f = 0; f < 5; f++) {
            assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
            assert(openat_excl_calls == 1u + f);
        }
        unsigned before_idle = pipeline_cache_data_calls;
        assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
        assert(openat_excl_calls == 5 && pipeline_cache_data_calls == before_idle);
        umber_target_close(tb);
        umber_close(gb);
        umber_backend_close(b);
        assert(openat_excl_calls == 6 && tracked_unlink_calls == 0);
        assert(find_cache_entries(perm_dirs[mode], base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
        assert(glass_file[0] == '\0');
        assert(stat(target_path, &st_now) == 0 && st_now.st_size == 0 && cache_stat_same(&st_base, &st_now));
    }

    fail_tmpfile_always_errno = 0;
    fail_linkat_always_errno = 0;
    fail_flock_always_errno = 0;
    tracked_excl_fd = -1;
    stamp_pipeline_cache_payload = 0;

    remove_cache_dir(flock_td);
    remove_cache_dir(flock_fr);
    remove_cache_dir(noflock_zero);
    remove_cache_dir(noflock_part);
    remove_cache_dir(noflock_fr);
    remove_cache_dir(perm_zero_flock);
    remove_cache_dir(perm_zero_noflock);
}

typedef struct cache_repair_snap {
    struct stat st;
    uint8_t bytes[65536];
} cache_repair_snap;

static void cache_repair_read_snap(const char *path, cache_repair_snap *out) {
    memset(out, 0, sizeof *out);
    FILE *f = fopen(path, "rb");
    assert(f != NULL && fstat(fileno(f), &out->st) == 0 && S_ISREG(out->st.st_mode));
    assert(out->st.st_size >= 0 && (size_t)out->st.st_size <= sizeof out->bytes);
    if (out->st.st_size > 0) {
        assert(fread(out->bytes, 1, (size_t)out->st.st_size, f) == (size_t)out->st.st_size && !ferror(f));
    }
    assert(fclose(f) == 0);
}

static void cache_repair_assert_same(const char *path, const cache_repair_snap *saved) {
    cache_repair_snap now;
    cache_repair_read_snap(path, &now);
    assert(cache_stat_same(&now.st, &saved->st) && now.st.st_dev == saved->st.st_dev);
    assert(now.st.st_size == saved->st.st_size &&
           (now.st.st_size == 0 || memcmp(now.bytes, saved->bytes, (size_t)now.st.st_size) == 0));
}

static void cache_repair_assert_seed(const cache_repair_snap *winner) {
    uint8_t seeded[65536];
    size_t got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && winner->st.st_size >= 64 + 32);
    size_t want = (size_t)winner->st.st_size - 64;
    assert(last_cache_had_initial_data && got == want && memcmp(seeded, winner->bytes + 64, want) == 0);
}

static void cache_repair_recover_device(umber *g, umber_target *t, const umber_frame *fr) {
    reset_last_cache_initial();
    lose_fence = true;
    (void)umber_target_ready(t);
    assert(!lose_fence);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL && umber_draw(g, t, fr, rec) && umber_finish(g, NULL));
    assert(rec->recovered_devices == 1 && pipeline_cache_create_calls == 1);
    umber_forget_record(g, rec);
    free(rec);
}

typedef struct cache_repair_stderr {
    int saved_fd;
    int tmp_fd;
    char path[512];
} cache_repair_stderr;

static void cache_repair_stderr_begin(cache_repair_stderr *cap, const char *root, const char *tag) {
    snprintf(cap->path, sizeof cap->path, "%s/%s.stderr", root, tag);
    cap->tmp_fd = open(cap->path, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    assert(cap->tmp_fd >= 0);
    fflush(stderr);
    cap->saved_fd = dup(STDERR_FILENO);
    assert(cap->saved_fd >= 0 && dup2(cap->tmp_fd, STDERR_FILENO) >= 0);
}

static void cache_repair_stderr_end(cache_repair_stderr *cap, char *buf, size_t cap_size) {
    fflush(stderr);
    assert(dup2(cap->saved_fd, STDERR_FILENO) >= 0);
    close(cap->saved_fd);
    assert(lseek(cap->tmp_fd, 0, SEEK_SET) == 0);
    ssize_t n = read(cap->tmp_fd, buf, cap_size - 1);
    assert(n >= 0);
    buf[n] = '\0';
    close(cap->tmp_fd);
    unsigned saved_unlinks = tracked_unlink_calls;
    assert(unlink(cap->path) == 0);
    tracked_unlink_calls = saved_unlinks;
}

static void check_cache_repair_glass_survival(const char *root) {
    char d_partial[448], d_corrupt[448], d_ok[448], d_empty[448];
    char base_file[512], glass_file[528], aside[600], why[512] = "";
    snprintf(d_partial, sizeof d_partial, "%s/rep-glass-partial", root);
    snprintf(d_corrupt, sizeof d_corrupt, "%s/rep-glass-corrupt", root);
    snprintf(d_ok, sizeof d_ok, "%s/rep-glass-ok", root);
    snprintf(d_empty, sizeof d_empty, "%s/rep-glass-empty", root);
    assert(mkdir(d_partial, 0700) == 0 && mkdir(d_corrupt, 0700) == 0);
    assert(mkdir(d_ok, 0700) == 0 && mkdir(d_empty, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame glass_fr = {.commands = cmds, .count = 2, .lenses = &lens, .lens_count = 1};
    cache_repair_snap base_snap, glass_snap;

    fail_tmpfile_always_errno = EOPNOTSUPP;
    fail_flock_always_errno = 0;

    /* 1a. Recognizable interrupted 72-byte -glass at startup refuses -glass while seeding from exact valid base. */
    opts.pipeline_cache_dir = d_partial;
    tracked_unlink_calls = 0;
    umber_backend *w = umber_vulkan_open(&opts, why, sizeof why);
    umber *gw = umber_open(w, NULL, 0, why, sizeof why);
    umber_target *tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL));
    assert(find_cache_entries(d_partial, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    fail_excl_write_after = 72;
    fail_excl_write_errno = ENOSPC;
    fail_excl_write_armed = true;
    assert(umber_draw(gw, tw, &glass_fr, NULL) && umber_finish(gw, NULL));
    assert(!fail_excl_write_armed);
    assert(find_cache_entries(d_partial, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    cache_repair_read_snap(glass_file, &glass_snap);
    assert(glass_snap.st.st_size == 72);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    cache_repair_assert_same(base_file, &base_snap);
    cache_repair_assert_same(glass_file, &glass_snap);

    reset_last_cache_initial();
    openat_excl_calls = 0;
    umber_backend *r = umber_vulkan_open(&opts, why, sizeof why);
    assert(r != NULL && strstr(umber_vulkan_describe(r), "pipeline_cache=corrupt") != NULL);
    umber *gr = umber_open(r, NULL, 0, why, sizeof why);
    umber_target *tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(gr != NULL && tr != NULL && umber_draw(gr, tr, &glass_fr, NULL) && umber_finish(gr, NULL));
    cache_repair_assert_seed(&base_snap);
    assert(openat_excl_calls == 0);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    assert(openat_excl_calls == 0 && tracked_unlink_calls == 0);
    cache_repair_assert_same(base_file, &base_snap);
    cache_repair_assert_same(glass_file, &glass_snap);

    /* 1b. Frame-time refusal of checksum-invalid complete -glass retains exact base seed across same-device recovery. */
    opts.pipeline_cache_dir = d_corrupt;
    tracked_unlink_calls = 0;
    w = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL));
    assert(find_cache_entries(d_corrupt, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    assert(umber_draw(gw, tw, &glass_fr, NULL) && umber_finish(gw, NULL));
    assert(find_cache_entries(d_corrupt, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    cache_repair_read_snap(glass_file, &glass_snap);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);

    snprintf(aside, sizeof aside, "%s/fixture", d_corrupt);
    assert(rename(glass_file, aside) == 0);
    reset_last_cache_initial();
    r = umber_vulkan_open(&opts, why, sizeof why);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(r != NULL && gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL));
    cache_repair_assert_seed(&base_snap);
    FILE *cf = fopen(aside, "r+b");
    assert(cf != NULL && fseek(cf, -1, SEEK_END) == 0);
    assert(fputc(glass_snap.bytes[glass_snap.st.st_size - 1] ^ 1, cf) != EOF && fclose(cf) == 0);
    assert(rename(aside, glass_file) == 0);
    cache_repair_read_snap(glass_file, &glass_snap);
    openat_excl_calls = 0;
    cache_repair_stderr cap;
    char err_buf[4096];
    cache_repair_stderr_begin(&cap, root, "glass-corrupt");
    assert(umber_draw(gr, tr, &glass_fr, NULL));
    cache_repair_stderr_end(&cap, err_buf, sizeof err_buf);
    assert(openat_excl_calls == 1 && strstr(err_buf, "is damaged") != NULL);
    cache_repair_recover_device(gr, tr, &shapes_fr);
    assert(strstr(umber_vulkan_describe(r), "pipeline_cache=corrupt") != NULL);
    cache_repair_assert_seed(&base_snap);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    assert(openat_excl_calls == 1 && tracked_unlink_calls == 0);
    cache_repair_assert_same(base_file, &base_snap);
    cache_repair_assert_same(glass_file, &glass_snap);

    /* 1c. Negative controls: valid complete -glass still wins; empty 0-byte -glass under held lock refuses without base. */
    opts.pipeline_cache_dir = d_ok;
    tracked_unlink_calls = 0;
    w = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL) &&
           umber_draw(gw, tw, &glass_fr, NULL) && umber_finish(gw, NULL));
    assert(find_cache_entries(d_ok, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    cache_repair_read_snap(base_file, &base_snap);
    cache_repair_read_snap(glass_file, &glass_snap);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    reset_last_cache_initial();
    r = umber_vulkan_open(&opts, why, sizeof why);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(r != NULL && gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL) && umber_finish(gr, NULL));
    cache_repair_assert_seed(&glass_snap);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    assert(tracked_unlink_calls == 0);
    cache_repair_assert_same(base_file, &base_snap);
    cache_repair_assert_same(glass_file, &glass_snap);

    opts.pipeline_cache_dir = d_empty;
    tracked_unlink_calls = 0;
    w = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL) && umber_finish(gw, NULL));
    assert(find_cache_entries(d_empty, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    snprintf(glass_file, sizeof glass_file, "%s-glass", base_file);
    FILE *ef = fopen(glass_file, "wb");
    assert(ef != NULL && fclose(ef) == 0);
    cache_repair_read_snap(glass_file, &glass_snap);
    assert(glass_snap.st.st_size == 0);
    reset_last_cache_initial();
    r = umber_vulkan_open(&opts, why, sizeof why);
    assert(r != NULL && strstr(umber_vulkan_describe(r), "pipeline_cache=foreign") != NULL);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL) && umber_finish(gr, NULL));
    assert(pipeline_cache_create_calls == 1 && !last_cache_had_initial_data && last_cache_initial_size == 0);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    assert(tracked_unlink_calls == 0);
    cache_repair_assert_same(base_file, &base_snap);
    cache_repair_assert_same(glass_file, &glass_snap);

    fail_tmpfile_always_errno = 0;
    remove_cache_dir(d_partial);
    remove_cache_dir(d_corrupt);
    remove_cache_dir(d_ok);
    remove_cache_dir(d_empty);
}

static void check_cache_repair_unlocked_and_sync(const char *root) {
    char d_overlap[4][448], d_enolck[448], d_persist[448], d_sync[448], d_sync2[448], d_unowned[448];
    char base_file[512], glass_file[528], why[512] = "", err_buf[4096];
    const char *overlap_names[4] = {"rep-base-zero", "rep-base-short", "rep-glass-zero", "rep-glass-short"};
    for (int i = 0; i < 4; i++) {
        snprintf(d_overlap[i], sizeof d_overlap[i], "%s/%s", root, overlap_names[i]);
        assert(mkdir(d_overlap[i], 0700) == 0);
    }
    snprintf(d_enolck, sizeof d_enolck, "%s/rep-enolck", root);
    snprintf(d_persist, sizeof d_persist, "%s/rep-persist", root);
    snprintf(d_sync, sizeof d_sync, "%s/rep-sync-eio", root);
    snprintf(d_sync2, sizeof d_sync2, "%s/rep-sync-eio2", root);
    snprintf(d_unowned, sizeof d_unowned, "%s/rep-sync-unowned", root);
    assert(mkdir(d_enolck, 0700) == 0 && mkdir(d_persist, 0700) == 0 && mkdir(d_sync, 0700) == 0);
    assert(mkdir(d_sync2, 0700) == 0 && mkdir(d_unowned, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame glass_fr = {.commands = cmds, .count = 2, .lenses = &lens, .lens_count = 1};
    cache_repair_snap base_snap, winner_snap;
    cache_repair_stderr cap;

    fail_tmpfile_always_errno = EOPNOTSUPP;

    /* 2a/2b. Unlocked startup overlap (base-zero, base-short, glass-zero, glass-short): zero warnings, exact winner. */
    for (int i = 0; i < 4; i++) {
        bool second = i >= 2;
        size_t prefix = (i & 1) ? 72 : 0;
        opts.pipeline_cache_dir = d_overlap[i];
        fail_flock_always_errno = EOPNOTSUPP;
        tracked_unlink_calls = 0;

        umber_backend *w = umber_vulkan_open(&opts, why, sizeof why);
        umber *gw = umber_open(w, NULL, 0, why, sizeof why);
        umber_target *tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
        assert(w != NULL && gw != NULL && tw != NULL);
        if (second) {
            assert(umber_draw(gw, tw, &shapes_fr, NULL) && umber_finish(gw, NULL));
            assert(find_cache_entries(d_overlap[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
            cache_repair_read_snap(base_file, &base_snap);
        }
        pthread_t thr;
        excl_draw_args args = {gw, tw, second ? &glass_fr : &shapes_fr};
        start_paused_excl_draw(&thr, &args, prefix);
        assert(find_cache_entries(d_overlap[i], base_file, sizeof base_file, glass_file, sizeof glass_file) ==
               (second ? 2 : 1));
        const char *win_path = second ? glass_file : base_file;
        struct stat st_mid = {0};
        assert(stat(win_path, &st_mid) == 0 && st_mid.st_size == (off_t)prefix);

        reset_last_cache_initial();
        cache_repair_stderr_begin(&cap, root, overlap_names[i]);
        umber_backend *r = umber_vulkan_open(&opts, why, sizeof why);
        umber *gr = umber_open(r, NULL, 0, why, sizeof why);
        umber_target *tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
        assert(r != NULL && gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL));
        if (second) {
            assert(strstr(umber_vulkan_describe(r), "pipeline_cache=loaded") != NULL);
            cache_repair_assert_seed(&base_snap);
        } else {
            assert(strstr(umber_vulkan_describe(r), "pipeline_cache=absent") != NULL);
            assert(pipeline_cache_create_calls == 1 && !last_cache_had_initial_data && last_cache_initial_size == 0);
        }
        resume_paused_excl_draw(thr);
        cache_repair_read_snap(win_path, &winner_snap);
        assert(winner_snap.st.st_size >= 104 && winner_snap.st.st_ino == st_mid.st_ino);
        for (int f = 0; f < 4; f++) {
            assert(umber_draw(gr, tr, second ? &glass_fr : &shapes_fr, NULL));
        }
        cache_repair_recover_device(gr, tr, &shapes_fr);
        cache_repair_assert_seed(&winner_snap);
        if (!second) {
            assert(umber_draw(gr, tr, &glass_fr, NULL) && umber_finish(gr, NULL));
        }
        umber_target_close(tr);
        umber_close(gr);
        umber_backend_close(r);
        cache_repair_stderr_end(&cap, err_buf, sizeof err_buf);
        assert(err_buf[0] == '\0');
        umber_target_close(tw);
        umber_close(gw);
        umber_backend_close(w);
        assert(tracked_unlink_calls == 0);
        assert(find_cache_entries(d_overlap[i], base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
        cache_repair_assert_same(second ? glass_file : base_file, &winner_snap);
        if (second) {
            cache_repair_assert_same(base_file, &base_snap);
        }
    }

    /* 2c. Transient flock failure (ENOLCK) skips startup read without warning or disabling; publication recovers. */
    opts.pipeline_cache_dir = d_enolck;
    fail_flock_always_errno = ENOLCK;
    tracked_unlink_calls = 0;
    cache_repair_stderr_begin(&cap, root, "enolck");
    umber_backend *r = umber_vulkan_open(&opts, why, sizeof why);
    assert(r != NULL && strstr(umber_vulkan_describe(r), "pipeline_cache=absent") != NULL);
    umber *gr = umber_open(r, NULL, 0, why, sizeof why);
    umber_target *tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL));
    assert(find_cache_entries(d_enolck, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    fail_flock_always_errno = 0;
    assert(umber_draw(gr, tr, &glass_fr, NULL) && umber_finish(gr, NULL));
    assert(find_cache_entries(d_enolck, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    cache_repair_stderr_end(&cap, err_buf, sizeof err_buf);
    assert(err_buf[0] == '\0' && tracked_unlink_calls == 0);

    /* 2d. Persistent 72-byte base under EOPNOTSUPP stops frame retries, warns at teardown, never writes -glass. */
    opts.pipeline_cache_dir = d_persist;
    fail_flock_always_errno = EOPNOTSUPP;
    tracked_unlink_calls = 0;
    umber_backend *w = umber_vulkan_open(&opts, why, sizeof why);
    umber *gw = umber_open(w, NULL, 0, why, sizeof why);
    umber_target *tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    fail_excl_write_after = 72;
    fail_excl_write_errno = ENOSPC;
    fail_excl_write_armed = true;
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL));
    assert(!fail_excl_write_armed);
    assert(find_cache_entries(d_persist, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    assert(base_snap.st.st_size == 72);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);

    reset_last_cache_initial();
    cache_repair_stderr_begin(&cap, root, "persist");
    r = umber_vulkan_open(&opts, why, sizeof why);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(r != NULL && gr != NULL && tr != NULL);
    for (int f = 0; f < 12; f++) {
        assert(umber_draw(gr, tr, &glass_fr, NULL));
    }
    unsigned cap_attempts = openat_excl_calls;
    for (int f = 0; f < 4; f++) {
        assert(umber_draw(gr, tr, &glass_fr, NULL));
    }
    assert(openat_excl_calls == cap_attempts);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    cache_repair_stderr_end(&cap, err_buf, sizeof err_buf);
    assert(strstr(err_buf, "is damaged") != NULL);
    assert(pipeline_cache_create_calls == 1 && !last_cache_had_initial_data && last_cache_initial_size == 0);
    assert(find_cache_entries(d_persist, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_assert_same(base_file, &base_snap);
    assert(tracked_unlink_calls == 0);

    /* 3a. sync-eio: owned fallback entry requires a later successful fsync of the exact same inode before settling. */
    opts.pipeline_cache_dir = d_sync;
    fail_flock_always_errno = 0;
    tracked_unlink_calls = 0;
    tracked_fsync_successes = 0;
    tracked_fsync_failures = 0;
    tracked_fsync_dev = 0;
    tracked_fsync_ino = 0;
    tracked_fsync_auto_excl = true;
    track_fsync_inode = true;
    fail_excl_fsync_errno = EIO;
    w = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL));
    assert(find_cache_entries(d_sync, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    assert((unsigned long long)base_snap.st.st_dev == tracked_fsync_dev &&
           (unsigned long long)base_snap.st.st_ino == tracked_fsync_ino);
    assert(tracked_fsync_failures == 1 && tracked_fsync_successes == 0);
    assert(umber_draw(gw, tw, &shapes_fr, NULL) && umber_finish(gw, NULL));
    assert(tracked_fsync_successes == 0);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    assert(tracked_fsync_failures == 1 && tracked_fsync_successes == 1 && tracked_unlink_calls == 0);
    reset_last_cache_initial();
    r = umber_vulkan_open(&opts, why, sizeof why);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(r != NULL && gr != NULL && tr != NULL && umber_draw(gr, tr, &shapes_fr, NULL) && umber_finish(gr, NULL));
    cache_repair_assert_seed(&base_snap);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    cache_repair_assert_same(base_file, &base_snap);

    /* 3b. Repeated sync EIO keeps owned entry unsettled and defers -glass until a later fsync succeeds. */
    opts.pipeline_cache_dir = d_sync2;
    tracked_unlink_calls = 0;
    tracked_fsync_successes = 0;
    tracked_fsync_failures = 0;
    tracked_fsync_dev = 0;
    tracked_fsync_ino = 0;
    tracked_fsync_auto_excl = true;
    fail_excl_fsync_errno = EIO;
    w = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    assert(w != NULL && gw != NULL && tw != NULL && umber_draw(gw, tw, &shapes_fr, NULL));
    assert(tracked_fsync_failures == 1 && tracked_fsync_successes == 0);
    fail_fsync_errno = EIO;
    assert(umber_draw(gw, tw, &glass_fr, NULL) && umber_finish(gw, NULL));
    assert(fail_fsync_errno == 0 && tracked_fsync_failures == 2 && tracked_fsync_successes == 0);
    assert(find_cache_entries(d_sync2, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    assert(tracked_fsync_failures == 2 && tracked_fsync_successes == 1 && tracked_unlink_calls == 0);
    assert(find_cache_entries(d_sync2, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);

    /* 3c. Negative control: ordinary EEXIST loser must not call fsync on an unowned pre-existing cache inode. */
    opts.pipeline_cache_dir = d_unowned;
    tracked_unlink_calls = 0;
    track_fsync_inode = false;
    w = umber_vulkan_open(&opts, why, sizeof why);
    r = umber_vulkan_open(&opts, why, sizeof why);
    gw = umber_open(w, NULL, 0, why, sizeof why);
    tw = umber_offscreen_target(w, 32, 32, why, sizeof why);
    gr = umber_open(r, NULL, 0, why, sizeof why);
    tr = umber_offscreen_target(r, 32, 32, why, sizeof why);
    assert(w != NULL && r != NULL && gw != NULL && tw != NULL && gr != NULL && tr != NULL);
    assert(umber_draw(gw, tw, &shapes_fr, NULL) && umber_finish(gw, NULL));
    assert(find_cache_entries(d_unowned, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    cache_repair_read_snap(base_file, &base_snap);
    tracked_fsync_dev = (unsigned long long)base_snap.st.st_dev;
    tracked_fsync_ino = (unsigned long long)base_snap.st.st_ino;
    tracked_fsync_successes = 0;
    tracked_fsync_failures = 0;
    tracked_fsync_auto_excl = false;
    track_fsync_inode = true;
    assert(umber_draw(gr, tr, &shapes_fr, NULL));
    cache_repair_recover_device(gr, tr, &shapes_fr);
    cache_repair_assert_seed(&base_snap);
    umber_target_close(tr);
    umber_close(gr);
    umber_backend_close(r);
    umber_target_close(tw);
    umber_close(gw);
    umber_backend_close(w);
    assert(tracked_fsync_successes == 0 && tracked_fsync_failures == 0 && tracked_unlink_calls == 0);
    cache_repair_assert_same(base_file, &base_snap);

    track_fsync_inode = false;
    tracked_fsync_auto_excl = false;
    fail_tmpfile_always_errno = 0;
    fail_flock_always_errno = 0;
    fail_excl_fsync_errno = 0;
    fail_fsync_errno = 0;
    tracked_excl_fd = -1;

    for (int i = 0; i < 4; i++) {
        remove_cache_dir(d_overlap[i]);
    }
    remove_cache_dir(d_enolck);
    remove_cache_dir(d_persist);
    remove_cache_dir(d_sync);
    remove_cache_dir(d_sync2);
    remove_cache_dir(d_unowned);
}

static void check_cache_publication_repairs(const char *root) {
    stamp_pipeline_cache_payload = 300;
    check_cache_repair_glass_survival(root);
    check_cache_repair_unlocked_and_sync(root);
    stamp_pipeline_cache_payload = 0;
}

#ifdef UMBER_TEST_WRAP_MALLOC
static size_t write_padded_cache_copy(const char *src, const char *dst, size_t pad_bytes) {
    uint8_t raw[65536];
    FILE *rf = fopen(src, "rb");
    assert(rf != NULL);
    size_t raw_len = fread(raw, 1, sizeof raw - pad_bytes, rf);
    fclose(rf);
    assert(raw_len >= 64 + 32 && raw_len + pad_bytes <= sizeof raw);
    memset(raw + raw_len, 0, pad_bytes);
    uint32_t pipes = 0;
    memcpy(&pipes, raw + 44, sizeof pipes);
    uint64_t new_payload_size = (uint64_t)(raw_len - 64 + pad_bytes);
    uint64_t new_sum = test_cache_fnv(pipes, raw + 64, (size_t)new_payload_size);
    memcpy(raw + 48, &new_payload_size, sizeof new_payload_size);
    memcpy(raw + 56, &new_sum, sizeof new_sum);
    FILE *wf = fopen(dst, "wb");
    assert(wf != NULL && fwrite(raw, 1, raw_len + pad_bytes, wf) == raw_len + pad_bytes);
    fclose(wf);
    return (size_t)new_payload_size;
}

static umber_backend *open_capturing_stderr(const umber_vulkan_options *opts, char *why, size_t why_size,
                                            const char *err_file, char *err_buf, size_t err_cap) {
    int tmpfd = open(err_file, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    assert(tmpfd >= 0);
    fflush(stderr);
    int saved = dup(STDERR_FILENO);
    assert(saved >= 0 && dup2(tmpfd, STDERR_FILENO) >= 0);
    umber_backend *b = umber_vulkan_open(opts, why, why_size);
    fflush(stderr);
    assert(dup2(saved, STDERR_FILENO) >= 0);
    close(saved);
    assert(lseek(tmpfd, 0, SEEK_SET) == 0);
    ssize_t n = read(tmpfd, err_buf, err_cap - 1);
    assert(n >= 0);
    err_buf[n] = '\0';
    close(tmpfd);
    assert(unlink(err_file) == 0);
    return b;
}

static void test_pipeline_cache_oom(void) {
    const char *tmp = getenv("TMPDIR");
    if (tmp == NULL || tmp[0] == '\0') {
        tmp = "/tmp";
    }
    char root[384], base_oom[448], glass_oom[448], load_base[448], load_glass[448], load_peek[448], err_file[448];
    char base_file[512], glass_file[528], dst_file[528], why[512] = "", stderr_buf[4096];
    snprintf(root, sizeof root, "%s/umber-cache-oom-XXXXXX", tmp);
    assert(mkdtemp(root) != NULL);
    snprintf(base_oom, sizeof base_oom, "%s/base-oom", root);
    snprintf(glass_oom, sizeof glass_oom, "%s/glass-oom", root);
    snprintf(load_base, sizeof load_base, "%s/load-base", root);
    snprintf(load_glass, sizeof load_glass, "%s/load-glass", root);
    snprintf(load_peek, sizeof load_peek, "%s/load-peek", root);
    snprintf(err_file, sizeof err_file, "%s/stderr.log", root);
    assert(mkdir(base_oom, 0700) == 0 && mkdir(glass_oom, 0700) == 0);
    assert(mkdir(load_base, 0700) == 0 && mkdir(load_glass, 0700) == 0 && mkdir(load_peek, 0700) == 0);

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame glass_fr = {.commands = cmds, .count = 2, .lenses = &lens, .lens_count = 1};
    uint8_t buf_a[65536], buf_b[65536], buf_c[65536], seeded[65536];

    track_pipeline_cache_data = true;
    track_pipeline_cache_create = true;
    stamp_pipeline_cache_payload = 70;

    /* 1. OOM reading EEXIST base winner: does not mark corrupt or disable; retries on teardown and writes -glass. */
    opts.pipeline_cache_dir = base_oom;
    pipeline_cache_data_calls = 0;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why), *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_t size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    assert(size_a >= 40 &&
           find_cache_entries(base_oom, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);

    fail_malloc_eexist_size = size_a;
    arm_malloc_fail_on_eexist = true;
    malloc_oom_hits = 0;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(malloc_oom_hits == 1 && !arm_malloc_fail_on_eexist);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=corrupt") == NULL);
    assert(find_cache_entries(base_oom, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    unsigned after_oom = pipeline_cache_data_calls;
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    assert(pipeline_cache_data_calls == after_oom);

    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    size_t size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    assert(pipeline_cache_data_calls == after_oom + 2);
    assert(find_cache_entries(base_oom, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    reset_last_cache_initial();
    umber_backend *check_b = umber_vulkan_open(&opts, why, sizeof why);
    assert(check_b != NULL && strstr(umber_vulkan_describe(check_b), "pipeline_cache=loaded") != NULL);
    umber *gcb = umber_open(check_b, NULL, 0, why, sizeof why);
    umber_target *tcb = umber_offscreen_target(check_b, 32, 32, why, sizeof why);
    assert(gcb != NULL && tcb != NULL && umber_draw(gcb, tcb, &glass_fr, NULL) && umber_finish(gcb, NULL));
    size_t got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && last_cache_had_initial_data && got == size_b &&
           memcmp(seeded, buf_b, size_b) == 0);
    umber_target_close(tcb);
    umber_close(gcb);
    umber_backend_close(check_b);

    /* 2. OOM reading EEXIST -glass winner: preserves retained base seed on recovery and keeps teardown retry armed. */
    opts.pipeline_cache_dir = glass_oom;
    a = umber_vulkan_open(&opts, why, sizeof why);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    assert(a != NULL && ga != NULL && ta != NULL && umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    size_a = copy_last_cache_data(buf_a, sizeof buf_a);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);

    b = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *b2 = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *c = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && b2 != NULL && c != NULL);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    umber *gb2 = umber_open(b2, NULL, 0, why, sizeof why);
    umber *gc = umber_open(c, NULL, 0, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_target *tb2 = umber_offscreen_target(b2, 32, 32, why, sizeof why);
    umber_target *tc = umber_offscreen_target(c, 32, 32, why, sizeof why);
    assert(gb != NULL && gb2 != NULL && gc != NULL && tb != NULL && tb2 != NULL && tc != NULL);
    assert(umber_draw(gc, tc, &glass_fr, NULL) && umber_finish(gc, NULL));
    size_t size_c = copy_last_cache_data(buf_c, sizeof buf_c);
    assert(size_c >= 40 && (size_c != size_a || memcmp(buf_c, buf_a, size_a) != 0));
    umber_target_close(tc);
    umber_close(gc);
    umber_backend_close(c);

    /* Join b2's maker thread before injecting OOM and checking b's recovery seed. */
    pipeline_cache_data_calls = 0;
    assert(umber_draw(gb2, tb2, &shapes_fr, NULL) && umber_finish(gb2, NULL));
    assert(pipeline_cache_data_calls == 0);

    fail_malloc_eexist_size = size_c;
    arm_malloc_fail_on_eexist = true;
    malloc_oom_hits = 0;
    assert(umber_draw(gb, tb, &glass_fr, NULL));
    assert(malloc_oom_hits == 1 && !arm_malloc_fail_on_eexist);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    reset_last_cache_initial();
    lose_fence = true;
    (void)umber_target_ready(tb);
    assert(!lose_fence && umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && last_cache_had_initial_data && got == size_a &&
           memcmp(seeded, buf_a, size_a) == 0);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);

    pipeline_cache_data_calls = 0;
    fail_malloc_eexist_size = size_c;
    arm_malloc_fail_on_eexist = true;
    malloc_oom_hits = 0;
    assert(umber_draw(gb2, tb2, &glass_fr, NULL) && umber_finish(gb2, NULL));
    assert(malloc_oom_hits == 1 && !arm_malloc_fail_on_eexist && pipeline_cache_data_calls == 2);
    assert(umber_draw(gb2, tb2, &glass_fr, NULL) && umber_finish(gb2, NULL));
    assert(pipeline_cache_data_calls == 2);
    umber_target_close(tb2);
    umber_close(gb2);
    umber_backend_close(b2);
    assert(pipeline_cache_data_calls == 4);

    /* 3. OOM in load_cache on base, -glass, and base-peek never claims corrupt or prints "damaged". */
    assert(find_cache_entries(glass_oom, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    const char *base_leaf = strrchr(base_file, '/');
    const char *glass_leaf = strrchr(glass_file, '/');
    assert(base_leaf != NULL && glass_leaf != NULL);

    snprintf(dst_file, sizeof dst_file, "%s%s", load_base, base_leaf);
    size_t pad_base = write_padded_cache_copy(base_file, dst_file, 4099);
    opts.pipeline_cache_dir = load_base;
    opts.compat_flags = 0;
    fail_malloc_exact_size = pad_base;
    malloc_oom_hits = 0;
    b = open_capturing_stderr(&opts, why, sizeof why, err_file, stderr_buf, sizeof stderr_buf);
    assert(b != NULL && malloc_oom_hits == 1);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    assert(strstr(stderr_buf, "damaged") == NULL);
    umber_backend_close(b);

    snprintf(dst_file, sizeof dst_file, "%s%s", load_glass, glass_leaf);
    size_t pad_glass = write_padded_cache_copy(glass_file, dst_file, 4111);
    opts.pipeline_cache_dir = load_glass;
    fail_malloc_exact_size = pad_glass;
    malloc_oom_hits = 0;
    b = open_capturing_stderr(&opts, why, sizeof why, err_file, stderr_buf, sizeof stderr_buf);
    assert(b != NULL && malloc_oom_hits == 1);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    assert(strstr(stderr_buf, "damaged") == NULL);
    umber_backend_close(b);

    /* Base-peek OOM when -glass belongs to another config keeps the valid -glass payload with no warning. */
    opts.pipeline_cache_dir = load_peek;
    opts.compat_flags = 0;
    a = umber_vulkan_open(&opts, why, sizeof why);
    opts.compat_flags = UMBER_VULKAN_COMPAT_RENDERPASS;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 32, 32, why, sizeof why);
    tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &glass_fr, NULL) && umber_finish(ga, NULL));
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    size_b = copy_last_cache_data(buf_b, sizeof buf_b);
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(find_cache_entries(load_peek, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    size_t pad_peek = write_padded_cache_copy(base_file, base_file, 4127);

    opts.compat_flags = 0;
    reset_last_cache_initial();
    fail_malloc_exact_size = pad_peek;
    malloc_oom_hits = 0;
    c = open_capturing_stderr(&opts, why, sizeof why, err_file, stderr_buf, sizeof stderr_buf);
    assert(c != NULL && malloc_oom_hits == 1);
    assert(strstr(umber_vulkan_describe(c), "pipeline_cache=loaded") != NULL);
    assert(strstr(stderr_buf, "damaged") == NULL);
    gc = umber_open(c, NULL, 0, why, sizeof why);
    tc = umber_offscreen_target(c, 32, 32, why, sizeof why);
    assert(gc != NULL && tc != NULL && umber_draw(gc, tc, &glass_fr, NULL) && umber_finish(gc, NULL));
    got = copy_last_cache_initial(seeded, sizeof seeded);
    assert(pipeline_cache_create_calls == 1 && last_cache_had_initial_data && got == size_b &&
           memcmp(seeded, buf_b, size_b) == 0);
    umber_target_close(tc);
    umber_close(gc);
    umber_backend_close(c);

    /* 4. OOM before fallback openat(O_CREAT|O_EXCL): creates no 0-byte file and retries cleanly on teardown. */
    char excl_oom_link[448], excl_oom_tmp[448];
    snprintf(excl_oom_link, sizeof excl_oom_link, "%s/excl-oom-link", root);
    snprintf(excl_oom_tmp, sizeof excl_oom_tmp, "%s/excl-oom-tmp", root);
    assert(mkdir(excl_oom_link, 0700) == 0 && mkdir(excl_oom_tmp, 0700) == 0);
    const char *oom_dirs[2] = {excl_oom_link, excl_oom_tmp};
    for (int mode = 0; mode < 2; mode++) {
        opts.pipeline_cache_dir = oom_dirs[mode];
        opts.compat_flags = 0;
        fail_linkat_always_errno = mode == 0 ? EACCES : 0;
        fail_tmpfile_always_errno = mode == 1 ? EOPNOTSUPP : 0;
        arm_malloc_fail_on_link_fallback = mode == 0;
        arm_malloc_fail_on_tmpfile_fallback = mode == 1;
        malloc_oom_hits = 0;
        openat_excl_calls = 0;
        pipeline_cache_data_calls = 0;
        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        gb = umber_open(b, NULL, 0, why, sizeof why);
        tb = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(gb != NULL && tb != NULL && umber_draw(gb, tb, &shapes_fr, NULL));
        assert(malloc_oom_hits == 1 && !arm_malloc_fail_on_link_fallback && !arm_malloc_fail_on_tmpfile_fallback);
        assert(openat_excl_calls == 0 && pipeline_cache_data_calls == 2);
        assert(find_cache_entries(oom_dirs[mode], base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
        assert(umber_draw(gb, tb, &shapes_fr, NULL) && umber_finish(gb, NULL));
        assert(pipeline_cache_data_calls == 2 && openat_excl_calls == 0);
        umber_target_close(tb);
        umber_close(gb);
        umber_backend_close(b);
        size_t written_size = copy_last_cache_data(buf_a, sizeof buf_a);
        assert(pipeline_cache_data_calls == 4 && openat_excl_calls == 1);
        assert(find_cache_entries(oom_dirs[mode], base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
        fail_linkat_always_errno = 0;
        fail_tmpfile_always_errno = 0;

        reset_last_cache_initial();
        c = umber_vulkan_open(&opts, why, sizeof why);
        assert(c != NULL && strstr(umber_vulkan_describe(c), "pipeline_cache=loaded") != NULL);
        gc = umber_open(c, NULL, 0, why, sizeof why);
        tc = umber_offscreen_target(c, 32, 32, why, sizeof why);
        assert(gc != NULL && tc != NULL && umber_draw(gc, tc, &shapes_fr, NULL) && umber_finish(gc, NULL));
        got = copy_last_cache_initial(seeded, sizeof seeded);
        assert(pipeline_cache_create_calls == 1 && last_cache_had_initial_data && got == written_size &&
               memcmp(seeded, buf_a, written_size) == 0);
        umber_target_close(tc);
        umber_close(gc);
        umber_backend_close(c);
    }

    stamp_pipeline_cache_payload = 0;
    track_pipeline_cache_create = false;
    track_pipeline_cache_data = false;
    remove_cache_dir(base_oom);
    remove_cache_dir(glass_oom);
    remove_cache_dir(load_base);
    remove_cache_dir(load_glass);
    remove_cache_dir(load_peek);
    remove_cache_dir(excl_oom_link);
    remove_cache_dir(excl_oom_tmp);
    assert(rmdir(root) == 0);
}

static void test_queue_family_calloc_oom(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_retry = false, .validation = true};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* One-shot calloc failure for VkQueueFamilyProperties engages open_initial_device's bounded memory retry. */
    calloc_oom_hits = 0;
    fail_calloc_elem_size = 0;
    fail_calloc_count = 0;
    arm_queue_family_calloc_fail = 1;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && calloc_oom_hits == 1 && arm_queue_family_calloc_fail == 0);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 16, 16, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_command cmd = {.kind = UMBER_FILL, .w = 16, .h = 16, .colour = 0xff20d040u};
    umber_frame fr = {.commands = &cmd, .count = 1};
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    assert(rec->recovered_memory == 1 && rec->recovered_devices == 0 && rec->recovered_cpu == 0);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* Persistent calloc failure reports OOM cleanly rather than missing graphics queue support. */
    why[0] = '\0';
    calloc_oom_hits = 0;
    fail_calloc_elem_size = 0;
    fail_calloc_count = 0;
    arm_queue_family_calloc_fail = 2;
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(calloc_oom_hits == 2 && arm_queue_family_calloc_fail == 0);
    assert(strstr(why, "no memory") != NULL);
    assert(strstr(why, "no queue draws") == NULL);

    fail_calloc_elem_size = 0;
    fail_calloc_count = 0;
    free(rec);
}
#endif

static void test_pipeline_cache_dirty_tracking(void) {
    const char *tmp = getenv("TMPDIR");
    if (tmp == NULL || tmp[0] == '\0') {
        tmp = "/tmp";
    }
    char root[384];
    snprintf(root, sizeof root, "%s/umber-cache-test-XXXXXX", tmp);
    assert(mkdtemp(root) != NULL);
    char cold_vk13[448], cold_vk11[448], close_dir[448], missing_dir[448], ro_dir[448];
    char base_file[512], glass_file[528], why[512] = "";
    snprintf(cold_vk13, sizeof cold_vk13, "%s/cold-vk13", root);
    snprintf(cold_vk11, sizeof cold_vk11, "%s/cold-vk11", root);
    snprintf(close_dir, sizeof close_dir, "%s/close", root);
    snprintf(missing_dir, sizeof missing_dir, "%s/missing/child", root);
    snprintf(ro_dir, sizeof ro_dir, "%s/readonly", root);
    assert(mkdir(cold_vk13, 0700) == 0 && mkdir(cold_vk11, 0700) == 0);
    assert(mkdir(close_dir, 0700) == 0 && mkdir(ro_dir, 0700) == 0);

    track_pipeline_cache_data = true;
    track_pipeline_cache_create = true;

    check_cold_two_tier_lifecycle(cold_vk13, 0);
    check_cold_two_tier_lifecycle(cold_vk11, UMBER_VULKAN_COMPAT_VK11);
    check_cache_upgrade_transient_and_recovery(root);
    check_cache_races_config_and_hardening(root);
    check_cache_cross_config_race(root);
    check_cache_excl_fallback(root);
    check_cache_excl_concurrent_race(root);
    check_cache_publication_repairs(root);

    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = true,
        .cpu_lenses = true,
        .validation = true,
        .pipeline_cache_dir = close_dir,
    };
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = UINT32_MAX},
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_PUNCH, .element = 3, .x = 2, .y = 2, .w = 6, .h = 6},
    };
    umber_frame fr = {.commands = cmds, .count = 1, .lenses = &lens, .lens_count = 1};

    /* Close-only fallback flushes base once when no frames were submitted. */
    pipeline_cache_data_calls = 0;
    umber_backend *b3 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b3 != NULL);
    umber_backend_close(b3);
    assert(pipeline_cache_data_calls == 2);
    assert(find_cache_entries(close_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');

    /* Missing and read-only cache dirs disable after one attempt across clean frames, glass, and close. */
    assert(chmod(ro_dir, 0500) == 0);
    const char *bad_dirs[2] = {missing_dir, ro_dir};
    for (int i = 0; i < 2; i++) {
        if (i == 1 && geteuid() == 0) {
            continue;
        }
        opts.pipeline_cache_dir = bad_dirs[i];
        pipeline_cache_data_calls = 0;
        umber_backend *b4 = umber_vulkan_open(&opts, why, sizeof why);
        assert(b4 != NULL);
        umber *g4 = umber_open(b4, NULL, 0, why, sizeof why);
        umber_target *t4 = umber_offscreen_target(b4, 32, 32, why, sizeof why);
        assert(g4 != NULL && t4 != NULL);
        fr.count = 1;
        assert(umber_draw(g4, t4, &fr, NULL));
        assert(pipeline_cache_data_calls == 2);
        assert(umber_draw(g4, t4, &fr, NULL));
        fr.count = 3;
        assert(umber_draw(g4, t4, &fr, NULL));
        assert(umber_finish(g4, NULL));
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b4, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t4);
        umber_close(g4);
        umber_backend_close(b4);
        assert(pipeline_cache_data_calls == 2);
    }
    assert(chmod(ro_dir, 0700) == 0);

    track_pipeline_cache_create = false;
    track_pipeline_cache_data = false;
    remove_cache_dir(cold_vk13);
    remove_cache_dir(cold_vk11);
    remove_cache_dir(close_dir);
    remove_cache_dir(ro_dir);
    assert(rmdir(root) == 0);
}

static void test_recovery_target_extent_cpu_retry(void) {
    enum { W = 5000, H = 64 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *rgba = calloc(bytes, 1);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rgba != NULL && rec != NULL);

    static const list OPEN_GPU = {
        "open-discrete-gpu",
        false,
        2,
        {REAL_AS(DISCRETE_GPU), NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list SMALL_GPU_BIG_CPU = {
        "small-gpu-big-cpu",
        false,
        2,
        {{.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096}, REAL_AS(CPU)},
    };
    static const list SMALL_DISCRETE_BIG_INTEGRATED = {
        "small-discrete-big-integrated",
        false,
        3,
        {{.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
         REAL_AS(INTEGRATED_GPU),
         {.type = VK_PHYSICAL_DEVICE_TYPE_CPU, .api = VK_API_VERSION_1_3, .max_viewport = 16384}},
    };

    umber_command green_cmd = {.kind = UMBER_FILL, .w = W, .h = H, .colour = 0xff20d040u};
    umber_command blue_cmd = {.kind = UMBER_FILL, .w = W, .h = H, .colour = 0xffe06020u};
    umber_frame green_fr = {.commands = &green_cmd, .count = 1};
    umber_frame blue_fr = {.commands = &blue_cmd, .count = 1};
    const uint32_t compats[2] = {0, UMBER_VULKAN_COMPAT_VK11};

    /* 1. Replacement GPU limit (4096) < live target (5000x64) falls back cleanly to CPU when cpu_retry is on. */
    for (int c = 0; c < 2; c++) {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {
            .frames_in_flight = 1, .cpu_retry = true, .validation = true, .compat_flags = compats[c]};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_target_capture(t);
        assert(umber_draw(g, t, &green_fr, rec) && umber_finish(g, rec) && umber_target_read(t, rgba, bytes));
        const uint8_t *p = rgba + ((size_t)32 * W + 4990) * 4;
        assert(p[0] == 0x40 && p[1] == 0xd0 && p[2] == 0x20 && p[3] == 0xff);

        assert(umber_draw(g, t, &green_fr, rec));
        active_list = &SMALL_GPU_BIG_CPU;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &blue_fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 1 && umber_vulkan_retried(b) != NULL);
        assert(umber_target_read(t, rgba, bytes));
        assert(p[0] == 0x20 && p[1] == 0x60 && p[2] == 0xe0 && p[3] == 0xff);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 2. Target image allocation failure during GPU restore also falls back cleanly to CPU via cpu_retry. */
    {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &green_fr, rec));

        fail_create_image_width = W;
        drop_list_on_image_fail = true;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &blue_fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && fail_create_image_width == 0 && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 1 && umber_vulkan_retried(b) != NULL);
        assert(umber_target_read(t, rgba, bytes));
        const uint8_t *p = rgba + ((size_t)32 * W + 4990) * 4;
        assert(p[0] == 0x20 && p[1] == 0x60 && p[2] == 0xe0 && p[3] == 0xff);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 3. With cpu_retry disabled, an incompatible replacement GPU fails cleanly instead of switching to CPU. */
    {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &green_fr, rec));

        active_list = &SMALL_GPU_BIG_CPU;
        lose_fence = true;
        assert(umber_draw(g, t, &blue_fr, rec) == 0);
        assert(!lose_fence && umber_backend_lost(b) == 1);
        assert(strstr(umber_error(g), "exceeds render extent limits") != NULL);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 4. A second compatible GPU is selected ahead of CPU fallback when the top GPU cannot fit live targets. */
    {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &green_fr, rec));

        active_list = &SMALL_DISCRETE_BIG_INTEGRATED;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &blue_fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);
        assert(umber_target_read(t, rgba, bytes));
        const uint8_t *p = rgba + ((size_t)32 * W + 4990) * 4;
        assert(p[0] == 0x20 && p[1] == 0x60 && p[2] == 0xe0 && p[3] == 0xff);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 5. With cpu_retry disabled, GPU recovery picks a compatible Vulkan 1.1 GPU ahead of a Vulkan 1.3 CPU. */
    {
        static const list VK11_GPU_AND_VK13_CPU = {
            "vk11-gpu-and-vk13-cpu",
            false,
            2,
            {{.type = VK_PHYSICAL_DEVICE_TYPE_CPU, .api = VK_API_VERSION_1_3, .max_viewport = 16384},
             {.real = true,
              .type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU,
              .api = VK_API_VERSION_1_1,
              .max_viewport = 8192}},
        };
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &green_fr, rec));

        active_list = &VK11_GPU_AND_VK13_CPU;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &blue_fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);
        assert(strstr(umber_vulkan_describe(b), "device=ranked-real-device ") != NULL);
        assert(umber_target_read(t, rgba, bytes));
        const uint8_t *p = rgba + ((size_t)32 * W + 4990) * 4;
        assert(p[0] == 0x20 && p[1] == 0x60 && p[2] == 0xe0 && p[3] == 0xff);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 6. With cpu_retry disabled, GPU loss with only a CPU device remaining fails instead of switching to CPU. */
    {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &green_fr, rec));

        active_list = NULL;
        lose_fence = true;
        assert(umber_draw(g, t, &blue_fr, rec) == 0);
        assert(!lose_fence && umber_backend_lost(b) == 1);
        assert(strstr(umber_error(g), "no Vulkan GPU device") != NULL);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(rec);
    free(rgba);
}

static void test_buffer_growth_overflow_guard(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 16, 16, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    /* Direct oversized buffer growth requests (> SIZE_MAX / 2) must fail cleanly instead of wrapping to 0. */
    const int32_t bad_widths[2] = {-1, INT32_MIN};
    for (int i = 0; i < 2; i++) {
        umber_plan plan = {
            .frame = (uint64_t)(i + 1),
            .no_lenses = b->no_lenses,
            .split_pipelines = b->split_pipelines,
            .atlas_dirty = {0, 0, bad_widths[i], 1},
        };
        assert(b->ops->frame(b, t, &plan, rec) == 0);
        assert(!umber_backend_lost(b));
        assert(strstr(b->ops->error(b), "no memory") != NULL);
    }

    umber_command cmd = {.kind = UMBER_FILL, .w = 16, .h = 16, .colour = 0xff3090d0u};
    umber_frame fr = {.commands = &cmd, .count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    uint8_t rgba[16 * 16 * 4];
    assert(umber_target_read(t, rgba, sizeof rgba));
    assert(rgba[0] == 0xd0 && rgba[1] == 0x90 && rgba[2] == 0x30 && rgba[3] == 0xff);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_buffer_max_size_limit(void) {
    static const list VK11_CPU = {
        "vk11-cpu-maint4",
        true,
        1,
        {{.real = true, .type = VK_PHYSICAL_DEVICE_TYPE_CPU, .api = VK_API_VERSION_1_1}},
    };
    for (int pass = 0; pass < 2; pass++) {
        active_list = pass == 1 ? &VK11_CPU : NULL;
        char why[512] = "";
        fake_max_buffer_size = 192u << 10;
        max_buffer_created = 0;
        fail_buffer_above = 0;
        buffer_create_failures = 0;
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        /* 256x160x4 = 160 KiB (1.25x of 128 KiB) under 192 KiB (1.5x) limit clamps instead of rounding to 256 KiB. */
        umber_target *fit = umber_offscreen_target(b, 256, 160, why, sizeof why);
        /* 256x200x4 = 200 KiB exceeds 192 KiB limit and fails cleanly via starve without calling vkCreateBuffer. */
        umber_target *over = umber_offscreen_target(b, 256, 200, why, sizeof why);
        umber_target *exact = umber_offscreen_target(b, 256, 160, why, sizeof why);
        assert(g != NULL && fit != NULL && over != NULL && exact != NULL);

        umber_command cmd = {.kind = UMBER_FILL, .w = 256, .h = 200, .colour = 0xff3090d0u};
        umber_frame fr = {.commands = &cmd, .count = 1};
        uint8_t *rgba = calloc(256u * 160u * 4u, 1);
        assert(rgba != NULL);

        umber_target_capture(fit);
        assert(umber_draw(g, fit, &fr, NULL) && umber_finish(g, NULL));
        assert(max_buffer_created == (192u << 10));
        assert(umber_target_read(fit, rgba, 256u * 160u * 4u));
        assert(rgba[0] == 0xd0 && rgba[1] == 0x90 && rgba[2] == 0x30 && rgba[3] == 0xff);

        umber_target_capture(over);
        assert(umber_draw(g, over, &fr, NULL) == 0);
        assert(!umber_backend_lost(b));
        assert(strstr(umber_error(g), "no memory") != NULL);

        /* When grown (192 KiB) fails vkCreateBuffer, fit_buffer falls back to exact size (160 KiB). */
        fail_buffer_above = 160u << 10;
        buffer_create_failures = 0;
        umber_target_capture(exact);
        assert(umber_draw(g, exact, &fr, NULL) && umber_finish(g, NULL));
        fail_buffer_above = 0;
        assert(buffer_create_failures >= 1);
        memset(rgba, 0, 256u * 160u * 4u);
        assert(umber_target_read(exact, rgba, 256u * 160u * 4u));
        assert(rgba[0] == 0xd0 && rgba[1] == 0x90 && rgba[2] == 0x30 && rgba[3] == 0xff);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        free(rgba);
        umber_target_close(exact);
        umber_target_close(over);
        umber_target_close(fit);
        umber_close(g);
        umber_backend_close(b);
        fake_max_buffer_size = 0;
        max_buffer_created = 0;
        active_list = NULL;
    }
}

static void test_cpu_recovery_no_gpu_fallback_accounting(void) {
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_command cmd = {.kind = UMBER_FILL, .w = 32, .h = 32, .colour = 0xff20d040u};
    umber_frame fr = {.commands = &cmd, .count = 1};

    /* 1. Automatic-mode CPU-only recovery preserves automatic policy across repeated retries and GPU return. */
    {
        active_list = NULL;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = false, .cpu_retry = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &fr, rec));
        assert(rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);

        /* First independent loss with a one-shot target allocation failure recovers on CPU without latching v->cpu. */
        fail_create_image_width = 32;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && fail_create_image_width == 0 && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);
        uint8_t rgba[32 * 32 * 4] = {0};
        assert(umber_target_read(t, rgba, sizeof rgba) == 1);
        assert(rgba[0] == 0x40 && rgba[1] == 0xd0 && rgba[2] == 0x20 && rgba[3] == 0xff);

        /* Second independent loss with another one-shot target failure still takes the bounded CPU retry. */
        assert(umber_draw(g, t, &fr, rec));
        fail_create_image_width = 32;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && fail_create_image_width == 0 && !umber_backend_lost(b));
        assert(rec->recovered_devices == 2 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);
        memset(rgba, 0, sizeof rgba);
        assert(umber_target_read(t, rgba, sizeof rgba) == 1);
        assert(rgba[0] == 0x40 && rgba[1] == 0xd0 && rgba[2] == 0x20 && rgba[3] == 0xff);

        /* Third independent loss when a fitting GPU becomes available promotes back to the GPU. */
        assert(umber_draw(g, t, &fr, rec));
        active_list = &LISTS[0];
        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 3 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);
        assert(strstr(umber_vulkan_describe(b), "device=ranked-real-device ") != NULL);

        /* Fourth independent loss from GPU to CPU-only performs and records a real GPU-to-CPU fallback. */
        assert(umber_draw(g, t, &fr, rec));
        active_list = NULL;
        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 4 && rec->recovered_cpu == 1 && umber_vulkan_retried(b) != NULL);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 2. Automatic-mode CPU-only clean recovery succeeds without incrementing RECOVERED_CPU. */
    {
        active_list = NULL;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = false, .cpu_retry = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &fr, rec));

        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 3. Automatic-mode CPU-to-CPU recovery (even past an incompatible GPU) does NOT increment RECOVERED_CPU. */
    {
        static const list SMALL_GPU_AND_CPU = {
            "small-gpu-and-cpu",
            false,
            2,
            {{.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
             REAL_AS(CPU)},
        };
        active_list = NULL;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = false, .cpu_retry = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 5000, 32, why, sizeof why);
        assert(g != NULL && t != NULL);
        assert(umber_draw(g, t, &fr, rec));

        active_list = &SMALL_GPU_AND_CPU;
        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(b) == NULL);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
        active_list = NULL;
    }

    free(rec);
}

static void test_dynamic_device_enumeration(void) {
    static const list NINE_DEVICES = {
        "nine-devices-with-incomplete",
        false,
        9,
        {
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            {.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .api = VK_API_VERSION_1_3, .max_viewport = 4096},
            REAL_AS(INTEGRATED_GPU),
        },
    };
    active_list = &NINE_DEVICES;
    incomplete_devices_once = true;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = false, .cpu_retry = false, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && !incomplete_devices_once);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 5000, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_command cmd = {.kind = UMBER_FILL, .w = 5000, .h = 32, .colour = 0xff20d040u};
    umber_frame fr = {.commands = &cmd, .count = 1};
    assert(umber_draw(g, t, &fr, rec));

    incomplete_devices_once = true;
    lose_fence = true;
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    assert(!incomplete_devices_once && !lose_fence && !umber_backend_lost(b));
    assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    active_list = NULL;
}

static void test_recovery_extent_replan_pipelines(void) {
    static const list OPEN_GPU = {
        "open-gpu-16k",
        false,
        2,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"},
         NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list TWO_GPUS_4K_AND_8K = {
        "two-gpus-4k-and-8k",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 8192, false, "fallback-gpu-b"}},
    };
    static const list TWO_GPUS_4K_AND_16K = {
        "two-gpus-4k-and-16k",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* 1. Bindless lit-border and punch survive extent-only replan; failing them on GPU A falls through to GPU B. */
    for (int mode = 0; mode < 2; mode++) {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 32, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_command lit_cmd = {.kind = UMBER_BORDER,
                                 .x = 0,
                                 .y = 0,
                                 .w = 32,
                                 .h = 16,
                                 .colour = 0xff0000ffu,
                                 .colour2 = 0xff000000u,
                                 .p = {3.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}};
        umber_command punch_cmds[2] = {
            {.kind = UMBER_FILL, .w = 64, .h = 32, .colour = 0xff4080c0u},
            {.kind = UMBER_PUNCH, .x = 8, .y = 8, .w = 16, .h = 16},
        };
        umber_frame fr = mode == 0 ? (umber_frame){.commands = &lit_cmd, .count = 1, .clear = 0xff201810u}
                                   : (umber_frame){.commands = punch_cmds, .count = 2, .clear = 0xff201810u};
        uint8_t expected[64 * 32 * 4] = {0}, recovered[64 * 32 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(umber_target_read(t, expected, sizeof expected));
        assert(umber_draw(g, t, &fr, rec));

        active_list = &TWO_GPUS_4K_AND_8K;
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = "flat_main";
        fail_pipe_blend = mode == 0 ? 1 : 2;
        fail_pipe_hits = 0;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits >= 1 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
        assert(umber_target_read(t, recovered, sizeof recovered));
        assert(memcmp(recovered, expected, sizeof expected) == 0);

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        fail_pipe_blend = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 2. Surviving smaller lens alongside an oversized lens validates make_lens (bindless) and make_material_glass (paged). */
    const uint32_t compats[2] = {0, UMBER_VULKAN_COMPAT_VK11};
    const char *fail_entries[2] = {"blur_main", "material_glass_dual_main"};
    for (int mode = 0; mode < 2; mode++) {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {
            .frames_in_flight = 1, .cpu_retry = false, .validation = true, .compat_flags = compats[mode]};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);
        umber_lens lenses[2] = {
            {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1},
            {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1},
        };
        umber_command cmds[] = {
            {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
            {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
            {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
            {.kind = UMBER_LENS, .x = 4, .y = 36, .w = 24, .h = 24, .ref = 1},
            {.kind = UMBER_FILL, .x = 4, .y = 36, .w = 24, .h = 24, .colour = 0xff302010u},
        };
        umber_frame fr = {
            .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = lenses, .lens_count = 2};
        assert(umber_draw(g, t, &fr, rec));
        assert(rec->lens_row_count == 2 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS &&
               rec->lens_rows[1].outcome == UMBER_LENS_GLASS);

        active_list = &TWO_GPUS_4K_AND_16K;
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = fail_entries[mode];
        fail_pipe_blend = 0;
        fail_pipe_hits = 0;
        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits >= 1 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
        assert(rec->lens_row_count == 2 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS &&
               rec->lens_rows[1].outcome == UMBER_LENS_GLASS);

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    static const list OPEN_GPU_4K = {
        "open-gpu-4k",
        false,
        2,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, false, "initial-gpu-4k"},
         NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list TWO_GPUS_4K_AND_4K = {
        "two-gpus-4k-and-4k",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 4096, false, "fallback-gpu-b"}},
    };
    static const list TWO_GPUS_8K_AND_16K = {
        "two-gpus-8k-and-16k",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 8192, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };

    /* 3. Lower limit downgrades a 4500-px lens into punch or lit-border fallback; GPU A failure skips to GPU B. */
    const list *const downgrade_lists[3] = {&TWO_GPUS_4K_AND_16K, &TWO_GPUS_4K_AND_4K, &TWO_GPUS_4K_AND_16K};
    const int downgrade_blends[3] = {2, 2, 1};
    const uint32_t downgrade_outcomes[3] = {UMBER_LENS_GLASS, UMBER_LENS_PAST_BUDGET, UMBER_LENS_GLASS};
    for (int mode = 0; mode < 3; mode++) {
        active_list = &OPEN_GPU;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);
        umber_lens lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
        umber_command fallback = mode < 2 ? (umber_command){.kind = UMBER_PUNCH, .x = 8, .y = 8, .w = 16, .h = 16}
                                          : (umber_command){.kind = UMBER_BORDER,
                                                            .x = 8,
                                                            .y = 8,
                                                            .w = 32,
                                                            .h = 16,
                                                            .colour = 0xff0000ffu,
                                                            .colour2 = 0xff000000u,
                                                            .p = {3.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}};
        umber_command cmds[] = {
            {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
            {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
            fallback,
        };
        umber_frame fr = {
            .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = &lens, .lens_count = 1};
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_draw(g, t, &fr, rec));

        active_list = downgrade_lists[mode];
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = "flat_main";
        fail_pipe_blend = downgrade_blends[mode];
        fail_pipe_hits = 0;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits >= 1 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == downgrade_outcomes[mode]);
        uint8_t rgba[64 * 64 * 4] = {0};
        assert(umber_target_read(t, rgba, sizeof rgba));
        if (mode == 1) {
            assert(rgba[(16 * 64 + 16) * 4 + 3] == 0u);
        }

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        fail_pipe_blend = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 4. Higher limit admits a previously omitted 4500-px lens; blur_main / lens_main failure on GPU A skips to GPU B. */
    for (int mode = 0; mode < 2; mode++) {
        active_list = &OPEN_GPU_4K;
        char why[512] = "";
        umber_vulkan_options opts = {
            .frames_in_flight = 1, .cpu_retry = false, .validation = true, .compat_flags = compats[mode]};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);
        umber_lens lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
        umber_command cmds[] = {
            {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
            {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
            {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
        };
        umber_frame fr = {
            .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = &lens, .lens_count = 1};
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
        assert(umber_draw(g, t, &fr, rec));

        active_list = &TWO_GPUS_8K_AND_16K;
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = fail_entries[mode];
        fail_pipe_blend = 0;
        fail_pipe_hits = 0;
        lose_fence = true;
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits >= 1 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(rec);
}

typedef struct replan_overlay_probe {
    uint32_t calls;
    uint64_t frame;
    bool emit_lit_border;
    bool saw_recovered_on_replan;
} replan_overlay_probe;

static void replan_dynamic_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    replan_overlay_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    } else if (view->record->recovered_devices == 1 && view->record->recovered_cpu == 0) {
        probe->saw_recovered_on_replan = true;
    }
    assert(view->record->frame == probe->frame);
    assert(view->record->lens_row_count == 1);
    if (view->record->lens_rows[0].outcome != UMBER_LENS_PAST_BUDGET || view->record->lens_fallbacks == 0) {
        return;
    }
    if (probe->emit_lit_border) {
        umber_command *border = umber_overlay_command(sink);
        assert(border != NULL);
        *border = (umber_command){
            .kind = UMBER_BORDER,
            .x = 0,
            .y = 0,
            .w = 32,
            .h = 16,
            .colour = 0xff0000ffu,
            .colour2 = 0xff00ff00u,
            .p = {4.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f},
        };
        return;
    }
    umber_command *fill = umber_overlay_command(sink);
    umber_command *punch = umber_overlay_command(sink);
    assert(fill != NULL && punch != NULL);
    *fill = (umber_command){.kind = UMBER_FILL, .x = 0, .y = 0, .w = 8, .h = 8, .colour = 0xff00ff00u};
    *punch = (umber_command){.kind = UMBER_PUNCH, .x = 8, .y = 8, .w = 16, .h = 16};
}

static void test_recovery_overlay_replan_pipelines(void) {
    static const list OPEN_GPU_16K = {
        "open-gpu-16k-overlay",
        false,
        2,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"},
         NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list TWO_GPUS_4K_AND_16K = {
        "two-gpus-4k-and-16k-overlay",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };
    static const list TWO_GPUS_4K_AND_4K = {
        "two-gpus-4k-and-4k-overlay",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 4096, false, "fallback-gpu-b"}},
    };

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_lens lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
    };
    umber_frame fr = {
        .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = &lens, .lens_count = 1};

    /* 1. Rebuilt overlay emitting a lit border only on UMBER_LENS_PAST_BUDGET validates GPU A before committing. */
    const list *const recovery_lists[2] = {&TWO_GPUS_4K_AND_16K, &TWO_GPUS_4K_AND_4K};
    const uint32_t want_outcomes[2] = {UMBER_LENS_GLASS, UMBER_LENS_PAST_BUDGET};
    for (int mode = 0; mode < 2; mode++) {
        active_list = &OPEN_GPU_16K;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);

        uint8_t glass_pixels[64 * 64 * 4] = {0}, recovered[64 * 64 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_target_read(t, glass_pixels, sizeof glass_pixels));
        assert(umber_draw(g, t, &fr, rec));
        uint64_t expected_frame = rec->frame + 1;

        replan_overlay_probe probe = {.emit_lit_border = true};
        assert(umber_overlay(g, replan_dynamic_overlay, &probe));
        active_list = recovery_lists[mode];
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = "flat_main";
        fail_pipe_blend = 1;
        fail_pipe_hits = 0;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits >= 1 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
        assert(rec->frame == expected_frame && probe.frame == expected_frame && probe.calls == 3);
        assert(probe.saw_recovered_on_replan);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == want_outcomes[mode]);
        assert(rec->overlay_commands == (uint32_t)(mode == 1 ? 1 : 0));
        assert(rec->overlay_instances == (uint32_t)(mode == 1 ? 1 : 0));
        assert(umber_target_read(t, recovered, sizeof recovered));
        if (mode == 0) {
            assert(memcmp(recovered, glass_pixels, sizeof glass_pixels) == 0);
        } else {
            const uint8_t *left = recovered + (8 * 64 + 1) * 4;
            const uint8_t *right = recovered + (8 * 64 + 30) * 4;
            assert(left[0] > 200 && left[1] < 40 && left[3] == 255);
            assert(right[1] > 200 && right[0] < 40 && right[3] == 255);
        }

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        fail_pipe_blend = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 2. Rebuilt overlay emitting only flat fill and ignored punch never falsely rejects GPU A on optional pipe failure. */
    for (int blend = 1; blend <= 2; blend++) {
        active_list = &OPEN_GPU_16K;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);

        assert(umber_draw(g, t, &fr, rec));
        uint64_t expected_frame = rec->frame + 1;

        replan_overlay_probe probe = {.emit_lit_border = false};
        assert(umber_overlay(g, replan_dynamic_overlay, &probe));
        active_list = &TWO_GPUS_4K_AND_16K;
        fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = "flat_main";
        fail_pipe_blend = blend;
        fail_pipe_hits = 0;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(fail_pipe_hits == 0 && rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(strstr(umber_vulkan_describe(b), "device=failing-gpu-a ") != NULL);
        assert(rec->frame == expected_frame && probe.frame == expected_frame && probe.calls == 2);
        assert(probe.saw_recovered_on_replan);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
        assert(rec->overlay_commands == 2 && rec->overlay_instances == 1);
        uint8_t rgba[64 * 64 * 4] = {0};
        assert(umber_target_read(t, rgba, sizeof rgba));
        const uint8_t *fill_px = rgba + (2 * 64 + 2) * 4;
        const uint8_t *punch_px = rgba + (16 * 64 + 16) * 4;
        assert(fill_px[0] == 0 && fill_px[1] == 255 && fill_px[2] == 0 && fill_px[3] == 255);
        assert(punch_px[3] == 255);

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        fail_pipe_blend = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(rec);
}

typedef struct replan_realloc_probe {
    uint32_t calls;
    uint64_t frame;
    bool saw_gpu_replan;
    bool saw_cpu_replan;
} replan_realloc_probe;

static void replan_realloc_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    replan_realloc_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    } else if (view->record->recovered_devices == 1) {
        if (view->record->recovered_cpu == 0) {
            probe->saw_gpu_replan = true;
        } else if (view->record->recovered_cpu == 1) {
            probe->saw_cpu_replan = true;
        }
    }
    assert(view->record->frame == probe->frame);
    assert(view->record->lens_row_count == 1);
    if (view->record->lens_rows[0].outcome != UMBER_LENS_PAST_BUDGET || view->record->lens_fallbacks == 0) {
        return;
    }
    /* Emit enough alternating pipelines and instances to exceed initial op (64) and instance (4096) capacities. */
    for (uint32_t i = 0; i < 80; i++) {
        umber_command *fill = umber_overlay_command(sink);
        umber_command *border = umber_overlay_command(sink);
        assert(fill != NULL && border != NULL);
        *fill = (umber_command){.kind = UMBER_FILL, .x = 0, .y = 0, .w = 4, .h = 4, .colour = 0xff204060u};
        *border = (umber_command){
            .kind = UMBER_BORDER,
            .x = 0,
            .y = 0,
            .w = 16,
            .h = 16,
            .colour = 0xff0000ffu,
            .colour2 = 0xff00ff00u,
            .p = {2.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f},
        };
    }
    for (uint32_t i = 0; i < 4100; i++) {
        umber_command *fill = umber_overlay_command(sink);
        assert(fill != NULL);
        *fill = (umber_command){.kind = UMBER_FILL, .x = 4, .y = 4, .w = 2, .h = 2, .colour = 0xff204060u};
    }
}

static void test_recovery_replan_realloc_stale_plan(void) {
    static const list OPEN_GPU_16K = {
        "open-gpu-16k-realloc",
        false,
        2,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"},
         NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list TWO_GPUS_4K_AND_16K = {
        "two-gpus-4k-and-16k-realloc",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };
    static const list THREE_GPUS_4K_4K_AND_16K = {
        "three-gpus-4k-4k-and-16k-realloc",
        false,
        3,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a1"},
         {false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a2"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };
    static const list GPU_4K_AND_CPU_16K = {
        "gpu-4k-and-cpu-16k-realloc",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384, false, "fallback-cpu"}},
    };

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* 1. Downgraded lens fallbacks grow core->ops and core->instances via realloc on GPU A, then GPU A fails
     *    pipeline compilation (mode 0), target allocation (mode 1), or falls back to a 16K CPU device (mode 2). */
    const uint32_t fallback_count = 4260;
    umber_command *big_cmds = calloc(2 + fallback_count, sizeof *big_cmds);
    assert(big_cmds != NULL);
    big_cmds[0] = (umber_command){.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u};
    big_cmds[1] = (umber_command){.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0};
    for (uint32_t i = 0; i < 160; i++) {
        big_cmds[2 + i] =
            (i & 1u) == 0 ? (umber_command){.kind = UMBER_FILL, .x = 0, .y = 0, .w = 4, .h = 4, .colour = 0xff102030u}
                          : (umber_command){.kind = UMBER_BORDER,
                                            .x = 0,
                                            .y = 0,
                                            .w = 16,
                                            .h = 16,
                                            .colour = 0xff0000ffu,
                                            .colour2 = 0xff00ff00u,
                                            .p = {2.0f, 0.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}};
    }
    for (uint32_t i = 160; i < fallback_count; i++) {
        big_cmds[2 + i] = (umber_command){.kind = UMBER_FILL, .x = 4, .y = 4, .w = 2, .h = 2, .colour = 0xff102030u};
    }
    umber_lens big_lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = fallback_count};
    umber_frame big_fr = {.commands = big_cmds, .count = 2 + fallback_count, .lenses = &big_lens, .lens_count = 1};

    for (int mode = 0; mode < 3; mode++) {
        active_list = &OPEN_GPU_16K;
        char why[512] = "";
        umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .cpu_retry = mode == 2,
            .cpu_lenses = mode == 2,
            .validation = true,
        };
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);

        uint8_t glass_pixels[64 * 64 * 4] = {0}, recovered[64 * 64 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_target_read(t, glass_pixels, sizeof glass_pixels));
        assert(umber_draw(g, t, &big_fr, rec));

        active_list = mode == 2 ? &GPU_4K_AND_CPU_16K : &TWO_GPUS_4K_AND_16K;
        if (mode == 1) {
            fail_create_image_width = 64;
        } else {
            fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
            fail_pipe_device = VK_NULL_HANDLE;
            fail_pipe_entry = "flat_main";
            fail_pipe_blend = 1;
            fail_pipe_hits = 0;
        }
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == (uint32_t)(mode == 2 ? 1 : 0));
        if (mode == 1) {
            assert(fail_create_image_width == 0);
        } else {
            assert(fail_pipe_hits >= 1);
        }
        assert(strstr(umber_vulkan_describe(b), mode == 2 ? "device=fallback-cpu " : "device=fallback-gpu-b ") != NULL);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_target_read(t, recovered, sizeof recovered));
        assert(memcmp(recovered, glass_pixels, sizeof glass_pixels) == 0);

        fail_pipe_physical = VK_NULL_HANDLE;
        fail_pipe_device = VK_NULL_HANDLE;
        fail_pipe_entry = NULL;
        fail_pipe_blend = 0;
        fail_create_image_width = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    free(big_cmds);

    /* 2. Overlay replans grow both double-buffered op/instance arrays across GPU A1 (pipe fail) and GPU A2
     *    (target alloc fail), freeing rp->orig->ops before advancing to matching-caps 16K GPU B. */
    umber_lens small_lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
    umber_command small_cmds[] = {
        {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
    };
    umber_frame small_fr = {.commands = small_cmds,
                            .count = (uint32_t)(sizeof small_cmds / sizeof *small_cmds),
                            .lenses = &small_lens,
                            .lens_count = 1};
    active_list = &OPEN_GPU_16K;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    uint8_t glass_pixels[64 * 64 * 4] = {0}, recovered[64 * 64 * 4] = {0};
    umber_target_capture(t);
    assert(umber_draw(g, t, &small_fr, rec) && umber_finish(g, rec));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(umber_target_read(t, glass_pixels, sizeof glass_pixels));
    assert(umber_draw(g, t, &small_fr, rec));
    uint64_t expected_frame = rec->frame + 1;

    replan_realloc_probe probe = {0};
    assert(umber_overlay(g, replan_realloc_overlay, &probe));
    active_list = &THREE_GPUS_4K_4K_AND_16K;
    fail_pipe_physical = (VkPhysicalDevice)&fake_handles[0];
    fail_pipe_device = VK_NULL_HANDLE;
    fail_pipe_entry = "flat_main";
    fail_pipe_blend = 1;
    fail_pipe_hits = 0;
    fail_create_image_width = 64;
    lose_fence = true;
    umber_target_capture(t);
    assert(umber_draw(g, t, &small_fr, rec) && umber_finish(g, rec));
    assert(!lose_fence && !umber_backend_lost(b));
    assert(fail_pipe_hits >= 1 && fail_create_image_width == 0);
    assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0);
    assert(strstr(umber_vulkan_describe(b), "device=fallback-gpu-b ") != NULL);
    assert(rec->frame == expected_frame && probe.frame == expected_frame && probe.calls == 4);
    assert(probe.saw_gpu_replan && !probe.saw_cpu_replan);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(rec->overlay_commands == 0 && rec->overlay_instances == 0);
    assert(rec->cpu_ns[UMBER_SPAN_INTAKE] < (UINT64_C(1) << 62));
    assert(umber_target_read(t, recovered, sizeof recovered));
    assert(memcmp(recovered, glass_pixels, sizeof glass_pixels) == 0);

    fail_pipe_physical = VK_NULL_HANDLE;
    fail_pipe_device = VK_NULL_HANDLE;
    fail_pipe_entry = NULL;
    fail_pipe_blend = 0;
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    active_list = NULL;
    free(rec);
}

typedef struct replan_fail_probe {
    uint32_t calls;
    uint64_t frame;
} replan_fail_probe;

static void replan_fail_on_fallback_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    replan_fail_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    }
    assert(view->record->frame == probe->frame);
    if (view->record->lens_row_count == 0 || view->record->lens_rows[0].outcome == UMBER_LENS_GLASS) {
        return;
    }
    umber_command *bad = umber_overlay_command(sink);
    assert(bad != NULL);
    *bad = (umber_command){
        .kind = UMBER_TEXT,
        .x = 0,
        .y = 0,
        .w = 32,
        .h = 16,
        .colour = 0xffffffffu,
        .p = {-1.0f, 400.0f},
    };
}

static void test_recovery_replan_fail_target_alloc_fallback(void) {
    static const list OPEN_GPU_16K = {
        "open-gpu-16k-replan-fail",
        false,
        2,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"},
         NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list TWO_GPUS_4K_AND_16K = {
        "two-gpus-4k-and-16k-replan-fail",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "fallback-gpu-b"}},
    };
    static const list TWO_GPUS_4K_AND_4K = {
        "two-gpus-4k-and-4k-replan-fail",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 4096, false, "fallback-gpu-b"}},
    };
    static const list GPU_4K_AND_CPU_16K = {
        "gpu-4k-and-cpu-16k-replan-fail",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "failing-gpu-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384, false, "fallback-cpu"}},
    };
    static const list ONLY_GPU_4K = {
        "only-gpu-4k-replan-fail",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, false, "failing-gpu-a"}},
    };

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_lens lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
    };
    umber_frame fr = {
        .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = &lens, .lens_count = 1};
    umber_command plain_cmd = {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff00ff00u};
    umber_frame plain_fr = {.commands = &plain_cmd, .count = 1};

    const struct {
        const list *recovery_list;
        bool fail_target_alloc;
        bool cpu_retry;
        bool cpu_lenses;
        bool expect_draw;
        bool expect_lost;
        uint32_t expect_rec_dev;
        uint32_t expect_rec_cpu;
        uint32_t expect_calls;
        const char *expect_device;
        const char *expect_error;
    } cases[] = {
        /* 0: GPU A fails replan only -> keeps GPU A alive with core error; subsequent plain draw works. */
        {&TWO_GPUS_4K_AND_16K, false, false, false, false, false, 1, 0, 2, "device=failing-gpu-a ",
         "text size, weight or length is out of range"},
        /* 1: GPU A fails replan + target alloc -> GPU B (16K) succeeds replan and draws. */
        {&TWO_GPUS_4K_AND_16K, true, false, false, true, false, 1, 0, 3, "device=fallback-gpu-b ", ""},
        /* 2: GPU A fails replan + target alloc -> GPU B (4K) fails replan with viable targets; plain draw works. */
        {&TWO_GPUS_4K_AND_4K, true, false, false, false, false, 1, 0, 3, "device=fallback-gpu-b ",
         "text size, weight or length is out of range"},
        /* 3: GPU A fails replan + target alloc -> CPU (16K, cpu_lenses) succeeds replan and draws. */
        {&GPU_4K_AND_CPU_16K, true, true, true, true, false, 1, 1, 3, "device=fallback-cpu ", ""},
        /* 4: GPU A fails replan + target alloc -> CPU (no lenses) fails replan with viable targets; plain draw works. */
        {&GPU_4K_AND_CPU_16K, true, true, false, false, false, 1, 1, 3, "device=fallback-cpu ",
         "text size, weight or length is out of range"},
        /* 5: GPU A fails replan + target alloc with no remaining candidate -> backend lost with backend error. */
        {&ONLY_GPU_4K, true, false, false, false, true, 0, 0, 2, NULL, "no device opened again"},
    };

    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        active_list = &OPEN_GPU_16K;
        char why[512] = "";
        umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .cpu_retry = cases[i].cpu_retry,
            .cpu_lenses = cases[i].cpu_lenses,
            .validation = true,
        };
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);

        uint8_t glass_pixels[64 * 64 * 4] = {0}, recovered[64 * 64 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_target_read(t, glass_pixels, sizeof glass_pixels));
        assert(umber_draw(g, t, &fr, rec));

        replan_fail_probe probe = {0};
        assert(umber_overlay(g, replan_fail_on_fallback_overlay, &probe));
        active_list = cases[i].recovery_list;
        fail_create_image_width = cases[i].fail_target_alloc ? 64 : 0;
        lose_fence = true;
        umber_target_capture(t);
        int ok = umber_draw(g, t, &fr, rec);
        assert((ok != 0) == cases[i].expect_draw);
        assert(!lose_fence && fail_create_image_width == 0);
        assert((umber_backend_lost(b) != 0) == cases[i].expect_lost);
        assert(rec->recovered_devices == cases[i].expect_rec_dev);
        assert(rec->recovered_cpu == cases[i].expect_rec_cpu);
        assert(probe.calls == cases[i].expect_calls);
        if (cases[i].expect_device != NULL) {
            assert(strstr(umber_vulkan_describe(b), cases[i].expect_device) != NULL);
        }
        if (cases[i].expect_error[0] == '\0') {
            assert(umber_error(g)[0] == '\0');
        } else {
            assert(strstr(umber_error(g), cases[i].expect_error) != NULL);
        }
        if (cases[i].expect_draw) {
            assert(umber_finish(g, rec));
            assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
            assert(umber_target_read(t, recovered, sizeof recovered));
            assert(memcmp(recovered, glass_pixels, sizeof glass_pixels) == 0);
        }
        if (!cases[i].expect_lost) {
            assert(umber_overlay(g, NULL, NULL));
            umber_target_capture(t);
            assert(umber_draw(g, t, &plain_fr, rec) && umber_finish(g, rec));
            assert(!umber_backend_lost(b));
            assert(rec->recovered_devices == cases[i].expect_rec_dev);
            assert(rec->recovered_cpu == cases[i].expect_rec_cpu);
            assert(umber_target_read(t, recovered, sizeof recovered));
            const uint8_t *px = recovered + (16 * 64 + 16) * 4;
            assert(px[0] == 0 && px[1] == 255 && px[2] == 0 && px[3] == 255);
        }

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(rec);
}

static void fill_solid_rgba(uint8_t *dst, size_t pixels, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (size_t i = 0; i < pixels; i++) {
        dst[i * 4 + 0] = r;
        dst[i * 4 + 1] = g;
        dst[i * 4 + 2] = b;
        dst[i * 4 + 3] = a;
    }
}

static void verify_sibling_green(umber *g, umber_target *other, umber_record *rec) {
    umber_command green = {.kind = UMBER_FILL, .w = 13, .h = 17, .colour = 0xff00ff00u};
    umber_frame fr = {.commands = &green, .count = 1};
    uint8_t px[13 * 17 * 4] = {0};
    umber_target_capture(other);
    assert(umber_draw(g, other, &fr, rec) && umber_finish(g, rec));
    assert(umber_target_read(other, px, sizeof px));
    assert(px[0] == 0 && px[1] == 255 && px[2] == 0 && px[3] == 255);
}

static void test_recovery_sampled_image_selection(void) {
    static const list INIT_16K = {
        "init-16k-img",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"}},
    };
    static const list INIT_4K_VP_16K_IMG = {
        "init-4k-vp-16k-img",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, false, "initial-gpu"}},
    };
    static const list TWO_GPUS_4K_16K = {
        "two-gpus-4k-16k-img",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "candidate-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "candidate-b"}},
    };
    static const list TWO_GPUS_4K_VP_4K_VS_16K = {
        "two-gpus-4k-vp-img-split",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "candidate-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 4096, false, "candidate-b"}},
    };
    static const list GPU_4K_AND_CPU_16K = {
        "gpu-4k-cpu-16k-img",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "candidate-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384, false, "fallback-cpu"}},
    };
    static const list ONLY_GPU_4K = {
        "only-gpu-4k-img",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, false, "candidate-a"}},
    };

    uint8_t *big_rgba = malloc(5000 * 4);
    uint8_t *small_rgba = malloc(32 * 32 * 4);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(big_rgba != NULL && small_rgba != NULL && rec != NULL);
    fill_solid_rgba(big_rgba, 5000, 0xee, 0x44, 0x11, 0xff);
    fill_solid_rgba(small_rgba, 32 * 32, 0x11, 0x88, 0xdd, 0xff);

    umber_command plain_cmd = {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff00ff00u};
    umber_command img1_cmd = {.kind = UMBER_IMAGE, .w = 64, .h = 64, .colour = UINT32_MAX, .ref = 1};
    umber_command img2_cmd = {.kind = UMBER_IMAGE, .w = 64, .h = 64, .colour = UINT32_MAX, .ref = 2};
    umber_frame plain_fr = {.commands = &plain_cmd, .count = 1};
    umber_frame img1_fr = {.commands = &img1_cmd, .count = 1};
    umber_frame img2_fr = {.commands = &img2_cmd, .count = 1};

    const struct {
        const list *init_list;
        const list *rec_list;
        int img1_w;
        int img1_h;
        const umber_frame *recover_fr;
        bool cpu_retry;
        bool expect_ok;
        bool expect_lost;
        uint32_t expect_rec_dev;
        uint32_t expect_rec_cpu;
        uint32_t expect_big_creates;
        const char *expect_device;
        const char *expect_error;
    } cases[] = {
        /* 0: Sampled 5000x1 rejects A(4K), commits B(16K) with exact capture and one lazy upload. */
        {&INIT_16K, &TWO_GPUS_4K_16K, 5000, 1, &img1_fr, false, true, false, 1, 0, 1, "device=candidate-b ", ""},
        /* 1: Non-replan Path 1 with tall 1x5000 rejects A(4K) and commits B(4K vp / 16K img). */
        {&INIT_4K_VP_16K_IMG, &TWO_GPUS_4K_VP_4K_VS_16K, 1, 5000, &img1_fr, false, true, false, 1, 0, 1,
         "device=candidate-b ", ""},
        /* 2: Unused 5000x1 does not reject A(4K) on a plain frame and triggers zero eager uploads. */
        {&INIT_16K, &TWO_GPUS_4K_16K, 5000, 1, &plain_fr, false, true, false, 1, 0, 0, "device=candidate-a ", ""},
        /* 3: Unused 5000x1 in slot 1 does not block A(4K) from sampling 32x32 slot 2. */
        {&INIT_16K, &TWO_GPUS_4K_16K, 5000, 1, &img2_fr, false, true, false, 1, 0, 0, "device=candidate-a ", ""},
        /* 4: GPU A(4K) rejected -> CPU fallback (16K) completes sampled 5000x1 frame. */
        {&INIT_16K, &GPU_4K_AND_CPU_16K, 5000, 1, &img1_fr, true, true, false, 1, 1, 1, "device=fallback-cpu ", ""},
        /* 5: Exhaustion with only GPU A(4K) marks backend lost with dimension diagnostic. */
        {&INIT_16K, &ONLY_GPU_4K, 5000, 1, &img1_fr, false, false, true, 0, 0, 0, NULL,
         "5000x1 exceeds maxImageDimension2D (4096)"},
    };

    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        active_list = cases[i].init_list;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = cases[i].cpu_retry, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        umber_target *other = umber_offscreen_target(b, 13, 17, why, sizeof why);
        assert(g != NULL && t != NULL && other != NULL);
        assert(umber_image(g, 1, cases[i].img1_w, cases[i].img1_h, big_rgba));
        assert(umber_image(g, 2, 32, 32, small_rgba));

        uint8_t reference[64 * 64 * 4] = {0}, got[64 * 64 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, cases[i].recover_fr, rec) && umber_finish(g, rec));
        assert(umber_target_read(t, reference, sizeof reference));
        assert(umber_draw(g, t, &img1_fr, rec));

        active_list = cases[i].rec_list;
        image_side_limit_name = "candidate-a";
        image_side_limit_for_name = 4096;
        track_create_image_width = (uint32_t)(cases[i].img1_w == 5000 ? 5000 : 0);
        track_create_image_height = (uint32_t)(cases[i].img1_h == 5000 ? 5000 : 0);
        tracked_image_creates = 0;
        lose_fence = true;
        umber_target_capture(t);
        int ok = umber_draw(g, t, cases[i].recover_fr, rec);
        assert(!lose_fence);
        assert((ok != 0) == cases[i].expect_ok);
        assert((umber_backend_lost(b) != 0) == cases[i].expect_lost);
        assert(rec->recovered_devices == cases[i].expect_rec_dev);
        assert(rec->recovered_cpu == cases[i].expect_rec_cpu);
        assert(tracked_image_creates == cases[i].expect_big_creates);
        if (cases[i].expect_device != NULL) {
            assert(strstr(umber_vulkan_describe(b), cases[i].expect_device) != NULL);
        }
        if (cases[i].expect_error[0] == '\0') {
            assert(umber_error(g)[0] == '\0');
        } else {
            assert(strstr(umber_error(g), "no device opened again") != NULL);
            assert(strstr(umber_error(g), cases[i].expect_error) != NULL);
        }
        if (cases[i].expect_ok) {
            assert(umber_finish(g, rec));
            assert(umber_target_read(t, got, sizeof got));
            assert(memcmp(got, reference, sizeof got) == 0);
            verify_sibling_green(g, other, rec);
        }

        image_side_limit_name = NULL;
        image_side_limit_for_name = 0;
        track_create_image_width = 0;
        track_create_image_height = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(other);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(big_rgba);
    free(small_rgba);
    free(rec);
}

typedef struct replan_image_probe {
    uint32_t calls;
    uint64_t frame;
    bool emit_on_fallback;
    uint32_t image_ref;
    bool saw_recovered_on_replan;
} replan_image_probe;

static void replan_image_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    replan_image_probe *probe = data;
    if (probe->calls++ == 0) {
        probe->frame = view->record->frame;
    } else if (view->record->recovered_devices == 1 && view->record->recovered_cpu == 0) {
        probe->saw_recovered_on_replan = true;
    }
    assert(view->record->frame == probe->frame);
    assert(view->record->lens_row_count == 1);
    bool fallback = view->record->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET && view->record->lens_fallbacks > 0;
    if (fallback) {
        /* Grow core instance storage past initial capacity (4096) so prior rp->orig->instances is freed. */
        for (uint32_t i = 0; i < 4100; i++) {
            umber_command *fill = umber_overlay_command(sink);
            assert(fill != NULL);
            *fill = (umber_command){.kind = UMBER_FILL, .x = 0, .y = 0, .w = 2, .h = 2, .colour = 0xff204060u};
        }
    }
    if (fallback == probe->emit_on_fallback) {
        umber_command *img = umber_overlay_command(sink);
        assert(img != NULL);
        *img = (umber_command){
            .kind = UMBER_IMAGE,
            .x = 16,
            .y = 16,
            .w = 32,
            .h = 32,
            .colour = UINT32_MAX,
            .ref = probe->image_ref,
        };
    }
}

static void test_recovery_replan_sampled_image_changes(void) {
    static const list INIT_16K = {
        "init-16k-replan-img",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial-gpu"}},
    };
    static const list TWO_GPUS_4K_16K = {
        "two-gpus-4k-16k-replan-img",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "candidate-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "candidate-b"}},
    };
    static const list TWO_GPUS_4K_AND_4K_VP_16K_IMG = {
        "two-gpus-4k-and-4k-vp-16k-img",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, true, "candidate-a"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 4096, false, "candidate-b"}},
    };

    uint8_t *big_rgba = malloc(5000 * 4);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(big_rgba != NULL && rec != NULL);
    fill_solid_rgba(big_rgba, 5000, 0xee, 0x44, 0x11, 0xff);

    umber_lens lens = {.opacity = 1.0f, .deviation = 2.0f, .backdrop = 1, .fallbacks = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .w = 64, .h = 64, .colour = 0xff3060a0u},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 64, .h = 32, .colour = 0xff102030u},
    };
    umber_frame fr = {
        .commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .lenses = &lens, .lens_count = 1};

    /* 0: Replan introduces 5000x1 on A(4K) after realloc -> A rejected, B(16K) replans to GLASS cleanly.
     * 1: Replan introduces 5000x1 on A(4K) after realloc -> A rejected, B(4K vp / 16K img) renders 5000x1.
     * 2: Replan removes 5000x1 on A(4K) after realloc -> A admitted with zero eager upload of slot 1. */
    const struct {
        const list *rec_list;
        bool emit_on_fallback;
        uint32_t expect_calls;
        uint32_t expect_outcome;
        uint32_t expect_big_creates;
        const char *expect_device;
    } cases[] = {
        {&TWO_GPUS_4K_16K, true, 3, UMBER_LENS_GLASS, 0, "device=candidate-b "},
        {&TWO_GPUS_4K_AND_4K_VP_16K_IMG, true, 3, UMBER_LENS_PAST_BUDGET, 1, "device=candidate-b "},
        {&TWO_GPUS_4K_16K, false, 2, UMBER_LENS_PAST_BUDGET, 0, "device=candidate-a "},
    };

    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        active_list = &INIT_16K;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = false, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
        umber_target *other = umber_offscreen_target(b, 13, 17, why, sizeof why);
        assert(g != NULL && t != NULL && other != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);
        assert(umber_image(g, 1, 5000, 1, big_rgba));

        replan_image_probe warm_probe = {.emit_on_fallback = cases[i].emit_on_fallback, .image_ref = 1};
        assert(umber_overlay(g, replan_image_overlay, &warm_probe));
        uint8_t initial_px[64 * 64 * 4] = {0}, recovered[64 * 64 * 4] = {0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(umber_target_read(t, initial_px, sizeof initial_px));
        if (!cases[i].emit_on_fallback) {
            const uint8_t *center = initial_px + (24 * 64 + 32) * 4;
            assert(center[0] == 0xee && center[1] == 0x44 && center[2] == 0x11 && center[3] == 0xff);
        }
        assert(umber_overlay(g, NULL, NULL));
        assert(umber_draw(g, t, &fr, rec));
        uint64_t expected_frame = rec->frame + 1;

        replan_image_probe probe = {.emit_on_fallback = cases[i].emit_on_fallback, .image_ref = 1};
        assert(umber_overlay(g, replan_image_overlay, &probe));
        active_list = cases[i].rec_list;
        image_side_limit_name = "candidate-a";
        image_side_limit_for_name = 4096;
        track_create_image_width = 5000;
        track_create_image_height = 0;
        tracked_image_creates = 0;
        lose_fence = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(!lose_fence && !umber_backend_lost(b));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        assert(rec->frame == expected_frame && probe.frame == expected_frame);
        assert(probe.calls == cases[i].expect_calls && probe.saw_recovered_on_replan);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == cases[i].expect_outcome);
        assert(tracked_image_creates == cases[i].expect_big_creates);
        assert(strstr(umber_vulkan_describe(b), cases[i].expect_device) != NULL);
        assert(umber_target_read(t, recovered, sizeof recovered));
        if (i == 0) {
            assert(memcmp(recovered, initial_px, sizeof initial_px) == 0);
        } else if (i == 1) {
            const uint8_t *center = recovered + (24 * 64 + 32) * 4;
            assert(center[0] == 0xee && center[1] == 0x44 && center[2] == 0x11 && center[3] == 0xff);
        } else {
            const uint8_t *center = recovered + (24 * 64 + 32) * 4;
            assert(center[0] == 0x30 && center[1] == 0x20 && center[2] == 0x10 && center[3] == 0xff);
        }
        assert(umber_overlay(g, NULL, NULL));
        verify_sibling_green(g, other, rec);

        image_side_limit_name = NULL;
        image_side_limit_for_name = 0;
        track_create_image_width = 0;
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(other);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    active_list = NULL;
    free(big_rgba);
    free(rec);
}

static void test_material_recovery_and_replay(void) {
    enum { W = 64, H = 48 };
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* 1. Capability loss (GPU glass -> CPU no-backdrops) preserves distinct outcomes and intrinsic vs scoped fallback. */
    static const list GPU_TO_CPU_START = {
        "mat-gpu-start",
        false,
        2,
        {REAL_AS(DISCRETE_GPU), NAMED(CPU, VK_API_VERSION_1_3)},
    };
    static const list GPU_TO_CPU_AFTER = {
        "mat-cpu-after",
        false,
        1,
        {REAL_AS(CPU)},
    };
    active_list = &GPU_TO_CPU_START;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu_retry = true, .cpu_lenses = false, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    umber_material mat = umber_default_material();
    mat.studio_gain = 0.0f;
    mat.transmission = 1.0f;
    mat.frost = 2.0f;
    mat.frost_space = UMBER_FROST_EXACT;
    mat.tint[0] = 1.0f;
    mat.tint[1] = 1.0f;
    mat.tint[2] = 1.0f;
    mat.tint[3] = 0.85f;
    mat.fallback_colour[0] = 40.0f / 255.0f;
    mat.fallback_colour[1] = 180.0f / 255.0f;
    mat.fallback_colour[2] = 60.0f / 255.0f;
    mat.fallback_colour[3] = 1.0f;

    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    pls[0].backdrop = 1;
    pls[0].fallbacks = 0; /* intrinsic fallback */
    pls[1].backdrop = 1;
    pls[1].fallbacks = 1; /* scoped fallback */
    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = 0xff903020u},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 4, .y = 8, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 36, .y = 8, .w = 24, .h = 24, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 36, .y = 8, .w = 24, .h = 24, .colour = 0xff20d0e0u},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 4,
                      .clear = 0xff101010u,
                      .materials = &mat,
                      .material_count = 1,
                      .placements = pls,
                      .placement_count = 2};
    uint8_t px_before[W * H * 4], px_after[W * H * 4];
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_before, sizeof px_before));
    assert(rec->lenses == 2 && rec->lens_fallbacks == 0 && rec->lens_row_count == 2);
    assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS && rec->lens_rows[1].outcome == UMBER_LENS_GLASS);
    assert(umber_draw(g, t, &fr, rec));

    active_list = &GPU_TO_CPU_AFTER;
    lose_fence = true;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_after, sizeof px_after));
    assert(!lose_fence && !umber_backend_lost(b) && rec->recovered_devices == 1 && rec->recovered_cpu == 1);
    assert(rec->lenses == 0 && rec->lens_fallbacks == 2 && rec->pass_breaks == 0 && rec->lens_row_count == 2);
    assert(rec->lens_rows[0].outcome == UMBER_LENS_NO_BACKDROPS &&
           rec->lens_rows[1].outcome == UMBER_LENS_NO_BACKDROPS);
    const uint8_t *p0 = &px_after[(20 * W + 16) * 4];
    const uint8_t *p1 = &px_after[(20 * W + 48) * 4];
    assert(p0[0] == 40 && p0[1] == 180 && p0[2] == 60 && p0[3] == 255);
    assert(p1[0] == 0xe0 && p1[1] == 0xd0 && p1[2] == 0x20 && p1[3] == 255);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 2. Extent shrink across recovery produces UMBER_LENS_PAST_BUDGET and renders intrinsic fallback_colour. */
    static const list GPU_16K = {
        "mat-16k",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "gpu-16k"}}};
    static const list GPU_4K = {
        "mat-4k", false, 1, {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 4096, false, "gpu-4k"}}};
    active_list = &GPU_16K;
    opts.cpu_retry = false;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_command big_cmds[2] = {
        cmds[0],
        {.kind = UMBER_MATERIAL, .element = 2, .x = 0, .y = 0, .w = 4500, .h = 32, .ref = 0},
    };
    umber_frame big_fr = {.commands = big_cmds,
                          .count = 2,
                          .clear = 0xff101010u,
                          .materials = &mat,
                          .material_count = 1,
                          .placements = &pls[0],
                          .placement_count = 1};
    assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(umber_draw(g, t, &big_fr, rec));
    active_list = &GPU_4K;
    lose_fence = true;
    umber_target_capture(t);
    assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_after, sizeof px_after));
    assert(!lose_fence && rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    p0 = &px_after[(16 * W + 16) * 4];
    assert(p0[0] == 40 && p0[1] == 180 && p0[2] == 60 && p0[3] == 255);
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    active_list = NULL;

    /* 3. Kept-frame replay preserves opaque + glass UMBER_MATERIAL pixels across bindless <-> paged transitions. */
    for (int dir = 0; dir < 2; dir++) {
        bool start_paged = dir == 1;
        hide_bindless = start_paged;
        umber_vulkan_options ropts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
        b = umber_vulkan_open(&ropts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=paged" : "textures=bindless") != NULL);
        g = umber_open(b, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_material mats[2] = {umber_default_material(), mat};
        mats[0].base_colour[0] = 210.0f / 255.0f;
        mats[0].base_colour[1] = 70.0f / 255.0f;
        mats[0].base_colour[2] = 50.0f / 255.0f;
        mats[0].base_colour[3] = 1.0f;
        umber_material_placement rpls[3] = {
            umber_default_placement(0),
            umber_default_placement(1),
            umber_default_placement(1),
        };
        rpls[1].backdrop = 2;
        rpls[2].backdrop = 2;
        rpls[2].flags = UMBER_MATERIAL_FLAG_TINT_OVERRIDE; /* explicit {0,0,0,0} tint override */
        umber_command rcmds[4] = {
            {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = 0xffd06030u},
            {.kind = UMBER_MATERIAL, .element = 2, .x = 4, .y = 4, .w = 18, .h = 18, .ref = 0},
            {.kind = UMBER_MATERIAL, .element = 3, .x = 24, .y = 4, .w = 18, .h = 18, .ref = 1},
            {.kind = UMBER_MATERIAL, .element = 4, .x = 44, .y = 24, .w = 18, .h = 18, .ref = 2},
        };
        umber_frame rfr = {.commands = rcmds,
                           .count = 4,
                           .clear = 0xff101820u,
                           .materials = mats,
                           .material_count = 2,
                           .placements = rpls,
                           .placement_count = 3};
        umber_target_capture(t);
        assert(umber_draw(g, t, &rfr, NULL) && umber_target_read(t, px_before, sizeof px_before));
        umber_target_capture(t);
        assert(umber_draw(g, t, &rfr, NULL));
        hide_bindless = !start_paged;
        lose_fence = true;
        memset(px_after, 0, sizeof px_after);
        assert(umber_target_read(t, px_after, sizeof px_after) && !lose_fence);
        assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=bindless" : "textures=paged") != NULL);
        assert(memcmp(px_after, px_before, sizeof px_before) == 0);
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        hide_bindless = false;
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 4. Kept-frame replay preserves alpha & overlapping glass across dualSrcBlend <-> PUNCH+ADD recovery. */
    for (int dir = 0; dir < 2; dir++) {
        bool start_no_dual = dir == 1;
        hide_dual_src_blend = start_no_dual;
        umber_vulkan_options dopts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
        b = umber_vulkan_open(&dopts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), start_no_dual ? "glass_blend=punch_add" : "glass_blend=dual") != NULL);
        g = umber_open(b, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_material dmats[3] = {umber_default_material(), umber_default_material(), umber_default_material()};
        dmats[0].transmission = 1.0f; /* copy-only clear identity pane */
        dmats[0].frost = 0.0f;
        dmats[1].transmission = 1.0f;
        dmats[1].frost = 2.0f;
        dmats[1].tint[0] = 0.95f;
        dmats[1].tint[1] = 0.25f;
        dmats[1].tint[2] = 0.20f;
        dmats[1].tint[3] = 0.45f;
        dmats[2].transmission = 1.0f;
        dmats[2].frost = 2.0f;
        dmats[2].tint[0] = 0.15f;
        dmats[2].tint[1] = 0.65f;
        dmats[2].tint[2] = 0.95f;
        dmats[2].tint[3] = 0.55f;
        umber_material_placement dpls[3] = {
            umber_default_placement(0),
            umber_default_placement(1),
            umber_default_placement(2),
        };
        dpls[0].backdrop = 2;
        dpls[1].backdrop = 2;
        dpls[1].opacity = 0.85f;
        dpls[2].backdrop = 2;
        dpls[2].opacity = 0.75f;
        umber_command dcmds[5] = {
            {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = 0x80d06030u},
            {.kind = UMBER_PUNCH, .element = 2, .x = 24, .y = 20, .w = 16, .h = 24},
            {.kind = UMBER_MATERIAL, .element = 3, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
            {.kind = UMBER_MATERIAL, .element = 4, .x = 18, .y = 14, .w = 28, .h = 28, .ref = 1},
            {.kind = UMBER_MATERIAL, .element = 5, .x = 28, .y = 22, .w = 28, .h = 28, .ref = 2},
        };
        umber_frame dfr = {.commands = dcmds,
                           .count = 5,
                           .clear = 0x00000000u,
                           .materials = dmats,
                           .material_count = 3,
                           .placements = dpls,
                           .placement_count = 3};
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, NULL) && umber_target_read(t, px_before, sizeof px_before));
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, NULL));
        hide_dual_src_blend = !start_no_dual;
        lose_fence = true;
        memset(px_after, 0, sizeof px_after);
        assert(umber_target_read(t, px_after, sizeof px_after) && !lose_fence);
        assert(strstr(umber_vulkan_describe(b), start_no_dual ? "glass_blend=dual" : "glass_blend=punch_add") != NULL);
        int worst = 0;
        for (size_t i = 0; i < sizeof px_before; i++) {
            int diff = abs((int)px_before[i] - (int)px_after[i]);
            if (diff > worst) {
                worst = diff;
            }
        }
        assert(worst <= 1);
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        hide_dual_src_blend = false;
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    free(rec);
}

static void test_material_storage_range_limit(void) {
    char why[512] = "";
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* 1. Tight maxStorageBufferRange (1024 B): fits 5 rows, rejects 6 rows, never binds VK_WHOLE_SIZE. */
    fake_max_storage_range = 1024u;
    track_material_desc_writes = true;
    material_desc_writes = 0;
    last_material_desc_range = 0;
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_material mats[100];
    umber_material_placement pls[8];
    umber_command cmds[8];
    memset(cmds, 0, sizeof cmds);
    for (uint32_t i = 0; i < 100; i++) {
        mats[i] = umber_default_material();
        mats[i].base_colour[0] = (float)(i % 10) / 10.0f;
    }
    for (uint32_t i = 0; i < 8; i++) {
        pls[i] = umber_default_placement(i);
        cmds[i] = (umber_command){
            .kind = UMBER_MATERIAL, .element = i + 1, .x = (float)(i * 4), .y = 0, .w = 4, .h = 4, .ref = i};
    }

    umber_frame fr = {.commands = cmds,
                      .count = 4,
                      .clear = 0xff000000u,
                      .materials = mats,
                      .material_count = 100,
                      .placements = pls,
                      .placement_count = 8};
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->material_bytes == 4u * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(material_desc_writes == 1 && last_material_desc_range == 1024u);

    fr.count = 5;
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->material_bytes == 5u * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(material_desc_writes == 1 && last_material_desc_range == 1024u);

    /* Drawing sparse high-index rows still packs only 2 rows and stays within 1024 B. */
    pls[0].material = 0;
    pls[1].material = 99;
    fr.count = 2;
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->material_bytes == 2u * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(material_desc_writes == 1);

    /* 6 live distinct rows (1152 B > 1024 B) fail cleanly before binding with 0 validation errors. */
    pls[1].material = 1;
    fr.count = 6;
    assert(umber_draw(g, t, &fr, rec) == 0);
    assert(strstr(umber_error(g), "maxStorageBufferRange") != NULL);
    assert(material_desc_writes == 1);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 2. Buffer growth past maxStorageBufferRange clamps descriptor range and updates descriptor once. */
    fake_max_storage_range = 100000u;
    material_desc_writes = 0;
    last_material_desc_range = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    enum { BIG = 521 };
    umber_material *bmats = calloc(BIG, sizeof *bmats);
    umber_material_placement *bpls = calloc(BIG, sizeof *bpls);
    umber_command *bcmds = calloc(BIG, sizeof *bcmds);
    assert(bmats != NULL && bpls != NULL && bcmds != NULL);
    for (uint32_t i = 0; i < BIG; i++) {
        bmats[i] = umber_default_material();
        bmats[i].base_colour[3] = 0.5f;
        bpls[i] = umber_default_placement(i);
        bcmds[i] = (umber_command){.kind = UMBER_MATERIAL, .element = i + 1, .x = 0, .y = 0, .w = 4, .h = 4, .ref = i};
    }
    umber_frame bfr = {.commands = bcmds,
                       .count = 300,
                       .clear = 0xff000000u,
                       .materials = bmats,
                       .material_count = BIG,
                       .placements = bpls,
                       .placement_count = BIG};
    assert(umber_draw(g, t, &bfr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(material_desc_writes == 1 && last_material_desc_range == 65536u);
    bfr.count = 400; /* 76800 B fits 100000 B, but fit_buffer grows to 131072 B */
    assert(umber_draw(g, t, &bfr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(material_desc_writes == 2 && last_material_desc_range == 100000u);
    bfr.count = 400; /* steady-state reuse emits 0 descriptor updates */
    assert(umber_draw(g, t, &bfr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(material_desc_writes == 2);
    bfr.count = BIG; /* 521 * 192 = 100032 B > 100000 B */
    assert(umber_draw(g, t, &bfr, rec) == 0);
    assert(strstr(umber_error(g), "maxStorageBufferRange") != NULL);
    assert(material_desc_writes == 2);
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(bcmds);
    free(bpls);
    free(bmats);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    fake_max_storage_range = 0;
    track_material_desc_writes = false;
    free(rec);
}

static void test_material_storage_range_recovery(void) {
    static const list initial = {
        "initial",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "initial"}}};
    static const list both = {
        "two-candidates",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, true, "tight"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "roomy"}}};
    umber_material m[6];
    umber_material_placement p[6];
    umber_command c[6];
    memset(c, 0, sizeof c);
    for (uint32_t i = 0; i < 6; i++) {
        m[i] = umber_default_material();
        m[i].base_colour[0] = (float)(i + 1) / 6.0f;
        m[i].base_colour[1] = 0.25f;
        m[i].base_colour[2] = 1.0f - (float)i / 6.0f;
        p[i] = umber_default_placement(i);
        c[i] = (umber_command){.kind = UMBER_MATERIAL, .x = (float)(i * 4), .y = 0, .w = 4, .h = 4, .ref = i};
    }
    umber_frame f = {.commands = c,
                     .count = 6,
                     .clear = 0xff000000u,
                     .materials = m,
                     .material_count = 6,
                     .placements = p,
                     .placement_count = 6};

    /* 1. Active draw recovery skips tight (1024 B) discrete candidate and selects roomy integrated candidate. */
    active_list = &initial;
    storage_range_limit_name = "tight";
    storage_range_limit_for_name = 1024u;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    material_desc_writes = 0;
    last_material_desc_range = 0;
    track_material_desc_writes = true;
    assert(umber_draw(g, t, &f, rec) == 1);
    assert(material_desc_writes == 1 && last_material_desc_range == 65536u);
    active_list = &both;
    lose_fence = true;
    assert(umber_draw(g, t, &f, rec) == 1 && umber_finish(g, rec) == 1);
    assert(!lose_fence && rec->recovered_devices == 1);
    assert(strstr(umber_vulkan_describe(b), "device=roomy ") != NULL);
    assert(material_desc_writes == 2 && last_material_desc_range == 65536u);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 2. Kept-frame replay recovery also skips tight (1024 B) and preserves pixels on roomy. */
    active_list = &initial;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    uint8_t original[32 * 32 * 4] = {0};
    uint8_t replayed[32 * 32 * 4] = {0};
    umber_target_capture(t);
    assert(umber_draw(g, t, &f, rec) == 1 && umber_finish(g, rec) == 1 &&
           umber_target_read(t, original, sizeof original) == 1);
    umber_target_capture(t);
    assert(umber_draw(g, t, &f, rec) == 1);
    active_list = &both;
    lose_fence = true;
    assert(umber_target_read(t, replayed, sizeof replayed) == 1);
    assert(!lose_fence && strstr(umber_vulkan_describe(b), "device=roomy ") != NULL);
    assert(memcmp(original, replayed, sizeof original) == 0);
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 3. Sole undersized replacement fails only the oversized draw/capture and stays usable for smaller draws. */
    static const list tight_only = {
        "tight-only",
        false,
        1,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, true, "tight"}},
    };
    for (int read_mode = 0; read_mode < 2; read_mode++) {
        active_list = &initial;
        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        g = umber_open(b, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(b, 32, 32, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_target_capture(t);
        assert(umber_draw(g, t, &f, rec) == 1);
        if (!read_mode) {
            umber_target_capture(t);
        }
        active_list = &tight_only;
        lose_fence = true;
        int ok = read_mode ? umber_target_read(t, replayed, sizeof replayed) : umber_draw(g, t, &f, rec);
        assert(ok == 0 && !lose_fence && !umber_backend_lost(b));
        assert(strstr(umber_vulkan_describe(b), "device=tight ") != NULL);
        if (read_mode) {
            int cw = 0, ch = 0;
            assert(umber_target_captured(t, &cw, &ch) == 0);
        } else {
            assert(strstr(umber_error(g), "maxStorageBufferRange") != NULL);
        }
        umber_frame small = f;
        small.count = 1;
        umber_target_capture(t);
        assert(umber_draw(g, t, &small, rec) == 1 && umber_finish(g, rec) == 1 &&
               umber_target_read(t, replayed, sizeof replayed) == 1);
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 4. Kept glass capture skips ranked GPU failing both backdrop extent and material range, replaying on roomy. */
    static const list glass_both = {
        "glass-tight-and-roomy",
        false,
        2,
        {{false, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 64, true, "tight"},
         {true, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384, false, "roomy"}},
    };
    umber_material gm[6];
    umber_command gc[6];
    for (uint32_t i = 0; i < 6; i++) {
        gm[i] = m[i];
        gm[i].transmission = 1.0f;
        gc[i] =
            (umber_command){.kind = UMBER_MATERIAL, .x = (float)(i * 4), .y = 0, .w = 200.0f, .h = 200.0f, .ref = i};
    }
    umber_frame gf = {.commands = gc,
                      .count = 6,
                      .clear = 0xff342412u,
                      .materials = gm,
                      .material_count = 6,
                      .placements = p,
                      .placement_count = 6};
    active_list = &initial;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &gf, rec) == 1 && umber_finish(g, rec) == 1 &&
           umber_target_read(t, original, sizeof original) == 1);
    umber_target_capture(t);
    assert(umber_draw(g, t, &gf, rec) == 1);
    active_list = &glass_both;
    lose_fence = true;
    assert(umber_target_read(t, replayed, sizeof replayed) == 1);
    assert(!lose_fence && strstr(umber_vulkan_describe(b), "device=roomy ") != NULL);
    assert(memcmp(original, replayed, sizeof original) == 0);
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 5. Second loss during capture replay onto sole tight replacement invalidates capture on first failed read. */
    static const list roomy_only = {
        "roomy-only",
        false,
        1,
        {{true, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384, false, "roomy"}},
    };
    active_list = &initial;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 32, 32, why, sizeof why);
    umber_target *other = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(g != NULL && t != NULL && other != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &f, rec) == 1);
    active_list = &roomy_only;
    lose_fence = true;
    umber_frame small_other = f;
    small_other.count = 1;
    assert(umber_draw(g, other, &small_other, rec) == 1 && !lose_fence);
    int cw = 0, ch = 0;
    assert(umber_target_captured(t, &cw, &ch) == 1);
    active_list = &tight_only;
    lose_fence = true;
    assert(umber_target_read(t, replayed, sizeof replayed) == 0 && !lose_fence && !umber_backend_lost(b));
    assert(strstr(umber_vulkan_describe(b), "device=tight ") != NULL);
    assert(umber_target_captured(t, &cw, &ch) == 0);
    umber_target_capture(other);
    assert(umber_draw(g, other, &small_other, rec) == 1 && umber_finish(g, rec) == 1 &&
           umber_target_read(other, replayed, sizeof replayed) == 1);
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    umber_target_close(other);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    free(rec);
    track_material_desc_writes = false;
    storage_range_limit_name = NULL;
    storage_range_limit_for_name = 0;
    active_list = NULL;
}

static void test_material_glow_prepare_and_replay(void) {
    enum { W = 64, H = 64 };
    uint8_t px_before[W * H * 4];
    uint8_t px_after[W * H * 4];
    char why[512] = "";
    for (int dir = 0; dir < 2; dir++) {
        bool start_paged = dir == 1;
        hide_bindless = start_paged;
        glow_pipe_attempts = 0;
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=paged" : "textures=bindless") != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        umber_material mat = umber_default_material();
        mat.base_colour[0] = 0.1f;
        mat.base_colour[1] = 0.1f;
        mat.base_colour[2] = 0.1f;
        mat.base_colour[3] = 1.0f;
        mat.studio_gain = 0.0f;
        mat.emission[0] = 1.0f;
        mat.emission[1] = 0.0f;
        mat.emission[2] = 0.0f;
        mat.emission[3] = 1.0f;
        mat.emission_glow = 8.0f;
        umber_material_placement pl = umber_default_placement(0);
        umber_command cmd = {
            .kind = UMBER_MATERIAL, .element = 1, .x = 16, .y = 16, .w = 32, .h = 32, .radii = {8, 8, 8, 8}, .ref = 0};
        umber_frame fr = {.commands = &cmd,
                          .count = 1,
                          .clear = 0xff000000u,
                          .materials = &mat,
                          .material_count = 1,
                          .placements = &pl,
                          .placement_count = 1};

        /* umber_prepare pre-warms material_glow_main; drawing reuses it without recreating. */
        assert(umber_prepare(g, &fr));
        assert(glow_pipe_attempts == 1);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, px_before, sizeof px_before));
        assert(glow_pipe_attempts == 1);
        const uint8_t *halo = &px_before[(32 * W + 49) * 4];
        assert(abs((int)halo[0] - 160) <= 1 && halo[1] == 0 && halo[2] == 0 && halo[3] == 255);

        /* Kept-frame replay across bindless <-> paged rebuilds glow ops without coalescing into opaque. */
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, NULL));
        hide_bindless = !start_paged;
        lose_fence = true;
        memset(px_after, 0, sizeof px_after);
        assert(umber_target_read(t, px_after, sizeof px_after) && !lose_fence);
        assert(strstr(umber_vulkan_describe(b), start_paged ? "textures=bindless" : "textures=paged") != NULL);
        assert(glow_pipe_attempts == 2);
        assert(memcmp(px_after, px_before, sizeof px_before) == 0);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        hide_bindless = false;
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
}

static void test_turned_glass_replay(void) {
    enum { W = 64, H = 64 };
    uint8_t before[W * H * 4], after[W * H * 4];
    char why[256] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g && t);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_material mat = umber_default_material();
    mat.studio_gain = 0.0f;
    mat.transmission = 1.0f;
    mat.frost_space = UMBER_FROST_EXACT;
    mat.refraction = -8.0f;
    mat.rim_band = 8.0f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = 3;
    pl.opacity = 0.625f;
    const umber_command cmds[] = {
        {.kind = UMBER_FILL, .w = W, .h = H, .colour = 0xff100c08u},
        {.kind = UMBER_FILL, .y = 55, .w = W, .h = 9, .colour = 0xff0a14f0u},
        {.kind = UMBER_PUNCH, .x = 24, .y = 51, .w = 3, .h = 3, .colour = UINT32_MAX},
        {.kind = UMBER_TURN, .x = 30, .y = 30, .ref = 1, .p = {90.0f}},
        {.kind = UMBER_MATERIAL, .x = 34, .y = 30, .w = 20, .h = 10, .radii = {1, 2, 3, 0}},
    };
    umber_frame fr = {
        .commands = cmds, .count = 5, .materials = &mat, .material_count = 1, .placements = &pl, .placement_count = 1};
    assert(umber_prepare(g, &fr));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, before, sizeof before));
    const uint8_t *glass = &before[(53 * W + 25) * 4];
    assert(glass[0] >= 149 && glass[0] <= 151 && glass[3] >= 158 && glass[3] <= 160);
    assert(before[(54 * W + 25) * 4] == 8);

    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL));
    hide_bindless = true;
    lose_fence = true;
    assert(umber_target_read(t, after, sizeof after) && !lose_fence);
    assert(strstr(umber_vulkan_describe(b), "textures=paged") != NULL);
    assert(memcmp(before, after, sizeof before) == 0);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    hide_bindless = false;
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_screen_space_backdrop_replay(void) {
    enum { W = 96, H = 64 };
    uint8_t before[W * H * 4], after[W * H * 4];
    char why[256] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g && t);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_material mat = umber_default_material();
    mat.studio_gain = 0.0f;
    mat.transmission = 1.0f;
    mat.frost = 1.5f;
    mat.frost_space = UMBER_FROST_EXACT;
    mat.refraction = -8.0f;
    mat.rim_band = 10.0f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = UMBER_BACKDROP_SCREEN;
    const umber_command cmds[] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = W, .h = H, .colour = 0xff1c1410u, .plane = 0},
        {.kind = UMBER_MATERIAL, .x = 12, .y = 12, .w = 44, .h = 40, .radii = {6, 6, 6, 6}, .ref = 0, .plane = 1},
        {.kind = UMBER_FILL, .x = 58, .y = 12, .w = 24, .h = 40, .colour = 0xff2040f0u, .plane = 0},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 3,
                      .clear = 0xff000000u,
                      .materials = &mat,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1};
    assert(umber_prepare(g, &fr));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, before, sizeof before));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL));
    hide_bindless = true;
    lose_fence = true;
    assert(umber_target_read(t, after, sizeof after) && !lose_fence);
    assert(strstr(umber_vulkan_describe(b), "textures=paged") != NULL);
    assert(memcmp(before, after, sizeof before) == 0);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    hide_bindless = false;
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_elevated_opaque_replay(void) {
    enum { W = 96, H = 64 };
    uint8_t before[W * H * 4], after[W * H * 4];
    umber_studio st = umber_default_studio();
    st.shadow_dir[0] = 1.0f;
    st.shadow_dir[1] = 0.0f;
    st.shadow_blur_scale = 0.5f;
    st.shadow_alpha = 0.625f;
    umber_material m = umber_default_material();
    m.studio_gain = 0.0f;
    m.elevation = 12.0f;
    umber_material_placement p = umber_default_placement(0);
    const umber_command cmds[] = {
        {.kind = UMBER_MATERIAL, .x = 8, .y = 20, .w = 24, .h = 24, .radii = {4, 4, 4, 4}},
        {.kind = UMBER_MATERIAL, .x = 48, .y = 20, .w = 24, .h = 24, .radii = {4, 7, 4, 4}},
    };
    const umber_frame fr = {.commands = cmds,
                            .count = 2,
                            .clear = UINT32_MAX,
                            .materials = &m,
                            .material_count = 1,
                            .placements = &p,
                            .placement_count = 1,
                            .studio = &st};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    for (int paged = 0; paged < 2; paged++) {
        hide_bindless = paged != 0;
        elevation_float_images = elevation_blits = 0;
        track_elevation_resources = true;
        char why[512] = "";
        umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g && t);
        umber_faults(g, UMBER_FAULT_UNDITHERED);
        umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_PASSES);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, before, sizeof before));
        assert(rec->kind_instances[UMBER_STAT_SHADOW] == 1 && rec->kind_instances[UMBER_STAT_MATERIAL] == 3);
        assert(rec->pass_breaks == 0);
        assert(before[(32 * W + 38) * 4] < 128 && before[(32 * W + 78) * 4] < 128);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, NULL));
        hide_bindless = !hide_bindless;
        lose_fence = true;
        assert(umber_target_read(t, after, sizeof after) && !lose_fence);
        assert(strstr(umber_vulkan_describe(b), paged ? "textures=bindless" : "textures=paged") != NULL);
        assert(memcmp(after, before, sizeof before) == 0);
        assert(elevation_float_images == 0 && elevation_blits == 0);
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        track_elevation_resources = false;
        hide_bindless = false;
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    free(rec);
}

static void test_clear_take_without_blur_pipeline(void) {
    enum { W = 32, H = 32 };
    const uint32_t compats[2] = {0, UMBER_VULKAN_COMPAT_VK11};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    for (int ci = 0; ci < 2; ci++) {
        for (int no_dual = 0; no_dual < 2; no_dual++) {
            hide_dual_src_blend = no_dual != 0;
            fail_blur_always = true;
            fail_blur = false;
            lens_pipelines = 0;
            blur_pipe_attempts = 0;

            char why[512] = "";
            umber_vulkan_options opts = {
                .frames_in_flight = 1,
                .cpu = true,
                .cpu_lenses = true,
                .validation = true,
                .compat_flags = compats[ci],
            };
            umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
            assert(b != NULL);
            const char *desc = umber_vulkan_describe(b);
            assert(strstr(desc, ci == 0 ? "textures=bindless" : "textures=paged") != NULL);
            assert(strstr(desc, no_dual ? "glass_blend=punch_add" : "glass_blend=dual") != NULL);
            umber *g = umber_open(b, NULL, 0, why, sizeof why);
            umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
            assert(g != NULL && t != NULL);
            umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);
            umber_faults(g, UMBER_FAULT_UNDITHERED);

            umber_material mat = umber_default_material();
            mat.studio_gain = 0.0f;
            mat.transmission = 1.0f;
            mat.frost = 0.0f;
            umber_material_placement pl = umber_default_placement(0);
            pl.backdrop = 1;
            umber_command cmds[2] = {
                {.kind = UMBER_FILL, .element = 1, .w = W, .h = H, .colour = 0xff285ab4u},
                {.kind = UMBER_MATERIAL, .element = 2, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
            };
            umber_frame fr = {
                .commands = cmds,
                .count = 2,
                .materials = &mat,
                .material_count = 1,
                .placements = &pl,
                .placement_count = 1,
            };

            /* Clear-only prepare, draw, and device-loss recovery never request blur_main. */
            assert(umber_prepare(g, &fr));
            assert(blur_pipe_attempts == 0 && lens_pipelines == 1);

            uint8_t px[W * H * 4];
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px, sizeof px));
            assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
            assert(blur_pipe_attempts == 0 && lens_pipelines == 1);
            const uint8_t *mid = &px[(16 * W + 16) * 4];
            assert(mid[0] == 0xb4 && mid[1] == 0x5a && mid[2] == 0x28 && mid[3] == 0xff);

            assert(umber_draw(g, t, &fr, rec));
            lose_fence = true;
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px, sizeof px));
            assert(!lose_fence && !umber_backend_lost(b) && rec->recovered_devices == 1);
            assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
            assert(blur_pipe_attempts == 0 && lens_pipelines == 2);
            assert(mid[0] == 0xb4 && mid[1] == 0x5a && mid[2] == 0x28 && mid[3] == 0xff);

            /* A blurred frame still requires blur_main and recovers cleanly from transient OOM via reclaim. */
            mat.frost = 2.0f;
            fail_blur_always = false;
            fail_blur = true;
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px, sizeof px));
            assert(!fail_blur && !umber_backend_lost(b) && rec->recovered_devices == 1 && rec->recovered_memory == 1);
            assert(blur_pipe_attempts == 2 && rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

            uint32_t errors = 0, warnings = 0;
            umber_vulkan_validation(b, &errors, &warnings);
            assert(errors == 0 && warnings == 0);
            umber_forget_record(g, rec);
            umber_target_close(t);
            umber_close(g);
            umber_backend_close(b);

            /* Persistent blur_main failure rejects a blurred frame cleanly without crashing. */
            fail_blur_always = true;
            blur_pipe_attempts = 0;
            b = umber_vulkan_open(&opts, why, sizeof why);
            assert(b != NULL);
            g = umber_open(b, NULL, 0, why, sizeof why);
            t = umber_offscreen_target(b, W, H, why, sizeof why);
            assert(g != NULL && t != NULL);
            assert(!umber_draw(g, t, &fr, rec));
            assert(blur_pipe_attempts > 0);
            umber_vulkan_validation(b, &errors, &warnings);
            assert(errors == 0 && warnings == 0);
            umber_forget_record(g, rec);
            umber_target_close(t);
            umber_close(g);
            umber_backend_close(b);
        }
    }
    fail_blur_always = false;
    fail_blur = false;
    hide_dual_src_blend = false;
    free(rec);
}

static void run_lens_reuse_alloc_case(uint32_t compat_flags) {
    enum { W = 960, H = 800 };
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].transmission = 1.0f;
    mats[0].frost = 8.0f;
    mats[0].refraction = 12.0f;
    mats[0].rim_band = 14.0f;
    mats[0].rim_softness = 16.0f;
    mats[0].studio_gain = 0.0f;
    mats[1].transmission = 1.0f;
    mats[1].frost = 0.0f;
    mats[1].refraction = 10.0f;
    mats[1].rim_band = 12.0f;
    mats[1].studio_gain = 0.0f;
    umber_material_placement places[2] = {
        {.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f},
        {.material = 1, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f},
    };
    umber_command cmds[3] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = 0xff203040u},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 16, .y = 16, .w = 728, .h = 728, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 760, .y = 16, .w = 180, .h = 140, .ref = 1},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 3,
                      .materials = mats,
                      .material_count = 2,
                      .placements = places,
                      .placement_count = 2,
                      .clear = 0xff101820u};

    /* Warm both in-flight slots. */
    for (int i = 0; i < 2; i++) {
        assert(umber_draw(g, t, &fr, rec) && rec->lenses == 2 && rec->lens_fallbacks == 0);
    }
    assert(umber_finish(g, rec));

    /* Oscillate ±1..16 px horizontally and vertically across both slots: 0 image or memory allocations. */
    static const int deltas[8][2] = {{0, 0}, {-1, 0}, {-2, -1}, {-16, -8}, {-1, -16}, {0, -2}, {-7, -3}, {-15, -15}};
    track_lens_image_ops = true;
    lens_image_creates = 0;
    lens_image_destroys = 0;
    lens_memory_allocs = 0;
    for (int step = 0; step < 16; step++) {
        int dx = deltas[step % 8][0];
        int dy = deltas[step % 8][1];
        cmds[1].w = (float)(728 + dx);
        cmds[1].h = (float)(728 + dy);
        cmds[2].w = (float)(180 + dx);
        cmds[2].h = (float)(140 + dy);
        assert(umber_draw(g, t, &fr, rec) && rec->lenses == 2 && rec->lens_fallbacks == 0);
    }
    assert(umber_finish(g, rec));
    assert(lens_image_creates == 0 && lens_image_destroys == 0 && lens_memory_allocs == 0);

    /* Bucket-boundary oscillation across an actual 512/513 px backdrop threshold (copy-only, zero optical margin)
       must stay allocation-free after 2-slot warmup; assert real take region widths cross 513 <-> 512 <-> 497. */
    umber_material copy_mat = umber_default_material();
    copy_mat.transmission = 1.0f;
    copy_mat.frost = 0.0f;
    copy_mat.refraction = 0.0f;
    copy_mat.rim_band = 0.0f;
    copy_mat.rim_softness = 0.0f;
    copy_mat.studio_gain = 0.0f;
    umber_material_placement copy_place = {.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    umber_command copy_cmds[2] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = 0xff203040u},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 16, .y = 16, .w = 509, .h = 509, .ref = 0},
    };
    umber_frame copy_fr = {.commands = copy_cmds,
                           .count = 2,
                           .materials = &copy_mat,
                           .material_count = 1,
                           .placements = &copy_place,
                           .placement_count = 1,
                           .clear = 0xff101820u};
    for (int i = 0; i < 2; i++) {
        assert(umber_draw(g, t, &copy_fr, rec) && rec->lenses == 1 && rec->lens_fallbacks == 0);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].region[2] == 513 && rec->lens_rows[0].region[3] == 513);
    }
    assert(umber_finish(g, rec));
    lens_memory_allocs = 0;
    lens_image_creates = 0;
    lens_image_destroys = 0;
    static const int boundary[6][4] = {
        {508, 508, 512, 512}, {509, 508, 513, 512}, {493, 509, 497, 513},
        {508, 493, 512, 497}, {509, 509, 513, 513}, {508, 508, 512, 512},
    };
    for (int step = 0; step < 6; step++) {
        copy_cmds[1].w = (float)boundary[step][0];
        copy_cmds[1].h = (float)boundary[step][1];
        assert(umber_draw(g, t, &copy_fr, rec) && rec->lenses == 1 && rec->lens_fallbacks == 0);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].region[2] == boundary[step][2] &&
               rec->lens_rows[0].region[3] == boundary[step][3]);
    }
    assert(umber_finish(g, rec));
    assert(lens_image_creates == 0 && lens_image_destroys == 0 && lens_memory_allocs == 0);

    /* Drastic shrink (> 2x bucket: 513 -> 120) must reclaim oversized images, then reuse at the smaller bucket. */
    copy_cmds[1].w = 116;
    copy_cmds[1].h = 116;
    for (int i = 0; i < 2; i++) {
        assert(umber_draw(g, t, &copy_fr, rec) && rec->lenses == 1 && rec->lens_fallbacks == 0);
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].region[2] == 120 && rec->lens_rows[0].region[3] == 120);
    }
    assert(umber_finish(g, rec));
    assert(lens_image_destroys > 0 && lens_image_creates > 0);
    lens_memory_allocs = 0;
    lens_image_creates = 0;
    lens_image_destroys = 0;
    for (int step = 0; step < 6; step++) {
        copy_cmds[1].w = (float)(116 - (step % 3) * 7);
        copy_cmds[1].h = (float)(116 - ((step + 1) % 3) * 5);
        assert(umber_draw(g, t, &copy_fr, rec) && rec->lenses == 1 && rec->lens_fallbacks == 0);
    }
    assert(umber_finish(g, rec));
    assert(lens_image_creates == 0 && lens_image_destroys == 0 && lens_memory_allocs == 0);

    track_lens_image_ops = false;
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void run_lens_capacity_oom_fallback_case(uint32_t compat_flags) {
    /* 1. Multi-take scene whose bucketed capacity (5 x 4096x2048 = 320 MiB) exceeds LENS_BUDGET (128 MiB) while exact
       size (5 x 2052x1104 = 86.4 MiB) fits: must automatically allocate exact extents and render under a 128 MiB cap.
       2. Multi-take scene whose bucketed capacity (5 x 2048x1024 = 80 MiB <= 128 MiB) hits device OOM under a tighter
       cap (48 MiB): must clear padded pairs and succeed via exact-extent fallback (~20.4 MiB). */
    char why[512] = "";
    memset(allocations, 0, sizeof allocations);
    live_bytes = 0;
    memory_calls = 0;
    dedicated_calls = 0;
    alloc_live_cap = 0;
    count_memory = true;

    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 2080, 1140, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_material copy_mat = umber_default_material();
    copy_mat.transmission = 1.0f;
    copy_mat.frost = 0.0f;
    copy_mat.refraction = 0.0f;
    copy_mat.rim_band = 0.0f;
    copy_mat.rim_softness = 0.0f;
    copy_mat.studio_gain = 0.0f;
    umber_material_placement place = {.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    umber_command cmds[6] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 2080, .h = 1140, .colour = 0xff203040u},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 8, .y = 8, .w = 2048, .h = 1100, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 8, .y = 8, .w = 2048, .h = 1100, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 4, .x = 8, .y = 8, .w = 2048, .h = 1100, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 5, .x = 8, .y = 8, .w = 2048, .h = 1100, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 6, .x = 8, .y = 8, .w = 2048, .h = 1100, .ref = 0},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 6,
                      .materials = &copy_mat,
                      .material_count = 1,
                      .placements = &place,
                      .placement_count = 1,
                      .clear = 0xff101820u};

    VkDeviceSize base_live = live_bytes;
    alloc_live_cap = base_live + (UINT64_C(128) << 20);
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 5 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));
    /* Initially selected exact pass must not increment recovered_memory. */
    assert(rec->recovered_memory == 0);

    /* Phase 2 (cold backend): 5 x 1030x520 (exact ~20.4 MiB, bucketed 80 MiB <= 128 MiB) under a tight 48 MiB
       allowance must hit bucketed OOM, clear padded pairs, succeed via exact fallback, and increment recovered_memory. */
    alloc_live_cap = 0;
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    memset(allocations, 0, sizeof allocations);
    live_bytes = 0;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 2080, 1140, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    for (int i = 1; i <= 5; i++) {
        cmds[i].w = 1026;
        cmds[i].h = 516;
    }
    base_live = live_bytes;
    alloc_live_cap = base_live + (UINT64_C(48) << 20);
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 5 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));
    assert(rec->recovered_memory == 1);

    alloc_live_cap = 0;
    errors = 0;
    warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    count_memory = false;
}

static void run_lens_warmed_transition_and_hysteresis_cap_case(uint32_t compat_flags) {
    /* 1. Under a constant 82 MiB allowance above baseline, warm 5 x 1030x520 (~80 MiB bucketed), then
       transition directly to 3 x 2052x1104 (bucketed 192 MiB > 128 MiB -> exact ~51.8 MiB): stale buckets
       must be reclaimed so the transition succeeds without OOM.
       2. Warm 5 x 1030x520 (5 x 16 MiB), then shrink those 5 to 1024x512 while adding 4 x 1030x520:
       hysteresis retention must be charged against the 128 MiB bucket budget so total live lens bytes
       stay <= 128 MiB (~84 MiB instead of 144 MiB). */
    char why[512] = "";
    memset(allocations, 0, sizeof allocations);
    live_bytes = 0;
    memory_calls = 0;
    dedicated_calls = 0;
    alloc_live_cap = 0;
    count_memory = true;

    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 2080, 1140, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_material copy_mat = umber_default_material();
    copy_mat.transmission = 1.0f;
    copy_mat.frost = 0.0f;
    copy_mat.refraction = 0.0f;
    copy_mat.rim_band = 0.0f;
    copy_mat.rim_softness = 0.0f;
    copy_mat.studio_gain = 0.0f;
    umber_material_placement place = {.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    umber_command cmds[10];
    memset(cmds, 0, sizeof cmds);
    cmds[0] = (umber_command){.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 2080, .h = 1140, .colour = 0xff203040u};
    for (int i = 1; i <= 5; i++) {
        cmds[i] = (umber_command){.kind = UMBER_MATERIAL, .element = (uint32_t)(i + 1), .x = 8, .y = 8, .w = 1026, .h = 516, .ref = 0};
    }
    umber_frame fr = {.commands = cmds,
                      .count = 6,
                      .materials = &copy_mat,
                      .material_count = 1,
                      .placements = &place,
                      .placement_count = 1,
                      .clear = 0xff101820u};

    VkDeviceSize base_live = live_bytes;
    alloc_live_cap = base_live + (UINT64_C(82) << 20);
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 5 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));

    for (int i = 1; i <= 3; i++) {
        cmds[i].w = 2048;
        cmds[i].h = 1100;
    }
    fr.count = 4;
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 3 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));

    /* Hysteresis budget cap: re-warm 5 x 1030x520, then shrink to 1024x512 + add 4 x 1030x520. */
    alloc_live_cap = 0;
    for (int i = 1; i <= 5; i++) {
        cmds[i].w = 1026;
        cmds[i].h = 516;
    }
    fr.count = 6;
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 5 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));

    for (int i = 1; i <= 5; i++) {
        cmds[i].w = 1020;
        cmds[i].h = 508;
    }
    for (int i = 6; i <= 9; i++) {
        cmds[i] = (umber_command){.kind = UMBER_MATERIAL, .element = (uint32_t)(i + 1), .x = 8, .y = 8, .w = 1026, .h = 516, .ref = 0};
    }
    fr.count = 10;
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 9 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));
    assert(live_bytes >= base_live && (live_bytes - base_live) <= (UINT64_C(128) << 20));

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    count_memory = false;
}

static void run_lens_mixed_slot_oom_pixel_parity_case(uint32_t compat_flags) {
    /* On a 2-slot backend, inject OOM on the first 256-wide lens bucket allocation so slot 0 falls back
       to exact capacity while slot 1 later allocates the 256 bucket. Once the fault clears, slot 0 must
       promote back to bucket parity so 4 consecutive identical draws are byte-identical (0 LSB drift). */
    enum { W = 320, H = 200 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *ref = malloc(bytes);
    uint8_t *got = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(ref != NULL && got != NULL && rec != NULL);

    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_command cmds[66];
    uint32_t n = 0;
    uint32_t seed = 0x12345678u;
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            seed = seed * 1664525u + 1013904223u;
            cmds[n++] = (umber_command){
                .kind = UMBER_FILL,
                .element = n + 1,
                .x = (float)(x * 40),
                .y = (float)(y * 25),
                .w = 40.0f,
                .h = 25.0f,
                .colour = 0xff000000u | (seed & 0x00ffffffu),
            };
        }
    }
    umber_material mat = umber_default_material();
    mat.transmission = 0.85f;
    mat.frost = 6.0f;
    mat.refraction = 1.5f;
    mat.rim_band = 0.0f;
    mat.rim_softness = 0.0f;
    umber_material_placement place = {.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    /* Fractional coordinates + blur that requests a 256x128 bucket (active ~180x96). */
    cmds[n++] = (umber_command){.kind = UMBER_MATERIAL, .element = 100, .x = 24.3f, .y = 20.7f, .w = 240.5f, .h = 120.5f, .ref = 0};
    umber_frame fr = {.commands = cmds,
                      .count = n,
                      .materials = &mat,
                      .material_count = 1,
                      .placements = &place,
                      .placement_count = 1,
                      .clear = 0xff101820u};

    fail_create_image_width = 256;
    assert(umber_draw(g, t, &fr, rec) && rec->lenses == 1 && rec->lens_fallbacks == 0);
    assert(umber_finish(g, rec));
    assert(fail_create_image_width == 0 && rec->recovered_memory == 1);

    for (int f = 0; f < 4; f++) {
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
        assert(rec->lenses == 1 && rec->lens_fallbacks == 0);
        uint8_t *dst = f == 0 ? ref : got;
        assert(umber_target_read(t, dst, bytes));
        if (f > 0) {
            assert(memcmp(ref, got, bytes) == 0);
        }
    }

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    free(got);
    free(ref);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void run_pipeline_layout_audit_case(const char *font_path, uint32_t compat_flags) {
    pthread_mutex_lock(&layout_audit_lock);
    memset(audited_modules, 0, sizeof audited_modules);
    memset(audited_layouts, 0, sizeof audited_layouts);
    audited_pipelines_checked = 0;
    audited_layout_failures = 0;
    audit_pipeline_layouts = true;
    pthread_mutex_unlock(&layout_audit_lock);

    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = true,
        .cpu_lenses = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 128, 128, why, sizeof why);
    assert(g != NULL && t != NULL);

    uint8_t img[8 * 8 * 4];
    memset(img, 0xff, sizeof img);
    assert(umber_image(g, 1, 8, 8, img));

    umber_lens lens = {
        .deviation = 4.0f,
        .reach = 6.0f,
        .band = 8.0f,
        .opacity = 1.0f,
        .tint = {1.0f, 1.0f, 1.0f, 0.2f},
        .backdrop = UMBER_BACKDROP_SCREEN,
    };
    umber_material mats[3];
    memset(mats, 0, sizeof mats);
    mats[0].base_colour[0] = 0.2f;
    mats[0].base_colour[1] = 0.6f;
    mats[0].base_colour[2] = 0.9f;
    mats[0].base_colour[3] = 1.0f;
    mats[1].base_colour[0] = 0.3f;
    mats[1].base_colour[1] = 0.8f;
    mats[1].base_colour[2] = 0.4f;
    mats[1].base_colour[3] = 1.0f;
    mats[1].emission[0] = 0.9f;
    mats[1].emission[1] = 0.3f;
    mats[1].emission[2] = 0.1f;
    mats[1].emission[3] = 1.0f;
    mats[1].emission_glow = 8.0f;
    mats[2].transmission = 1.0f;
    mats[2].frost = 4.0f;
    mats[2].frost_space = UMBER_FROST_EXACT;
    mats[2].refraction = 1.0f;
    mats[2].ior = 1.5f;
    mats[2].rim_band = 8.0f;
    mats[2].tint[0] = 1.0f;
    mats[2].tint[1] = 1.0f;
    mats[2].tint[2] = 1.0f;
    mats[2].tint[3] = 0.25f;
    umber_material_placement pls[3] = {
        {.material = 0, .opacity = 1.0f},
        {.material = 1, .opacity = 1.0f},
        {.material = 2, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f},
    };
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 128, .h = 24, .colour = 0xffffffffu, .plane = 0},
        {.kind = UMBER_FILL, .x = 4, .y = 28, .w = 32, .h = 24, .colour = 0x804080c0u, .plane = 0},
        {.kind = UMBER_FILL, .x = 40, .y = 28, .w = 32, .h = 24, .radii = {8, 8, 8, 8}, .colour = 0xff2030c0u, .plane = 0},
        {.kind = UMBER_BORDER, .x = 76, .y = 28, .w = 32, .h = 24, .radii = {6, 6, 6, 6}, .colour = 0xffc03020u, .p = {2.0f, 0, 0, 0}, .plane = 0},
        {.kind = UMBER_IMAGE, .x = 4, .y = 56, .w = 24, .h = 24, .radii = {4, 4, 4, 4}, .colour = 0xffffffffu, .ref = 1, .plane = 0},
        {.kind = UMBER_TEXT, .x = 4, .y = 4, .w = 100, .h = 20, .colour = 0xff101010u, .p = {14.0f, 400.0f, 0, 0}, .text = "Umber", .length = 5, .plane = 0},
        {.kind = UMBER_PUNCH, .x = 32, .y = 56, .w = 16, .h = 16, .radii = {4, 4, 4, 4}, .plane = 0},
        {.kind = UMBER_MATERIAL, .x = 52, .y = 56, .w = 28, .h = 24, .radii = {6, 6, 6, 6}, .ref = 0, .plane = 0},
        {.kind = UMBER_MATERIAL, .x = 84, .y = 56, .w = 28, .h = 24, .radii = {6, 6, 6, 6}, .ref = 1, .plane = 0},
        {.kind = UMBER_LENS, .x = 8, .y = 84, .w = 48, .h = 36, .radii = {10, 10, 10, 10}, .ref = 0, .plane = 1},
        {.kind = UMBER_MATERIAL, .x = 64, .y = 84, .w = 52, .h = 36, .radii = {10, 10, 10, 10}, .ref = 2, .plane = 1},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = (uint32_t)(sizeof cmds / sizeof cmds[0]),
        .lenses = &lens,
        .lens_count = 1,
        .materials = mats,
        .material_count = 3,
        .placements = pls,
        .placement_count = 3,
        .clear = 0xfff3f5f7u,
    };
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    free(rec);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    pthread_mutex_lock(&layout_audit_lock);
    uint32_t checked = audited_pipelines_checked;
    uint32_t failures = audited_layout_failures;
    audit_pipeline_layouts = false;
    pthread_mutex_unlock(&layout_audit_lock);
    assert(checked >= 16);
    assert(failures == 0);
}

static void test_phase_b_inplace_and_volatile_recovery(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 32, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *fb = malloc(64u * 32u * 4u);
    assert(g != NULL && t != NULL && rec != NULL && fb != NULL);

    /* 1. In-place same-size update: zero VkImage handle churn; resize falls back cleanly. */
    uint8_t red[32 * 32 * 4];
    uint8_t green[32 * 32 * 4];
    uint8_t blue[32 * 32 * 4];
    uint8_t patch[16 * 16 * 4];
    fill_solid_rgba(red, 32 * 32, 220u, 20u, 20u, 255u);
    fill_solid_rgba(green, 32 * 32, 20u, 220u, 30u, 255u);
    fill_solid_rgba(blue, 32 * 32, 30u, 40u, 230u, 255u);
    fill_solid_rgba(patch, 16 * 16, 240u, 210u, 10u, 255u);

    rgba_image_creates = 0;
    rgba_image_destroys = 0;
    track_rgba_image_ops = true;
    assert(umber_image_ex(g, 1u, 32, 32, red, UMBER_IMAGE_OPAQUE) == 1);
    assert(rgba_image_creates == 1 && rgba_image_destroys == 0);

    umber_command c1 = {.kind = UMBER_IMAGE, .x = 0, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 1u};
    umber_frame fr1 = {.commands = &c1, .count = 1u, .clear = 0xff000000u};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr1, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 8) * 4 + 0] == 220u);

    /* Same-size updates (regular, subrect, volatile) reuse the resident VkImage with zero churn. */
    assert(umber_image_ex(g, 1u, 32, 32, green, UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_image_subrect(g, 1u, 16, 0, 16, 16, patch, UMBER_IMAGE_OPAQUE) == 1);
    assert(rgba_image_creates == 1 && rgba_image_destroys == 0);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr1, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 8) * 4 + 1] == 220u);
    assert(fb[(8 * 64 + 24) * 4 + 0] == 240u && fb[(8 * 64 + 24) * 4 + 1] == 210u);

    assert(umber_image_ex(g, 1u, 32, 32, blue, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    assert(rgba_image_creates == 1 && rgba_image_destroys == 0);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr1, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 8) * 4 + 2] == 230u);

    /* Dimension change cleanly allocates a new VkImage and retires the old one. */
    uint8_t wide[64 * 32 * 4];
    fill_solid_rgba(wide, 64 * 32, 180u, 100u, 220u, 255u);
    assert(umber_image_ex(g, 1u, 64, 32, wide, UMBER_IMAGE_OPAQUE) == 1);
    assert(rgba_image_creates == 2);
    track_rgba_image_ops = false;

    /* 2. VRAM reclaim drops volatile slot 2 cleanly while non-volatile slot 1 restores with its subrect. */
    assert(umber_image_ex(g, 1u, 32, 32, green, UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_image_subrect(g, 1u, 16, 0, 16, 16, patch, UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_image_ex(g, 2u, 32, 32, red, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    umber_command both[2] = {
        {.kind = UMBER_IMAGE, .x = 0, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 1u},
        {.kind = UMBER_IMAGE, .x = 32, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 2u},
    };
    umber_frame fr_both = {.commands = both, .count = 2u, .clear = 0xff000000u};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_both, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 40) * 4 + 0] == 220u);

    uint8_t *oversize = calloc(1024u * 512u, 4u);
    assert(oversize != NULL);
    deny_allocations = true;
    assert(umber_image(g, 10u, 1024, 512, oversize) == 0);
    deny_allocations = false;
    free(oversize);

    assert(umber_has_image(g, 1u) == 1 && umber_image_was_lost(g, 1u) == 0);
    assert(umber_has_image(g, 2u) == 0 && umber_image_was_lost(g, 2u) == 1);
    assert(umber_image_subrect(g, 2u, 0, 0, 8, 8, patch, 0u) == 0);

    /* Drawing with lost slot 2 omits it cleanly and restores non-volatile slot 1 including its subrect. */
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_both, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 8) * 4 + 1] == 220u);
    assert(fb[(8 * 64 + 24) * 4 + 0] == 240u && fb[(8 * 64 + 24) * 4 + 1] == 210u);
    assert(fb[(8 * 64 + 40) * 4 + 0] == 0u && fb[(8 * 64 + 40) * 4 + 1] == 0u && fb[(8 * 64 + 40) * 4 + 2] == 0u);

    /* Re-uploading volatile slot 2 clears lost state and renders new pixels. */
    assert(umber_image_ex(g, 2u, 32, 32, blue, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_has_image(g, 2u) == 1 && umber_image_was_lost(g, 2u) == 0);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_both, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(fb[(8 * 64 + 40) * 4 + 2] == 230u);

    /* 3. Device reset (VK_ERROR_DEVICE_LOST) loses volatile slot 2 while restoring slot 1. */
    assert(umber_draw(g, t, &fr_both, NULL));
    lose_fence = true;
    (void)umber_target_ready(t);
    assert(!lose_fence);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_both, rec) && umber_finish(g, rec) && umber_target_read(t, fb, 64u * 32u * 4u));
    assert(rec->recovered_devices >= 1u);
    assert(umber_has_image(g, 1u) == 1 && umber_image_was_lost(g, 1u) == 0);
    assert(umber_has_image(g, 2u) == 0 && umber_image_was_lost(g, 2u) == 1);
    assert(fb[(8 * 64 + 8) * 4 + 1] == 220u);
    assert(fb[(8 * 64 + 24) * 4 + 0] == 240u && fb[(8 * 64 + 24) * 4 + 1] == 210u);
    assert(fb[(8 * 64 + 40) * 4 + 0] == 0u && fb[(8 * 64 + 40) * 4 + 2] == 0u);

    /* 4. Kept-frame replay must lose capture (not draw atlas texels) after volatile device loss or reclaim. */
    umber_target *t2 = umber_offscreen_target(b, 8, 8, why, sizeof why);
    assert(t2 != NULL);
    for (int mode = 0; mode < 2; mode++) {
        assert(umber_image_ex(g, 2u, 32, 32, blue, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr_both, NULL));
        if (mode == 1) {
            uint8_t *big = calloc(1024u * 512u, 4u);
            assert(big != NULL);
            deny_allocations = true;
            assert(umber_image(g, 10u, 1024, 512, big) == 0);
            deny_allocations = false;
            free(big);
            assert(umber_image_was_lost(g, 2u) == 1);
            assert(umber_draw(g, t2, &fr1, NULL) && umber_draw(g, t2, &fr1, NULL));
            lose_fence = true;
            (void)umber_target_ready(t2);
            assert(!lose_fence);
        } else {
            lose_fence = true;
        }
        int cw = 0, ch = 0;
        assert(umber_target_captured(t, &cw, &ch) == 1);
        assert(umber_target_read(t, fb, 64u * 32u * 4u) == 0);
        assert(!lose_fence && umber_target_captured(t, &cw, &ch) == 0);
        assert(umber_image_was_lost(g, 2u) == 1 && umber_has_image(g, 2u) == 0);
    }
    umber_target_close(t2);

    /* umber_image_drop clears lost state on volatile slot 2. */
    umber_image_drop(g, 2u);
    assert(umber_image_was_lost(g, 2u) == 0 && umber_has_image(g, 2u) == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(fb);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    puts("phase_b_inplace_and_volatile_recovery: OK");
}

#ifdef UMBER_TEST_WRAP_MALLOC
static int oom_take_frees;
static void oom_take_free_cb(void *ctx, uint8_t *rgba) {
    (void)ctx;
    oom_take_frees++;
    free(rgba);
}

static void test_volatile_and_take_zero_kept_alloc(void) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);

    enum { SIDE = 256, BYTES = SIDE * SIDE * 4 };
    uint8_t *src = malloc(BYTES);
    uint8_t *owned = malloc(BYTES);
    assert(src != NULL && owned != NULL);
    fill_solid_rgba(src, SIDE * SIDE, 10u, 20u, 30u, 255u);
    fill_solid_rgba(owned, SIDE * SIDE, 40u, 50u, 60u, 255u);

    /* Volatile upload must perform zero host kept-mirror mallocs of image size. */
    atomic_store(&large_malloc_hits, 0u);
    atomic_store(&track_large_malloc_min, (size_t)BYTES);
    assert(umber_image_ex(g, 1u, SIDE, SIDE, src, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    assert(atomic_load(&large_malloc_hits) == 0u);

    /* Non-volatile umber_image_take must adopt owned buffer directly with zero kept-mirror mallocs. */
    oom_take_frees = 0;
    assert(umber_image_take(g, 2u, SIDE, SIDE, owned, oom_take_free_cb, NULL, UMBER_IMAGE_OPAQUE) == 1);
    assert(atomic_load(&large_malloc_hits) == 0u);
    assert(oom_take_frees == 0);
    atomic_store(&track_large_malloc_min, 0u);

    umber_image_drop(g, 2u);
    assert(oom_take_frees == 1);
    free(src);
    umber_close(g);
    umber_backend_close(b);
    puts("volatile_and_take_zero_kept_alloc: OK");
}
#endif

static void test_pipeline_layout_covers_module_descriptor_sets(const char *font_path) {
    run_pipeline_layout_audit_case(font_path, 0u);
    run_pipeline_layout_audit_case(font_path, UMBER_VULKAN_COMPAT_VK11);
    puts("pipeline_layout_covers_module_descriptor_sets (bindless + vk11): OK");
}

static void test_lens_pair_capacity_reuse_zero_allocs(void) {
    run_lens_reuse_alloc_case(0u);
    run_lens_reuse_alloc_case(UMBER_VULKAN_COMPAT_VK11);
    run_lens_capacity_oom_fallback_case(0u);
    run_lens_capacity_oom_fallback_case(UMBER_VULKAN_COMPAT_VK11);
    run_lens_warmed_transition_and_hysteresis_cap_case(0u);
    run_lens_warmed_transition_and_hysteresis_cap_case(UMBER_VULKAN_COMPAT_VK11);
    run_lens_mixed_slot_oom_pixel_parity_case(0u);
    run_lens_mixed_slot_oom_pixel_parity_case(UMBER_VULKAN_COMPAT_VK11);
    puts("lens_pair_capacity_reuse_zero_allocs (vk13 + note10): OK");
}

int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "usage: %s (FONT.ttf | --validation-registration) [LAVAPIPE_LIBRARY]\n", argv[0]);
        return 2;
    }
    if (argc == 3) {
        /* Keep driver globals reachable across loader dlclose calls. */
        void *icd = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd != NULL && dlclose(icd) == 0);
    }
    if (strcmp(argv[1], "--validation-registration") == 0) {
        test_validation_registration();
        return 0;
    }
#ifdef UMBER_TEST_WRAP_MALLOC
    if (strcmp(argv[1], "--cache-oom") == 0) {
        test_pipeline_cache_oom();
        test_queue_family_calloc_oom();
        test_volatile_and_take_zero_kept_alloc();
        printf("test_interpose cache OOM OK\n");
        return 0;
    }
#endif
    test_device_ranking();
    test_cpu_glass(false, false);
    test_cpu_glass(true, false);
    test_cpu_glass(false, true);
    test_prepare_after_loss();
    test_live_replan(argv[1], false);
    test_live_replan(argv[1], true);
    test_overlay_atlas_refill(argv[1]);
    test_pending_capture_after_loss();
    test_instance_extensions();
    for (enum atlas_change change = ATLAS_UNCHANGED; change <= ATLAS_CLOSED; change++) {
        test_capture_after_loss(argv[1], change);
    }
    test_per_call_error_clearing(argv[1]);
    test_lazy_pipelines(false);
    test_lazy_pipelines(true);
    test_image_suballocation();
    test_reclaimed_image_cell();
    test_buffer_memory_selection(1);
    test_buffer_memory_selection(2);
    test_skip_redundant_frame_overhead();
    test_timestamp_wraparound();
    test_paged_descriptor_pool_reuse();
    test_capture_pipeline_mode_recovery(true);
    test_capture_pipeline_mode_recovery(false);
    test_pipeline_cache_dirty_tracking();
    test_recovery_target_extent_cpu_retry();
    test_buffer_growth_overflow_guard();
    test_buffer_max_size_limit();
    test_cpu_recovery_no_gpu_fallback_accounting();
    test_dynamic_device_enumeration();
    test_recovery_extent_replan_pipelines();
    test_recovery_overlay_replan_pipelines();
    test_recovery_replan_realloc_stale_plan();
    test_recovery_replan_fail_target_alloc_fallback();
    test_recovery_sampled_image_selection();
    test_recovery_replan_sampled_image_changes();
    test_material_recovery_and_replay();
    test_material_storage_range_limit();
    test_material_storage_range_recovery();
    test_material_glow_prepare_and_replay();
    test_turned_glass_replay();
    test_screen_space_backdrop_replay();
    test_elevated_opaque_replay();
    test_clear_take_without_blur_pipeline();
    test_lens_pair_capacity_reuse_zero_allocs();
    test_pipeline_layout_covers_module_descriptor_sets(argv[1]);
    test_phase_b_inplace_and_volatile_recovery();
    printf("test_interpose OK\n");
    return 0;
}
