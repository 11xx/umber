/* Exercises Vulkan Wayland presentation against a private shared-memory compositor. */
#define _GNU_SOURCE
#define VK_USE_PLATFORM_WAYLAND_KHR
#include "interpose.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <threads.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-server.h>

enum { WIDTH = 80, HEIGHT = 42, CHURN = 64, REOPENS = 8 };

static bool zero_extent;
static bool present_out_of_date;
static bool lose_device_on_fence_status;

VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice device,
                                                                         VkSurfaceKHR surface,
                                                                         VkSurfaceCapabilitiesKHR *caps) {
    VkResult result = REAL(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)(device, surface, caps);
    if (result == VK_SUCCESS && zero_extent) {
        caps->currentExtent = (VkExtent2D){0, 0};
        caps->minImageExtent = (VkExtent2D){0, 0};
    }
    return result;
}

VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentKHR(VkQueue queue, const VkPresentInfoKHR *info) {
    assert((info->pNext == NULL) == (test_profile == NOTE_10));
    if (!present_out_of_date) {
        return REAL(vkQueuePresentKHR)(queue, info);
    }
    present_out_of_date = false;
    const VkSwapchainPresentFenceInfoKHR *fenced = info->pNext;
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
    if (!lose_device_on_fence_status) {
        return REAL(vkGetFenceStatus)(device, fence);
    }
    lose_device_on_fence_status = false;
    assert(REAL(vkWaitForFences)(device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS);
    return VK_ERROR_DEVICE_LOST;
}

static VkImage blit_destination;
static bool read_from_swapchain;

VKAPI_ATTR void VKAPI_CALL vkCmdBlitImage(VkCommandBuffer cmd, VkImage src, VkImageLayout src_layout,
                                         VkImage dst, VkImageLayout dst_layout, uint32_t count,
                                         const VkImageBlit *regions, VkFilter filter) {
    blit_destination = dst;
    REAL(vkCmdBlitImage)(cmd, src, src_layout, dst, dst_layout, count, regions, filter);
}

VKAPI_ATTR void VKAPI_CALL vkCmdCopyImageToBuffer(VkCommandBuffer cmd, VkImage src, VkImageLayout layout,
                                                 VkBuffer dst, uint32_t count, const VkBufferImageCopy *regions) {
    read_from_swapchain = src == blit_destination;
    REAL(vkCmdCopyImageToBuffer)(cmd, src, layout, dst, count, regions);
}

typedef struct {
    struct wl_display *server;
    struct wl_listener disconnect;
    thrd_t thread;
    struct wl_display *display;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    unsigned resized_surfaces;
} wayland;

typedef struct {
    wayland *wl;
    struct wl_resource *buffer;
    struct wl_listener buffer_destroyed;
    struct wl_list callbacks;
    int32_t committed[2][2];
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
        assert(shm != NULL && pending->commits < 2);
        pending->committed[pending->commits][0] = wl_shm_buffer_get_width(shm);
        pending->committed[pending->commits][1] = wl_shm_buffer_get_height(shm);
        pending->commits++;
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
    if (pending->commits == 2) {
        assert(pending->committed[1][0] == WIDTH + 3 && pending->committed[1][1] == HEIGHT + 2);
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
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) == 0);
    wl->server = wl_display_create();
    assert(wl->server != NULL && wl_display_init_shm(wl->server) == 0);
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

static VkSurfaceKHR make_surface(void *data, VkInstance instance) {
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

static void check_submitted_capture(wayland *wl, umber_backend *b, umber *g) {
    window win = {wl->display, wl_compositor_create_surface(wl->compositor)};
    umber_target *t = open_target(b, &win);
    const uint8_t image[] = {0, 255, 0, 255};
    assert(umber_image(g, 1, 1, 1, image));
    const umber_command commands[] = {
        {.kind = UMBER_TEXT, .x = 4, .y = 4, .w = 20, .h = 20, .p = {13, 400},
         .text = "Z", .length = 1, .colour = RGBA(255, 255, 255, 255)},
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

static void zero_validation(umber_backend *b) {
    uint32_t errors, warnings;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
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
        check_submitted_capture(wl, b, g);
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
        fprintf(stderr, "usage: %s FONT.ttf CACHE_DIR seed|reopen|latency [ICD_LIBRARY]\n", argv[0]);
        return 2;
    }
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
