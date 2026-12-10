/* Vulkan entry-point interposition helper for standalone tests (linked with -rdynamic).
 * Include first so _GNU_SOURCE enables RTLD_NEXT. */
#ifndef UMBER_TEST_INTERPOSE_H
#define UMBER_TEST_INTERPOSE_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <stdbool.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>

static inline void *umber_test_next(const char *name) {
    void *fn = dlsym(RTLD_NEXT, name);
    if (fn == NULL) {
        fprintf(stderr, "no %s behind test interposer\n", name);
        abort();
    }
    return fn;
}

enum test_vk_profile {
    NATIVE,
    NOTE_10,
    NO_TIMELINE,
    OLD_LOADER,
    OLD_DEVICE,
    EXTENSIONS_11,
    MIXED_12,
    NO_PUSH_13,
    NO_HOST_RESET
};
extern enum test_vk_profile test_profile;
extern uint32_t test_driver_version;
extern uint32_t test_max_viewport[2];
extern uint32_t test_max_framebuffer[2];
typedef struct test_fake_device {
    VkPhysicalDevice handle;
    VkPhysicalDeviceType type;
    uint32_t api;
    uint32_t max_viewport;
    bool offers_swapchain;
    bool can_present;
    bool lacks_transfer_dst;
    bool lacks_blit_dst;
    bool backed_by_real;
} test_fake_device;
extern const test_fake_device *test_fake_devices;
extern uint32_t test_fake_device_count;
extern VkPhysicalDeviceType test_real_device_type;
extern VkPhysicalDevice test_real_physical_device;
extern VkPhysicalDevice test_strip_blit_dst_device;
extern void (*test_on_create_device)(VkPhysicalDevice d);
extern uint32_t test_extra_graphics_families;
extern uint32_t test_last_device_queue_family;
extern int test_sim_present_wait; /* 0 = off, 1 = wait1 only, 2 = wait2 + wait1 */
extern bool test_device_enabled_wait2;
extern bool test_device_enabled_wait1;
extern PFN_vkWaitForPresentKHR test_sim_wait_for_present;
extern PFN_vkWaitForPresent2KHR test_sim_wait_for_present2;
PFN_vkVoidFunction VKAPI_CALL test_vk_proc(VkInstance instance, const char *name);

#define REAL(name) ((PFN_##name)umber_test_next(#name))

#endif
