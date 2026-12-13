/* Application-side capability interposer. Rendering and presentation execute on Lavapipe. */
#include "interpose.h"
#include <assert.h>
#include <stdbool.h>
#include <string.h>

enum test_vk_profile test_profile;
uint32_t test_driver_version;
uint32_t test_max_viewport[2];
uint32_t test_max_framebuffer[2];
const test_fake_device *test_fake_devices;
uint32_t test_fake_device_count;
VkPhysicalDeviceType test_real_device_type;
VkPhysicalDevice test_real_physical_device;
VkPhysicalDevice test_strip_blit_dst_device;
void (*test_on_create_device)(VkPhysicalDevice d);
uint32_t test_extra_graphics_families;
uint32_t test_last_device_queue_family;
bool test_hide_dual_src_blend;
int test_sim_present_wait;
bool test_device_enabled_wait2;
bool test_device_enabled_wait1;
PFN_vkWaitForPresentKHR test_sim_wait_for_present;
PFN_vkWaitForPresent2KHR test_sim_wait_for_present2;

static const test_fake_device *find_fake_device(VkPhysicalDevice d) {
    for (uint32_t i = 0; i < test_fake_device_count; i++) {
        if (test_fake_devices[i].handle == d) {
            return &test_fake_devices[i];
        }
    }
    return NULL;
}

static uint32_t profile_api(void) {
    switch (test_profile) {
    case OLD_LOADER:
        return VK_API_VERSION_1_0;
    case MIXED_12:
        return VK_API_VERSION_1_2;
    case NO_PUSH_13:
        return VK_API_VERSION_1_3;
    default:
        return VK_API_VERSION_1_1;
    }
}

VkResult vkEnumerateInstanceVersion(uint32_t *version) {
    if (test_profile == NATIVE) {
        return REAL(vkEnumerateInstanceVersion)(version);
    }
    *version = profile_api();
    return VK_SUCCESS;
}

static bool hidden(const char *name) {
    if (test_profile == NATIVE) {
        return false;
    }
    if (test_profile == NO_PUSH_13) {
        return !strcmp(name, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME);
    }
    if (test_profile == MIXED_12) {
        return false;
    }
    if (test_profile == NO_HOST_RESET && !strcmp(name, VK_EXT_HOST_QUERY_RESET_EXTENSION_NAME)) {
        return true;
    }
    if (strstr(name, "maintenance1") && (strstr(name, "surface") || strstr(name, "swapchain"))) {
        return true;
    }
    if (test_profile == NO_TIMELINE && !strcmp(name, VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME)) {
        return true;
    }
    return test_profile != EXTENSIONS_11 && (!strcmp(name, VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME) ||
                                             !strcmp(name, VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME) ||
                                             !strcmp(name, VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME) ||
                                             !strcmp(name, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME));
}

static bool note_device_extension(const char *name) {
    const char *listed[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME,
                            VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME,
                            VK_EXT_HOST_QUERY_RESET_EXTENSION_NAME,
                            VK_KHR_SHADER_DRAW_PARAMETERS_EXTENSION_NAME,
                            VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME,
                            VK_KHR_IMAGELESS_FRAMEBUFFER_EXTENSION_NAME,
                            VK_KHR_SPIRV_1_4_EXTENSION_NAME};
    for (unsigned i = 0; i < sizeof listed / sizeof *listed; i++) {
        if (!strcmp(name, listed[i])) {
            return true;
        }
    }
    return false;
}

static bool is_sim_present_ext(const char *name) {
    return !strcmp(name, VK_KHR_PRESENT_ID_EXTENSION_NAME) || !strcmp(name, VK_KHR_PRESENT_WAIT_EXTENSION_NAME) ||
           !strcmp(name, VK_KHR_PRESENT_ID_2_EXTENSION_NAME) || !strcmp(name, VK_KHR_PRESENT_WAIT_2_EXTENSION_NAME);
}

static VkResult enumerate(VkPhysicalDevice d, const char *layer, uint32_t *count, VkExtensionProperties *out) {
    VkExtensionProperties all[512];
    uint32_t n = 512;
    VkResult result = d ? REAL(vkEnumerateDeviceExtensionProperties)(d, layer, &n, all)
                        : REAL(vkEnumerateInstanceExtensionProperties)(layer, &n, all);
    if (result != VK_SUCCESS) {
        return result;
    }
    if (d != VK_NULL_HANDLE && test_sim_present_wait > 0) {
        const char *sim[4] = {
            VK_KHR_PRESENT_ID_EXTENSION_NAME,
            VK_KHR_PRESENT_WAIT_EXTENSION_NAME,
            VK_KHR_PRESENT_ID_2_EXTENSION_NAME,
            VK_KHR_PRESENT_WAIT_2_EXTENSION_NAME,
        };
        uint32_t sim_first = test_sim_present_wait == 3 ? 2u : 0u;
        uint32_t sim_end = test_sim_present_wait >= 2 ? 4u : 2u;
        for (uint32_t s = sim_first; s < sim_end; s++) {
            bool found = false;
            for (uint32_t i = 0; i < n; i++) {
                if (!strcmp(all[i].extensionName, sim[s])) {
                    found = true;
                    break;
                }
            }
            if (!found && n < 512) {
                memset(&all[n], 0, sizeof all[n]);
                strcpy(all[n].extensionName, sim[s]);
                all[n].specVersion = 1;
                n++;
            }
        }
    }
    uint32_t written = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (hidden(all[i].extensionName) ||
            (d && test_profile == NOTE_10 && !note_device_extension(all[i].extensionName))) {
            continue;
        }
        if (out) {
            if (written == *count) {
                return VK_INCOMPLETE;
            }
            out[written] = all[i];
        }
        written++;
    }
    *count = written;
    return VK_SUCCESS;
}

VkResult vkEnumerateInstanceExtensionProperties(const char *layer, uint32_t *count, VkExtensionProperties *out) {
    return enumerate(VK_NULL_HANDLE, layer, count, out);
}

VkResult vkEnumerateDeviceExtensionProperties(VkPhysicalDevice d, const char *layer, uint32_t *count,
                                              VkExtensionProperties *out) {
    const test_fake_device *fake = find_fake_device(d);
    if (fake != NULL) {
        if (fake->backed_by_real) {
            return enumerate(test_real_physical_device, layer, count, out);
        }
        uint32_t total = fake->offers_swapchain ? 1u : 0u;
        if (out == NULL) {
            *count = total;
            return VK_SUCCESS;
        }
        if (total == 0) {
            *count = 0;
            return VK_SUCCESS;
        }
        if (*count == 0) {
            return VK_INCOMPLETE;
        }
        memset(&out[0], 0, sizeof out[0]);
        strcpy(out[0].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        out[0].specVersion = 1;
        *count = 1;
        return VK_SUCCESS;
    }
    return enumerate(d, layer, count, out);
}

void vkGetPhysicalDeviceProperties(VkPhysicalDevice d, VkPhysicalDeviceProperties *props) {
    const test_fake_device *fake = find_fake_device(d);
    if (fake != NULL && !fake->backed_by_real) {
        memset(props, 0, sizeof *props);
        props->apiVersion = fake->api;
        props->deviceType = fake->type;
        props->limits.maxImageDimension2D = 16384;
        props->limits.maxViewportDimensions[0] = fake->max_viewport;
        props->limits.maxViewportDimensions[1] = fake->max_viewport;
        props->limits.maxFramebufferWidth = 16384;
        props->limits.maxFramebufferHeight = 16384;
        strcpy(props->deviceName, "fake-gpu-device");
        return;
    }
    VkPhysicalDevice query = fake != NULL ? test_real_physical_device : d;
    REAL(vkGetPhysicalDeviceProperties)(query, props);
    if (test_profile != NATIVE) {
        props->apiVersion = test_profile == OLD_DEVICE ? VK_API_VERSION_1_0 : profile_api();
        if (props->apiVersion == VK_API_VERSION_1_1) {
            props->apiVersion = VK_MAKE_API_VERSION(0, 1, 1, 177);
        }
        props->deviceType = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        props->limits.maxImageDimension2D = 16384;
        strcpy(props->deviceName, "Mali-G76 test profile");
        if (test_driver_version != 0) {
            props->driverVersion = test_driver_version;
        }
    }
    if (fake != NULL) {
        props->deviceType = fake->type;
        if (test_profile == NATIVE && fake->api != 0) {
            props->apiVersion = fake->api;
        }
        if (fake->max_viewport != 0) {
            props->limits.maxViewportDimensions[0] = fake->max_viewport;
            props->limits.maxViewportDimensions[1] = fake->max_viewport;
        }
        strcpy(props->deviceName, "fake-gpu-device");
        return;
    }
    if (test_real_device_type != 0) {
        props->deviceType = test_real_device_type;
    }
    if (test_max_viewport[0] != 0) {
        props->limits.maxViewportDimensions[0] = test_max_viewport[0];
    }
    if (test_max_viewport[1] != 0) {
        props->limits.maxViewportDimensions[1] = test_max_viewport[1];
    }
    if (test_max_framebuffer[0] != 0) {
        props->limits.maxFramebufferWidth = test_max_framebuffer[0];
    }
    if (test_max_framebuffer[1] != 0) {
        props->limits.maxFramebufferHeight = test_max_framebuffer[1];
    }
}

void vkGetPhysicalDeviceProperties2(VkPhysicalDevice d, VkPhysicalDeviceProperties2 *props) {
    const test_fake_device *fake = find_fake_device(d);
    VkPhysicalDevice query = fake != NULL && fake->backed_by_real ? test_real_physical_device : d;
    REAL(vkGetPhysicalDeviceProperties2)(query, props);
}

void vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice d, VkPhysicalDeviceMemoryProperties *props) {
    const test_fake_device *fake = find_fake_device(d);
    VkPhysicalDevice query = fake != NULL && fake->backed_by_real ? test_real_physical_device : d;
    REAL(vkGetPhysicalDeviceMemoryProperties)(query, props);
}

void vkGetPhysicalDeviceFormatProperties(VkPhysicalDevice d, VkFormat format, VkFormatProperties *props) {
    const test_fake_device *fake = find_fake_device(d);
    VkPhysicalDevice query = fake != NULL ? test_real_physical_device : d;
    REAL(vkGetPhysicalDeviceFormatProperties)(query, format, props);
    if ((fake != NULL && fake->lacks_blit_dst) ||
        (test_strip_blit_dst_device != VK_NULL_HANDLE && d == test_strip_blit_dst_device)) {
        props->optimalTilingFeatures &= ~(VkFormatFeatureFlags)VK_FORMAT_FEATURE_BLIT_DST_BIT;
    }
}

void vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice d, uint32_t *count, VkQueueFamilyProperties *out) {
    const test_fake_device *fake = find_fake_device(d);
    if (fake != NULL && !fake->backed_by_real) {
        if (out == NULL) {
            *count = 1;
            return;
        }
        if (*count > 0) {
            out[0] = (VkQueueFamilyProperties){
                .queueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT,
                .queueCount = 1,
                .timestampValidBits = 64,
            };
            *count = 1;
        }
        return;
    }
    VkPhysicalDevice query = fake != NULL ? test_real_physical_device : d;
    uint32_t cap = out != NULL ? *count : 0;
    REAL(vkGetPhysicalDeviceQueueFamilyProperties)(query, count, out);
    if (test_profile != NATIVE && out && *count) {
        assert(*count == 1 && out->queueCount >= 1 && out->timestampValidBits == 64);
        out->queueCount = 2;
        out->queueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
    }
    if (test_extra_graphics_families > 0) {
        uint32_t base = *count;
        uint32_t total = base + test_extra_graphics_families;
        if (out != NULL) {
            uint32_t written = total < cap ? total : cap;
            for (uint32_t i = base; i < written; i++) {
                out[i] = out[0];
            }
            *count = written;
        } else {
            *count = total;
        }
    }
}

void vkGetPhysicalDeviceFeatures2(VkPhysicalDevice d, VkPhysicalDeviceFeatures2 *features) {
    const test_fake_device *fake = find_fake_device(d);
    VkPhysicalDevice query = fake != NULL && fake->backed_by_real ? test_real_physical_device : d;
    REAL(vkGetPhysicalDeviceFeatures2)(query, features);
    if (test_hide_dual_src_blend) {
        features->features.dualSrcBlend = VK_FALSE;
    }
    if (test_sim_present_wait > 0) {
        for (VkBaseOutStructure *p = features->pNext; p; p = p->pNext) {
            if (test_sim_present_wait != 3 && p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR) {
                ((VkPhysicalDevicePresentIdFeaturesKHR *)p)->presentId = VK_TRUE;
            } else if (test_sim_present_wait != 3 &&
                       p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR) {
                ((VkPhysicalDevicePresentWaitFeaturesKHR *)p)->presentWait = VK_TRUE;
            } else if (test_sim_present_wait >= 2 &&
                       p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_2_FEATURES_KHR) {
                ((VkPhysicalDevicePresentId2FeaturesKHR *)p)->presentId2 = VK_TRUE;
            } else if (test_sim_present_wait >= 2 &&
                       p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_2_FEATURES_KHR) {
                ((VkPhysicalDevicePresentWait2FeaturesKHR *)p)->presentWait2 = VK_TRUE;
            }
        }
    }
    if (test_profile == NATIVE || test_profile == EXTENSIONS_11 || test_profile == NO_PUSH_13) {
        return;
    }
    for (VkBaseOutStructure *p = features->pNext; p; p = p->pNext) {
        assert(p->sType != VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES &&
               p->sType != VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES &&
               p->sType != VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES);
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES) {
            ((VkPhysicalDeviceDynamicRenderingFeatures *)p)->dynamicRendering = false;
        }
        if (test_profile == MIXED_12) {
            if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES) {
                ((VkPhysicalDeviceDescriptorIndexingFeatures *)p)->descriptorBindingUpdateUnusedWhilePending = false;
            }
            continue;
        }
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES) {
            ((VkPhysicalDeviceSynchronization2Features *)p)->synchronization2 = false;
        }
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES) {
            *(VkPhysicalDeviceDescriptorIndexingFeatures *)p =
                (VkPhysicalDeviceDescriptorIndexingFeatures){.sType = p->sType, .pNext = p->pNext};
        }
        if (p->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_KHR) {
            ((VkPhysicalDeviceSwapchainMaintenance1FeaturesKHR *)p)->swapchainMaintenance1 = false;
        }
    }
}

VkResult vkCreateInstance(const VkInstanceCreateInfo *info, const VkAllocationCallbacks *allocator,
                          VkInstance *instance) {
    if (test_profile != NATIVE) {
        assert(info->pApplicationInfo->apiVersion == profile_api());
        for (uint32_t i = 0; i < info->enabledExtensionCount; i++) {
            assert(!hidden(info->ppEnabledExtensionNames[i]));
        }
    }
    return REAL(vkCreateInstance)(info, allocator, instance);
}

VkResult vkCreateDevice(VkPhysicalDevice d, const VkDeviceCreateInfo *info, const VkAllocationCallbacks *allocator,
                        VkDevice *device) {
    const test_fake_device *fake = find_fake_device(d);
    VkPhysicalDevice real_d = fake != NULL && fake->backed_by_real ? test_real_physical_device : d;
    if (info->queueCreateInfoCount > 0) {
        test_last_device_queue_family = info->pQueueCreateInfos[0].queueFamilyIndex;
    }
    if (test_on_create_device != NULL) {
        test_on_create_device(d);
    }
    if (test_profile == NATIVE) {
        if (test_extra_graphics_families == 0 && test_sim_present_wait == 0) {
            return REAL(vkCreateDevice)(real_d, info, allocator, device);
        }
        VkDeviceCreateInfo adjusted = *info;
        VkDeviceQueueCreateInfo queue = info->pQueueCreateInfos[0];
        if (test_extra_graphics_families > 0 && queue.queueFamilyIndex > 0) {
            queue.queueFamilyIndex = 0;
            adjusted.pQueueCreateInfos = &queue;
        }
        const char *filtered_exts[64];
        if (test_sim_present_wait > 0) {
            bool id1 = false, w1 = false, id2 = false, w2 = false;
            uint32_t out_n = 0;
            for (uint32_t i = 0; i < info->enabledExtensionCount; i++) {
                const char *name = info->ppEnabledExtensionNames[i];
                id1 |= !strcmp(name, VK_KHR_PRESENT_ID_EXTENSION_NAME);
                w1 |= !strcmp(name, VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
                id2 |= !strcmp(name, VK_KHR_PRESENT_ID_2_EXTENSION_NAME);
                w2 |= !strcmp(name, VK_KHR_PRESENT_WAIT_2_EXTENSION_NAME);
                if (!is_sim_present_ext(name) && out_n < 64) {
                    filtered_exts[out_n++] = name;
                }
            }
            adjusted.enabledExtensionCount = out_n;
            adjusted.ppEnabledExtensionNames = filtered_exts;
            bool feat_id1 = false, feat_w1 = false, feat_id2 = false, feat_w2 = false;
            VkBaseOutStructure *saved[32];
            VkBaseOutStructure *saved_next[32];
            uint32_t saved_n = 0;
            const void *head = info->pNext;
            VkBaseOutStructure *prev = NULL;
            VkBaseOutStructure *cur = (VkBaseOutStructure *)info->pNext;
            while (cur != NULL) {
                bool drop = false;
                if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR) {
                    feat_id1 = ((const VkPhysicalDevicePresentIdFeaturesKHR *)cur)->presentId == VK_TRUE;
                    drop = true;
                } else if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR) {
                    feat_w1 = ((const VkPhysicalDevicePresentWaitFeaturesKHR *)cur)->presentWait == VK_TRUE;
                    drop = true;
                } else if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_2_FEATURES_KHR) {
                    feat_id2 = ((const VkPhysicalDevicePresentId2FeaturesKHR *)cur)->presentId2 == VK_TRUE;
                    drop = true;
                } else if (cur->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_2_FEATURES_KHR) {
                    feat_w2 = ((const VkPhysicalDevicePresentWait2FeaturesKHR *)cur)->presentWait2 == VK_TRUE;
                    drop = true;
                }
                if (drop) {
                    if (prev != NULL) {
                        if (saved_n < 32) {
                            saved[saved_n] = prev;
                            saved_next[saved_n] = prev->pNext;
                            saved_n++;
                        }
                        prev->pNext = cur->pNext;
                    } else {
                        head = cur->pNext;
                    }
                } else {
                    prev = cur;
                }
                cur = cur->pNext;
            }
            assert(feat_id1 == id1 && feat_w1 == w1 && feat_id2 == id2 && feat_w2 == w2);
            test_device_enabled_wait1 = id1 && w1 && feat_id1 && feat_w1;
            test_device_enabled_wait2 = id2 && w2 && feat_id2 && feat_w2;
            adjusted.pNext = head;
            VkResult res = REAL(vkCreateDevice)(real_d, &adjusted, allocator, device);
            while (saved_n > 0) {
                saved_n--;
                saved[saved_n]->pNext = saved_next[saved_n];
            }
            return res;
        }
        return REAL(vkCreateDevice)(real_d, &adjusted, allocator, device);
    }
    bool timeline = false, reset = false;
    for (uint32_t i = 0; i < info->enabledExtensionCount; i++) {
        const char *name = info->ppEnabledExtensionNames[i];
        assert(!hidden(name));
        timeline |= !strcmp(name, VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME);
        reset |= !strcmp(name, VK_EXT_HOST_QUERY_RESET_EXTENSION_NAME);
    }
    assert(timeline == (profile_api() < VK_API_VERSION_1_2));
    assert(reset == (profile_api() < VK_API_VERSION_1_2 && test_profile != NO_HOST_RESET));
    if (test_profile == NOTE_10) {
        bool draw_feature = false, timeline_feature = false, reset_feature = false;
        for (const VkBaseInStructure *p = info->pNext; p; p = p->pNext) {
            switch (p->sType) {
            case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DRAW_PARAMETERS_FEATURES:
                draw_feature = ((const VkPhysicalDeviceShaderDrawParametersFeatures *)p)->shaderDrawParameters;
                break;
            case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES:
                timeline_feature = ((const VkPhysicalDeviceTimelineSemaphoreFeaturesKHR *)p)->timelineSemaphore;
                break;
            case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_QUERY_RESET_FEATURES:
                reset_feature = ((const VkPhysicalDeviceHostQueryResetFeaturesEXT *)p)->hostQueryReset;
                break;
            default:
                abort();
            }
        }
        assert(draw_feature && timeline_feature && reset_feature);
    }
    /* Lavapipe exposes one physical queue. Both logical lanes execute on it. */
    VkDeviceCreateInfo adjusted = *info;
    VkDeviceQueueCreateInfo queue = info->pQueueCreateInfos[0];
    assert(info->queueCreateInfoCount == 1 && queue.queueCount == 2);
    if (test_extra_graphics_families > 0 && queue.queueFamilyIndex > 0) {
        queue.queueFamilyIndex = 0;
    }
    queue.queueCount = 1;
    adjusted.pQueueCreateInfos = &queue;
    return REAL(vkCreateDevice)(real_d, &adjusted, allocator, device);
}

void vkGetDeviceQueue(VkDevice device, uint32_t family, uint32_t index, VkQueue *queue) {
    uint32_t real_family = test_extra_graphics_families > 0 ? 0 : family;
    REAL(vkGetDeviceQueue)(device, real_family, test_profile == NATIVE ? index : 0, queue);
}

static bool missing_command(const char *name) {
    if (test_profile == NATIVE) {
        return false;
    }
    const char *promoted12[] = {"vkWaitSemaphores", "vkGetSemaphoreCounterValue", "vkResetQueryPool"};
    const char *promoted13[] = {"vkQueueSubmit2", "vkCmdPipelineBarrier2", "vkCmdWriteTimestamp2",
                                "vkCmdBeginRendering", "vkCmdEndRendering"};
    if (profile_api() < VK_API_VERSION_1_2) {
        for (unsigned i = 0; i < sizeof promoted12 / sizeof *promoted12; i++) {
            if (!strcmp(name, promoted12[i])) {
                return true;
            }
        }
    }
    if (profile_api() < VK_API_VERSION_1_3) {
        for (unsigned i = 0; i < sizeof promoted13 / sizeof *promoted13; i++) {
            if (!strcmp(name, promoted13[i])) {
                return true;
            }
            bool alias = test_profile == EXTENSIONS_11 || test_profile == MIXED_12;
            if (!alias && !strncmp(name, promoted13[i], strlen(promoted13[i]))) {
                return true;
            }
        }
    }
    return (!strcmp(name, "vkCmdPushDescriptorSetKHR") && hidden(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME)) ||
           (!strcmp(name, "vkResetQueryPoolEXT") && hidden(VK_EXT_HOST_QUERY_RESET_EXTENSION_NAME));
}

PFN_vkVoidFunction vkGetDeviceProcAddr(VkDevice device, const char *name) {
    if (test_sim_present_wait >= 2 && test_sim_wait_for_present2 != NULL && !strcmp(name, "vkWaitForPresent2KHR")) {
        return (PFN_vkVoidFunction)test_sim_wait_for_present2;
    }
    if (test_sim_present_wait >= 1 && test_sim_wait_for_present != NULL && !strcmp(name, "vkWaitForPresentKHR")) {
        return (PFN_vkVoidFunction)test_sim_wait_for_present;
    }
    return missing_command(name) ? NULL : REAL(vkGetDeviceProcAddr)(device, name);
}

PFN_vkVoidFunction VKAPI_CALL test_vk_proc(VkInstance instance, const char *name) {
    static void *loader;
    if (!loader) {
        loader = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_GLOBAL);
    }
    assert(loader);
    if (missing_command(name)) {
        return NULL;
    }
    void *own = dlsym(RTLD_DEFAULT, name);
    if (own && own != dlsym(loader, name)) {
        return (PFN_vkVoidFunction)own;
    }
    return REAL(vkGetInstanceProcAddr)(instance, name);
}
