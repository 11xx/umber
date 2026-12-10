// Regression witness for WebGPU size-class lens reuse, scoped bind-group invalidation,
// logical UV extent / viewport patching, and multi-rect sparse atlas upload.
import assert from "node:assert/strict";
import { UmberWebGPU } from "../web/umber-webgpu.mjs";

// Minimal WebGPU constants needed outside a browser.
globalThis.GPUShaderStage = { VERTEX: 1, FRAGMENT: 2 };
globalThis.GPUTextureUsage = { COPY_SRC: 1, COPY_DST: 2, TEXTURE_BINDING: 4, RENDER_ATTACHMENT: 16 };
globalThis.GPUBufferUsage = { MAP_READ: 1, COPY_SRC: 4, COPY_DST: 8, UNIFORM: 64, STORAGE: 128, QUERY_RESOLVE: 512 };

function makeMockDevice(maxTextureDimension2D = 4096) {
  const stats = {
    texturesCreated: 0,
    texturesDestroyed: 0,
    bindGroupsCreated: 0,
    bufferWrites: [],
    textureWrites: [],
    viewports: [],
    scissors: [],
    passes: [],
    lensSources: [],
    lastTextures: [],
  };

  const device = {
    limits: {
      maxTextureDimension2D,
      maxStorageBufferBindingSize: 128 << 20,
      maxBufferSize: 256 << 20,
    },
    lost: new Promise(() => {}),
    addEventListener() {},
    removeEventListener() {},
    pushErrorScope() {},
    async popErrorScope() { return null; },
    createShaderModule() {
      return { async getCompilationInfo() { return { messages: [] }; } };
    },
    createBindGroupLayout(desc) { return { desc }; },
    createPipelineLayout(desc) { return { desc }; },
    async createRenderPipelineAsync(desc) { return { desc }; },
    createSampler(desc) { return { desc }; },
    createTexture(desc) {
      stats.texturesCreated++;
      const tex = {
        id: stats.texturesCreated,
        size: desc.size.slice(),
        format: desc.format,
        destroyed: false,
        createView() { return { texId: tex.id, size: tex.size.slice() }; },
        destroy() {
          if (!tex.destroyed) {
            tex.destroyed = true;
            stats.texturesDestroyed++;
          }
        },
      };
      stats.lastTextures.push(tex);
      return tex;
    },
    createBuffer(desc) {
      return {
        size: desc.size,
        usage: desc.usage,
        data: new Uint8Array(desc.size),
        destroy() {},
      };
    },
    createBindGroup(desc) {
      stats.bindGroupsCreated++;
      if (desc.entries?.length === 3 && desc.entries[0]?.resource?.texId !== undefined) {
        stats.lensSources.push(desc.entries[0].resource.texId);
      }
      return { id: stats.bindGroupsCreated, desc };
    },
    createCommandEncoder() {
      return {
        beginRenderPass(desc) {
          const att = desc.colorAttachments?.[0];
          stats.passes.push({
            viewTexId: att?.view?.texId,
            loadOp: att?.loadOp,
            clearValue: att?.clearValue,
          });
          return {
            setViewport(x, y, w, h, minD, maxD) { stats.viewports.push([x, y, w, h, minD, maxD]); },
            setScissorRect(x, y, w, h) { stats.scissors.push([x, y, w, h]); },
            setPipeline() {},
            setBindGroup() {},
            draw() {},
            end() {},
          };
        },
        finish() { return { kind: "cmd" }; },
      };
    },
    queue: {
      writeBuffer(buf, dstOffset, src, srcOffset = 0, byteLength = undefined) {
        const view = ArrayBuffer.isView(src)
          ? new Uint8Array(src.buffer, src.byteOffset + srcOffset, byteLength ?? (src.byteLength - srcOffset))
          : new Uint8Array(src, srcOffset, byteLength ?? (src.byteLength - srcOffset));
        const copy = view.slice();
        buf.data.set(copy, dstOffset);
        stats.bufferWrites.push({ buf, dstOffset, bytes: copy.byteLength, copy });
      },
      writeTexture(dst, src, layout, size) {
        stats.textureWrites.push({
          origin: dst.origin ? dst.origin.slice() : [0, 0],
          offset: layout.offset,
          bytesPerRow: layout.bytesPerRow,
          rowsPerImage: layout.rowsPerImage,
          size: size.slice(),
        });
      },
      submit() {},
      async onSubmittedWorkDone() {},
    },
  };
  return { device, stats };
}

const { device, stats } = makeMockDevice(4096);
const gpu = await UmberWebGPU.create(device, "// shapes", { lens: "// lens" });
const mem = new WebAssembly.Memory({ initial: 80 }); // 5 MiB for atlas + frame args
gpu.bind({ exports: { memory: mem } });
const imp = gpu.imports();

assert.equal(imp.open(0, 64, 64, 128), 1);
assert.equal(imp.target(1, 400, 300), 1);

// Upload two images (slots 1 and 2) so we can verify scoped bind-group invalidation.
const imgPtr = 1024;
assert.equal(imp.texture(1, 4, 4, imgPtr), 1);
assert.equal(imp.texture(2, 4, 4, imgPtr), 1);

const NO_SLOT = 0xffffffff;
const LENS_BASE = 2049;
const makePageSlots = (first) => Array.from({ length: 16 }, (_, k) => (k === 0 ? first : NO_SLOT));

// 1. Size-class lens reuse & scoped page bind-group stability across small resize jitters.
const lens0 = gpu.fitLens(0, 180, 110, false);
assert.equal(lens0.allocW, 192);
assert.equal(lens0.allocH, 128);
assert.equal(lens0.w, 180);
assert.equal(lens0.h, 110);

const lens1 = gpu.fitLens(1, 100, 100, false);
assert.equal(lens1.allocW, 128);
assert.equal(lens1.allocH, 128);

// Populate three cached texture-page bind groups: image 1, lens 0, lens 1.
const pgImg = gpu.page(makePageSlots(1));
const pgLens0 = gpu.page(makePageSlots(LENS_BASE + 0));
const pgLens1 = gpu.page(makePageSlots(LENS_BASE + 1));
assert.equal(gpu.pages.size, 3);

const texBeforeJitter = stats.texturesCreated;
const destBeforeJitter = stats.texturesDestroyed;
const bgBeforeJitter = stats.bindGroupsCreated;

// Jitter lens 0 dimensions inside the 192x128 size class -> 0 recreations, 0 bind-group invalidations!
for (const [w, h] of [[184, 114], [176, 108], [192, 128], [130, 90], [188, 120]]) {
  const reused = gpu.fitLens(0, w, h, false);
  assert.equal(reused.low, lens0.low);
  assert.equal(reused.other, lens0.other);
  assert.equal(reused.w, w);
  assert.equal(reused.h, h);
  assert.equal(reused.allocW, 192);
  assert.equal(reused.allocH, 128);
  assert.equal(gpu.page(makePageSlots(LENS_BASE + 0)), pgLens0);
  assert.equal(gpu.page(makePageSlots(1)), pgImg);
  assert.equal(gpu.page(makePageSlots(LENS_BASE + 1)), pgLens1);
}
assert.equal(stats.texturesCreated, texBeforeJitter);
assert.equal(stats.texturesDestroyed, destBeforeJitter);
assert.equal(stats.bindGroupsCreated, bgBeforeJitter);

// Grow across bucket boundary (192x128 -> 256x192): invalidates ONLY lens 0's page bind group.
const grown = gpu.fitLens(0, 200, 130, false);
assert.equal(grown.allocW, 256);
assert.equal(grown.allocH, 192);
assert.equal(gpu.pages.size, 2); // pgImg and pgLens1 survived!
assert.equal(gpu.page(makePageSlots(1)), pgImg);
assert.equal(gpu.page(makePageSlots(LENS_BASE + 1)), pgLens1);
const pgLens0New = gpu.page(makePageSlots(LENS_BASE + 0));
assert.notEqual(pgLens0New, pgLens0);

// Shrink slightly back across the 192/128 boundary (hysteresis keeps 256x192 -> 0 thrashing!).
const texBeforeHyst = stats.texturesCreated;
const hyst = gpu.fitLens(0, 190, 120, false);
assert.equal(hyst.low, grown.low);
assert.equal(hyst.allocW, 256);
assert.equal(hyst.allocH, 192);
assert.equal(stats.texturesCreated, texBeforeHyst);
assert.equal(gpu.page(makePageSlots(LENS_BASE + 0)), pgLens0New);

// Shrink drastically (256x192 -> 40x30, bucket 64x64): reclaims VRAM and scopes invalidation to lens 0 only.
const shrunk = gpu.fitLens(0, 40, 30, false);
assert.equal(shrunk.allocW, 64);
assert.equal(shrunk.allocH, 64);
assert.equal(gpu.page(makePageSlots(1)), pgImg);
assert.equal(gpu.page(makePageSlots(LENS_BASE + 1)), pgLens1);

// Dropping image 1 invalidates ONLY image 1's page, keeping lens 1's page intact.
const pgLens0Shrunk = gpu.page(makePageSlots(LENS_BASE + 0));
imp.drop(1);
assert.equal(gpu.pages.size, 2);
assert.equal(gpu.page(makePageSlots(LENS_BASE + 0)), pgLens0Shrunk);
assert.equal(gpu.page(makePageSlots(LENS_BASE + 1)), pgLens1);

// 2. End-to-end frame() check: logical UV extents, blur texel/UV patching, viewport/scissor, multi-rect atlas.
const dv = new DataView(mem.buffer);
const atlasPtr = 1 << 20; // 1 MiB offset (4 MiB atlas fits in 5 MiB memory)
const instPtr = 4096;
const drawsPtr = 8192;
const uniformsPtr = 12288;
const stepsPtr = 16384;
const takesPtr = 16640;
const dirtyRectsPtr = 16896;
const argsPtr = 17408;

// One take (lens 0, logical 180x110 -> bucket 192x128, uniform block 1) followed by one lens draw (draw 0).
dv.setUint32(takesPtr + 0, 0, true); // lens = 0
dv.setUint32(takesPtr + 4, 180, true); // width = 180
dv.setUint32(takesPtr + 8, 110, true); // height = 110
dv.setUint32(takesPtr + 12, 1, true); // uniform = 1 (down=1, blurX=2, blurY=3)
dv.setUint32(takesPtr + 16, 42, true); // element = 42
dv.setUint32(takesPtr + 20, 0, true); // flags = 0 (blurred)

// Draw 0: pipe=3 (UMBER_PIPE_LENS), count=1, pages[0]=LENS_BASE+0, rest NO_SLOT.
dv.setUint32(drawsPtr + 0, 0, true); // first
dv.setUint32(drawsPtr + 4, 1, true); // count
dv.setUint32(drawsPtr + 8, 3, true); // pipe = LENS
for (let k = 0; k < 16; k++) {
  dv.setUint32(drawsPtr + 12 + 4 * k, k === 0 ? LENS_BASE + 0 : NO_SLOT, true);
}

// Uniform blocks 0..3 (stride 256): seed blurX/blurY factor=3.5, radius=6.0.
new Uint8Array(mem.buffer, uniformsPtr, 4 * 256).fill(0);
dv.setFloat32(uniformsPtr + 0, 400, true);
dv.setFloat32(uniformsPtr + 4, 300, true);
dv.setUint32(uniformsPtr + 12, LENS_BASE, true);
dv.setFloat32(uniformsPtr + 16, 1.0, true);
for (let k = 0; k < 16; k++) {
  dv.setUint32(uniformsPtr + 32 + 4 * k, k === 0 ? LENS_BASE + 0 : NO_SLOT, true);
}
for (const block of [2, 3]) {
  const b = uniformsPtr + block * 256;
  dv.setFloat32(b + 24, 3.5, true); // factor (sigma)
  dv.setFloat32(b + 28, 6.0, true); // radius
}

// Steps: TAKE_STEP|0, then draw 0.
dv.setUint32(stepsPtr + 0, 0x80000000, true);
dv.setUint32(stepsPtr + 4, 0, true);

// Two disjoint sparse atlas dirty rects: (0, 0, 20, 20) and (1536, 1536, 18, 18).
const dirtyRects = [0, 0, 20, 20, 1536, 1536, 18, 18];
dirtyRects.forEach((val, idx) => dv.setInt32(dirtyRectsPtr + 4 * idx, val, true));

// Populate frame_args matching src/webgpu.c offsets.
dv.setUint32(argsPtr + 0, 1, true); // target
dv.setUint32(argsPtr + 4, 400, true); // width
dv.setUint32(argsPtr + 8, 300, true); // height
dv.setUint32(argsPtr + 12, instPtr, true); // instances
dv.setUint32(argsPtr + 16, 1, true); // instance_count
dv.setUint32(argsPtr + 20, drawsPtr, true); // draws
dv.setUint32(argsPtr + 24, uniformsPtr, true); // uniforms
dv.setUint32(argsPtr + 28, 1, true); // draw_count
dv.setUint32(argsPtr + 48, atlasPtr, true); // atlas
dv.setUint32(argsPtr + 104, stepsPtr, true); // steps
dv.setUint32(argsPtr + 108, 2, true); // step_count
dv.setUint32(argsPtr + 112, takesPtr, true); // takes
dv.setUint32(argsPtr + 116, 1, true); // take_count
dv.setUint32(argsPtr + 140, dirtyRectsPtr, true); // dirty_rects
dv.setUint32(argsPtr + 144, 2, true); // dirty_count

stats.textureWrites.length = 0;
stats.viewports.length = 0;
stats.scissors.length = 0;
assert.equal(imp.frame(argsPtr), 1);

// Verify uniforms uploaded: draw 0 has page_extents[0] = (180, 110); blurX/blurY have logical UV & physical texel.
const uView = new DataView(gpu.uniforms.data.buffer);
assert.equal(uView.getFloat32(96, true), 180);
assert.equal(uView.getFloat32(100, true), 110);
assert.ok(Math.abs(uView.getFloat32(2 * 256 + 8, true) - 180 / 192) < 1e-6);
assert.ok(Math.abs(uView.getFloat32(2 * 256 + 12, true) - 110 / 128) < 1e-6);
assert.ok(Math.abs(uView.getFloat32(2 * 256 + 16, true) - 1 / 192) < 1e-6);
assert.equal(uView.getFloat32(2 * 256 + 20, true), 0);
assert.equal(uView.getFloat32(2 * 256 + 24, true), 3.5);
assert.equal(uView.getFloat32(2 * 256 + 28, true), 6.0);
assert.ok(Math.abs(uView.getFloat32(3 * 256 + 8, true) - 180 / 192) < 1e-6);
assert.ok(Math.abs(uView.getFloat32(3 * 256 + 12, true) - 110 / 128) < 1e-6);
assert.equal(uView.getFloat32(3 * 256 + 16, true), 0);
assert.ok(Math.abs(uView.getFloat32(3 * 256 + 20, true) - 1 / 128) < 1e-6);

// Verify all 3 lens passes set logical viewport and scissor [0, 0, 180, 110].
assert.equal(stats.viewports.length, 3);
assert.equal(stats.scissors.length, 3);
for (let i = 0; i < 3; i++) {
  assert.deepEqual(stats.viewports[i], [0, 0, 180, 110, 0, 1]);
  assert.deepEqual(stats.scissors[i], [0, 0, 180, 110]);
}

// Verify multi-rect sparse atlas uploaded 2 tight rects (724 bytes total, not a 2.4 MiB bbox).
assert.equal(stats.textureWrites.length, 2);
assert.deepEqual(stats.textureWrites[0].origin, [0, 0]);
assert.deepEqual(stats.textureWrites[0].size, [20, 20]);
assert.equal(stats.textureWrites[0].offset, atlasPtr);
assert.deepEqual(stats.textureWrites[1].origin, [1536, 1536]);
assert.deepEqual(stats.textureWrites[1].size, [18, 18]);
assert.equal(stats.textureWrites[1].offset, atlasPtr + 1536 * 2048 + 1536);

// 3. Separable linear-light downsample (flags = TAKE_SEPARABLE = 2): 4 lens passes, downMid bucketing & patching.
const TAKE_SEPARABLE = 2;
const sepUniformsPtr = 20480;
const sepTakesPtr = 24576;
const sepStepsPtr = 24832;
// Two takes in one frame: take 0 separable (lens 0, 50x34, midH=240, uniform=1..4) and take 1 non-separable (lens 1, 90x60, uniform=5..7).
dv.setUint32(sepTakesPtr + 0, 0, true); // lens 0
dv.setUint32(sepTakesPtr + 4, 50, true); // lw = 50
dv.setUint32(sepTakesPtr + 8, 34, true); // lh = 34
dv.setUint32(sepTakesPtr + 12, 1, true); // uniform = 1 (downH=1, downV=2, blurX=3, blurY=4)
dv.setUint32(sepTakesPtr + 16, 43, true);
dv.setUint32(sepTakesPtr + 20, TAKE_SEPARABLE, true);
dv.setUint32(sepTakesPtr + 24, 0, true);
dv.setUint32(sepTakesPtr + 28, 0, true);

dv.setUint32(sepTakesPtr + 32 + 0, 1, true); // lens 1
dv.setUint32(sepTakesPtr + 32 + 4, 90, true);
dv.setUint32(sepTakesPtr + 32 + 8, 60, true);
dv.setUint32(sepTakesPtr + 32 + 12, 5, true); // uniform = 5 (down=5, blurX=6, blurY=7)
dv.setUint32(sepTakesPtr + 32 + 16, 44, true);
dv.setUint32(sepTakesPtr + 32 + 20, 0, true);
dv.setUint32(sepTakesPtr + 32 + 24, 0, true);
dv.setUint32(sepTakesPtr + 32 + 28, 0, true);

new Uint8Array(mem.buffer, sepUniformsPtr, 8 * 256).fill(0);
dv.setFloat32(sepUniformsPtr + 0, 400, true);
dv.setFloat32(sepUniformsPtr + 4, 300, true);
dv.setUint32(sepUniformsPtr + 12, LENS_BASE, true);
dv.setFloat32(sepUniformsPtr + 16, 1.0, true);
for (let k = 0; k < 16; k++) {
  dv.setUint32(sepUniformsPtr + 32 + 4 * k, k === 0 ? LENS_BASE + 0 : NO_SLOT, true);
}
// Block 1 (downH): uv=[0, 0, 1, 0.8], texel=[1/400, 0], factor=8, radius=1
const bDownH = sepUniformsPtr + 1 * 256;
dv.setFloat32(bDownH + 8, 1.0, true);
dv.setFloat32(bDownH + 12, 0.8, true);
dv.setFloat32(bDownH + 16, 1 / 400, true);
dv.setFloat32(bDownH + 24, 8.0, true);
dv.setFloat32(bDownH + 28, 1.0, true);
// Block 2 (downV): raw uv=[0, -16, 50, 256], texel=[0, 1], factor=8, radius=240 (midH)
const bDownV = sepUniformsPtr + 2 * 256;
dv.setFloat32(bDownV + 0, 0.0, true);
dv.setFloat32(bDownV + 4, -16.0, true);
dv.setFloat32(bDownV + 8, 50.0, true);
dv.setFloat32(bDownV + 12, 256.0, true);
dv.setFloat32(bDownV + 16, 0.0, true);
dv.setFloat32(bDownV + 20, 1.0, true);
dv.setFloat32(bDownV + 24, 8.0, true);
dv.setFloat32(bDownV + 28, 240.0, true);
// Blocks 3, 4 (blurX, blurY for separable take 0) and 6, 7 (blurX, blurY for non-separable take 1)
for (const block of [3, 4, 6, 7]) {
  const b = sepUniformsPtr + block * 256;
  dv.setFloat32(b + 24, 3.0, true);
  dv.setFloat32(b + 28, 11.0, true);
}

dv.setUint32(sepStepsPtr + 0, 0x80000000, true); // take 0 (separable)
dv.setUint32(sepStepsPtr + 4, 0x80000001, true); // take 1 (non-separable)
dv.setUint32(sepStepsPtr + 8, 0, true); // draw 0

dv.setUint32(argsPtr + 24, sepUniformsPtr, true);
dv.setUint32(argsPtr + 104, sepStepsPtr, true);
dv.setUint32(argsPtr + 108, 3, true);
dv.setUint32(argsPtr + 112, sepTakesPtr, true);
dv.setUint32(argsPtr + 116, 2, true);
dv.setUint32(argsPtr + 144, 0, true); // no atlas dirty rects

stats.viewports.length = 0;
stats.scissors.length = 0;
assert.equal(imp.frame(argsPtr), 1);

// downMid bucketed for 50x240 -> 64x256.
assert.ok(gpu.downMid !== null);
assert.equal(gpu.downMid.allocW, 64);
assert.equal(gpu.downMid.allocH, 256);

// Verify patched downV (block 2) and blurX/blurY (blocks 3, 4) for take 0 (50x34 in bucket 64x64).
const sView = new DataView(gpu.uniforms.data.buffer);
assert.equal(sView.getFloat32(2 * 256 + 0, true), 0);
assert.ok(Math.abs(sView.getFloat32(2 * 256 + 4, true) - (-16 / 256)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(2 * 256 + 8, true) - (50 / 64)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(2 * 256 + 12, true) - (256 / 256)) < 1e-6);
assert.equal(sView.getFloat32(2 * 256 + 16, true), 0);
assert.ok(Math.abs(sView.getFloat32(2 * 256 + 20, true) - (1 / 256)) < 1e-6);
assert.equal(sView.getFloat32(2 * 256 + 28, true), 240);
assert.ok(Math.abs(sView.getFloat32(3 * 256 + 8, true) - (50 / 64)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(3 * 256 + 12, true) - (34 / 64)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(3 * 256 + 16, true) - (1 / 64)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(4 * 256 + 20, true) - (1 / 64)) < 1e-6);
// Verify take 1 (90x60 kept in 128x128 hysteresis bucket from section 1) blurX/blurY at blocks 6, 7.
assert.ok(Math.abs(sView.getFloat32(6 * 256 + 8, true) - (90 / 128)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(6 * 256 + 12, true) - (60 / 128)) < 1e-6);
assert.ok(Math.abs(sView.getFloat32(7 * 256 + 20, true) - (1 / 128)) < 1e-6);

// Verify viewports: 4 passes for take 0 (downH=50x240, downV/blurX/blurY=50x34) + 3 passes for take 1 (90x60).
assert.equal(stats.viewports.length, 7);
assert.deepEqual(stats.viewports[0], [0, 0, 50, 240, 0, 1]);
assert.deepEqual(stats.viewports[1], [0, 0, 50, 34, 0, 1]);
assert.deepEqual(stats.viewports[2], [0, 0, 50, 34, 0, 1]);
assert.deepEqual(stats.viewports[3], [0, 0, 50, 34, 0, 1]);
assert.deepEqual(stats.viewports[4], [0, 0, 90, 60, 0, 1]);
assert.deepEqual(stats.viewports[5], [0, 0, 90, 60, 0, 1]);
assert.deepEqual(stats.viewports[6], [0, 0, 90, 60, 0, 1]);

// Re-running with slight midH jitter (240 -> 210) reuses downMid with 0 texture allocations.
const midBefore = stats.texturesCreated;
dv.setFloat32(bDownV + 28, 210.0, true);
assert.equal(imp.frame(argsPtr), 1);
assert.equal(stats.texturesCreated, midBefore);

const memBeforeDestroy = imp.memory();
assert.ok(memBeforeDestroy >= 64 * 256 * 8);

// 4. Dedicated rim softness take (TAKE_COPY_ONLY | TAKE_HAS_RIM | TAKE_RIM_SEPARABLE):
// body is 1:1 copy-only (1 pass) while rim uses separable downsample + blur (4 passes) = 5 passes total.
const TAKE_COPY_ONLY = 1;
const TAKE_HAS_RIM = 4;
const TAKE_RIM_SEPARABLE = 8;
const RIM_BASE = LENS_BASE + 64;
const rimDrawsPtr = 28672;
const rimUniformsPtr = 32768;
const rimTakesPtr = 40960;
const rimStepsPtr = 41216;
const rimMatsPtr = 41472;
const rimStudioPtr = 41728;

// Take 0: lens=0, body 160x100 copy-only (uniform 1..3), rim 44x32 separable midH=180 (uniform 4..7).
dv.setUint32(rimTakesPtr + 0, 0, true);
dv.setUint32(rimTakesPtr + 4, 160, true);
dv.setUint32(rimTakesPtr + 8, 100, true);
dv.setUint32(rimTakesPtr + 12, 1, true);
dv.setUint32(rimTakesPtr + 16, 55, true);
dv.setUint32(rimTakesPtr + 20, TAKE_COPY_ONLY | TAKE_HAS_RIM | TAKE_RIM_SEPARABLE, true);
dv.setUint32(rimTakesPtr + 24, 44, true);
dv.setUint32(rimTakesPtr + 28, 32, true);

// Draw 0: pipe=7 (PIPE_MATERIAL_GLASS), count=1, pages[0]=LENS_BASE+0, pages[1]=RIM_BASE+0.
dv.setUint32(rimDrawsPtr + 0, 0, true);
dv.setUint32(rimDrawsPtr + 4, 1, true);
dv.setUint32(rimDrawsPtr + 8, 7, true);
for (let k = 0; k < 16; k++) {
  const slot = k === 0 ? LENS_BASE + 0 : k === 1 ? RIM_BASE + 0 : NO_SLOT;
  dv.setUint32(rimDrawsPtr + 12 + 4 * k, slot, true);
}

new Uint8Array(mem.buffer, rimUniformsPtr, 8 * 256).fill(0);
dv.setFloat32(rimUniformsPtr + 0, 400, true);
dv.setFloat32(rimUniformsPtr + 4, 300, true);
dv.setUint32(rimUniformsPtr + 12, LENS_BASE, true);
dv.setFloat32(rimUniformsPtr + 16, 1.0, true);
for (let k = 0; k < 16; k++) {
  const slot = k === 0 ? LENS_BASE + 0 : k === 1 ? RIM_BASE + 0 : NO_SLOT;
  dv.setUint32(rimUniformsPtr + 32 + 4 * k, slot, true);
}
// Block 5 (rim downV): raw uv=[0, -8, 44, 188], texel=[0, 1], factor=8, radius=180 (rimMidH).
const bRimDownV = rimUniformsPtr + 5 * 256;
dv.setFloat32(bRimDownV + 0, 0.0, true);
dv.setFloat32(bRimDownV + 4, -8.0, true);
dv.setFloat32(bRimDownV + 8, 44.0, true);
dv.setFloat32(bRimDownV + 12, 188.0, true);
dv.setFloat32(bRimDownV + 20, 1.0, true);
dv.setFloat32(bRimDownV + 24, 8.0, true);
dv.setFloat32(bRimDownV + 28, 180.0, true);
for (const block of [6, 7]) {
  const b = rimUniformsPtr + block * 256;
  dv.setFloat32(b + 24, 3.0, true);
  dv.setFloat32(b + 28, 11.0, true);
}

dv.setUint32(rimStepsPtr + 0, 0x80000000, true);
dv.setUint32(rimStepsPtr + 4, 0, true);

dv.setUint32(argsPtr + 20, rimDrawsPtr, true);
dv.setUint32(argsPtr + 24, rimUniformsPtr, true);
dv.setUint32(argsPtr + 28, 1, true);
dv.setUint32(argsPtr + 104, rimStepsPtr, true);
dv.setUint32(argsPtr + 108, 2, true);
dv.setUint32(argsPtr + 112, rimTakesPtr, true);
dv.setUint32(argsPtr + 116, 1, true);
dv.setUint32(argsPtr + 124, rimMatsPtr, true);
dv.setUint32(argsPtr + 128, 1, true);
dv.setUint32(argsPtr + 132, rimStudioPtr, true);
dv.setUint32(argsPtr + 136, 1, true);

stats.viewports.length = 0;
assert.equal(imp.frame(argsPtr), 1);

// Verify rimLens[0] bucketed to 64x64 with logical 44x32, and draw 0 page_extents patched for both slots.
assert.ok(gpu.rimLenses[0] !== undefined);
assert.equal(gpu.rimLenses[0].allocW, 64);
assert.equal(gpu.rimLenses[0].allocH, 64);
assert.equal(gpu.rimLenses[0].w, 44);
assert.equal(gpu.rimLenses[0].h, 32);
const rView = new DataView(gpu.uniforms.data.buffer);
assert.equal(rView.getFloat32(96, true), 160);
assert.equal(rView.getFloat32(100, true), 100);
assert.equal(rView.getFloat32(104, true), 44);
assert.equal(rView.getFloat32(108, true), 32);
assert.ok(Math.abs(rView.getFloat32(6 * 256 + 8, true) - 44 / 64) < 1e-6);
assert.ok(Math.abs(rView.getFloat32(6 * 256 + 12, true) - 32 / 64) < 1e-6);
assert.ok(Math.abs(rView.getFloat32(7 * 256 + 20, true) - 1 / 64) < 1e-6);

// Verify 5 lens passes: body copy (160x100) + rim downH (44x180) + rim downV/blurX/blurY (44x32).
assert.equal(stats.viewports.length, 5);
assert.deepEqual(stats.viewports[0], [0, 0, 160, 100, 0, 1]);
assert.deepEqual(stats.viewports[1], [0, 0, 44, 180, 0, 1]);
assert.deepEqual(stats.viewports[2], [0, 0, 44, 32, 0, 1]);
assert.deepEqual(stats.viewports[3], [0, 0, 44, 32, 0, 1]);
assert.deepEqual(stats.viewports[4], [0, 0, 44, 32, 0, 1]);

// Jittering rim size inside 64x64 reuses rimLens[0] with zero texture allocations.
const rimTexBefore = stats.texturesCreated;
dv.setUint32(rimTakesPtr + 24, 48, true);
dv.setUint32(rimTakesPtr + 28, 36, true);
assert.equal(imp.frame(argsPtr), 1);
assert.equal(stats.texturesCreated, rimTexBefore);
assert.equal(gpu.rimLenses[0].w, 48);
assert.equal(gpu.rimLenses[0].h, 36);

// Disabling TAKE_HAS_RIM drops rimLens[0] and reclaims its textures.
const rimDestBefore = stats.texturesDestroyed;
dv.setUint32(rimTakesPtr + 20, TAKE_COPY_ONLY, true);
assert.equal(imp.frame(argsPtr), 1);
assert.equal(gpu.rimLenses[0], undefined);
assert.equal(stats.texturesDestroyed, rimDestBefore + 2);

// 5. Screen-space backdrop compose prelude: COMPOSE_STEP, scissor area, scratchClear, lazy target.scratch, TAKE_SCRATCH.
const COMPOSE_STEP = 0x40000000;
const TAKE_SCRATCH = 16;
const compDrawsPtr = 45056;
const compUniformsPtr = 49152;
const compTakesPtr = 53248;
const compStepsPtr = 53504;
const compAreasPtr = 53760;

// Draw 0 (flat member draw in compose block), Draw 1 (lens draw in main pass).
dv.setUint32(compDrawsPtr + 0, 0, true);
dv.setUint32(compDrawsPtr + 4, 1, true);
dv.setUint32(compDrawsPtr + 8, 0, true);
for (let k = 0; k < 16; k++) dv.setUint32(compDrawsPtr + 12 + 4 * k, NO_SLOT, true);

dv.setUint32(compDrawsPtr + 76 + 0, 1, true);
dv.setUint32(compDrawsPtr + 76 + 4, 1, true);
dv.setUint32(compDrawsPtr + 76 + 8, 3, true);
for (let k = 0; k < 16; k++) dv.setUint32(compDrawsPtr + 76 + 12 + 4 * k, k === 0 ? LENS_BASE + 0 : NO_SLOT, true);

// Take 0: scratch copy-only take (uniform block 2), Take 1: main copy-only take (uniform block 5).
dv.setUint32(compTakesPtr + 0, 0, true);
dv.setUint32(compTakesPtr + 4, 120, true);
dv.setUint32(compTakesPtr + 8, 80, true);
dv.setUint32(compTakesPtr + 12, 2, true);
dv.setUint32(compTakesPtr + 16, 70, true);
dv.setUint32(compTakesPtr + 20, TAKE_COPY_ONLY | TAKE_SCRATCH, true);
dv.setUint32(compTakesPtr + 24, 0, true);
dv.setUint32(compTakesPtr + 28, 0, true);

dv.setUint32(compTakesPtr + 32 + 0, 1, true);
dv.setUint32(compTakesPtr + 32 + 4, 80, true);
dv.setUint32(compTakesPtr + 32 + 8, 60, true);
dv.setUint32(compTakesPtr + 32 + 12, 5, true);
dv.setUint32(compTakesPtr + 32 + 16, 71, true);
dv.setUint32(compTakesPtr + 32 + 20, TAKE_COPY_ONLY, true);
dv.setUint32(compTakesPtr + 32 + 24, 0, true);
dv.setUint32(compTakesPtr + 32 + 28, 0, true);

new Uint8Array(mem.buffer, compUniformsPtr, 8 * 256).fill(0);
dv.setInt32(compAreasPtr + 0, 16, true);
dv.setInt32(compAreasPtr + 4, 24, true);
dv.setInt32(compAreasPtr + 8, 140, true);
dv.setInt32(compAreasPtr + 12, 96, true);

// Prelude steps [0..2]: COMPOSE_STEP|0, draw 0, TAKE_STEP|0. Main steps [3..4]: TAKE_STEP|1, draw 1.
dv.setUint32(compStepsPtr + 0, COMPOSE_STEP | 0, true);
dv.setUint32(compStepsPtr + 4, 0, true);
dv.setUint32(compStepsPtr + 8, 0x80000000 | 0, true);
dv.setUint32(compStepsPtr + 12, 0x80000000 | 1, true);
dv.setUint32(compStepsPtr + 16, 1, true);

dv.setUint32(argsPtr + 16, 2, true); // instance_count
dv.setUint32(argsPtr + 20, compDrawsPtr, true);
dv.setUint32(argsPtr + 24, compUniformsPtr, true);
dv.setUint32(argsPtr + 28, 2, true); // draw_count
dv.setFloat32(argsPtr + 32, 0.9, true); // clear.r
dv.setFloat32(argsPtr + 36, 0.1, true); // clear.g
dv.setFloat32(argsPtr + 40, 0.1, true); // clear.b
dv.setFloat32(argsPtr + 44, 1.0, true); // clear.a
dv.setUint32(argsPtr + 104, compStepsPtr, true);
dv.setUint32(argsPtr + 108, 5, true); // step_count
dv.setUint32(argsPtr + 112, compTakesPtr, true);
dv.setUint32(argsPtr + 116, 2, true); // take_count
dv.setUint32(argsPtr + 136, 0, true); // has_materials = 0
dv.setUint32(argsPtr + 148, 3, true); // compose_steps = 3
dv.setUint32(argsPtr + 152, compAreasPtr, true); // compose_areas
dv.setFloat32(argsPtr + 156, 0.1, true); // scratch_clear.r
dv.setFloat32(argsPtr + 160, 0.2, true); // scratch_clear.g
dv.setFloat32(argsPtr + 164, 0.8, true); // scratch_clear.b
dv.setFloat32(argsPtr + 168, 1.0, true); // scratch_clear.a

const tgt = gpu.targets.get(1);
assert.equal(tgt.scratch, null);
// First warm lens[0]/lens[1] sizes without compose steps so memory delta isolates tgt.scratch exactly.
dv.setUint32(argsPtr + 104, compStepsPtr + 8, true);
dv.setUint32(argsPtr + 108, 3, true);
dv.setUint32(argsPtr + 148, 0, true);
assert.equal(imp.frame(argsPtr), 1);
assert.equal(tgt.scratch, null);
const memBeforeScratch = imp.memory();
dv.setUint32(argsPtr + 104, compStepsPtr, true);
dv.setUint32(argsPtr + 108, 5, true);
dv.setUint32(argsPtr + 148, 3, true); // compose_steps = 3
stats.passes.length = 0;
stats.scissors.length = 0;
stats.lensSources.length = 0;
assert.equal(imp.frame(argsPtr), 1);

assert.ok(tgt.scratch !== null);
assert.deepEqual(tgt.scratch.size, [400, 300]);
assert.equal(imp.memory(), memBeforeScratch + 400 * 300 * 4);
// Pass 0 is compose pass into scratch with scratchClear and scissor [16, 24, 140, 96].
assert.equal(stats.passes[0].viewTexId, tgt.scratch.id);
assert.equal(stats.passes[0].loadOp, "clear");
assert.ok(Math.abs(stats.passes[0].clearValue.b - 0.8) < 1e-6);
assert.deepEqual(stats.scissors[0], [16, 24, 140, 96]);
// First take sampled tgt.scratch, second take sampled tgt.texture!
assert.equal(stats.lensSources[0], tgt.scratch.id);
assert.equal(stats.lensSources[1], tgt.texture.id);
// Reuse scratch across frames without reallocation; destroy scratch on target resize.
const scratchTexId = tgt.scratch.id;
assert.equal(imp.frame(argsPtr), 1);
assert.equal(gpu.targets.get(1).scratch.id, scratchTexId);
const destBeforeResize = stats.texturesDestroyed;
assert.equal(imp.target(1, 320, 240), 1);
assert.equal(stats.texturesDestroyed, destBeforeResize + 2); // destroyed both old target & old scratch
assert.equal(gpu.targets.get(1).scratch, null);

imp.destroy();

// 5. No-lens max_side, long-adapter cache_id uniqueness, untimed queue completion, and 9-frame eviction.
globalThis.GPUMapMode = { READ: 1 };
const readCString = (buf, at) => {
  const bytes = new Uint8Array(buf, at);
  const end = bytes.indexOf(0);
  return new TextDecoder().decode(bytes.subarray(0, end < 0 ? 0 : end));
};

// 5a. No-lens backend still reports actual maxTextureDimension2D via max_side.
{
  const { device: dNoLens } = makeMockDevice(4096);
  const gNoLens = await UmberWebGPU.create(dNoLens, "// shapes");
  const m = new WebAssembly.Memory({ initial: 2 });
  gNoLens.bind({ exports: { memory: m } });
  const i = gNoLens.imports();
  assert.equal(i.open(0, 64, 64, 256), 1);
  assert.equal(i.lenses(320, 256), 0);
  assert.equal(i.max_side(), 4096);
  i.destroy();
}

// 5b. Long identical vendor prefix + distinct device names produce distinct cache_ids, as do shifted field splits.
{
  const longVendor = "v".repeat(240);
  const cacheIdFor = async (adapterInfo) => {
    const { device: d } = makeMockDevice(4096);
    const g = await UmberWebGPU.create(d, "// shapes", { adapterInfo });
    const m = new WebAssembly.Memory({ initial: 2 });
    g.bind({ exports: { memory: m } });
    const i = g.imports();
    assert.equal(i.open(0, 64, 64, 256), 1);
    i.cache_id(512, 256);
    const id = readCString(m.buffer, 512);
    i.destroy();
    assert.ok(id.length > 0 && id.length < 256 && !/\s/.test(id));
    return id;
  };
  const idA = await cacheIdFor({ vendor: longVendor, device: "A" });
  const idB = await cacheIdFor({ vendor: longVendor, device: "B" });
  const idA2 = await cacheIdFor({ vendor: longVendor, device: "A" });
  assert.equal(idA, idA2);
  assert.notEqual(idA, idB);
  const idSplit1 = await cacheIdFor({ vendor: "ab", device: "" });
  const idSplit2 = await cacheIdFor({ vendor: "a", device: "b" });
  assert.notEqual(idSplit1, idSplit2);
}

// 5c. Untimed submission reports PENDING (0) until queue.onSubmittedWorkDone resolves, then COMPLETE (1).
{
  const { device: dUntimed } = makeMockDevice(4096);
  let workDone = false;
  const waiters = [];
  dUntimed.queue.onSubmittedWorkDone = () => (workDone ? Promise.resolve() : new Promise((r) => waiters.push(r)));
  const gUntimed = await UmberWebGPU.create(dUntimed, "// shapes");
  const m = new WebAssembly.Memory({ initial: 80 });
  gUntimed.bind({ exports: { memory: m } });
  const i = gUntimed.imports();
  assert.equal(i.open(0, 64, 64, 256), 1);
  assert.equal(i.target(1, 32, 32), 1);
  const v = new DataView(m.buffer);
  const aPtr = 17408;
  new Uint8Array(m.buffer, aPtr, 256).fill(0);
  v.setUint32(aPtr + 0, 1, true); // target
  v.setUint32(aPtr + 4, 32, true); // width
  v.setUint32(aPtr + 8, 32, true); // height
  v.setUint32(aPtr + 48, 1 << 20, true); // atlas
  v.setFloat64(aPtr + 72, 0, true); // frame 0
  assert.equal(i.frame(aPtr), 1);
  assert.equal(i.frame_status(0), 0); // PENDING before queue settles
  workDone = true;
  while (waiters.length > 0) waiters.shift()();
  await gUntimed.settle();
  assert.equal(i.frame_status(0), 1); // COMPLETE after queue settles
  assert.equal(i.frame_status(999), -1); // unknown frame -> EXPIRED
  i.destroy();
}

// 5d. Nine timed submissions evict oldest (frame 0 -> -1 EXPIRED) while newest (frame 8 -> 1 COMPLETE + timestamps).
{
  const { device: dTimed } = makeMockDevice(4096);
  dTimed.createQuerySet = () => ({ destroy() {} });
  const origCreateBuffer = dTimed.createBuffer.bind(dTimed);
  dTimed.createBuffer = (desc) => {
    const b = origCreateBuffer(desc);
    b.mapAsync = async () => {};
    b.getMappedRange = () => {
      const ab = new ArrayBuffer(desc.size);
      const u64 = new BigUint64Array(ab);
      for (let k = 0; k < u64.length; k += 2) {
        u64[k] = BigInt(1000 * (k + 1));
        u64[k + 1] = BigInt(1000 * (k + 2));
      }
      return ab;
    };
    return b;
  };
  const origCreateEncoder = dTimed.createCommandEncoder.bind(dTimed);
  dTimed.createCommandEncoder = () => {
    const enc = origCreateEncoder();
    enc.resolveQuerySet = () => {};
    enc.copyBufferToBuffer = () => {};
    return enc;
  };
  const gTimed = await UmberWebGPU.create(dTimed, "// shapes", { timestamps: true });
  const m = new WebAssembly.Memory({ initial: 80 });
  gTimed.bind({ exports: { memory: m } });
  const i = gTimed.imports();
  assert.equal(i.open(0, 64, 64, 256), 1);
  assert.equal(i.target(1, 32, 32), 1);
  const v = new DataView(m.buffer);
  const aPtr = 17408;
  new Uint8Array(m.buffer, aPtr, 256).fill(0);
  v.setUint32(aPtr + 0, 1, true);
  v.setUint32(aPtr + 4, 32, true);
  v.setUint32(aPtr + 8, 32, true);
  v.setUint32(aPtr + 48, 1 << 20, true);
  for (let f = 0; f < 9; f++) {
    v.setFloat64(aPtr + 72, f, true);
    assert.equal(i.frame(aPtr), 1);
  }
  await gTimed.settle();
  assert.equal(i.frame_status(0), -1); // evicted -> EXPIRED
  assert.equal(i.frame_status(1), 1);
  assert.equal(i.frame_status(8), 1);
  assert.ok(i.times(8, 20480, 4) >= 1);
  i.destroy();
}

console.log("witness webgpu_lens_and_sparse_atlas: jitter_recreates=0 jitter_bg_invalidations=0 separable_downMid=64x256 rim_soft=5pass atlas_writes=2 (724B) compose_scratch=OK poll_limits_cache=OK");
