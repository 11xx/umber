/* umber's WebGPU backend, for umber compiled to WebAssembly (wasm32-wasi) and run in a page. WebGPU
 * is reached from JavaScript alone, so the backend's GPU work is done by web/umber-webgpu.mjs,
 * whose functions the module imports as `umber_webgpu`; the page makes the GPUDevice before it
 * opens the backend.
 *
 * A page cannot block, so nothing here waits for the GPU: umber_target_done says whether a captured
 * frame's readback has ended, umber_target_read gives its pixels once they have come and fails before,
 * and umber_finish fills the GPU times that have come back; the page awaits UmberWebGPU's settle()
 * before it reads either. A failure WebGPU says only later (a call's validation, memory running out,
 * a map refused, the device lost) is held from then on: settle() rejects with its reason, and every
 * frame, read and finish fails with it until the backend closes. Closing the backend destroys all it
 * made on the device. Lenses draw as glass where the page gave umber-webgpu.mjs the lens shader and
 * the device makes its passes; elsewhere the backend takes no lens backdrops, every lens draws its
 * fallbacks, and umber_webgpu_declined says why. */
#ifndef UMBER_WEBGPU_H
#define UMBER_WEBGPU_H

#include "umber.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Opens the backend on the device the page gave umber-webgpu.mjs. Gives NULL, with the reason in
 * WHY, where it has none or its pipelines cannot be made. */
umber_backend *umber_webgpu_open(char *why, size_t why_size);

/* The adapter, as the browser names it, whether frames are timed on the GPU (`timestamps=on`, or
 * `timestamps=none` where the adapter withholds timestamp-query), and how lenses draw
 * (`lenses=glass`, or `lenses=fallback` where the backend takes no lens backdrops). */
const char *umber_webgpu_describe(umber_backend *b);

/* Why the backend takes no lens backdrops, so that every lens draws its fallbacks, each counted in
 * the record's lens_fallbacks; NULL where lenses draw as glass. */
const char *umber_webgpu_declined(umber_backend *b);

/* Why the backend's last call that failed failed, a target made or resized among them, as
 * umber_target_resize's 0 leaves it; "" where none has. */
const char *umber_webgpu_error(umber_backend *b);

/* A target W by H that shows its frames on a canvas: CANVAS is the number UmberWebGPU's canvas()
 * gave the page for it, which configured the canvas's context on the backend's device. Each frame
 * drawn into it is drawn into a texture of its own, as an offscreen target's is, and then copied
 * onto the canvas's current texture, as much of it as both hold, in the same submission; the
 * browser shows it once the page's task ends. umber_target_resize makes it another size, as the
 * page sizes the canvas, and a frame captured from it is the frame it presented. Gives NULL, with
 * the reason in WHY, where the canvas was not given or the target cannot be made. */
umber_target *umber_webgpu_canvas_target(umber_backend *b, uint32_t canvas, int w, int h, char *why, size_t why_size);

#ifdef __cplusplus
}
#endif

#endif
