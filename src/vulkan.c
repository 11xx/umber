/* umber's Vulkan backend (umber_vulkan.h). Each target is an image of its own the frame draws into;
 * a lens's backdrop is taken from it in a pass break, averaged down and blurred into the lens's own
 * textures, and the frame's pass resumes over it. At its end the target is blitted to a window's
 * swapchain image or kept for reading back. Every texture is a slot of one descriptor array the
 * instances index, a copy of it for each frame of the ring: a slot changed is written into a
 * frame's copy only once that frame's earlier work has finished, and a texture let go is freed
 * only once every frame drawn while it was held has finished. Images and the atlas upload before
 * the frame's first pass.
 *
 * Frames run on two lanes, each with its ring of slots (commands, fence, descriptor set, instances,
 * lens textures), its queue and a timeline its frames signal with their serials. The front lane
 * draws windows and offscreen targets; the background lane draws background targets, on a queue of
 * its own where the drawing family gives two. A background frame waits on the GPU for the front
 * frames submitted before it, so it reads what they took up; a front frame never waits for a
 * background one, unless it names an image a background frame took up that has not finished. A
 * background frame takes up only the images it names and draws no text, so the atlas is the front
 * lane's alone.
 *
 * A window's presentation lasts past its frame's fence: a swapchain made again keeps the one before
 * and its present semaphores until every present to them has finished, which the fence each present
 * takes proves (swapchain maintenance, without which no window target is made), and until the frames
 * that signalled those semaphores have finished, which their own fences prove. A present that takes
 * no fence, or that the driver does not enqueue, has its swapchain made again in its place.
 *
 * The pipelines are made at open on a thread of their own, through a pipeline cache kept in a file
 * of the directory the caller names, and the first frame drawn waits for them.
 *
 * The backend recovers from what it can behind its operations. A lost device, or one whose pipelines
 * cannot be made, is closed and opened again (recover): every target is made again on the new device,
 * a window's on its own surface, and the frame that met the loss is drawn again; images go up again
 * from the pixels the backend keeps of each, as frames draw them, and the atlas whole with the next
 * frame that draws text. A call that runs out of memory is tried once more after the backend frees
 * what it can make again (reclaim). A window's lost surface is made anew through the caller's maker.
 * Each recovery is counted in the frames' records. */
#define _GNU_SOURCE /* O_TMPFILE, linkat with AT_EMPTY_PATH, dladdr */
#define VK_NO_PROTOTYPES /* every entry point is the loader's, found at run time */
#include "umber_vulkan.h"
#include "backend.h"
#include "shaders.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <time.h>
#include <unistd.h>

enum {
    RING = 3,                                  /* the front lane's slots */
    BACK = 2,                                  /* the background lane's, after them */
    SLOTS = RING + BACK,
    LENS_SLOTS = UMBER_IMAGES + 1,             /* where the lenses' textures start in the array */
    TEXTURES = LENS_SLOTS + RING * UMBER_MAX_LENSES,
    QUERIES = 2 * UMBER_MAX_PASSES + 4,
    MAX_SWAP = 8,
    PAGE = 4 << 20,                            /* a staging page's bytes, unless one upload needs more */
    KEPT_PAGES = 4,                            /* staging pages kept once their uploads have finished */
};

enum { FRONT, BACKGROUND };
/* what a backend recovered from, as its records count it */
enum { RECOVERED_DEVICES, RECOVERED_MEMORY, RECOVERED_SURFACES, RECOVERED_CPU };

/* the Vulkan loader ---------------------------------------------------------------------------- */

/* Every entry point is found at run time, so a process with no Vulkan loader runs all the same and
 * umber_vulkan_open gives the reason. The loader is found once for the process: the caller's
 * (umber_vulkan_options.get_instance_proc_addr), else libvulkan.so.1. The entry points that need no
 * instance come from its vkGetInstanceProcAddr with none; the rest from an instance's, which gives
 * the loader's trampolines, dispatching for every instance and device. The surface's are given only
 * by an instance that enabled VK_KHR_surface, so they are sought again at each instance until one
 * gives them. An entry point the process defines ahead of the loader, as a check's interposer does,
 * is taken in the loader's place. */
#define GLOBAL_ENTRIES(X) X(vkCreateInstance) X(vkEnumerateInstanceExtensionProperties)
#define SURFACE_ENTRIES(X)                                                                                         \
    X(vkDestroySurfaceKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR)      \
    X(vkGetPhysicalDeviceSurfacePresentModesKHR) X(vkGetPhysicalDeviceSurfaceSupportKHR)
#define INSTANCE_ENTRIES(X)                                                                                        \
    X(vkAcquireNextImageKHR) X(vkAllocateCommandBuffers) X(vkAllocateDescriptorSets) X(vkAllocateMemory)             \
    X(vkBeginCommandBuffer) X(vkBindBufferMemory) X(vkBindImageMemory) X(vkCmdBeginRendering)                        \
    X(vkCmdBindDescriptorSets) X(vkCmdBindPipeline) X(vkCmdBlitImage) X(vkCmdClearColorImage)                        \
    X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdDraw) X(vkCmdEndRendering) X(vkCmdPipelineBarrier2)  \
    X(vkCmdPushConstants) X(vkCmdResetQueryPool) X(vkCmdSetScissor) X(vkCmdSetViewport) X(vkCmdWriteTimestamp2)      \
    X(vkCreateBuffer) X(vkCreateCommandPool) X(vkCreateDescriptorPool) X(vkCreateDescriptorSetLayout)                \
    X(vkCreateDevice) X(vkCreateFence) X(vkCreateGraphicsPipelines) X(vkCreateImage) X(vkCreateImageView)            \
    X(vkCreatePipelineCache) X(vkCreatePipelineLayout) X(vkCreateQueryPool) X(vkCreateSampler)                       \
    X(vkCreateSemaphore) X(vkCreateShaderModule) X(vkCreateSwapchainKHR) X(vkDestroyBuffer)                          \
    X(vkDestroyCommandPool) X(vkDestroyDescriptorPool) X(vkDestroyDescriptorSetLayout) X(vkDestroyDevice)            \
    X(vkDestroyFence) X(vkDestroyImage) X(vkDestroyImageView) X(vkDestroyInstance) X(vkDestroyPipeline)              \
    X(vkDestroyPipelineCache) X(vkDestroyPipelineLayout) X(vkDestroyQueryPool) X(vkDestroySampler)                   \
    X(vkDestroySemaphore) X(vkDestroyShaderModule) X(vkDestroySwapchainKHR) X(vkDeviceWaitIdle)                      \
    X(vkEndCommandBuffer) X(vkEnumerateDeviceExtensionProperties) X(vkEnumeratePhysicalDevices) X(vkFreeMemory)      \
    X(vkGetBufferMemoryRequirements) X(vkGetDeviceProcAddr) X(vkGetDeviceQueue) X(vkGetFenceStatus)                  \
    X(vkGetImageMemoryRequirements) X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceFormatProperties)           \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceProperties2)        \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPipelineCacheData) X(vkGetQueryPoolResults)                   \
    X(vkGetSwapchainImagesKHR) X(vkMapMemory) X(vkQueuePresentKHR) X(vkQueueSubmit2) X(vkResetCommandPool)           \
    X(vkResetFences) X(vkUpdateDescriptorSets) X(vkWaitForFences)
#define DECLARE(f) static PFN_##f f;
static PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
GLOBAL_ENTRIES(DECLARE)
SURFACE_ENTRIES(DECLARE)
INSTANCE_ENTRIES(DECLARE)
#undef DECLARE

static struct {
    mtx_t lock;
    bool tried;
    void *library;       /* the loader's handle, to tell its entry points from an interposer's */
    char error[384];     /* why there is no loader, or it lacks an entry point */
} loader;
static once_flag loader_lock_made = ONCE_FLAG_INIT;
static void make_loader_lock(void) { mtx_init(&loader.lock, mtx_plain); }

static PFN_vkVoidFunction entry(VkInstance instance, const char *name) {
    void *own = dlsym(RTLD_DEFAULT, name);
    if (own != NULL && loader.library != NULL && own != dlsym(loader.library, name)) return (PFN_vkVoidFunction)own;
    return vkGetInstanceProcAddr(instance, name);
}

/* Finds the loader, GIVEN's or libvulkan.so.1, and its global entry points, once for the process.
 * Gives false with the reason in WHY. */
static bool load_vulkan(PFN_vkGetInstanceProcAddr given, char *why, size_t why_size) {
    call_once(&loader_lock_made, make_loader_lock);
    mtx_lock(&loader.lock);
    if (!loader.tried) {
        loader.tried = true;
        Dl_info found;
        if (given != NULL) {
            vkGetInstanceProcAddr = given;
            /* made global, so an interposer's RTLD_NEXT finds the loader behind it */
            if (dladdr((void *)given, &found) && found.dli_fname != NULL)
                loader.library = dlopen(found.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_GLOBAL);
        } else if ((loader.library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_GLOBAL)) == NULL) {
            const char *said = dlerror();
            snprintf(loader.error, sizeof loader.error, "no Vulkan loader: %s", said != NULL ? said : "libvulkan.so.1");
        } else if ((vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)dlsym(loader.library, "vkGetInstanceProcAddr")) == NULL) {
            snprintf(loader.error, sizeof loader.error, "the Vulkan loader has no vkGetInstanceProcAddr");
        }
#define GLOBAL(f)                                                                                         \
    if (loader.error[0] == '\0' && (f = (PFN_##f)entry(VK_NULL_HANDLE, #f)) == NULL)                     \
        snprintf(loader.error, sizeof loader.error, "the Vulkan loader has no %s", #f);
        if (loader.error[0] == '\0') {
            GLOBAL_ENTRIES(GLOBAL)
        }
#undef GLOBAL
    }
    bool loaded = loader.error[0] == '\0';
    if (!loaded) snprintf(why, why_size, "%s", loader.error);
    if (loaded && given != NULL && given != vkGetInstanceProcAddr) {
        snprintf(why, why_size, "another Vulkan loader than the one umber draws through");
        loaded = false;
    }
    mtx_unlock(&loader.lock);
    return loaded;
}

bool umber_vulkan_load(char *why, size_t why_size) { return load_vulkan(NULL, why, why_size); }

/* Finds through INSTANCE the entry points not yet found, those of its surfaces where SURFACES says it
 * makes them. Gives false with the one missing in WHY. */
static bool load_instance(VkInstance instance, bool surfaces, char *why, size_t why_size) {
    mtx_lock(&loader.lock);
    const char *missing = NULL;
#define FIND(f)                                                                     \
    if (f == NULL) f = (PFN_##f)entry(instance, #f);                                \
    if (f == NULL && missing == NULL) missing = #f;
    INSTANCE_ENTRIES(FIND)
    if (surfaces) {
        SURFACE_ENTRIES(FIND)
    }
#undef FIND
    mtx_unlock(&loader.lock);
    if (missing != NULL) snprintf(why, why_size, "the Vulkan loader has no %s", missing);
    return missing == NULL;
}

/* What lay at the pipeline cache's path at open. Only a file that begins with umber's header, matches
 * the device and driver, and is whole is read; nothing that lies there is ever replaced. */
enum found { CACHE_NONE, CACHE_ABSENT, CACHE_LOADED, CACHE_STALE, CACHE_CORRUPT, CACHE_FOREIGN };
static const char *const FOUND[] = {"none", "absent", "loaded", "stale", "corrupt", "foreign"};

typedef struct image {
    VkImage image;
    VkImageView view;
    VkDeviceMemory memory;
    VkImageLayout layout;
    int w, h;
    VkFormat format;
} image;

typedef struct buffer {
    VkBuffer buffer;
    VkDeviceMemory memory;
    void *mapped;
    VkDeviceSize size;
} buffer;

/* Host memory that images' pixels are staged in, a stretch an upload, one after another. A page
 * whose uploads have all finished or gone starts again from its beginning, so allocating and freeing
 * host memory, either of which can stall, happens only as the most staged at once grows. */
typedef struct page {
    buffer buf;
    VkDeviceSize used;
    uint32_t holders;             /* the uploads holding a stretch of it */
} page;

/* An image waiting for its upload, and its pixels staged at OFFSET in page PAGE: one at most for
 * each slot, the image it holds now, so an upload always copies into the image its staging was
 * filled for. */
typedef struct pending {
    uint32_t slot;
    uint32_t page;
    VkDeviceSize offset;
} pending;

/* An image or a buffer let go, freed once each lane's frames up to its SERIAL have finished. */
typedef struct retired {
    image im;
    buffer buf;
    uint64_t serial[2];
} retired;

typedef struct vk vk;

/* A swapchain let go, or a present fence replaced, and the present semaphores and fences that went
 * with it: freed once every one of FENCES has signalled and the front lane has finished frame
 * SERIAL, the last that may have signalled one of SEMAPHORES. */
typedef struct presented {
    VkSwapchainKHR swapchain;
    VkSemaphore semaphores[MAX_SWAP];
    VkFence fences[MAX_SWAP];
    uint32_t semaphore_count, fence_count;
    uint64_t serial;
} presented;

/* A lane of frames: its slots, the queue it submits to, and the timeline its frames signal. */
typedef struct lane {
    int first, count;             /* its slots, and how many of them a frame may take */
    uint32_t next;                /* the slot the next frame takes */
    VkQueue queue;
    VkSemaphore timeline;         /* signalled with each frame's serial as it finishes */
    uint64_t submitted, completed; /* frames submitted, and the newest known finished */
} lane;

/* A frame kept for reading back: what a device opened again draws once more before it is read. */
typedef struct kept_frame {
    umber_instance *instances;
    umber_op *ops;
    uint32_t instance_count, op_count;
    float clear[4];
    uint64_t frame;
    bool presented;               /* kept as the swapchain image it presented */
    uint64_t images_given;        /* the backend's as it was kept */
} kept_frame;

typedef struct target {
    umber_target base;
    vk *v;
    struct target *next;          /* the backend's targets, every one made again on a device opened again */
    int w, h;
    image image;                  /* what the frame draws into */
    buffer readback;
    bool capture, capture_presented;
    bool captured;                /* the last frame drawn into it was copied out */
    int captured_w, captured_h;   /* at the size it was drawn */
    uint64_t captured_serial;     /* the frame copied out, in its lane */
    int last;                     /* the slot of the last frame drawn into it, or -1 */
    int lane;                     /* FRONT, or BACKGROUND for a background target */
    /* a window's */
    VkSurfaceKHR surface;
    VkSwapchainKHR swapchain;
    VkImage swap_images[MAX_SWAP];
    VkSemaphore rendered[MAX_SWAP];
    VkFence presented[MAX_SWAP];  /* each image's last present's fence */
    uint32_t swap_count;
    VkFormat swap_format, wanted_format;
    bool vsync, transparent, swap_readable;
    bool alpha_offered;           /* the surface offers premultiplied composite alpha */
    bool surface_lost;            /* the surface was lost: nothing presents to it again */
    bool stale;                   /* the swapchain is to be made again before the next frame */
    uint32_t made;                /* how many times the swapchain was made */
    VkSurfaceKHR (*make_surface)(void *context, VkInstance instance); /* a lost surface's replacement */
    void *surface_context;
    kept_frame kept;              /* the frame captured last, as drawn */
    bool redraw;                  /* the kept frame was lost with its device, and is drawn again before it is read */
    char described[512];
} target;

typedef struct slot {
    int lane;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkFence fence;
    VkSemaphore acquired;
    bool submitted;
    uint64_t serial;              /* the frame it holds, counted from 1 in its lane */
    uint64_t frame;               /* that frame's number in its record (umber_plan.frame) */
    VkDescriptorSet set;
    buffer instances;
    buffer staging;               /* the atlas's changed rows */
    VkQueryPool queries;
    uint32_t query_count;
    char names[UMBER_MAX_PASSES][24];
    uint32_t elements[UMBER_MAX_PASSES];
    uint32_t pass_count;
    image low[UMBER_MAX_LENSES], other[UMBER_MAX_LENSES];
    pending *done;                /* uploads to free once this slot's frame has finished */
    uint32_t done_count;
} slot;

struct vk {
    umber_backend base;
    char error[512];
    char described[768];
    VkInstance instance;
    VkDebugUtilsMessengerEXT messenger;
    atomic_uint errors, warnings;  /* counted on whichever thread the layer reports from */
    VkPhysicalDevice physical;
    VkPhysicalDeviceMemoryProperties memory_types;
    float period;                 /* nanoseconds a timestamp tick */
    VkDevice device;
    uint32_t family;
    bool own_queue;               /* the background lane has a queue of its own */
    bool presents;                /* the device has its swapchain extension */
    bool present_fences;          /* a present can take a fence (swapchain maintenance): window targets need it */
    PFN_vkReleaseSwapchainImagesKHR release_images; /* gives back an image acquired and not presented */
    bool lost;                    /* a call gave VK_ERROR_DEVICE_LOST: no frame is drawn again */
    presented *presented;         /* presentation let go, waiting for its presents to finish */
    uint32_t presented_count, presented_capacity;
    uint64_t memory;
    int frames;                   /* frames in flight */
    image textures[UMBER_IMAGES + 1];
    uint8_t stale[UMBER_IMAGES + 1]; /* a bit for each slot whose copy of the texture is out of date */
    pending *pending;
    uint32_t pending_count, pending_capacity;
    retired *retired;
    uint32_t retired_count, retired_capacity;
    page *pages;                  /* images' staging; an entry whose buffer is gone is free */
    uint32_t page_count;
    uint64_t taken_back[UMBER_IMAGES + 1]; /* the background frame that took each image up, 0 for a front one */
    uint64_t taken_back_latest;   /* the newest of them */
    lane lanes[2];
    VkSampler sampler;
    VkDescriptorSetLayout set_layout, lens_layout;
    VkDescriptorPool pool;
    VkPipelineLayout shapes_layout, lens_pipeline_layout;
    VkPipeline shapes, punch, down, blur;
    VkPipelineCache cache;
    char *cache_path;             /* the file the pipeline cache is kept in (cache_name), or NULL */
    void *cache_data;             /* what it held, validated, or NULL */
    size_t cache_size;
    int cache_found;              /* found: what lay at cache_path at open */
    /* the pipelines are made on a thread of their own (make_on_thread) */
    thrd_t making;
    bool making_started, making_joined, pipelines_made;
    bool maker_lost;              /* the maker saw the device lost; read once that thread is joined */
    char maker_error[256];
    PFN_vkCmdPushDescriptorSetKHR push_descriptor;
    slot slots[SLOTS];
    int last;                     /* the slot of the frame drawn last, or -1 */
    /* what opening the device again takes (recover) */
    bool cpu;                     /* the device runs on the CPU */
    bool cpu_retry;               /* a device on the CPU in place of a GPU that does not open or cannot present */
    bool validation, surfaces;    /* the validation layer is on; the instance makes surfaces */
    const char *surface_maintenance; /* the instance's surface maintenance extension, or NULL */
    char *cache_dir;              /* umber_vulkan_options.pipeline_cache_dir, or NULL */
    bool cache_kept;              /* the pipeline cache was written, or is not to be */
    bool unrecoverable;           /* the device was lost and none opened again: no frame is drawn */
    bool unproven;                /* the device was opened again and has drawn no frame since */
    char retried[384];            /* why a device on the CPU draws in the GPU's place, or empty */
    uint32_t recovered[4];        /* by what was recovered from (RECOVERED_DEVICES ...) */
    target *targets;
    /* each image's pixels, so it can go up again: on a device opened again, or once reclaim freed it */
    struct { uint8_t *rgba; int w, h; } kept[UMBER_IMAGES + 1];
    bool evicted[UMBER_IMAGES + 1]; /* kept, with no image on the device until a frame draws it */
    uint32_t evicted_count;
    uint64_t images_given;        /* images given or dropped since open */
    uint64_t given_at[UMBER_IMAGES + 1]; /* images_given as each was last given or dropped */
    const uint8_t *atlas;         /* the core's atlas pixels, as the last front plan gave them */
    bool atlas_whole;             /* the next front frame uploads the whole atlas */
    bool starved;                 /* the last failure was for want of memory */
    bool reclaiming;
    int drawing;                  /* the slot a frame is being made in, which reclaim leaves alone, or -1 */
    const umber_plan *plan;       /* the plan being drawn, whose images reclaim keeps */
    /* what is being made while a call in it runs out of memory, which reclaim leaves alone: the
     * buffer being made, the image slot whose upload is being made, with its image, staging and
     * pending entry, and the slot whose lens textures are being fitted (-1 for none) */
    const buffer *making_buffer;
    uint32_t uploading;
    int fitting;
};

static uint64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

/* Whether this thread is the one making the pipelines, whose failures it keeps apart. */
static _Thread_local bool on_maker;

/* What a failure that a person can act on means, after its number; "" for the rest. */
static const char *result_meaning(VkResult r) {
    switch (r) {
    case VK_ERROR_INCOMPATIBLE_DRIVER: return " (no Vulkan driver installed runs it)";
    case VK_ERROR_LAYER_NOT_PRESENT: return " (a layer asked for is not installed)";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return " (an extension asked for is not offered)";
    case VK_ERROR_INITIALIZATION_FAILED: return " (the driver did not start)";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return " (out of host memory)";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return " (out of device memory)";
    default: return "";
    }
}

static bool check(vk *v, VkResult r, const char *what) {
    if (r == VK_ERROR_DEVICE_LOST) {
        /* said whatever was said before: nothing else matters once the device is gone */
        bool *lost = on_maker ? &v->maker_lost : &v->lost;
        if (!*lost) {
            snprintf(on_maker ? v->maker_error : v->error, on_maker ? sizeof v->maker_error : sizeof v->error,
                     "%s: the device was lost (VkResult %d)", what, r);
        }
        *lost = true;
        return false;
    }
    if (r != VK_SUCCESS) {
        if (!on_maker) v->starved = r == VK_ERROR_OUT_OF_HOST_MEMORY || r == VK_ERROR_OUT_OF_DEVICE_MEMORY;
        char *error = on_maker ? v->maker_error : v->error;
        if (error[0] == '\0')
            snprintf(error, on_maker ? sizeof v->maker_error : sizeof v->error, "%s: VkResult %d%s", what, r, result_meaning(r));
        return false;
    }
    return true;
}

static VKAPI_ATTR VkBool32 VKAPI_CALL on_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                 VkDebugUtilsMessageTypeFlagsEXT types,
                                                 const VkDebugUtilsMessengerCallbackDataEXT *data, void *user) {
    vk *v = user;
    (void)types;
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        if (v->errors++ < 20) fprintf(stderr, "umber: validation error: %s\n", data->pMessage);
    } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        if (v->warnings++ < 20) fprintf(stderr, "umber: validation warning: %s\n", data->pMessage);
    }
    return VK_FALSE;
}

/* memory -------------------------------------------------------------------------------------- */

/* Says that WHAT found no host memory. */
static bool starve(vk *v, const char *what) {
    snprintf(v->error, sizeof v->error, "%s: no memory", what);
    v->starved = true;
    return false;
}

static bool reclaim(vk *v);

/* Whether a call that gave R ran out of memory and reclaim freed some, so it is to be tried once more. */
static bool freed_for(vk *v, VkResult r) {
    return (r == VK_ERROR_OUT_OF_HOST_MEMORY || r == VK_ERROR_OUT_OF_DEVICE_MEMORY) && reclaim(v);
}

/* The result of a call tried again after freed_for: a success is a recovery. */
static VkResult tried_again(vk *v, VkResult r) {
    if (r == VK_SUCCESS) v->recovered[RECOVERED_MEMORY]++;
    return r;
}

static bool allocate(vk *v, VkMemoryRequirements need, VkMemoryPropertyFlags flags, VkDeviceMemory *out) {
    for (uint32_t i = 0; i < v->memory_types.memoryTypeCount; i++) {
        if ((need.memoryTypeBits & (1u << i)) && (v->memory_types.memoryTypes[i].propertyFlags & flags) == flags) {
            VkMemoryAllocateInfo info = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, need.size, i};
            VkResult r = vkAllocateMemory(v->device, &info, NULL, out);
            if (freed_for(v, r)) r = tried_again(v, vkAllocateMemory(v->device, &info, NULL, out));
            if (!check(v, r, "vkAllocateMemory")) return false;
            v->memory += need.size;
            return true;
        }
    }
    snprintf(v->error, sizeof v->error, "no memory type for %#x", flags);
    return false;
}

static void free_buffer(vk *v, buffer *b);

/* B made SIZE bytes, mapped; on failure B holds nothing. */
static bool made_buffer(vk *v, buffer *b, VkDeviceSize size, VkBufferUsageFlags usage);

static bool make_buffer(vk *v, buffer *b, VkDeviceSize size, VkBufferUsageFlags usage) {
    const buffer *outer = v->making_buffer;
    v->making_buffer = b;
    bool made = made_buffer(v, b, size, usage);
    v->making_buffer = outer;
    return made;
}

static bool made_buffer(vk *v, buffer *b, VkDeviceSize size, VkBufferUsageFlags usage) {
    VkBufferCreateInfo info = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage,
                               .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult made = vkCreateBuffer(v->device, &info, NULL, &b->buffer);
    if (freed_for(v, made)) made = tried_again(v, vkCreateBuffer(v->device, &info, NULL, &b->buffer));
    if (!check(v, made, "vkCreateBuffer")) {
        b->buffer = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryRequirements need;
    vkGetBufferMemoryRequirements(v->device, b->buffer, &need);
    if (!allocate(v, need, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &b->memory)) {
        vkDestroyBuffer(v->device, b->buffer, NULL);
        memset(b, 0, sizeof *b);
        return false;
    }
    if (!check(v, vkBindBufferMemory(v->device, b->buffer, b->memory, 0), "vkBindBufferMemory") ||
        !check(v, vkMapMemory(v->device, b->memory, 0, size, 0, &b->mapped), "vkMapMemory")) {
        free_buffer(v, b);
        return false;
    }
    b->size = size;
    return true;
}

static void free_buffer(vk *v, buffer *b) {
    if (b->buffer == VK_NULL_HANDLE) return;
    VkMemoryRequirements need;
    vkGetBufferMemoryRequirements(v->device, b->buffer, &need);
    v->memory -= need.size;
    vkDestroyBuffer(v->device, b->buffer, NULL);
    vkFreeMemory(v->device, b->memory, NULL);
    memset(b, 0, sizeof *b);
}

/* Staging for an image's upload of SIZE bytes into P: the next stretch of a page it fits in, else a
 * page made, PAGE bytes or SIZE where that is more. */
static bool take_staging(vk *v, pending *p, VkDeviceSize size) {
    uint32_t free_entry = v->page_count;
    for (uint32_t i = 0; i < v->page_count; i++) {
        page *g = &v->pages[i];
        if (g->buf.buffer == VK_NULL_HANDLE) {
            free_entry = i < free_entry ? i : free_entry;
            continue;
        }
        VkDeviceSize at = (g->used + 15) & ~(VkDeviceSize)15;
        if (at + size <= g->buf.size) {
            g->used = at + size;
            g->holders++;
            p->page = i, p->offset = at;
            return true;
        }
    }
    if (free_entry == v->page_count) {
        page *grown = realloc(v->pages, (v->page_count + 1) * sizeof *grown);
        if (grown == NULL) return starve(v, "a staging page");
        v->pages = grown;
        memset(&v->pages[v->page_count++], 0, sizeof *grown);
    }
    page *g = &v->pages[free_entry];
    if (!make_buffer(v, &g->buf, size > PAGE ? size : PAGE, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) return false;
    g->used = size, g->holders = 1;
    p->page = free_entry, p->offset = 0;
    return true;
}

/* Lets P's stretch go, its upload finished or never submitted: its page starts again once no upload
 * holds any of it, and goes where KEPT_PAGES others are kept. */
static void let_staging_go(vk *v, const pending *p) {
    page *g = &v->pages[p->page];
    if (--g->holders > 0) return;
    g->used = 0;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < v->page_count; i++) kept += v->pages[i].buf.buffer != VK_NULL_HANDLE;
    if (kept > KEPT_PAGES) free_buffer(v, &g->buf);
}

/* B made at least SIZE bytes. */
static bool fit_buffer(vk *v, buffer *b, VkDeviceSize size, VkBufferUsageFlags usage) {
    if (b->size >= size) return true;
    free_buffer(v, b);
    VkDeviceSize grown = 1 << 16;
    while (grown < size) grown *= 2;
    return make_buffer(v, b, grown, usage);
}

static void free_image(vk *v, image *im);

/* IM made at W by H; on failure IM holds nothing. */
static bool make_image(vk *v, image *im, int w, int h, VkFormat format, VkImageUsageFlags usage) {
    VkImageCreateInfo info = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = format,
                              .extent = {(uint32_t)w, (uint32_t)h, 1}, .mipLevels = 1, .arrayLayers = 1,
                              .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage,
                              .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VkResult made = vkCreateImage(v->device, &info, NULL, &im->image);
    if (freed_for(v, made)) made = tried_again(v, vkCreateImage(v->device, &info, NULL, &im->image));
    if (!check(v, made, "vkCreateImage")) {
        memset(im, 0, sizeof *im);
        return false;
    }
    VkMemoryRequirements need;
    vkGetImageMemoryRequirements(v->device, im->image, &need);
    if (!allocate(v, need, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &im->memory)) {
        vkDestroyImage(v->device, im->image, NULL);
        memset(im, 0, sizeof *im);
        return false;
    }
    VkImageViewCreateInfo view = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im->image,
                                  .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
                                  .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (!check(v, vkBindImageMemory(v->device, im->image, im->memory, 0), "vkBindImageMemory") ||
        !check(v, vkCreateImageView(v->device, &view, NULL, &im->view), "vkCreateImageView")) {
        im->view = VK_NULL_HANDLE;
        free_image(v, im);
        return false;
    }
    im->w = w, im->h = h, im->format = format, im->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    return true;
}

static void free_image(vk *v, image *im) {
    if (im->image == VK_NULL_HANDLE) return;
    VkMemoryRequirements need;
    vkGetImageMemoryRequirements(v->device, im->image, &need);
    v->memory -= need.size;
    vkDestroyImageView(v->device, im->view, NULL);
    vkDestroyImage(v->device, im->image, NULL);
    vkFreeMemory(v->device, im->memory, NULL);
    memset(im, 0, sizeof *im);
}

/* Moves IM to LAYOUT, after what FROM_STAGE/FROM_ACCESS did and before what TO_STAGE/TO_ACCESS does. */
static void move(VkCommandBuffer cmd, image *im, VkImageLayout layout, VkPipelineStageFlags2 from_stage,
                 VkAccessFlags2 from_access, VkPipelineStageFlags2 to_stage, VkAccessFlags2 to_access) {
    VkImageMemoryBarrier2 b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, .srcStageMask = from_stage,
                               .srcAccessMask = from_access, .dstStageMask = to_stage, .dstAccessMask = to_access,
                               .oldLayout = im->layout, .newLayout = layout,
                               .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                               .image = im->image, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VkDependencyInfo d = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &b};
    vkCmdPipelineBarrier2(cmd, &d);
    im->layout = layout;
}

/* Writes IM as texture INDEX into slot ONLY_SLOT's copy of the array, or every front slot's for -1. */
static void write_texture(vk *v, uint32_t index, const image *im, int only_slot) {
    VkDescriptorImageInfo info = {v->sampler, im->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    int from = only_slot >= 0 ? only_slot : 0, to = only_slot >= 0 ? only_slot + 1 : RING;
    for (int s = from; s < to; s++) {
        VkWriteDescriptorSet w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = v->slots[s].set, .dstBinding = 1,
                                  .dstArrayElement = index, .descriptorCount = 1,
                                  .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &info};
        vkUpdateDescriptorSets(v->device, 1, &w, 0, NULL);
    }
}

/* setup --------------------------------------------------------------------------------------- */

static VkShaderModule module(vk *v, const uint32_t *code, size_t size) {
    VkShaderModuleCreateInfo info = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = code};
    VkShaderModule m = VK_NULL_HANDLE;
    check(v, vkCreateShaderModule(v->device, &info, NULL, &m), "vkCreateShaderModule");
    return m;
}

/* How a pipeline writes its target: replacing it, over it (premultiplied), or taking it away by
 * the source's alpha. */
typedef enum blending { REPLACE, OVER, PUNCH } blending;

static VkPipeline pipeline(vk *v, VkPipelineLayout layout, VkShaderModule m, const char *vertex, const char *fragment,
                           VkFormat format, blending blend) {
    VkPipelineShaderStageCreateInfo stages[2] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = m, .pName = vertex},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = m, .pName = fragment}};
    VkPipelineVertexInputStateCreateInfo input = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo assembly = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                       .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo viewport = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1,
                                                  .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo raster = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                     .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
                                                     .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo samples = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                                    .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState attachment = {
        .blendEnable = blend != REPLACE,
        .srcColorBlendFactor = blend == PUNCH ? VK_BLEND_FACTOR_ZERO : VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD, .srcAlphaBlendFactor = blend == PUNCH ? VK_BLEND_FACTOR_ZERO : VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, .alphaBlendOp = VK_BLEND_OP_ADD, .colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo colour = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                                  .attachmentCount = 1, .pAttachments = &attachment};
    VkDynamicState dynamic[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamics = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2,
                                                 .pDynamicStates = dynamic};
    VkPipelineRenderingCreateInfo rendering = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1,
                                               .pColorAttachmentFormats = &format};
    VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &rendering, .stageCount = 2,
                                         .pStages = stages, .pVertexInputState = &input, .pInputAssemblyState = &assembly,
                                         .pViewportState = &viewport, .pRasterizationState = &raster,
                                         .pMultisampleState = &samples, .pColorBlendState = &colour,
                                         .pDynamicState = &dynamics, .layout = layout};
    VkPipeline p = VK_NULL_HANDLE;
    check(v, vkCreateGraphicsPipelines(v->device, v->cache, 1, &info, NULL, &p), "vkCreateGraphicsPipelines");
    return p;
}

/* lifetimes ----------------------------------------------------------------------------------- */

/* Has slot S's frame finished: waits for it where it was submitted and has not signalled, then
 * frees the uploads it carried and everything retired that no unfinished frame may read. */
static bool settle(vk *v, int s) {
    slot *r = &v->slots[s];
    lane *l = &v->lanes[r->lane];
    if (r->submitted) {
        VkResult done = vkGetFenceStatus(v->device, r->fence);
        if (done != VK_SUCCESS && done != VK_ERROR_DEVICE_LOST) done = vkWaitForFences(v->device, 1, &r->fence, VK_TRUE, UINT64_MAX);
        /* a lost device runs nothing more, so its frames count as finished and what they used can go */
        if (!check(v, done, "vkWaitForFences") && done != VK_ERROR_DEVICE_LOST) return false;
        vkResetFences(v->device, 1, &r->fence);
        r->submitted = false;
        l->completed = r->serial > l->completed ? r->serial : l->completed;
    }
    for (uint32_t i = 0; i < r->done_count; i++) let_staging_go(v, &r->done[i]);
    free(r->done);
    r->done = NULL, r->done_count = 0;
    for (uint32_t i = 0; i < v->retired_count;) {
        if (v->retired[i].serial[FRONT] <= v->lanes[FRONT].completed &&
            v->retired[i].serial[BACKGROUND] <= v->lanes[BACKGROUND].completed) {
            free_image(v, &v->retired[i].im);
            free_buffer(v, &v->retired[i].buf);
            v->retired[i] = v->retired[--v->retired_count];
        } else {
            i++;
        }
    }
    return true;
}

/* Lets IM and BUF go, either NULL, once every frame submitted so far, in either lane, has finished. */
static void retire_both(vk *v, image *im, buffer *buf) {
    bool has_image = im != NULL && im->image != VK_NULL_HANDLE, has_buffer = buf != NULL && buf->buffer != VK_NULL_HANDLE;
    if (!has_image && !has_buffer) return;
    if (v->retired_count == v->retired_capacity) {
        uint32_t capacity = v->retired_capacity ? 2 * v->retired_capacity : 64;
        retired *grown = realloc(v->retired, capacity * sizeof *grown);
        if (grown == NULL) {
            /* with nowhere to keep them, they go once the device is idle, every frame having finished */
            vkDeviceWaitIdle(v->device);
            if (has_image) free_image(v, im);
            if (has_buffer) free_buffer(v, buf);
            return;
        }
        v->retired = grown, v->retired_capacity = capacity;
    }
    v->retired[v->retired_count++] = (retired){has_image ? *im : (image){0}, has_buffer ? *buf : (buffer){0},
                                               {v->lanes[FRONT].submitted, v->lanes[BACKGROUND].submitted}};
    if (has_image) memset(im, 0, sizeof *im);
    if (has_buffer) memset(buf, 0, sizeof *buf);
}

static void retire(vk *v, image *im) { retire_both(v, im, NULL); }

/* Whether FENCE has signalled, without waiting; a lost device's fences count as signalled, as
 * nothing it was given runs any more, and the loss is said. */
static bool signalled(vk *v, VkFence fence) {
    VkResult r = vkGetFenceStatus(v->device, fence);
    if (r == VK_ERROR_DEVICE_LOST) check(v, r, "vkGetFenceStatus");
    return r == VK_SUCCESS || r == VK_ERROR_DEVICE_LOST;
}

/* Whether slot S holds no unfinished frame, settling it where its frame has just finished, without
 * waiting. */
static bool finished(vk *v, int s) {
    slot *r = &v->slots[s];
    if (r->submitted && !signalled(v, r->fence)) return false;
    return settle(v, s);
}

/* swapchains ---------------------------------------------------------------------------------- */

/* Whether R, from a call on T's surface or its swapchain, succeeded. The surface's loss is said apart
 * from other failures, and nothing presents to that surface again: its target has to be made anew. */
static bool surface_check(vk *v, target *t, VkResult r, const char *what) {
    if (r == VK_ERROR_SURFACE_LOST_KHR) {
        if (!t->surface_lost) snprintf(v->error, sizeof v->error, "%s: the window's surface was lost (VkResult %d)", what, r);
        t->surface_lost = true;
        return false;
    }
    return check(v, r, what);
}

/* Destroys G's fences, semaphores and swapchain. */
static void drop_presentation(vk *v, const presented *g) {
    for (uint32_t f = 0; f < g->fence_count; f++) vkDestroyFence(v->device, g->fences[f], NULL);
    for (uint32_t k = 0; k < g->semaphore_count; k++) vkDestroySemaphore(v->device, g->semaphores[k], NULL);
    if (g->swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(v->device, g->swapchain, NULL);
}

/* An entry for presentation let go, kept until its presents and frames have finished: in the list, or
 * where the list cannot grow, AT, which its caller lets go at once (let_presentation_now). */
static presented *let_presentation_go(vk *v, presented *at) {
    presented *g = at;
    if (v->presented_count == v->presented_capacity) {
        uint32_t capacity = v->presented_capacity ? 2 * v->presented_capacity : 8;
        presented *grown = realloc(v->presented, capacity * sizeof *grown);
        if (grown != NULL) v->presented = grown, v->presented_capacity = capacity;
    }
    if (v->presented_count < v->presented_capacity) g = &v->presented[v->presented_count++];
    memset(g, 0, sizeof *g);
    g->serial = v->lanes[FRONT].submitted;
    return g;
}

/* Frees G, kept nowhere, once its frames and presents have finished: the device idle, and every
 * fence, each a present's that was enqueued, signalled. */
static void let_presentation_now(vk *v, presented *g) {
    vkDeviceWaitIdle(v->device);
    if (!v->lost && g->fence_count > 0)
        check(v, vkWaitForFences(v->device, g->fence_count, g->fences, VK_TRUE, UINT64_MAX), "a present's vkWaitForFences");
    drop_presentation(v, g);
}

/* Lets SWAPCHAIN, T's present semaphores and its present fences go once its presents have finished. */
static void retire_presentation(vk *v, target *t, VkSwapchainKHR swapchain) {
    presented spare;
    presented *g = let_presentation_go(v, &spare);
    g->swapchain = swapchain;
    for (uint32_t i = 0; i < t->swap_count; i++) {
        if (t->rendered[i] != VK_NULL_HANDLE) g->semaphores[g->semaphore_count++] = t->rendered[i];
        if (t->presented[i] != VK_NULL_HANDLE) g->fences[g->fence_count++] = t->presented[i];
        t->rendered[i] = VK_NULL_HANDLE, t->presented[i] = VK_NULL_HANDLE;
    }
    t->swap_count = 0;
    if (g == &spare) let_presentation_now(v, g);
}

/* Frees the presentation let go whose presents and frames have finished. With IDLE, the device has
 * gone idle, so its frames have finished, and it waits for the presents; every fence let go belongs
 * to a present that was enqueued, so each signals. On a lost device every one has finished, as
 * nothing it was given runs any more, so all of it goes. */
static void reclaim_presentation(vk *v, bool idle) {
    for (uint32_t i = 0; i < v->presented_count;) {
        presented *g = &v->presented[i];
        if (idle && !v->lost && g->fence_count > 0)
            check(v, vkWaitForFences(v->device, g->fence_count, g->fences, VK_TRUE, UINT64_MAX), "a present's vkWaitForFences");
        bool done = v->lost || idle || v->lanes[FRONT].completed >= g->serial;
        for (uint32_t f = 0; f < g->fence_count && done && !v->lost; f++) done = signalled(v, g->fences[f]);
        if (!done) {
            i++;
            continue;
        }
        drop_presentation(v, g);
        v->presented[i] = v->presented[--v->presented_count];
    }
}

/* The fence for a present of T's image SWAP: the one its last present took, where that has
 * signalled; else that one goes once it has, and a new one is made. VK_NULL_HANDLE where none could
 * be made, with the reason in the backend's error. */
static VkFence present_fence(vk *v, target *t, uint32_t swap) {
    VkFence *f = &t->presented[swap];
    if (*f != VK_NULL_HANDLE && vkGetFenceStatus(v->device, *f) == VK_SUCCESS) {
        vkResetFences(v->device, 1, f);
        return *f;
    }
    if (*f != VK_NULL_HANDLE) {
        presented spare;
        presented *g = let_presentation_go(v, &spare);
        g->fences[g->fence_count++] = *f;
        *f = VK_NULL_HANDLE;
        if (g == &spare) let_presentation_now(v, g);
    }
    VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (!check(v, vkCreateFence(v->device, &fi, NULL, f), "the present's fence: vkCreateFence")) *f = VK_NULL_HANDLE;
    return *f;
}

/* A present of T's image SWAP that was not enqueued: its fence was given to no present, so it goes
 * now, and the frame's semaphore for it is waited on by none, so the swapchain is made again, whose
 * retirement lets that semaphore go once the frame has finished. */
static void abandon_present(vk *v, target *t, uint32_t swap) {
    if (t->presented[swap] != VK_NULL_HANDLE) vkDestroyFence(v->device, t->presented[swap], NULL);
    t->presented[swap] = VK_NULL_HANDLE;
    t->stale = true;
}

/* Whether a present that gave RESULT was enqueued: its semaphore waited on and its fence to signal.
 * The driver enqueues those it rejects as out of date, as lost to a surface or to full-screen
 * exclusivity; it enqueues none that fail otherwise. */
static bool enqueued(VkResult result) {
    return result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
           result == VK_ERROR_SURFACE_LOST_KHR || result == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT;
}

/* T's image made W by H; the one it had goes once the frames that may use it have finished. */
static bool make_target_image(vk *v, target *t, int w, int h) {
    retire(v, &t->image);
    if (!make_image(v, &t->image, w, h, VK_FORMAT_R8G8B8A8_UNORM,
                    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT))
        return false;
    t->w = w, t->h = h;
    return true;
}

/* Makes T's swapchain, again where it had one, at the size the surface gives or else T's, with the
 * target image made that size. Gives false where the surface has no area now: nothing presents
 * until it has. Waits for nothing: what the swapchain before was using goes through retirement. */
static bool make_swapchain(vk *v, target *t, bool *empty) {
    *empty = false;
    VkSurfaceCapabilitiesKHR caps;
    if (!surface_check(v, t, vkGetPhysicalDeviceSurfaceCapabilitiesKHR(v->physical, t->surface, &caps), "surface capabilities")) return false;
    VkExtent2D extent = caps.currentExtent.width != UINT32_MAX ? caps.currentExtent : (VkExtent2D){(uint32_t)t->w, (uint32_t)t->h};
    extent.width = extent.width < caps.minImageExtent.width ? caps.minImageExtent.width : extent.width;
    extent.height = extent.height < caps.minImageExtent.height ? caps.minImageExtent.height : extent.height;
    if (caps.maxImageExtent.width > 0) {
        extent.width = extent.width > caps.maxImageExtent.width ? caps.maxImageExtent.width : extent.width;
        extent.height = extent.height > caps.maxImageExtent.height ? caps.maxImageExtent.height : extent.height;
    }
    if (extent.width == 0 || extent.height == 0) {
        *empty = true;
        return true;
    }
    if (((int)extent.width != t->w || (int)extent.height != t->h) && !make_target_image(v, t, (int)extent.width, (int)extent.height))
        return false;
    uint32_t n = 64;
    VkSurfaceFormatKHR formats[64];
    VkResult listed = vkGetPhysicalDeviceSurfaceFormatsKHR(v->physical, t->surface, &n, formats);
    if (listed != VK_INCOMPLETE && !surface_check(v, t, listed, "vkGetPhysicalDeviceSurfaceFormatsKHR")) return false;
    if (n == 0) {
        snprintf(v->error, sizeof v->error, "the surface offers no format");
        return false;
    }
    /* the format asked for; else the target's own, so presenting copies it as it is; then its swizzle */
    VkSurfaceFormatKHR chosen = formats[0];
    const VkFormat wanted[3] = {t->wanted_format, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM};
    for (int w = 2; w >= (t->wanted_format != VK_FORMAT_UNDEFINED ? 0 : 1); w--) {
        for (uint32_t i = 0; i < n; i++) {
            if (formats[i].format == wanted[w] && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) chosen = formats[i];
        }
    }
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(v->physical, chosen.format, &fp);
    if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) || !(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT)) {
        snprintf(v->error, sizeof v->error, "the swapchain's images (format %d) cannot be blitted to", chosen.format);
        return false;
    }
    char offered[256] = "";
    for (uint32_t i = 0; i < n; i++) {
        size_t used = strlen(offered);
        snprintf(offered + used, sizeof offered - used, "%s%d", i ? "," : "", formats[i].format);
    }
    VkPresentModeKHR modes[16];
    uint32_t mn = 16;
    listed = vkGetPhysicalDeviceSurfacePresentModesKHR(v->physical, t->surface, &mn, modes);
    if (listed != VK_INCOMPLETE && !surface_check(v, t, listed, "vkGetPhysicalDeviceSurfacePresentModesKHR")) return false;
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!t->vsync) {
        const VkPresentModeKHR wanted_modes[2] = {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR};
        for (int w = 1; w >= 0; w--) {
            for (uint32_t i = 0; i < mn; i++) mode = modes[i] == wanted_modes[w] ? wanted_modes[w] : mode;
        }
    }
    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    t->alpha_offered = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) != 0;
    /* post-multiplied alpha would composite straight colour, which the target does not hold */
    if (t->transparent && t->alpha_offered) {
        alpha = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
    } else if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
        alpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    }
    uint32_t count = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && count > caps.maxImageCount) count = caps.maxImageCount;
    VkSwapchainKHR old = t->swapchain;
    VkSwapchainCreateInfoKHR info = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = t->surface, .minImageCount = count,
                                     .imageFormat = chosen.format, .imageColorSpace = chosen.colorSpace, .imageExtent = extent,
                                     .imageArrayLayers = 1,
                                     .imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                                   (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT),
                                     .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE, .preTransform = caps.currentTransform,
                                     .compositeAlpha = alpha, .presentMode = mode, .clipped = VK_TRUE, .oldSwapchain = old};
    VkResult made = vkCreateSwapchainKHR(v->device, &info, NULL, &t->swapchain);
    /* the swapchain before, and its present semaphores, go once its presents have finished */
    if (old != VK_NULL_HANDLE || t->swap_count > 0) retire_presentation(v, t, old);
    if (made != VK_SUCCESS) {
        t->swapchain = VK_NULL_HANDLE;
        return surface_check(v, t, made, "vkCreateSwapchainKHR");
    }
    t->swap_count = MAX_SWAP;
    if (!check(v, vkGetSwapchainImagesKHR(v->device, t->swapchain, &t->swap_count, t->swap_images), "swapchain images")) return false;
    t->swap_format = chosen.format;
    t->swap_readable = (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
    VkSemaphoreCreateInfo si = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < t->swap_count; i++) {
        if (!check(v, vkCreateSemaphore(v->device, &si, NULL, &t->rendered[i]), "vkCreateSemaphore")) return false;
    }
    t->stale = false;
    t->made++;
    snprintf(t->described, sizeof t->described, "offered=%s present=%s alpha=%s swapchain=%ux%u format=%d images=%u made=%u",
             offered, mode == VK_PRESENT_MODE_FIFO_KHR ? "fifo" : mode == VK_PRESENT_MODE_MAILBOX_KHR ? "mailbox" : "immediate",
             alpha == VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR ? "premultiplied"
             : alpha == VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR       ? "opaque"
                                                                : "inherit",
             extent.width, extent.height, chosen.format, t->swap_count, t->made);
    return true;
}

/* opening ------------------------------------------------------------------------------------- */

static const umber_backend_ops OPS;
static char *cache_name(const char *dir, const VkPhysicalDeviceProperties *props);
static void load_cache(vk *v, const VkPhysicalDeviceProperties *props);
static int make_on_thread(void *data);
static bool pipelines_ready(vk *v);

/* Whether the instance, or with PHYSICAL that device, offers extension NAME. Where its extensions
 * cannot be listed, gives false with the reason in v->error. */
static bool offers(vk *v, VkPhysicalDevice physical, const char *name) {
    uint32_t n = 0;
    VkResult r = physical != VK_NULL_HANDLE ? vkEnumerateDeviceExtensionProperties(physical, NULL, &n, NULL)
                                            : vkEnumerateInstanceExtensionProperties(NULL, &n, NULL);
    const char *what = physical != VK_NULL_HANDLE ? "the device's extensions" : "the instance's extensions";
    if (!check(v, r, what)) return false;
    VkExtensionProperties *all = calloc(n ? n : 1, sizeof *all);
    if (all == NULL) return starve(v, what);
    /* an extension a layer adds between the two calls is left out of a list already sized */
    r = physical != VK_NULL_HANDLE ? vkEnumerateDeviceExtensionProperties(physical, NULL, &n, all)
                                   : vkEnumerateInstanceExtensionProperties(NULL, &n, all);
    bool has = false;
    if (r == VK_SUCCESS || r == VK_INCOMPLETE) {
        for (uint32_t i = 0; i < n && !has; i++) has = strcmp(all[i].extensionName, name) == 0;
    } else {
        check(v, r, what);
    }
    free(all);
    return has;
}

/* How much D is wanted, 0 for not at all: with CPU only a device on the CPU, otherwise a discrete GPU
 * before an integrated, a virtual, then a CPU one; a device offering Vulkan 1.3 before any that does not. */
static uint32_t preference(VkPhysicalDevice d, bool cpu) {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(d, &props);
    if (cpu && props.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU) return 0;
    uint32_t kind;
    switch (props.deviceType) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: kind = 5; break;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: kind = 4; break;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: kind = 3; break;
    case VK_PHYSICAL_DEVICE_TYPE_CPU: kind = 2; break;
    default: kind = 1; break;
    }
    return props.apiVersion >= VK_API_VERSION_1_3 ? kind + 5 : kind;
}

/* Opens a device on the instance, the one preference wants most, the first listed of equals, with its
 * queues, layouts, slots and atlas, and its pipelines, made on a thread of their own where THREADED.
 * Gives false with the reason in v->error, what it made left for close_device. */
static bool open_device(vk *v, bool cpu, bool threaded) {
#define FAIL(...)                                                                     \
    do {                                                                              \
        if (v->error[0] == '\0') snprintf(v->error, sizeof v->error, __VA_ARGS__); \
        return false;                                                                 \
    } while (0)
    v->cpu = cpu;
    uint32_t n = 8;
    VkPhysicalDevice devices[8];
    VkResult listed = vkEnumeratePhysicalDevices(v->instance, &n, devices);
    if (listed != VK_INCOMPLETE && !check(v, listed, "vkEnumeratePhysicalDevices")) FAIL("devices");
    v->physical = VK_NULL_HANDLE;
    uint32_t most = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t wanted = preference(devices[i], cpu);
        if (wanted > most) {
            v->physical = devices[i];
            most = wanted;
        }
    }
    VkPhysicalDeviceProperties props = {0};
    if (v->physical == VK_NULL_HANDLE) FAIL("%s", cpu ? "no Vulkan device runs on the CPU" : "no Vulkan device");
    vkGetPhysicalDeviceProperties(v->physical, &props);
    if (props.apiVersion < VK_API_VERSION_1_3) FAIL("%s offers Vulkan below 1.3", props.deviceName);
    v->period = props.limits.timestampPeriod;
    vkGetPhysicalDeviceMemoryProperties(v->physical, &v->memory_types);
    uint32_t qn = 16;
    VkQueueFamilyProperties families[16];
    vkGetPhysicalDeviceQueueFamilyProperties(v->physical, &qn, families);
    v->family = UINT32_MAX;
    for (uint32_t i = 0; i < qn && v->family == UINT32_MAX; i++) {
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && families[i].timestampValidBits > 0) v->family = i;
    }
    if (v->family == UINT32_MAX) FAIL("no queue draws and keeps time");
    /* SV_InstanceID counts from the draw's first instance, which SPIR-V reads as a draw parameter */
    VkPhysicalDeviceVulkan11Features f11 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .shaderDrawParameters = VK_TRUE};
    VkPhysicalDeviceVulkan12Features f12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f11,
                                            .descriptorIndexing = VK_TRUE, .runtimeDescriptorArray = VK_TRUE,
                                            .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
                                            .descriptorBindingPartiallyBound = VK_TRUE,
                                            .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
                                            .descriptorBindingUpdateUnusedWhilePending = VK_TRUE,
                                            .hostQueryReset = VK_TRUE, .timelineSemaphore = VK_TRUE};
    VkPhysicalDeviceVulkan13Features f13 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f12,
                                            .dynamicRendering = VK_TRUE, .synchronization2 = VK_TRUE};
    /* the background lane's queue, after the front lane's, where the family gives two */
    v->own_queue = families[v->family].queueCount > 1;
    float priorities[2] = {1, 0};
    VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = v->family,
                                  .queueCount = v->own_queue ? 2 : 1, .pQueuePriorities = priorities};
    /* a swapchain where the instance can make surfaces and the device can present */
    v->presents = v->surfaces && offers(v, v->physical, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    const char *device_extensions[3] = {VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME, VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    uint32_t device_extension_count = v->presents ? 2 : 1;
    /* swapchain maintenance, the one surface maintenance goes with, so each present takes a fence */
    const char *swapchain_maintenance = v->surface_maintenance == NULL ? NULL
                                        : strcmp(v->surface_maintenance, VK_KHR_SURFACE_MAINTENANCE_1_EXTENSION_NAME) == 0
                                            ? VK_KHR_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME
                                            : VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME;
    VkPhysicalDeviceSwapchainMaintenance1FeaturesKHR maintenance = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_KHR};
    if (v->presents && swapchain_maintenance != NULL && offers(v, v->physical, swapchain_maintenance)) {
        VkPhysicalDeviceFeatures2 offered = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &maintenance};
        vkGetPhysicalDeviceFeatures2(v->physical, &offered);
        v->present_fences = maintenance.swapchainMaintenance1 == VK_TRUE;
    }
    if (v->error[0] != '\0') FAIL("device extensions");
    if (v->present_fences) {
        device_extensions[device_extension_count++] = swapchain_maintenance;
        maintenance.pNext = &f13;
    }
    VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = v->present_fences ? (void *)&maintenance : (void *)&f13,
                             .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi,
                             .enabledExtensionCount = device_extension_count, .ppEnabledExtensionNames = device_extensions};
    if (!check(v, vkCreateDevice(v->physical, &di, NULL, &v->device), "vkCreateDevice")) FAIL("device");
    vkGetDeviceQueue(v->device, v->family, 0, &v->lanes[FRONT].queue);
    vkGetDeviceQueue(v->device, v->family, v->own_queue ? 1 : 0, &v->lanes[BACKGROUND].queue);
    for (int l = 0; l < 2; l++) {
        VkSemaphoreTypeCreateInfo timeline = {VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE};
        VkSemaphoreCreateInfo sci = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &timeline};
        if (!check(v, vkCreateSemaphore(v->device, &sci, NULL, &v->lanes[l].timeline), "vkCreateSemaphore")) FAIL("timeline");
    }
    v->push_descriptor = (PFN_vkCmdPushDescriptorSetKHR)vkGetDeviceProcAddr(v->device, "vkCmdPushDescriptorSetKHR");
    if (v->push_descriptor == NULL) FAIL("no vkCmdPushDescriptorSetKHR");
    v->release_images = NULL;
    if (v->present_fences) {
        bool khr = strcmp(swapchain_maintenance, VK_KHR_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME) == 0;
        v->release_images = (PFN_vkReleaseSwapchainImagesKHR)vkGetDeviceProcAddr(
            v->device, khr ? "vkReleaseSwapchainImagesKHR" : "vkReleaseSwapchainImagesEXT");
    }

    VkSamplerCreateInfo si = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
                              .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                              .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .maxLod = 0};
    if (!check(v, vkCreateSampler(v->device, &si, NULL, &v->sampler), "vkCreateSampler")) FAIL("sampler");
    VkDescriptorSetLayoutBinding bindings[2] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, TEXTURES, VK_SHADER_STAGE_FRAGMENT_BIT, NULL}};
    VkDescriptorBindingFlags binding_flags[2] = {
        0, VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
               VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT};
    VkDescriptorSetLayoutBindingFlagsCreateInfo flags = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
                                                         .bindingCount = 2, .pBindingFlags = binding_flags};
    VkDescriptorSetLayoutCreateInfo li = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .pNext = &flags,
                                          .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
                                          .bindingCount = 2, .pBindings = bindings};
    if (!check(v, vkCreateDescriptorSetLayout(v->device, &li, NULL, &v->set_layout), "set layout")) FAIL("set layout");
    VkDescriptorSetLayoutBinding lens_binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo lli = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
                                           .bindingCount = 1, .pBindings = &lens_binding};
    if (!check(v, vkCreateDescriptorSetLayout(v->device, &lli, NULL, &v->lens_layout), "lens layout")) FAIL("lens layout");
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, SLOTS}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, SLOTS * TEXTURES}};
    VkDescriptorPoolCreateInfo pi = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
                                     .maxSets = SLOTS, .poolSizeCount = 2, .pPoolSizes = sizes};
    if (!check(v, vkCreateDescriptorPool(v->device, &pi, NULL, &v->pool), "pool")) FAIL("pool");
    VkPushConstantRange shapes_push = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
    VkPipelineLayoutCreateInfo pli = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &v->set_layout,
                                      .pushConstantRangeCount = 1, .pPushConstantRanges = &shapes_push};
    if (!check(v, vkCreatePipelineLayout(v->device, &pli, NULL, &v->shapes_layout), "layout")) FAIL("layout");
    VkPushConstantRange lens_push = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32};
    VkPipelineLayoutCreateInfo lpli = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &v->lens_layout,
                                       .pushConstantRangeCount = 1, .pPushConstantRanges = &lens_push};
    if (!check(v, vkCreatePipelineLayout(v->device, &lpli, NULL, &v->lens_pipeline_layout), "lens layout")) FAIL("lens layout");
    for (int s = 0; s < SLOTS; s++) {
        slot *r = &v->slots[s];
        r->lane = s < RING ? FRONT : BACKGROUND;
        VkCommandPoolCreateInfo ci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                                      .queueFamilyIndex = v->family};
        if (!check(v, vkCreateCommandPool(v->device, &ci, NULL, &r->pool), "vkCreateCommandPool")) FAIL("pool");
        VkCommandBufferAllocateInfo ai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = r->pool,
                                          .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
        if (!check(v, vkAllocateCommandBuffers(v->device, &ai, &r->cmd), "vkAllocateCommandBuffers")) FAIL("commands");
        VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if (!check(v, vkCreateFence(v->device, &fi, NULL, &r->fence), "vkCreateFence")) FAIL("fence");
        VkSemaphoreCreateInfo sci = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if (!check(v, vkCreateSemaphore(v->device, &sci, NULL, &r->acquired), "vkCreateSemaphore")) FAIL("semaphore");
        VkDescriptorSetAllocateInfo dai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = v->pool,
                                           .descriptorSetCount = 1, .pSetLayouts = &v->set_layout};
        if (!check(v, vkAllocateDescriptorSets(v->device, &dai, &r->set), "sets")) FAIL("sets");
        VkQueryPoolCreateInfo qpi = {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = QUERIES};
        if (!check(v, vkCreateQueryPool(v->device, &qpi, NULL, &r->queries), "vkCreateQueryPool")) FAIL("queries");
        if (!fit_buffer(v, &r->instances, 1 << 20, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) FAIL("instances");
    }
    if (!make_image(v, &v->textures[UMBER_ATLAS], UMBER_ATLAS_SIDE, UMBER_ATLAS_SIDE, VK_FORMAT_R8G8B8A8_UNORM,
                    VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT))
        FAIL("atlas");
    write_texture(v, UMBER_ATLAS, &v->textures[UMBER_ATLAS], -1);
    if (v->cache_dir != NULL) {
        char *path = cache_name(v->cache_dir, &props);
        if (path == NULL) FAIL("no memory");
        /* the same device and driver opened again keeps what its cache's file held */
        if (v->cache_path != NULL && strcmp(path, v->cache_path) == 0) {
            free(path);
        } else {
            free(v->cache_path);
            free(v->cache_data);
            v->cache_path = path, v->cache_data = NULL, v->cache_size = 0, v->cache_kept = false;
            load_cache(v, &props);
        }
    }
    if (!threaded) {
        make_on_thread(v);
        on_maker = false;
        v->making_joined = true;
        if (!v->pipelines_made) FAIL("pipelines: %s", v->maker_error);
        return true;
    }
    /* the pipelines are made while the caller readies its first frame, which waits for them */
    v->making_started = thrd_create(&v->making, make_on_thread, v) == thrd_success;
    if (!v->making_started) {
        make_on_thread(v);
        on_maker = false;
        v->making_joined = true;
        if (!v->pipelines_made) FAIL("pipelines: %s", v->maker_error);
    }
    return true;
#undef FAIL
}

/* v->described: the device and driver, and how the backend draws on them. */
static void describe(vk *v) {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(v->physical, &props);
    VkPhysicalDeviceDriverProperties driver = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 props2 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
    vkGetPhysicalDeviceProperties2(v->physical, &props2);
    /* the driver as it names itself, its version in its own words: Mesa's release for llvmpipe */
    snprintf(v->described, sizeof v->described,
             "device=%.200s driver=%.120s %.120s frames_in_flight=%d background=%s present_fences=%s validation=%s pipeline_cache=%s",
             props.deviceName, driver.driverName, driver.driverInfo, v->frames, v->own_queue ? "own" : "shared",
             v->present_fences ? "on" : "off", v->validation ? "on" : "off", FOUND[v->cache_found]);
}

static void close_device(vk *v);

/* Closes the device and opens another, as open_device does with CPU, without waiting for its
 * pipelines' thread. Gives false with the reason in v->error. */
static bool reopen(vk *v, bool cpu) {
    close_device(v);
    v->error[0] = '\0';
    if (open_device(v, cpu, false)) return true;
    char why[sizeof v->error];
    snprintf(why, sizeof why, "%s", v->error);
    close_device(v);
    snprintf(v->error, sizeof v->error, "%s", why);
    return false;
}

/* The device running on the CPU now draws in place of the GPU, which could not for WHY: said once. */
static void on_the_cpu(vk *v, const char *why) {
    snprintf(v->retried, sizeof v->retried, "%s", why);
    v->recovered[RECOVERED_CPU]++;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(v->physical, &props);
    fprintf(stderr, "umber: the GPU could not draw (%s), so umber draws on the CPU, on %s\n", why, props.deviceName);
}

umber_backend *umber_vulkan_open(const umber_vulkan_options *o, char *why, size_t why_size) {
    if (!load_vulkan(o->get_instance_proc_addr, why, why_size)) return NULL;
    vk *v = calloc(1, sizeof *v);
    if (v == NULL) {
        snprintf(why, why_size, "no memory");
        return NULL;
    }
    v->base.ops = &OPS;
    v->frames = o->frames_in_flight < 1 ? 1 : o->frames_in_flight > RING ? RING : o->frames_in_flight;
    v->lanes[FRONT] = (lane){.first = 0, .count = v->frames};
    v->lanes[BACKGROUND] = (lane){.first = RING, .count = BACK};
    v->last = -1;
    v->drawing = -1, v->fitting = -1;
    v->cpu_retry = o->cpu_retry;
    v->validation = o->validation;
    v->surfaces = o->instance_extension_count > 0;
    if (o->pipeline_cache_dir != NULL && o->pipeline_cache_dir[0] != '\0' && (v->cache_dir = strdup(o->pipeline_cache_dir)) == NULL) {
        snprintf(why, why_size, "no memory");
        free(v);
        return NULL;
    }
#define FAIL(...)                                    \
    do {                                             \
        snprintf(why, why_size, __VA_ARGS__);        \
        if (v->error[0]) snprintf(why, why_size, "%s", v->error); \
        OPS.destroy(&v->base);                       \
        return NULL;                                 \
    } while (0)
    const char *extensions[24];
    uint32_t extension_count = 0;
    for (uint32_t i = 0; i < o->instance_extension_count && extension_count < 18; i++) extensions[extension_count++] = o->instance_extensions[i];
    /* surface maintenance, for present fences, where the instance makes surfaces and offers it */
    const char *surface_maintenance = !o->instance_extension_count ? NULL
                                      : offers(v, VK_NULL_HANDLE, VK_KHR_SURFACE_MAINTENANCE_1_EXTENSION_NAME)
                                          ? VK_KHR_SURFACE_MAINTENANCE_1_EXTENSION_NAME
                                      : offers(v, VK_NULL_HANDLE, VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME)
                                          ? VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME
                                          : NULL;
    bool capabilities_2 = surface_maintenance != NULL && offers(v, VK_NULL_HANDLE, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
    if (v->error[0] != '\0') FAIL("instance extensions");
    if (capabilities_2) {
        bool listed = false;
        for (uint32_t i = 0; i < extension_count; i++) listed |= strcmp(extensions[i], VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME) == 0;
        if (!listed) extensions[extension_count++] = VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME;
        extensions[extension_count++] = surface_maintenance;
    } else {
        surface_maintenance = NULL;
    }
    v->surface_maintenance = surface_maintenance;
    if (o->validation) {
        /* the layer provides both; VkValidationFeaturesEXT in the chain needs the second enabled */
        extensions[extension_count++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
        extensions[extension_count++] = VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME;
    }
    const char *layers[1] = {"VK_LAYER_KHRONOS_validation"};
    VkValidationFeatureEnableEXT enables[1] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
    VkValidationFeaturesEXT features = {VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT, .enabledValidationFeatureCount = 1,
                                        .pEnabledValidationFeatures = enables};
    VkDebugUtilsMessengerCreateInfoEXT messenger = {
        VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT, .pNext = &features,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = on_message, .pUserData = v};
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "umber", .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ii = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pNext = o->validation ? &messenger : NULL,
                               .pApplicationInfo = &app, .enabledLayerCount = o->validation ? 1 : 0, .ppEnabledLayerNames = layers,
                               .enabledExtensionCount = extension_count, .ppEnabledExtensionNames = extensions};
    if (!check(v, vkCreateInstance(&ii, NULL, &v->instance), "vkCreateInstance")) FAIL("instance");
    if (!load_instance(v->instance, o->instance_extension_count > 0, v->error, sizeof v->error)) FAIL("entry points");
    if (o->validation) {
        PFN_vkCreateDebugUtilsMessengerEXT make =
            (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(v->instance, "vkCreateDebugUtilsMessengerEXT");
        messenger.pNext = NULL;
        if (make != NULL) make(v->instance, &messenger, NULL, &v->messenger);
    }
    char gpu[sizeof v->error] = "";
    bool opened = open_device(v, o->cpu, true);
    if (!opened && v->starved) {
        /* nothing is held yet to free: out of memory, the open is tried once more */
        opened = reopen(v, o->cpu);
        if (opened) v->recovered[RECOVERED_MEMORY]++;
    }
    if (!opened && o->cpu_retry && !o->cpu) {
        snprintf(gpu, sizeof gpu, "%s", v->error);
        opened = reopen(v, true);
        if (opened) {
            on_the_cpu(v, gpu);
        } else {
            char cpu[sizeof v->error];
            snprintf(cpu, sizeof cpu, "%s", v->error);
            snprintf(v->error, sizeof v->error, "%.240s; on the CPU in its place: %.240s", gpu, cpu);
        }
    }
    if (!opened) FAIL("device");
    describe(v);
    return &v->base;
#undef FAIL
}

VkInstance umber_vulkan_instance(umber_backend *b) { return ((vk *)b)->instance; }

/* targets ------------------------------------------------------------------------------------- */

static target *new_target(vk *v, int w, int h) {
    target *t = calloc(1, sizeof *t);
    if (t == NULL) return NULL;
    t->base.backend = &v->base;
    t->v = v;
    t->last = -1;
    if (!make_target_image(v, t, w, h)) {
        free(t);
        return NULL;
    }
    t->next = v->targets;
    v->targets = t;
    return t;
}

/* Takes T out of the backend's targets and frees it, with the frame it kept. */
static void forget_target(vk *v, target *t) {
    for (target **at = &v->targets; *at != NULL; at = &(*at)->next) {
        if (*at == t) {
            *at = t->next;
            break;
        }
    }
    free(t->kept.instances);
    free(t->kept.ops);
    free(t);
}

/* recovery ------------------------------------------------------------------------------------ */

/* Whether the device can draw no more until it is opened again: it was lost, or its pipelines could
 * not be made. */
static bool broken(vk *v) { return v->lost || (v->making_joined && !v->pipelines_made); }

/* An entry point's start: its failure says its own reason, a lost device's kept for recover to say. */
static void entered(vk *v) {
    if (!broken(v)) v->error[0] = '\0';
}

/* Lets go what T holds on the device, which is idle: its image, its readback, and a window's
 * swapchain with its present semaphores and fences. A window keeps its surface, and every target
 * its size and the frame it kept, which is drawn again before it is read. */
static void release_target(vk *v, target *t) {
    free_image(v, &t->image);
    free_buffer(v, &t->readback);
    for (uint32_t i = 0; i < t->swap_count; i++) {
        if (t->rendered[i] != VK_NULL_HANDLE) vkDestroySemaphore(v->device, t->rendered[i], NULL);
        if (t->presented[i] != VK_NULL_HANDLE) vkDestroyFence(v->device, t->presented[i], NULL);
        t->rendered[i] = VK_NULL_HANDLE, t->presented[i] = VK_NULL_HANDLE;
    }
    if (t->swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(v->device, t->swapchain, NULL);
    t->swapchain = VK_NULL_HANDLE, t->swap_count = 0;
    /* a kept frame is drawn again before it is read; one that could not be kept is gone */
    t->captured = t->redraw = t->captured && t->kept.instances != NULL;
}

/* Whether the device's drawing queue can present to SURFACE; the reason in v->error where not. */
static bool presentable(vk *v, VkSurfaceKHR surface) {
    VkBool32 present = VK_FALSE;
    if (!v->presents) {
        snprintf(v->error, sizeof v->error, "the backend was opened without a surface's instance extensions, or its device cannot present");
    } else if (!v->present_fences) {
        snprintf(v->error, sizeof v->error,
                 "the device or its instance lacks swapchain maintenance (VK_KHR_swapchain_maintenance1 or "
                 "VK_EXT_swapchain_maintenance1, with surface maintenance), without which no present can be known to have finished");
    } else if (vkGetPhysicalDeviceSurfaceSupportKHR(v->physical, v->family, surface, &present) != VK_SUCCESS || !present) {
        snprintf(v->error, sizeof v->error, "the device's drawing queue cannot present to the surface");
    }
    return present;
}

/* Opens the device again, a device of the same kind, else where cpu_retry asks one on the CPU, and
 * makes every target again on it: each its image, a window its swapchain before its next frame, on
 * the same surface. The atlas goes up whole with the next front frame and each image as a frame
 * first draws it. Gives false where no device opens or one cannot present to a window, the backend
 * then unrecoverable, with both reasons in v->error. */
static bool recover(vk *v) {
    if (v->unrecoverable) return false;
    char why[sizeof v->error];
    pipelines_ready(v);
    snprintf(why, sizeof why, "%s", v->error[0] != '\0' ? v->error : "the device was lost");
    if (v->unproven) {
        /* a device opened again and lost before it drew a frame is not opened once more */
        snprintf(v->error, sizeof v->error, "%.400s, again on the device opened again before it drew a frame", why);
        v->unrecoverable = v->lost = true;
        return false;
    }
    if (v->device != VK_NULL_HANDLE) vkDeviceWaitIdle(v->device);
    for (target *t = v->targets; t != NULL; t = t->next) release_target(v, t);
    bool opened = reopen(v, v->cpu);
    if (!opened && v->cpu_retry && !v->cpu) {
        opened = reopen(v, true);
        if (opened) on_the_cpu(v, why);
    }
    for (target *t = v->targets; t != NULL && opened; t = t->next) {
        opened = make_target_image(v, t, t->w, t->h) && (t->surface == VK_NULL_HANDLE || presentable(v, t->surface));
        t->stale = t->surface != VK_NULL_HANDLE;
    }
    if (!opened) {
        char again[sizeof v->error];
        snprintf(again, sizeof again, "%s", v->error);
        snprintf(v->error, sizeof v->error, "%.240s; no device opened again: %.240s", why, again);
        v->unrecoverable = v->lost = true;
        return false;
    }
    describe(v);
    v->atlas_whole = true;
    v->unproven = true;
    v->recovered[RECOVERED_DEVICES]++;
    return true;
}

/* Makes window target T's lost surface anew through its maker, the swapchain on the one before and
 * that surface gone once the device is idle and their presents have signalled. Gives false where T
 * has no maker, or the new surface cannot be made or presented to: T's frames then fail. */
static bool remake_surface(vk *v, target *t) {
    if (t->make_surface == NULL) return false;
    retire_presentation(v, t, t->swapchain);
    t->swapchain = VK_NULL_HANDLE;
    vkDeviceWaitIdle(v->device);
    for (int s = 0; s < SLOTS; s++) settle(v, s);
    reclaim_presentation(v, true);
    vkDestroySurfaceKHR(v->instance, t->surface, NULL);
    t->surface = t->make_surface(t->surface_context, v->instance);
    if (t->surface == VK_NULL_HANDLE) {
        snprintf(v->error, sizeof v->error, "the window's surface was lost, and no new one was made");
        return false;
    }
    if (!presentable(v, t->surface)) return false;
    t->surface_lost = false;
    t->stale = true;
    v->recovered[RECOVERED_SURFACES]++;
    return true;
}

static umber_target *op_offscreen(umber_backend *b, int w, int h, int background, char *why, size_t why_size) {
    vk *v = (vk *)b;
    v->error[0] = '\0';
    if (broken(v) && !recover(v)) {
        snprintf(why, why_size, "the target: %s", v->error);
        return NULL;
    }
    target *t = new_target(v, w, h);
    if (t == NULL) snprintf(why, why_size, "the target: %s", v->error[0] ? v->error : "no memory");
    if (t != NULL) t->lane = background ? BACKGROUND : FRONT, t->base.background = background;
    return t != NULL ? &t->base : NULL;
}

static void op_close_target(umber_target *base) {
    target *t = (target *)base;
    vk *v = t->v;
    if (v->device == VK_NULL_HANDLE) {
        /* no device opened again: what the target held on the one lost went with it (release_target) */
        if (t->surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(v->instance, t->surface, NULL);
        forget_target(v, t);
        return;
    }
    if (t->surface == VK_NULL_HANDLE) {
        /* an offscreen target's image and readback go once the frames that may use them have finished */
        retire_both(v, &t->image, &t->readback);
        forget_target(v, t);
        return;
    }
    retire_presentation(v, t, t->swapchain);
    t->swapchain = VK_NULL_HANDLE;
    vkDeviceWaitIdle(v->device);
    for (int s = 0; s < SLOTS; s++) settle(v, s);
    reclaim_presentation(v, true);
    if (t->surface) vkDestroySurfaceKHR(v->instance, t->surface, NULL);
    free_buffer(v, &t->readback);
    free_image(v, &t->image);
    forget_target(v, t);
}

umber_target *umber_window_target(umber_backend *b, VkSurfaceKHR surface, const umber_window_options *o, char *why,
                                  size_t why_size) {
    vk *v = (vk *)b;
    v->error[0] = '\0';
    bool present = (!broken(v) || recover(v)) && presentable(v, surface);
    if (!present && !v->unrecoverable && v->cpu_retry && !v->cpu) {
        /* the GPU cannot present to the window: the device on the CPU draws everything in its place */
        char gpu[sizeof v->error];
        snprintf(gpu, sizeof gpu, "%s", v->error);
        pipelines_ready(v);
        if (v->device != VK_NULL_HANDLE) vkDeviceWaitIdle(v->device);
        for (target *t = v->targets; t != NULL; t = t->next) release_target(v, t);
        present = reopen(v, true);
        for (target *t = v->targets; t != NULL && present; t = t->next) present = make_target_image(v, t, t->w, t->h);
        if (present) {
            describe(v);
            v->atlas_whole = true;
            on_the_cpu(v, gpu);
            present = presentable(v, surface);
        } else {
            v->unrecoverable = v->lost = true;
        }
        if (!present) {
            char cpu[sizeof v->error];
            snprintf(cpu, sizeof cpu, "%s", v->error);
            snprintf(v->error, sizeof v->error, "%.240s; on the CPU in its place: %.240s", gpu, cpu);
        }
    }
    if (!present) snprintf(why, why_size, "%s", v->error);
    target *t = present ? new_target(v, o->width > 0 ? o->width : 1, o->height > 0 ? o->height : 1) : NULL;
    if (t == NULL) {
        if (present) snprintf(why, why_size, "the target: %s", v->error[0] ? v->error : "no memory");
        vkDestroySurfaceKHR(v->instance, surface, NULL);
        return NULL;
    }
    t->surface = surface;
    t->make_surface = o->make_surface, t->surface_context = o->surface_context;
    t->wanted_format = o->format, t->vsync = o->vsync, t->transparent = o->transparent;
    bool empty;
    if (!make_swapchain(v, t, &empty)) {
        snprintf(why, why_size, "the swapchain: %s", v->error);
        op_close_target(&t->base);
        return NULL;
    }
    t->stale = empty;
    return &t->base;
}

/* The image goes through retirement, so resizing waits for nothing; a window's swapchain is made
 * again before its next frame. */
static int op_resize(umber_target *base, int w, int h) {
    target *t = (target *)base;
    vk *v = t->v;
    entered(v);
    if (w == t->w && h == t->h && !t->stale) return 1;
    if (broken(v) && !recover(v)) return 0;
    if (!make_target_image(v, t, w, h)) return 0;
    t->stale = t->surface != VK_NULL_HANDLE;
    return 1;
}

static void op_size(const umber_target *base, int *w, int *h) {
    const target *t = (const target *)base;
    *w = t->w, *h = t->h;
}

static void op_capture(umber_target *base) { ((target *)base)->capture = true; }

/* passes ---------------------------------------------------------------------------------------- */

static void stamp(vk *v, slot *r, const char *name, uint32_t element) {
    if (r->query_count + 1 >= QUERIES) return;
    vkCmdWriteTimestamp2(r->cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, r->queries, r->query_count);
    if (name != NULL && r->pass_count < UMBER_MAX_PASSES) {
        /* the pass from this stamp to the next */
        snprintf(r->names[r->pass_count], sizeof r->names[0], "%s", name);
        r->elements[r->pass_count++] = element;
    }
    r->query_count++;
    (void)v;
}

static void begin_target(target *t, slot *r, bool clear, const float colour[4]) {
    VkRenderingAttachmentInfo a = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = t->image.view,
                                   .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                   .loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
                                   .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    if (clear) memcpy(a.clearValue.color.float32, colour, 4 * sizeof(float));
    VkRenderingInfo ri = {VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {(uint32_t)t->w, (uint32_t)t->h}},
                          .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &a};
    vkCmdBeginRendering(r->cmd, &ri);
    VkViewport vp = {0, 0, (float)t->w, (float)t->h, 0, 1};
    VkRect2D sc = {{0, 0}, {(uint32_t)t->w, (uint32_t)t->h}};
    vkCmdSetViewport(r->cmd, 0, 1, &vp);
    vkCmdSetScissor(r->cmd, 0, 1, &sc);
}

/* A lens pass: SOURCE read through PIPELINE into INTO, W by H, with the pass's constants. */
static void lens_pass(vk *v, slot *r, VkPipeline p, image *source, image *into, const float constants[8]) {
    move(r->cmd, into, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
         0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo a = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = into->view,
                                   .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                   .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
    VkRenderingInfo ri = {VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {(uint32_t)into->w, (uint32_t)into->h}},
                          .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &a};
    vkCmdBeginRendering(r->cmd, &ri);
    VkViewport vp = {0, 0, (float)into->w, (float)into->h, 0, 1};
    VkRect2D sc = {{0, 0}, {(uint32_t)into->w, (uint32_t)into->h}};
    vkCmdSetViewport(r->cmd, 0, 1, &vp);
    vkCmdSetScissor(r->cmd, 0, 1, &sc);
    vkCmdBindPipeline(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
    VkDescriptorImageInfo info = {v->sampler, source->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet w = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 0, .descriptorCount = 1,
                              .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &info};
    v->push_descriptor(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, v->lens_pipeline_layout, 0, 1, &w);
    vkCmdPushConstants(r->cmd, v->lens_pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32, constants);
    vkCmdDraw(r->cmd, 3, 1, 0, 0);
    vkCmdEndRendering(r->cmd);
    move(r->cmd, into, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
         VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

/* Where slot S's lens textures start in its copy of the array: each front slot's at a range of its
 * own, as the array is sized for; a background slot's at the first. */
static uint32_t lens_base(int s) { return LENS_SLOTS + (uint32_t)(s < RING ? s : 0) * UMBER_MAX_LENSES; }

/* Lens L's textures in slot S at least W by H, written into the slot's set. */
static bool fit_lens(vk *v, int s, uint32_t l, int w, int h) {
    slot *r = &v->slots[s];
    if (r->low[l].image != VK_NULL_HANDLE && r->low[l].w == w && r->low[l].h == h) return true;
    free_image(v, &r->low[l]);
    free_image(v, &r->other[l]);
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    int outer = v->fitting;
    v->fitting = s;
    bool made = make_image(v, &r->low[l], w, h, VK_FORMAT_R16G16B16A16_SFLOAT, usage) &&
                make_image(v, &r->other[l], w, h, VK_FORMAT_R16G16B16A16_SFLOAT, usage);
    v->fitting = outer;
    if (!made) return false;
    write_texture(v, lens_base(s) + l, &r->low[l], s);
    return true;
}

static void take_backdrop(vk *v, target *into, slot *r, const umber_take *t) {
    int f = t->factor;
    image *low = &r->low[t->lens], *other = &r->other[t->lens];
    float W = (float)into->w, H = (float)into->h;
    float down[8] = {(float)t->region[0] / W, (float)t->region[1] / H, (float)(t->region[0] + t->region[2]) / W,
                     (float)(t->region[1] + t->region[3]) / H, 1.0f / W, 1.0f / H, t->aliased ? 1.0f : (float)f, 0};
    float across[8] = {0, 0, 1, 1, 1.0f / (float)low->w, 0, t->sigma, t->radius};
    float along[8] = {0, 0, 1, 1, 0, 1.0f / (float)low->h, t->sigma, t->radius};
    lens_pass(v, r, v->down, &into->image, low, down);
    lens_pass(v, r, v->blur, low, other, across);
    lens_pass(v, r, v->blur, other, low, along);
}

/* pipelines ----------------------------------------------------------------------------------- */

/* A pipeline cache as umber keeps it: this header, then the driver's data, in a file of the cache's
 * directory named for the device and its cache's UUID (cache_name). */
static const char CACHE_MAGIC[16] = {'u', 'm', 'b', 'e', 'r', ' ', 'p', 'i', 'p', 'e', 'l', 'i', 'n', 'e', 's', '\n'};
enum { CACHE_MOST = 64 << 20, VULKAN_HEADER = 16 + VK_UUID_SIZE };
typedef struct cache_header {
    char magic[16];
    uint32_t vendor, device, driver;
    uint8_t uuid[VK_UUID_SIZE];
    uint32_t reserved;            /* 0 */
    uint64_t size;                /* the data's bytes */
    uint64_t sum;                 /* their FNV-1a hash */
} cache_header;

static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

/* The cache's file in directory DIR for PROPS's device: umber-pipelines-VENDOR-DEVICE-UUID, in hex.
 * A driver that compiles differently gives another UUID, so another file. */
static char *cache_name(const char *dir, const VkPhysicalDeviceProperties *props) {
    char name[96];
    int at = snprintf(name, sizeof name, "umber-pipelines-%04x-%04x-", props->vendorID, props->deviceID);
    for (unsigned i = 0; i < VK_UUID_SIZE; i++) at += snprintf(name + at, sizeof name - (size_t)at, "%02x", props->pipelineCacheUUID[i]);
    size_t length = strlen(dir) + 1 + strlen(name) + 1;
    char *path = malloc(length);
    if (path != NULL) snprintf(path, length, "%s/%s", dir, name);
    return path;
}

/* Reads the cache at v->cache_path into v->cache_data where it is umber's, made by this device and
 * driver, and whole: its header's sizes and hash agree, and the driver's own header within is a
 * VkPipelineCacheHeaderVersionOne, exactly 32 bytes, of this device and cache UUID. A file there
 * that is not is left as it is, never read into the driver nor written over, and said once. */
static void load_cache(vk *v, const VkPhysicalDeviceProperties *props) {
    FILE *f = fopen(v->cache_path, "rb");
    if (f == NULL) {
        v->cache_found = errno == ENOENT ? CACHE_ABSENT : CACHE_FOREIGN;
    } else {
        cache_header h;
        uint8_t *data = NULL;
        size_t got = fread(&h, 1, sizeof h, f);
        if (got < sizeof h.magic || memcmp(h.magic, CACHE_MAGIC, sizeof h.magic) != 0) {
            v->cache_found = CACHE_FOREIGN;
        } else if (got != sizeof h) {
            v->cache_found = CACHE_CORRUPT;
        } else if (h.vendor != props->vendorID || h.device != props->deviceID || h.driver != props->driverVersion ||
                   memcmp(h.uuid, props->pipelineCacheUUID, VK_UUID_SIZE) != 0) {
            v->cache_found = CACHE_STALE;
        } else if (h.size < VULKAN_HEADER || h.size > CACHE_MOST || (data = malloc(h.size)) == NULL ||
                   fread(data, 1, h.size, f) != h.size || fgetc(f) != EOF || fnv(data, h.size) != h.sum) {
            v->cache_found = CACHE_CORRUPT;
        } else {
            /* VkPipelineCacheHeaderVersionOne: its length, its version, vendor, device, the cache's UUID */
            uint32_t words[4];
            memcpy(words, data, sizeof words);
            bool whole = words[0] == VULKAN_HEADER && words[1] == VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
                         words[2] == props->vendorID && words[3] == props->deviceID &&
                         memcmp(data + 16, props->pipelineCacheUUID, VK_UUID_SIZE) == 0;
            v->cache_found = whole ? CACHE_LOADED : CACHE_CORRUPT;
        }
        fclose(f);
        if (v->cache_found == CACHE_LOADED) {
            v->cache_data = data, v->cache_size = h.size;
        } else {
            free(data);
        }
    }
    if (v->cache_found != CACHE_ABSENT && v->cache_found != CACHE_LOADED) {
        fprintf(stderr, "umber: the pipeline cache %s is %s, so umber neither reads nor replaces it; a person may remove it\n",
                v->cache_path,
                v->cache_found == CACHE_STALE     ? "another driver's"
                : v->cache_found == CACHE_CORRUPT ? "damaged"
                                                  : "not umber's, or cannot be read");
    }
}

/* Keeps the driver's cache at v->cache_path where nothing lay there at open. The file is made with
 * no name (O_TMPFILE) in the cache's directory, written whole and synced, then given its name with
 * linkat, which fails where anything has come to lie there; a file left unnamed vanishes as its
 * descriptor closes. umber so takes no name away from anything: no path is removed, moved or
 * truncated. Where the directory's filesystem cannot make an unnamed file, no cache is kept, and
 * that is said once. */
static void keep_cache(vk *v) {
    if (v->cache_found != CACHE_ABSENT || v->cache_kept) return;
    v->cache_kept = true;
    size_t size = 0;
    if (vkGetPipelineCacheData(v->device, v->cache, &size, NULL) != VK_SUCCESS || size < VULKAN_HEADER || size > CACHE_MOST) return;
    uint8_t *data = malloc(size);
    char *dir = strdup(v->cache_path);
    char *slash = dir != NULL ? strrchr(dir, '/') : NULL;
    if (data == NULL || slash == NULL || vkGetPipelineCacheData(v->device, v->cache, &size, data) != VK_SUCCESS) {
        free(dir);
        free(data);
        return;
    }
    *slash = '\0';
    const char *name = slash + 1;
    int fd = open(dir[0] != '\0' ? dir : "/", O_TMPFILE | O_WRONLY | O_CLOEXEC, 0600);
    int place = fd >= 0 ? open(dir[0] != '\0' ? dir : "/", O_PATH | O_DIRECTORY | O_CLOEXEC) : -1;
    if (fd < 0) {
        fprintf(stderr, "umber: the pipeline cache's directory %s cannot hold an unnamed file (%s), so no cache is kept\n",
                dir[0] != '\0' ? dir : "/", strerror(errno));
    } else if (place >= 0) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(v->physical, &props);
        cache_header h = {.vendor = props.vendorID, .device = props.deviceID, .driver = props.driverVersion, .size = size,
                          .sum = fnv(data, size)};
        memcpy(h.magic, CACHE_MAGIC, sizeof h.magic);
        memcpy(h.uuid, props.pipelineCacheUUID, VK_UUID_SIZE);
        if (write(fd, &h, sizeof h) == (ssize_t)sizeof h && write(fd, data, size) == (ssize_t)size && fsync(fd) == 0 &&
            linkat(fd, "", place, name, AT_EMPTY_PATH) != 0 && errno != EEXIST) {
            /* naming a descriptor's file directly may need privilege; its /proc link does not */
            char self[64];
            snprintf(self, sizeof self, "/proc/self/fd/%d", fd);
            linkat(AT_FDCWD, self, place, name, AT_SYMLINK_FOLLOW);
        }
    }
    if (place >= 0) close(place);
    if (fd >= 0) close(fd);
    free(dir);
    free(data);
}

/* Makes the pipelines, through the cache where one was given, and keeps the cache. */
static bool make_pipelines(vk *v) {
    VkPipelineCacheCreateInfo ci = {VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, .initialDataSize = v->cache_size,
                                    .pInitialData = v->cache_data};
    if (!check(v, vkCreatePipelineCache(v->device, &ci, NULL, &v->cache), "vkCreatePipelineCache")) return false;
    VkShaderModule shapes = module(v, umber_shapes_spv, sizeof umber_shapes_spv);
    VkShaderModule lens = module(v, umber_lens_spv, sizeof umber_lens_spv);
    if (shapes != VK_NULL_HANDLE && lens != VK_NULL_HANDLE) {
        v->shapes = pipeline(v, v->shapes_layout, shapes, "vertex_main", "fragment_main", VK_FORMAT_R8G8B8A8_UNORM, OVER);
        v->punch = pipeline(v, v->shapes_layout, shapes, "vertex_main", "fragment_main", VK_FORMAT_R8G8B8A8_UNORM, PUNCH);
        v->down = pipeline(v, v->lens_pipeline_layout, lens, "cover_main", "down_main", VK_FORMAT_R16G16B16A16_SFLOAT, REPLACE);
        v->blur = pipeline(v, v->lens_pipeline_layout, lens, "cover_main", "blur_main", VK_FORMAT_R16G16B16A16_SFLOAT, REPLACE);
    }
    vkDestroyShaderModule(v->device, shapes, NULL);
    vkDestroyShaderModule(v->device, lens, NULL);
    if (v->shapes == VK_NULL_HANDLE || v->punch == VK_NULL_HANDLE || v->down == VK_NULL_HANDLE || v->blur == VK_NULL_HANDLE)
        return false;
    if (v->cache_path != NULL) keep_cache(v);
    return true;
}

static int make_on_thread(void *data) {
    vk *v = data;
    on_maker = true;
    v->pipelines_made = make_pipelines(v);
    return 0;
}

/* Whether the pipelines are made, waiting for the thread making them; a failure there is the
 * backend's error from then on. */
static bool pipelines_ready(vk *v) {
    if (v->making_started && !v->making_joined) {
        thrd_join(v->making, NULL);
        v->making_joined = true;
        if (!v->pipelines_made) snprintf(v->error, sizeof v->error, "pipelines: %s", v->maker_error[0] ? v->maker_error : "not made");
        /* the join orders the maker's writes before these reads */
        if (v->maker_lost) v->lost = true;
    }
    return v->pipelines_made;
}

/* frames -------------------------------------------------------------------------------------- */

/* Writes into ring slot S's copy of the texture array every texture changed since that slot's
 * last frame: an image let go is replaced by the atlas, which no instance of a later frame names
 * in its place. */
static void refresh_slot(vk *v, int s) {
    for (uint32_t i = 1; i <= UMBER_IMAGES; i++) {
        if (!(v->stale[i] & (1u << s))) continue;
        write_texture(v, i, v->textures[i].image != VK_NULL_HANDLE ? &v->textures[i] : &v->textures[UMBER_ATLAS], s);
        v->stale[i] &= (uint8_t)~(1u << s);
    }
}

/* Gives a window target an image to present into, its swapchain made again where it went out of
 * date. Gives 0 on failure, and leaves *SKIP where the surface has no area to draw into now. */
static int acquire(vk *v, target *t, slot *r, uint32_t *swap, bool *skip) {
    *skip = false;
    for (int attempt = 0; attempt < 2; attempt++) {
        if (t->stale || t->swapchain == VK_NULL_HANDLE) {
            bool empty;
            if (!make_swapchain(v, t, &empty)) return 0;
            if (empty) {
                t->stale = true;
                *skip = true;
                return 1;
            }
        }
        VkResult a = vkAcquireNextImageKHR(v->device, t->swapchain, UINT64_MAX, r->acquired, VK_NULL_HANDLE, swap);
        if (a == VK_SUCCESS) return 1;
        if (a == VK_SUBOPTIMAL_KHR) {
            /* presents as it is, and is made again before the next frame */
            t->stale = true;
            return 1;
        }
        if (a != VK_ERROR_OUT_OF_DATE_KHR) return surface_check(v, t, a, "vkAcquireNextImageKHR");
        t->stale = true;
    }
    return check(v, VK_ERROR_OUT_OF_DATE_KHR, "vkAcquireNextImageKHR");
}

/* What a frame changes from its recording on, as it was before, put back where the frame is not
 * submitted. */
typedef struct unsubmitted {
    VkImageLayout atlas, low[UMBER_MAX_LENSES], other[UMBER_MAX_LENSES];
    uint64_t taken_back_latest;
} unsubmitted;

static unsubmitted before_recording(vk *v, const slot *r) {
    unsubmitted u = {.atlas = v->textures[UMBER_ATLAS].layout, .taken_back_latest = v->taken_back_latest};
    for (int k = 0; k < UMBER_MAX_LENSES; k++) u.low[k] = r->low[k].layout, u.other[k] = r->other[k].layout;
    return u;
}

/* Puts back what a frame recorded into slot R of lane L and did not submit, as U kept it: the atlas's
 * and the slot's lens textures' layouts (the target's own starts each frame anew), the uploads it
 * carried, waiting again with their images as made, and a window's image SWAP, given back with its
 * acquisition's semaphore waited on, so the next frame starts as if this one had not been tried.
 * Gives 0, the frame's error kept. */
static int unsubmit(vk *v, lane *l, target *t, slot *r, const unsubmitted *u, bool window, uint32_t swap) {
    char why[sizeof v->error];
    snprintf(why, sizeof why, "%s", v->error);
    v->textures[UMBER_ATLAS].layout = u->atlas;
    for (int k = 0; k < UMBER_MAX_LENSES; k++) r->low[k].layout = u->low[k], r->other[k].layout = u->other[k];
    v->taken_back_latest = u->taken_back_latest;
    for (uint32_t i = 0; i < r->done_count; i++) {
        v->textures[r->done[i].slot].layout = VK_IMAGE_LAYOUT_UNDEFINED;
        v->taken_back[r->done[i].slot] = 0;
    }
    if (r->done_count > 0) {
        if (v->pending_count == 0 && t->lane == FRONT) {
            /* a front frame carried the whole list */
            free(v->pending);
            v->pending = r->done, v->pending_count = v->pending_capacity = r->done_count;
        } else {
            /* a background frame carried those it draws, out of a list with room for them still */
            memcpy(v->pending + v->pending_count, r->done, r->done_count * sizeof *r->done);
            v->pending_count += r->done_count;
            free(r->done);
        }
        r->done = NULL, r->done_count = 0;
    }
    /* nothing was captured: what is read is never a frame that was not drawn */
    t->captured = false;
    if (window) {
        /* the acquisition's semaphore is waited on, and the image given back unpresented */
        VkSemaphoreSubmitInfo wait = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = r->acquired,
                                      .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        VkSubmitInfo2 waited = {VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .waitSemaphoreInfoCount = 1, .pWaitSemaphoreInfos = &wait};
        bool settled = vkQueueSubmit2(l->queue, 1, &waited, VK_NULL_HANDLE) == VK_SUCCESS &&
                       vkDeviceWaitIdle(v->device) == VK_SUCCESS;
        VkReleaseSwapchainImagesInfoKHR given = {VK_STRUCTURE_TYPE_RELEASE_SWAPCHAIN_IMAGES_INFO_KHR, .swapchain = t->swapchain,
                                                 .imageIndexCount = 1, .pImageIndices = &swap};
        if (!settled || v->release_images == NULL || v->release_images(v->device, &given) != VK_SUCCESS) t->stale = true;
        if (!settled) {
            /* the semaphore, still to be signalled, is replaced once nothing runs; the swapchain made
             * again takes the image with it */
            vkDeviceWaitIdle(v->device);
            VkSemaphoreCreateInfo sci = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            VkSemaphore fresh = VK_NULL_HANDLE;
            if (vkCreateSemaphore(v->device, &sci, NULL, &fresh) == VK_SUCCESS) {
                vkDestroySemaphore(v->device, r->acquired, NULL);
                r->acquired = fresh;
            } else {
                v->unrecoverable = v->lost = true;
            }
        }
    }
    snprintf(v->error, sizeof v->error, "%s", why);
    return 0;
}

/* The slot of lane L the next frame draws in: the next in turn where its frame has finished, else
 * any other whose frame has, else the one holding the lane's oldest frame, which drawing waits for.
 * A frame waits for an earlier one of its own lane only, and only when every slot it may take
 * holds one unfinished. */
static int take(vk *v, lane *l) {
    int s = l->first + (int)l->next;
    if (finished(v, s)) return s;
    for (int k = l->first; k < l->first + l->count; k++) {
        if (finished(v, k)) return k;
        if (v->slots[k].serial < v->slots[s].serial) s = k;
    }
    return s;
}

/* Whether PLAN draws image REF. */
static bool names(const umber_plan *plan, uint32_t ref) {
    for (uint32_t i = 0; i < plan->instance_count; i++) {
        if (plan->instances[i].meta[0] == UMBER_I_IMAGE && plan->instances[i].meta[1] == ref) return true;
    }
    return false;
}

/* The uploads a frame of LANE carries: a front frame every one waiting, a background frame those of
 * the images PLAN draws, the rest waiting on. Gives how many, their array in *TAKEN. */
static bool carry(vk *v, int lane_number, const umber_plan *plan, pending **taken, uint32_t *count) {
    *taken = NULL, *count = 0;
    if (lane_number == FRONT) {
        *count = v->pending_count;
        *taken = v->pending;
        v->pending = NULL, v->pending_count = v->pending_capacity = 0;
        return true;
    }
    uint32_t n = 0;
    for (uint32_t i = 0; i < v->pending_count; i++) n += names(plan, v->pending[i].slot);
    if (n == 0) return true;
    *taken = malloc(n * sizeof **taken);
    if (*taken == NULL) {
        snprintf(v->error, sizeof v->error, "the frame's uploads: no memory");
        return false;
    }
    for (uint32_t i = 0; i < v->pending_count;) {
        if (!names(plan, v->pending[i].slot)) {
            i++;
            continue;
        }
        (*taken)[(*count)++] = v->pending[i];
        v->pending[i] = v->pending[--v->pending_count];
    }
    return true;
}

/* The background frame a front frame drawing PLAN waits for: the newest unfinished one that took up
 * an image it draws, or 0. */
static uint64_t waits_for_back(vk *v, const umber_plan *plan) {
    uint64_t after = 0, done = v->lanes[BACKGROUND].completed;
    if (v->taken_back_latest <= done) return 0;
    for (uint32_t i = 0; i < plan->instance_count; i++) {
        const umber_instance *in = &plan->instances[i];
        if (in->meta[0] != UMBER_I_IMAGE || in->meta[1] > UMBER_IMAGES) continue;
        uint64_t taken = v->taken_back[in->meta[1]];
        after = taken > done && taken > after ? taken : after;
    }
    return after;
}

static bool restore(vk *v, const umber_plan *plan);

/* Keeps PLAN as T's frame captured, to draw it again where the device is lost before it is read. A
 * frame that cannot be kept for want of memory is not, and a loss before its reading fails that. */
static void keep_frame(target *t, const umber_plan *plan, bool presented) {
    kept_frame *k = &t->kept;
    if (plan->instances == k->instances) return;
    umber_instance *instances = realloc(k->instances, (plan->instance_count + 1) * sizeof *instances);
    if (instances != NULL) k->instances = instances;
    umber_op *ops = realloc(k->ops, (plan->op_count + 1) * sizeof *ops);
    if (ops != NULL) k->ops = ops;
    if (instances == NULL || ops == NULL) {
        free(k->instances);
        free(k->ops);
        *k = (kept_frame){0};
        return;
    }
    memcpy(k->instances, plan->instances, plan->instance_count * sizeof *instances);
    memcpy(k->ops, plan->ops, plan->op_count * sizeof *ops);
    k->instance_count = plan->instance_count, k->op_count = plan->op_count;
    memcpy(k->clear, plan->clear, sizeof k->clear);
    k->frame = plan->frame;
    k->presented = presented;
    k->images_given = t->v->images_given;
}

/* Draws PLAN into T once: 0 on failure, which op_frame may meet by recovering and drawing it again. */
static int frame_once(vk *v, target *t, const umber_plan *plan, umber_record *rec) {
    lane *l = &v->lanes[t->lane];
    bool back = t->lane == BACKGROUND;
    bool passes = (plan->recording & UMBER_RECORD_PASSES) != 0;
    uint64_t t0 = now_ns();
    if (v->lost || !pipelines_ready(v)) return 0;
    if (!back) {
        /* what the background lane finished, so what both lanes let go can be freed */
        for (int k = RING; k < SLOTS; k++) finished(v, k);
        reclaim_presentation(v, false);
    }
    bool window = t->surface != VK_NULL_HANDLE, skip = false;
    int s = take(v, l);
    slot *r = &v->slots[s];
    if (!settle(v, s) || v->lost) return 0;
    v->drawing = s, v->plan = plan;
    /* the images it draws that wait to go up again, made before anything this frame holds */
    if (!restore(v, plan)) return 0;
    uint64_t t1 = now_ns();
    /* uploads: the instances, the atlas's changed rectangle (all of it on a device opened again), and
     * images made since the last frame; what a frame allocates is made before a window's image is
     * acquired where it can be, and a failure after the acquisition gives the image back (unsubmit) */
    VkDeviceSize ibytes = (VkDeviceSize)plan->instance_count * sizeof(umber_instance);
    if (!fit_buffer(v, &r->instances, ibytes + 1, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) return 0;
    memcpy(r->instances.mapped, plan->instances, ibytes);
    VkDescriptorBufferInfo bi = {r->instances.buffer, 0, VK_WHOLE_SIZE};
    VkWriteDescriptorSet bw = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = r->set, .dstBinding = 0, .descriptorCount = 1,
                               .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi};
    vkUpdateDescriptorSets(v->device, 1, &bw, 0, NULL);
    if (!back && plan->atlas != NULL) v->atlas = plan->atlas;
    bool atlas_whole = !back && v->atlas_whole && plan->atlas != NULL;
    const int32_t whole[4] = {0, 0, UMBER_ATLAS_SIDE, UMBER_ATLAS_SIDE};
    const int32_t *d = atlas_whole ? whole : plan->atlas_dirty;
    VkDeviceSize abytes = (VkDeviceSize)d[2] * d[3] * 4;
    if (abytes > 0) {
        if (!fit_buffer(v, &r->staging, abytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) return 0;
        for (int y = 0; y < d[3]; y++) {
            memcpy((uint8_t *)r->staging.mapped + (size_t)y * d[2] * 4,
                   plan->atlas + ((size_t)(d[1] + y) * UMBER_ATLAS_SIDE + (size_t)d[0]) * 4, (size_t)d[2] * 4);
        }
    }
    for (const umber_op *o = plan->ops; o < plan->ops + plan->op_count; o++) {
        if (o->kind == UMBER_OP_TAKE &&
            !fit_lens(v, s, o->take.lens, o->take.region[2] / o->take.factor, o->take.region[3] / o->take.factor))
            return 0;
    }
    bool presented = t->capture_presented && window;
    if ((t->capture || presented) && t->readback.size < (VkDeviceSize)t->w * t->h * 4) {
        /* the readback it had goes once the copies of earlier frames into it have finished */
        retire_both(v, NULL, &t->readback);
        if (!fit_buffer(v, &t->readback, (VkDeviceSize)t->w * t->h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT)) return 0;
    }
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    if (!check(v, vkResetCommandPool(v->device, r->pool, 0), "vkResetCommandPool") ||
        !check(v, vkBeginCommandBuffer(r->cmd, &begin), "vkBeginCommandBuffer"))
        return 0;
    uint32_t swap = 0;
    if (window && !acquire(v, t, r, &swap, &skip)) return 0;
    if (skip) {
        /* a window with no area draws nothing until it has some */
        rec->cpu_ns[UMBER_SPAN_PRESENT] = now_ns() - t0;
        return UMBER_FRAME_SKIPPED;
    }
    const unsubmitted undo = before_recording(v, r);
    l->next = (uint32_t)(s - l->first + 1) % (uint32_t)l->count;
    refresh_slot(v, s);
    pending *carried = NULL;
    uint32_t carried_count = 0;
    if (!carry(v, t->lane, plan, &carried, &carried_count)) return unsubmit(v, l, t, r, &undo, window, swap);
    uint64_t image_bytes = 0;
    for (uint32_t i = 0; i < carried_count; i++) {
        const image *im = &v->textures[carried[i].slot];
        image_bytes += (uint64_t)im->w * (uint64_t)im->h * 4;
    }
    rec->instance_bytes = ibytes;
    rec->glyph_bytes = abytes;
    rec->bytes_uploaded = ibytes + abytes + image_bytes;
    uint64_t t2 = now_ns();

    vkCmdResetQueryPool(r->cmd, r->queries, 0, QUERIES);
    r->query_count = 0, r->pass_count = 0;
    stamp(v, r, passes ? "upload" : NULL, 0);
    for (uint32_t i = 0; i < carried_count; i++) {
        image *im = &v->textures[carried[i].slot];
        move(r->cmd, im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT,
             VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkBufferImageCopy c = {.bufferOffset = carried[i].offset, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                               .imageExtent = {(uint32_t)im->w, (uint32_t)im->h, 1}};
        vkCmdCopyBufferToImage(r->cmd, v->pages[carried[i].page].buf.buffer, im->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
        move(r->cmd, im, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
             VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    /* the uploads' staging goes once this frame has finished; an image a background frame took up
     * is waited for by a front frame drawing it before that frame has finished */
    r->done = carried, r->done_count = carried_count;
    for (uint32_t i = 0; i < carried_count; i++) v->taken_back[carried[i].slot] = back ? l->submitted + 1 : 0;
    if (back && carried_count > 0) v->taken_back_latest = l->submitted + 1;
    image *atlas = &v->textures[UMBER_ATLAS];
    if (!back && atlas->layout == VK_IMAGE_LAYOUT_UNDEFINED) {
        /* the atlas starts clear; the core sends the rectangles it fills */
        move(r->cmd, atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_CLEAR_BIT,
             VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkClearColorValue zero = {{0, 0, 0, 0}};
        VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(r->cmd, atlas->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &all);
        move(r->cmd, atlas, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
             VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    if (abytes > 0) {
        move(r->cmd, atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_CLEAR_BIT,
             VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkBufferImageCopy c = {.bufferRowLength = (uint32_t)d[2], .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                               .imageOffset = {d[0], d[1], 0}, .imageExtent = {(uint32_t)d[2], (uint32_t)d[3], 1}};
        vkCmdCopyBufferToImage(r->cmd, r->staging.buffer, atlas->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
        move(r->cmd, atlas, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
             VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    /* what the target held goes: its last frame was copied out or read by a lens before this one */
    t->image.layout = VK_IMAGE_LAYOUT_UNDEFINED;
    move(r->cmd, &t->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
         VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_BLIT_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
             VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
         0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
         VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    if (passes) stamp(v, r, "main", 0);
    begin_target(t, r, true, plan->clear);
    VkPipeline bound = VK_NULL_HANDLE;
    uint32_t constants[4];
    float viewport[2] = {(float)t->w, (float)t->h};
    memcpy(constants, viewport, sizeof viewport);
    constants[3] = lens_base(s);
    for (const umber_op *o = plan->ops; o < plan->ops + plan->op_count; o++) {
        if (o->kind == UMBER_OP_DRAW) {
            VkPipeline wanted = o->punch ? v->punch : v->shapes;
            if (bound != wanted) {
                vkCmdBindPipeline(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wanted);
                rec->pipeline_binds++;
                if (bound == VK_NULL_HANDLE) {
                    vkCmdBindDescriptorSets(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, v->shapes_layout, 0, 1, &r->set, 0, NULL);
                    rec->descriptor_binds++;
                }
                bound = wanted;
            }
            constants[2] = o->first;
            vkCmdPushConstants(r->cmd, v->shapes_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16, constants);
            vkCmdDraw(r->cmd, 6, o->count, 0, 0);
            rec->draws++;
            continue;
        }
        vkCmdEndRendering(r->cmd);
        rec->pass_breaks++;
        if (passes) stamp(v, r, "lens", o->take.element);
        move(r->cmd, &t->image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
             VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        take_backdrop(v, t, r, &o->take);
        rec->draws += 3, rec->pipeline_binds += 3, rec->descriptor_binds += 3;
        move(r->cmd, &t->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
             VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
             VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
        if (passes) stamp(v, r, "main", 0);
        begin_target(t, r, false, NULL);
        bound = VK_NULL_HANDLE;
    }
    vkCmdEndRendering(r->cmd);
    if (passes) stamp(v, r, window ? "present" : "readback", 0);
    move(r->cmd, &t->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
         VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_BLIT_BIT | VK_PIPELINE_STAGE_2_COPY_BIT,
         VK_ACCESS_2_TRANSFER_READ_BIT);
    VkDeviceSize read_bytes = (VkDeviceSize)t->w * t->h * 4;
    if ((t->capture || presented) && t->readback.size < read_bytes) {
        /* the swapchain made anew as the image was acquired made the target larger */
        retire_both(v, NULL, &t->readback);
        if (!fit_buffer(v, &t->readback, read_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT)) return unsubmit(v, l, t, r, &undo, window, swap);
    }
    if (t->capture || presented) {
        /* the readback is copied into after the copies of the target's earlier frames */
        VkMemoryBarrier2 mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                               .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                               .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT};
        VkDependencyInfo dep = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &mb};
        vkCmdPipelineBarrier2(r->cmd, &dep);
    }
    if (window) {
        image sw = {.image = t->swap_images[swap], .layout = VK_IMAGE_LAYOUT_UNDEFINED};
        move(r->cmd, &sw, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, 0, VK_PIPELINE_STAGE_2_BLIT_BIT,
             VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkImageBlit blit = {{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {{0, 0, 0}, {t->w, t->h, 1}},
                            {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {{0, 0, 0}, {t->w, t->h, 1}}};
        vkCmdBlitImage(r->cmd, t->image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, sw.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                       &blit, VK_FILTER_NEAREST);
        if (presented) {
            /* the image as it goes to the presentation engine, in the swapchain's own byte order */
            move(r->cmd, &sw, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                 VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
            VkBufferImageCopy c = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {(uint32_t)t->w, (uint32_t)t->h, 1}};
            vkCmdCopyImageToBuffer(r->cmd, sw.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, t->readback.buffer, 1, &c);
            move(r->cmd, &sw, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                 VK_PIPELINE_STAGE_2_NONE, 0);
        } else {
            move(r->cmd, &sw, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                 VK_PIPELINE_STAGE_2_NONE, 0);
        }
    }
    t->captured = t->capture || presented;
    if (t->captured) {
        keep_frame(t, plan, presented);
        t->redraw = false;
        t->captured_w = t->w, t->captured_h = t->h;
        VkBufferImageCopy c = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {(uint32_t)t->w, (uint32_t)t->h, 1}};
        if (!presented) {
            vkCmdCopyImageToBuffer(r->cmd, t->image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, t->readback.buffer, 1, &c);
        }
        VkMemoryBarrier2 mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                               .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
                               .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT};
        VkDependencyInfo dep = {VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &mb};
        vkCmdPipelineBarrier2(r->cmd, &dep);
        t->capture = t->capture_presented = false;
    }
    stamp(v, r, NULL, 0);
    if (!check(v, vkEndCommandBuffer(r->cmd), "vkEndCommandBuffer")) return unsubmit(v, l, t, r, &undo, window, swap);
    uint64_t t3 = now_ns();
    VkCommandBufferSubmitInfo cbi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = r->cmd};
    /* a background frame runs after the front frames before it, whose uploads it may read; a front
     * frame after a background one only where it draws an image that one took up */
    VkSemaphoreSubmitInfo waits[2], signals[2];
    uint32_t wait_count = 0, signal_count = 0;
    if (window) {
        waits[wait_count++] = (VkSemaphoreSubmitInfo){VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = r->acquired,
                                                      .stageMask = VK_PIPELINE_STAGE_2_BLIT_BIT};
    }
    uint64_t after = back ? v->lanes[FRONT].submitted : waits_for_back(v, plan);
    if (after > 0) {
        waits[wait_count++] = (VkSemaphoreSubmitInfo){VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                                                      .semaphore = v->lanes[back ? FRONT : BACKGROUND].timeline, .value = after,
                                                      .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    }
    signals[signal_count++] = (VkSemaphoreSubmitInfo){VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = l->timeline,
                                                      .value = l->submitted + 1, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    if (window) {
        signals[signal_count++] = (VkSemaphoreSubmitInfo){VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = t->rendered[swap],
                                                          .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    }
    VkSubmitInfo2 submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .waitSemaphoreInfoCount = wait_count, .pWaitSemaphoreInfos = waits,
                            .commandBufferInfoCount = 1, .pCommandBufferInfos = &cbi,
                            .signalSemaphoreInfoCount = signal_count, .pSignalSemaphoreInfos = signals};
    VkResult submitted = vkQueueSubmit2(l->queue, 1, &submit, r->fence);
    /* a submission that fails leaves what it names as it was, so it may be made again */
    if (freed_for(v, submitted)) submitted = tried_again(v, vkQueueSubmit2(l->queue, 1, &submit, r->fence));
    if (!check(v, submitted, "vkQueueSubmit2")) return v->lost ? 0 : unsubmit(v, l, t, r, &undo, window, swap);
    if (atlas_whole) v->atlas_whole = false;
    v->unproven = false;
    r->submitted = true;
    r->serial = ++l->submitted;
    r->frame = plan->frame;
    if (t->captured) t->captured_serial = r->serial;
    v->last = s;
    t->last = s;
    uint64_t t4 = now_ns();
    if (window) {
        /* every present takes a fence, without which its presentation could not be let go */
        VkFence fence = present_fence(v, t, swap);
        if (fence == VK_NULL_HANDLE) {
            abandon_present(v, t, swap);
            return 0;
        }
        VkSwapchainPresentFenceInfoKHR fenced = {VK_STRUCTURE_TYPE_SWAPCHAIN_PRESENT_FENCE_INFO_KHR, .swapchainCount = 1,
                                                 .pFences = &fence};
        VkPresentInfoKHR pi = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .pNext = &fenced, .waitSemaphoreCount = 1,
                               .pWaitSemaphores = &t->rendered[swap], .swapchainCount = 1, .pSwapchains = &t->swapchain,
                               .pImageIndices = &swap};
        VkResult p = vkQueuePresentKHR(l->queue, &pi);
        if (!enqueued(p)) abandon_present(v, t, swap);
        if (p == VK_SUBOPTIMAL_KHR || p == VK_ERROR_OUT_OF_DATE_KHR) {
            t->stale = true;
        } else if (p != VK_SUCCESS) {
            return surface_check(v, t, p, "vkQueuePresentKHR");
        }
    }
    uint64_t t5 = now_ns();
    rec->cpu_ns[UMBER_SPAN_UPLOAD] = t2 - t1;
    rec->cpu_ns[UMBER_SPAN_RECORD] = t3 - t2;
    rec->cpu_ns[UMBER_SPAN_SUBMIT] = t4 - t3;
    rec->cpu_ns[UMBER_SPAN_PRESENT] = (t1 - t0) + (t5 - t4);
    return UMBER_FRAME_DRAWN;
}

/* Draws PLAN into T. A frame that meets a lost device, or pipelines that could not be made, is
 * drawn again on a device opened again (recover); one whose window lost its surface, on a surface
 * made anew (remake_surface); each once. */
static int op_frame(umber_backend *b, umber_target *base, const umber_plan *plan, umber_record *rec) {
    vk *v = (vk *)b;
    target *t = (target *)base;
    unsigned char *before = malloc(offsetof(umber_record, elements));
    if (before == NULL) return starve(v, "the frame's record");
    memcpy(before, rec, offsetof(umber_record, elements));
    /* a frame drawn again keeps what it was asked to keep */
    bool capture = t->capture, capture_presented = t->capture_presented;
    int drawn = 0;
    for (int attempt = 0; attempt < 2 && drawn == 0; attempt++) {
        if (attempt > 0) memcpy(rec, before, offsetof(umber_record, elements));
        t->capture = capture, t->capture_presented = capture_presented;
        if (broken(v) && !recover(v)) break;
        if (t->surface_lost && t->make_surface == NULL) {
            /* the frame that met the loss said where */
            if (attempt == 0) snprintf(v->error, sizeof v->error, "the window's surface was lost, and its target has to be made anew");
            break;
        }
        if (t->surface_lost && !remake_surface(v, t)) {
            char why[sizeof v->error];
            snprintf(why, sizeof why, "%s", v->error);
            snprintf(v->error, sizeof v->error, "the window's surface was lost, and no new one draws: %.400s", why);
            break;
        }
        v->error[0] = '\0';
        drawn = frame_once(v, t, plan, rec);
        v->drawing = -1, v->plan = NULL;
        if (drawn == 0 && !broken(v) && !t->surface_lost) break;
    }
    free(before);
    /* lost again on the device opened again: the backend is lost for good, saying both */
    if (drawn == 0 && broken(v) && v->unproven) recover(v);
    rec->recovered_devices = v->recovered[RECOVERED_DEVICES];
    rec->recovered_memory = v->recovered[RECOVERED_MEMORY];
    rec->recovered_surfaces = v->recovered[RECOVERED_SURFACES];
    rec->recovered_cpu = v->recovered[RECOVERED_CPU];
    return drawn;
}

/* An image T's kept frame draws that was given again or dropped since it was kept, or 0 for none. */
static uint32_t replaced_since_kept(const vk *v, const target *t) {
    for (uint32_t i = 0; i < t->kept.instance_count; i++) {
        const umber_instance *in = &t->kept.instances[i];
        uint32_t ref = in->meta[1];
        if (in->meta[0] == UMBER_I_IMAGE && ref <= UMBER_IMAGES && v->given_at[ref] > t->kept.images_given) return ref;
    }
    return 0;
}

/* Draws T's kept frame again, lost with its device, so it is there to be read; a frame whose images
 * have been replaced since is lost, as it can no longer be drawn as it was. */
static bool redraw(vk *v, target *t) {
    uint32_t replaced = replaced_since_kept(v, t);
    if (replaced != 0) {
        snprintf(v->error, sizeof v->error, "the captured frame was lost with its device, and image %u it drew has been replaced since",
                 replaced);
        t->captured = t->redraw = false;
        return false;
    }
    umber_record *rec = calloc(1, sizeof *rec);
    if (rec == NULL) return starve(v, "the kept frame's record");
    umber_plan plan = {.frame = t->kept.frame, .instances = t->kept.instances, .instance_count = t->kept.instance_count,
                       .ops = t->kept.ops, .op_count = t->kept.op_count, .atlas = t->lane == FRONT ? v->atlas : NULL};
    memcpy(plan.clear, t->kept.clear, sizeof plan.clear);
    if (t->kept.presented) t->capture_presented = true;
    else t->capture = true;
    int drawn = op_frame(&v->base, &t->base, &plan, rec);
    free(rec);
    return drawn == UMBER_FRAME_DRAWN;
}

/* Has T's kept frame drawn and finished, drawing it again where its device was lost; with WAIT, waits
 * for it, else gives false where it has not finished. */
static bool kept_ready(vk *v, target *t, bool wait) {
    for (int attempt = 0; attempt < 2; attempt++) {
        if (broken(v) && !recover(v)) return false;
        if (t->redraw && !redraw(v, t)) return false;
        bool done = t->captured_serial <= v->lanes[t->lane].completed ||
                    (v->slots[t->last].serial == t->captured_serial && (wait ? settle(v, t->last) : finished(v, t->last)));
        if (!broken(v)) return done;
    }
    return false;
}

/* Fills REC's GPU times from slot S's timestamps, once its frame has finished. */
static void times(vk *v, int s, umber_record *rec) {
    slot *r = &v->slots[s];
    uint64_t stamps[QUERIES];
    if (r->query_count > 1 &&
        vkGetQueryPoolResults(v->device, r->queries, 0, r->query_count, sizeof stamps, stamps, sizeof(uint64_t),
                              VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
        rec->gpu_ns = (uint64_t)((double)(stamps[r->query_count - 1] - stamps[0]) * v->period);
        rec->pass_count = r->pass_count;
        for (uint32_t p = 0; p < r->pass_count && p + 1 < r->query_count; p++) {
            snprintf(rec->passes[p].name, sizeof rec->passes[p].name, "%s", r->names[p]);
            rec->passes[p].element = r->elements[p];
            rec->passes[p].gpu_ns = (uint64_t)((double)(stamps[p + 1] - stamps[p]) * v->period);
        }
    }
}

static int op_finish(umber_backend *b, umber_record *rec) {
    vk *v = (vk *)b;
    entered(v);
    /* the slot that still holds the record's frame; a slot drawn into again has finished it */
    int s = -1;
    for (int k = 0; k < SLOTS; k++) {
        if (v->slots[k].serial != 0 && v->slots[k].frame == rec->frame) s = k;
    }
    if (s < 0) return 1;
    uint64_t t0 = now_ns();
    if (!settle(v, s)) return 0;
    rec->cpu_ns[UMBER_SPAN_WAIT] = now_ns() - t0;
    times(v, s, rec);
    return 1;
}

static int op_finished(umber_backend *b, umber_record *rec) {
    vk *v = (vk *)b;
    for (int k = 0; k < SLOTS; k++) {
        if (v->slots[k].serial == 0 || v->slots[k].frame != rec->frame) continue;
        if (!finished(v, k)) return 0;
        times(v, k, rec);
        return 1;
    }
    return -1;
}

static int op_apart(umber_backend *b) { return ((vk *)b)->own_queue; }
static int op_lost(umber_backend *b) { return ((vk *)b)->unrecoverable; }

static int op_ready(umber_target *base) {
    target *t = (target *)base;
    vk *v = t->v;
    const lane *l = &v->lanes[t->lane];
    for (int k = l->first; k < l->first + l->count; k++) {
        if (finished(v, k)) return 1;
    }
    return 0;
}

static int op_done(umber_target *base) {
    target *t = (target *)base;
    if (t->last < 0 || !t->captured) return 0;
    /* not yet known finished: its slot still holds it, as drawing into the slot again settles it */
    return kept_ready(t->v, t, false);
}

static int op_captured(const umber_target *base, int *w, int *h) {
    const target *t = (const target *)base;
    bool kept = t->last >= 0 && t->captured;
    *w = kept ? t->captured_w : 0, *h = kept ? t->captured_h : 0;
    return kept;
}

static int op_read(umber_target *base, uint8_t *rgba, size_t capacity) {
    target *t = (target *)base;
    vk *v = t->v;
    entered(v);
    int w, h;
    if (!op_captured(base, &w, &h)) {
        snprintf(v->error, sizeof v->error, "no frame drawn into the target was captured");
        return 0;
    }
    size_t bytes = (size_t)w * (size_t)h * 4;
    if (capacity < bytes) {
        snprintf(v->error, sizeof v->error, "the captured frame, %dx%d, takes %zu bytes; %zu were given", w, h, bytes, capacity);
        return 0;
    }
    if (!kept_ready(v, t, true)) return 0;
    if (!op_captured(base, &w, &h) || (size_t)w * (size_t)h * 4 != bytes) {
        snprintf(v->error, sizeof v->error, "the captured frame was lost with its device and could not be drawn again");
        return 0;
    }
    memcpy(rgba, t->readback.mapped, bytes);
    return 1;
}

int umber_vulkan_surface_lost(const umber_target *base) { return ((const target *)base)->surface_lost; }

int umber_vulkan_window_alpha(const umber_target *base) { return ((const target *)base)->alpha_offered; }

int umber_vulkan_capture_presented(umber_target *base) {
    target *t = (target *)base;
    if (t->surface == VK_NULL_HANDLE || !t->swap_readable) return 0;
    /* the readback and umber_target_read hold four bytes a pixel */
    switch (t->swap_format) {
    case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_R8G8B8A8_SRGB: case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_B8G8R8A8_SRGB:
        break;
    default:
        snprintf(t->v->error, sizeof t->v->error, "presented capture: swapchain format %d is not four-byte RGBA or BGRA",
                 (int)t->swap_format);
        return 0;
    }
    t->capture_presented = true;
    return (int)t->swap_format;
}

void umber_vulkan_validation(umber_backend *b, uint32_t *errors, uint32_t *warnings) {
    vk *v = (vk *)b;
    *errors = v->errors;
    *warnings = v->warnings;
}

const char *umber_vulkan_describe(umber_backend *b) { return ((vk *)b)->described; }
const char *umber_vulkan_describe_target(umber_target *t) { return ((target *)t)->described; }

/* images -------------------------------------------------------------------------------------- */

/* Forgets the upload waiting for SLOT, if one is: its staging was never submitted, so it goes now. */
static void forget_pending(vk *v, uint32_t slot_number) {
    for (uint32_t i = 0; i < v->pending_count; i++) {
        if (v->pending[i].slot == slot_number) {
            let_staging_go(v, &v->pending[i]);
            v->pending[i] = v->pending[--v->pending_count];
            return;
        }
    }
}

/* Image SLOT goes up again from the pixels kept of it, once a frame draws it. */
static void evict(vk *v, uint32_t slot_number) {
    if (!v->evicted[slot_number]) v->evicted[slot_number] = true, v->evicted_count++;
    v->stale[slot_number] = (uint8_t)((1u << SLOTS) - 1);
    v->taken_back[slot_number] = 0;
}

/* Makes image SLOT on the device from the pixels kept of it, its upload waiting for the next frame
 * of either lane that carries it. Gives false with the reason in v->error. */
static bool made_upload(vk *v, uint32_t slot_number);

static bool upload(vk *v, uint32_t slot_number) {
    uint32_t outer = v->uploading;
    v->uploading = slot_number;
    bool made = made_upload(v, slot_number);
    v->uploading = outer;
    return made;
}

static bool made_upload(vk *v, uint32_t slot_number) {
    image *im = &v->textures[slot_number];
    int w = v->kept[slot_number].w, h = v->kept[slot_number].h;
    if (!make_image(v, im, w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) return false;
    /* staged before it joins the pending list, which reclaim may reorder while staging runs out */
    pending staged = {.slot = slot_number};
    if (!take_staging(v, &staged, (VkDeviceSize)w * h * 4)) {
        free_image(v, im);
        return false;
    }
    if (v->pending_count == v->pending_capacity) {
        uint32_t capacity = v->pending_capacity ? 2 * v->pending_capacity : 64;
        pending *grown = realloc(v->pending, capacity * sizeof *grown);
        if (grown == NULL) {
            let_staging_go(v, &staged);
            free_image(v, im);
            return starve(v, "the image's upload");
        }
        v->pending = grown, v->pending_capacity = capacity;
    }
    v->pending[v->pending_count++] = staged;
    memcpy((uint8_t *)v->pages[staged.page].buf.mapped + staged.offset, v->kept[slot_number].rgba, (size_t)w * h * 4);
    if (v->evicted[slot_number]) v->evicted[slot_number] = false, v->evicted_count--;
    v->stale[slot_number] = (uint8_t)((1u << SLOTS) - 1);
    v->taken_back[slot_number] = 0;
    return true;
}

/* Makes on the device every image PLAN draws that waits to go up again. */
static bool restore(vk *v, const umber_plan *plan) {
    for (uint32_t i = 0; i < plan->instance_count && v->evicted_count > 0; i++) {
        const umber_instance *in = &plan->instances[i];
        uint32_t ref = in->meta[1];
        if (in->meta[0] == UMBER_I_IMAGE && ref >= 1 && ref <= UMBER_IMAGES && v->evicted[ref] && !upload(v, ref)) return false;
    }
    return true;
}

static void forget_kept(vk *v, uint32_t slot_number) {
    free(v->kept[slot_number].rgba);
    v->kept[slot_number].rgba = NULL;
    if (v->evicted[slot_number]) v->evicted[slot_number] = false, v->evicted_count--;
}

static int op_image(umber_backend *b, uint32_t slot_number, int w, int h, const uint8_t *rgba) {
    vk *v = (vk *)b;
    entered(v);
    v->given_at[slot_number] = ++v->images_given;
    image *im = &v->textures[slot_number];
    forget_pending(v, slot_number);
    /* a frame in flight may read the image it replaces */
    retire(v, im);
    v->stale[slot_number] = (1u << SLOTS) - 1;
    v->taken_back[slot_number] = 0;
    /* its pixels are kept, so it can go up again on a device opened again or after reclaim freed it */
    size_t bytes = (size_t)w * (size_t)h * 4;
    uint8_t *kept = v->kept[slot_number].w * v->kept[slot_number].h == w * h ? v->kept[slot_number].rgba : NULL;
    if (kept == NULL) {
        forget_kept(v, slot_number);
        kept = malloc(bytes);
        if (kept == NULL) return starve(v, "the image's pixels");
    }
    memcpy(kept, rgba, bytes);
    v->kept[slot_number].rgba = kept, v->kept[slot_number].w = w, v->kept[slot_number].h = h;
    if (!broken(v) && upload(v, slot_number)) return 1;
    if (broken(v)) {
        /* it goes up once a frame draws it on the device opened again */
        evict(v, slot_number);
        return 1;
    }
    forget_kept(v, slot_number);
    return 0;
}

static void op_drop_image(umber_backend *b, uint32_t slot_number) {
    vk *v = (vk *)b;
    v->given_at[slot_number] = ++v->images_given;
    forget_pending(v, slot_number);
    forget_kept(v, slot_number);
    retire(v, &v->textures[slot_number]);
    v->stale[slot_number] = (1u << SLOTS) - 1;
    v->taken_back[slot_number] = 0;
}

/* Frees what the backend can make again, once the device is idle, so a call that ran out of memory
 * can be tried once more: each image whose pixels are kept that the frame being made neither draws
 * nor carries up (it goes up again with the next frame that draws it), the staging pages no upload
 * holds, what was let go, and the lens textures of every slot but the frame's. What is being made as
 * the call runs out stays: the image or buffer, the image whose upload it is with its staging, and
 * the slot whose lens textures are being fitted. Gives whether it freed any device memory. */
static bool reclaim(vk *v) {
    if (v->reclaiming || v->device == VK_NULL_HANDLE) return false;
    v->reclaiming = true;
    uint64_t held = v->memory;
    VkResult idle = vkDeviceWaitIdle(v->device);
    if (idle == VK_ERROR_DEVICE_LOST) check(v, idle, "vkDeviceWaitIdle");
    if (!v->lost) {
        static bool kept_by_frame[UMBER_IMAGES + 1];
        memset(kept_by_frame, 0, sizeof kept_by_frame);
        if (v->plan != NULL) {
            for (uint32_t i = 0; i < v->plan->instance_count; i++) {
                const umber_instance *in = &v->plan->instances[i];
                if (in->meta[0] == UMBER_I_IMAGE && in->meta[1] <= UMBER_IMAGES) kept_by_frame[in->meta[1]] = true;
            }
        }
        if (v->drawing >= 0) {
            const slot *r = &v->slots[v->drawing];
            for (uint32_t i = 0; i < r->done_count; i++) kept_by_frame[r->done[i].slot] = true;
        }
        for (int s = 0; s < SLOTS; s++) {
            if (s != v->drawing) settle(v, s);
        }
        reclaim_presentation(v, true);
        for (uint32_t i = 1; i <= UMBER_IMAGES; i++) {
            if (v->kept[i].rgba == NULL || v->textures[i].image == VK_NULL_HANDLE || kept_by_frame[i] || i == v->uploading) continue;
            forget_pending(v, i);
            free_image(v, &v->textures[i]);
            evict(v, i);
        }
        for (uint32_t i = 0; i < v->page_count; i++) {
            if (v->pages[i].holders == 0 && &v->pages[i].buf != v->making_buffer) free_buffer(v, &v->pages[i].buf);
        }
        for (int s = 0; s < SLOTS; s++) {
            for (int l = 0; l < UMBER_MAX_LENSES && s != v->drawing && s != v->fitting; l++)
                free_image(v, &v->slots[s].low[l]), free_image(v, &v->slots[s].other[l]);
        }
    }
    v->reclaiming = false;
    return v->memory < held;
}

const char *umber_vulkan_retried(umber_backend *b) {
    vk *v = (vk *)b;
    return v->retried[0] != '\0' ? v->retried : NULL;
}

/* Each lens PLAN takes a backdrop for, its textures made in every front slot whose frame has finished. */
static int op_prepare(umber_backend *b, const umber_plan *plan) {
    vk *v = (vk *)b;
    entered(v);
    if (broken(v) && !recover(v)) return 0;
    for (int s = 0; s < v->frames; s++) {
        if (!finished(v, s)) continue;
        for (const umber_op *o = plan->ops; o < plan->ops + plan->op_count; o++) {
            if (o->kind == UMBER_OP_TAKE &&
                !fit_lens(v, s, o->take.lens, o->take.region[2] / o->take.factor, o->take.region[3] / o->take.factor))
                return 0;
        }
    }
    return 1;
}

static uint64_t op_memory(umber_backend *b) { return ((vk *)b)->memory; }
static const char *op_error(umber_backend *b) { return ((vk *)b)->error; }

/* Lets go everything made on the device, and the device, once it is idle; open_device starts again
 * from nothing. Each image whose pixels are kept waits, evicted, for a frame that draws it. The
 * targets' own go first (release_target). */
static void close_device(vk *v) {
    pipelines_ready(v);
    if (v->device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(v->device);
        for (int s = 0; s < SLOTS; s++) {
            slot *r = &v->slots[s];
            free(r->done);
            for (int l = 0; l < UMBER_MAX_LENSES; l++) free_image(v, &r->low[l]), free_image(v, &r->other[l]);
            free_buffer(v, &r->instances);
            free_buffer(v, &r->staging);
            if (r->queries) vkDestroyQueryPool(v->device, r->queries, NULL);
            if (r->fence) vkDestroyFence(v->device, r->fence, NULL);
            if (r->acquired) vkDestroySemaphore(v->device, r->acquired, NULL);
            if (r->pool) vkDestroyCommandPool(v->device, r->pool, NULL);
        }
        for (uint32_t i = 0; i < v->page_count; i++) free_buffer(v, &v->pages[i].buf);
        for (uint32_t i = 0; i < v->retired_count; i++) free_image(v, &v->retired[i].im), free_buffer(v, &v->retired[i].buf);
        v->lost = true; /* every presentation let go goes now, the device being idle */
        reclaim_presentation(v, true);
        for (int i = 0; i <= UMBER_IMAGES; i++) free_image(v, &v->textures[i]);
        for (int l = 0; l < 2; l++) {
            if (v->lanes[l].timeline) vkDestroySemaphore(v->device, v->lanes[l].timeline, NULL);
        }
        vkDestroyPipeline(v->device, v->shapes, NULL);
        vkDestroyPipeline(v->device, v->punch, NULL);
        vkDestroyPipeline(v->device, v->down, NULL);
        vkDestroyPipeline(v->device, v->blur, NULL);
        vkDestroyPipelineCache(v->device, v->cache, NULL);
        vkDestroyPipelineLayout(v->device, v->shapes_layout, NULL);
        vkDestroyPipelineLayout(v->device, v->lens_pipeline_layout, NULL);
        vkDestroyDescriptorPool(v->device, v->pool, NULL);
        vkDestroyDescriptorSetLayout(v->device, v->set_layout, NULL);
        vkDestroyDescriptorSetLayout(v->device, v->lens_layout, NULL);
        vkDestroySampler(v->device, v->sampler, NULL);
        vkDestroyDevice(v->device, NULL);
    }
    free(v->pages);
    free(v->pending);
    free(v->retired);
    free(v->presented);
    v->pages = NULL, v->page_count = 0;
    v->pending = NULL, v->pending_count = v->pending_capacity = 0;
    v->retired = NULL, v->retired_count = v->retired_capacity = 0;
    v->presented = NULL, v->presented_count = v->presented_capacity = 0;
    memset(v->slots, 0, sizeof v->slots);
    memset(v->textures, 0, sizeof v->textures);
    memset(v->taken_back, 0, sizeof v->taken_back);
    v->taken_back_latest = 0;
    for (int l = 0; l < 2; l++) {
        lane *ln = &v->lanes[l];
        *ln = (lane){.first = ln->first, .count = ln->count};
    }
    v->physical = VK_NULL_HANDLE, v->device = VK_NULL_HANDLE;
    v->sampler = VK_NULL_HANDLE, v->set_layout = v->lens_layout = VK_NULL_HANDLE, v->pool = VK_NULL_HANDLE;
    v->shapes_layout = v->lens_pipeline_layout = VK_NULL_HANDLE;
    v->shapes = v->punch = v->down = v->blur = VK_NULL_HANDLE, v->cache = VK_NULL_HANDLE;
    v->making_started = v->making_joined = v->pipelines_made = v->maker_lost = false;
    v->maker_error[0] = '\0';
    v->push_descriptor = NULL;
    v->own_queue = v->presents = v->present_fences = false;
    v->memory = 0, v->last = -1, v->lost = false;
    for (uint32_t i = 1; i <= UMBER_IMAGES; i++) {
        v->stale[i] = (uint8_t)((1u << SLOTS) - 1);
        if (v->kept[i].rgba != NULL && !v->evicted[i]) v->evicted[i] = true, v->evicted_count++;
    }
}

static void op_destroy(umber_backend *b) {
    vk *v = (vk *)b;
    close_device(v);
    for (uint32_t i = 1; i <= UMBER_IMAGES; i++) free(v->kept[i].rgba);
    if (v->instance != VK_NULL_HANDLE && vkDestroyInstance != NULL) {
        if (v->messenger) {
            PFN_vkDestroyDebugUtilsMessengerEXT drop =
                (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(v->instance, "vkDestroyDebugUtilsMessengerEXT");
            if (drop) drop(v->instance, v->messenger, NULL);
        }
        vkDestroyInstance(v->instance, NULL);
    }
    free(v->cache_dir);
    free(v->cache_path);
    free(v->cache_data);
    free(v);
}

static const umber_backend_ops OPS = {op_image,  op_drop_image, op_offscreen, op_resize, op_size,  op_capture,
                                      op_captured, op_read,     op_done,   op_close_target, op_frame, op_apart, op_lost, op_ready,
                                      op_finish, op_finished, op_prepare, op_memory, op_error,  op_destroy};
