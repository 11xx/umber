/* umber's Vulkan backend: Vulkan 1.3, dynamic rendering and synchronization2, a ring of frames in
 * flight. Each target is an image of its own the frame draws into; a window's target hands it on
 * to a swapchain it owns, made again when the window's size or the surface changes. A transparent
 * window's swapchain composites premultiplied where the surface offers it. */
#ifndef UMBER_VULKAN_H
#define UMBER_VULKAN_H

#include "umber.h"

#include <stdbool.h>
#include <vulkan/vulkan.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct umber_vulkan_options {
    int frames_in_flight;           /* 1 to 3 */
    bool validation;                /* the Khronos validation layer, synchronization checks on */
    /* The instance extensions the surfaces it will present to need; none to draw offscreen alone. */
    const char *const *instance_extensions;
    uint32_t instance_extension_count;
    /* The directory the pipeline cache is kept in from one run to the next, which exists, or NULL for
     * none. Its file there is named for the device and its cache's UUID, so another device or driver
     * keeps a file of its own. That file is read only where it begins with umber's header, was made by
     * this device and driver, and is whole; otherwise it is left unread, untouched, and said once on
     * standard error. It is written once, where none lies there, as a file with no name in that
     * directory, named only while the name is free: umber removes, moves and truncates no path, and
     * where the directory cannot hold a file with no name (O_TMPFILE) keeps no cache. Files of drivers
     * no longer installed stay for a person to remove. */
    const char *pipeline_cache_dir;
    /* Draw on a device that runs on the CPU (VK_PHYSICAL_DEVICE_TYPE_CPU), as llvmpipe does, whose
     * frames depend on no GPU; the open fails where none is offered. Otherwise a discrete GPU, else an
     * integrated, a virtual, then a CPU one, one offering Vulkan 1.3 first. */
    bool cpu;
    /* Where the device chosen does not open, or cannot present to a window target asked for, open a device that
     * runs on the CPU in its place, saying so once on standard error (umber_vulkan_retried); where none is
     * offered, the open or the window target fails with both reasons. */
    bool cpu_retry;
    /* The Vulkan loader's vkGetInstanceProcAddr, where the caller has loaded one, such as the loader
     * its windows' surfaces are made through; otherwise umber loads libvulkan.so.1 itself. The loader
     * is found at the first open and serves the process: a later open naming another fails. Where
     * there is none, the open fails, saying so, and nothing of Vulkan is linked into the process. */
    PFN_vkGetInstanceProcAddr get_instance_proc_addr;
} umber_vulkan_options;

/* Loads the Vulkan loader, libvulkan.so.1, as umber_vulkan_open does where it is given none, and
 * makes it global, so a library that loads it by that name afterwards, as SDL does for its windows,
 * shares it. Gives false with the reason in WHY where there is none. */
bool umber_vulkan_load(char *why, size_t why_size);

/* Opens the backend. Its pipelines are made through the cache on a thread of their own while the
 * caller readies its first frame; drawing a frame, umber_prepare's included, waits for them, and a
 * failure to make them is that frame's. */
umber_backend *umber_vulkan_open(const umber_vulkan_options *options, char *why, size_t why_size);

/* The instance a window's surface is made with. */
VkInstance umber_vulkan_instance(umber_backend *b);

typedef struct umber_window_options {
    int width, height;              /* the window's pixels, where the surface does not say them */
    bool transparent;               /* premultiplied composite alpha where the surface offers it
                                     * (umber_vulkan_window_alpha) */
    bool vsync;                     /* FIFO; otherwise mailbox, immediate or FIFO, the first offered */
    VkFormat format;                /* the swapchain's, where the surface offers it in sRGB's colour space;
                                     * otherwise R8G8B8A8, the target's own, then B8G8R8A8 */
    /* A new surface for the same window, made with INSTANCE, where the one the target presents to is lost;
     * VK_NULL_HANDLE where none can be made. With none given, a lost surface fails the target's frames. */
    VkSurfaceKHR (*make_surface)(void *context, VkInstance instance);
    void *surface_context;
} umber_window_options;

/* A target presenting to SURFACE, made with umber_vulkan_instance's instance, which the target
 * takes and destroys when it closes. Each frame drawn into it is presented. Where the surface goes
 * out of date or suboptimal, its swapchain is made again before the next frame, at the size the
 * surface gives or, where it gives none, the target's. Gives NULL, with the reason in WHY, where
 * the device cannot present to SURFACE or lacks swapchain maintenance, whose present fences are
 * the only proof that a present has finished, and, with cpu_retry, no device on the CPU can in its
 * place. A surface lost later is made anew through OPTIONS' make_surface, where it is given. */
umber_target *umber_window_target(umber_backend *b, VkSurfaceKHR surface, const umber_window_options *options,
                                  char *why, size_t why_size);

/* Whether window target T's surface offers premultiplied composite alpha, as its swapchain was made
 * last. A transparent window's swapchain composites with it, so what the target holds shows over
 * what lies behind the window as its alpha says; where the surface offers none, the swapchain is
 * opaque, whatever the window asked. Post-multiplied alpha is never used: it composites straight
 * colour, and the target holds premultiplied. */
int umber_vulkan_window_alpha(const umber_target *t);

/* Whether window target T's surface was lost (VK_ERROR_SURFACE_LOST_KHR) while its swapchain was
 * made, an image acquired or one presented, and no new one was made in its place: T has no
 * make_surface, or the surface it made was lost too or cannot be presented to. Every frame drawn
 * into T fails from then on, saying so apart from the backend's other failures: T is closed, and a
 * window target made on a new surface, the backend and what it holds being unharmed. */
int umber_vulkan_surface_lost(const umber_target *t);

/* Has the next frame drawn into window target T keep, in place of its target, the swapchain image
 * it presents, as the blit left it and in the swapchain's own byte order. Gives the swapchain's
 * VkFormat, or 0, asking nothing, where its images cannot be copied from or its format is not
 * four-byte RGBA or BGRA (8 bits a channel, UNORM or sRGB): umber_target_read gives four bytes a pixel. */
int umber_vulkan_capture_presented(umber_target *t);

/* Why the backend draws on a device that runs on the CPU in place of the GPU it chose
 * (umber_vulkan_options.cpu_retry), or NULL where it does not. */
const char *umber_vulkan_retried(umber_backend *b);

/* Messages the validation layer gave: errors, and warnings. */
void umber_vulkan_validation(umber_backend *b, uint32_t *errors, uint32_t *warnings);

/* What it draws with, the device and driver, as text, with what lay at the pipeline cache's file at
 * open (pipeline_cache=none where no directory was given, absent, loaded, stale where another driver
 * of the same cache UUID made it, corrupt, or foreign where the file is not umber's); and for a
 * window target, the present mode,
 * composite alpha, format and size its swapchain was made with last, and how often it was made. */
const char *umber_vulkan_describe(umber_backend *b);
const char *umber_vulkan_describe_target(umber_target *t);

#ifdef __cplusplus
}
#endif

#endif
