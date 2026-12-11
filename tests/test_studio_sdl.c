/* Deterministic SDL3 tests for extensions/studio/studio_sdl.h (motion coalescing and live popout visibility). */
#include "studio_sdl.h"

#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void push_motion(SDL_WindowID wid, float x, float y) {
    SDL_Event ev;
    SDL_zero(ev);
    ev.type = SDL_EVENT_MOUSE_MOTION;
    ev.motion.windowID = wid;
    ev.motion.x = x;
    ev.motion.y = y;
    assert(SDL_PushEvent(&ev));
}

static void push_button_up(SDL_WindowID wid, float x, float y) {
    SDL_Event ev;
    SDL_zero(ev);
    ev.type = SDL_EVENT_MOUSE_BUTTON_UP;
    ev.button.windowID = wid;
    ev.button.button = SDL_BUTTON_LEFT;
    ev.button.x = x;
    ev.button.y = y;
    assert(SDL_PushEvent(&ev));
}

static void drain_events(void) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
    }
}

static void test_coalesce_preserves_motion_before_button_up(void) {
    drain_events();
    const SDL_WindowID wid = 42u;
    push_motion(wid, 10.0f, 20.0f);
    push_motion(wid, 30.0f, 40.0f);
    push_motion(wid, 55.0f, 75.0f);
    push_button_up(wid, 55.0f, 75.0f);

    SDL_Event ev;
    assert(SDL_PollEvent(&ev));
    assert(ev.type == SDL_EVENT_MOUSE_MOTION && ev.motion.x == 10.0f && ev.motion.y == 20.0f);

    int merged = umber_studio_sdl_coalesce_motion(&ev, 32);
    assert(merged == 2);
    assert(ev.type == SDL_EVENT_MOUSE_MOTION);
    assert(ev.motion.windowID == wid);
    assert(ev.motion.x == 55.0f && ev.motion.y == 75.0f);

    SDL_Event next;
    assert(SDL_PollEvent(&next));
    assert(next.type == SDL_EVENT_MOUSE_BUTTON_UP);
    assert(next.button.windowID == wid);
    assert(next.button.x == 55.0f && next.button.y == 75.0f);
    assert(!SDL_PollEvent(&next));

    /* Single motion directly followed by BUTTON_UP must not consume BUTTON_UP. */
    push_motion(wid, 88.0f, 99.0f);
    push_button_up(wid, 88.0f, 99.0f);
    assert(SDL_PollEvent(&ev) && ev.type == SDL_EVENT_MOUSE_MOTION);
    assert(umber_studio_sdl_coalesce_motion(&ev, 32) == 0);
    assert(ev.type == SDL_EVENT_MOUSE_MOTION && ev.motion.x == 88.0f && ev.motion.y == 99.0f);
    assert(SDL_PollEvent(&next) && next.type == SDL_EVENT_MOUSE_BUTTON_UP);
    assert(next.button.x == 88.0f && next.button.y == 99.0f);
    assert(!SDL_PollEvent(&next));

    /* Respect max_drain and stop at a different windowID. */
    push_motion(wid, 1.0f, 1.0f);
    push_motion(wid, 2.0f, 2.0f);
    push_motion(wid, 3.0f, 3.0f);
    push_motion(wid, 4.0f, 4.0f);
    push_motion(wid + 1u, 9.0f, 9.0f);
    assert(SDL_PollEvent(&ev) && ev.motion.x == 1.0f);
    assert(umber_studio_sdl_coalesce_motion(&ev, 2) == 2);
    assert(ev.type == SDL_EVENT_MOUSE_MOTION && ev.motion.x == 3.0f);
    assert(SDL_PollEvent(&ev) && ev.motion.windowID == wid && ev.motion.x == 4.0f);
    assert(umber_studio_sdl_coalesce_motion(&ev, 32) == 0);
    assert(SDL_PollEvent(&next) && next.type == SDL_EVENT_MOUSE_MOTION && next.motion.windowID == wid + 1u);
    assert(!SDL_PollEvent(&next));

    /* Non-motion events and NULL are no-ops. */
    assert(umber_studio_sdl_coalesce_motion(NULL, 32) == 0);
    SDL_Event non_motion;
    SDL_zero(non_motion);
    non_motion.type = SDL_EVENT_MOUSE_BUTTON_UP;
    assert(umber_studio_sdl_coalesce_motion(&non_motion, 32) == 0);
    puts("studio_sdl coalesce_motion OK");
}

static void test_popout_hidden_samples_live_flags(void) {
    assert(umber_studio_sdl_popout_hidden(NULL) == 1);
    umber_studio_sdl_popout empty = {0};
    assert(umber_studio_sdl_popout_hidden(&empty) == 1);

    SDL_Window *win = SDL_CreateWindow("Studio Popout Test", 400, 500, SDL_WINDOW_HIDDEN);
    assert(win != NULL);
    umber_studio_sdl_popout pop = {
        .window = win,
        .window_id = SDL_GetWindowID(win),
        .width = 400,
        .height = 500,
        .hidden = 0,
    };

    /* Hidden window must report hidden=1 even when pop.hidden latch is 0. */
    assert((SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN) != 0);
    assert(umber_studio_sdl_popout_hidden(&pop) == 1);

    /* Showing window clears SDL_WINDOW_HIDDEN; stale pop.hidden=1 latch must NOT keep it hidden. */
    assert(SDL_ShowWindow(win));
    SDL_PumpEvents();
    assert((SDL_GetWindowFlags(win) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) == 0);
    pop.hidden = 1;
    assert(umber_studio_sdl_popout_hidden(&pop) == 0);

    /* Hiding again reports hidden=1; showing again with pop.hidden=1 reports hidden=0. */
    assert(SDL_HideWindow(win));
    SDL_PumpEvents();
    assert((SDL_GetWindowFlags(win) & SDL_WINDOW_HIDDEN) != 0);
    assert(umber_studio_sdl_popout_hidden(&pop) == 1);

    assert(SDL_ShowWindow(win));
    SDL_PumpEvents();
    pop.hidden = 1;
    assert(umber_studio_sdl_popout_hidden(&pop) == 0);

    SDL_DestroyWindow(win);
    puts("studio_sdl popout_hidden live flags OK");
}

static void test_f9_pin_mode_mapping_and_popout_passthrough(void) {
    assert(umber_studio_sdl_map_key(SDLK_F9, SDL_KMOD_NONE) == UMBER_STUDIO_KEY_PINS);
    assert(umber_studio_sdl_map_key(SDLK_F9, SDL_KMOD_SHIFT) == UMBER_STUDIO_KEY_PINS);
    assert(umber_studio_sdl_map_key(SDLK_F9, SDL_KMOD_CTRL) == UMBER_STUDIO_KEY_NONE);
    assert(umber_studio_sdl_map_key(SDLK_F9, SDL_KMOD_ALT) == UMBER_STUDIO_KEY_NONE);

    SDL_Window *win = SDL_CreateWindow("Studio F9 Passthrough", 320, 420, SDL_WINDOW_HIDDEN);
    assert(win != NULL);
    umber_studio_config cfg = {0};
    umber_studio_ctx *st = umber_studio_open(&cfg);
    assert(st != NULL);
    umber_studio_sdl_popout pop = {
        .window = win,
        .window_id = SDL_GetWindowID(win),
        .width = 320,
        .height = 420,
    };
    SDL_Event f9;
    SDL_zero(f9);
    f9.type = SDL_EVENT_KEY_DOWN;
    f9.key.windowID = pop.window_id;
    f9.key.key = SDLK_F9;
    f9.key.mod = SDL_KMOD_NONE;
    assert(umber_studio_sdl_popout_filter_event(&pop, st, &f9) == 0);

    umber_studio_close(st);
    SDL_DestroyWindow(win);
    puts("studio_sdl f9 pin mode OK");
}

int main(void) {
    assert(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE));
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init(offscreen) failed: %s\n", SDL_GetError());
        return 1;
    }
    test_coalesce_preserves_motion_before_button_up();
    test_popout_hidden_samples_live_flags();
    test_f9_pin_mode_mapping_and_popout_passthrough();
    SDL_Quit();
    return 0;
}
