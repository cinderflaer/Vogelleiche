/**
 * Modular 1:1 WebGPU adaptive octree engine ported from 3merillon/mote (MIT License).
 * Pipeline: choose -> emit -> cut -> hull -> behind(shrink/pick/finish) -> splat -> wide -> ties -> shade -> filter -> present
 *
 * Uses strict WGSL 1.0, default 32-bit nearest32 atomics + ties, <=16 KB workgroup storage,
 * and zero required WebGPU extension flags so it compiles on every WebGPU 1.0 adapter.
 */
import { Records, structLayout } from "./layout.js";
import { MOTE_ALL_SHADERS } from "./shaders.js";

const UNIT_STEP = 1.0 / 256.0;
const CHUNK = 64;
const WORK_BYTES = 48;
const WIDE_BYTES = 16;
const METER_BYTES = 8;
const MOST_WIDE = 65536;
const MOST_TIES = 65536;
const MOST_BLOCKS = 262144;
const MOST_SPLITS = 128;
const MOST_KIDS = MOST_SPLITS * 8;
const CONTROL_HEADER_BYTES = 48 + 64 * 4;
const ORDERS_BYTES = 64;
const SIGHT_START = 64;

/** Flags matching shaders.js */
export const MOTE_ENGINE_FLAGS = Object.freeze({
  DRAW_EVERY_PAGE: 1,
  DRAW_EVERY_SPLAT: 2,
  SHOW_PAGES: 4,
  MAGENTA_SKY: 8,
  NO_CLOSING: 16,
  NO_FILTER: 32,
  NO_SLIDING: 64,
  NO_SHADOWS: 512,
  TWELVE_BANDS: 2048,
});

/**
 * Compile a WGSL shader module and fail fast with exact error messages from getCompilationInfo().
 */
async function compileCheckedModule(device, label, code) {
  const mod = device.createShaderModule({ label, code });
  if (typeof mod.getCompilationInfo === "function") {
    const info = await mod.getCompilationInfo();
    const errs = info.messages.filter((m) => m.type === "error");
    if (errs.length > 0) {
      throw new Error(
        `WGSL ${label}: ` + errs.map((m) => `L${m.lineNum}:${m.linePos} ${m.message}`).join("; ")
      );
    }
  }
  return mod;
}

function makeBindGroup(device, pipeline, resources) {
  const entries = [];
  for (let binding = 0; binding < resources.length; binding++) {
    const r = resources[binding];
    if (r === null || r === undefined) continue;
    entries.push({ binding, resource: r instanceof GPUBuffer ? { buffer: r } : r });
  }
  return device.createBindGroup({ layout: pipeline.getBindGroupLayout(0), entries });
}

function chooseRoom(limits) {
  const maxBuf = Math.min(limits.maxStorageBufferBindingSize || 134217728, limits.maxBufferSize || 268435456);
  // 2048 families (16384 nodes, 16384 chunks = 1.05M splats) fits in ~36 MB VRAM; scale down if adapter is tight.
  if (maxBuf >= 32 * 1024 * 1024) {
    return { families: 2048, chunks: 16384 };
  }
  if (maxBuf >= 16 * 1024 * 1024) {
    return { families: 1024, chunks: 8192 };
  }
  return { families: 512, chunks: 4096 };
}

export class MoteWebGpuEngine {
  /**
   * @param {GPUDevice} device
   * @param {GPUTextureFormat} format
   */
  constructor(device, format) {
    this.device = device;
    this.format = format;
    this.room = chooseRoom(device.limits || {});
    this.nodeCount = this.room.families * 8;
    this.splatCap = this.room.chunks * CHUNK;
    this.frameLayout = structLayout(MOTE_ALL_SHADERS.common, "Frame");
    this.pageSize = structLayout(MOTE_ALL_SHADERS.common, "Page").size;
    this.nodeSize = structLayout(MOTE_ALL_SHADERS.common, "Node").size;
    this.jobSize = structLayout(MOTE_ALL_SHADERS.common, "Job").size;
    this.frameRec = new Records(this.frameLayout, 1);

    this.width = 0;
    this.height = 0;
    this.sceneMode = 0; // 0 = MoteWorld (field.wgsl planet), 1 = CalderaArch
    this.started = false;
    this.turn = 0;
    this.clock = SIGHT_START;
    this.beganMs = performance.now();
    this.disposed = false;
    this.ready = false;

    this.programs = null;
    this.groups = null;
    this.presentBg = null;
    this.buffers = {};
    this.textures = {};
  }

  async prepare() {
    if (this.ready) return;
    const { device, format } = this;
    const hasErrScope = typeof device.pushErrorScope === "function" && typeof device.popErrorScope === "function";
    if (hasErrScope) {
      device.pushErrorScope("out-of-memory");
      device.pushErrorScope("validation");
    }

    try {
      const { families, chunks } = this.room;

      const [mEmpty, mChoose, mEmit, mCut, mHull, mBehind, mSplat, mWide, mTies, mShade, mFilter, mPresent] =
        await Promise.all([
          compileCheckedModule(device, "mote/empty", MOTE_ALL_SHADERS.empty),
          compileCheckedModule(device, "mote/choose", MOTE_ALL_SHADERS.choose),
          compileCheckedModule(device, "mote/emit", MOTE_ALL_SHADERS.emit),
          compileCheckedModule(device, "mote/cut", MOTE_ALL_SHADERS.cut),
          compileCheckedModule(device, "mote/hull", MOTE_ALL_SHADERS.hull),
          compileCheckedModule(device, "mote/behind", MOTE_ALL_SHADERS.behind),
          compileCheckedModule(device, "mote/splat", MOTE_ALL_SHADERS.splat),
          compileCheckedModule(device, "mote/wide", MOTE_ALL_SHADERS.wide),
          compileCheckedModule(device, "mote/ties", MOTE_ALL_SHADERS.ties),
          compileCheckedModule(device, "mote/shade", MOTE_ALL_SHADERS.shade),
          compileCheckedModule(device, "mote/filter", MOTE_ALL_SHADERS.filter),
          compileCheckedModule(device, "mote/present", MOTE_ALL_SHADERS.present),
        ]);

      const chooseBgl = device.createBindGroupLayout({
        label: "mote/choose-bgl",
        entries: Array.from({ length: 8 }, (_, binding) => ({
          binding,
          visibility: GPUShaderStage.COMPUTE,
          buffer: { type: binding === 0 ? "uniform" : "storage" },
        })),
      });
      const chooseLayout = device.createPipelineLayout({ label: "mote/choose-pl", bindGroupLayouts: [chooseBgl] });

      const comp = (label, module, entryPoint, extra = {}) =>
        device.createComputePipelineAsync({
          label,
          layout: extra.layout || "auto",
          compute: { module, entryPoint, constants: extra.constants },
        });

      const [
        empty, init, choose, govern, retire, accept, order, commit,
        emitCells, emitSplats, cut, cutFinish, hull, shrink, pick, picked,
        splat, wide, ties, shade, filter, present,
      ] = await Promise.all([
        comp("mote/empty", mEmpty, "main"),
        comp("mote/init", mChoose, "init", { layout: chooseLayout, constants: { FAMILIES: families, CHUNKS: chunks } }),
        comp("mote/choose", mChoose, "choose", { layout: chooseLayout }),
        comp("mote/govern", mChoose, "govern", { layout: chooseLayout, constants: { FAMILIES: families, CHUNKS: chunks, MOST_SPLITS } }),
        comp("mote/retire", mChoose, "retire", { layout: chooseLayout, constants: { FAMILIES: families } }),
        comp("mote/accept", mChoose, "accept", { layout: chooseLayout, constants: { MOST_KIDS, MOST_SPLITS } }),
        comp("mote/order", mChoose, "order", { layout: chooseLayout, constants: { MOST_KIDS } }),
        comp("mote/commit", mChoose, "commit", { layout: chooseLayout }),
        comp("mote/emit.cells", mEmit, "cells", { constants: { FAMILIES: families } }),
        comp("mote/emit.splats", mEmit, "splats"),
        comp("mote/cut", mCut, "main"),
        comp("mote/cut.finish", mCut, "finish"),
        device.createRenderPipelineAsync({
          label: "mote/hull",
          layout: "auto",
          vertex: { module: mHull, entryPoint: "corner" },
          depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "greater" },
        }),
        comp("mote/behind.shrink", mBehind, "shrink"),
        comp("mote/behind.pick", mBehind, "pick"),
        comp("mote/behind.finish", mBehind, "finish"),
        comp("mote/splat", mSplat, "main"),
        device.createRenderPipelineAsync({
          label: "mote/wide",
          layout: "auto",
          vertex: { module: mWide, entryPoint: "corner" },
          fragment: { module: mWide, entryPoint: "show", targets: [] },
          depthStencil: { format: "depth32float", depthWriteEnabled: false, depthCompare: "always" },
        }),
        comp("mote/ties", mTies, "main"),
        comp("mote/shade", mShade, "main"),
        comp("mote/filter", mFilter, "main"),
        device.createRenderPipelineAsync({
          label: "mote/present",
          layout: "auto",
          vertex: { module: mPresent, entryPoint: "corner" },
          fragment: { module: mPresent, entryPoint: "show", targets: [{ format }] },
        }),
      ]);

      this.programs = {
        chooseBgl, empty, init, choose, govern, retire, accept, order, commit,
        emitCells, emitSplats, cut, cutFinish, hull, shrink, pick, picked,
        splat, wide, ties, shade, filter, present,
      };

      const { STORAGE, COPY_DST, COPY_SRC, INDIRECT, UNIFORM } = GPUBufferUsage;
      const own = (label, size, usage) => device.createBuffer({ label, size: Math.max(16, size), usage });

      this.buffers = {
        uniform: own("mote/frame", this.frameLayout.size, UNIFORM | COPY_DST),
        nodes: own("mote/nodes", this.nodeCount * this.nodeSize, STORAGE | COPY_DST),
        plans: own("mote/plans", ORDERS_BYTES + this.nodeCount * 4, STORAGE | INDIRECT | COPY_DST),
        control: own("mote/control", CONTROL_HEADER_BYTES + (families + chunks) * 4, STORAGE | COPY_DST | COPY_SRC),
        pages: own("mote/pages", this.nodeCount * this.pageSize, STORAGE | COPY_DST),
        table: own("mote/table", chunks * 4 + this.nodeCount * 32 + this.nodeCount * 8, STORAGE | COPY_DST),
        jobs: own("mote/jobs", MOST_KIDS * this.jobSize, STORAGE | COPY_DST),
        sight: own("mote/sight", this.nodeCount * 4, STORAGE | COPY_DST),
        queue: own("mote/queue", 16 + MOST_KIDS * 8, STORAGE | INDIRECT | COPY_DST),
        place: own("mote/place", this.splatCap * 8, STORAGE),
        look: own("mote/look", this.splatCap * 8, STORAGE),
        drawing: own("mote/drawing", WORK_BYTES + (this.nodeCount + chunks) * 8, STORAGE | INDIRECT | COPY_DST | COPY_SRC),
        inPicture: own("mote/inPicture", 16 + this.nodeCount * 8, STORAGE | INDIRECT | COPY_DST),
        blocks: own("mote/blocks", MOST_BLOCKS * 4, STORAGE),
        wide: own("mote/wide", WIDE_BYTES + MOST_WIDE * 4, STORAGE | INDIRECT | COPY_DST),
        noneWide: own("mote/noneWide", WIDE_BYTES, COPY_SRC | COPY_DST),
        ties: own("mote/ties", 16 + MOST_TIES * 16, STORAGE | COPY_DST),
        meter: own("mote/meter", METER_BYTES, STORAGE | COPY_DST | COPY_SRC),
      };
      device.queue.writeBuffer(this.buffers.noneWide, 0, new Uint32Array([6, 0, 0, 0]));
      device.queue.writeBuffer(this.buffers.queue, 0, new Uint32Array([0, 1, 1, 0]));

      this.sampler = device.createSampler({ magFilter: "linear", minFilter: "linear" });

      if (hasErrScope) {
        const valErr = await device.popErrorScope();
        const oomErr = await device.popErrorScope();
        if (valErr) throw new Error(`WebGPU validation: ${valErr.message}`);
        if (oomErr) throw new Error(`WebGPU OOM: ${oomErr.message}`);
      }
      this.ready = true;
    } catch (err) {
      if (hasErrScope) {
        await device.popErrorScope().catch(() => null);
        await device.popErrorScope().catch(() => null);
      }
      this.dispose();
      throw err;
    }
  }

  setMode(mode) {
    const next = mode === 1 ? 1 : 0;
    if (next !== this.sceneMode) {
      this.sceneMode = next;
      this.started = false;
      this.clock = SIGHT_START;
      this.turn = 0;
    }
  }

  resize(width, height) {
    const w = Math.max(64, width | 0);
    const h = Math.max(64, height | 0);
    if (this.width === w && this.height === h && this.textures.picture) return;
    this.width = w;
    this.height = h;
    const { device } = this;
    for (const t of Object.values(this.textures)) {
      if (t && typeof t.destroy === "function") t.destroy();
    }
    if (this.buffers.seen) this.buffers.seen.destroy();

    const { STORAGE_BINDING, TEXTURE_BINDING, RENDER_ATTACHMENT } = GPUTextureUsage;
    const ownTex = (label, format, usage, size = [w, h], mips = 1) =>
      device.createTexture({ label, size, format, usage, mipLevelCount: mips });

    this.buffers.seen = device.createBuffer({
      label: "mote/seen",
      size: Math.ceil((w * h) / 2) * 16,
      usage: GPUBufferUsage.STORAGE,
    });
    this.textures = {
      picture: ownTex("mote/picture", "rgba16float", STORAGE_BINDING | TEXTURE_BINDING),
      smoothed: ownTex("mote/smoothed", "rgba16float", STORAGE_BINDING | TEXTURE_BINDING),
      offsets: ownTex("mote/offsets", "rg32uint", STORAGE_BINDING | TEXTURE_BINDING),
      hullDepth: ownTex("mote/hullDepth", "depth32float", RENDER_ATTACHMENT | TEXTURE_BINDING),
      hullLeast: ownTex(
        "mote/hullLeast",
        "r32float",
        STORAGE_BINDING | TEXTURE_BINDING,
        [Math.max(1, Math.ceil(w / 64) * 8), Math.max(1, Math.ceil(h / 64) * 8)],
        4
      ),
    };
    this.groups = null;
    this.presentBg = null;
  }

  _buildGroups() {
    const { device, programs: p, buffers: b, textures: t } = this;
    const hullView = t.hullDepth.createView();
    const picView = t.picture.createView();
    const offView = t.offsets.createView();
    const smView = t.smoothed.createView();

    this.groups = {
      hullView,
      empty: makeBindGroup(device, p.empty, [b.seen]),
      choose: device.createBindGroup({
        layout: p.chooseBgl,
        entries: [b.uniform, b.nodes, b.plans, b.control, b.pages, b.table, b.jobs, b.sight].map(
          (buffer, binding) => ({ binding, resource: { buffer } })
        ),
      }),
      emitCells: makeBindGroup(device, p.emitCells, [
        b.uniform, b.jobs, b.pages, b.place, null, b.table, b.nodes, b.control, b.queue,
      ]),
      emitSplats: makeBindGroup(device, p.emitSplats, [
        b.uniform, b.jobs, null, b.place, b.look, null, null, null, b.queue,
      ]),
      cut: makeBindGroup(device, p.cut, [b.uniform, b.pages, b.drawing, b.blocks, b.nodes, b.table, b.inPicture]),
      cutFinish: makeBindGroup(device, p.cutFinish, [null, null, b.drawing, b.blocks, null, null, b.inPicture]),
      hull: makeBindGroup(device, p.hull, [b.uniform, b.pages, b.blocks]),
      shrink: makeBindGroup(device, p.shrink, [
        b.uniform,
        hullView,
        t.hullLeast.createView({ baseMipLevel: 0, mipLevelCount: 1 }),
        t.hullLeast.createView({ baseMipLevel: 1, mipLevelCount: 1 }),
        t.hullLeast.createView({ baseMipLevel: 2, mipLevelCount: 1 }),
        t.hullLeast.createView({ baseMipLevel: 3, mipLevelCount: 1 }),
      ]),
      pick: makeBindGroup(device, p.pick, [
        b.uniform, null, null, null, null, null, t.hullLeast.createView(), b.pages, b.inPicture, b.table, b.drawing,
      ]),
      picked: makeBindGroup(device, p.picked, [b.uniform, null, null, null, null, null, null, null, null, null, b.drawing]),
      splat: makeBindGroup(device, p.splat, [
        b.uniform, b.pages, b.drawing, b.place, b.look, b.seen, hullView, b.wide, b.ties,
      ]),
      wide: makeBindGroup(device, p.wide, [
        b.uniform, b.pages, b.drawing, b.table, b.place, b.look, b.wide, b.seen, hullView, b.ties,
      ]),
      ties: makeBindGroup(device, p.ties, [b.seen, b.ties]),
      shade: makeBindGroup(device, p.shade, [
        b.uniform, b.seen, b.look, picView, offView, b.pages, b.place, hullView, b.meter, b.drawing, b.table, b.sight,
      ]),
      filter: makeBindGroup(device, p.filter, [b.uniform, picView, offView, smView]),
    };
    this.presentBg = makeBindGroup(device, p.present, [smView, this.sampler, b.uniform]);
  }

  /**
   * Run one full adaptive octree frame directly on the GPU.
   * @param {object} view - { eye, right, up, ahead, focal, sun, flags, exposure, haze, bounce, skyZen, skyHor, deep }
   * @param {GPUTextureView} targetView
   */
  frame(view, targetView) {
    if (this.disposed || !this.ready) return { draws: 0, tris: 0 };
    const { device, programs: p, buffers: b, frameRec: r } = this;
    if (!this.groups) this._buildGroups();
    const g = this.groups;
    this.turn++;
    this.clock++;

    const whole = [
      Math.max(-2e9, Math.min(2e9, Math.floor(view.eye[0] / UNIT_STEP))),
      Math.max(-2e9, Math.min(2e9, Math.floor(view.eye[1] / UNIT_STEP))),
      Math.max(-2e9, Math.min(2e9, Math.floor(view.eye[2] / UNIT_STEP))),
    ];
    const rest = [
      view.eye[0] - whole[0] * UNIT_STEP,
      view.eye[1] - whole[1] * UNIT_STEP,
      view.eye[2] - whole[2] * UNIT_STEP,
    ];
    r.set("eye_at", whole);
    r.set("focal", view.focal);
    r.set("eye_rest", rest);
    r.set("unit", UNIT_STEP);
    r.set("right", view.right);
    r.set("width", this.width);
    r.set("up", view.up);
    r.set("height", this.height);
    r.set("ahead", view.ahead);
    r.set("near", 0.05);
    r.set("sun", view.sun);
    r.set("radius", 1.15);
    r.set("spacing", 1.0);
    r.set("widest", 96.0);
    r.set("pages", this.nodeCount);
    r.set("flags", view.flags || 0);
    r.set("middle", this.sceneMode === 0 ? [-view.eye[0], -view.eye[1], -view.eye[2]] : [0, -1e7, 0]);
    r.set("deep", view.deep || 1.0);
    r.set("soon", [0, 0, 0]);
    r.set("blend", 0.42);
    r.set("soon_ahead", view.ahead);
    r.set("detail", this.sceneMode === 0 ? 1.8 : 1.5);
    r.set("time", (performance.now() - this.beganMs) * 0.001);
    r.set("turn", this.turn);
    r.set("clock", this.clock);
    r.set("budget", this.started ? 48 : MOST_SPLITS);
    r.set("haze", view.haze ?? 1.0);
    r.set("exposure", view.exposure ?? 1.0);
    r.set("bounce", view.bounce ?? 1.0);
    r.set("chunks", this.room.chunks);
    r.set("shift", [0, 0]);
    r.set("scene_mode", this.sceneMode);
    r.set("sky_zen_r", view.skyZen ? view.skyZen[0] : 0.04);
    r.set("sky_zen_g", view.skyZen ? view.skyZen[1] : 0.08);
    r.set("sky_zen_b", view.skyZen ? view.skyZen[2] : 0.24);
    r.set("sky_hor_r", view.skyHor ? view.skyHor[0] : 0.96);
    r.set("sky_hor_g", view.skyHor ? view.skyHor[1] : 0.48);
    r.set("sky_hor_b", view.skyHor ? view.skyHor[2] : 0.18);
    r.set("max_level", this.sceneMode === 0 ? 22 : 8);
    device.queue.writeBuffer(b.uniform, 0, r.bytes);

    const enc = device.createCommandEncoder({ label: "mote/frame" });

    // 1. Adaptive octree refinement: init (frame 0) or choose -> govern -> retire -> accept -> order.
    const cpChoose = enc.beginComputePass({ label: "mote/choose" });
    cpChoose.setBindGroup(0, g.choose);
    const wideWg = Math.ceil(this.nodeCount / 64);
    if (!this.started) {
      cpChoose.setPipeline(p.init);
      cpChoose.dispatchWorkgroups(Math.ceil(Math.max(this.room.families, this.room.chunks, this.nodeCount) / 64));
      this.started = true;
    } else {
      cpChoose.setPipeline(p.choose);
      cpChoose.dispatchWorkgroups(wideWg);
      cpChoose.setPipeline(p.govern);
      cpChoose.dispatchWorkgroups(1);
      cpChoose.setPipeline(p.retire);
      cpChoose.dispatchWorkgroups(wideWg);
      cpChoose.setPipeline(p.accept);
      cpChoose.dispatchWorkgroups(wideWg);
    }
    cpChoose.setPipeline(p.order);
    cpChoose.dispatchWorkgroups(1);
    cpChoose.end();

    // 2. Emit procedural density bricks into splats + 4x4x4 solid hull masks.
    // Clear queue.x (0..4) and queue.count (12..16) only, preserving queue.y=1, queue.z=1.
    enc.clearBuffer(b.queue, 0, 4);
    enc.clearBuffer(b.queue, 12, 4);
    const cpEmit = enc.beginComputePass({ label: "mote/emit" });
    cpEmit.setPipeline(p.emitCells);
    cpEmit.setBindGroup(0, g.emitCells);
    cpEmit.dispatchWorkgroupsIndirect(b.plans, 0);
    cpEmit.setPipeline(p.emitSplats);
    cpEmit.setBindGroup(0, g.emitSplats);
    cpEmit.dispatchWorkgroupsIndirect(b.queue, 0);
    cpEmit.end();

    // 3. Commit new octree open/kin flags.
    const cpCommit = enc.beginComputePass({ label: "mote/commit" });
    cpCommit.setPipeline(p.commit);
    cpCommit.setBindGroup(0, g.choose);
    cpCommit.dispatchWorkgroups(Math.ceil(this.room.families / 64));
    cpCommit.end();

    // 4. Clear seen buffer + cut visible pages + build solid hull cube list.
    enc.clearBuffer(b.meter);
    enc.clearBuffer(b.drawing, 0, WORK_BYTES);
    enc.copyBufferToBuffer(b.noneWide, 0, b.wide, 0, WIDE_BYTES);
    enc.clearBuffer(b.ties, 0, 4);

    const cpCut = enc.beginComputePass({ label: "mote/cut" });
    cpCut.setPipeline(p.empty);
    cpCut.setBindGroup(0, g.empty);
    cpCut.dispatchWorkgroups(256, Math.max(1, Math.ceil((this.width * this.height) / (2 * 64 * 256))));
    cpCut.setPipeline(p.cut);
    cpCut.setBindGroup(0, g.cut);
    cpCut.dispatchWorkgroups(wideWg);
    cpCut.setPipeline(p.cutFinish);
    cpCut.setBindGroup(0, g.cutFinish);
    cpCut.dispatchWorkgroups(1);
    cpCut.end();

    // 5. Render interior solid hull cubes (reversed-Z depth only).
    const rpHull = enc.beginRenderPass({
      label: "mote/hull",
      colorAttachments: [],
      depthStencilAttachment: {
        view: g.hullView,
        depthClearValue: 0,
        depthLoadOp: "clear",
        depthStoreOp: "store",
      },
    });
    rpHull.setPipeline(p.hull);
    rpHull.setBindGroup(0, g.hull);
    rpHull.drawIndirect(b.drawing, 24);
    rpHull.end();

    // 6. Hi-Z occlusion culling (shrink -> pick -> finish) + nearest32 compute splat rasterization.
    const cpSplat = enc.beginComputePass({ label: "mote/splat" });
    cpSplat.setPipeline(p.shrink);
    cpSplat.setBindGroup(0, g.shrink);
    cpSplat.dispatchWorkgroups(Math.ceil(this.width / 64), Math.ceil(this.height / 64));
    cpSplat.setPipeline(p.pick);
    cpSplat.setBindGroup(0, g.pick);
    cpSplat.dispatchWorkgroupsIndirect(b.inPicture, 0);
    cpSplat.setPipeline(p.picked);
    cpSplat.setBindGroup(0, g.picked);
    cpSplat.dispatchWorkgroups(1);
    cpSplat.setPipeline(p.splat);
    cpSplat.setBindGroup(0, g.splat);
    cpSplat.dispatchWorkgroupsIndirect(b.drawing, 0);
    cpSplat.end();

    // 7. Hardware triangle rasterizer for wide / near-plane splats.
    const rpWide = enc.beginRenderPass({
      label: "mote/wide",
      colorAttachments: [],
      depthStencilAttachment: { view: g.hullView, depthReadOnly: true },
    });
    rpWide.setPipeline(p.wide);
    rpWide.setBindGroup(0, g.wide);
    rpWide.drawIndirect(b.wide, 0);
    rpWide.end();

    // 8. Deterministic tie-break -> gap-close & shade -> plane-fitting bilateral filter.
    const tilesX = Math.ceil(this.width / 8);
    const tilesY = Math.ceil(this.height / 8);
    const cpPost = enc.beginComputePass({ label: "mote/shade-filter" });
    cpPost.setPipeline(p.ties);
    cpPost.setBindGroup(0, g.ties);
    cpPost.dispatchWorkgroups(Math.ceil(MOST_TIES / 64));
    cpPost.setPipeline(p.shade);
    cpPost.setBindGroup(0, g.shade);
    cpPost.dispatchWorkgroups(tilesX, tilesY);
    cpPost.setPipeline(p.filter);
    cpPost.setBindGroup(0, g.filter);
    cpPost.dispatchWorkgroups(tilesX, tilesY);
    cpPost.end();

    // 9. AgX tone-mapped present pass.
    const rpPres = enc.beginRenderPass({
      label: "mote/present",
      colorAttachments: [{ view: targetView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }],
    });
    rpPres.setPipeline(p.present);
    rpPres.setBindGroup(0, this.presentBg);
    rpPres.draw(3);
    rpPres.end();

    device.queue.submit([enc.finish()]);
    return { draws: 11, tris: this.splatCap };
  }

  dispose() {
    this.disposed = true;
    this.ready = false;
    for (const buf of Object.values(this.buffers)) {
      if (buf && typeof buf.destroy === "function") buf.destroy();
    }
    for (const tex of Object.values(this.textures)) {
      if (tex && typeof tex.destroy === "function") tex.destroy();
    }
    this.buffers = {};
    this.textures = {};
    this.groups = null;
    this.presentBg = null;
  }
}
