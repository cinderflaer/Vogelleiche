/**
 * WGSL struct layout inspector & typed-array record packer.
 * Ported from 3merillon/mote src/gpu/layout.ts (MIT License).
 * Reads struct definitions straight from WGSL source so host/shader offsets never drift.
 */

const WGSL_TYPES = Object.freeze({
  f32: { size: 4, align: 4, whole: false },
  i32: { size: 4, align: 4, whole: true, signed: true },
  u32: { size: 4, align: 4, whole: true },
  "atomic<u32>": { size: 4, align: 4, whole: true },
  "atomic<i32>": { size: 4, align: 4, whole: true, signed: true },
  vec2f: { size: 8, align: 8, whole: false },
  "vec2<f32>": { size: 8, align: 8, whole: false },
  vec2u: { size: 8, align: 8, whole: true },
  "vec2<u32>": { size: 8, align: 8, whole: true },
  vec2i: { size: 8, align: 8, whole: true, signed: true },
  "vec2<i32>": { size: 8, align: 8, whole: true, signed: true },
  vec3f: { size: 12, align: 16, whole: false },
  "vec3<f32>": { size: 12, align: 16, whole: false },
  vec3u: { size: 12, align: 16, whole: true },
  "vec3<u32>": { size: 12, align: 16, whole: true },
  vec3i: { size: 12, align: 16, whole: true, signed: true },
  "vec3<i32>": { size: 12, align: 16, whole: true, signed: true },
  vec4f: { size: 16, align: 16, whole: false },
  "vec4<f32>": { size: 16, align: 16, whole: false },
  vec4u: { size: 16, align: 16, whole: true },
  "vec4<u32>": { size: 16, align: 16, whole: true },
  vec4i: { size: 16, align: 16, whole: true, signed: true },
  "vec4<i32>": { size: 16, align: 16, whole: true, signed: true },
});

const alignUp = (value, align) => Math.ceil(value / align) * align;

/**
 * Parse a flat WGSL struct definition and compute WGSL-spec field offsets and total stride.
 * @param {string} wgsl
 * @param {string} name
 */
export function structLayout(wgsl, name) {
  const m = new RegExp(`struct\\s+${name}\\s*\\{([^}]*)\\}`).exec(wgsl);
  if (!m) throw new Error(`no struct ${name} in WGSL source`);
  const body = m[1].replace(/\/\/.*$/gm, "");
  const fields = {};
  let end = 0;
  let widest = 4;
  for (const match of body.matchAll(/(\w+)\s*:\s*([\w<>]+)/g)) {
    const field = match[1];
    const type = match[2];
    const info = WGSL_TYPES[type];
    if (!info) throw new Error(`struct ${name}: unsupported field type ${type} for ${field}`);
    const offset = alignUp(end, info.align);
    fields[field] = {
      offset,
      words: info.size / 4,
      whole: info.whole,
      signed: Boolean(info.signed),
    };
    end = offset + info.size;
    if (info.align > widest) widest = info.align;
  }
  return { name, size: alignUp(end, widest), fields };
}

/** Map field name -> word index (offset / 4). */
export function wordsOf(layout) {
  const out = {};
  for (const [k, f] of Object.entries(layout.fields)) {
    out[k] = f.offset / 4;
  }
  return out;
}

/** Pre-allocated typed buffer mirroring one or more WGSL struct instances. */
export class Records {
  constructor(layout, count = 1) {
    this.layout = layout;
    this.words = layout.size / 4;
    this.bytes = new ArrayBuffer(layout.size * count);
    this.f32 = new Float32Array(this.bytes);
    this.u32 = new Uint32Array(this.bytes);
    this.i32 = new Int32Array(this.bytes);
  }

  set(field, value, index = 0) {
    const f = this.layout.fields[field];
    if (!f) throw new Error(`struct ${this.layout.name} has no field ${field}`);
    const n = typeof value === "number" ? 1 : value.length;
    if (n !== f.words) {
      throw new Error(`${this.layout.name}.${field} expects ${f.words} values, got ${n}`);
    }
    const at = (index * this.layout.size + f.offset) / 4;
    const view = f.whole ? (f.signed ? this.i32 : this.u32) : this.f32;
    if (typeof value === "number") {
      view[at] = value;
    } else {
      for (let i = 0; i < n; i++) view[at + i] = value[i];
    }
  }
}
