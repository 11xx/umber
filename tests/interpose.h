/* Vulkan entry-point interposition helper for standalone tests (linked with -rdynamic).
 * Include first so _GNU_SOURCE enables RTLD_NEXT. */
#ifndef UMBER_TEST_INTERPOSE_H
#define UMBER_TEST_INTERPOSE_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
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
PFN_vkVoidFunction VKAPI_CALL test_vk_proc(VkInstance instance, const char *name);

#define REAL(name) ((PFN_##name)umber_test_next(#name))

#endif
