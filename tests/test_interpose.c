/* Interposed Vulkan tests (linked with -rdynamic): device ranking and per-call error clearing.
 * Usage: test_interpose FONT.ttf */
#include "interpose.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <stdbool.h>
#include <string.h>

typedef struct listed {
    bool real;
    VkPhysicalDeviceType type;
    uint32_t api;
} listed;

typedef struct list {
    const char *name;
    bool cpu;
    int count;
    listed devices[4];
} list;

#define REAL_AS(t) {true, VK_PHYSICAL_DEVICE_TYPE_##t, VK_API_VERSION_1_3}
#define NAMED(t, api) {false, VK_PHYSICAL_DEVICE_TYPE_##t, api}

static const list LISTS[] = {
    {"integrated-before-cpu", false, 2, {REAL_AS(INTEGRATED_GPU), NAMED(CPU, VK_API_VERSION_1_3)}},
    {"integrated-before-discrete-below-1.3", false, 2, {NAMED(DISCRETE_GPU, VK_API_VERSION_1_2), REAL_AS(INTEGRATED_GPU)}},
    {"virtual-before-cpu", false, 3, {NAMED(CPU, VK_API_VERSION_1_3), REAL_AS(VIRTUAL_GPU), NAMED(CPU, VK_API_VERSION_1_3)}},
    {"discrete-before-integrated", false, 3, {NAMED(INTEGRATED_GPU, VK_API_VERSION_1_3), REAL_AS(DISCRETE_GPU), NAMED(VIRTUAL_GPU, VK_API_VERSION_1_3)}},
    {"cpu-asked-for", true, 2, {NAMED(DISCRETE_GPU, VK_API_VERSION_1_3), REAL_AS(CPU)}},
};

static const list *active_list = NULL;
static VkPhysicalDevice real_device = VK_NULL_HANDLE;
static char fake_handles[4];
static VkResult fail_create_image = VK_SUCCESS;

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
        *count = (uint32_t)active_list->count;
        return VK_SUCCESS;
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
    if (l == NULL || l->real) {
        REAL(vkGetPhysicalDeviceProperties)(d, p);
    } else {
        *p = (VkPhysicalDeviceProperties){.apiVersion = l->api};
    }
    if (l == NULL) {
        return;
    }
    p->deviceType = l->type;
    snprintf(p->deviceName, sizeof p->deviceName, "%s", l->real ? "ranked-real-device" : "ranked-fake-device");
}

void vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice d, VkPhysicalDeviceMemoryProperties *m) {
    const listed *l = lookup_device(d);
    if (l == NULL || l->real) {
        REAL(vkGetPhysicalDeviceMemoryProperties)(d, m);
    } else {
        *m = (VkPhysicalDeviceMemoryProperties){0};
    }
}

void vkGetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice d, uint32_t *count, VkQueueFamilyProperties *out) {
    const listed *l = lookup_device(d);
    if (l == NULL || l->real) {
        REAL(vkGetPhysicalDeviceQueueFamilyProperties)(d, count, out);
    } else {
        *count = 0;
    }
}

VkResult vkCreateImage(VkDevice d, const VkImageCreateInfo *info, const VkAllocationCallbacks *a, VkImage *image) {
    if (fail_create_image != VK_SUCCESS) {
        VkResult r = fail_create_image;
        fail_create_image = VK_SUCCESS;
        return r;
    }
    return REAL(vkCreateImage)(d, info, a, image);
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
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = g != NULL ? umber_offscreen_target(b, 32, 32, why, sizeof why) : NULL;
    assert(t != NULL);

    fail_create_image = VK_ERROR_UNKNOWN;
    assert(umber_target_resize(t, 64, 64) == 0);

    uint8_t pixels[8 * 8 * 4] = {0};
    fail_create_image = VK_ERROR_INITIALIZATION_FAILED;
    assert(umber_image(g, 1, 8, 8, pixels) == 0);
    assert(strstr(umber_error(g), "VkResult -3") != NULL);
    assert(strstr(umber_error(g), "VkResult -13") == NULL);

    umber_target_close(t);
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
    umber_vulkan_options opts = {.frames_in_flight = 1, .validation = true, .cpu = true,
                                 .get_instance_proc_addr = validation_proc};
    char why[512] = "";
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "vkCreateDebugUtilsMessengerEXT") != NULL && strstr(why, "VkResult -3") != NULL);
    hide_messenger = true;
    assert(umber_vulkan_open(&opts, why, sizeof why) == NULL);
    assert(strstr(why, "loader has no vkCreateDebugUtilsMessengerEXT") != NULL);
    assert(dlclose(loader) == 0);
    puts("test_interpose validation registration OK");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s FONT.ttf | --validation-registration\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "--validation-registration") == 0) {
        test_validation_registration();
        return 0;
    }
    test_device_ranking();
    test_per_call_error_clearing(argv[1]);
    printf("test_interpose OK\n");
    return 0;
}
