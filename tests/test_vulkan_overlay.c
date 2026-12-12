/* Exercises Vulkan Wayland presentation against a private shared-memory compositor. */
#define _GNU_SOURCE
#define VK_USE_PLATFORM_WAYLAND_KHR
#include "interpose.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <threads.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-server.h>

enum { WIDTH = 80, HEIGHT = 42, CHURN = 64, REOPENS = 8 };

static bool zero_extent;
static bool zero_max_extent;
static int zero_max_axis;
static bool lose_surface_on_caps;
static bool fail_surface_caps;
static VkPhysicalDevice overlay_real_device;
static char overlay_fake_handles[4];
static VkSurfaceKHR reject_family0_surface;
static uint32_t reject_families_below;
static uint32_t last_cmd_pool_queue_family;
static VkPhysicalDevice grow_on_open_device;
static VkExtent2D grow_to_extent;
static unsigned grow_device_opens;
static VkPhysicalDevice strip_blit_on_open_device;
static unsigned blit_strip_device_opens;
static VkSurfaceKHR zero_no_transfer_dst_surface;
static bool strip_transfer_src;
static bool force_bgra_only;
static VkExtent2D forced_extent;
static bool present_out_of_date;
static bool lose_device_on_fence_status;
static bool lose_device_on_query_results;
static bool force_query_not_ready;
static int fail_frame_submits;
static bool fail_all_submits;
static bool fail_wait_idle;
static bool force_fence_not_ready;
static bool fail_wait_fences;
static bool timeout_wait_fences_once;
static bool timeout_held_fences;
static uint64_t last_wait_fences_timeout;
static unsigned wait_fences_calls;
static VkFence last_frame_submit_fence;
static VkResult force_acquire_result;
static uint64_t last_acquire_timeout;
static VkFence held_fences[16];
static unsigned held_fence_count;
static VkFence last_present_fence;
static bool fail_create_pipelines;
static bool fail_reset_fences;
static bool fail_create_fences;
static bool verify_submit_fences_unsignaled;
static unsigned destroy_sem_while_wait_failed;
static unsigned destroyed_sems_count;
static unsigned acquire_calls;
static unsigned device_wait_idle_calls;
static unsigned copy_to_buffer_calls;
static bool sim_surface_present_id2 = true;
static bool sim_surface_present_wait2 = true;
static VkSwapchainCreateFlagsKHR last_swapchain_create_flags;
static uint64_t last_present_id2;
static uint64_t last_present_id1;
static unsigned present_id2_calls;
static unsigned present_id1_calls;
static unsigned wait_present2_calls;
static unsigned wait_present1_calls;
static VkSwapchainKHR last_wait_swapchain;
static uint64_t last_wait_present_id;
static uint64_t last_wait_timeout;
static VkResult sim_wait_present_result = VK_SUCCESS;
static VkFence last_acquire_fence;
static VkSemaphore last_acquire_sem;
static VkFence last_cleanup_fence;
static VkSemaphore last_cleanup_sem;
static VkSwapchainKHR last_created_swapchain;
static VkSwapchainKHR tracked_swapchain;
static bool track_unconfirmed_destroys;
static unsigned destroyed_unconfirmed;
#ifdef UMBER_TEST_WRAP_REALLOC
static unsigned present_calls;
static unsigned destroyed_images_buffers;
static bool fail_all_realloc;
static unsigned realloc_failures;
void *__real_realloc(void *ptr, size_t size);
void *__wrap_realloc(void *ptr, size_t size);
void *__wrap_realloc(void *ptr, size_t size) {
    if (fail_all_realloc) {
        realloc_failures++;
        return NULL;
    }
    return __real_realloc(ptr, size);
}
#endif

static bool is_held_fence(VkFence fence) {
    for (unsigned i = 0; i < held_fence_count; i++) {
        if (held_fences[i] == fence) {
            return true;
        }
    }
    return false;
}
static struct {
    VkSwapchainKHR swapchain;
    VkSurfaceKHR surface;
    VkDevice owner;
} live_swapchains[32];
static unsigned live_swapchain_count;
static unsigned surface_destroyed_with_live_swapchain;
static unsigned surfaces_destroyed_count;
static bool overlay_fake_list_only;
static VkPhysicalDevice opening_physical;
static VkPhysicalDevice cand_a_physical;
static VkPhysicalDevice cand_b_physical;
static VkSurfaceKHR empty_on_first_query;
static VkDevice cand_a_device;
static VkDevice cand_b_device;
static unsigned cand_a_opens;
static unsigned cand_b_opens;
static unsigned cand_a_create_fails;
static unsigned cand_b_create_fails;
static unsigned cand_a_images_fails;
static unsigned cand_a_swap_sem_fails;
static unsigned cand_a_swap_view_fails;
static unsigned cand_a_swap_fb_fails;
static VkResult inject_swap_create_a;
static VkResult inject_swap_create_b;
static VkSurfaceKHR inject_swap_create_only_surface;
static bool inject_swap_create_a_once;
static VkResult inject_swap_images_a;
static unsigned inject_swap_sem_fail_at_a;
static unsigned inject_swap_view_fail_at_a;
static unsigned inject_swap_fb_fail_at_a;
static bool track_cand_a;
static unsigned cand_a_swapchains_created;
static unsigned cand_a_swapchains_destroyed;
static unsigned cand_a_swap_sems_created;
static unsigned cand_a_swap_sems_destroyed;
static unsigned cand_a_swap_views_created;
static unsigned cand_a_swap_views_destroyed;
static unsigned cand_a_swap_fbs_created;
static unsigned cand_a_swap_fbs_destroyed;
static unsigned cand_a_images_created;
static unsigned cand_a_images_destroyed;
static unsigned cand_a_devices_destroyed;
static unsigned cand_a_order_violations;
static VkSemaphore cand_a_swap_sems[16];
static VkImageView cand_a_swap_views[16];
static VkFramebuffer cand_a_swap_fbs[16];
static uint32_t cand_a_max_image_dim;
static struct {
    VkFence fence;
    VkDevice device;
} fence_devices[64];
static unsigned fence_device_count;
static uint32_t swapchain_gen;
static uint32_t last_present_gen;
static uint32_t last_present_index = UINT32_MAX;

static VkDevice device_for_fence(VkFence fence) {
    for (unsigned i = 0; i < fence_device_count; i++) {
        if (fence_devices[i].fence == fence) {
            return fence_devices[i].device;
        }
    }
    return VK_NULL_HANDLE;
}

static VkResult VKAPI_CALL sim_wait_for_present2(VkDevice device, VkSwapchainKHR swapchain,
                                                 const VkPresentWait2InfoKHR *info) {
    (void)device;
    assert(info != NULL && info->sType == VK_STRUCTURE_TYPE_PRESENT_WAIT_2_INFO_KHR);
    wait_present2_calls++;
    last_wait_swapchain = swapchain;
    last_wait_present_id = info->presentId;
    last_wait_timeout = info->timeout;
    return sim_wait_present_result;
}

static VkResult VKAPI_CALL sim_wait_for_present1(VkDevice device, VkSwapchainKHR swapchain, uint64_t present_id,
                                                 uint64_t timeout) {
    (void)device;
    wait_present1_calls++;
    last_wait_swapchain = swapchain;
    last_wait_present_id = present_id;
    last_wait_timeout = timeout;
    return sim_wait_present_result;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfaceCapabilities2KHR(VkPhysicalDevice device,
                                                                          const VkPhysicalDeviceSurfaceInfo2KHR *info,
                                                                          VkSurfaceCapabilities2KHR *caps) {
    if (test_sim_present_wait > 0 && caps != NULL) {
        VkSurfaceCapabilities2KHR plain = {.sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR};
        VkResult r = REAL(vkGetPhysicalDeviceSurfaceCapabilities2KHR)(device, info, &plain);
        if (r != VK_SUCCESS) {
            return r;
        }
        caps->surfaceCapabilities = plain.surfaceCapabilities;
        for (VkBaseOutStructure *p = caps->pNext; p != NULL; p = p->pNext) {
            if (p->sType == VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_PRESENT_ID_2_KHR) {
                ((VkSurfaceCapabilitiesPresentId2KHR *)p)->presentId2Supported =
                    sim_surface_present_id2 ? VK_TRUE : VK_FALSE;
            } else if (p->sType == VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_PRESENT_WAIT_2_KHR) {
                ((VkSurfaceCapabilitiesPresentWait2KHR *)p)->presentWait2Supported =
                    sim_surface_present_wait2 ? VK_TRUE : VK_FALSE;
            }
        }
        return VK_SUCCESS;
    }
    return REAL(vkGetPhysicalDeviceSurfaceCapabilities2KHR)(device, info, caps);
}

static void reset_cand_tracking(void) {
    opening_physical = VK_NULL_HANDLE;
    cand_a_physical = VK_NULL_HANDLE;
    cand_b_physical = VK_NULL_HANDLE;
    cand_a_device = VK_NULL_HANDLE;
    cand_b_device = VK_NULL_HANDLE;
    cand_a_opens = 0;
    cand_b_opens = 0;
    cand_a_create_fails = 0;
    cand_b_create_fails = 0;
    cand_a_images_fails = 0;
    cand_a_swap_sem_fails = 0;
    cand_a_swap_view_fails = 0;
    cand_a_swap_fb_fails = 0;
    inject_swap_create_a = VK_SUCCESS;
    inject_swap_create_b = VK_SUCCESS;
    inject_swap_create_only_surface = VK_NULL_HANDLE;
    inject_swap_create_a_once = false;
    inject_swap_images_a = VK_SUCCESS;
    inject_swap_sem_fail_at_a = 0;
    inject_swap_view_fail_at_a = 0;
    inject_swap_fb_fail_at_a = 0;
    track_cand_a = false;
    cand_a_swapchains_created = 0;
    cand_a_swapchains_destroyed = 0;
    cand_a_swap_sems_created = 0;
    cand_a_swap_sems_destroyed = 0;
    cand_a_swap_views_created = 0;
    cand_a_swap_views_destroyed = 0;
    cand_a_swap_fbs_created = 0;
    cand_a_swap_fbs_destroyed = 0;
    cand_a_images_created = 0;
    cand_a_images_destroyed = 0;
    cand_a_devices_destroyed = 0;
    cand_a_order_violations = 0;
    memset(cand_a_swap_sems, 0, sizeof cand_a_swap_sems);
    memset(cand_a_swap_views, 0, sizeof cand_a_swap_views);
    memset(cand_a_swap_fbs, 0, sizeof cand_a_swap_fbs);
    cand_a_max_image_dim = 0;
}

static void bind_opening_device(VkDevice device) {
    if (opening_physical == VK_NULL_HANDLE) {
        return;
    }
    if (opening_physical == cand_a_physical) {
        cand_a_device = device;
    } else if (opening_physical == cand_b_physical) {
        cand_b_device = device;
    }
    opening_physical = VK_NULL_HANDLE;
}

static bool cand_a_live_swap_fbs(void) {
    return cand_a_swap_fbs_created > cand_a_swap_fbs_destroyed;
}

static bool cand_a_live_swap_views(void) {
    return cand_a_swap_views_created > cand_a_swap_views_destroyed;
}

static bool cand_a_live_swapchains(void) {
    return cand_a_swapchains_created > cand_a_swapchains_destroyed;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateSwapchainKHR(VkDevice device, const VkSwapchainCreateInfoKHR *info,
                                                    const VkAllocationCallbacks *allocator, VkSwapchainKHR *out) {
    for (unsigned i = 0; i < live_swapchain_count; i++) {
        if (live_swapchains[i].swapchain == info->oldSwapchain) {
            assert(live_swapchains[i].owner == device);
        }
    }
    bool surf_match =
        inject_swap_create_only_surface == VK_NULL_HANDLE || info->surface == inject_swap_create_only_surface;
    if (surf_match && inject_swap_create_a != VK_SUCCESS && device == cand_a_device) {
        VkResult r = inject_swap_create_a;
        cand_a_create_fails++;
        if (inject_swap_create_a_once) {
            inject_swap_create_a = VK_SUCCESS;
            inject_swap_create_a_once = false;
        }
        *out = VK_NULL_HANDLE;
        return r;
    }
    if (surf_match && inject_swap_create_b != VK_SUCCESS && device == cand_b_device) {
        cand_b_create_fails++;
        *out = VK_NULL_HANDLE;
        return inject_swap_create_b;
    }
    last_swapchain_create_flags = info->flags;
    VkSwapchainCreateInfoKHR local = *info;
    if (test_sim_present_wait > 0) {
        local.flags &= ~(VkSwapchainCreateFlagsKHR)(VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR |
                                                    VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR);
    }
    VkResult result = REAL(vkCreateSwapchainKHR)(device, &local, allocator, out);
    if (result == VK_SUCCESS) {
        swapchain_gen++;
        last_created_swapchain = *out;
        if (live_swapchain_count < sizeof live_swapchains / sizeof *live_swapchains) {
            live_swapchains[live_swapchain_count].swapchain = *out;
            live_swapchains[live_swapchain_count].surface = info->surface;
            live_swapchains[live_swapchain_count].owner = device;
            live_swapchain_count++;
        }
        if (track_cand_a && device == cand_a_device) {
            cand_a_swapchains_created++;
        }
    }
    return result;
}

VKAPI_ATTR void VKAPI_CALL vkDestroySwapchainKHR(VkDevice device, VkSwapchainKHR swapchain,
                                                 const VkAllocationCallbacks *allocator) {
    if (track_unconfirmed_destroys && swapchain == tracked_swapchain) {
        destroyed_unconfirmed++;
    }
    for (unsigned i = 0; i < live_swapchain_count; i++) {
        if (live_swapchains[i].swapchain == swapchain) {
            assert(live_swapchains[i].owner == device);
            live_swapchains[i] = live_swapchains[--live_swapchain_count];
            break;
        }
    }
    if (track_cand_a && device == cand_a_device && swapchain != VK_NULL_HANDLE) {
        if (cand_a_live_swap_fbs() || cand_a_live_swap_views()) {
            cand_a_order_violations++;
        }
        cand_a_swapchains_destroyed++;
    }
    REAL(vkDestroySwapchainKHR)(device, swapchain, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetSwapchainImagesKHR(VkDevice device, VkSwapchainKHR swapchain, uint32_t *count,
                                                       VkImage *images) {
    if (inject_swap_images_a != VK_SUCCESS && device == cand_a_device) {
        cand_a_images_fails++;
        return inject_swap_images_a;
    }
    return REAL(vkGetSwapchainImagesKHR)(device, swapchain, count, images);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateSemaphore(VkDevice device, const VkSemaphoreCreateInfo *info,
                                                 const VkAllocationCallbacks *allocator, VkSemaphore *out) {
    if (track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (inject_swap_sem_fail_at_a != 0 && cand_a_swap_sems_created + 1 == inject_swap_sem_fail_at_a) {
            cand_a_swap_sem_fails++;
            *out = VK_NULL_HANDLE;
            return VK_ERROR_OUT_OF_DEVICE_MEMORY;
        }
    }
    VkResult r = REAL(vkCreateSemaphore)(device, info, allocator, out);
    if (r == VK_SUCCESS && track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (cand_a_swap_sems_created < sizeof cand_a_swap_sems / sizeof *cand_a_swap_sems) {
            cand_a_swap_sems[cand_a_swap_sems_created] = *out;
        }
        cand_a_swap_sems_created++;
    }
    return r;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateImageView(VkDevice device, const VkImageViewCreateInfo *info,
                                                 const VkAllocationCallbacks *allocator, VkImageView *out) {
    if (track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (inject_swap_view_fail_at_a != 0 && cand_a_swap_views_created + 1 == inject_swap_view_fail_at_a) {
            cand_a_swap_view_fails++;
            *out = VK_NULL_HANDLE;
            return VK_ERROR_OUT_OF_DEVICE_MEMORY;
        }
    }
    VkResult r = REAL(vkCreateImageView)(device, info, allocator, out);
    if (r == VK_SUCCESS && track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (cand_a_swap_views_created < sizeof cand_a_swap_views / sizeof *cand_a_swap_views) {
            cand_a_swap_views[cand_a_swap_views_created] = *out;
        }
        cand_a_swap_views_created++;
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyImageView(VkDevice device, VkImageView view,
                                              const VkAllocationCallbacks *allocator) {
    if (track_cand_a && device == cand_a_device && view != VK_NULL_HANDLE) {
        for (unsigned i = 0; i < cand_a_swap_views_created && i < sizeof cand_a_swap_views / sizeof *cand_a_swap_views;
             i++) {
            if (cand_a_swap_views[i] == view) {
                if (cand_a_live_swap_fbs()) {
                    cand_a_order_violations++;
                }
                cand_a_swap_views[i] = VK_NULL_HANDLE;
                cand_a_swap_views_destroyed++;
                break;
            }
        }
    }
    REAL(vkDestroyImageView)(device, view, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateFramebuffer(VkDevice device, const VkFramebufferCreateInfo *info,
                                                   const VkAllocationCallbacks *allocator, VkFramebuffer *out) {
    if (track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (inject_swap_fb_fail_at_a != 0 && cand_a_swap_fbs_created + 1 == inject_swap_fb_fail_at_a) {
            cand_a_swap_fb_fails++;
            *out = VK_NULL_HANDLE;
            return VK_ERROR_OUT_OF_DEVICE_MEMORY;
        }
    }
    VkResult r = REAL(vkCreateFramebuffer)(device, info, allocator, out);
    if (r == VK_SUCCESS && track_cand_a && device == cand_a_device && cand_a_live_swapchains()) {
        if (cand_a_swap_fbs_created < sizeof cand_a_swap_fbs / sizeof *cand_a_swap_fbs) {
            cand_a_swap_fbs[cand_a_swap_fbs_created] = *out;
        }
        cand_a_swap_fbs_created++;
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroyFramebuffer(VkDevice device, VkFramebuffer fb,
                                                const VkAllocationCallbacks *allocator) {
    if (track_cand_a && device == cand_a_device && fb != VK_NULL_HANDLE) {
        for (unsigned i = 0; i < cand_a_swap_fbs_created && i < sizeof cand_a_swap_fbs / sizeof *cand_a_swap_fbs; i++) {
            if (cand_a_swap_fbs[i] == fb) {
                cand_a_swap_fbs[i] = VK_NULL_HANDLE;
                cand_a_swap_fbs_destroyed++;
                break;
            }
        }
    }
    REAL(vkDestroyFramebuffer)(device, fb, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateImage(VkDevice device, const VkImageCreateInfo *info,
                                             const VkAllocationCallbacks *allocator, VkImage *out) {
    VkResult r = REAL(vkCreateImage)(device, info, allocator, out);
    if (r == VK_SUCCESS && track_cand_a && device == cand_a_device) {
        cand_a_images_created++;
    }
    return r;
}

VKAPI_ATTR void VKAPI_CALL vkDestroySurfaceKHR(VkInstance instance, VkSurfaceKHR surface,
                                               const VkAllocationCallbacks *allocator) {
    surfaces_destroyed_count++;
    for (unsigned i = 0; i < live_swapchain_count; i++) {
        if (live_swapchains[i].surface == surface) {
            surface_destroyed_with_live_swapchain++;
            break;
        }
    }
    REAL(vkDestroySurfaceKHR)(instance, surface, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateGraphicsPipelines(VkDevice device, VkPipelineCache cache, uint32_t count,
                                                         const VkGraphicsPipelineCreateInfo *infos,
                                                         const VkAllocationCallbacks *allocator,
                                                         VkPipeline *pipelines) {
    if (fail_create_pipelines) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    return REAL(vkCreateGraphicsPipelines)(device, cache, count, infos, allocator, pipelines);
}

VKAPI_ATTR VkResult VKAPI_CALL vkAcquireNextImageKHR(VkDevice device, VkSwapchainKHR swapchain, uint64_t timeout,
                                                     VkSemaphore semaphore, VkFence fence, uint32_t *index) {
    acquire_calls++;
    last_acquire_timeout = timeout;
    if (verify_submit_fences_unsignaled && fence != VK_NULL_HANDLE) {
        assert(REAL(vkGetFenceStatus)(device, fence) == VK_NOT_READY);
    }
    if (force_acquire_result != VK_SUCCESS) {
        VkResult forced = force_acquire_result;
        force_acquire_result = VK_SUCCESS;
        return forced;
    }
    VkResult r = REAL(vkAcquireNextImageKHR)(device, swapchain, timeout, semaphore, fence, index);
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) {
        last_acquire_sem = semaphore;
        last_acquire_fence = fence;
    }
    return r;
}

static const test_fake_device *overlay_fake_device(VkPhysicalDevice device) {
    for (uint32_t i = 0; i < test_fake_device_count; i++) {
        if (test_fake_devices[i].handle == device) {
            return &test_fake_devices[i];
        }
    }
    return NULL;
}

static void on_overlay_create_device(VkPhysicalDevice d) {
    opening_physical = d;
    if (cand_a_physical != VK_NULL_HANDLE && d == cand_a_physical) {
        cand_a_opens++;
    } else if (cand_b_physical != VK_NULL_HANDLE && d == cand_b_physical) {
        cand_b_opens++;
    }
    if (grow_on_open_device != VK_NULL_HANDLE && d == grow_on_open_device) {
        grow_device_opens++;
        forced_extent = grow_to_extent;
    }
    if (strip_blit_on_open_device != VK_NULL_HANDLE && d == strip_blit_on_open_device) {
        blit_strip_device_opens++;
        test_strip_blit_dst_device = d;
    }
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateCommandPool(VkDevice device, const VkCommandPoolCreateInfo *info,
                                                   const VkAllocationCallbacks *allocator, VkCommandPool *pool) {
    bind_opening_device(device);
    last_cmd_pool_queue_family = info->queueFamilyIndex;
    if (test_extra_graphics_families > 0 && info->queueFamilyIndex > 0) {
        VkCommandPoolCreateInfo adjusted = *info;
        adjusted.queueFamilyIndex = 0;
        return REAL(vkCreateCommandPool)(device, &adjusted, allocator, pool);
    }
    return REAL(vkCreateCommandPool)(device, info, allocator, pool);
}

VKAPI_ATTR VkResult VKAPI_CALL vkEnumeratePhysicalDevices(VkInstance instance, uint32_t *count, VkPhysicalDevice *out) {
    if (test_fake_device_count == 0) {
        return REAL(vkEnumeratePhysicalDevices)(instance, count, out);
    }
    uint32_t one = 1;
    VkResult r = REAL(vkEnumeratePhysicalDevices)(instance, &one, &overlay_real_device);
    if (r != VK_SUCCESS && r != VK_INCOMPLETE) {
        return r;
    }
    test_real_physical_device = overlay_real_device;
    uint32_t total = test_fake_device_count + (overlay_fake_list_only ? 0u : 1u);
    if (out == NULL) {
        *count = total;
        return VK_SUCCESS;
    }
    uint32_t n = *count < total ? *count : total;
    for (uint32_t i = 0; i < n; i++) {
        out[i] = i < test_fake_device_count ? test_fake_devices[i].handle : overlay_real_device;
    }
    *count = n;
    return n < total ? VK_INCOMPLETE : VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfaceSupportKHR(VkPhysicalDevice device, uint32_t family,
                                                                    VkSurfaceKHR surface, VkBool32 *supported) {
    if (reject_family0_surface != VK_NULL_HANDLE && surface == reject_family0_surface &&
        family < reject_families_below) {
        *supported = VK_FALSE;
        return VK_SUCCESS;
    }
    const test_fake_device *fake = overlay_fake_device(device);
    if (fake != NULL && !fake->backed_by_real) {
        *supported = fake->can_present ? VK_TRUE : VK_FALSE;
        return VK_SUCCESS;
    }
    VkPhysicalDevice query = fake != NULL ? overlay_real_device : device;
    uint32_t real_family = test_extra_graphics_families > 0 ? 0 : family;
    return REAL(vkGetPhysicalDeviceSurfaceSupportKHR)(query, real_family, surface, supported);
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice device, VkSurfaceKHR surface,
                                                                         VkSurfaceCapabilitiesKHR *caps) {
    if (fail_surface_caps) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (lose_surface_on_caps) {
        return VK_ERROR_SURFACE_LOST_KHR;
    }
    const test_fake_device *fake = overlay_fake_device(device);
    VkPhysicalDevice query = fake != NULL ? overlay_real_device : device;
    VkResult result = REAL(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)(query, surface, caps);
    if (result == VK_SUCCESS && zero_no_transfer_dst_surface != VK_NULL_HANDLE &&
        surface == zero_no_transfer_dst_surface) {
        caps->currentExtent = (VkExtent2D){0, 0};
        caps->minImageExtent = (VkExtent2D){0, 0};
        caps->supportedUsageFlags &= ~(VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    } else if (result == VK_SUCCESS &&
               (zero_extent || (device == cand_a_physical && surface == empty_on_first_query))) {
        empty_on_first_query = VK_NULL_HANDLE;
        caps->currentExtent = (VkExtent2D){0, 0};
        caps->minImageExtent = (VkExtent2D){0, 0};
    } else if (result == VK_SUCCESS && zero_max_extent) {
        caps->currentExtent = (VkExtent2D){UINT32_MAX, UINT32_MAX};
        caps->minImageExtent = (VkExtent2D){0, 0};
        caps->maxImageExtent = zero_max_axis == 1   ? (VkExtent2D){0, 4096}
                               : zero_max_axis == 2 ? (VkExtent2D){4096, 0}
                                                    : (VkExtent2D){0, 0};
    } else if (result == VK_SUCCESS && forced_extent.width > 0 && forced_extent.height > 0) {
        caps->currentExtent = forced_extent;
    }
    if (result == VK_SUCCESS && strip_transfer_src) {
        caps->supportedUsageFlags &= ~(VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
    if (result == VK_SUCCESS && fake != NULL && fake->lacks_transfer_dst) {
        caps->supportedUsageFlags &= ~(VkImageUsageFlags)VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    return result;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfacePresentModesKHR(VkPhysicalDevice device, VkSurfaceKHR surface,
                                                                         uint32_t *count, VkPresentModeKHR *modes) {
    const test_fake_device *fake = overlay_fake_device(device);
    VkPhysicalDevice query = fake != NULL ? overlay_real_device : device;
    return REAL(vkGetPhysicalDeviceSurfacePresentModesKHR)(query, surface, count, modes);
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfaceFormatsKHR(VkPhysicalDevice device, VkSurfaceKHR surface,
                                                                    uint32_t *count, VkSurfaceFormatKHR *formats) {
    const test_fake_device *fake = overlay_fake_device(device);
    VkPhysicalDevice query = fake != NULL ? overlay_real_device : device;
    if (!force_bgra_only) {
        return REAL(vkGetPhysicalDeviceSurfaceFormatsKHR)(query, surface, count, formats);
    }
    uint32_t n = 0;
    VkResult r = REAL(vkGetPhysicalDeviceSurfaceFormatsKHR)(query, surface, &n, NULL);
    if (r != VK_SUCCESS) {
        return r;
    }
    VkSurfaceFormatKHR all[32];
    if (n > 32) {
        n = 32;
    }
    r = REAL(vkGetPhysicalDeviceSurfaceFormatsKHR)(query, surface, &n, all);
    if (r != VK_SUCCESS && r != VK_INCOMPLETE) {
        return r;
    }
    VkSurfaceFormatKHR filtered[32];
    uint32_t out = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (all[i].format != VK_FORMAT_R8G8B8A8_UNORM) {
            filtered[out++] = all[i];
        }
    }
    if (formats == NULL) {
        *count = out;
        return VK_SUCCESS;
    }
    uint32_t copy = out < *count ? out : *count;
    memcpy(formats, filtered, copy * sizeof *formats);
    *count = copy;
    return copy < out ? VK_INCOMPLETE : VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueueSubmit(VkQueue queue, uint32_t count, const VkSubmitInfo *submits,
                                             VkFence fence) {
    if (verify_submit_fences_unsignaled && fence != VK_NULL_HANDLE) {
        VkDevice dev = device_for_fence(fence);
        assert(dev != VK_NULL_HANDLE && REAL(vkGetFenceStatus)(dev, fence) == VK_NOT_READY);
    }
    if (fail_all_submits) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (fail_frame_submits > 0 && count > 0 && submits[0].commandBufferCount > 0) {
        fail_frame_submits--;
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    VkResult r = REAL(vkQueueSubmit)(queue, count, submits, fence);
    if (r == VK_SUCCESS && count > 0 && submits[0].commandBufferCount > 0 && fence != VK_NULL_HANDLE) {
        last_frame_submit_fence = fence;
    }
    if (r == VK_SUCCESS && count > 0 && submits[0].commandBufferCount == 0 && submits[0].waitSemaphoreCount == 1) {
        last_cleanup_fence = fence;
        last_cleanup_sem = submits[0].pWaitSemaphores[0];
    }
    return r;
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueueSubmit2(VkQueue queue, uint32_t count, const VkSubmitInfo2 *submits,
                                              VkFence fence) {
    if (verify_submit_fences_unsignaled && fence != VK_NULL_HANDLE) {
        VkDevice dev = device_for_fence(fence);
        assert(dev != VK_NULL_HANDLE && REAL(vkGetFenceStatus)(dev, fence) == VK_NOT_READY);
    }
    if (fail_all_submits) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (fail_frame_submits > 0 && count > 0 && submits[0].commandBufferInfoCount > 0) {
        fail_frame_submits--;
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    VkResult r = REAL(vkQueueSubmit2)(queue, count, submits, fence);
    if (r == VK_SUCCESS && count > 0 && submits[0].commandBufferInfoCount > 0 && fence != VK_NULL_HANDLE) {
        last_frame_submit_fence = fence;
    }
    if (r == VK_SUCCESS && count > 0 && submits[0].commandBufferInfoCount == 0 &&
        submits[0].waitSemaphoreInfoCount == 1) {
        last_cleanup_fence = fence;
        last_cleanup_sem = submits[0].pWaitSemaphoreInfos[0].semaphore;
    }
    return r;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateFence(VkDevice device, const VkFenceCreateInfo *info,
                                             const VkAllocationCallbacks *allocator, VkFence *fence) {
    if (fail_create_fences) {
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    VkResult r = REAL(vkCreateFence)(device, info, allocator, fence);
    if (r == VK_SUCCESS && fence != NULL && *fence != VK_NULL_HANDLE) {
        for (unsigned i = 0; i < fence_device_count; i++) {
            if (fence_devices[i].fence == *fence) {
                fence_devices[i].device = device;
                return r;
            }
        }
        if (fence_device_count < sizeof fence_devices / sizeof *fence_devices) {
            fence_devices[fence_device_count].fence = *fence;
            fence_devices[fence_device_count].device = device;
            fence_device_count++;
        }
    }
    return r;
}

VKAPI_ATTR VkResult VKAPI_CALL vkResetFences(VkDevice device, uint32_t count, const VkFence *fences) {
    if (fail_reset_fences) {
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    return REAL(vkResetFences)(device, count, fences);
}

VKAPI_ATTR VkResult VKAPI_CALL vkWaitForFences(VkDevice device, uint32_t count, const VkFence *fences, VkBool32 all,
                                               uint64_t timeout) {
    wait_fences_calls++;
    last_wait_fences_timeout = timeout;
    if (fail_wait_fences) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    if (timeout_wait_fences_once) {
        timeout_wait_fences_once = false;
        return VK_TIMEOUT;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (is_held_fence(fences[i])) {
            return timeout_held_fences ? VK_TIMEOUT : VK_ERROR_OUT_OF_HOST_MEMORY;
        }
    }
    return REAL(vkWaitForFences)(device, count, fences, all, timeout);
}

VKAPI_ATTR void VKAPI_CALL vkDestroyImage(VkDevice device, VkImage img, const VkAllocationCallbacks *allocator) {
#ifdef UMBER_TEST_WRAP_REALLOC
    if (track_unconfirmed_destroys) {
        destroyed_images_buffers++;
    }
#endif
    if (track_cand_a && device == cand_a_device && img != VK_NULL_HANDLE) {
        cand_a_images_destroyed++;
    }
    REAL(vkDestroyImage)(device, img, allocator);
}

#ifdef UMBER_TEST_WRAP_REALLOC
VKAPI_ATTR void VKAPI_CALL vkDestroyBuffer(VkDevice device, VkBuffer buf, const VkAllocationCallbacks *allocator) {
    if (track_unconfirmed_destroys) {
        destroyed_images_buffers++;
    }
    REAL(vkDestroyBuffer)(device, buf, allocator);
}
#endif

VKAPI_ATTR VkResult VKAPI_CALL vkDeviceWaitIdle(VkDevice device) {
    device_wait_idle_calls++;
    if (fail_wait_idle) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    return REAL(vkDeviceWaitIdle)(device);
}

VKAPI_ATTR void VKAPI_CALL vkDestroyFence(VkDevice device, VkFence fence, const VkAllocationCallbacks *allocator) {
    if (track_unconfirmed_destroys && (fence == last_cleanup_fence || fence == last_acquire_fence)) {
        destroyed_unconfirmed++;
    }
    for (unsigned i = 0; i < fence_device_count; i++) {
        if (fence_devices[i].fence == fence) {
            fence_devices[i] = fence_devices[--fence_device_count];
            break;
        }
    }
    REAL(vkDestroyFence)(device, fence, allocator);
}

VKAPI_ATTR void VKAPI_CALL vkDestroySemaphore(VkDevice device, VkSemaphore semaphore,
                                              const VkAllocationCallbacks *allocator) {
    destroyed_sems_count++;
    if (fail_wait_idle) {
        destroy_sem_while_wait_failed++;
    }
    if (track_unconfirmed_destroys && (semaphore == last_cleanup_sem || semaphore == last_acquire_sem)) {
        destroyed_unconfirmed++;
    }
    if (track_cand_a && device == cand_a_device && semaphore != VK_NULL_HANDLE) {
        for (unsigned i = 0; i < cand_a_swap_sems_created && i < sizeof cand_a_swap_sems / sizeof *cand_a_swap_sems;
             i++) {
            if (cand_a_swap_sems[i] == semaphore) {
                cand_a_swap_sems[i] = VK_NULL_HANDLE;
                cand_a_swap_sems_destroyed++;
                break;
            }
        }
    }
    REAL(vkDestroySemaphore)(device, semaphore, allocator);
}

VKAPI_ATTR void VKAPI_CALL vkDestroyDevice(VkDevice device, const VkAllocationCallbacks *allocator) {
    if (track_unconfirmed_destroys) {
        destroyed_unconfirmed++;
    }
    if (track_cand_a && device == cand_a_device && device != VK_NULL_HANDLE) {
        if (cand_a_live_swap_fbs() || cand_a_live_swap_views() || cand_a_live_swapchains() ||
            cand_a_swap_sems_created != cand_a_swap_sems_destroyed ||
            cand_a_images_created != cand_a_images_destroyed) {
            cand_a_order_violations++;
        }
        cand_a_devices_destroyed++;
    }
    /* A later device may receive the same opaque handle. */
    if (device == cand_a_device) {
        cand_a_device = VK_NULL_HANDLE;
    }
    if (device == cand_b_device) {
        cand_b_device = VK_NULL_HANDLE;
    }
    REAL(vkDestroyDevice)(device, allocator);
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentKHR(VkQueue queue, const VkPresentInfoKHR *info) {
#ifdef UMBER_TEST_WRAP_REALLOC
    present_calls++;
#endif
    assert((info->pNext == NULL) == (test_profile == NOTE_10 && test_sim_present_wait == 0));
    const VkSwapchainPresentFenceInfoKHR *fenced = NULL;
    bool saw_id2 = false, saw_id1 = false;
    for (const VkBaseInStructure *p = info->pNext; p != NULL; p = p->pNext) {
        if (p->sType == VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_KHR) {
            fenced = (const VkSwapchainPresentFenceInfoKHR *)p;
        } else if (p->sType == VK_STRUCTURE_TYPE_PRESENT_ID_2_KHR) {
            const VkPresentId2KHR *pid = (const VkPresentId2KHR *)p;
            assert(pid->swapchainCount == 1 && pid->pPresentIds != NULL && pid->pPresentIds[0] > 0);
            last_present_id2 = pid->pPresentIds[0];
            present_id2_calls++;
            saw_id2 = true;
        } else if (p->sType == VK_STRUCTURE_TYPE_PRESENT_ID_KHR) {
            const VkPresentIdKHR *pid = (const VkPresentIdKHR *)p;
            assert(pid->swapchainCount == 1 && pid->pPresentIds != NULL && pid->pPresentIds[0] > 0);
            last_present_id1 = pid->pPresentIds[0];
            present_id1_calls++;
            saw_id1 = true;
        }
    }
    assert(!(saw_id2 && saw_id1));
    if (!present_out_of_date) {
        if (info->swapchainCount > 0 && info->pImageIndices != NULL) {
            last_present_gen = swapchain_gen;
            last_present_index = info->pImageIndices[0];
        }
        if (fenced != NULL && fenced->swapchainCount > 0 && fenced->pFences != NULL) {
            last_present_fence = fenced->pFences[0];
        }
        if (saw_id2 || saw_id1) {
            VkPresentInfoKHR stripped = *info;
            stripped.pNext = fenced;
            return REAL(vkQueuePresentKHR)(queue, &stripped);
        }
        return REAL(vkQueuePresentKHR)(queue, info);
    }
    present_out_of_date = false;
    if (!fenced) {
        VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                               .waitSemaphoreCount = 1,
                               .pWaitSemaphores = info->pWaitSemaphores,
                               .pWaitDstStageMask = &stage};
        assert(REAL(vkQueueSubmit)(queue, 1, &submit, VK_NULL_HANDLE) == VK_SUCCESS);
        return VK_ERROR_OUT_OF_DATE_KHR;
    }
    assert(fenced != NULL && fenced->sType == VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_KHR);
    assert(fenced->swapchainCount == 1 && info->waitSemaphoreCount == 1);
    const VkSemaphoreSubmitInfo wait = {
        VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = info->pWaitSemaphores[0],
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    const VkSubmitInfo2 submit = {
        VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait,
    };
    /* Out-of-date WSI still queues the wait and fence, without a Wayland commit. */
    assert(REAL(vkQueueSubmit2)(queue, 1, &submit, fenced->pFences[0]) == VK_SUCCESS);
    return VK_ERROR_OUT_OF_DATE_KHR;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetFenceStatus(VkDevice device, VkFence fence) {
    if (force_fence_not_ready || is_held_fence(fence)) {
        return VK_NOT_READY;
    }
    if (!lose_device_on_fence_status) {
        return REAL(vkGetFenceStatus)(device, fence);
    }
    lose_device_on_fence_status = false;
    assert(REAL(vkWaitForFences)(device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS);
    return VK_ERROR_DEVICE_LOST;
}

VKAPI_ATTR VkResult VKAPI_CALL vkGetQueryPoolResults(VkDevice device, VkQueryPool pool, uint32_t first, uint32_t count,
                                                     size_t data_size, void *data, VkDeviceSize stride,
                                                     VkQueryResultFlags flags) {
    if (lose_device_on_query_results) {
        lose_device_on_query_results = false;
        return VK_ERROR_DEVICE_LOST;
    }
    if (force_query_not_ready) {
        return VK_NOT_READY;
    }
    return REAL(vkGetQueryPoolResults)(device, pool, first, count, data_size, data, stride, flags);
}

static VkImage blit_destination;
static unsigned blit_calls;
static bool read_from_swapchain;

VKAPI_ATTR void VKAPI_CALL vkCmdBlitImage(VkCommandBuffer cmd, VkImage src, VkImageLayout src_layout, VkImage dst,
                                          VkImageLayout dst_layout, uint32_t count, const VkImageBlit *regions,
                                          VkFilter filter) {
    blit_destination = dst;
    blit_calls++;
    REAL(vkCmdBlitImage)(cmd, src, src_layout, dst, dst_layout, count, regions, filter);
}

VKAPI_ATTR void VKAPI_CALL vkCmdCopyImageToBuffer(VkCommandBuffer cmd, VkImage src, VkImageLayout layout, VkBuffer dst,
                                                  uint32_t count, const VkBufferImageCopy *regions) {
    copy_to_buffer_calls++;
    read_from_swapchain = src == blit_destination;
    REAL(vkCmdCopyImageToBuffer)(cmd, src, layout, dst, count, regions);
}

typedef struct {
    struct wl_display *server;
    struct wl_listener disconnect;
    thrd_t thread;
    mtx_t lock;
    struct wl_display *display;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    unsigned resized_surfaces;
    uint8_t *pixels;
    size_t pixel_cap;
    int32_t pixel_w;
    int32_t pixel_h;
    uint32_t pixel_format;
} wayland;

typedef struct {
    wayland *wl;
    struct wl_resource *buffer;
    struct wl_listener buffer_destroyed;
    struct wl_list callbacks;
    int32_t committed[32][2];
    unsigned commits;
} pending_surface;

static void destroy_resource(struct wl_client *client, struct wl_resource *resource) {
    wl_resource_destroy(resource);
}

static void clear_buffer(pending_surface *pending) {
    if (pending->buffer != NULL) {
        wl_list_remove(&pending->buffer_destroyed.link);
        pending->buffer = NULL;
    }
}

static void buffer_destroyed(struct wl_listener *listener, void *data) {
    pending_surface *pending = wl_container_of(listener, pending, buffer_destroyed);
    clear_buffer(pending);
}

static void attach(struct wl_client *client, struct wl_resource *resource, struct wl_resource *buffer, int32_t x,
                   int32_t y) {
    pending_surface *pending = wl_resource_get_user_data(resource);
    clear_buffer(pending);
    pending->buffer = buffer;
    if (buffer != NULL) {
        wl_resource_add_destroy_listener(buffer, &pending->buffer_destroyed);
    }
}

static void damage(struct wl_client *client, struct wl_resource *resource, int32_t x, int32_t y, int32_t width,
                   int32_t height) {}

static void region(struct wl_client *client, struct wl_resource *resource, struct wl_resource *mask) {}

static void frame_request(struct wl_client *client, struct wl_resource *resource, uint32_t id) {
    pending_surface *pending = wl_resource_get_user_data(resource);
    struct wl_resource *callback = wl_resource_create(client, &wl_callback_interface, 1, id);
    assert(callback != NULL);
    wl_list_insert(pending->callbacks.prev, wl_resource_get_link(callback));
}

static void finish_callbacks(pending_surface *pending, bool committed) {
    struct wl_resource *callback, *next;
    wl_resource_for_each_safe(callback, next, &pending->callbacks) {
        wl_list_remove(wl_resource_get_link(callback));
        if (committed) {
            wl_callback_send_done(callback, 0);
        }
        wl_resource_destroy(callback);
    }
}

static void commit(struct wl_client *client, struct wl_resource *resource) {
    pending_surface *pending = wl_resource_get_user_data(resource);
    if (pending->buffer != NULL) {
        struct wl_shm_buffer *shm = wl_shm_buffer_get(pending->buffer);
        assert(shm != NULL && pending->commits < 32);
        int32_t w = wl_shm_buffer_get_width(shm);
        int32_t h = wl_shm_buffer_get_height(shm);
        int32_t stride = wl_shm_buffer_get_stride(shm);
        uint32_t fmt = wl_shm_buffer_get_format(shm);
        pending->committed[pending->commits][0] = w;
        pending->committed[pending->commits][1] = h;
        pending->commits++;
        wl_shm_buffer_begin_access(shm);
        const uint8_t *src = wl_shm_buffer_get_data(shm);
        wayland *wl = pending->wl;
        mtx_lock(&wl->lock);
        size_t need = (size_t)w * (size_t)h * 4;
        if (need > wl->pixel_cap) {
            uint8_t *grown = realloc(wl->pixels, need);
            assert(grown != NULL);
            wl->pixels = grown;
            wl->pixel_cap = need;
        }
        for (int32_t row = 0; row < h; row++) {
            memcpy(wl->pixels + (size_t)row * (size_t)w * 4, src + (size_t)row * (size_t)stride, (size_t)w * 4);
        }
        wl->pixel_w = w;
        wl->pixel_h = h;
        wl->pixel_format = fmt;
        mtx_unlock(&wl->lock);
        wl_shm_buffer_end_access(shm);
        wl_buffer_send_release(pending->buffer);
        clear_buffer(pending);
        finish_callbacks(pending, true);
    }
}

static const struct wl_surface_interface SURFACE = {
    .destroy = destroy_resource,
    .attach = attach,
    .damage = damage,
    .frame = frame_request,
    .set_opaque_region = region,
    .set_input_region = region,
    .commit = commit,
    .damage_buffer = damage,
};

static void destroy_surface(struct wl_resource *resource) {
    pending_surface *pending = wl_resource_get_user_data(resource);
    if (pending->commits > 0) {
        assert(pending->committed[0][0] == WIDTH && pending->committed[0][1] == HEIGHT);
    }
    if (pending->commits == 2 && pending->committed[1][0] == WIDTH + 3 && pending->committed[1][1] == HEIGHT + 2) {
        pending->wl->resized_surfaces++;
    }
    clear_buffer(pending);
    finish_callbacks(pending, false);
    free(pending);
}

static void create_surface(struct wl_client *client, struct wl_resource *parent, uint32_t id) {
    struct wl_resource *resource =
        wl_resource_create(client, &wl_surface_interface, wl_resource_get_version(parent), id);
    pending_surface *pending = calloc(1, sizeof *pending);
    assert(resource != NULL && pending != NULL);
    pending->wl = wl_resource_get_user_data(parent);
    pending->buffer_destroyed.notify = buffer_destroyed;
    wl_list_init(&pending->callbacks);
    wl_resource_set_implementation(resource, &SURFACE, pending, destroy_surface);
}

static void bind_compositor(struct wl_client *client, void *data, uint32_t version, uint32_t id) {
    static const struct wl_compositor_interface compositor = {.create_surface = create_surface};
    struct wl_resource *resource = wl_resource_create(client, &wl_compositor_interface, (int)version, id);
    assert(resource != NULL);
    wl_resource_set_implementation(resource, &compositor, data, NULL);
}

static void disconnected(struct wl_listener *listener, void *data) {
    wayland *wl = wl_container_of(listener, wl, disconnect);
    wl_display_terminate(wl->server);
}

static int serve(void *data) {
    wl_display_run(data);
    return 0;
}

static void global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    wayland *wl = data;
    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        wl->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    } else if (strcmp(interface, wl_shm_interface.name) == 0) {
        wl->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    }
}

static void global_remove(void *data, struct wl_registry *registry, uint32_t name) {}

static void wayland_open(wayland *wl) {
    assert(mtx_init(&wl->lock, mtx_plain) == thrd_success);
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) == 0);
    wl->server = wl_display_create();
    assert(wl->server != NULL && wl_display_init_shm(wl->server) == 0);
    assert(wl_display_add_shm_format(wl->server, WL_SHM_FORMAT_ABGR8888) != NULL);
    assert(wl_display_add_shm_format(wl->server, WL_SHM_FORMAT_XBGR8888) != NULL);
    assert(wl_global_create(wl->server, &wl_compositor_interface, 4, wl, bind_compositor) != NULL);
    struct wl_client *client = wl_client_create(wl->server, sockets[0]);
    assert(client != NULL);
    wl->disconnect.notify = disconnected;
    wl_client_add_destroy_listener(client, &wl->disconnect);
    assert(thrd_create(&wl->thread, serve, wl->server) == thrd_success);
    wl->display = wl_display_connect_to_fd(sockets[1]);
    assert(wl->display != NULL);
    struct wl_registry *registry = wl_display_get_registry(wl->display);
    static const struct wl_registry_listener listener = {global, global_remove};
    wl_registry_add_listener(registry, &listener, wl);
    assert(wl_display_roundtrip(wl->display) >= 0 && wl->compositor != NULL && wl->shm != NULL);
    wl_registry_destroy(registry);
}

static void wayland_close(wayland *wl) {
    wl_shm_destroy(wl->shm);
    wl_compositor_destroy(wl->compositor);
    wl_display_disconnect(wl->display);
    assert(thrd_join(wl->thread, NULL) == thrd_success);
    wl_display_destroy(wl->server);
    free(wl->pixels);
    mtx_destroy(&wl->lock);
}

static void read_shm_pixel(wayland *wl, int x, int y, uint8_t rgba[4]) {
    mtx_lock(&wl->lock);
    assert(wl->pixels != NULL && x >= 0 && x < wl->pixel_w && y >= 0 && y < wl->pixel_h);
    const uint8_t *p = wl->pixels + ((size_t)y * (size_t)wl->pixel_w + (size_t)x) * 4;
    if (wl->pixel_format == WL_SHM_FORMAT_ABGR8888 || wl->pixel_format == WL_SHM_FORMAT_XBGR8888) {
        rgba[0] = p[0];
        rgba[1] = p[1];
        rgba[2] = p[2];
        rgba[3] = p[3];
    } else {
        rgba[0] = p[2];
        rgba[1] = p[1];
        rgba[2] = p[0];
        rgba[3] = p[3];
    }
    mtx_unlock(&wl->lock);
}

static void check_destroyed_attachment(wayland *wl) {
    int fd = memfd_create("umber-test-shm", MFD_CLOEXEC);
    assert(fd >= 0 && ftruncate(fd, 4) == 0);
    struct wl_shm_pool *pool = wl_shm_create_pool(wl->shm, fd, 4);
    assert(pool != NULL && close(fd) == 0);
    struct wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, 1, 1, 4, WL_SHM_FORMAT_ARGB8888);
    assert(buffer != NULL);
    wl_shm_pool_destroy(pool);
    struct wl_surface *surface = wl_compositor_create_surface(wl->compositor);
    wl_surface_attach(surface, buffer, 0, 0);
    wl_buffer_destroy(buffer);
    wl_surface_commit(surface);
    wl_surface_destroy(surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
}

typedef struct {
    struct wl_display *display;
    struct wl_surface *surface;
} window;

static bool fail_make_surface;

static VkSurfaceKHR make_surface(void *data, VkInstance instance) {
    if (fail_make_surface) {
        return VK_NULL_HANDLE;
    }
    const window *win = data;
    PFN_vkGetInstanceProcAddr entry = (PFN_vkGetInstanceProcAddr)dlsym(RTLD_DEFAULT, "vkGetInstanceProcAddr");
    assert(entry != NULL);
    PFN_vkCreateWaylandSurfaceKHR create = (PFN_vkCreateWaylandSurfaceKHR)entry(instance, "vkCreateWaylandSurfaceKHR");
    assert(create != NULL);
    VkWaylandSurfaceCreateInfoKHR info = {
        VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
        .display = win->display,
        .surface = win->surface,
    };
    VkSurfaceKHR surface;
    assert(create(instance, &info, NULL, &surface) == VK_SUCCESS);
    return surface;
}

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

static const umber_command COMMANDS[] = {
    {.kind = UMBER_SHADOW, .x = 7, .y = 8, .w = 12, .h = 14, .p = {4}, .colour = RGBA(0, 0, 0, 140)},
    {.kind = UMBER_FILL, .x = 26, .y = 8, .w = 12, .h = 14, .colour = RGBA(220, 80, 40, 128)},
    {.kind = UMBER_GRADIENT,
     .x = 44,
     .y = 8,
     .w = 12,
     .h = 14,
     .colour = RGBA(220, 0, 0, 100),
     .colour2 = RGBA(0, 0, 220, 100)},
    {.kind = UMBER_BORDER, .x = 63, .y = 8, .w = 12, .h = 14, .p = {2}, .colour = RGBA(0, 255, 0, 190)},
    {.kind = UMBER_ARC, .x = 7, .y = 28, .w = 12, .h = 12, .p = {2, 0, 0.75f}, .colour = RGBA(0, 255, 0, 190)},
    {.kind = UMBER_TEXT,
     .x = 27,
     .y = 25,
     .w = 36,
     .h = 15,
     .p = {13, 400},
     .text = "Hi",
     .length = 2,
     .colour = RGBA(255, 255, 255, 190)},
    {.kind = UMBER_TURN, .x = 60, .y = 28, .w = 14, .h = 12, .p = {45}, .ref = 1},
    {.kind = UMBER_FILL,
     .x = 61,
     .y = 32,
     .w = 12,
     .h = 3,
     .radii = {1.5f, 1.5f, 1.5f, 1.5f},
     .colour = RGBA(255, 0, 0, 180)},
};
static const umber_frame FRAME = {.commands = COMMANDS, .count = sizeof COMMANDS / sizeof *COMMANDS, .clear = 0};

static umber_target *open_target(umber_backend *b, window *win) {
    const umber_window_options opts = {
        .width = WIDTH,
        .height = HEIGHT,
        .transparent = true,
        .vsync = false,
        .make_surface = make_surface,
        .surface_context = win,
    };
    char why[512] = "";
    umber_target *t = umber_window_target(b, make_surface(win, umber_vulkan_instance(b)), &opts, why, sizeof why);
    if (t == NULL) {
        fprintf(stderr, "window target: %s\n", why);
    }
    assert(t != NULL && umber_vulkan_window_alpha(t));
    assert(strstr(umber_vulkan_describe_target(t), "present=mailbox alpha=premultiplied") != NULL);
    return t;
}

static void frame_done(void *data, struct wl_callback *callback, uint32_t timestamp) {
    *(bool *)data = true;
    wl_callback_destroy(callback);
}

static bool draw(umber *g, umber_target *t, window *win, bool *done) {
    static const struct wl_callback_listener listener = {frame_done};
    struct wl_callback *callback = wl_surface_frame(win->surface);
    assert(wl_callback_add_listener(callback, &listener, done) == 0);
    if (umber_draw(g, t, &FRAME, NULL) != 1) {
        fprintf(stderr, "draw: %s\n", umber_error(g));
        assert(false);
    }
    if (!umber_vulkan_window_presented(t)) {
        wl_callback_destroy(callback);
        return false;
    }
    return true;
}

static void check_skipped_present(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    assert(!umber_vulkan_window_presented(t));

    bool done = false;
    assert(umber_target_resize(t, WIDTH + 1, HEIGHT));
    zero_extent = true;
    assert(!draw(g, t, &win, &done));
    assert(wl_display_roundtrip(wl->display) >= 0 && !done);
    zero_extent = false;

    assert(umber_target_resize(t, WIDTH, HEIGHT));
    present_out_of_date = true;
    assert(!draw(g, t, &win, &done));
    assert(!present_out_of_date);
    assert(wl_display_roundtrip(wl->display) >= 0 && !done);

    bool retry_done = false;
    assert(draw(g, t, &win, &retry_done));
    assert(wl_display_roundtrip(wl->display) >= 0 && retry_done && !done);
    const umber_command invalid = {.kind = UMBER_TEXT, .text = "x", .length = 1, .p = {NAN, 400}};
    const umber_frame failed = {.commands = &invalid, .count = 1};
    assert(umber_draw(g, t, &failed, NULL) == 0 && !umber_vulkan_window_presented(t));
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland frame callback re-arm OK (zero extent and out-of-date present)");
}

static bool draw_frame(umber *g, umber_target *t, window *win, const umber_frame *fr, umber_record *rec, bool *done) {
    static const struct wl_callback_listener listener = {frame_done};
    struct wl_callback *callback = wl_surface_frame(win->surface);
    assert(wl_callback_add_listener(callback, &listener, done) == 0);
    if (umber_draw(g, t, fr, rec) != 1) {
        fprintf(stderr, "draw: %s\n", umber_error(g));
        assert(false);
    }
    if (!umber_vulkan_window_presented(t)) {
        wl_callback_destroy(callback);
        return false;
    }
    return true;
}

static void check_direct_and_lens_transitions(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const umber_lens lens = {.deviation = 4.0f,
                             .reach = 4.0f,
                             .band = 6.0f,
                             .scatter = 0.5f,
                             .opacity = 1.0f,
                             .tint = {1.0f, 1.0f, 1.0f, 0.2f},
                             .backdrop = 1,
                             .fallbacks = 1};
    const umber_command lensed_cmds[] = {
        {.kind = UMBER_GRADIENT,
         .x = 0,
         .y = 0,
         .w = WIDTH,
         .h = HEIGHT,
         .colour = RGBA(40, 80, 200, 255),
         .colour2 = RGBA(200, 80, 40, 255)},
        {.kind = UMBER_LENS, .x = 12, .y = 8, .w = 48, .h = 24, .radii = {12, 12, 12, 12}, .ref = 0},
        {.kind = UMBER_FILL, .x = 12, .y = 8, .w = 48, .h = 24, .colour = RGBA(255, 0, 255, 255)},
    };
    const umber_frame lensed = {.commands = lensed_cmds, .count = 3, .lenses = &lens, .lens_count = 1};
    bool is_rgba8 = strstr(umber_vulkan_describe_target(t), "format=37 ") != NULL;
    assert(is_rgba8);
    uint32_t gen = swapchain_gen;
    uint32_t direct_mask = 0, lensed_mask = 0;
    unsigned direct_reused = 0, lensed_reused = 0;
    /* Groups of 3 plus alternating frames exercise same-generation index reuse within and across modes. */
    static const bool IS_LENSED[16] = {
        false, false, false, true, true, true, false, true, false, true, false, false, false, true, true, true,
    };
    for (size_t step = 0; step < sizeof IS_LENSED / sizeof *IS_LENSED; step++) {
        unsigned blits = blit_calls;
        bool done = false;
        if (!IS_LENSED[step]) {
            assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
            assert(blit_calls == blits);
            assert(last_present_gen == gen && last_present_index < 32u);
            uint32_t bit = 1u << last_present_index;
            if (direct_mask & bit) {
                direct_reused++;
            }
            direct_mask |= bit;
            uint8_t corner[4], fill_px[4], border_px[4];
            read_shm_pixel(wl, 0, 0, corner);
            read_shm_pixel(wl, 30, 14, fill_px);
            read_shm_pixel(wl, 64, 10, border_px);
            assert(corner[0] == 0 && corner[1] == 0 && corner[2] == 0 && corner[3] == 0);
            assert(fill_px[0] == 110 && fill_px[1] == 40 && fill_px[2] == 20 && fill_px[3] == 128);
            assert(border_px[0] == 0 && border_px[1] > 150 && border_px[2] == 0 && border_px[3] > 150);
        } else {
            assert(draw_frame(g, t, &win, &lensed, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
            assert(blit_calls == blits + 1);
            assert(last_present_gen == gen && last_present_index < 32u);
            uint32_t bit = 1u << last_present_index;
            if (lensed_mask & bit) {
                lensed_reused++;
            }
            lensed_mask |= bit;
            uint8_t lens_px[4];
            read_shm_pixel(wl, 36, 20, lens_px);
            assert(lens_px[3] == 255 && lens_px[0] > 80 && lens_px[2] > 80 && !(lens_px[0] == 255 && lens_px[1] == 0));
        }
    }
    assert(swapchain_gen == gen && direct_reused > 0 && lensed_reused > 0 && (direct_mask & lensed_mask) != 0);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland direct-to-swapchain <-> lensed transitions OK (pixels + same-generation index reuse verified)");
}

static void check_swapchain_growth_clear_fold(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);
    const umber_command red_fill = {
        .kind = UMBER_FILL, .element = 0, .x = 0, .y = 0, .w = 81, .h = 42, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame fr = {.commands = &red_fill, .count = 1, .clear = RGBA(0, 0, 255, 255)};

    /* Steady-state matching extent folds the opaque red fill (including element 0) with zero draws/pixels. */
    bool done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(rec->draws == 0 && rec->instances == 0 && rec->kind_instances[UMBER_STAT_FILL] == 0 &&
           rec->kind_pixels[UMBER_STAT_FILL] == 0);
    assert(rec->element_count == 1 && rec->elements[0].element == 0 && rec->elements[0].commands == 1 &&
           rec->elements[0].instances == 0 && rec->elements[0].pixels == 0);
    uint8_t p[4];
    read_shm_pixel(wl, 40, 20, p);
    assert(p[0] == 255 && p[1] == 0 && p[2] == 0 && p[3] == 255);
    read_shm_pixel(wl, 79, 41, p);
    assert(p[0] == 255 && p[1] == 0 && p[2] == 0 && p[3] == 255);

    /* Surface growth during acquire (81x42 -> 128x64) falls back to blue clear + drawing the 81x42 red fill. */
    assert(umber_target_resize(t, 81, 42));
    forced_extent = (VkExtent2D){128, 64};
    done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    forced_extent = (VkExtent2D){0, 0};
    assert(rec->draws == 1 && rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
    assert(rec->element_count == 1 && rec->elements[0].element == 0 && rec->elements[0].commands == 1 &&
           rec->elements[0].instances == 1 && rec->elements[0].pixels > 0);
    mtx_lock(&wl->lock);
    assert(wl->pixel_w == 128 && wl->pixel_h == 64);
    mtx_unlock(&wl->lock);
    read_shm_pixel(wl, 40, 20, p);
    assert(p[0] == 255 && p[1] == 0 && p[2] == 0 && p[3] == 255);
    read_shm_pixel(wl, 100, 20, p);
    assert(p[0] == 0 && p[1] == 0 && p[2] == 255 && p[3] == 255);

    /* Same swapchain growth on the offscreen/captured path preserves blue outside the 81x42 fill. */
    assert(umber_target_resize(t, 81, 42));
    umber_target_capture(t);
    forced_extent = (VkExtent2D){128, 64};
    done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    forced_extent = (VkExtent2D){0, 0};
    assert(rec->draws == 1 && rec->instances == 1);
    int cw = 0, ch = 0;
    assert(umber_target_captured(t, &cw, &ch) == 1 && cw == 128 && ch == 64);
    uint8_t cap_buf[128 * 64 * 4];
    assert(umber_target_read(t, cap_buf, sizeof cap_buf) == 1);
    assert(memcmp(cap_buf + (20 * 128 + 40) * 4, (uint8_t[]){255, 0, 0, 255}, 4) == 0);
    assert(memcmp(cap_buf + (20 * 128 + 100) * 4, (uint8_t[]){0, 0, 255, 255}, 4) == 0);

    umber_recording(g, 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland swapchain-growth clear folding OK (steady fold + element 0 + resize fallback)");
}

static void check_window_clear_fold_nan_and_saturation(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    char why[256] = "";
    umber_target *fixed = umber_offscreen_target(b, WIDTH, HEIGHT, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    umber_record *frec = calloc(1, sizeof *frec);
    assert(fixed != NULL && rec != NULL && frec != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);

    /* NaN geometry/radii fills must never fold into clear on window targets. */
    umber_command nan_cmds[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = NAN, .h = HEIGHT, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = NAN, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL,
         .x = 0,
         .y = 0,
         .w = WIDTH,
         .h = HEIGHT,
         .radii = {NAN, 0, 0, 0},
         .colour = RGBA(255, 0, 0, 255)},
    };
    for (int k = 0; k < 3; k++) {
        umber_frame nf = {.commands = &nan_cmds[k], .count = 1, .clear = RGBA(0, 0, 255, 255)};
        bool done = false;
        assert(draw_frame(g, t, &win, &nf, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(rec->instances == (k == 2 ? 1u : 0u) && rec->draws == (k == 2 ? 1u : 0u));
        if (k < 2) {
            uint8_t p[4];
            read_shm_pixel(wl, 40, 20, p);
            assert(p[0] == 0 && p[1] == 0 && p[2] == 255 && p[3] == 255);
        }
    }

    /* Extreme finite coordinates and negative radii must never fold on window targets. */
    umber_command extreme_cmds[2] = {
        {.kind = UMBER_FILL, .x = -1e9f, .y = -1e9f, .w = 2e9f, .h = 2e9f, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL,
         .x = 0,
         .y = 0,
         .w = WIDTH,
         .h = HEIGHT,
         .radii = {-16777216.0f, -16777216.0f, -16777216.0f, -16777216.0f},
         .colour = RGBA(255, 0, 0, 255)},
    };
    for (int k = 0; k < 2; k++) {
        umber_frame ef = {.commands = &extreme_cmds[k], .count = 1, .clear = RGBA(0, 0, 255, 255)};
        bool done = false;
        assert(draw_frame(g, t, &win, &ef, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(rec->instances == 1 && rec->draws == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
        if (k == 0) {
            uint8_t p[4];
            read_shm_pixel(wl, 40, 20, p);
            assert(p[0] == 0 && p[1] == 0 && p[2] == 255 && p[3] == 255);
        }
    }

    /* Foldable 80x42 fill + four 2e9x2e9 fills (16e18 px) must report exact unsaturated pixels. */
    umber_command huge[5];
    huge[0] = (umber_command){
        .kind = UMBER_FILL, .element = 5, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(200, 40, 40, 255)};
    for (int i = 1; i < 5; i++) {
        huge[i] = (umber_command){.kind = UMBER_FILL,
                                  .element = 5,
                                  .x = -1e9f,
                                  .y = -1e9f,
                                  .w = 2e9f,
                                  .h = 2e9f,
                                  .colour = RGBA(200, 40, 40, 255)};
    }
    umber_frame hfr = {.commands = huge, .count = 5, .clear = RGBA(0, 0, 0, 255)};
    bool done = false;
    assert(draw_frame(g, t, &win, &hfr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_draw(g, fixed, &hfr, frec) && umber_finish(g, frec));
    assert(rec->instances == 4 && rec->kind_instances[UMBER_STAT_FILL] == 4);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == UINT64_C(16000000000000000000));
    assert(rec->elements[0].instances == 4 && rec->elements[0].pixels == UINT64_C(16000000000000000000));
    assert(rec->kind_pixels[UMBER_STAT_FILL] == frec->kind_pixels[UMBER_STAT_FILL]);
    assert(rec->elements[0].pixels == frec->elements[0].pixels);

    /* Foldable 16384x16384 fill + fills crossing UINT64_MAX only with fill 0 must omit fill 0 without saturation. */
    umber_command sat[7];
    sat[0] = (umber_command){
        .kind = UMBER_FILL, .element = 5, .x = 0, .y = 0, .w = 16384, .h = 16384, .colour = RGBA(200, 40, 40, 255)};
    for (int i = 1; i < 5; i++) {
        sat[i] = huge[i];
    }
    sat[5] = (umber_command){.kind = UMBER_FILL,
                             .element = 5,
                             .x = -1e9f,
                             .y = -611685952.0f,
                             .w = 2e9f,
                             .h = 1223371904.0f,
                             .colour = RGBA(200, 40, 40, 255)};
    sat[6] = (umber_command){
        .kind = UMBER_FILL, .element = 5, .x = 0, .y = 0, .w = 1000000, .h = 265600, .colour = RGBA(200, 40, 40, 255)};
    umber_frame sfr = {.commands = sat, .count = 7, .clear = RGBA(0, 0, 0, 255)};
    done = false;
    assert(draw_frame(g, t, &win, &sfr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_draw(g, fixed, &sfr, frec) && umber_finish(g, frec));
    const uint64_t want_sat = UINT64_C(18446744073602531204);
    assert(rec->instances == 6 && rec->kind_instances[UMBER_STAT_FILL] == 6);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == want_sat && rec->elements[0].pixels == want_sat);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == frec->kind_pixels[UMBER_STAT_FILL]);
    assert(rec->elements[0].pixels == frec->elements[0].pixels);

    umber_recording(g, 0);
    umber_forget_record(g, rec);
    umber_forget_record(g, frec);
    free(rec);
    free(frec);
    umber_target_close(fixed);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland clear-fold NaN rejection and unsaturated pixel accounting OK");
}

typedef struct {
    unsigned calls;
    uint32_t instances;
    uint32_t fill_instances;
    uint32_t elem_instances;
} overlay_probe;

static void record_overlay_probe(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    (void)sink;
    overlay_probe *p = data;
    p->calls++;
    p->instances = view->record->instances;
    p->fill_instances = view->record->kind_instances[UMBER_STAT_FILL];
    p->elem_instances = view->record->element_count > 0 ? view->record->elements[0].instances : 0;
}

static void check_window_clear_fold_overlay_and_skip(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);
    overlay_probe probe = {0};
    assert(umber_overlay(g, record_overlay_probe, &probe));

    /* Ordinary 5x5 fill at (0,0) on 80x42 window: overlay callback and returned record both see 1 instance. */
    const umber_command small_cmd = {
        .kind = UMBER_FILL, .element = 9, .x = 0, .y = 0, .w = 5, .h = 5, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame small_fr = {.commands = &small_cmd, .count = 1, .clear = RGBA(0, 0, 255, 255)};
    bool done = false;
    assert(draw_frame(g, t, &win, &small_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(probe.calls == 1 && probe.instances == 1 && probe.fill_instances == 1 && probe.elem_instances == 1);
    assert(rec->draws == 1 && rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
    assert(rec->element_count == 1 && rec->elements[0].instances == 1 && rec->elements[0].pixels > 0);

    /* Skipped (zero extent) and failed (surface caps error) frames must preserve the planned fill count. */
    const umber_command full81 = {
        .kind = UMBER_FILL, .element = 11, .x = 0, .y = 0, .w = 81, .h = 42, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame fr81 = {.commands = &full81, .count = 1, .clear = RGBA(0, 0, 255, 255)};
    assert(umber_target_resize(t, 81, 42));
    zero_extent = true;
    assert(umber_draw(g, t, &fr81, rec) == 1 && !umber_vulkan_window_presented(t));
    zero_extent = false;
    assert((rec->flags & UMBER_RECORD_SKIPPED) != 0);
    assert(probe.calls == 2 && probe.instances == 1 && probe.fill_instances == 1 && probe.elem_instances == 1);
    assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1 && rec->elements[0].instances == 1 &&
           rec->elements[0].pixels > 0);

    fail_surface_caps = true;
    assert(umber_draw(g, t, &fr81, rec) == 0 && !umber_vulkan_window_presented(t));
    fail_surface_caps = false;
    assert(probe.calls == 3 && probe.instances == 1 && probe.fill_instances == 1 && probe.elem_instances == 1);
    assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1 && rec->elements[0].instances == 1 &&
           rec->elements[0].pixels > 0);

    assert(umber_overlay(g, NULL, NULL));
    umber_recording(g, 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland clear-fold overlay visibility and skipped/failed count preservation OK");
}

static void check_recovered_capture_size_change(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1, .clear = RGBA(0, 0, 255, 255)};
    uint8_t buf[WIDTH * HEIGHT * 4];
    int w = 0, h = 0;

    for (int mode = 0; mode < 3; mode++) {
        assert(umber_target_resize(t, WIDTH, HEIGHT));
        if (mode == 1) {
            assert(umber_vulkan_capture_presented(t) == VK_FORMAT_R8G8B8A8_UNORM);
        } else {
            umber_target_capture(t);
        }
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);

        /* Surface reports swapped 42x80 (identical byte count!) during recovery -> invalidate before acquire. */
        forced_extent = (VkExtent2D){HEIGHT, WIDTH};
        umber_backend_info info_before = {0}, info_after = {0};
        assert(umber_backend_query_info(b, &info_before) == 1);
        lose_device_on_fence_status = true;
        unsigned acquires_before = acquire_calls;
        if (mode == 2) {
            /* umber_target_done() is strictly side-effect-free: no recovery, no replay, capture still pending. */
            assert(umber_target_done(t) == 0 && !lose_device_on_fence_status);
            assert(umber_backend_query_info(b, &info_after) == 1);
            assert(info_after.device_generation == info_before.device_generation);
            assert(info_after.recovered_devices == info_before.recovered_devices);
            assert(acquire_calls == acquires_before);
            assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);
            lose_device_on_fence_status = true;
            assert(umber_target_read(t, buf, sizeof buf) == 0 && !lose_device_on_fence_status);
        } else {
            assert(umber_target_read(t, buf, sizeof buf) == 0 && !lose_device_on_fence_status);
        }
        forced_extent = (VkExtent2D){0, 0};
        assert(acquire_calls == acquires_before);
        assert(umber_target_captured(t, &w, &h) == 0 && w == 0 && h == 0);
        assert(umber_target_done(t) == 0);
        assert(umber_target_read(t, buf, sizeof buf) == 0);
    }

    /* Target remains healthy for subsequent draws after invalidated capture recovery. */
    assert(umber_target_resize(t, WIDTH, HEIGHT));
    bool done = false;
    assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland recovered capture size-change invalidation OK (80x42 -> 42x80)");
}

static void check_recovered_presented_format_change(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1, .clear = RGBA(0, 0, 255, 255)};
    uint8_t buf[WIDTH * HEIGHT * 4];
    int w = 0, h = 0;

    for (int mode = 0; mode < 3; mode++) {
        assert(umber_target_resize(t, WIDTH, HEIGHT));
        assert(umber_vulkan_capture_presented(t) == VK_FORMAT_R8G8B8A8_UNORM);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);

        /* Same 80x42 extent, but recovery changes format RGBA8->BGRA8 (modes 0/1) or drops TRANSFER_SRC (mode 2). */
        force_bgra_only = mode < 2;
        strip_transfer_src = mode == 2;
        umber_backend_info info_before = {0}, info_after = {0};
        assert(umber_backend_query_info(b, &info_before) == 1);
        lose_device_on_fence_status = true;
        unsigned acquires_before = acquire_calls;
        if (mode == 1) {
            /* umber_target_done() is strictly side-effect-free on lost device. */
            assert(umber_target_done(t) == 0 && !lose_device_on_fence_status);
            assert(umber_backend_query_info(b, &info_after) == 1);
            assert(info_after.device_generation == info_before.device_generation);
            assert(info_after.recovered_devices == info_before.recovered_devices);
            assert(acquire_calls == acquires_before);
            assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);
            lose_device_on_fence_status = true;
            assert(umber_target_read(t, buf, sizeof buf) == 0 && !lose_device_on_fence_status);
        } else {
            assert(umber_target_read(t, buf, sizeof buf) == 0 && !lose_device_on_fence_status);
        }
        force_bgra_only = false;
        strip_transfer_src = false;
        assert(acquire_calls == acquires_before);
        assert(umber_target_captured(t, &w, &h) == 0 && w == 0 && h == 0);
        assert(umber_target_done(t) == 0);
        assert(umber_target_read(t, buf, sizeof buf) == 0);
        /* Recover swapchain back to RGBA8 + TRANSFER_SRC before next iteration. */
        assert(umber_target_resize(t, WIDTH + 1, HEIGHT));
        assert(umber_target_resize(t, WIDTH, HEIGHT));
        done = false;
        assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }

    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland recovered presented-capture format/readability invalidation OK (RGBA8 -> BGRA8 / !TRANSFER_SRC)");
}

static void check_live_presented_capture_recovery_format_change(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(255, 0, 0, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1, .clear = RGBA(0, 0, 255, 255)};
    uint8_t buf[WIDTH * HEIGHT * 4];
    int w = 0, h = 0;

    for (int i = 0; i < 2; i++) {
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }

    for (int mode = 0; mode < 2; mode++) {
        assert(umber_vulkan_capture_presented(t) == VK_FORMAT_R8G8B8A8_UNORM);
        force_bgra_only = mode == 0;
        strip_transfer_src = mode == 1;
        lose_device_on_fence_status = true;
        unsigned acquires_before = acquire_calls;
        unsigned copies_before = copy_to_buffer_calls;
        assert(umber_draw(g, t, &red_fr, NULL) == 0);
        force_bgra_only = false;
        strip_transfer_src = false;
        assert(!lose_device_on_fence_status);
        assert(acquire_calls == acquires_before && copy_to_buffer_calls == copies_before);
        assert(strstr(umber_error(g), "format or readability") != NULL);
        assert(umber_target_captured(t, &w, &h) == 0 && w == 0 && h == 0);
        assert(umber_target_done(t) == 0 && umber_target_read(t, buf, sizeof buf) == 0);
        assert(umber_target_resize(t, WIDTH + 1, HEIGHT) && umber_target_resize(t, WIDTH, HEIGHT));
        for (int i = 0; i < 2; i++) {
            bool done = false;
            assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        }
    }

    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland live armed presented-capture recovery format/readability invalidation OK");
}

static void check_unsubmit_rejected_wait_and_reset_fence(wayland *wl, umber_backend *b, umber *g, const char *font,
                                                         const char *cache) {
    /* Part A: Reject both frame submit and cleanup wait submit while vkDeviceWaitIdle succeeds. */
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    bool done = false;
    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

    /* With acquire_fence unconfirmed, vkDeviceWaitIdle succeeding must NOT destroy r->acquired. */
    fail_all_submits = true;
    force_fence_not_ready = true;
    fail_wait_fences = true;
    unsigned sems_before = destroyed_sems_count;
    assert(umber_draw(g, t, &FRAME, NULL) == 0);
    assert(destroyed_sems_count == sems_before);
    fail_all_submits = false;
    force_fence_not_ready = false;
    fail_wait_fences = false;
    /* Once waits succeed again, settle establishes acquire_fence completion, replaces r->acquired, and draws cleanly. */
    for (int i = 0; i < 3; i++) {
        done = false;
        assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }
    assert(destroyed_sems_count > sems_before);

    /* When acquire_fence completes immediately during rejected wait submit, replacement succeeds cleanly. */
    fail_all_submits = true;
    sems_before = destroyed_sems_count;
    assert(umber_draw(g, t, &FRAME, NULL) == 0);
    fail_all_submits = false;
    assert(destroyed_sems_count == sems_before + 1);
    done = false;
    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);

    /* Part B: Failed vkResetFences on 1-frame-in-flight backend must never submit a signaled fence. */
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    const umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .validation = true,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .instance_extensions = extensions,
        .instance_extension_count = sizeof extensions / sizeof *extensions,
        .pipeline_cache_dir = cache,
        .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
    };
    const umber_face face = {.path = font, .weight = 400};
    char why[512] = "";
    umber_backend *b1 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b1 != NULL);
    umber *g1 = umber_open(b1, &face, 1, why, sizeof why);
    assert(g1 != NULL);
    window win1 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t1 = open_target(b1, &win1);
    verify_submit_fences_unsignaled = true;
    done = false;
    assert(draw_frame(g1, t1, &win1, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

    /* Subcase 1: vkResetFences fails inside unsubmit(), vkCreateFence replaces it -> next draw uses unsignaled fence. */
    assert(umber_finish(g1, NULL));
    fail_frame_submits = 2;
    fail_reset_fences = true;
    assert(umber_draw(g1, t1, &FRAME, NULL) == 0);
    fail_frame_submits = 0;
    fail_reset_fences = false;
    done = false;
    assert(draw_frame(g1, t1, &win1, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

    /* Subcase 2: both vkResetFences and vkCreateFence fail inside unsubmit() -> next draw fails without signaled submit. */
    assert(umber_finish(g1, NULL));
    fail_frame_submits = 2;
    fail_reset_fences = true;
    fail_create_fences = true;
    assert(umber_draw(g1, t1, &FRAME, NULL) == 0);
    fail_frame_submits = 0;
    assert(umber_draw(g1, t1, &FRAME, NULL) == 0);
    fail_reset_fences = false;
    fail_create_fences = false;
    done = false;
    assert(draw_frame(g1, t1, &win1, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    verify_submit_fences_unsignaled = false;

    umber_target_close(t1);
    wl_surface_destroy(win1.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    umber_close(g1);
    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b1, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_backend_close(b1);
    puts("Wayland unsubmit rejected-wait semaphore retention and failed vkResetFences guard OK");
}

static void check_retired_swapchain_surface_order(wayland *wl, umber_backend *b, umber *g) {
    if (test_profile == NOTE_10) {
        return;
    }
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    last_present_fence = VK_NULL_HANDLE;
    bool done = false;
    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(last_present_fence != VK_NULL_HANDLE);
    VkFence gen1_fence = last_present_fence;
    VkSwapchainKHR gen1_swapchain = last_created_swapchain;

    /* Hold gen 1's present fence, resize to gen 2, present cleanly, then close target. */
    held_fences[0] = gen1_fence;
    held_fence_count = 1;
    assert(umber_target_resize(t, WIDTH + 2, HEIGHT + 2));
    done = false;
    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(last_created_swapchain != gen1_swapchain);

    unsigned destroyed_before = surfaces_destroyed_count;
    surface_destroyed_with_live_swapchain = 0;
    umber_target_close(t);
    /* Gen 1 is still live, so its VkSurfaceKHR must NOT have been destroyed yet. */
    assert(surface_destroyed_with_live_swapchain == 0);
    assert(surfaces_destroyed_count == destroyed_before);

    /* Release gen 1's fence and draw on another target -> gen 1 destroys first, then its surface. */
    held_fence_count = 0;
    window win2 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t2 = open_target(b, &win2);
    done = false;
    assert(draw_frame(g, t2, &win2, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(surface_destroyed_with_live_swapchain == 0);
    assert(surfaces_destroyed_count == destroyed_before + 1);
    umber_target_close(t2);
    wl_surface_destroy(win2.surface);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland retired swapchain-generation surface destruction order OK");
}

static void check_unconfirmed_teardown_keeps_handles(const char *font, const char *cache) {
    for (int scenario = 0; scenario < 4; scenario++) {
        if ((scenario == 2 && test_profile == NOTE_10) || (scenario == 3 && test_profile != NOTE_10)) {
            continue;
        }
        pid_t pid = fork();
        assert(pid >= 0);
        if (pid == 0) {
            wayland wl = {0};
            wayland_open(&wl);
            const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
            const umber_vulkan_options opts = {
                .frames_in_flight = 2,
                .validation = true,
                .cpu = test_profile == NATIVE,
                .cpu_lenses = true,
                .instance_extensions = extensions,
                .instance_extension_count = sizeof extensions / sizeof *extensions,
                .pipeline_cache_dir = cache,
                .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
            };
            const umber_face face = {.path = font, .weight = 400};
            char why[512] = "";
            if (test_profile == NATIVE) {
                assert(umber_vulkan_load(why, sizeof why));
            }
            umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
            assert(b != NULL);
            umber *g = umber_open(b, &face, 1, why, sizeof why);
            assert(g != NULL);
            window win = {wl.display, wl_compositor_create_surface(wl.compositor)};
            umber_target *t = open_target(b, &win);
            bool done = false;
            assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);

            if (scenario == 2) {
                /* Persistent OOM on gen 1 present fence through target + backend close must never destroy surface. */
                VkFence gen1_fence = last_present_fence;
                VkSwapchainKHR gen1_swap = last_created_swapchain;
                held_fences[0] = gen1_fence;
                held_fence_count = 1;
                last_cleanup_fence = gen1_fence;
                tracked_swapchain = gen1_swap;
                assert(umber_target_resize(t, WIDTH + 2, HEIGHT + 2));
                done = false;
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
                destroyed_unconfirmed = 0;
                surface_destroyed_with_live_swapchain = 0;
                track_unconfirmed_destroys = true;
                umber_target_close(t);
                assert(destroyed_unconfirmed == 0 && surface_destroyed_with_live_swapchain == 0);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                assert(destroyed_unconfirmed == 0 && surface_destroyed_with_live_swapchain == 0);
                _exit(0);
            }

            if (scenario == 3) {
                /* Note 10+ (present_fences=off): make_swapchain() retirement OOM abandons before acquire. */
                assert(umber_target_resize(t, WIDTH + 2, HEIGHT + 2));
                fail_wait_idle = true;
                unsigned acquires_before = acquire_calls;
                assert(umber_draw(g, t, &FRAME, NULL) == 0);
                assert(umber_backend_lost(b) == 1);
                assert(acquire_calls == acquires_before);
                assert(umber_draw(g, t, &FRAME, NULL) == 0);
                assert(acquire_calls == acquires_before);
                umber_target_close(t);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                _exit(0);
            }

            /* Accepted cleanup wait submit, followed by persistently failing idle/status/wait checks. */
            last_cleanup_fence = VK_NULL_HANDLE;
            last_cleanup_sem = VK_NULL_HANDLE;
            last_acquire_fence = VK_NULL_HANDLE;
            last_acquire_sem = VK_NULL_HANDLE;
            fail_frame_submits = 2;
            fail_wait_idle = true;
            assert(umber_draw(g, t, &FRAME, NULL) == 0);
            fail_frame_submits = 0;
            assert(last_cleanup_fence != VK_NULL_HANDLE && last_cleanup_sem != VK_NULL_HANDLE &&
                   last_acquire_fence != VK_NULL_HANDLE);
            tracked_swapchain = last_created_swapchain;

            force_fence_not_ready = true;
            fail_wait_fences = true;
            destroyed_unconfirmed = 0;
            surface_destroyed_with_live_swapchain = 0;
            track_unconfirmed_destroys = true;

            if (scenario == 1) {
                /* Trigger non-DEVICE_LOST recover() via first-use punch pipeline failure -> must not release target. */
                const umber_command punch = {.kind = UMBER_PUNCH, .x = 4, .y = 4, .w = 10, .h = 10};
                const umber_frame pfr = {.commands = &punch, .count = 1};
                fail_create_pipelines = true;
                assert(umber_draw(g, t, &pfr, NULL) == 0);
                fail_create_pipelines = false;
                assert(umber_backend_lost(b) == 1);
                assert(destroyed_unconfirmed == 0 && surface_destroyed_with_live_swapchain == 0);
            }

            umber_target_close(t);
            assert(destroyed_unconfirmed == 0 && surface_destroyed_with_live_swapchain == 0);
            umber_close(g);
            uint32_t errs = 0, warns = 0;
            umber_vulkan_validation(b, &errs, &warns);
            assert(errs == 0 && warns == 0);
            umber_backend_close(b);
            assert(destroyed_unconfirmed == 0 && surface_destroyed_with_live_swapchain == 0);
            track_unconfirmed_destroys = false;
            _exit(0);
        }
        int status = 0;
        assert(waitpid(pid, &status, 0) == pid);
        assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    puts("Wayland unconfirmed teardown and recover() guard preserve active handles OK");
}

#ifdef UMBER_TEST_WRAP_REALLOC
static void check_realloc_oom_teardown_guards(const char *font, const char *cache) {
    for (int scenario = 0; scenario < 5; scenario++) {
        pid_t pid = fork();
        assert(pid >= 0);
        if (pid == 0) {
            if (scenario == 2) {
                test_profile = NOTE_10;
            }
            wayland wl = {0};
            wayland_open(&wl);
            const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
            const umber_vulkan_options opts = {
                .frames_in_flight = 2,
                .validation = true,
                .cpu = test_profile == NATIVE,
                .cpu_lenses = true,
                .instance_extensions = extensions,
                .instance_extension_count = sizeof extensions / sizeof *extensions,
                .pipeline_cache_dir = cache,
                .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
            };
            const umber_face face = {.path = font, .weight = 400};
            char why[512] = "";
            if (test_profile == NATIVE) {
                assert(umber_vulkan_load(why, sizeof why));
            }
            umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
            assert(b != NULL);
            umber *g = umber_open(b, &face, 1, why, sizeof why);
            assert(g != NULL);
            window win = {wl.display, wl_compositor_create_surface(wl.compositor)};
            umber_target *t = open_target(b, &win);
            bool done = false;

            if (scenario == 0) {
                /* Scenario 0: retire_both() realloc OOM + vkDeviceWaitIdle OOM must not destroy target image/readback. */
                umber_target_capture(t);
                present_out_of_date = true;
                assert(umber_draw(g, t, &FRAME, NULL) == 1 && !present_out_of_date);
                /* Stale swapchain rebuild pre-warms v->presented while v->retired stays capacity 0. */
                done = false;
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);

                fail_frame_submits = 2;
                fail_wait_idle = true;
                assert(umber_draw(g, t, &FRAME, NULL) == 0);
                fail_frame_submits = 0;

                force_fence_not_ready = true;
                fail_wait_fences = true;
                destroyed_unconfirmed = 0;
                destroyed_images_buffers = 0;
                realloc_failures = 0;
                track_unconfirmed_destroys = true;
                fail_all_realloc = true;
                umber_target_close(t);
                fail_all_realloc = false;
                assert(realloc_failures >= 1);
                assert(destroyed_images_buffers == 0 && destroyed_unconfirmed == 0);
                assert(umber_backend_lost(b) == 1);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                assert(destroyed_images_buffers == 0 && destroyed_unconfirmed == 0);
                _exit(0);
            }

            if (scenario == 2) {
                /* Scenario 2: legacy rebuild abandons old gen; later close with working idle + realloc OOM skips spare drop. */
                window extra_win[7] = {0};
                umber_target *extra_t[7] = {0};
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
                for (int i = 0; i < 7; i++) {
                    extra_win[i] = (window){wl.display, wl_compositor_create_surface(wl.compositor)};
                    extra_t[i] = open_target(b, &extra_win[i]);
                    done = false;
                    assert(draw_frame(g, extra_t[i], &extra_win[i], &FRAME, NULL, &done) &&
                           wl_display_roundtrip(wl.display) >= 0 && done);
                }
                assert(umber_target_resize(t, WIDTH + 2, HEIGHT + 2));
                fail_wait_idle = true;
                assert(umber_draw(g, t, &FRAME, NULL) == 0 && umber_backend_lost(b) == 1);
                fail_wait_idle = false;
                surfaces_destroyed_count = 0;
                surface_destroyed_with_live_swapchain = 0;
                realloc_failures = 0;
                fail_all_realloc = true;
                for (int i = 0; i < 7; i++) {
                    umber_target_close(extra_t[i]);
                }
                umber_target_close(t);
                fail_all_realloc = false;
                assert(realloc_failures >= 1);
                assert(surfaces_destroyed_count == 0 && surface_destroyed_with_live_swapchain == 0);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                assert(surfaces_destroyed_count == 0 && surface_destroyed_with_live_swapchain == 0);
                _exit(0);
            }

            if (scenario == 3) {
                /* Scenario 3: present_fence() retirement abandonment must abort before vkQueuePresentKHR. */
                held_fence_count = 0;
                for (int gen = 0; gen < 8; gen++) {
                    done = false;
                    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 &&
                           done);
                    held_fences[held_fence_count++] = last_present_fence;
                    assert(umber_target_resize(t, WIDTH + gen + 1, HEIGHT));
                }
                done = false;
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
                held_fences[held_fence_count++] = last_present_fence;
                bool aborted = false;
                for (int step = 0; step < 8 && !aborted; step++) {
                    unsigned presents_before = present_calls;
                    realloc_failures = 0;
                    fail_all_realloc = true;
                    int ok = umber_draw(g, t, &FRAME, NULL);
                    fail_all_realloc = false;
                    if (!ok) {
                        assert(realloc_failures >= 1 && present_calls == presents_before && umber_backend_lost(b) == 1);
                        aborted = true;
                    } else {
                        assert(wl_display_roundtrip(wl.display) >= 0);
                    }
                }
                assert(aborted);
                umber_target_close(t);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                _exit(0);
            }

            if (scenario == 4) {
                /* Scenario 4: make_target_image() aborts and keeps size when retire() abandons on realloc+idle OOM. */
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
                fail_frame_submits = 2;
                fail_wait_idle = true;
                assert(umber_draw(g, t, &FRAME, NULL) == 0);
                fail_frame_submits = 0;

                destroyed_images_buffers = 0;
                realloc_failures = 0;
                track_unconfirmed_destroys = true;
                fail_all_realloc = true;
                assert(umber_target_resize(t, WIDTH + 10, HEIGHT + 10) == 0);
                fail_all_realloc = false;
                assert(realloc_failures >= 1 && destroyed_images_buffers == 0 && umber_backend_lost(b) == 1);
                int tw = 0, th = 0;
                umber_target_size(t, &tw, &th);
                assert(tw == WIDTH && th == HEIGHT);
                umber_target_close(t);
                umber_close(g);
                uint32_t errs = 0, warns = 0;
                umber_vulkan_validation(b, &errs, &warns);
                assert(errs == 0 && warns == 0);
                umber_backend_close(b);
                _exit(0);
            }

            /* Scenario 1: full v->presented (8 held gens) + realloc OOM + held gen 9 -> spare must NOT hand surface to older gen. */
            held_fence_count = 0;
            for (int gen = 0; gen < 8; gen++) {
                done = false;
                assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
                assert(last_present_fence != VK_NULL_HANDLE);
                held_fences[held_fence_count++] = last_present_fence;
                assert(umber_target_resize(t, WIDTH + gen + 1, HEIGHT));
            }
            done = false;
            assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl.display) >= 0 && done);
            assert(last_present_fence != VK_NULL_HANDLE);
            VkFence gen9_fence = last_present_fence;
            held_fences[held_fence_count++] = gen9_fence;

            surfaces_destroyed_count = 0;
            surface_destroyed_with_live_swapchain = 0;
            realloc_failures = 0;
            fail_all_realloc = true;
            umber_target_close(t);
            fail_all_realloc = false;
            assert(realloc_failures >= 1);
            assert(surfaces_destroyed_count == 0 && surface_destroyed_with_live_swapchain == 0);
            assert(umber_backend_lost(b) == 1);

            /* Release gen 1..8 fences while keeping gen 9 held -> surface must STILL never be destroyed. */
            held_fences[0] = gen9_fence;
            held_fence_count = 1;
            umber_close(g);
            uint32_t errs = 0, warns = 0;
            umber_vulkan_validation(b, &errs, &warns);
            assert(errs == 0 && warns == 0);
            umber_backend_close(b);
            assert(surfaces_destroyed_count == 0 && surface_destroyed_with_live_swapchain == 0);
            _exit(0);
        }
        int status = 0;
        assert(waitpid(pid, &status, 0) == pid);
        assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    puts("Wayland realloc-OOM retire_both, spare-surface, present_fence and resize abandonment guards OK");
}
#endif

static void check_unsubmit_failed_wait_keeps_semaphore(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    bool done = false;
    assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

    /* Fail frame submit to enter unsubmit(), allow wait submit to succeed, fail vkDeviceWaitIdle. */
    fail_frame_submits = 2;
    fail_wait_idle = true;
    destroy_sem_while_wait_failed = 0;
    assert(umber_draw(g, t, &FRAME, NULL) == 0);
    assert(destroy_sem_while_wait_failed == 0);
    fail_wait_idle = false;
    fail_frame_submits = 0;

    /* Subsequent frames settle the unsubmit fence, reuse the kept semaphore, and present cleanly. */
    for (int i = 0; i < 3; i++) {
        done = false;
        assert(draw_frame(g, t, &win, &FRAME, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }
    uint8_t fill_px[4];
    read_shm_pixel(wl, 30, 14, fill_px);
    assert(fill_px[0] == 110 && fill_px[1] == 40 && fill_px[2] == 20 && fill_px[3] == 128);

    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland unsubmit failed vkDeviceWaitIdle keeps semaphore alive OK");
}

static void check_direct_capture_bookkeeping(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    assert(strstr(umber_vulkan_describe_target(t), "format=37 ") != NULL);
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(220, 20, 30, 255)};
    const umber_command green_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(20, 220, 30, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1};
    const umber_frame green_fr = {.commands = &green_cmd, .count = 1};
    uint8_t buf[WIDTH * HEIGHT * 4];
    int w = 0, h = 0;

    for (int mode = 0; mode < 2; mode++) {
        if (mode == 0) {
            umber_target_capture(t);
        } else {
            assert(umber_vulkan_capture_presented(t) == VK_FORMAT_R8G8B8A8_UNORM);
        }
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);
        assert(umber_target_read(t, buf, sizeof buf) == 1);
        const uint8_t *rp = buf + (20 * WIDTH + 40) * 4;
        assert(rp[0] == 220 && rp[1] == 20 && rp[2] == 30 && rp[3] == 255);

        /* Uncaptured direct frame clears capture state identically to uncaptured offscreen frames. */
        unsigned blits = blit_calls;
        done = false;
        assert(draw_frame(g, t, &win, &green_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(blit_calls == blits);
        uint8_t gp[4];
        read_shm_pixel(wl, 40, 20, gp);
        assert(gp[0] == 20 && gp[1] == 220 && gp[2] == 30 && gp[3] == 255);
        assert(umber_target_captured(t, &w, &h) == 0 && w == 0 && h == 0);
        assert(umber_target_done(t) == 0);
        assert(umber_target_read(t, buf, sizeof buf) == 0);
    }

    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland direct-frame capture bookkeeping OK");
}

static void zero_validation(umber_backend *b) {
    uint32_t errors, warnings;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
}

static void check_window_extent_limits(wayland *wl, const char *font, const char *cache) {
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    const umber_face face = {.path = font, .weight = 400};
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(220, 20, 30, 255)};
    const umber_command green_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(20, 220, 30, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1};
    const umber_frame green_fr = {.commands = &green_cmd, .count = 1};
    char why[512] = "";
    int w = 0, h = 0;
    uint8_t pixel[4];

    /* 1. Window open resolves surface extent before validating fallback width against device limits. */
    const umber_vulkan_options lim_opts = {
        .frames_in_flight = 1,
        .validation = true,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .instance_extensions = extensions,
        .instance_extension_count = sizeof extensions / sizeof *extensions,
        .pipeline_cache_dir = cache,
        .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
    };
    test_max_viewport[0] = 4096u;
    umber_backend *lb = umber_vulkan_open(&lim_opts, why, sizeof why);
    test_max_viewport[0] = 0;
    assert(lb != NULL);
    umber *lg = umber_open(lb, &face, 1, why, sizeof why);
    assert(lg != NULL);

    window win1 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_window_options wopts = {
        .width = 5000,
        .height = HEIGHT,
        .transparent = true,
        .vsync = false,
        .make_surface = make_surface,
        .surface_context = &win1,
    };
    forced_extent = (VkExtent2D){WIDTH, HEIGHT};
    umber_target *t = umber_window_target(lb, make_surface(&win1, umber_vulkan_instance(lb)), &wopts, why, sizeof why);
    assert(t != NULL);
    umber_target_size(t, &w, &h);
    assert(w == WIDTH && h == HEIGHT);
    bool done = false;
    assert(draw_frame(lg, t, &win1, &red_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    read_shm_pixel(wl, 40, 20, pixel);
    assert(pixel[0] == 220 && pixel[1] == 20 && pixel[2] == 30 && pixel[3] == 255);
    umber_target_close(t);
    wl_surface_destroy(win1.surface);

    /* 2. Zero-extent open with INT_MAX fallback and armed capture skips cleanly, then captures once non-zero. */
    window win2 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    wopts.width = INT_MAX;
    wopts.height = INT_MAX;
    wopts.surface_context = &win2;
    forced_extent = (VkExtent2D){0, 0};
    zero_extent = true;
    t = umber_window_target(lb, make_surface(&win2, umber_vulkan_instance(lb)), &wopts, why, sizeof why);
    assert(t != NULL);
    umber_target_capture(t);
    assert(umber_draw(lg, t, &red_fr, NULL) == 1 && !umber_vulkan_window_presented(t));
    assert(!umber_target_captured(t, &w, &h));
    zero_extent = false;
    forced_extent = (VkExtent2D){WIDTH, HEIGHT};
    done = false;
    assert(draw_frame(lg, t, &win2, &green_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    umber_target_size(t, &w, &h);
    assert(w == WIDTH && h == HEIGHT);
    assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);
    uint8_t cap[WIDTH * HEIGHT * 4];
    assert(umber_target_read(t, cap, sizeof cap) == 1);
    const uint8_t *cp = cap + (20 * WIDTH + 40) * 4;
    assert(cp[0] == 20 && cp[1] == 220 && cp[2] == 30 && cp[3] == 255);
    read_shm_pixel(wl, 40, 20, pixel);
    assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
    umber_target_close(t);
    wl_surface_destroy(win2.surface);

    /* 2b. Undefined currentExtent with zero maxImageExtent clamps to zero cleanly (both axes and each axis). */
    for (int axis = 0; axis < 3; axis++) {
        window win_zm = {wl->display, wl_compositor_create_surface(wl->compositor)};
        wopts.width = INT_MAX;
        wopts.height = INT_MAX;
        wopts.surface_context = &win_zm;
        forced_extent = (VkExtent2D){0, 0};
        zero_max_axis = axis;
        zero_max_extent = true;
        t = umber_window_target(lb, make_surface(&win_zm, umber_vulkan_instance(lb)), &wopts, why, sizeof why);
        assert(t != NULL);
        umber_target_capture(t);
        assert(umber_draw(lg, t, &red_fr, NULL) == 1 && !umber_vulkan_window_presented(t));
        assert(!umber_target_captured(t, &w, &h));
        zero_max_extent = false;
        forced_extent = (VkExtent2D){WIDTH, HEIGHT};
        done = false;
        assert(draw_frame(lg, t, &win_zm, &green_fr, NULL, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_target_captured(t, &w, &h) == 1 && w == WIDTH && h == HEIGHT);
        assert(umber_target_read(t, cap, sizeof cap) == 1);
        assert(cp[0] == 20 && cp[1] == 220 && cp[2] == 30 && cp[3] == 255);
        umber_target_close(t);
        wl_surface_destroy(win_zm.surface);
    }
    wopts.height = HEIGHT;

    /* 3. Resolved surface extent exceeding device limit is rejected cleanly with no leak. */
    window win3 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    wopts.width = WIDTH;
    wopts.surface_context = &win3;
    forced_extent = (VkExtent2D){5000, HEIGHT};
    why[0] = '\0';
    assert(umber_window_target(lb, make_surface(&win3, umber_vulkan_instance(lb)), &wopts, why, sizeof why) == NULL);
    assert(strstr(why, "exceeds render extent limits") != NULL);
    forced_extent = (VkExtent2D){0, 0};
    wl_surface_destroy(win3.surface);
    umber_close(lg);
    zero_validation(lb);
    umber_backend_close(lb);

    /* 4. Window recovery resolves current surface extent before validating cached oversized width. */
    umber_backend *rb = umber_vulkan_open(&lim_opts, why, sizeof why);
    assert(rb != NULL);
    umber *rg = umber_open(rb, &face, 1, why, sizeof why);
    assert(rg != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    window win4 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    t = open_target(rb, &win4);
    done = false;
    assert(draw_frame(rg, t, &win4, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_target_resize(t, 5000, HEIGHT) == 1);
    umber_target_size(t, &w, &h);
    assert(w == 5000 && h == HEIGHT);
    test_max_viewport[0] = 4096u;
    forced_extent = (VkExtent2D){WIDTH, HEIGHT};
    lose_device_on_fence_status = true;
    done = false;
    assert(draw_frame(rg, t, &win4, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    test_max_viewport[0] = 0;
    forced_extent = (VkExtent2D){0, 0};
    assert(!lose_device_on_fence_status && !umber_backend_lost(rb) && rec->recovered_devices >= 1);
    umber_target_size(t, &w, &h);
    assert(w == WIDTH && h == HEIGHT);
    read_shm_pixel(wl, 40, 20, pixel);
    assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
    umber_forget_record(rg, rec);
    umber_target_close(t);
    umber_close(rg);
    zero_validation(rb);
    umber_backend_close(rb);
    wl_surface_destroy(win4.surface);

    /* 5. Window recovery rejects a resolved surface extent that still exceeds replacement limits. */
    umber_backend *rb2 = umber_vulkan_open(&lim_opts, why, sizeof why);
    assert(rb2 != NULL);
    umber *rg2 = umber_open(rb2, &face, 1, why, sizeof why);
    assert(rg2 != NULL);
    window win5 = {wl->display, wl_compositor_create_surface(wl->compositor)};
    t = open_target(rb2, &win5);
    done = false;
    assert(draw_frame(rg2, t, &win5, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    test_max_viewport[0] = 4096u;
    forced_extent = (VkExtent2D){5000, HEIGHT};
    lose_device_on_fence_status = true;
    assert(umber_draw(rg2, t, &green_fr, rec) == 0);
    test_max_viewport[0] = 0;
    forced_extent = (VkExtent2D){0, 0};
    assert(!lose_device_on_fence_status && umber_backend_lost(rb2) == 1);
    assert(strstr(umber_error(rg2), "exceeds render extent limits") != NULL);
    umber_forget_record(rg2, rec);
    umber_target_close(t);
    umber_close(rg2);
    zero_validation(rb2);
    umber_backend_close(rb2);
    wl_surface_destroy(win5.surface);

    /* 6. Multi-GPU recovery with a live window selects GPU B (8192) when GPU A (4096) fails extent or present. */
    {
        const umber_vulkan_options multi_opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = true,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        test_max_viewport[0] = 8192u;
        umber_backend *mb = umber_vulkan_open(&multi_opts, why, sizeof why);
        assert(mb != NULL);
        umber *mg = umber_open(mb, &face, 1, why, sizeof why);
        assert(mg != NULL);
        window win6 = {wl->display, wl_compositor_create_surface(wl->compositor)};
        t = open_target(mb, &win6);
        done = false;
        assert(draw_frame(mg, t, &win6, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        static const test_fake_device SMALL_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             4096u, true, true, false, false, false},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = SMALL_GPU_AND_CPU;
        test_fake_device_count = 2;
        forced_extent = (VkExtent2D){5000, HEIGHT};
        lose_device_on_fence_status = true;
        const umber_command wide_cmd = {
            .kind = UMBER_FILL, .x = 0, .y = 0, .w = 5000, .h = HEIGHT, .colour = RGBA(20, 220, 30, 255)};
        const umber_frame wide_fr = {.commands = &wide_cmd, .count = 1};
        umber_target_capture(t);
        done = false;
        assert(draw_frame(mg, t, &win6, &wide_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);
        umber_target_size(t, &w, &h);
        assert(w == 5000 && h == HEIGHT);
        size_t wide_bytes = (size_t)5000 * HEIGHT * 4;
        uint8_t *wide_cap = calloc(wide_bytes, 1);
        assert(wide_cap != NULL && umber_target_read(t, wide_cap, wide_bytes) == 1);
        const uint8_t *wp = wide_cap + ((size_t)20 * 5000 + 4990) * 4;
        assert(wp[0] == 20 && wp[1] == 220 && wp[2] == 30 && wp[3] == 255);
        free(wide_cap);
        read_shm_pixel(wl, 4990, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        /* Also skip GPU A when it cannot present to the live window's surface. */
        static const test_fake_device NOPRESENT_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             16384u, true, false, false, false, false},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = NOPRESENT_GPU_AND_CPU;
        forced_extent = (VkExtent2D){WIDTH, HEIGHT};
        done = false;
        assert(draw_frame(mg, t, &win6, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(mg, t, &win6, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 2 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);

        /* Also skip GPU A when its surface lacks VK_IMAGE_USAGE_TRANSFER_DST_BIT. */
        static const test_fake_device NO_TRANSFER_DST_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             16384u, true, true, true, false, false},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = NO_TRANSFER_DST_GPU_AND_CPU;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(mg, t, &win6, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 3 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);

        /* Also skip GPU A when its surface advertises TRANSFER_DST but its selected format lacks BLIT_DST. */
        static const test_fake_device NO_BLIT_DST_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             16384u, true, true, false, true, false},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = NO_BLIT_DST_GPU_AND_CPU;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(mg, t, &win6, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 4 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        /* If GPU A loses BLIT_DST after candidate filtering before restore_targets, recovery falls through to GPU B. */
        static const test_fake_device MID_BLIT_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             16384u, true, true, false, false, true},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = MID_BLIT_GPU_AND_CPU;
        strip_blit_on_open_device = MID_BLIT_GPU_AND_CPU[0].handle;
        blit_strip_device_opens = 0;
        test_strip_blit_dst_device = VK_NULL_HANDLE;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(mg, t, &win6, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        test_on_create_device = NULL;
        strip_blit_on_open_device = VK_NULL_HANDLE;
        test_strip_blit_dst_device = VK_NULL_HANDLE;
        assert(blit_strip_device_opens == 1);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 5 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 220 && pixel[1] == 20 && pixel[2] == 30 && pixel[3] == 255);

        /* If GPU A passes selection (4000 <= 4096) then window grows to 5000 before restore_targets, try GPU B. */
        static const test_fake_device GROWING_GPU_AND_CPU[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             4096u, true, true, false, false, true},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
             true, false, false, false},
        };
        test_fake_devices = GROWING_GPU_AND_CPU;
        forced_extent = (VkExtent2D){4000, HEIGHT};
        grow_on_open_device = GROWING_GPU_AND_CPU[0].handle;
        grow_to_extent = (VkExtent2D){5000, HEIGHT};
        grow_device_opens = 0;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(mg, t, &win6, &wide_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        test_on_create_device = NULL;
        grow_on_open_device = VK_NULL_HANDLE;
        assert(grow_device_opens == 1);
        assert(!lose_device_on_fence_status && !umber_backend_lost(mb));
        assert(rec->recovered_devices == 6 && rec->recovered_cpu == 0 && umber_vulkan_retried(mb) == NULL);
        umber_target_size(t, &w, &h);
        assert(w == 5000 && h == HEIGHT);
        read_shm_pixel(wl, 4990, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        test_fake_devices = NULL;
        test_fake_device_count = 0;
        test_real_device_type = 0;
        test_max_viewport[0] = 0;
        forced_extent = (VkExtent2D){0, 0};
        umber_forget_record(mg, rec);
        umber_target_close(t);
        umber_close(mg);
        zero_validation(mb);
        umber_backend_close(mb);
        wl_surface_destroy(win6.surface);
    }

    /* 7. Surface loss discovered during device recovery without make_surface reports a non-empty error. */
    {
        umber_backend *sb = umber_vulkan_open(&lim_opts, why, sizeof why);
        assert(sb != NULL);
        umber *sg = umber_open(sb, &face, 1, why, sizeof why);
        assert(sg != NULL);
        window win7 = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_window_options no_remake = {
            .width = WIDTH,
            .height = HEIGHT,
            .transparent = true,
            .vsync = false,
            .make_surface = NULL,
            .surface_context = NULL,
        };
        t = umber_window_target(sb, make_surface(&win7, umber_vulkan_instance(sb)), &no_remake, why, sizeof why);
        assert(t != NULL);
        done = false;
        assert(draw_frame(sg, t, &win7, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        lose_device_on_fence_status = true;
        lose_surface_on_caps = true;
        assert(umber_draw(sg, t, &green_fr, rec) == 0);
        lose_surface_on_caps = false;
        assert(!lose_device_on_fence_status && !umber_backend_lost(sb));
        assert(umber_vulkan_surface_lost(t) == 1);
        assert(umber_error(sg)[0] != '\0' && strstr(umber_error(sg), "surface was lost") != NULL);
        umber_forget_record(sg, rec);
        umber_target_close(t);
        umber_close(sg);
        zero_validation(sb);
        umber_backend_close(sb);
        wl_surface_destroy(win7.surface);
    }

    /* 8. Recovery picks graphics family 1 when family 0 cannot present to window 2 while family 1 presents to both. */
    {
        const umber_vulkan_options q_opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = true,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
        umber_backend *qb = umber_vulkan_open(&q_opts, why, sizeof why);
        assert(qb != NULL);
        umber *qg = umber_open(qb, &face, 1, why, sizeof why);
        assert(qg != NULL);
        window win_a = {wl->display, wl_compositor_create_surface(wl->compositor)};
        window win_b = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_window_options qwo = {
            .width = WIDTH,
            .height = HEIGHT,
            .transparent = true,
            .vsync = false,
            .make_surface = make_surface,
            .surface_context = &win_a,
        };
        umber_target *ta =
            umber_window_target(qb, make_surface(&win_a, umber_vulkan_instance(qb)), &qwo, why, sizeof why);
        qwo.surface_context = &win_b;
        VkSurfaceKHR surf_b = make_surface(&win_b, umber_vulkan_instance(qb));
        umber_target *tb = umber_window_target(qb, surf_b, &qwo, why, sizeof why);
        assert(ta != NULL && tb != NULL);
        done = false;
        assert(draw_frame(qg, ta, &win_a, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        done = false;
        assert(draw_frame(qg, tb, &win_b, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        test_extra_graphics_families = 1;
        reject_family0_surface = surf_b;
        reject_families_below = 1;
        test_last_device_queue_family = UINT32_MAX;
        last_cmd_pool_queue_family = UINT32_MAX;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(qg, ta, &win_a, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(qb));
        assert(test_last_device_queue_family == 1 && last_cmd_pool_queue_family == 1);
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0 && umber_vulkan_retried(qb) == NULL);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
        done = false;
        assert(draw_frame(qg, tb, &win_b, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 220 && pixel[1] == 20 && pixel[2] == 30 && pixel[3] == 255);

        /* Also pick graphics family 16 (beyond 16-entry stacks) when families 0..15 cannot present to window 2. */
        test_extra_graphics_families = 16;
        reject_families_below = 16;
        test_last_device_queue_family = UINT32_MAX;
        last_cmd_pool_queue_family = UINT32_MAX;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(qg, ta, &win_a, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(qb));
        assert(test_last_device_queue_family == 16 && last_cmd_pool_queue_family == 16);
        assert(rec->recovered_devices == 2 && rec->recovered_cpu == 0 && umber_vulkan_retried(qb) == NULL);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        reject_family0_surface = VK_NULL_HANDLE;
        reject_families_below = 0;
        test_extra_graphics_families = 0;
        test_real_device_type = 0;
        umber_forget_record(qg, rec);
        umber_target_close(tb);
        umber_target_close(ta);
        umber_close(qg);
        zero_validation(qb);
        umber_backend_close(qb);
        wl_surface_destroy(win_b.surface);
        wl_surface_destroy(win_a.surface);
    }

    /* 9. A zero-area window whose caps omit TRANSFER_DST must not block recovery of another live target. */
    {
        umber_backend *zb = umber_vulkan_open(&lim_opts, why, sizeof why);
        assert(zb != NULL);
        umber *zg = umber_open(zb, &face, 1, why, sizeof why);
        assert(zg != NULL);
        window win_live = {wl->display, wl_compositor_create_surface(wl->compositor)};
        window win_zero = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_window_options zwo = {
            .width = WIDTH,
            .height = HEIGHT,
            .transparent = true,
            .vsync = false,
            .make_surface = make_surface,
            .surface_context = &win_live,
        };
        umber_target *t_live =
            umber_window_target(zb, make_surface(&win_live, umber_vulkan_instance(zb)), &zwo, why, sizeof why);
        zwo.surface_context = &win_zero;
        VkSurfaceKHR surf_zero = make_surface(&win_zero, umber_vulkan_instance(zb));
        umber_target *t_zero = umber_window_target(zb, surf_zero, &zwo, why, sizeof why);
        assert(t_live != NULL && t_zero != NULL);
        done = false;
        assert(draw_frame(zg, t_live, &win_live, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);

        zero_no_transfer_dst_surface = surf_zero;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(zg, t_live, &win_live, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(zb));
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
        assert(umber_draw(zg, t_zero, &red_fr, rec) == 1 && !umber_vulkan_window_presented(t_zero));

        zero_no_transfer_dst_surface = VK_NULL_HANDLE;
        done = false;
        assert(draw_frame(zg, t_zero, &win_zero, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 220 && pixel[1] == 20 && pixel[2] == 30 && pixel[3] == 255);

        umber_forget_record(zg, rec);
        umber_target_close(t_zero);
        umber_target_close(t_live);
        umber_close(zg);
        zero_validation(zb);
        umber_backend_close(zb);
        wl_surface_destroy(win_zero.surface);
        wl_surface_destroy(win_live.surface);
    }

    free(rec);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland window extent limit creation and recovery OK");
}

static VKAPI_ATTR void VKAPI_CALL cand_a_get_physical_device_properties(VkPhysicalDevice d,
                                                                        VkPhysicalDeviceProperties *props) {
    vkGetPhysicalDeviceProperties(d, props);
    if (cand_a_max_image_dim != 0 && d == cand_a_physical) {
        props->limits.maxImageDimension2D = cand_a_max_image_dim;
    }
}

static PFN_vkVoidFunction VKAPI_CALL active_window_vk_proc(VkInstance instance, const char *name) {
    if (strcmp(name, "vkGetPhysicalDeviceProperties") == 0) {
        return (PFN_vkVoidFunction)cand_a_get_physical_device_properties;
    }
    return test_vk_proc(instance, name);
}

typedef struct {
    window win;
    unsigned calls;
} counted_window;

static VkSurfaceKHR make_counted_surface(void *data, VkInstance instance) {
    counted_window *cw = data;
    cw->calls++;
    return make_surface(&cw->win, instance);
}

static void invalid_replan_overlay(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    bool *armed = data;
    if (!*armed || view->record == NULL || view->record->recovered_devices == 0) {
        return;
    }
    umber_command *cmd = umber_overlay_command(sink);
    if (cmd != NULL) {
        *cmd = (umber_command){.kind = UMBER_TEXT, .text = "x", .length = 1, .p = {NAN, 400}};
    }
}

static void assert_sibling_green(umber *g, umber_target *other, const umber_frame *green_fr, umber_record *rec) {
    uint8_t small[13 * 17 * 4];
    memset(small, 0, sizeof small);
    umber_target_capture(other);
    assert(umber_draw(g, other, green_fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(umber_target_read(other, small, sizeof small) == 1);
    assert(small[0] == 20 && small[1] == 220 && small[2] == 30 && small[3] == 255);
}

static void check_active_window_recovery(wayland *wl, const char *font, const char *cache) {
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    const umber_face face = {.path = font, .weight = 400};
    const umber_command red_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(220, 20, 30, 255)};
    const umber_command green_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(20, 220, 30, 255)};
    const umber_command blue_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(30, 40, 230, 255)};
    const umber_frame red_fr = {.commands = &red_cmd, .count = 1};
    const umber_frame green_fr = {.commands = &green_cmd, .count = 1};
    const umber_frame blue_fr = {.commands = &blue_cmd, .count = 1};
    const test_fake_device two_gpus[2] = {
        {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384u,
         true, true, false, false, true},
        {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3, 16384u,
         true, true, false, false, true},
    };
    const test_fake_device gpu_and_cpu[2] = {
        {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3, 16384u,
         true, true, false, false, true},
        {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_CPU, VK_API_VERSION_1_3, 16384u, true,
         true, false, false, true},
    };
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    char why[512] = "";
    uint8_t pixel[4];

    /* 1-5. Candidate A failure during swapchain creation, post-creation images, mid-resource dependents, and
     * provisional DEVICE_LOST all tear down A cleanly and present the same draw on B; healthy A succeeds on A. */
    const int modes = test_profile == NOTE_10 ? 7 : 6;
    for (int mode = -1; mode < modes; mode++) {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        window dormant_win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        umber_target *dormant = open_target(b, &dormant_win);
        umber_target *other = umber_offscreen_target(b, 13, 17, why, sizeof why);
        assert(other != NULL);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(live_swapchain_count > 0);
        VkSurfaceKHR active_surface = live_swapchains[live_swapchain_count - 1].surface;
        done = false;
        assert(draw_frame(g, dormant, &dormant_win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);

        unsigned surf_destroys_before = surfaces_destroyed_count;
        surface_destroyed_with_live_swapchain = 0;
        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        track_cand_a = true;
        test_on_create_device = on_overlay_create_device;
        if (mode < 0) {
            /* The active extent becomes nonzero between preflight and swapchain staging. */
            empty_on_first_query = active_surface;
        }
        if (mode <= 0) {
            inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        } else if (mode == 1) {
            inject_swap_images_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        } else if (mode == 2) {
            inject_swap_sem_fail_at_a = 2;
        } else if (mode == 3) {
            inject_swap_view_fail_at_a = 2;
        } else if (mode == 4) {
            inject_swap_create_a = VK_ERROR_DEVICE_LOST;
        } else if (mode == 6) {
            inject_swap_fb_fail_at_a = 2;
        }
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(g, t, &win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!lose_device_on_fence_status && !umber_backend_lost(b));
        assert(umber_vulkan_window_presented(t) == 1 && umber_finish(g, rec) == 1);
        assert(rec->recovered_devices == 1 && rec->recovered_cpu == 0);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
        assert(cand_a_order_violations == 0);
        if (mode == 5) {
            /* Healthy A-success control: A wins without touching B. */
            assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_devices_destroyed == 0);
        } else {
            assert(cand_a_opens == 1 && cand_b_opens == 1 && cand_a_devices_destroyed == 1);
            assert(cand_a_images_created >= 3 && cand_a_images_destroyed == cand_a_images_created);
            if (mode <= 0 || mode == 4) {
                assert(empty_on_first_query == VK_NULL_HANDLE);
                assert(cand_a_create_fails == 1 && cand_a_swapchains_created == 0);
            } else if (mode == 1) {
                assert(cand_a_images_fails == 1 && cand_a_swapchains_created == 1 && cand_a_swapchains_destroyed == 1);
            } else if (mode == 2) {
                assert(cand_a_swap_sem_fails == 1 && cand_a_swapchains_created == 1 &&
                       cand_a_swapchains_destroyed == 1);
                assert(cand_a_swap_sems_created == 1 && cand_a_swap_sems_destroyed == 1);
                assert(cand_a_swap_views_created == 1 && cand_a_swap_views_destroyed == 1);
                if (test_profile == NOTE_10) {
                    assert(cand_a_swap_fbs_created == 1 && cand_a_swap_fbs_destroyed == 1);
                }
            } else if (mode == 3) {
                assert(cand_a_swap_view_fails == 1 && cand_a_swapchains_created == 1 &&
                       cand_a_swapchains_destroyed == 1);
                assert(cand_a_swap_sems_created == 2 && cand_a_swap_sems_destroyed == 2);
                assert(cand_a_swap_views_created == 1 && cand_a_swap_views_destroyed == 1);
            } else if (mode == 6) {
                assert(cand_a_swap_fb_fails == 1 && cand_a_swapchains_created == 1 && cand_a_swapchains_destroyed == 1);
                assert(cand_a_swap_sems_created == 2 && cand_a_swap_sems_destroyed == 2);
                assert(cand_a_swap_views_created == 2 && cand_a_swap_views_destroyed == 2);
                assert(cand_a_swap_fbs_created == 1 && cand_a_swap_fbs_destroyed == 1);
            }
        }

        /* Later draw on active window, sibling offscreen target, and dormant window all succeed cleanly. */
        done = false;
        assert(draw_frame(g, t, &win, &blue_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 30 && pixel[1] == 40 && pixel[2] == 230 && pixel[3] == 255);
        assert_sibling_green(g, other, &green_fr, rec);
        done = false;
        assert(draw_frame(g, dormant, &dormant_win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        track_cand_a = false;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(other);
        umber_target_close(dormant);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        assert(surfaces_destroyed_count == surf_destroys_before + 2 && surface_destroyed_with_live_swapchain == 0 &&
               live_swapchain_count == 0);
        wl_surface_destroy(dormant_win.surface);
        wl_surface_destroy(win.surface);
    }

    /* 6. Dormant-window swapchain failure on A does NOT block admission of A for an active window draw. */
    {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        window win_active = {wl->display, wl_compositor_create_surface(wl->compositor)};
        window win_dormant = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t_active = open_target(b, &win_active);
        const umber_window_options dwo = {.width = WIDTH,
                                          .height = HEIGHT,
                                          .transparent = true,
                                          .vsync = false,
                                          .make_surface = make_surface,
                                          .surface_context = &win_dormant};
        VkSurfaceKHR dormant_surf = make_surface(&win_dormant, umber_vulkan_instance(b));
        umber_target *t_dormant = umber_window_target(b, dormant_surf, &dwo, why, sizeof why);
        assert(t_dormant != NULL);
        bool done = false;
        assert(draw_frame(g, t_active, &win_active, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);

        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        inject_swap_create_only_surface = dormant_surf;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(g, t_active, &win_active, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
               done);
        assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_create_fails == 0);
        assert(!umber_backend_lost(b));
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        inject_swap_create_a = VK_SUCCESS;
        inject_swap_create_only_surface = VK_NULL_HANDLE;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(t_dormant);
        umber_target_close(t_active);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        wl_surface_destroy(win_dormant.surface);
        wl_surface_destroy(win_active.surface);
    }

    /* 7. Zero-extent active window skips swapchain staging during recovery and preserves A admission. */
    {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        track_cand_a = true;
        inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        test_on_create_device = on_overlay_create_device;
        zero_extent = true;
        lose_device_on_fence_status = true;
        done = false;
        assert(!draw_frame(g, t, &win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && !done);
        zero_extent = false;
        inject_swap_create_a = VK_SUCCESS;
        assert(!lose_device_on_fence_status && !umber_backend_lost(b));
        assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_create_fails == 0 && cand_a_swapchains_created == 0);
        done = false;
        assert(draw_frame(g, t, &win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        track_cand_a = false;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        wl_surface_destroy(win.surface);
    }

    /* 8. VK_ERROR_SURFACE_LOST_KHR during swapchain staging preserves lost-surface callback and non-terminal state. */
    for (int with_cb = 0; with_cb < 2; with_cb++) {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        counted_window cw = {.win = {wl->display, wl_compositor_create_surface(wl->compositor)}, .calls = 0};
        const umber_window_options wo = {
            .width = WIDTH,
            .height = HEIGHT,
            .transparent = true,
            .vsync = false,
            .make_surface = with_cb ? make_counted_surface : NULL,
            .surface_context = with_cb ? &cw : NULL,
        };
        umber_target *t = umber_window_target(b, make_surface(&cw.win, umber_vulkan_instance(b)), &wo, why, sizeof why);
        umber_target *other = umber_offscreen_target(b, 13, 17, why, sizeof why);
        assert(t != NULL && other != NULL);
        bool done = false;
        assert(draw_frame(g, t, &cw.win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        unsigned surf_destroys_before = surfaces_destroyed_count;
        surface_destroyed_with_live_swapchain = 0;
        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        inject_swap_create_a = VK_ERROR_SURFACE_LOST_KHR;
        inject_swap_create_a_once = true;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        if (with_cb) {
            done = false;
            assert(draw_frame(g, t, &cw.win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
            assert(!umber_backend_lost(b) && umber_vulkan_surface_lost(t) == 0);
            assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_create_fails == 1);
            assert(cw.calls == 1 && rec->recovered_devices == 1 && rec->recovered_surfaces == 1);
            read_shm_pixel(wl, 40, 20, pixel);
            assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
        } else {
            assert(umber_draw(g, t, &green_fr, rec) == 0);
            assert(!umber_backend_lost(b) && umber_vulkan_surface_lost(t) == 1);
            assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_create_fails == 1);
            assert(strstr(umber_error(g), "surface was lost") != NULL);
        }
        assert_sibling_green(g, other, &green_fr, rec);

        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(other);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        assert(surfaces_destroyed_count == surf_destroys_before + (with_cb ? 2u : 1u) &&
               surface_destroyed_with_live_swapchain == 0 && live_swapchain_count == 0);
        wl_surface_destroy(cw.win.surface);
    }

    /* 9. Exhaustion when every candidate fails swapchain creation marks backend lost with clean teardown. */
    {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        unsigned surf_destroys_before = surfaces_destroyed_count;
        surface_destroyed_with_live_swapchain = 0;
        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        track_cand_a = true;
        inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        inject_swap_create_b = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        assert(umber_draw(g, t, &green_fr, rec) == 0);
        assert(!lose_device_on_fence_status && umber_backend_lost(b) == 1 && !umber_vulkan_window_presented(t));
        assert(cand_a_opens == 1 && cand_b_opens == 1 && cand_a_create_fails == 1 && cand_b_create_fails == 1);
        assert(cand_a_devices_destroyed == 1 && cand_a_order_violations == 0);
        assert(strstr(umber_error(g), "vkCreateSwapchainKHR") != NULL);

        track_cand_a = false;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        assert(surfaces_destroyed_count == surf_destroys_before + 1 && surface_destroyed_with_live_swapchain == 0 &&
               live_swapchain_count == 0);
        wl_surface_destroy(win.surface);
    }

    /* 10. CPU fallback policy: cpu_retry=true falls back to CPU B on GPU A swapchain failure; cpu_retry=false stops. */
    for (int allow_cpu = 0; allow_cpu < 2; allow_cpu++) {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = allow_cpu != 0,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        umber_target *other = umber_offscreen_target(b, 13, 17, why, sizeof why);
        assert(other != NULL);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        test_fake_devices = gpu_and_cpu;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = gpu_and_cpu[0].handle;
        cand_b_physical = gpu_and_cpu[1].handle;
        track_cand_a = true;
        inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        if (allow_cpu) {
            done = false;
            assert(draw_frame(g, t, &win, &green_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
            assert(!umber_backend_lost(b) && umber_vulkan_window_presented(t) == 1);
            assert(cand_a_opens == 1 && cand_b_opens == 1 && cand_a_create_fails == 1 &&
                   cand_a_devices_destroyed == 1 && cand_a_order_violations == 0);
            assert(rec->recovered_devices == 1 && rec->recovered_cpu == 1 && umber_vulkan_retried(b) != NULL);
            read_shm_pixel(wl, 40, 20, pixel);
            assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
            assert_sibling_green(g, other, &green_fr, rec);
        } else {
            assert(umber_draw(g, t, &green_fr, rec) == 0);
            assert(umber_backend_lost(b) == 1 && !umber_vulkan_window_presented(t));
            assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_create_fails == 1 &&
                   cand_a_devices_destroyed == 1 && cand_a_order_violations == 0);
        }

        track_cand_a = false;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_forget_record(g, rec);
        umber_target_close(other);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        wl_surface_destroy(win.surface);
    }

    /* 11. Retained 5000x1 sampled image restores lazily on B when A fails swapchain creation on active window. */
    {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        uint8_t *strip = malloc(5000u * 4u);
        assert(strip != NULL);
        for (size_t i = 0; i < 5000u; i++) {
            strip[i * 4 + 0] = 20;
            strip[i * 4 + 1] = 220;
            strip[i * 4 + 2] = 30;
            strip[i * 4 + 3] = 255;
        }
        assert(umber_image(g, 1, 5000, 1, strip) == 1);
        free(strip);
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        const umber_command tex_cmd = {
            .kind = UMBER_IMAGE, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .ref = 1, .colour = UINT32_MAX};
        const umber_frame tex_fr = {.commands = &tex_cmd, .count = 1};
        test_fake_devices = two_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = two_gpus[0].handle;
        cand_b_physical = two_gpus[1].handle;
        track_cand_a = true;
        inject_swap_create_a = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        test_on_create_device = on_overlay_create_device;
        lose_device_on_fence_status = true;
        done = false;
        assert(draw_frame(g, t, &win, &tex_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(!umber_backend_lost(b) && cand_a_opens == 1 && cand_b_opens == 1 && cand_a_create_fails == 1 &&
               cand_a_devices_destroyed == 1 && cand_a_order_violations == 0);
        read_shm_pixel(wl, 40, 20, pixel);
        assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);

        track_cand_a = false;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        umber_image_drop(g, 1);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        wl_surface_destroy(win.surface);
    }

    /* 12. i3 boundary: retained core replan error keeps A without staging swapchain and preserves unproven loss guard. */
    {
        reset_cand_tracking();
        const umber_vulkan_options opts = {
            .frames_in_flight = 1,
            .validation = true,
            .cpu = false,
            .cpu_retry = false,
            .cpu_lenses = true,
            .instance_extensions = extensions,
            .instance_extension_count = sizeof extensions / sizeof *extensions,
            .pipeline_cache_dir = cache,
            .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
        };
        test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        assert(g != NULL);
        bool arm_bad_overlay = false;
        assert(umber_overlay(g, invalid_replan_overlay, &arm_bad_overlay));
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        bool done = false;
        assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);

        const test_fake_device replan_gpus[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             4096u, true, true, false, false, true},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3,
             16384u, true, true, false, false, true},
        };
        test_fake_devices = replan_gpus;
        test_fake_device_count = 2;
        overlay_fake_list_only = true;
        cand_a_physical = replan_gpus[0].handle;
        cand_b_physical = replan_gpus[1].handle;
        track_cand_a = true;
        test_on_create_device = on_overlay_create_device;
        arm_bad_overlay = true;
        lose_device_on_fence_status = true;
        assert(umber_draw(g, t, &green_fr, rec) == 0);
        arm_bad_overlay = false;
        assert(!lose_device_on_fence_status && !umber_backend_lost(b));
        assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_swapchains_created == 0);
        assert(strstr(umber_error(g), "out of range") != NULL);

        /* Genuine second DEVICE_LOST on unproven A before first submission remains terminal. */
        inject_swap_create_a = VK_ERROR_DEVICE_LOST;
        assert(umber_draw(g, t, &green_fr, rec) == 0);
        assert(umber_backend_lost(b) == 1);
        assert(strstr(umber_error(g), "before it drew a frame") != NULL);

        track_cand_a = false;
        inject_swap_create_a = VK_SUCCESS;
        test_on_create_device = NULL;
        test_fake_devices = NULL;
        test_fake_device_count = 0;
        overlay_fake_list_only = false;
        test_real_device_type = 0;
        assert(umber_overlay(g, NULL, NULL));
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        zero_validation(b);
        umber_backend_close(b);
        wl_surface_destroy(win.surface);
    }

    reset_cand_tracking();
    free(rec);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland active-window recovery, provisional teardown, surface, CPU, i1 and i3 controls OK");
}

static void check_active_window_retained_image_limit(const char *font, const char *cache) {
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        wayland wl = {0};
        wayland_open(&wl);
        const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
        const umber_face face = {.path = font, .weight = 400};
        const umber_command red_cmd = {
            .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(220, 20, 30, 255)};
        const umber_command blue_cmd = {
            .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(30, 40, 230, 255)};
        const umber_command tex_cmd = {
            .kind = UMBER_IMAGE, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .ref = 1, .colour = UINT32_MAX};
        const umber_frame red_fr = {.commands = &red_cmd, .count = 1};
        const umber_frame blue_fr = {.commands = &blue_cmd, .count = 1};
        const umber_frame tex_fr = {.commands = &tex_cmd, .count = 1};
        const test_fake_device two_gpus[2] = {
            {(VkPhysicalDevice)&overlay_fake_handles[0], VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_API_VERSION_1_3,
             16384u, true, true, false, false, true},
            {(VkPhysicalDevice)&overlay_fake_handles[1], VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU, VK_API_VERSION_1_3,
             16384u, true, true, false, false, true},
        };
        umber_record *rec = calloc(1, sizeof *rec);
        assert(rec != NULL);
        char why[512] = "";
        uint8_t pixel[4];

        for (int sample_tex = 0; sample_tex < 2; sample_tex++) {
            reset_cand_tracking();
            const umber_vulkan_options opts = {
                .frames_in_flight = 1,
                .validation = true,
                .cpu = false,
                .cpu_retry = false,
                .cpu_lenses = true,
                .instance_extensions = extensions,
                .instance_extension_count = sizeof extensions / sizeof *extensions,
                .pipeline_cache_dir = cache,
                .get_instance_proc_addr = active_window_vk_proc,
            };
            test_real_device_type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
            umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
            if (b == NULL) {
                fprintf(stderr, "retained-image window open: %s\n", why);
            }
            assert(b != NULL);
            umber *g = umber_open(b, &face, 1, why, sizeof why);
            assert(g != NULL);
            uint8_t *strip = malloc(5000u * 4u);
            assert(strip != NULL);
            for (size_t i = 0; i < 5000u; i++) {
                strip[i * 4 + 0] = 20;
                strip[i * 4 + 1] = 220;
                strip[i * 4 + 2] = 30;
                strip[i * 4 + 3] = 255;
            }
            assert(umber_image(g, 1, 5000, 1, strip) == 1);
            free(strip);
            window win = {wl.display, wl_compositor_create_surface(wl.compositor)};
            umber_target *t = open_target(b, &win);
            bool done = false;
            assert(draw_frame(g, t, &win, &red_fr, rec, &done) && wl_display_roundtrip(wl.display) >= 0 && done);

            test_fake_devices = two_gpus;
            test_fake_device_count = 2;
            overlay_fake_list_only = true;
            cand_a_physical = two_gpus[0].handle;
            cand_b_physical = two_gpus[1].handle;
            cand_a_max_image_dim = 4096u;
            track_cand_a = true;
            test_on_create_device = on_overlay_create_device;
            lose_device_on_fence_status = true;
            done = false;
            assert(draw_frame(g, t, &win, sample_tex ? &tex_fr : &blue_fr, rec, &done) &&
                   wl_display_roundtrip(wl.display) >= 0 && done);
            assert(!umber_backend_lost(b) && cand_a_order_violations == 0);
            if (sample_tex) {
                assert(cand_a_opens == 1 && cand_b_opens == 1 && cand_a_swapchains_created == 0 &&
                       cand_a_devices_destroyed == 1);
                read_shm_pixel(&wl, 40, 20, pixel);
                assert(pixel[0] == 20 && pixel[1] == 220 && pixel[2] == 30 && pixel[3] == 255);
            } else {
                assert(cand_a_opens == 1 && cand_b_opens == 0 && cand_a_swapchains_created == 1 &&
                       cand_a_devices_destroyed == 0);
                read_shm_pixel(&wl, 40, 20, pixel);
                assert(pixel[0] == 30 && pixel[1] == 40 && pixel[2] == 230 && pixel[3] == 255);
            }

            track_cand_a = false;
            cand_a_max_image_dim = 0;
            test_on_create_device = NULL;
            test_fake_devices = NULL;
            test_fake_device_count = 0;
            overlay_fake_list_only = false;
            test_real_device_type = 0;
            umber_image_drop(g, 1);
            umber_forget_record(g, rec);
            umber_target_close(t);
            umber_close(g);
            zero_validation(b);
            umber_backend_close(b);
            wl_surface_destroy(win.surface);
        }
        free(rec);
        wayland_close(&wl);
        _exit(0);
    }
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    puts("Wayland active-window i1 retained-image dimension limit control OK");
}

static void check_submitted_capture(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const uint8_t image[] = {0, 255, 0, 255};
    assert(umber_image(g, 1, 1, 1, image));
    const umber_command commands[] = {
        {.kind = UMBER_TEXT,
         .x = 4,
         .y = 4,
         .w = 20,
         .h = 20,
         .p = {13, 400},
         .text = "Z",
         .length = 1,
         .colour = RGBA(255, 255, 255, 255)},
        {.kind = UMBER_IMAGE, .x = 40, .y = 4, .w = 8, .h = 8, .ref = 1, .colour = UINT32_MAX},
    };
    const umber_frame frame = {.commands = commands, .count = sizeof commands / sizeof *commands};
    umber_record *record = calloc(1, sizeof *record);
    assert(record != NULL);
    int w, h;

    assert(umber_vulkan_capture_presented(t));
    assert(umber_target_resize(t, WIDTH + 1, HEIGHT));
    zero_extent = true;
    assert(umber_draw(g, t, &frame, record) && !umber_vulkan_window_presented(t));
    assert(record->glyph_bytes == 0 && !umber_target_captured(t, &w, &h));
    zero_extent = false;

    assert(umber_target_resize(t, WIDTH, HEIGHT));
    present_out_of_date = true;
    assert(umber_draw(g, t, &frame, record) && !umber_vulkan_window_presented(t));
    assert(!present_out_of_date && record->glyph_bytes > 0);
    assert(umber_target_captured(t, &w, &h) && w == WIDTH && h == HEIGHT);
    uint8_t expected[WIDTH * HEIGHT * 4];
    assert(umber_target_read(t, expected, sizeof expected));
    unsigned ink = 0;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < 24; x++) {
            ink += expected[(y * WIDTH + x) * 4 + 3];
        }
    }
    assert(ink > 0);
    assert(memcmp(expected + (8 * WIDTH + 44) * 4, image, sizeof image) == 0);

    assert(umber_vulkan_capture_presented(t));
    present_out_of_date = true;
    assert(umber_draw(g, t, &frame, record) && !umber_vulkan_window_presented(t));
    assert(!present_out_of_date && record->glyph_bytes == 0);

    lose_device_on_fence_status = true;
    present_out_of_date = true;
    uint8_t recovered[sizeof expected] = {0};
    assert(umber_target_read(t, recovered, sizeof recovered));
    assert(!lose_device_on_fence_status && !present_out_of_date && !umber_vulkan_window_presented(t));
    assert(memcmp(recovered, expected, sizeof recovered) == 0);

    umber_target_capture(t);
    present_out_of_date = true;
    assert(umber_draw(g, t, &frame, record));
    assert(!read_from_swapchain);
    assert(umber_vulkan_capture_presented(t));
    lose_device_on_fence_status = true;
    present_out_of_date = true;
    assert(umber_target_read(t, recovered, sizeof recovered) && !lose_device_on_fence_status);
    assert(!read_from_swapchain);
    present_out_of_date = true;
    assert(umber_draw(g, t, &frame, record));
    assert(umber_target_read(t, recovered, sizeof recovered) && read_from_swapchain);

    umber_image_drop(g, 1);
    free(record);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland rejected present preserves capture recovery and clears the submitted atlas upload");
}

static void check_bounded_wsi_wait(wayland *wl, umber_backend *b, umber *g) {
    /* 1. Default window acquire timeout is bounded (100 ms), never UINT64_MAX. */
    window win_def = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t_def = open_target(b, &win_def);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    const umber_command cmd_text[] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(30, 50, 80, 255)},
        {.kind = UMBER_TEXT,
         .x = 8,
         .y = 8,
         .w = 24,
         .h = 24,
         .p = {13, 400},
         .text = "W",
         .length = 1,
         .colour = RGBA(255, 255, 255, 255)},
    };
    const umber_frame fr = {.commands = cmd_text, .count = sizeof cmd_text / sizeof *cmd_text};

    /* Snapshot cumulative recovery counters from earlier checks on shared backend B. */
    const umber_command base_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(10, 20, 30, 255)};
    const umber_frame base_fr = {.commands = &base_cmd, .count = 1};
    bool done = false;
    assert(draw_frame(g, t_def, &win_def, &base_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_vulkan_window_presented(t_def) && !umber_vulkan_window_busy(t_def));
    const uint32_t rec_dev_before = rec->recovered_devices;
    const uint32_t rec_cpu_before = rec->recovered_cpu;

    last_acquire_timeout = UINT64_MAX;
    force_acquire_result = VK_TIMEOUT;
    verify_submit_fences_unsignaled = true;
    assert(umber_draw(g, t_def, &fr, rec) == 1);
    assert(last_acquire_timeout > 0 && last_acquire_timeout <= UINT64_C(100000000));
    assert(!umber_vulkan_window_presented(t_def) && umber_vulkan_window_busy(t_def));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY));
    assert(!umber_backend_lost(b) && !umber_vulkan_surface_lost(t_def));
    assert(rec->recovered_devices == rec_dev_before && rec->recovered_cpu == rec_cpu_before && rec->glyph_bytes == 0);

    /* VK_NOT_READY also reports a non-fatal busy skip without marking surface or backend lost. */
    force_acquire_result = VK_NOT_READY;
    assert(umber_draw(g, t_def, &fr, rec) == 1);
    assert(!umber_vulkan_window_presented(t_def) && umber_vulkan_window_busy(t_def));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY));
    assert(!umber_backend_lost(b) && !umber_vulkan_surface_lost(t_def));
    assert(rec->recovered_devices == rec_dev_before && rec->recovered_cpu == rec_cpu_before);

    /* Zero-area empty surface skip sets UMBER_RECORD_SKIPPED without UMBER_RECORD_BUSY. */
    assert(umber_target_resize(t_def, WIDTH + 1, HEIGHT));
    zero_extent = true;
    assert(umber_draw(g, t_def, &fr, rec) == 1);
    assert(!umber_vulkan_window_presented(t_def) && !umber_vulkan_window_busy(t_def));
    assert((rec->flags & UMBER_RECORD_SKIPPED) != 0 && (rec->flags & UMBER_RECORD_BUSY) == 0);
    zero_extent = false;
    assert(umber_target_resize(t_def, WIDTH, HEIGHT));

    /* Subsequent draw after timeouts succeeds cleanly and preserves deferred glyph uploads. */
    done = false;
    assert(draw_frame(g, t_def, &win_def, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_vulkan_window_presented(t_def) && !umber_vulkan_window_busy(t_def));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == 0);
    assert(rec->glyph_bytes > 0);
    verify_submit_fences_unsignaled = false;
    umber_forget_record(g, rec);
    umber_target_close(t_def);
    wl_surface_destroy(win_def.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);

    /* 2. Custom acquire_timeout_ns bounds both vkAcquireNextImageKHR and in-flight slot vkWaitForFences. */
    window win_custom = {wl->display, wl_compositor_create_surface(wl->compositor)};
    VkSurfaceKHR surf = make_surface(&win_custom, umber_vulkan_instance(b));
    assert(surf != VK_NULL_HANDLE);
    char why[256] = "";
    const uint64_t custom_ns = UINT64_C(50000000); /* 50 ms */
    umber_window_options wo = {
        .width = WIDTH,
        .height = HEIGHT,
        .transparent = true,
        .vsync = true,
        .make_surface = make_surface,
        .surface_context = &win_custom,
        .acquire_timeout_ns = custom_ns,
    };
    umber_target *t_custom = umber_window_target(b, surf, &wo, why, sizeof why);
    assert(t_custom != NULL);

    /* Submit frames to occupy the ring slots so the next draw hits slot fence settlement. */
    const umber_command fill_cmd = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(40, 120, 180, 255)};
    const umber_frame fill_fr = {.commands = &fill_cmd, .count = 1};
    for (int i = 0; i < 3; i++) {
        done = false;
        assert(draw_frame(g, t_custom, &win_custom, &fill_fr, rec, &done));
        assert(wl_display_roundtrip(wl->display) >= 0 && done);
    }
    assert(last_acquire_timeout > 0 && last_acquire_timeout <= custom_ns);

    /* Force the next slot fence check to appear pending and time out inside vkWaitForFences. */
    last_wait_fences_timeout = UINT64_MAX;
    force_fence_not_ready = true;
    timeout_wait_fences_once = true;
    assert(umber_draw(g, t_custom, &fill_fr, rec) == 1);
    force_fence_not_ready = false;
    assert(!timeout_wait_fences_once);
    assert(last_wait_fences_timeout > 0 && last_wait_fences_timeout <= custom_ns);
    assert(!umber_vulkan_window_presented(t_custom) && umber_vulkan_window_busy(t_custom));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY));
    assert(!umber_backend_lost(b) && !umber_vulkan_surface_lost(t_custom));

    /* Next draw after the fence unblocks settles the slot and presents cleanly. */
    done = false;
    assert(draw_frame(g, t_custom, &win_custom, &fill_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 &&
           done);
    assert(umber_vulkan_window_presented(t_custom) && !umber_vulkan_window_busy(t_custom));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == 0);

    /* Offscreen targets always report umber_vulkan_window_busy == 0. */
    umber_target *off = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(off != NULL && !umber_vulkan_window_busy(off));
    umber_target_close(off);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t_custom);
    wl_surface_destroy(win_custom.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland bounded WSI acquire and slot fence waits OK");
}

typedef struct stale_probe {
    unsigned calls;
    unsigned trigger_at;
} stale_probe;

static bool stale_probe_cb(void *ctx) {
    stale_probe *p = ctx;
    p->calls++;
    return p->trigger_at > 0 && p->calls >= p->trigger_at;
}

static double monotonic_ms(void);

typedef struct poll_overlay_probe {
    uint64_t target_frame;
    uint32_t target_element;
    bool seen;
    uint64_t elem_gpu_ns;
} poll_overlay_probe;

static void poll_overlay_cb(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    (void)sink;
    poll_overlay_probe *p = data;
    if (view->finished == NULL || view->finished->frame != p->target_frame) {
        return;
    }
    p->seen = true;
    p->elem_gpu_ns = 0;
    for (uint32_t e = 0; e < view->finished->element_count; e++) {
        if (view->finished->elements[e].element == p->target_element) {
            p->elem_gpu_ns = view->finished->elements[e].gpu_ns;
            break;
        }
    }
}

static uint64_t find_element_gpu_ns(const umber_record *rec, uint32_t element) {
    for (uint32_t e = 0; e < rec->element_count; e++) {
        if (rec->elements[e].element == element) {
            return rec->elements[e].gpu_ns;
        }
    }
    return 0;
}

static uint64_t sum_pass_gpu_ns(const umber_record *rec, uint32_t element) {
    uint64_t total = 0;
    for (uint32_t p = 0; p < rec->pass_count; p++) {
        if (rec->passes[p].element == element) {
            total += rec->passes[p].gpu_ns;
        }
    }
    return total;
}

static void check_poll_record_and_backend_info(wayland *wl, umber_backend *b, umber *g, const char *font,
                                               const char *cache) {
    char why[256] = "";
    umber_record *rec = calloc(1, sizeof *rec);
    umber_record *rec2 = calloc(1, sizeof *rec2);
    umber_record *rec_copy = calloc(1, sizeof *rec_copy);
    umber_record *bg_settled = calloc(1, sizeof *bg_settled);
    umber_record *bg_forgotten = calloc(1, sizeof *bg_forgotten);
    assert(rec != NULL && rec2 != NULL && rec_copy != NULL && bg_settled != NULL && bg_forgotten != NULL);

    /* 1. Invalid arguments and measure-only core handling. */
    assert(umber_poll_record(NULL, rec) == UMBER_POLL_ERROR);
    assert(umber_poll_record(g, NULL) == UMBER_POLL_ERROR);
    umber *measure_only = umber_open(NULL, NULL, 0, why, sizeof why);
    assert(measure_only != NULL);
    assert(umber_poll_record(measure_only, rec) == UMBER_POLL_ERROR);
    umber_backend_info info = {.device_generation = 99u};
    assert(umber_backend_query_info(NULL, &info) == 0 && info.device_generation == 0u);
    assert(umber_backend_query_info(b, NULL) == 0);
    assert(umber_query_backend_info(NULL, &info) == 0);
    assert(umber_query_backend_info(measure_only, &info) == 0 && info.device_generation == 0u);
    umber_close(measure_only);

    /* Zeroed record (core_id == 0) expires cleanly without blocking. */
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    /* 2. Backend info snapshot invariants and match between backend/core queries. */
    umber_backend_info b_info = {0}, g_info = {0};
    assert(umber_backend_query_info(b, &b_info) == 1 && umber_query_backend_info(g, &g_info) == 1);
    assert(memcmp(&b_info, &g_info, sizeof b_info) == 0);
    assert(b_info.max_render_width > 0 && b_info.max_render_height > 0);
    assert(!b_info.no_lenses && !b_info.lost && b_info.device_generation >= 1u);
    assert(b_info.cache_id[0] != '\0');
    for (const char *p = b_info.cache_id; *p != '\0'; p++) {
        assert(*p != ' ' && *p != '\t' && *p != '\n' && *p != '\r');
    }

    /* 3. Non-blocking umber_poll_record(): pending -> complete -> expired, zero vkWaitForFences,
     * plus poll-time element crediting on a timed lens and overlay sync before calling umber_finish. */
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_ELEMENTS);
    const umber_command fill = {
        .kind = UMBER_FILL, .element = 11u, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(40, 80, 120, 255)};
    const umber_frame fr = {.commands = &fill, .count = 1};
    const umber_lens poll_lens = {.deviation = 4.0f,
                                  .reach = 4.0f,
                                  .band = 6.0f,
                                  .scatter = 0.5f,
                                  .opacity = 1.0f,
                                  .tint = {1.0f, 1.0f, 1.0f, 0.2f},
                                  .backdrop = 1,
                                  .fallbacks = 1};
    const umber_command lens_cmds[3] = {
        {.kind = UMBER_GRADIENT,
         .element = 11u,
         .x = 0,
         .y = 0,
         .w = WIDTH,
         .h = HEIGHT,
         .colour = RGBA(40, 80, 200, 255),
         .colour2 = RGBA(200, 80, 40, 255)},
        {.kind = UMBER_LENS, .element = 77u, .x = 8, .y = 6, .w = 48, .h = 24, .radii = {8, 8, 8, 8}, .ref = 0},
        {.kind = UMBER_FILL, .element = 77u, .x = 8, .y = 6, .w = 48, .h = 24, .colour = RGBA(220, 235, 255, 160)},
    };
    const umber_frame lens_fr = {.commands = lens_cmds, .count = 3, .lenses = &poll_lens, .lens_count = 1};

    poll_overlay_probe ov_probe = {.target_element = 77u};
    assert(umber_overlay(g, poll_overlay_cb, &ov_probe) == 1);

    bool done = false;
    assert(draw_frame(g, t, &win, &lens_fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY | UMBER_RECORD_STALE | UMBER_RECORD_OUT_OF_DATE)) ==
           0);
    ov_probe.target_frame = rec->frame;
    *rec_copy = *rec;

    unsigned wf0 = wait_fences_calls;
    force_fence_not_ready = true;
    assert(umber_poll_record(g, rec) == UMBER_POLL_PENDING);
    assert(wait_fences_calls == wf0);
    force_fence_not_ready = false;

    umber_poll_status st = UMBER_POLL_PENDING;
    for (int tries = 0; tries < 500 && st == UMBER_POLL_PENDING; tries++) {
        st = umber_poll_record(g, rec);
        if (st == UMBER_POLL_PENDING) {
            usleep(1000);
        }
    }
    assert(st == UMBER_POLL_COMPLETE);
    assert(wait_fences_calls == wf0);
    assert((rec->flags & UMBER_RECORD_GPU_TIMED) != 0 && rec->gpu_ns > 0 && rec->pass_count > 0);
    uint64_t expected_elem_gpu = sum_pass_gpu_ns(rec, 77u);
    uint64_t polled_elem_gpu = find_element_gpu_ns(rec, 77u);
    assert(expected_elem_gpu > 0 && polled_elem_gpu == expected_elem_gpu);
    uint64_t saved_gpu = rec->gpu_ns;
    /* Re-polling a settled record or its pre-poll copy returns UMBER_POLL_EXPIRED without clearing timings. */
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);
    assert(umber_poll_record(g, rec_copy) == UMBER_POLL_EXPIRED);
    assert(rec->gpu_ns == saved_gpu);

    /* Next visible draw runs overlay with the polled record's credited element GPU time BEFORE umber_finish,
     * while suppressing query readbacks so an unsynchronized overlay copy would observe zero GPU time. */
    done = false;
    force_query_not_ready = true;
    assert(draw_frame(g, t, &win, &fr, rec2, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    force_query_not_ready = false;
    assert(ov_probe.seen && ov_probe.elem_gpu_ns == polled_elem_gpu);
    assert(umber_overlay(g, NULL, NULL) == 1);

    /* umber_finish on the pre-poll copy still succeeds and credits element 77 equally. */
    assert(umber_finish(g, rec_copy) == 1);
    assert(find_element_gpu_ns(rec_copy, 77u) == polled_elem_gpu);
    assert(umber_finish(g, rec) == 1);
    umber_forget_record(g, rec);
    umber_forget_record(g, rec2);

    /* 3b. Cross-lane retirement persistence: 16+ front finishes must NOT resurrect settled or forgotten bg records. */
    umber_target *bg = umber_background_target(b, 32, 32, why, sizeof why);
    assert(bg != NULL);
    assert(umber_draw(g, bg, &fr, bg_settled) == 1);
    st = UMBER_POLL_PENDING;
    for (int tries = 0; tries < 500 && st == UMBER_POLL_PENDING; tries++) {
        st = umber_poll_record(g, bg_settled);
        if (st == UMBER_POLL_PENDING) {
            usleep(1000);
        }
    }
    assert(st == UMBER_POLL_COMPLETE);
    assert(umber_poll_record(g, bg_settled) == UMBER_POLL_EXPIRED);

    assert(umber_draw(g, bg, &fr, bg_forgotten) == 1);
    umber_forget_record(g, bg_forgotten);
    assert(umber_poll_record(g, bg_forgotten) == UMBER_POLL_EXPIRED);

    for (int i = 0; i < 18; i++) {
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec2, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_finish(g, rec2) == 1);
    }
    assert(umber_poll_record(g, bg_settled) == UMBER_POLL_EXPIRED);
    assert(umber_poll_record(g, bg_forgotten) == UMBER_POLL_EXPIRED);
    umber_target_close(bg);

    /* 4. Forgotten record expires immediately on poll. */
    done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    umber_forget_record(g, rec);
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    /* 5. Zero-extent skip sets UMBER_RECORD_SKIPPED alone; present OUT_OF_DATE sets UMBER_RECORD_OUT_OF_DATE alone. */
    assert(umber_target_resize(t, WIDTH + 1, HEIGHT));
    zero_extent = true;
    assert(umber_draw(g, t, &fr, rec) == 1);
    zero_extent = false;
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY | UMBER_RECORD_STALE | UMBER_RECORD_OUT_OF_DATE)) ==
           UMBER_RECORD_SKIPPED);
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    assert(umber_target_resize(t, WIDTH, HEIGHT));
    present_out_of_date = true;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(!present_out_of_date);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY | UMBER_RECORD_STALE | UMBER_RECORD_OUT_OF_DATE)) ==
           UMBER_RECORD_OUT_OF_DATE);
    /* Out-of-date present was still submitted to GPU, so non-blocking poll completes cleanly. */
    wf0 = wait_fences_calls;
    st = UMBER_POLL_PENDING;
    for (int tries = 0; tries < 500 && st == UMBER_POLL_PENDING; tries++) {
        st = umber_poll_record(g, rec);
        if (st == UMBER_POLL_PENDING) {
            usleep(1000);
        }
    }
    assert(st == UMBER_POLL_COMPLETE && wait_fences_calls == wf0);
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    /* 6. Evicted slot expires cleanly without touching newer live slots. */
    done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    for (int i = 0; i < 4; i++) {
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec2, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);
    umber_forget_record(g, rec2);
    umber_recording(g, 0);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);

    /* 7. Cold vs warm cache_id stability, wrong-core expiry, device_generation bump, and poll device-loss error. */
    char cold_dir[256];
    snprintf(cold_dir, sizeof cold_dir, "%s/cache-id-probe-%d", cache, (int)test_profile);
    (void)mkdir(cold_dir, 0700);
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .validation = true,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .instance_extensions = extensions,
        .instance_extension_count = sizeof extensions / sizeof *extensions,
        .pipeline_cache_dir = cold_dir,
        .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
    };
    const umber_face face = {.path = font, .weight = 400};
    umber_backend *b1 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b1 != NULL);
    umber_backend_info cold_info = {0};
    assert(umber_backend_query_info(b1, &cold_info) == 1 && cold_info.device_generation == 1u);
    umber *g1 = umber_open(b1, &face, 1, why, sizeof why);
    assert(g1 != NULL);
    umber_target *off1 = umber_offscreen_target(b1, 32, 32, why, sizeof why);
    assert(off1 != NULL);
    /* Fresh backend first draw on background lane (frame == 0) must not match front slot 0's init fence. */
    umber_target *bg1 = umber_background_target(b1, 32, 32, why, sizeof why);
    assert(bg1 != NULL);
    assert(umber_draw(g1, bg1, &fr, rec) == 1 && rec->frame == 0);
    assert(last_frame_submit_fence != VK_NULL_HANDLE);
    held_fences[0] = last_frame_submit_fence;
    held_fence_count = 1;
    assert(umber_poll_record(g1, rec) == UMBER_POLL_PENDING);
    held_fence_count = 0;
    st = UMBER_POLL_PENDING;
    for (int tries = 0; tries < 500 && st == UMBER_POLL_PENDING; tries++) {
        st = umber_poll_record(g1, rec);
        if (st == UMBER_POLL_PENDING) {
            usleep(1000);
        }
    }
    assert(st == UMBER_POLL_COMPLETE);
    umber_target_close(bg1);

    assert(umber_draw(g1, off1, &fr, rec) == 1 && umber_finish(g1, rec) == 1);
    /* Wrong core rejects rec with UMBER_POLL_EXPIRED. */
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);
    /* Reopened core on same backend rejects previous core's record with UMBER_POLL_EXPIRED. */
    assert(umber_draw(g1, off1, &fr, rec) == 1);
    umber_close(g1);
    g1 = umber_open(b1, &face, 1, why, sizeof why);
    assert(g1 != NULL);
    assert(umber_poll_record(g1, rec) == UMBER_POLL_EXPIRED);
    /* Device loss during umber_poll_record returns UMBER_POLL_ERROR without calling vkWaitForFences. */
    assert(umber_draw(g1, off1, &fr, rec) == 1);
    wf0 = wait_fences_calls;
    lose_device_on_fence_status = true;
    assert(umber_poll_record(g1, rec) == UMBER_POLL_ERROR);
    assert(!lose_device_on_fence_status && wait_fences_calls == wf0);
    /* Next draw recovers the device and bumps device_generation and recovered_devices. */
    assert(umber_draw(g1, off1, &fr, rec2) == 1 && umber_finish(g1, rec2) == 1);
    umber_backend_info rec_info = {0};
    assert(umber_backend_query_info(b1, &rec_info) == 1);
    assert(rec_info.device_generation == 2u && rec_info.recovered_devices == 1u);
    assert(strcmp(rec_info.cache_id, cold_info.cache_id) == 0);

    /* VK_ERROR_DEVICE_LOST during vkGetQueryPoolResults yields UMBER_POLL_ERROR, never UMBER_POLL_COMPLETE. */
    assert(umber_draw(g1, off1, &fr, rec) == 1);
    lose_device_on_query_results = true;
    st = UMBER_POLL_PENDING;
    for (int tries = 0; tries < 500 && st == UMBER_POLL_PENDING; tries++) {
        st = umber_poll_record(g1, rec);
        if (st == UMBER_POLL_PENDING) {
            usleep(1000);
        }
    }
    assert(st == UMBER_POLL_ERROR && !lose_device_on_query_results);
    assert(umber_draw(g1, off1, &fr, rec2) == 1 && umber_finish(g1, rec2) == 1);
    assert(umber_backend_query_info(b1, &rec_info) == 1);
    assert(rec_info.device_generation == 3u && rec_info.recovered_devices == 2u);

    umber_forget_record(g1, rec2);
    umber_target_close(off1);
    umber_close(g1);
    zero_validation(b1);
    umber_backend_close(b1);

    /* Reopen against warm cache: pipeline_cache changes from absent -> loaded, cache_id stays identical. */
    umber_backend *b2 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b2 != NULL);
    umber_backend_info warm_info = {0};
    assert(umber_backend_query_info(b2, &warm_info) == 1);
    assert(strstr(umber_vulkan_describe(b2), "pipeline_cache=loaded") != NULL);
    assert(strcmp(warm_info.cache_id, cold_info.cache_id) == 0);
    zero_validation(b2);
    umber_backend_close(b2);

    /* CPU without lenses produces no_lenses=true and a distinct cache_id. */
    if (test_profile == NATIVE) {
        opts.cpu_lenses = false;
        umber_backend *b3 = umber_vulkan_open(&opts, why, sizeof why);
        assert(b3 != NULL);
        umber_backend_info nolens_info = {0};
        assert(umber_backend_query_info(b3, &nolens_info) == 1);
        assert(nolens_info.no_lenses && strcmp(nolens_info.cache_id, cold_info.cache_id) != 0);
        zero_validation(b3);
        umber_backend_close(b3);
    }

    free(rec);
    free(rec2);
    free(rec_copy);
    free(bg_settled);
    free(bg_forgotten);
    puts("Wayland umber_poll_record, UMBER_RECORD_OUT_OF_DATE and umber_backend_info OK");
}

static void check_bounded_swapchain_retirement(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    VkSurfaceKHR surf = make_surface(&win, umber_vulkan_instance(b));
    assert(surf != VK_NULL_HANDLE);
    char why[256] = "";
    const uint64_t bound_ns = UINT64_C(20000000); /* 20 ms bounded retirement check */
    umber_window_options wo = {
        .width = WIDTH,
        .height = HEIGHT,
        .transparent = true,
        .vsync = true,
        .make_surface = make_surface,
        .surface_context = &win,
        .acquire_timeout_ns = bound_ns,
    };
    umber_target *t = umber_window_target(b, surf, &wo, why, sizeof why);
    assert(t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    const umber_command fill = {
        .kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(70, 110, 150, 255)};
    const umber_frame fr = {.commands = &fill, .count = 1};

    bool done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    unsigned idle0 = device_wait_idle_calls;

    if (test_profile == NATIVE) {
        /* present_fences=on: 6 consecutive swapchain rebuilds with held present fences use zero vkDeviceWaitIdle. */
        held_fence_count = 0;
        timeout_held_fences = true;
        for (int i = 0; i < 6; i++) {
            assert(last_present_fence != VK_NULL_HANDLE);
            held_fences[held_fence_count++] = last_present_fence;
            assert(umber_target_resize(t, WIDTH + i + 1, HEIGHT));
            done = false;
            assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        }
        assert(device_wait_idle_calls == idle0);
        assert(live_swapchain_count > 1);
        held_fence_count = 0;
        timeout_held_fences = false;
        assert(umber_target_resize(t, WIDTH, HEIGHT));
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(device_wait_idle_calls == idle0);
        /* Drain with frames_in_flight draws so all prior slot serials and present fences signal and reclaim. */
        for (int i = 0; i < 2; i++) {
            done = false;
            assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        }
        assert(live_swapchain_count == 1 && device_wait_idle_calls == idle0);
    } else {
        /* present_fences=off: stalled front-lane submit fence during resize skips vkDeviceWaitIdle cleanly in bounded time. */
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        VkFence stalled = last_frame_submit_fence;
        assert(stalled != VK_NULL_HANDLE);
        /* Draw one more frame on the OTHER front-lane slot so slot(stalled) remains submitted while next slot is free. */
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        VkFence stalled2 = last_frame_submit_fence;
        assert(stalled2 != VK_NULL_HANDLE && stalled2 != stalled);

        held_fences[0] = stalled2;
        held_fence_count = 1;
        timeout_held_fences = true;
        assert(umber_target_resize(t, WIDTH + 4, HEIGHT));
        double t0 = monotonic_ms();
        assert(umber_draw(g, t, &fr, rec) == 1);
        double elapsed_ms = monotonic_ms() - t0;
        assert(elapsed_ms < 250.0);
        assert(device_wait_idle_calls == idle0);
        assert(!umber_vulkan_window_presented(t) && umber_vulkan_window_busy(t));
        assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY));
        assert(!umber_backend_lost(b) && live_swapchain_count == 2);

        /* Releasing the stalled fence allows the next draw to reclaim the deferred swapchain cleanly. */
        held_fence_count = 0;
        timeout_held_fences = false;
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_vulkan_window_presented(t) && live_swapchain_count == 1);

        /* Hard retirement fence error (VK_ERROR_OUT_OF_HOST_MEMORY) during legacy resize must fail draw, never present. */
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        VkFence err_fence = last_frame_submit_fence;
        assert(err_fence != VK_NULL_HANDLE);
        held_fences[0] = err_fence;
        held_fence_count = 1;
        timeout_held_fences = false;
        assert(umber_target_resize(t, WIDTH + 6, HEIGHT));
        idle0 = device_wait_idle_calls;
        assert(umber_draw(g, t, &fr, rec) == 0);
        assert(device_wait_idle_calls == idle0);
        assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
        held_fence_count = 0;
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_vulkan_window_presented(t) && live_swapchain_count == 1);
    }

    /* Stalled background submission must never enter vkDeviceWaitIdle during legacy resize or window close (both modes). */
    umber_target *bg = umber_background_target(b, 32, 32, why, sizeof why);
    assert(bg != NULL);
    window win_close = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t_close = open_target(b, &win_close);
    done = false;
    assert(draw_frame(g, t_close, &win_close, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_draw(g, bg, &fr, rec) == 1);
    VkFence bg_fence = last_frame_submit_fence;
    assert(bg_fence != VK_NULL_HANDLE);
    held_fences[0] = bg_fence;
    held_fence_count = 1;
    timeout_held_fences = true;

    idle0 = device_wait_idle_calls;
    if (test_profile == NOTE_10) {
        assert(umber_target_resize(t, WIDTH + 2, HEIGHT));
        assert(umber_draw(g, t, &fr, rec) == 1);
        assert(device_wait_idle_calls == idle0);
        assert(!umber_vulkan_window_presented(t) && umber_vulkan_window_busy(t));
        assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_BUSY));
    }
    umber_target_close(t_close);
    assert(device_wait_idle_calls == idle0);

    held_fence_count = 0;
    timeout_held_fences = false;
    for (int i = 0; i < 3; i++) {
        done = false;
        assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert(umber_vulkan_window_presented(t));
    }
    wl_surface_destroy(win_close.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    umber_target_close(bg);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    zero_validation(b);
    puts("Wayland bounded swapchain retirement OK");
}

static void check_pre_acquire_stale_check(wayland *wl, umber_backend *b, umber *g) {
    assert(strstr(umber_vulkan_describe(b), "present_wait=off") != NULL);
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    assert(umber_target_wait_presents(t, 1, UINT64_C(1000000)) == 1);

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    const umber_command cmd_text[2] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = WIDTH, .h = HEIGHT, .colour = RGBA(12, 24, 36, 255)},
        {.kind = UMBER_TEXT,
         .x = 6,
         .y = 8,
         .w = 24,
         .h = 24,
         .p = {13, 400},
         .text = "S",
         .length = 1,
         .colour = RGBA(255, 255, 255, 255)},
    };
    const umber_frame fr = {.commands = cmd_text, .count = 2};

    /* Prime a busy draw first to prove a subsequent stale skip clears umber_vulkan_window_busy. */
    force_acquire_result = VK_TIMEOUT;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(umber_vulkan_window_busy(t) && !umber_vulkan_window_presented(t));

    /* 1. Immediate stale check at entry skips before acquire, swapchain rebuild, or vkDeviceWaitIdle. */
    stale_probe probe = {.calls = 0, .trigger_at = 1};
    umber_target_set_stale_check(t, stale_probe_cb, &probe);
    unsigned acq0 = acquire_calls, idle0 = device_wait_idle_calls, gen0 = swapchain_gen;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(probe.calls == 1);
    assert(acquire_calls == acq0 && device_wait_idle_calls == idle0 && swapchain_gen == gen0);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
           (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));

    /* 2. Stale firing inside acquire() before make_swapchain skips without acquire or vkDeviceWaitIdle. */
    assert(umber_target_resize(t, WIDTH + 2, HEIGHT));
    probe = (stale_probe){.calls = 0, .trigger_at = 3};
    acq0 = acquire_calls;
    idle0 = device_wait_idle_calls;
    gen0 = swapchain_gen;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(probe.calls == 3);
    assert(acquire_calls == acq0 && device_wait_idle_calls == idle0 && swapchain_gen == gen0);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
           (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));

    /* 3. Stale firing after vkCreateSwapchainKHR skips without acquire or vkDeviceWaitIdle. */
    probe = (stale_probe){.calls = 0, .trigger_at = 4};
    acq0 = acquire_calls;
    idle0 = device_wait_idle_calls;
    gen0 = swapchain_gen;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(probe.calls == 4);
    assert(swapchain_gen == gen0 + 1 && acquire_calls == acq0 && device_wait_idle_calls == idle0);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
           (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));

    /* 3a. Stale firing during swapchain resource setup (post-make_swapchain, pre-acquire) skips without acquire. */
    assert(umber_target_resize(t, WIDTH + 4, HEIGHT));
    probe = (stale_probe){.calls = 0, .trigger_at = 5};
    acq0 = acquire_calls;
    idle0 = device_wait_idle_calls;
    gen0 = swapchain_gen;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(probe.calls == 5);
    assert(swapchain_gen == gen0 + 1 && acquire_calls == acq0 && device_wait_idle_calls == idle0);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
           (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));

    /* 3b. Repeated stale resizes bound live swapchains (never-acquired swapchains destroy immediately, zero idle). */
    idle0 = device_wait_idle_calls;
    acq0 = acquire_calls;
    for (int step = 0; step < 24; step++) {
        int next_w = step == 23 ? WIDTH : WIDTH + 6 + step;
        assert(umber_target_resize(t, next_w, HEIGHT));
        probe = (stale_probe){.calls = 0, .trigger_at = 4};
        assert(umber_draw(g, t, &fr, rec) == 1);
        assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
               (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));
        assert(live_swapchain_count <= 2);
    }
    assert(acquire_calls == acq0 && device_wait_idle_calls == idle0);

    /* 3c. Stale firing inside acquire() on a fresh swapchain skips with zero acquire and zero vkDeviceWaitIdle. */
    probe = (stale_probe){.calls = 0, .trigger_at = 3};
    acq0 = acquire_calls;
    idle0 = device_wait_idle_calls;
    gen0 = swapchain_gen;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(probe.calls == 3);
    assert(swapchain_gen == gen0 && acquire_calls == acq0 && device_wait_idle_calls == idle0);
    assert(!umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) ==
           (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));

    /* 4. Clearing stale check resumes normal drawing, reclaims deferred swapchain without needing another resize,
          and preserves deferred glyph uploads. */
    umber_target_set_stale_check(t, NULL, NULL);
    bool done = false;
    assert(draw_frame(g, t, &win, &fr, rec, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(umber_vulkan_window_presented(t) && !umber_vulkan_window_busy(t));
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE | UMBER_RECORD_BUSY)) == 0);
    assert(rec->glyph_bytes > 0);
    assert(live_swapchain_count == 1);

    /* 5. Offscreen target supports wait_presents (returns 1) and stale check cleanly. */
    char why[128] = "";
    umber_target *off = umber_offscreen_target(b, 32, 32, why, sizeof why);
    assert(off != NULL && umber_target_wait_presents(off, 0, UINT64_C(1000)) == 1);
    probe = (stale_probe){.calls = 0, .trigger_at = 1};
    umber_target_set_stale_check(off, stale_probe_cb, &probe);
    assert(umber_draw(g, off, &fr, rec) == 1);
    assert((rec->flags & (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE)) == (UMBER_RECORD_SKIPPED | UMBER_RECORD_STALE));
    umber_target_set_stale_check(off, NULL, NULL);
    umber_target_close(off);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    puts("Wayland pre-acquire stale-frame check OK");
}

static void check_present_wait_pacing_mode(wayland *wl, const char *font, const char *cache, int sim_mode) {
    test_sim_present_wait = sim_mode;
    test_device_enabled_wait2 = false;
    test_device_enabled_wait1 = false;
    test_sim_wait_for_present2 = sim_wait_for_present2;
    test_sim_wait_for_present = sim_wait_for_present1;
    sim_surface_present_id2 = true;
    sim_surface_present_wait2 = true;
    sim_wait_present_result = VK_SUCCESS;
    present_id2_calls = present_id1_calls = 0;
    last_present_id2 = last_present_id1 = 0;
    wait_present2_calls = wait_present1_calls = 0;
    last_wait_swapchain = VK_NULL_HANDLE;
    last_wait_present_id = 0;
    last_wait_timeout = 0;

    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    const umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .validation = false,
        .cpu = true,
        .cpu_lenses = true,
        .instance_extensions = extensions,
        .instance_extension_count = sizeof extensions / sizeof *extensions,
        .pipeline_cache_dir = cache,
    };
    const umber_face face = {.path = font, .weight = 400};
    char why[512] = "";
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    if (sim_mode == 2) {
        assert(test_device_enabled_wait2 && test_device_enabled_wait1);
        assert(strstr(umber_vulkan_describe(b), "present_wait=wait2") != NULL);
    } else if (sim_mode == 3) {
        assert(test_device_enabled_wait2 && !test_device_enabled_wait1);
        assert(strstr(umber_vulkan_describe(b), "present_wait=wait2") != NULL);
    } else {
        assert(!test_device_enabled_wait2 && test_device_enabled_wait1);
        assert(strstr(umber_vulkan_describe(b), "present_wait=wait1") != NULL);
    }
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);

    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    VkSwapchainKHR first_swap = last_created_swapchain;
    bool use_v2 = sim_mode >= 2;
    if (use_v2) {
        assert((last_swapchain_create_flags &
                (VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR | VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR)) ==
               (VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR | VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR));
        assert(strstr(umber_vulkan_describe_target(t), "present_wait=wait2") != NULL);
    } else {
        assert((last_swapchain_create_flags &
                (VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR | VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR)) == 0);
        assert(strstr(umber_vulkan_describe_target(t), "present_wait=wait1") != NULL);
    }

    /* Before any present, waiting with max_in_flight=0 or 1 returns 1 without invoking Vulkan wait. */
    assert(umber_target_wait_presents(t, 0, UINT64_C(50000)) == 1);
    assert(umber_target_wait_presents(t, 1, UINT64_C(50000)) == 1);
    assert(wait_present2_calls == 0 && wait_present1_calls == 0);

    bool done = false;
    assert(draw(g, t, &win, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert((use_v2 ? last_present_id2 : last_present_id1) == 1);
    /* After 1 present, max_in_flight=1 is already satisfied without waiting. */
    assert(umber_target_wait_presents(t, 1, UINT64_C(11111)) == 1);
    assert(wait_present2_calls == 0 && wait_present1_calls == 0);

    /* After 2nd present (ID=2), max_in_flight=1 waits on ID=1. */
    done = false;
    assert(draw(g, t, &win, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert((use_v2 ? last_present_id2 : last_present_id1) == 2);
    assert(umber_target_wait_presents(t, 1, UINT64_C(123456)) == 1);
    assert((use_v2 ? wait_present2_calls : wait_present1_calls) == 1);
    assert(last_wait_swapchain == first_swap && last_wait_present_id == 1 && last_wait_timeout == UINT64_C(123456));

    /* VK_SUBOPTIMAL_KHR returns 1; VK_TIMEOUT returns 0 cleanly without error or loss. */
    sim_wait_present_result = VK_SUBOPTIMAL_KHR;
    assert(umber_target_wait_presents(t, 1, UINT64_C(20000)) == 1);
    sim_wait_present_result = VK_TIMEOUT;
    assert(umber_target_wait_presents(t, 1, UINT64_C(30000)) == 0);
    assert(!umber_backend_lost(b) && !umber_vulkan_surface_lost(t));

    /* VK_ERROR_OUT_OF_DATE_KHR marks swapchain stale and returns 1; next draw recreates swapchain and resets ID to 1. */
    unsigned gen_before = swapchain_gen;
    sim_wait_present_result = VK_ERROR_OUT_OF_DATE_KHR;
    assert(umber_target_wait_presents(t, 1, UINT64_C(40000)) == 1);
    sim_wait_present_result = VK_SUCCESS;
    done = false;
    assert(draw(g, t, &win, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    assert(swapchain_gen == gen_before + 1);
    VkSwapchainKHR second_swap = last_created_swapchain;
    assert(second_swap != first_swap);
    assert((use_v2 ? last_present_id2 : last_present_id1) == 1);
    unsigned waits_before = use_v2 ? wait_present2_calls : wait_present1_calls;
    assert(umber_target_wait_presents(t, 1, UINT64_C(50000)) == 1);
    assert((use_v2 ? wait_present2_calls : wait_present1_calls) == waits_before);
    assert(umber_target_wait_presents(t, 0, UINT64_C(55555)) == 1);
    assert((use_v2 ? wait_present2_calls : wait_present1_calls) == waits_before + 1);
    assert(last_wait_swapchain == second_swap && last_wait_present_id == 1 && last_wait_timeout == UINT64_C(55555));

    /* When a surface declines wait2, fall back to wait1 if the device offers it (sim_mode=2), else off (sim_mode=3). */
    if (use_v2) {
        sim_surface_present_wait2 = false;
        assert(umber_target_resize(t, WIDTH + 4, HEIGHT));
        unsigned id2_before = present_id2_calls;
        unsigned id1_before = present_id1_calls;
        unsigned w2_before = wait_present2_calls;
        unsigned w1_before = wait_present1_calls;
        done = false;
        assert(draw(g, t, &win, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
        assert((last_swapchain_create_flags &
                (VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR | VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR)) == 0);
        assert(present_id2_calls == id2_before);
        if (sim_mode == 2) {
            assert(strstr(umber_vulkan_describe_target(t), "present_wait=wait1") != NULL);
            assert(present_id1_calls == id1_before + 1 && last_present_id1 == 1);
            assert(umber_target_wait_presents(t, 0, UINT64_C(10000)) == 1);
            assert(wait_present2_calls == w2_before && wait_present1_calls == w1_before + 1);
            assert(last_wait_present_id == 1 && last_wait_timeout == UINT64_C(10000));
        } else {
            assert(strstr(umber_vulkan_describe_target(t), "present_wait=off") != NULL);
            assert(present_id1_calls == id1_before);
            assert(umber_target_wait_presents(t, 0, UINT64_C(10000)) == 1);
            assert(wait_present2_calls == w2_before && wait_present1_calls == w1_before);
        }
        sim_surface_present_wait2 = true;
        assert(umber_target_resize(t, WIDTH, HEIGHT));
        done = false;
        assert(draw(g, t, &win, &done) && wl_display_roundtrip(wl->display) >= 0 && done);
    }

    /* VK_ERROR_SURFACE_LOST_KHR marks surface lost and returns -1; failed surface replacement keeps wait returning -1. */
    sim_wait_present_result = VK_ERROR_SURFACE_LOST_KHR;
    assert(umber_target_wait_presents(t, 0, UINT64_C(10000)) == -1);
    assert(umber_vulkan_surface_lost(t));
    sim_wait_present_result = VK_SUCCESS;
    fail_make_surface = true;
    assert(umber_draw(g, t, &FRAME, NULL) == 0);
    fail_make_surface = false;
    assert(umber_vulkan_surface_lost(t));
    assert(umber_target_wait_presents(t, 0, UINT64_C(10000)) == -1);

    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    umber_close(g);
    umber_backend_close(b);

    test_sim_present_wait = 0;
    test_sim_wait_for_present2 = NULL;
    test_sim_wait_for_present = NULL;
    sim_wait_present_result = VK_SUCCESS;
    printf("Wayland present-wait pacing OK (mode=%s)\n", sim_mode == 2   ? "wait2+wait1"
                                                         : sim_mode == 3 ? "wait2-only"
                                                                         : "wait1");
}

static void check_pixels(umber_target *t, int format) {
    unsigned char pixels[(WIDTH + 3) * (HEIGHT + 2) * 4];
    int w, h;
    assert(umber_target_captured(t, &w, &h) && w == WIDTH + 3 && h == HEIGHT + 2);
    assert(umber_target_read(t, pixels, sizeof pixels));
    assert(pixels[0] == 0 && pixels[1] == 0 && pixels[2] == 0 && pixels[3] == 0);
    const unsigned char *fill = pixels + (14 * w + 30) * 4;
    int red = format == VK_FORMAT_R8G8B8A8_UNORM ? 0 : 2;
    assert(fill[red] == 110 && fill[1] == 40 && fill[2 - red] == 20 && fill[3] == 128);
    int shadow = 0, gradient = 0, border = 0, arc = 0, text = 0, turned = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const unsigned char *p = pixels + (y * w + x) * 4;
            assert(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3]);
            if (p[3] == 0) {
                continue;
            }
            shadow += x == 6 && y >= 10 && y <= 20;
            gradient += x >= 44 && x < 56 && y >= 8 && y < 22;
            border += x >= 63 && x < 75 && y >= 8 && y < 22;
            arc += x >= 7 && x < 19 && y >= 28 && y < 40;
            text += x >= 27 && x < 59 && y >= 25 && y < 40;
            turned += x >= 60 && x < 74 && y >= 28 && y < 32;
        }
    }
    assert(shadow > 0 && gradient > 0 && border > 0 && arc > 0 && text > 0 && turned > 0);
}

static unsigned fd_count(void) {
    DIR *dir = opendir("/proc/self/fd");
    assert(dir != NULL);
    unsigned count = 0;
    while (readdir(dir) != NULL) {
        count++;
    }
    assert(closedir(dir) == 0);
    return count;
}

static void churn(wayland *wl, umber_backend *b, umber *g) {
    unsigned settled_fds = 0;
    for (int i = 0; i < CHURN; i++) {
        window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
        umber_target *t = open_target(b, &win);
        bool first = false, resized = false;
        assert(draw(g, t, &win, &first));
        assert(wl_display_roundtrip(wl->display) >= 0 && first);
        assert(umber_target_resize(t, WIDTH + 3, HEIGHT + 2));
        int format = umber_vulkan_capture_presented(t);
        assert(format == VK_FORMAT_R8G8B8A8_UNORM || format == VK_FORMAT_B8G8R8A8_UNORM);
        assert(draw(g, t, &win, &resized));
        assert(wl_display_roundtrip(wl->display) >= 0 && resized);
        assert(strstr(umber_vulkan_describe_target(t), "swapchain=83x44") != NULL);
        check_pixels(t, format);
        umber_target_close(t);
        wl_surface_destroy(win.surface);
        assert(wl_display_roundtrip(wl->display) >= 0);
        zero_validation(b);
        if (i == 0) {
            settled_fds = fd_count();
        }
        assert(fd_count() == settled_fds);
    }
    printf("Wayland target churn OK (%d create/present/resize/present/close cycles)\n", CHURN);
}

static double monotonic_ms(void) {
    struct timespec time;
    assert(clock_gettime(CLOCK_MONOTONIC, &time) == 0);
    return (double)time.tv_sec * 1000 + (double)time.tv_nsec / 1000000;
}

static double cycle(wayland *wl, const char *font, const char *cache, bool validation, bool seed, bool exercise_churn) {
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
    const umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .validation = validation,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .instance_extensions = extensions,
        .instance_extension_count = sizeof extensions / sizeof *extensions,
        .pipeline_cache_dir = cache,
        .get_instance_proc_addr = test_profile == NOTE_10 ? test_vk_proc : NULL,
    };
    const umber_face face = {.path = font, .weight = 400};
    char why[512] = "";
    double start = monotonic_ms();
    if (test_profile == NATIVE) {
        assert(umber_vulkan_load(why, sizeof why));
    }
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    if (b == NULL) {
        fprintf(stderr, "Vulkan open: %s\n", why);
    }
    assert(b != NULL);
    double backend_ms = monotonic_ms() - start;
    const char *description = umber_vulkan_describe(b);
    assert(strstr(description, test_profile == NOTE_10 ? "present_fences=off" : "present_fences=on"));
    assert(strstr(description, seed ? "pipeline_cache=absent" : "pipeline_cache=loaded") != NULL);
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    bool done = false;
    assert(draw(g, t, &win, &done));
    assert(wl_display_roundtrip(wl->display) >= 0 && done);
    double elapsed = monotonic_ms() - start;
    umber_target_close(t);
    wl_surface_destroy(win.surface);
    assert(wl_display_roundtrip(wl->display) >= 0);
    if (exercise_churn) {
        check_destroyed_attachment(wl);
        check_skipped_present(wl, b, g);
        check_direct_and_lens_transitions(wl, b, g);
        check_swapchain_growth_clear_fold(wl, b, g);
        check_window_clear_fold_nan_and_saturation(wl, b, g);
        check_window_clear_fold_overlay_and_skip(wl, b, g);
        check_recovered_capture_size_change(wl, b, g);
        check_recovered_presented_format_change(wl, b, g);
        check_live_presented_capture_recovery_format_change(wl, b, g);
        check_unsubmit_failed_wait_keeps_semaphore(wl, b, g);
        check_unsubmit_rejected_wait_and_reset_fence(wl, b, g, font, cache);
        check_retired_swapchain_surface_order(wl, b, g);
        check_direct_capture_bookkeeping(wl, b, g);
        check_window_extent_limits(wl, font, cache);
        check_active_window_recovery(wl, font, cache);
        check_submitted_capture(wl, b, g);
        check_bounded_wsi_wait(wl, b, g);
        check_poll_record_and_backend_info(wl, b, g, font, cache);
        check_bounded_swapchain_retirement(wl, b, g);
        check_pre_acquire_stale_check(wl, b, g);
        if (test_profile == NATIVE) {
            check_present_wait_pacing_mode(wl, font, cache, 2);
            check_present_wait_pacing_mode(wl, font, cache, 3);
            check_present_wait_pacing_mode(wl, font, cache, 1);
        }
        puts("Wayland sanitized target churn starting");
        fflush(stdout);
        churn(wl, b, g);
        puts("Wayland sanitized full-backend reopen phase");
        fflush(stdout);
    }
    umber_close(g);
    zero_validation(b);
    umber_backend_close(b);
    if (!seed) {
        printf("Warm cache (%s): loader + backend %.2f ms, through first Wayland present %.2f ms\n",
               validation ? "validation" : "fresh process", backend_ms, elapsed);
    }
    return elapsed;
}

int main(int argc, char **argv) {
    if (argc < 4 || argc > 5) {
        fprintf(stderr, "usage: %s FONT.ttf CACHE_DIR seed|reopen|latency|note10|oom [ICD_LIBRARY]\n", argv[0]);
        return 2;
    }
#ifdef UMBER_TEST_WRAP_REALLOC
    if (strcmp(argv[3], "oom") == 0) {
        check_realloc_oom_teardown_guards(argv[1], argv[2]);
        return 0;
    }
#endif
    bool seed = strcmp(argv[3], "seed") == 0;
    if (strcmp(argv[3], "note10") == 0) {
        test_profile = NOTE_10;
    }
    bool reopen = strcmp(argv[3], "reopen") == 0 || test_profile == NOTE_10;
    assert(seed || reopen || strcmp(argv[3], "latency") == 0);
    assert(reopen == (argc == 5));
    if (reopen) {
        /* Keep driver globals reachable to LeakSanitizer across loader dlclose calls. */
        void *icd = dlopen(argv[4], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        if (icd == NULL) {
            fprintf(stderr, "loading ICD %s: %s\n", argv[4], dlerror());
        }
        assert(icd != NULL && dlclose(icd) == 0);
    }
    unsigned process_fds = fd_count();
    if (reopen) {
        check_active_window_retained_image_limit(argv[1], argv[2]);
        check_unconfirmed_teardown_keeps_handles(argv[1], argv[2]);
    }
    wayland wl = {0};
    wayland_open(&wl);
    unsigned starting_fds = fd_count();
    if (reopen) {
        double total = 0;
        for (int i = 0; i < REOPENS; i++) {
            total += cycle(&wl, argv[1], argv[2], true, false, i == 0);
            assert(fd_count() == starting_fds);
        }
        printf("Vulkan overlay teardown OK (%d validation-enabled full cycles, mean %.2f ms to first present)\n",
               REOPENS, total / (double)REOPENS);
    } else {
        cycle(&wl, argv[1], argv[2], false, seed, false);
        assert(fd_count() == starting_fds);
    }
    wayland_close(&wl);
    assert(wl.resized_surfaces == (reopen ? CHURN : 0));
    assert(fd_count() == process_fds);
    return 0;
}
