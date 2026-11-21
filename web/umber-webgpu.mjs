// The GPU side of umber's WebGPU backend (src/webgpu.c): the functions a module built with umber's
// web build imports as `umber_webgpu`. The module plans each frame (its draws split into texture
// pages, each draw's and each lens pass's uniform block made); this side holds the device's objects
// the backend owns, the textures, targets and lenses' textures, and records, submits and reads back.
//
//   const gpu = await UmberWebGPU.create(device, shapesWgsl, { adapterInfo, timestamps, lens: lensWgsl });
//   const instance = await WebAssembly.instantiate(module, { umber_webgpu: gpu.imports(), ... });
//   gpu.bind(instance);           // then umber_webgpu_open and umber's calls
//   await gpu.settle();           // before umber_target_read and umber_finish
//   const canvas = gpu.canvas(element);   // for umber_webgpu_canvas_target
//
// A backend opened (umber_webgpu_open) owns its atlas, its buffers, its textures and targets, their
// readbacks, its timing queries and the buffers its frames' timestamps are read back through, and
// listens for the device's errors; closing it (umber_backend_close) destroys every one of them and
// stops listening, and leaves the device, which is the caller's, as it was. A map that ends after
// its backend closed changes nothing. A module's side serves one open backend at a time, and may
// open again once it has closed.
//
// Nothing here waits for the GPU. What can be known as a call is made is checked then: a texture or
// target past the device's texture size, a buffer past its sizes. What WebGPU says only later (a
// call's validation, memory running out, a map refused, the device lost) is caught by error scopes
// around each call, the device's uncaptured errors and the maps' rejections, and its reason is held:
// from then on settle() rejects with it, and the module's frames, reads and finishes fail with it,
// until the backend closes. A captured frame's pixels and a frame's timestamps are mapped back as the
// browser delivers them, and settle() resolves once every one asked for has come. `errors` keeps
// every reason, in order. `onFailure`, where set, is called with the held reason as it is first held,
// the device's loss among them, whether or not the module draws meanwhile.
//
// Lenses draw as glass where create() was given the lens shader (shaders/wgsl/lens.wgsl) and the
// device makes its passes: a lens's backdrop is taken where the frame's steps say, its render pass
// ended, the target's pixels averaged down and blurred across and along into the lens's two RGBA16F
// textures, and a render pass begun again over what the target holds. A lens's textures are kept
// from frame to frame, made again only at another size, since the one queue runs each frame's
// passes after the last's. Where no lens shader was given or its passes cannot be made, `declined`
// says why, and the module takes no lens backdrops.
//
// A canvas the page gives canvas() has its context configured on the device, RGBA8 and copied into,
// and is shown by a target umber_webgpu_canvas_target makes: each frame drawn into that target is
// copied onto the canvas's current texture, as much of it as both hold, in the frame's own submission.

const ATLAS_SIDE = 2048, PAGE = 16, NO_SLOT = 0xffffffff, UNIFORM_STRIDE = 256, INSTANCE_BYTES = 160, DRAW_BYTES = 76;
const LENS_BASE = 2049, MAX_LENSES = 32, TAKE_STEP = 0x80000000, TAKE_BYTES = 20, PASS_BYTES = 32, LENS_FORMAT = "rgba16float";
// a timestamp at each end of each timed pass: the drawing's stretches and each backdrop's passes together
const QUERIES = 2 * (2 * MAX_LENSES + 1);

/** An adapter and device for umber: timestamp-query asked for where the adapter offers it. */
export async function umberDevice(gpu = navigator.gpu, options = {}) {
  const adapter = await gpu.requestAdapter(options);
  if (adapter === null) throw new Error("the browser offers no WebGPU adapter");
  const timestamps = adapter.features.has("timestamp-query");
  const device = await adapter.requestDevice({ requiredFeatures: timestamps ? ["timestamp-query"] : [] });
  return { adapter, device, timestamps, adapterInfo: adapter.info };
}

export class UmberWebGPU {
  /** The pipelines made from SHAPES (shaders/wgsl/shapes.wgsl) on DEVICE, and the lens passes'
   *  from LENS (shaders/wgsl/lens.wgsl) where it is given, waited for. */
  static async create(device, shapes, { adapterInfo = null, timestamps = false, lens = null } = {}) {
    const gpu = new UmberWebGPU(device, adapterInfo, timestamps);
    await gpu.makePipelines(shapes);
    await gpu.makeLensPipelines(lens);
    return gpu;
  }

  constructor(device, adapterInfo, timestamps) {
    this.device = device;
    this.adapterInfo = adapterInfo;
    this.timestamps = timestamps;
    this.errors = [];
    this.memory = null;
    this.opened = null;          // the open backend's token, or null
    this.declined = null;        // why lenses draw their fallbacks, or null where they draw as glass
    this.onError = (e) => this.fail(`the device: ${e.error.message}`);
    this.canvases = [null];      // number -> the canvas's GPUCanvasContext, configured on the device
    this.onFailure = null;       // called with held()'s reason as an open backend first holds one
    this.forget();
  }

  // what an open backend holds, none of it yet
  forget() {
    this.lastError = "";
    this.failure = null;         // the first asynchronous failure's reason, held until close
    this.lostReason = null;
    this.textures = new Map();   // slot -> { texture, view, bytes }
    this.targets = new Map();    // id -> { texture, view, w, h, readback }
    this.lenses = [];            // lens -> { low, other, lowView, otherView, w, h }: its blur, and the pass between
    this.pages = new Map();      // the page's slots, joined -> bind group
    this.times = new Map();      // frame -> [begin, end] in ns
    this.stamps = new Set();     // the buffers frames' timestamps are being read back through
    this.pending = new Set();
    this.bufferBytes = 0;
    this.instances = null;
    this.uniforms = null;
    this.frameGroup = null;
    this.blank = null;
    this.blankView = null;
    this.querySet = null;
    this.resolved = null;
  }

  async makePipelines(shapes) {
    const d = this.device;
    const module = d.createShaderModule({ code: shapes });
    const info = await module.getCompilationInfo();
    const wrong = info.messages.filter((m) => m.type === "error");
    if (wrong.length > 0) throw new Error(`shapes.wgsl: ${wrong.map((m) => `${m.lineNum}:${m.linePos} ${m.message}`).join("; ")}`);
    const both = GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT;
    this.frameLayout = d.createBindGroupLayout({ entries: [
      { binding: 0, visibility: both, buffer: { type: "read-only-storage" } },
      { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      { binding: 2, visibility: both, buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: 80 } },
    ] });
    this.pageLayout = d.createBindGroupLayout({
      entries: Array.from({ length: PAGE }, (_, k) => ({ binding: k, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } })),
    });
    const layout = d.createPipelineLayout({ bindGroupLayouts: [this.frameLayout, this.pageLayout] });
    // premultiplied over what lies beneath; a punch keeps only what its coverage leaves
    const blend = (src) => ({ color: { srcFactor: src, dstFactor: "one-minus-src-alpha", operation: "add" },
                              alpha: { srcFactor: src, dstFactor: "one-minus-src-alpha", operation: "add" } });
    const pipeline = (src) => d.createRenderPipelineAsync({
      layout,
      vertex: { module, entryPoint: "vertex_main" },
      fragment: { module, entryPoint: "fragment_main", targets: [{ format: "rgba8unorm", blend: blend(src) }] },
      primitive: { topology: "triangle-list" },
    });
    [this.over, this.punch] = await Promise.all([pipeline("one"), pipeline("zero")]);
    this.sampler = d.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
  }

  // the lens passes (averaging down, blurring) from LENS, into RGBA16F; where they cannot be made,
  // why is kept and lenses draw their fallbacks
  async makeLensPipelines(lens) {
    if (lens === null || lens === undefined) {
      this.declined = "no lens shader was given (umber's shaders/wgsl/lens.wgsl)";
      return;
    }
    const d = this.device;
    d.pushErrorScope("validation");
    try {
      const module = d.createShaderModule({ code: lens });
      const info = await module.getCompilationInfo();
      const wrong = info.messages.filter((m) => m.type === "error");
      if (wrong.length > 0) throw new Error(`lens.wgsl: ${wrong.map((m) => `${m.lineNum}:${m.linePos} ${m.message}`).join("; ")}`);
      // what a lens's textures are: drawn into and read, filtered
      d.createTexture({ size: [1, 1], format: LENS_FORMAT, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING }).destroy();
      this.lensLayout = d.createBindGroupLayout({ entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 2, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT,
          buffer: { type: "uniform", hasDynamicOffset: true, minBindingSize: PASS_BYTES } },
      ] });
      const layout = d.createPipelineLayout({ bindGroupLayouts: [this.lensLayout] });
      const pipeline = (entryPoint) => d.createRenderPipelineAsync({
        layout,
        vertex: { module, entryPoint: "cover_main" },
        fragment: { module, entryPoint, targets: [{ format: LENS_FORMAT }] },
        primitive: { topology: "triangle-list" },
      });
      [this.down, this.blur] = await Promise.all([pipeline("down_main"), pipeline("blur_main")]);
    } catch (e) {
      this.declined = `the lens passes cannot be made on this device: ${e?.message ?? e}`;
    } finally {
      const e = await d.popErrorScope();
      if (e !== null && this.declined === null) this.declined = `the lens passes cannot be made on this device: ${e.message}`;
    }
    if (this.declined !== null) this.down = this.blur = undefined;
  }

  /** Configures CANVAS's WebGPU context on the device, RGBA8 and copied into, its alpha as ALPHA_MODE
   *  says ("opaque", or "premultiplied" for a canvas the page shows through), and gives the number
   *  umber_webgpu_canvas_target takes for it. Throws where the canvas has no WebGPU context, as one
   *  already given a 2D or WebGL context has not. */
  canvas(canvas, { alphaMode = "opaque" } = {}) {
    const context = canvas.getContext("webgpu");
    if (context === null) throw new Error("the canvas has no WebGPU context: it holds another kind already");
    context.configure({ device: this.device, format: "rgba8unorm", alphaMode,
                        usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_DST });
    return this.canvases.push(context) - 1;
  }

  /** Has the backend's calls read and write INSTANCE's memory. */
  bind(instance) { this.memory = instance.exports.memory; }

  /** Resolves once every captured frame's pixels and every frame's timestamps asked for have come
   *  back, and every call's errors are known; rejects with the reason where a call failed since the
   *  backend opened, or the device was lost. */
  async settle() {
    if (this.opened !== null && this.lostReason === null) await this.device.queue.onSubmittedWorkDone().catch(() => {});
    while (this.pending.size > 0) await Promise.all([...this.pending]);
    const held = this.held();
    if (held !== null) throw new Error(held);
  }

  // the reason every later frame, read and finish fails with, or null
  held() { return this.lostReason !== null ? `the device was lost (${this.lostReason})` : this.failure; }

  // keeps the reason of an asynchronous failure, the first for the backend's calls to fail with
  fail(reason) {
    this.errors.push(reason);
    const first = this.held() === null;
    this.failure ??= reason;
    if (first) this.onFailure?.(this.held());
  }

  // a promise settle() waits for
  track(promise) {
    const tracked = promise.finally(() => this.pending.delete(tracked));
    this.pending.add(tracked);
  }

  // F, its WebGPU errors kept as WHAT's failure once the browser says them
  scoped(what, f) {
    const d = this.device;
    d.pushErrorScope("internal");
    d.pushErrorScope("out-of-memory");
    d.pushErrorScope("validation");
    try {
      return f();
    } finally {
      const token = this.opened;
      this.track(Promise.all([d.popErrorScope(), d.popErrorScope(), d.popErrorScope()]).then((found) => {
        for (const e of found) if (e !== null && this.opened === token) this.fail(`${what}: ${e.message}`);
      }, () => {}));
    }
  }

  view() { return new DataView(this.memory.buffer); }

  write(at, size, text) {
    const bytes = new TextEncoder().encode(text).subarray(0, Math.max(0, size - 1));
    new Uint8Array(this.memory.buffer).set([...bytes, 0], at);
  }

  failed(why) {
    this.lastError = why;
    return 0;
  }

  // why a texture W by H cannot be made on this device, or null
  tooLarge(w, h) {
    const most = this.device.limits.maxTextureDimension2D;
    if (w >= 1 && h >= 1 && w <= most && h <= most) return null;
    return `${w}x${h} pixels is past the device's textures, 1 to ${most} pixels a side`;
  }

  // the objects an open backend owns: the atlas, the blank texture, the timing queries, and the
  // device's error listener; the device's loss is heard through a weak reference
  acquire() {
    const d = this.device, token = {};
    this.forget();
    this.opened = token;
    d.addEventListener("uncapturederror", this.onError);
    const self = new WeakRef(this);
    d.lost.then((info) => {
      const g = self.deref();
      if (g === undefined || g.opened !== token) return;
      const first = g.held() === null;
      g.lostReason = `${info.reason}: ${info.message}`;
      if (first) g.onFailure?.(g.held());
    });
    this.scoped("opening", () => {
      this.blank = d.createTexture({ size: [1, 1], format: "rgba8unorm", usage: GPUTextureUsage.TEXTURE_BINDING });
      this.blankView = this.blank.createView();
      const atlas = d.createTexture({ size: [ATLAS_SIDE, ATLAS_SIDE], format: "rgba8unorm",
                                      usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
      this.textures.set(0, { texture: atlas, view: atlas.createView(), bytes: ATLAS_SIDE * ATLAS_SIDE * 4 });
      if (this.timestamps) {
        this.querySet = d.createQuerySet({ type: "timestamp", count: QUERIES });
        this.resolved = d.createBuffer({ size: QUERIES * 8, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC });
      }
    });
  }

  // destroys everything the open backend owns and stops listening to the device
  release() {
    this.device.removeEventListener("uncapturederror", this.onError);
    this.opened = null;
    for (const t of this.textures.values()) t.texture.destroy();
    for (const t of this.targets.values()) {
      t.texture.destroy();
      this.drop(t.readback);
    }
    for (const l of this.lenses) {
      l?.low.destroy();
      l?.other.destroy();
    }
    this.blank?.destroy();
    this.instances?.destroy();
    this.uniforms?.destroy();
    this.querySet?.destroy();
    this.resolved?.destroy();
    for (const b of this.stamps) b.destroy();
    this.forget();
  }

  // a readback no one will read: its buffer goes, and its map's end is ignored
  drop(readback) {
    if (readback === null || readback.dropped) return;
    readback.dropped = true;
    readback.buffer.destroy();
  }

  // the bind group of a page of textures, kept until a texture changes
  page(slots) {
    const key = slots.join(",");
    let group = this.pages.get(key);
    if (group === undefined) {
      group = this.device.createBindGroup({
        layout: this.pageLayout,
        entries: slots.map((slot, k) => ({ binding: k, resource: this.viewOf(slot) })),
      });
      this.pages.set(key, group);
    }
    return group;
  }

  // the view of texture SLOT: the atlas, an image, or a lens's blur; the blank texture's for none
  viewOf(slot) {
    if (slot === NO_SLOT) return this.blankView;
    if (slot >= LENS_BASE) return this.lenses[slot - LENS_BASE]?.lowView ?? this.blankView;
    return this.textures.get(slot)?.view ?? this.blankView;
  }

  // lens L's textures, W by H, made again where they are another size
  fitLens(l, w, h) {
    const held = this.lenses[l];
    if (held !== undefined && held.w === w && held.h === h) return held;
    held?.low.destroy();
    held?.other.destroy();
    const make = () => this.device.createTexture({ size: [w, h], format: LENS_FORMAT,
                                                   usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
    const low = make(), other = make();
    this.lenses[l] = { low, other, lowView: low.createView(), otherView: other.createView(), w, h };
    this.pages.clear();
    return this.lenses[l];
  }

  // a buffer of USAGE holding BYTES at least, the one in FIELD where it does
  fit(field, bytes, usage) {
    const held = this[field];
    if (held !== null && held.size >= bytes) return false;
    if (held !== null) {
      this.bufferBytes -= held.size;
      held.destroy();
    }
    const size = Math.max(4096, 2 ** Math.ceil(Math.log2(bytes)));
    this[field] = this.device.createBuffer({ size, usage: usage | GPUBufferUsage.COPY_DST });
    this.bufferBytes += size;
    return true;
  }

  imports() {
    const g = this;
    return {
      open: (why, whySize, described, describedSize) => {
        const info = g.adapterInfo ?? {};
        const name = [info.vendor, info.architecture, info.device, info.description].filter((s) => s).join(" ") || "unnamed";
        g.write(described, describedSize, `adapter=${name.replaceAll(" ", "/")} fallback=${info.isFallbackAdapter ? "yes" : "no"} timestamps=${g.timestamps ? "on" : "none"} lenses=${g.declined === null ? "glass" : "fallback"}`);
        const refused = g.over === undefined ? "UmberWebGPU.create was not awaited before the backend opened"
          : g.opened !== null ? "this module's WebGPU side serves an open backend already; close it first" : null;
        if (refused !== null) {
          g.write(why, whySize, refused);
          return 0;
        }
        g.acquire();
        return 1;
      },
      // whether the backend takes lens backdrops; where not, why
      lenses: (why, whySize) => {
        if (g.declined === null) return 1;
        g.write(why, whySize, g.declined);
        return 0;
      },
      destroy: () => g.release(),
      texture: (slot, w, h, rgba) => {
        const too = g.tooLarge(w, h);
        if (too !== null) return g.failed(too);
        try {
          return g.scoped(`image ${slot}`, () => {
            g.textures.get(slot)?.texture.destroy();
            const texture = g.device.createTexture({ size: [w, h], format: "rgba8unorm",
                                                     usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
            g.device.queue.writeTexture({ texture }, g.memory.buffer, { offset: rgba, bytesPerRow: w * 4, rowsPerImage: h }, [w, h]);
            g.textures.set(slot, { texture, view: texture.createView(), bytes: w * h * 4 });
            g.pages.clear();
            return 1;
          });
        } catch (e) {
          return g.failed(String(e));
        }
      },
      drop: (slot) => {
        g.textures.get(slot)?.texture.destroy();
        g.textures.delete(slot);
        g.pages.clear();
      },
      // makes target ID, or makes it W by H again, keeping the frame it captured
      target: (id, w, h) => {
        const too = g.tooLarge(w, h);
        if (too !== null) return g.failed(too);
        try {
          return g.scoped(`target ${id}`, () => {
            const held = g.targets.get(id);
            held?.texture.destroy();
            // a lens's backdrop reads what the target holds
            const texture = g.device.createTexture({ size: [w, h], format: "rgba8unorm",
                                                     usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_SRC | GPUTextureUsage.TEXTURE_BINDING });
            g.targets.set(id, { texture, view: texture.createView(), w, h, readback: held?.readback ?? null, canvas: held?.canvas ?? null });
            return 1;
          });
        } catch (e) {
          return g.failed(String(e));
        }
      },
      // target ID shows its frames on canvas CANVAS
      present: (id, canvas) => {
        const context = g.canvases[canvas];
        const t = g.targets.get(id);
        if (!context || t === undefined) return g.failed(`no canvas ${canvas} was given to canvas()`);
        t.canvas = context;
        return 1;
      },
      close_target: (id) => {
        const t = g.targets.get(id);
        if (t === undefined) return;
        t.texture.destroy();
        g.drop(t.readback);
        g.targets.delete(id);
      },
      frame: (args) => {
        const held = g.held();
        if (held !== null) return g.failed(held);
        try {
          return g.scoped(`frame ${g.view().getFloat64(args + 72, true)}`, () => g.frame(args));
        } catch (e) {
          return g.failed(String(e));
        }
      },
      // whether the kept frame's readback has ended, its pixels come or its failure known
      done: (id) => {
        const r = g.targets.get(id)?.readback;
        return r && (r.pixels !== null || r.failure !== null) ? 1 : 0;
      },
      read: (id, rgba, capacity) => {
        const r = g.targets.get(id)?.readback;
        if (!r) return g.failed("no frame drawn into the target was captured");
        if (r.failure !== null) return g.failed(r.failure);
        const held = g.held();
        if (held !== null) return g.failed(held);
        if (r.pixels === null) return g.failed("the captured frame's pixels have not come back yet; settle() resolves once they have");
        if (r.pixels.length > capacity) return g.failed("the captured frame does not fit");
        new Uint8Array(g.memory.buffer).set(r.pixels, rgba);
        return 1;
      },
      // the frame's timed passes, as many as CAPACITY: each one's start, end and element, in ns
      times: (frame, passes, capacity) => {
        const t = g.times.get(frame);
        if (t === undefined) return 0;
        const v = g.view(), n = Math.min(capacity, t.length);
        for (let k = 0; k < n; k++) {
          v.setFloat64(passes + 24 * k, t[k][0], true);
          v.setFloat64(passes + 24 * k + 8, t[k][1], true);
          v.setFloat64(passes + 24 * k + 16, t[k][2], true);
        }
        return n;
      },
      // whether a failure is held, its reason written where it is
      failure: (out, size) => {
        const held = g.held();
        if (held === null) return 0;
        g.write(out, size, held);
        return 1;
      },
      lost: () => (g.lostReason !== null ? 1 : 0),
      memory: () => [...g.textures.values()].reduce((n, t) => n + t.bytes, 0) +
                    [...g.targets.values()].reduce((n, t) => n + t.w * t.h * 4, 0) +
                    g.lenses.reduce((n, l) => n + (l ? 2 * l.w * l.h * 8 : 0), 0) + g.bufferBytes,
      error: (out, size) => g.write(out, size, g.lastError),
    };
  }

  // draws the frame src/webgpu.c laid out at ARGS (its frame_args)
  frame(args) {
    const d = this.device, v = this.view(), mem = this.memory.buffer, limits = d.limits;
    const u32 = (at) => v.getUint32(args + at, true), f32 = (at) => v.getFloat32(args + at, true);
    const id = u32(0), width = u32(4), height = u32(8), instances = u32(12), instanceCount = u32(16);
    const draws = u32(20), uniforms = u32(24), drawCount = u32(28);
    const clear = { r: f32(32), g: f32(36), b: f32(40), a: f32(44) };
    const atlas = u32(48), dirty = [v.getInt32(args + 52, true), v.getInt32(args + 56, true), v.getInt32(args + 60, true), v.getInt32(args + 64, true)];
    const capture = u32(68) !== 0, frame = v.getFloat64(args + 72, true);
    const steps = u32(104), stepCount = u32(108), takes = u32(112), takeCount = u32(116);
    const target = this.targets.get(id);
    if (target === undefined) return this.failed(`no target ${id}`);
    if (takeCount > 0 && this.declined !== null) return this.failed(`the frame takes a lens's backdrop: ${this.declined}`);
    const uniformCount = drawCount + 3 * takeCount;
    const instanceBytes = Math.max(instanceCount, 1) * INSTANCE_BYTES, uniformBytes = Math.max(uniformCount, 1) * UNIFORM_STRIDE;
    const row = Math.ceil(width * 4 / 256) * 256;
    if (instanceBytes > Math.min(limits.maxStorageBufferBindingSize, limits.maxBufferSize)) {
      return this.failed(`the frame's ${instanceCount} instances take ${instanceBytes} bytes, past the device's ${Math.min(limits.maxStorageBufferBindingSize, limits.maxBufferSize)}`);
    }
    if (uniformBytes > limits.maxBufferSize) return this.failed(`the frame's ${drawCount} draws and ${takeCount} backdrops take ${uniformBytes} bytes of uniforms, past the device's ${limits.maxBufferSize}`);
    if (capture && row * height > limits.maxBufferSize) return this.failed(`the captured frame takes ${row * height} bytes, past the device's ${limits.maxBufferSize}`);
    const t0 = performance.now();
    // uploads: the instances, each draw's uniform block, the atlas's changed rectangle
    const grew = this.fit("instances", instanceBytes, GPUBufferUsage.STORAGE) | this.fit("uniforms", uniformBytes, GPUBufferUsage.UNIFORM);
    if (instanceCount > 0) d.queue.writeBuffer(this.instances, 0, mem, instances, instanceCount * INSTANCE_BYTES);
    if (uniformCount > 0) d.queue.writeBuffer(this.uniforms, 0, mem, uniforms, uniformCount * UNIFORM_STRIDE);
    if (dirty[2] > 0 && dirty[3] > 0) {
      d.queue.writeTexture({ texture: this.textures.get(0).texture, origin: [dirty[0], dirty[1]] }, mem,
                           { offset: atlas + (dirty[1] * ATLAS_SIDE + dirty[0]) * 4, bytesPerRow: ATLAS_SIDE * 4, rowsPerImage: dirty[3] },
                           [dirty[2], dirty[3]]);
    }
    if (grew || this.frameGroup === null) {
      this.frameGroup = d.createBindGroup({ layout: this.frameLayout, entries: [
        { binding: 0, resource: { buffer: this.instances } },
        { binding: 1, resource: this.sampler },
        { binding: 2, resource: { buffer: this.uniforms, size: 80 } },
      ] });
    }
    // each backdrop's lens textures, at its size
    const taken = Array.from({ length: takeCount }, (_, t) => {
      const at = takes + t * TAKE_BYTES;
      const lens = v.getUint32(at, true), w = v.getUint32(at + 4, true), h = v.getUint32(at + 8, true);
      return { lens: this.fitLens(lens, w, h), uniform: v.getUint32(at + 12, true), element: v.getUint32(at + 16, true) };
    });
    const t1 = performance.now();
    const encoder = d.createCommandEncoder();
    // the timed passes, each counted to an element (-1 for drawing): their queries are 2k and 2k + 1
    const timed = [];
    const timing = (element) => (this.timestamps ? 2 * timed.push(element) - 2 : null);
    const writes = (begin, end) => (begin === null && end === null ? {}
      : { timestampWrites: { querySet: this.querySet, ...(begin !== null ? { beginningOfPassWriteIndex: begin } : {}),
                             ...(end !== null ? { endOfPassWriteIndex: end } : {}) } });
    const drawing = (loadOp) => {
      const k = timing(-1);
      return encoder.beginRenderPass({ colorAttachments: [{ view: target.view, clearValue: clear, loadOp, storeOp: "store" }],
                                       ...writes(k, k === null ? null : k + 1) });
    };
    // a lens pass: SOURCE read through PIPELINE into INTO with uniform block BLOCK
    const lensPass = (pipeline, source, into, block, written) => {
      const p = encoder.beginRenderPass({ colorAttachments: [{ view: into, loadOp: "clear", clearValue: [0, 0, 0, 0], storeOp: "store" }],
                                          ...written });
      p.setPipeline(pipeline);
      p.setBindGroup(0, d.createBindGroup({ layout: this.lensLayout, entries: [
        { binding: 0, resource: source },
        { binding: 1, resource: this.sampler },
        { binding: 2, resource: { buffer: this.uniforms, size: PASS_BYTES } },
      ] }), [block * UNIFORM_STRIDE]);
      p.draw(3);
      p.end();
    };
    let pass = drawing("clear");
    let bound = null;
    for (let s = 0; s < stepCount; s++) {
      const step = v.getUint32(steps + 4 * s, true);
      if (step >= TAKE_STEP) {
        // the backdrop: what the target holds averaged down into the lens's texture, blurred across and along
        const { lens, uniform, element } = taken[step - TAKE_STEP];
        pass.end();
        const k = timing(element);
        lensPass(this.down, target.view, lens.lowView, uniform, writes(k, null));
        lensPass(this.blur, lens.lowView, lens.otherView, uniform + 1, {});
        lensPass(this.blur, lens.otherView, lens.lowView, uniform + 2, writes(null, k === null ? null : k + 1));
        pass = drawing("load");
        bound = null;
        continue;
      }
      const at = draws + step * DRAW_BYTES;
      // the draw's first instance is in its uniform block
      const count = v.getUint32(at + 4, true), punch = v.getUint32(at + 8, true) !== 0;
      const slots = Array.from({ length: PAGE }, (_, k) => v.getUint32(at + 12 + 4 * k, true));
      const wanted = punch ? this.punch : this.over;
      if (bound !== wanted) {
        pass.setPipeline(wanted);
        bound = wanted;
      }
      pass.setBindGroup(0, this.frameGroup, [step * UNIFORM_STRIDE]);
      pass.setBindGroup(1, this.page(slots));
      pass.draw(6, count);
    }
    pass.end();
    if (target.canvas !== null) {
      // presented: the frame copied onto the canvas, as much of it as both hold
      const shown = target.canvas.getCurrentTexture();
      encoder.copyTextureToTexture({ texture: target.texture }, { texture: shown },
                                   [Math.min(width, shown.width), Math.min(height, shown.height)]);
    }
    let stamps = null;
    const queries = 2 * timed.length;
    if (this.timestamps) {
      stamps = d.createBuffer({ size: queries * 8, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST });
      this.stamps.add(stamps);
      encoder.resolveQuerySet(this.querySet, 0, queries, this.resolved, 0);
      encoder.copyBufferToBuffer(this.resolved, 0, stamps, 0, queries * 8);
    }
    let readback = null;
    if (capture) {
      readback = { buffer: d.createBuffer({ size: row * height, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST }),
                   row, pixels: null, failure: null, dropped: false };
      encoder.copyTextureToBuffer({ texture: target.texture }, { buffer: readback.buffer, bytesPerRow: row, rowsPerImage: height }, [width, height]);
    }
    const commands = encoder.finish();
    const t2 = performance.now();
    d.queue.submit([commands]);
    const t3 = performance.now();
    const token = this.opened;
    if (stamps !== null) {
      // the times of the last frames alone are kept
      const kept = (t) => {
        this.times.set(frame, t);
        if (this.times.size > 8) this.times.delete(this.times.keys().next().value);
      };
      this.track(stamps.mapAsync(GPUMapMode.READ).then(() => {
        if (this.opened !== token) return;
        const t = new BigUint64Array(stamps.getMappedRange());
        kept(timed.map((element, k) => [Number(t[2 * k]), Number(t[2 * k + 1]), element < 0 ? 0 : element]));
        this.stamps.delete(stamps);
        stamps.destroy();
      }, (e) => {
        if (this.opened !== token) return;
        this.stamps.delete(stamps);
        stamps.destroy();
        this.fail(`timing frame ${frame}: ${e?.message ?? e}`);
      }));
    }
    if (readback !== null) {
      // a frame captured again supersedes the one kept, whose readback goes
      this.drop(target.readback);
      target.readback = readback;
      this.track(readback.buffer.mapAsync(GPUMapMode.READ).then(() => {
        if (readback.dropped) return;
        const padded = new Uint8Array(readback.buffer.getMappedRange());
        const pixels = new Uint8Array(width * height * 4);
        for (let y = 0; y < height; y++) pixels.set(padded.subarray(y * readback.row, y * readback.row + width * 4), y * width * 4);
        readback.pixels = pixels;
        readback.buffer.destroy();
      }, (e) => {
        if (readback.dropped) return;
        readback.failure = `reading frame ${frame} back: ${e?.message ?? e}`;
        readback.buffer.destroy();
        if (this.opened === token) this.fail(readback.failure);
      }));
    }
    v.setFloat64(args + 80, t1 - t0, true);
    v.setFloat64(args + 88, t2 - t1, true);
    v.setFloat64(args + 96, t3 - t2, true);
    return 1;
  }
}
