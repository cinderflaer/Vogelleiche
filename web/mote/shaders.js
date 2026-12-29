/**
 * Strict WGSL 1.0 shader suite for the 1:1 WebGPU 3merillon/mote adaptive octree engine.
 * MIT License — Copyright (c) 2026 3merillon (see web/mote/LICENSE-MIT-MOTE).
 *
 * WebGPU 1.0 portability guarantees:
 * - Zero `enable` directives (no subgroups, f16, or atomic_vec2u_min_max)
 * - Default 32-bit nearest32 CAS + deterministic ties resolve
 * - Zero texture-formats-tier1 or float32-filterable requirements
 * - Every var<workgroup> allocation <= 16,384 bytes (emit = ~10.5 KB)
 * - Max 8 storage buffers per shader stage
 * - Zero `vec / scalar`, zero runtime-indexed `let`/`const` arrays, zero non-uniform textureSample
 */

export const MOTE_COMMON_WGSL = /* wgsl */ `
struct Frame {
  eye_at : vec3<i32>,
  focal : f32,
  eye_rest : vec3<f32>,
  unit : f32,
  right : vec3<f32>,
  width : f32,
  up : vec3<f32>,
  height : f32,
  ahead : vec3<f32>,
  near : f32,
  sun : vec3<f32>,
  radius : f32,
  spacing : f32,
  widest : f32,
  pages : u32,
  flags : u32,
  middle : vec3<f32>,
  deep : f32,
  soon : vec3<f32>,
  blend : f32,
  soon_ahead : vec3<f32>,
  detail : f32,
  time : f32,
  turn : u32,
  clock : u32,
  budget : u32,
  haze : f32,
  exposure : f32,
  bounce : f32,
  chunks : u32,
  shift : vec2<f32>,
  scene_mode : u32,
  sky_zen_r : f32,
  sky_zen_g : f32,
  sky_zen_b : f32,
  sky_hor_r : f32,
  sky_hor_g : f32,
  sky_hor_b : f32,
  max_level : u32,
};

const DRAW_EVERY_PAGE  : u32 = 1u;
const DRAW_EVERY_SPLAT : u32 = 2u;
const SHOW_PAGES       : u32 = 4u;
const MAGENTA_SKY      : u32 = 8u;
const NO_CLOSING       : u32 = 16u;
const NO_FILTER        : u32 = 32u;
const NO_SLIDING       : u32 = 64u;
const NO_SHADOWS       : u32 = 512u;
const TWELVE_BANDS     : u32 = 2048u;

const CHUNK  : u32 = 64u;
const NUMBER : u32 = 0x7fffffffu;
const PUT    : u32 = 0x80000000u;
const NONE   : u32 = 0xffffffffu;

const BUILT  : u32 = 1u;
const OPEN   : u32 = 2u;
const HIDDEN : u32 = 4u;

const SLIDE : f32 = 2.5;
const STEP  : f32 = 0.00390625;
const WORLD_RADIUS : f32 = 6371000.0;
const ROOT_CELL_WORLD : f32 = 262144.0;
const ROOT_BITS_WORLD : u32 = 30u;
const ROOT_CELL_CALDERA : f32 = 16.0;
const ROOT_BITS_CALDERA : u32 = 16u;
const DEEPEST_WORLD : u32 = 24u;
const DEEPEST_CALDERA : u32 = 9u;
const ROOT_COUNT : u32 = 64u;
const R_WHOLE : i32 = 101936000;

struct Page {
  origin  : vec3<i32>,
  size    : f32,
  centre  : vec3<f32>,
  reach   : f32,
  axis    : vec3<f32>,
  spread  : f32,
  spacing : f32,
  count   : u32,
  owner   : u32,
  uneven  : f32,
};

struct Node {
  at     : vec3<i32>,
  level  : u32,
  parent : u32,
  kids   : u32,
  state  : u32,
  kin    : u32,
  born   : f32,
  slide  : f32,
  pad0   : u32,
  pad1   : u32,
};

struct Job {
  at     : vec3<i32>,
  level  : u32,
  node   : u32,
  octant : u32,
  pad0   : u32,
  pad1   : u32,
};

struct Control {
  families : atomic<i32>,
  chunks   : atomic<i32>,
  splits   : atomic<u32>,
  kids     : atomic<u32>,
  dropping : atomic<u32>,
  bar      : u32,
  left     : atomic<i32>,
  waiting  : u32,
  keep     : f32,
  strain   : f32,
  made     : u32,
  pad0     : u32,
  wish     : array<atomic<u32>, 64>,
  stacks   : array<u32>,
};

struct Plans {
  orders : array<u32, 16>,
  each   : array<u32>,
};

struct Work {
  x            : u32,
  y            : u32,
  z            : u32,
  batches      : atomic<u32>,
  splats       : atomic<u32>,
  pages        : atomic<u32>,
  hull_corners : u32,
  hull_blocks  : atomic<u32>,
  hull_first   : u32,
  hull_base    : u32,
  late         : atomic<u32>,
  worst        : atomic<u32>,
};

struct WorkRead {
  x : u32, y : u32, z : u32, batches : u32, splats : u32, pages : u32,
  hull_corners : u32, hull_blocks : u32, hull_first : u32, hull_base : u32,
  late : u32, worst : u32,
};

struct Drawing     { work : Work,     list : array<vec2<u32>> };
struct DrawingRead { work : WorkRead, list : array<vec2<u32>> };
struct InPicture   { x : u32, y : u32, z : u32, count : u32, list : array<vec2<u32>> };
struct Pixel       { number : atomic<u32>, nearness : atomic<u32> };
struct Ties        { count : atomic<u32>, list : array<vec4<u32>> };
struct TiesRead    { count : u32,         list : array<vec4<u32>> };
struct Wide        { corners : u32, count : atomic<u32>, first : u32, base : u32, ids : array<u32> };
struct WideRead    { corners : u32, count : u32,         first : u32, base : u32, ids : array<u32> };
struct Queue       { x : atomic<u32>, y : u32, z : u32, count : atomic<u32>, list : array<vec2<u32>> };
struct QueueRead   { x : u32, y : u32, z : u32, count : u32, list : array<vec2<u32>> };

struct Spot { at : vec3<i32>, rest : vec3<f32> };

fn axis_of(f: Frame) -> vec2<f32> {
  return 0.5 * vec2<f32>(f.width, f.height) + f.shift;
}

fn elder_from(f: Frame) -> u32 { return f.chunks * CHUNK; }
fn chunks_from(f: Frame) -> u32 { return f.chunks; }
fn hull_from(f: Frame) -> u32 { return f.chunks + 8u * f.pages; }

fn root_cell_of(f: Frame) -> f32 {
  return select(ROOT_CELL_CALDERA, ROOT_CELL_WORLD, f.scene_mode == 0u);
}

fn root_bits_of(f: Frame) -> u32 {
  return select(ROOT_BITS_CALDERA, ROOT_BITS_WORLD, f.scene_mode == 0u);
}

fn cell_size_mode(f: Frame, level: u32) -> f32 {
  return root_cell_of(f) * (1.0 / f32(1u << min(level, 28u)));
}

fn corner_of_mode(f: Frame, at: vec3<i32>, level: u32) -> vec3<i32> {
  let sh = root_bits_of(f) - min(level, root_bits_of(f));
  let scale = i32(1u << sh);
  return at * scale;
}

fn from_eye(f: Frame, at: vec3<i32>) -> vec3<f32> {
  let far = vec3<f32>(at) - vec3<f32>(f.eye_at);
  let near_i = vec3<f32>(at - f.eye_at);
  return select(near_i, far, abs(far) > vec3<f32>(1.0e9)) * f.unit - f.eye_rest;
}

fn in_sight_dir(f: Frame, rel: vec3<f32>, reach: f32, ahead: vec3<f32>) -> bool {
  let z = dot(rel, ahead);
  if (z < f.near - reach) { return false; }
  let inv_f = 1.0 / max(f.focal, 1.0);
  let tx = 0.5 * f.width * inv_f;
  let ty = 0.5 * f.height * inv_f;
  let x = abs(dot(rel, f.right)) - z * tx;
  let y = abs(dot(rel, f.up)) - z * ty;
  return x <= reach * sqrt(1.0 + tx * tx) && y <= reach * sqrt(1.0 + ty * ty);
}

fn in_view(f: Frame, rel: vec3<f32>, reach: f32) -> bool {
  return in_sight_dir(f, rel, reach, f.ahead);
}

fn pack_in_picture(page: u32, count: u32, reach: f32) -> vec2<u32> {
  return vec2<u32>(page | ((max(count, 1u) - 1u) << 22u), bitcast<u32>(reach));
}

fn pack_batch(page: u32, chunk: u32, live: u32) -> vec2<u32> {
  return vec2<u32>(page, chunk | ((max(live, 1u) - 1u) << 24u));
}

fn pack_place(p: vec3<f32>, slide: f32) -> u32 {
  let q = vec3<u32>(clamp(p, vec3<f32>(0.0), vec3<f32>(0.99999)) * 256.0);
  let s = bitcast<u32>(i32(round(clamp(slide * (1.0 / SLIDE), -1.0, 1.0) * 127.0))) & 255u;
  return q.x | (q.y << 8u) | (q.z << 16u) | (s << 24u);
}

fn unpack_slide(w: u32) -> f32 {
  return f32(bitcast<i32>(w) >> 24u) * (SLIDE / 127.0);
}

fn unpack_place(w: u32) -> vec3<f32> {
  return (vec3<f32>(f32(w & 255u), f32((w >> 8u) & 255u), f32((w >> 16u) & 255u)) + 0.5) * (1.0 / 256.0);
}

fn safe_norm(v: vec3<f32>) -> vec3<f32> {
  let l = length(v);
  return select(vec3<f32>(0.0, 1.0, 0.0), v * (1.0 / l), l > 1e-6);
}

fn pack_normals(n_in: vec3<f32>, rough: f32, elder: f32) -> u32 {
  let n = safe_norm(n_in);
  let inv_s = 1.0 / max(abs(n.x) + abs(n.y) + abs(n.z), 1e-6);
  let m = n.xy * inv_s;
  let flip = (vec2<f32>(1.0) - abs(m.yx)) * select(vec2<f32>(-1.0), vec2<f32>(1.0), m >= vec2<f32>(0.0));
  let o = select(m, flip, n.z < 0.0) * 0.5 + vec2<f32>(0.5);
  let q = vec2<u32>(round(clamp(o, vec2<f32>(0.0), vec2<f32>(1.0)) * 4095.0));
  return q.x | (q.y << 12u)
    | (u32(round(clamp(rough, 0.0, 1.0) * 15.0)) << 24u)
    | (u32(round(clamp(elder, 0.0, 1.0) * 15.0)) << 28u);
}

fn unpack_normal(w: u32) -> vec3<f32> {
  let o = vec2<f32>(f32(w & 4095u), f32((w >> 12u) & 4095u)) * (2.0 / 4095.0) - vec2<f32>(1.0);
  let z = 1.0 - abs(o.x) - abs(o.y);
  let t = max(-z, 0.0);
  return safe_norm(vec3<f32>(o + select(vec2<f32>(t), vec2<f32>(-t), o >= vec2<f32>(0.0)), z));
}

fn unpack_rough(w: u32, slide: f32) -> f32 {
  return mix(f32(w >> 28u), f32((w >> 24u) & 15u), slide) * (1.0 / 15.0);
}

fn pack_colour(c: vec3<f32>) -> u32 {
  return pack4x8unorm(vec4<f32>(sqrt(clamp(c, vec3<f32>(0.0), vec3<f32>(1.0))), 0.0));
}

fn unpack_colour(w: u32) -> vec3<f32> {
  let c = unpack4x8unorm(w).rgb;
  return c * c;
}

fn pack_bend(own: f32, elder: f32) -> u32 {
  let q = vec2<u32>(round(sqrt(clamp(vec2<f32>(own, elder), vec2<f32>(0.0), vec2<f32>(1.0))) * 15.0));
  return (q.x << 24u) | (q.y << 28u);
}

fn unpack_bend(w: u32, slide: f32) -> f32 {
  let b = vec2<f32>(f32((w >> 24u) & 15u), f32(w >> 28u)) * (1.0 / 15.0);
  return mix(b.y * b.y, b.x * b.x, slide);
}

fn beside(n: vec3<f32>) -> mat2x3<f32> {
  let a = safe_norm(cross(n, select(vec3<f32>(1.0, 0.0, 0.0), vec3<f32>(0.0, 1.0, 0.0), abs(n.x) > 0.7)));
  return mat2x3<f32>(a, cross(n, a));
}

fn in_steps(x: f32, range: f32, most: f32) -> u32 {
  let y = sign(x) * sqrt(min(abs(x) * (1.0 / range), 1.0));
  return u32(round((y * 0.5 + 0.5) * most));
}

fn from_step(w: u32, range: f32, most: f32) -> f32 {
  let y = f32(w) * (2.0 / most) - 1.0;
  return y * abs(y) * range;
}

fn pack_elder(own_n: vec3<f32>, own_c: vec3<f32>, n: vec3<f32>, c: vec3<f32>) -> u32 {
  let b = beside(own_n);
  let m = n * (1.0 / max(dot(n, own_n), 0.5));
  let d = sqrt(clamp(c, vec3<f32>(0.0), vec3<f32>(1.0))) - sqrt(clamp(own_c, vec3<f32>(0.0), vec3<f32>(1.0)));
  return in_steps(dot(m, b[0]), 1.2, 126.0)
    | (in_steps(dot(m, b[1]), 1.2, 126.0) << 7u)
    | (in_steps(d.x, 0.6, 62.0) << 14u)
    | (in_steps(d.y, 0.6, 62.0) << 20u)
    | (in_steps(d.z, 0.6, 62.0) << 26u);
}

fn elder_normal(w: u32, own: vec3<f32>) -> vec3<f32> {
  return safe_norm(own + beside(own) * vec2<f32>(from_step(w & 127u, 1.2, 126.0), from_step((w >> 7u) & 127u, 1.2, 126.0)));
}

fn elder_colour(w: u32, own: vec3<f32>) -> vec3<f32> {
  let c = max(sqrt(clamp(own, vec3<f32>(0.0), vec3<f32>(1.0))) + vec3<f32>(
    from_step((w >> 14u) & 63u, 0.6, 62.0),
    from_step((w >> 20u) & 63u, 0.6, 62.0),
    from_step(w >> 26u, 0.6, 62.0)
  ), vec3<f32>(0.0));
  return c * c;
}

// Exact curved-disc / ball intersection from 3merillon/mote common.wgsl.
// Caps bend * reach <= 0.30 and rejects back-limb hits to prevent crescent-moon hooks.
fn meet_splat(rel: vec3<f32>, normal: vec3<f32>, bend: f32, reach: f32, ray: vec3<f32>) -> f32 {
  let b_eff = min(max(0.0, bend), 0.30 * (1.0 / max(reach, 1e-4)));
  var t : f32 = 0.0;
  if (b_eff <= 1e-6) {
    let slope = dot(normal, ray);
    if (slope > -1e-5) { return 0.0; }
    t = dot(normal, rel) / slope;
  } else {
    let r2 = dot(ray, ray);
    if (r2 < 1e-8) { return 0.0; }
    let inv_r2 = 1.0 / r2;
    let rad = 1.0 / b_eff;
    let middle = rel - normal * rad;
    let along = dot(ray, middle) * inv_r2;
    let past = middle - ray * along;
    let inside = rad * rad - dot(past, past);
    if (inside < 0.0) { return 0.0; }
    t = along - sqrt(inside * inv_r2);
    if (dot(ray * t - middle, ray) >= 0.0) { return 0.0; }
  }
  let off = ray * t - rel;
  return select(0.0, t, dot(off, off) <= reach * reach);
}

fn hash(x: u32) -> u32 {
  let v = x * 747796405u + 2891336453u;
  let w = ((v >> ((v >> 28u) + 4u)) ^ v) * 277803737u;
  return (w >> 22u) ^ w;
}

fn hash2(a: u32, b: u32) -> u32 {
  return hash(a ^ (hash(b) + 0x9e3779b9u));
}

fn unit_f(h: u32) -> f32 {
  return f32(h >> 8u) * (1.0 / 16777216.0);
}

fn corner_hash(c: vec3<i32>, seed: u32) -> u32 {
  return hash((u32(c.x) * 73856093u) ^ (u32(c.y) * 19349663u) ^ (u32(c.z) * 83492791u) ^ (seed * 2654435761u));
}

fn slope_at(c: vec3<i32>, seed: u32, f: vec3<f32>) -> f32 {
  let h = corner_hash(c, seed);
  let k = h % 12u;
  let u = select(f.y, f.x, k < 8u);
  let v = select(select(f.x, f.z, k >= 4u), f.y, k < 4u);
  return select(u, -u, (h & 16u) != 0u) + select(v, -v, (h & 32u) != 0u);
}

fn noise3_i(c: vec3<i32>, f: vec3<f32>, seed: u32) -> f32 {
  let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  let v0 = mix(slope_at(c + vec3<i32>(0, 0, 0), seed, f - vec3<f32>(0.0, 0.0, 0.0)),
               slope_at(c + vec3<i32>(1, 0, 0), seed, f - vec3<f32>(1.0, 0.0, 0.0)), w.x);
  let v1 = mix(slope_at(c + vec3<i32>(0, 1, 0), seed, f - vec3<f32>(0.0, 1.0, 0.0)),
               slope_at(c + vec3<i32>(1, 1, 0), seed, f - vec3<f32>(1.0, 1.0, 0.0)), w.x);
  let v2 = mix(slope_at(c + vec3<i32>(0, 0, 1), seed, f - vec3<f32>(0.0, 0.0, 1.0)),
               slope_at(c + vec3<i32>(1, 0, 1), seed, f - vec3<f32>(1.0, 0.0, 1.0)), w.x);
  let v3 = mix(slope_at(c + vec3<i32>(0, 1, 1), seed, f - vec3<f32>(0.0, 1.0, 1.0)),
               slope_at(c + vec3<i32>(1, 1, 1), seed, f - vec3<f32>(1.0, 1.0, 1.0)), w.x);
  return mix(mix(v0, v1, w.y), mix(v2, v3, w.y), w.z);
}

fn noise_in(s: Spot, bits: u32, seed: u32) -> f32 {
  let b = min(bits, 30u);
  let wave = f32(1u << b) * STEP;
  let mask = (1i << b) - 1i;
  let shift = fract(vec3<f32>(f32(seed) * 0.618, f32(seed) * 0.414, f32(seed) * 0.732));
  let f = (vec3<f32>(s.at & vec3<i32>(mask)) * STEP + s.rest) * (1.0 / wave) + shift;
  let whole = floor(f);
  return noise3_i((s.at >> vec3<u32>(b)) + vec3<i32>(whole), f - whole, seed);
}

fn hash_f2(p: vec2<f32>) -> f32 {
  let q0 = fract(p * vec2<f32>(123.34, 456.21));
  let q = q0 + vec2<f32>(dot(q0, q0 + vec2<f32>(45.32)));
  return fract(q.x * q.y);
}

fn vnoise2(p: vec2<f32>) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (vec2<f32>(3.0) - 2.0 * f);
  let a = hash_f2(i);
  let b = hash_f2(i + vec2<f32>(1.0, 0.0));
  let c = hash_f2(i + vec2<f32>(0.0, 1.0));
  let d = hash_f2(i + vec2<f32>(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn fbm2(p: vec2<f32>) -> f32 {
  var v : f32 = 0.0;
  var a : f32 = 0.5;
  var q = p;
  for (var i : i32 = 0; i < 4; i = i + 1) {
    v = v + a * vnoise2(q);
    q = vec2<f32>(q.x * 2.07 + 13.1, q.y * 2.07 - 7.7);
    a = a * 0.5;
  }
  return v;
}

// ============================================================================
// Procedural Density Fields: MoteWorldField (from field.wgsl) + CalderaArchField
// Positive = air, negative = solid.
// ============================================================================

fn world_altitude(spot: Spot) -> f32 {
  let steps = floor(spot.rest * (1.0 / STEP));
  let s = Spot(spot.at + vec3<i32>(steps), spot.rest - steps * STEP);
  let p = s.at >> vec3<u32>(4u);
  let hi = p >> vec3<u32>(14u);
  let lo = p & vec3<i32>(16383);
  let r_hi = R_WHOLE >> 14u;
  let r_lo = R_WHOLE & 16383;
  let a = dot(hi, hi) - r_hi * r_hi;
  let b = dot(hi, lo) - r_hi * r_lo;
  let c = dot(lo, lo) - r_lo * r_lo;
  let away = max(length(vec3<f32>(p)), 1.0);
  let whole = (f32(a) * 268435456.0 + f32(b) * 32768.0 + f32(c)) * (1.0 / (away + f32(R_WHOLE))) * 0.0625;
  let rest = vec3<f32>(s.at & vec3<i32>(15)) * STEP + s.rest;
  let rise = dot(vec3<f32>(p) * (1.0 / away), rest);
  return whole + rise + (dot(rest, rest) - rise * rise) * (8.0 / away);
}

fn world_relief(s: Spot) -> f32 {
  let n0 = noise_in(s, 27u, 11u);
  let n1 = noise_in(s, 25u, 12u);
  let n2 = noise_in(s, 23u, 15u);
  return smoothstep(0.02, 0.40, n0 + 0.5 * n1 + 0.35 * n2 + 0.04);
}

fn world_arid(s: Spot) -> f32 {
  let mp = safe_norm(vec3<f32>(s.at) * STEP + s.rest);
  let belt = (abs(mp.y) - 0.40) * (1.0 / 0.22);
  let n0 = noise_in(s, 28u, 13u);
  let n1 = noise_in(s, 24u, 14u);
  return smoothstep(0.0, 0.3, n0 + 0.5 * n1 + 0.35 * exp(-belt * belt) - 0.12);
}

fn world_rockiness(s: Spot, relief: f32) -> f32 {
  let n0 = noise_in(s, 12u, 91u);
  let n1 = noise_in(s, 11u, 92u);
  return smoothstep(-0.05, 0.30, n0 + 0.4 * n1 + 0.4 * (relief - 0.4));
}

fn world_steepness(level: u32, relief: f32, rock: f32, high: f32) -> vec2<f32> {
  if (level >= 14u) { return vec2<f32>(mix(0.034, 0.088, rock), 0.75 * rock); }
  if (level <= 3u) { return vec2<f32>(0.0015, 0.0); }
  let e = f32(level);
  let wild = select(clamp((high - 100.0) * (1.0 / 1900.0), 0.25, 1.5), 1.0, level < 7u);
  let mountain = 0.165 * wild * exp2(-0.62 * max(0.0, 8.0 - e));
  let plain = max(0.0030, 0.042 * exp2(-0.36 * (14.0 - e)));
  return vec2<f32>(mix(plain, mountain, relief), 0.75 * relief);
}

fn world_octave(n: f32, steep: vec2<f32>) -> f32 {
  let ridge = 0.34 - abs(n) * 1.5;
  return 8.0 * steep.x * mix(n, ridge, steep.y);
}

// Signed distance in metres for Earth-scale alpine MoteWorldField (zero-loss Spot coords).
fn world_density_m(s: Spot, max_oct_lvl: u32) -> f32 {
  var h = world_altitude(s);
  let relief = world_relief(s);
  if (max_oct_lvl >= 4u) {
    h = h - 2300.0 * relief * relief;
  }
  let top_lvl = min(max_oct_lvl, 16u);
  var cell = ROOT_CELL_WORLD;
  for (var lv : u32 = 1u; lv <= 16u; lv = lv + 1u) {
    cell = cell * 0.5;
    if (lv > top_lvl) { break; }
    let bits = ROOT_BITS_WORLD - lv - 1u;
    let rock = select(0.0, world_rockiness(s, relief), lv >= 12u);
    let steep = world_steepness(lv, relief, rock, max(0.0, -h));
    let n = noise_in(s, bits, 100u + lv * 17u);
    h = h - world_octave(n, steep) * cell;
  }
  // Fine surface pebble/ledge micro-detail below level 16 (continuous to sub-millimetre!).
  if (max_oct_lvl >= 17u) {
    let fine = noise_in(s, 9u, 401u) * 0.22 + noise_in(s, 7u, 437u) * 0.06;
    h = h - fine * mix(0.25, 1.0, relief);
  }
  return h;
}

fn world_material(s: Spot, n: vec3<f32>, cell_h: f32) -> vec4<f32> {
  let up = safe_norm(vec3<f32>(s.at) * STEP + s.rest);
  let high = max(0.0, world_altitude(s));
  let slope = 1.0 - clamp(dot(n, up), 0.0, 1.0);
  let relief = world_relief(s);
  let arid = world_arid(s);
  let rock = world_rockiness(s, relief);
  let strata = sin(high * 0.09 + noise_in(s, 14u, 203u) * 4.2) * 0.5 + 0.5;
  let grain = noise_in(s, 10u, 307u) * 0.5 + 0.5;
  let snow_line = 1650.0 + (1.0 - abs(up.y)) * 1200.0 - relief * 380.0;
  let snow = smoothstep(snow_line - 280.0, snow_line + 240.0, high) * (1.0 - smoothstep(0.32, 0.62, slope));
  let cliff = smoothstep(0.18, 0.44, slope + rock * 0.16);
  let grass_c = mix(vec3<f32>(0.09, 0.21, 0.07), vec3<f32>(0.18, 0.26, 0.09), grain);
  let sand_c = mix(vec3<f32>(0.42, 0.34, 0.23), vec3<f32>(0.54, 0.42, 0.27), grain);
  let rock_c = mix(vec3<f32>(0.17, 0.16, 0.17), vec3<f32>(0.36, 0.28, 0.23), strata);
  var col = mix(grass_c, sand_c, arid * 0.85);
  col = mix(col, rock_c, cliff);
  col = mix(col, vec3<f32>(0.86, 0.89, 0.94), snow);
  let rough = clamp(mix(mix(0.84, 0.92, cliff), 0.38, snow) + (0.5 - clamp(cell_h * 0.05, 0.0, 0.5)) * 0.08, 0.22, 0.96);
  return vec4<f32>(col, rough);
}

// Caldera Arch SDF (local world coordinates, calm lake at y = 0).
fn caldera_arch_spine(u_n: f32) -> vec3<f32> {
  let au = abs(u_n);
  return vec3<f32>(
    u_n * 22.8,
    22.4 * (1.0 - pow(max(1e-5, au), 1.85) * 1.04) + sin(u_n * 3.1) * 0.85,
    -4.0 + sin(u_n * 2.2) * 2.1
  );
}

fn caldera_arch_dist(p: vec3<f32>) -> f32 {
  let u_n = clamp(p.x * (1.0 / 22.8), -1.0, 1.0);
  let sp = caldera_arch_spine(u_n);
  let r = 2.15 + u_n * u_n * 3.35;
  let warp = (vnoise2(p.xz * 0.28 + vec2<f32>(p.y * 0.14, 1.7)) - 0.5) * 0.9;
  return length(p - sp) - (r + warp);
}

fn caldera_shore_h(wx: f32, wz: f32) -> f32 {
  let r = length(vec2<f32>(wx, wz - 4.0));
  let nb = vnoise2(vec2<f32>(wx * 0.14, wz * 0.14)) * 0.65
         + vnoise2(vec2<f32>(wx * 0.31 + 13.1, wz * 0.31 - 7.7)) * 0.35;
  let shore = smoothstep(14.0, 44.0, r);
  let rim = smoothstep(42.0, 62.0, r);
  let peak = fbm2(vec2<f32>(wx * 0.045 + 1.2, wz * 0.045 - 0.8));
  return -0.95 + shore * (3.2 + nb * 4.0) + (nb - 0.5) * 0.85 + rim * (22.0 + peak * 28.0);
}

fn caldera_density_m(p: vec3<f32>) -> f32 {
  let d_ground = p.y - caldera_shore_h(p.x, p.z);
  let d_arch = caldera_arch_dist(p);
  var d = min(d_ground, d_arch);
  // Three foreground boulders beside the shoreline.
  let d_b0 = length(p - vec3<f32>(-6.2, 0.9, 14.5)) - (2.1 + (vnoise2(p.xz * 1.4 + vec2<f32>(1.0, 2.0)) - 0.5) * 0.35);
  let d_b1 = length(p - vec3<f32>(4.8, 0.6, 16.0)) - (1.6 + (vnoise2(p.xz * 1.7 + vec2<f32>(4.2, -1.3)) - 0.5) * 0.3);
  let d_b2 = length(p - vec3<f32>(-1.5, 0.45, 19.2)) - (1.35 + (vnoise2(p.xz * 2.1 + vec2<f32>(-2.5, 3.1)) - 0.5) * 0.25);
  d = min(d, min(d_b0, min(d_b1, d_b2)));
  return d;
}

fn caldera_material(p: vec3<f32>, n: vec3<f32>) -> vec4<f32> {
  let strata = sin(p.y * 1.25 + fbm2(p.xz * 0.16 + vec2<f32>(p.y * 0.12, 0.0)) * 3.2) * 0.5 + 0.5;
  let rock_c = mix(vec3<f32>(0.14, 0.12, 0.16), vec3<f32>(0.42, 0.25, 0.20), strata);
  let moss = smoothstep(0.45, 0.80, n.y) * smoothstep(0.6, 2.4, p.y) * (1.0 - smoothstep(10.0, 18.0, p.y));
  let snow = smoothstep(22.0, 32.0, p.y) * smoothstep(0.28, 0.66, n.y);
  let wet = (1.0 - smoothstep(0.0, 1.4, p.y)) * 0.78;
  var col = mix(rock_c, vec3<f32>(0.11, 0.28, 0.09), moss * 0.85);
  col = mix(col, vec3<f32>(0.88, 0.90, 0.96), snow);
  col = mix(col, vec3<f32>(0.05, 0.06, 0.08), wet);
  let rough = mix(mix(0.86, 0.34, snow), 0.12, wet);
  return vec4<f32>(col, rough);
}

fn field_density_m(f: Frame, s: Spot, level: u32) -> f32 {
  if (f.scene_mode == 0u) {
    return world_density_m(s, level);
  }
  return caldera_density_m(vec3<f32>(s.at) * f.unit + s.rest);
}

fn field_material(f: Frame, s: Spot, n: vec3<f32>, cell_h: f32) -> vec4<f32> {
  if (f.scene_mode == 0u) {
    return world_material(s, n, cell_h);
  }
  return caldera_material(vec3<f32>(s.at) * f.unit + s.rest, n);
}

fn caldera_shadow(wpos: vec3<f32>, sun_dir: vec3<f32>) -> f32 {
  var occ : f32 = 0.0;
  if (abs(sun_dir.z) > 0.05) {
    let t_a = (-4.0 - wpos.z) / sun_dir.z;
    if (t_a > 0.5 && t_a < 85.0) {
      let d_a = caldera_arch_dist(wpos + sun_dir * t_a);
      occ = clamp((2.2 - d_a) * 0.52, 0.0, 0.92);
    }
  }
  return mix(1.0, 0.14, occ);
}

fn world_sky_at(f: Frame, dir: vec3<f32>) -> vec3<f32> {
  if ((f.flags & MAGENTA_SKY) != 0u) {
    return vec3<f32>(1.0, 0.0, 1.0);
  }
  let sun_dir = safe_norm(f.sun);
  let y = clamp(dir.y, -0.05, 1.0);
  let h_band = pow(max(1e-5, 1.0 - max(0.0, y)), 4.6);
  let m_band = smoothstep(0.02, 0.30, y) * (1.0 - smoothstep(0.30, 0.78, y));
  let day = clamp(sun_dir.y * 1.4, 0.0, 1.0);
  let zen = mix(vec3<f32>(0.025, 0.055, 0.21), vec3<f32>(0.08, 0.22, 0.56), day * 0.5);
  let mid = mix(vec3<f32>(0.24, 0.11, 0.30), vec3<f32>(0.18, 0.34, 0.68), day * 0.5);
  let hor = mix(vec3<f32>(1.05, 0.38, 0.10), vec3<f32>(0.88, 0.58, 0.36), day * 0.35);
  var col = mix(zen, mid, m_band * 0.85);
  col = mix(col, hor, h_band);
  let sdot = max(1e-5, dot(dir, sun_dir));
  let mie = pow(sdot, 16.0) * 0.42 + pow(sdot, 96.0) * 1.6 + pow(sdot, 360.0) * 4.2;
  let disc = smoothstep(0.9990, 0.9997, sdot) * 14.0;
  let sun_tint = mix(vec3<f32>(1.25, 0.44, 0.12), vec3<f32>(1.08, 0.92, 0.74), clamp(sun_dir.y * 2.0, 0.0, 1.0));
  return col + sun_tint * (mie + disc) * (0.38 + h_band * 0.92);
}

fn srgb_oetf(c: vec3<f32>) -> vec3<f32> {
  let x = clamp(c, vec3<f32>(0.0), vec3<f32>(1.0));
  return select(1.055 * pow(x, vec3<f32>(1.0 / 2.4)) - vec3<f32>(0.055), 12.92 * x, x <= vec3<f32>(0.0031308));
}

fn agx_tonemap(c: vec3<f32>, exposure: f32) -> vec3<f32> {
  let inset = mat3x3<f32>(
    vec3<f32>(0.84247906, 0.04232824, 0.04237565),
    vec3<f32>(0.07843360, 0.87846864, 0.07843360),
    vec3<f32>(0.07922375, 0.07916613, 0.87914297)
  );
  let outset = mat3x3<f32>(
    vec3<f32>(1.19687901, -0.05289685, -0.05297164),
    vec3<f32>(-0.09802088, 1.15190313, -0.09804345),
    vec3<f32>(-0.09902974, -0.09896118, 1.15107367)
  );
  var v = inset * max(c * 1.45 * exposure, vec3<f32>(0.0));
  v = clamp((log2(max(v, vec3<f32>(1e-10))) + vec3<f32>(12.47393)) * (1.0 / 16.5), vec3<f32>(0.0), vec3<f32>(1.0));
  let v2 = v * v;
  let v4 = v2 * v2;
  v = 15.5 * v4 * v2 - 40.14 * v4 * v + 31.96 * v4 - 6.868 * v2 * v + 0.4298 * v2 + 0.1191 * v - vec3<f32>(0.00232);
  v = pow(clamp(outset * v, vec3<f32>(0.0), vec3<f32>(1.0)), vec3<f32>(2.2));
  return srgb_oetf(v);
}

fn nearest32_after(pixel: u32, held: u32) -> u32 {
  return pixel + (held & 0x40000000u);
}
`;

export const MOTE_EMPTY_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<storage, read_write> seen : array<vec4<u32>>;

@compute @workgroup_size(64)
fn main(@builtin(workgroup_id) group: vec3<u32>, @builtin(local_invocation_index) i: u32) {
  let at = (group.y * 256u + group.x) * 64u + i;
  if (at < arrayLength(&seen)) { seen[at] = vec4<u32>(0u); }
}
`;

// GPU-driven adaptive octree refinement (choose -> govern -> retire -> accept -> order -> commit).
export const MOTE_CHOOSE_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
override FAMILIES : u32 = 4096u;
override CHUNKS   : u32 = 32768u;
override MOST_KIDS : u32 = 1024u;
override MOST_SPLITS : u32 = 128u;

@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read_write> nodes : array<Node>;
@group(0) @binding(2) var<storage, read_write> plans : Plans;
@group(0) @binding(3) var<storage, read_write> control : Control;
@group(0) @binding(4) var<storage, read_write> pages : array<Page>;
@group(0) @binding(5) var<storage, read_write> table : array<u32>;
@group(0) @binding(6) var<storage, read_write> jobs : array<Job>;
@group(0) @binding(7) var<storage, read_write> sight : array<atomic<u32>>;

const PLAN_WISH   : u32 = 127u;
const PLAN_OPEN   : u32 = 256u;
const PLAN_DROP   : u32 = 512u;
const PLAN_READY  : u32 = 8192u;
const PLAN_NEWS   : u32 = 16384u;
const SEEN_FIRST  : u32 = 24u;
const AHEAD_BIAS  : f32 = 1.08;
const OUT_SCALE   : f32 = 0.55;
const SLIDE_OVER  : f32 = 0.82;
const LATE_SLIDE  : f32 = 0.16;
const KEEP_SEEN   : f32 = 0.90;
const KEEP_MOST   : f32 = 2.00;

fn too_large(at: vec3<i32>, level: u32, off: vec3<f32>, strain: f32) -> f32 {
  let h = cell_size_mode(F, level);
  let centre = from_eye(F, corner_of_mode(F, at, level)) + vec3<f32>(8.0 * h) - off;
  let reach = 13.9 * h;
  let dist = max(length(centre) - reach, max(F.near, 0.25 * h));
  return (h * F.focal) / (dist * max(F.detail * strain, 0.5));
}

fn roots_first(e: u32) -> vec3<i32> {
  let ox = i32(e % 4u) - 2;
  let oy = i32((e / 4u) % 4u) - 2;
  let oz = i32(e / 16u) - 2;
  return vec3<i32>(ox, oy, oz);
}

fn slide_of(n: Node) -> f32 {
  if (n.parent == NONE || (F.flags & NO_SLIDING) != 0u) { return 1.0; }
  let parent = too_large(n.at >> vec3<u32>(1u), n.level - 1u, vec3<f32>(0.0), control.strain);
  let far = clamp((parent - 1.0) * (1.0 / SLIDE_OVER), 0.0, 1.0);
  let grown = clamp((F.time - n.born) * max(parent, 1.0) * (1.0 / LATE_SLIDE), 0.0, 1.0);
  let s = min(far * far * (3.0 - 2.0 * far), grown);
  return select(s, 1.0, s > 0.995);
}

@compute @workgroup_size(64)
fn init(@builtin(global_invocation_id) id: vec3<u32>) {
  let i = id.x;
  let root_fams = ROOT_COUNT / 8u;
  if (i < FAMILIES - root_fams) { control.stacks[i] = FAMILIES - 1u - i; }
  if (i < CHUNKS) { control.stacks[FAMILIES + i] = CHUNKS - 1u - i; }
  if (i < F.pages) {
    nodes[i] = Node(vec3<i32>(0), 0u, NONE, NONE, 0u, 0u, 0.0, 1.0, 0u, 0u);
    pages[i].count = 0u;
    plans.each[i] = 0u;
    atomicStore(&sight[i], 0u);
  }
  if (i < ROOT_COUNT) {
    let at = roots_first(i);
    nodes[i] = Node(at, 0u, NONE, NONE, 0u, 0u, F.time, 1.0, 0u, 0u);
    jobs[i] = Job(at, 0u, i, 0u, 0u, 0u);
  }
  if (i == 0u) {
    atomicStore(&control.families, i32(FAMILIES - root_fams));
    atomicStore(&control.chunks, i32(CHUNKS));
    atomicStore(&control.splits, 0u);
    atomicStore(&control.kids, ROOT_COUNT);
    atomicStore(&control.dropping, 0u);
    control.keep = 0.2;
    control.strain = 1.0;
    control.made = 0u;
    control.waiting = 0u;
  }
}

@compute @workgroup_size(64)
fn choose(@builtin(global_invocation_id) id: vec3<u32>) {
  let e = id.x;
  if (e >= F.pages) { return; }
  let n = nodes[e];
  if ((n.state & BUILT) == 0u) { plans.each[e] = 0u; return; }
  let slide = slide_of(n);
  if (slide != n.slide) { nodes[e].slide = slide; }

  let half_way = 0.5 * F.soon;
  let now = too_large(n.at, n.level, vec3<f32>(0.0), control.strain);
  let soon = max(
    too_large(n.at, n.level, F.soon, control.strain),
    too_large(n.at, n.level, half_way, control.strain)
  );
  if (n.kids == NONE && max(now, soon) * AHEAD_BIAS <= 1.0) {
    plans.each[e] = select(0u, PLAN_NEWS, (n.state & HIDDEN) != 0u);
    return;
  }

  let h = cell_size_mode(F, n.level);
  let centre = from_eye(F, corner_of_mode(F, n.at, n.level)) + vec3<f32>(8.0 * h);
  let reach = 13.9 * h;
  let page = pages[e];
  var ball = vec4<f32>(centre, reach);
  if (page.count > 0u) {
    ball = vec4<f32>(from_eye(F, page.origin) + page.centre, max(page.reach, reach));
  }
  let seen_now = in_sight_dir(F, ball.xyz, ball.w, F.ahead);
  let in_v = seen_now || in_sight_dir(F, ball.xyz - F.soon, ball.w, F.soon_ahead);
  var need = max(now, soon) * AHEAD_BIAS;
  let bubble = clamp(F.deep * 6.0, 10.0, 25.0);
  let away_ball = length(ball.xyz);
  let keep = select(control.keep, min(control.keep, KEEP_SEEN), in_v || away_ball < 2.2 * bubble);
  if (!in_v) {
    need = need * mix(1.0, OUT_SCALE, smoothstep(bubble, 2.2 * bubble, away_ball));
  }

  let can_split = n.level < F.max_level && (n.state >> 8u) != 0u;
  let kid_open = n.kids != NONE && (n.kin & 0xffu) != 0u;
  let grandkids = n.kids != NONE && (n.kin >> 8u) != 0u;
  let was_open = (n.state & OPEN) != 0u;
  var open = was_open;
  if (was_open) {
    open = (now >= 0.97 && slide >= 0.999 && (seen_now || need >= keep)) || kid_open;
  } else if (n.kids != NONE && now > 1.0 && need >= keep && slide >= 0.999) {
    open = n.parent == NONE || (nodes[n.parent].state & OPEN) != 0u;
  }

  var plan = select(0u, PLAN_OPEN, open)
    | select(0u, PLAN_READY, now > 1.0 && slide >= 0.999)
    | select(0u, PLAN_NEWS, open != was_open);

  if (n.kids != NONE) {
    let unwanted = !open && !was_open && need < keep;
    if (unwanted) { atomicAdd(&control.dropping, 1u); }
    if (unwanted && !grandkids) { plan = plan | PLAN_DROP; }
  }
  if (n.kids == NONE && can_split && need > max(1.0, keep)) {
    let bucket = min(63u, u32(max(0.0, log2(need)) * 6.0) + select(0u, SEEN_FIRST, in_v));
    atomicAdd(&control.wish[bucket], 1u);
    plan = plan | (bucket + 1u);
  }
  plans.each[e] = plan;
}

var<workgroup> wished : array<i32, 64>;
@compute @workgroup_size(64)
fn govern(@builtin(local_invocation_index) i: u32) {
  wished[i] = i32(atomicLoad(&control.wish[i]));
  workgroupBarrier();
  if (i != 0u) { return; }
  var all_w : i32 = 0;
  var seen_w : i32 = 0;
  for (var b : u32 = 0u; b < 64u; b = b + 1u) {
    all_w = all_w + wished[b];
    if (b >= SEEN_FIRST) { seen_w = seen_w + wished[b]; }
  }
  let dropping = i32(atomicLoad(&control.dropping));
  let room = min(
    f32(atomicLoad(&control.families)) * (1.0 / f32(FAMILIES)),
    f32(atomicLoad(&control.chunks)) * (1.0 / f32(CHUNKS))
  );
  let free_after = room + f32(dropping - all_w) * (1.0 / f32(FAMILIES));
  let is_short = room < 0.04;
  if (free_after < 0.12 || is_short) {
    control.keep = max(control.keep, min(select(KEEP_SEEN, KEEP_MOST, is_short), control.keep + 0.05));
  }
  if (free_after > 0.20 && room > 0.16) {
    control.keep = select(max(0.15, control.keep - 0.01), max(KEEP_SEEN, control.keep * 0.98), control.keep > KEEP_SEEN);
  }
  if (is_short && seen_w > dropping && control.keep >= KEEP_MOST - 0.01) {
    control.strain = min(4.0, control.strain * 1.01);
  }
  if (all_w == 0 && room > 0.10) {
    control.strain = max(1.0, control.strain * 0.996);
  }
  let spare = max(0, min(atomicLoad(&control.families), atomicLoad(&control.chunks) / 64));
  let budget = max(0, min(i32(min(F.budget, MOST_SPLITS)), spare));
  var bar : u32 = 64u;
  var left : i32 = budget;
  for (var b : i32 = 63; b >= 0; b = b - 1) {
    let n = wished[b];
    if (n > 0 && (bar == 64u || left > 0)) {
      bar = u32(b);
      atomicStore(&control.left, min(n, left));
      left = max(0, left - n);
    }
  }
  control.bar = bar;
  control.waiting = u32(max(0, all_w - budget));
  atomicStore(&control.splits, 0u);
  atomicStore(&control.kids, 0u);
}

fn give_back(at: i32, base: u32, value: u32) {
  if (at >= 0 && base + u32(at) < arrayLength(&control.stacks)) {
    control.stacks[base + u32(at)] = value;
  }
}

@compute @workgroup_size(64)
fn retire(@builtin(global_invocation_id) id: vec3<u32>) {
  let e = id.x;
  if (e >= F.pages) { return; }
  let plan = plans.each[e];
  if ((plan & PLAN_DROP) == 0u) { return; }
  let family = nodes[e].kids;
  if (family == NONE) { return; }
  for (var o : u32 = 0u; o < 8u; o = o + 1u) {
    if ((plans.each[family * 8u + o] & PLAN_WISH) != 0u) { return; }
  }
  for (var o : u32 = 0u; o < 8u; o = o + 1u) {
    let kid = family * 8u + o;
    let cnt = (pages[kid].count + CHUNK - 1u) / CHUNK;
    for (var k : u32 = 0u; k < cnt; k = k + 1u) {
      let cidx = table[chunks_from(F) + kid * 8u + k];
      give_back(atomicAdd(&control.chunks, 1), FAMILIES, cidx);
    }
    pages[kid].count = 0u;
    nodes[kid].state = 0u;
    nodes[kid].kids = NONE;
  }
  give_back(atomicAdd(&control.families, 1), 0u, family);
  nodes[e].kids = NONE;
}

@compute @workgroup_size(64)
fn accept(@builtin(global_invocation_id) id: vec3<u32>) {
  let e = id.x;
  if (e >= F.pages) { return; }
  let plan = plans.each[e];
  let wish = plan & PLAN_WISH;
  if (wish == 0u || wish - 1u < control.bar) { return; }
  if (wish - 1u == control.bar && atomicSub(&control.left, 1) <= 0) { return; }
  let top_f = atomicSub(&control.families, 1);
  if (top_f <= 0) { atomicAdd(&control.families, 1); return; }
  let family = control.stacks[u32(top_f - 1)];
  let turn = atomicAdd(&control.splits, 1u);
  if (turn >= MOST_SPLITS) {
    let ret = atomicAdd(&control.families, 1);
    give_back(ret, 0u, family);
    return;
  }
  let n = nodes[e];
  let worth = (n.state >> 8u) & 255u;
  let kcount = countOneBits(worth);
  var i = atomicAdd(&control.kids, kcount);
  nodes[e].kids = family;
  nodes[e].kin = 0u;
  for (var o : u32 = 0u; o < 8u; o = o + 1u) {
    let kid = family * 8u + o;
    let at = n.at * 2 + vec3<i32>(i32(o & 1u), i32((o >> 1u) & 1u), i32(o >> 2u));
    pages[kid].count = 0u;
    atomicStore(&sight[kid], atomicLoad(&sight[e]));
    let made = ((worth >> o) & 1u) != 0u;
    nodes[kid] = Node(at, n.level + 1u, e, NONE, select(BUILT, 0u, made), 0u, F.time, select(0.0, 1.0, (F.flags & NO_SLIDING) != 0u), 0u, 0u);
    plans.each[kid] = 0u;
    if (made && i < MOST_KIDS) {
      jobs[i] = Job(at, n.level + 1u, kid, o, 0u, 0u);
      i = i + 1u;
    }
  }
}

@compute @workgroup_size(1)
fn order() {
  let kids_now = min(atomicLoad(&control.kids), MOST_KIDS);
  plans.orders[0] = kids_now; plans.orders[1] = 1u; plans.orders[2] = 1u;
  plans.orders[3] = 0u;
  control.made = control.made + atomicLoad(&control.splits);
  atomicStore(&control.dropping, 0u);
  for (var b : u32 = 0u; b < 64u; b = b + 1u) { atomicStore(&control.wish[b], 0u); }
}

@compute @workgroup_size(64)
fn commit(@builtin(global_invocation_id) id: vec3<u32>) {
  let first = id.x * 8u;
  if (first >= F.pages) { return; }
  var news : u32 = 0u;
  for (var o : u32 = 0u; o < 8u; o = o + 1u) { news = news | plans.each[first + o]; }
  if ((news & (PLAN_NEWS | PLAN_WISH | PLAN_DROP)) == 0u) { return; }
  let parent = nodes[first].parent;
  var kin : u32 = 0u;
  for (var o : u32 = 0u; o < 8u; o = o + 1u) {
    let e = first + o;
    let state = nodes[e].state;
    if ((state & BUILT) == 0u) { continue; }
    let plan = plans.each[e];
    let kids = nodes[e].kids;
    var open = (plan & PLAN_OPEN) != 0u;
    if (!open && (plan & PLAN_WISH) != 0u && (plan & PLAN_READY) != 0u && kids != NONE) {
      open = parent == NONE || (plans.each[parent] & PLAN_OPEN) != 0u;
    }
    let next = (state & ~(OPEN | HIDDEN)) | select(0u, OPEN, open);
    if (next != state) { nodes[e].state = next; }
    kin = kin | ((select(0u, 1u, open) | select(0u, 256u, kids != NONE)) << o);
  }
  if (parent != NONE) { nodes[parent].kin = kin; }
}
`;

// Emits surface-crossing splats for queued bricks with <=10.5 KB workgroup storage (strict WebGPU 1.0!).
export const MOTE_EMIT_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
override FAMILIES : u32 = 4096u;
override CHUNKS   : u32 = 32768u;

@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> jobs : array<Job>;
@group(0) @binding(2) var<storage, read_write> pages : array<Page>;
@group(0) @binding(3) var<storage, read_write> place : array<u32>;
@group(0) @binding(4) var<storage, read_write> look : array<vec2<u32>>;
@group(0) @binding(5) var<storage, read_write> table : array<u32>;
@group(0) @binding(6) var<storage, read_write> nodes : array<Node>;
@group(0) @binding(7) var<storage, read_write> control : Control;
@group(0) @binding(8) var<storage, read_write> queue : Queue;

const POINTS : u32 = 17u;
const MOST   : u32 = 512u;

// 17*17*17 = 4913 corners packed as f16 pairs = 9828 bytes (< 16 KB default WebGPU limit!).
// Thread p owns corner pair (2*p, 2*p+1) -> zero write races without atomics.
var<workgroup> pt_f16  : array<u32, 2457>;
var<workgroup> mask    : array<atomic<u32>, 128>;
var<workgroup> eights  : array<u32, 16>;
var<workgroup> before  : array<u32, 16>;
var<workgroup> total   : u32;
var<workgroup> chunks  : array<u32, 8>;
var<workgroup> octants : atomic<u32>;
var<workgroup> hollow  : array<atomic<u32>, 2>;

fn pt_get(idx: u32) -> f32 {
  let pair = unpack2x16float(pt_f16[idx >> 1u]);
  return select(pair.x, pair.y, (idx & 1u) != 0u);
}

fn pt_idx(x: u32, y: u32, z: u32) -> u32 {
  return x + POINTS * (y + POINTS * z);
}

fn spot_of(f: Frame, job: Job, p: vec3<f32>) -> Spot {
  let h = cell_size_mode(f, job.level);
  let org = corner_of_mode(f, job.at, job.level);
  return Spot(org, p * h);
}

@compute @workgroup_size(256)
fn cells(@builtin(workgroup_id) group: vec3<u32>, @builtin(local_invocation_index) ti: u32) {
  let j = group.x;
  if (j >= arrayLength(&jobs)) { return; }
  let job = jobs[j];
  let h = cell_size_mode(F, job.level);
  let inv_h = 1.0 / max(h, 1e-6);

  if (ti < 128u) { atomicStore(&mask[ti], 0u); }
  if (ti == 0u) {
    atomicStore(&octants, 0u);
    atomicStore(&hollow[0], 0u);
    atomicStore(&hollow[1], 0u);
  }
  workgroupBarrier();

  // Populate 17x17x17 lattice in pairs -> 0 races!
  for (var p : u32 = ti; p < 2457u; p = p + 256u) {
    let i0 = p * 2u;
    let c0 = vec3<u32>(i0 % 17u, (i0 / 17u) % 17u, i0 / 289u);
    let d0 = clamp(field_density_m(F, spot_of(F, job, vec3<f32>(c0)), job.level) * inv_h, -32000.0, 32000.0);
    var d1 : f32 = 0.0;
    let i1 = i0 + 1u;
    if (i1 < 4913u) {
      let c1 = vec3<u32>(i1 % 17u, (i1 / 17u) % 17u, i1 / 289u);
      d1 = clamp(field_density_m(F, spot_of(F, job, vec3<f32>(c1)), job.level) * inv_h, -32000.0, 32000.0);
    }
    pt_f16[p] = pack2x16float(vec2<f32>(d0, d1));
  }
  workgroupBarrier();

  // Classify 16x16x16 cells for zero-crossings & solid 4x4x4 hull mask.
  for (var ci : u32 = ti; ci < 4096u; ci = ci + 256u) {
    let c = vec3<u32>(ci & 15u, (ci >> 4u) & 15u, ci >> 8u);
    let d000 = pt_get(pt_idx(c.x, c.y, c.z));
    let d100 = pt_get(pt_idx(c.x + 1u, c.y, c.z));
    let d010 = pt_get(pt_idx(c.x, c.y + 1u, c.z));
    let d110 = pt_get(pt_idx(c.x + 1u, c.y + 1u, c.z));
    let d001 = pt_get(pt_idx(c.x, c.y, c.z + 1u));
    let d101 = pt_get(pt_idx(c.x + 1u, c.y, c.z + 1u));
    let d011 = pt_get(pt_idx(c.x, c.y + 1u, c.z + 1u));
    let d111 = pt_get(pt_idx(c.x + 1u, c.y + 1u, c.z + 1u));
    let lo = min(min(min(d000, d100), min(d010, d110)), min(min(d001, d101), min(d011, d111)));
    let hi = max(max(max(d000, d100), max(d010, d110)), max(max(d001, d101), max(d011, d111)));
    if (lo <= 0.0 && hi > 0.0) {
      let rank = (c.x & 1u) | ((c.y & 1u) << 1u) | ((c.z & 1u) << 2u);
      // Morton-interleaved word index spreads first-part sampling evenly across the brick.
      let m = ((c.x >> 1u) | ((c.y >> 1u) << 3u) | ((c.z >> 1u) << 6u)) + rank * 512u;
      atomicOr(&mask[m >> 5u], 1u << (m & 31u));
      let oct = (c.x >> 3u) | ((c.y >> 3u) << 1u) | ((c.z >> 3u) << 2u);
      atomicOr(&octants, 1u << oct);
    } else if (abs(lo) < 2.2 || abs(hi) < 2.2) {
      let oct = (c.x >> 3u) | ((c.y >> 3u) << 1u) | ((c.z >> 3u) << 2u);
      atomicOr(&octants, 1u << oct);
    }
    if (hi > -1.3) {
      let b = (c.x >> 2u) + 4u * ((c.y >> 2u) + 4u * (c.z >> 2u));
      atomicOr(&hollow[b >> 5u], 1u << (b & 31u));
    }
  }
  workgroupBarrier();

  if (ti < 16u) {
    var cnt : u32 = 0u;
    for (var k : u32 = 0u; k < 8u; k = k + 1u) {
      cnt = cnt + countOneBits(atomicLoad(&mask[ti * 8u + k]));
    }
    eights[ti] = cnt;
  }
  workgroupBarrier();

  if (ti == 0u) {
    var sum : u32 = 0u;
    for (var k : u32 = 0u; k < 16u; k = k + 1u) {
      before[k] = sum;
      sum = sum + eights[k];
    }
    total = min(sum, MOST);
    let n_chunks = (total + CHUNK - 1u) / CHUNK;
    var ok_chunks : u32 = 0u;
    for (var c : u32 = 0u; c < n_chunks; c = c + 1u) {
      let top = atomicSub(&control.chunks, 1);
      if (top <= 0) {
        atomicAdd(&control.chunks, 1);
        break;
      }
      let cidx = control.stacks[FAMILIES + u32(top - 1)];
      chunks[c] = cidx;
      table[cidx] = job.node;
      table[chunks_from(F) + job.node * 8u + c] = cidx;
      ok_chunks = ok_chunks + 1u;
    }
    let kept = min(total, ok_chunks * CHUNK);
    total = kept;
    table[hull_from(F) + job.node * 2u] = ~atomicLoad(&hollow[0]);
    table[hull_from(F) + job.node * 2u + 1u] = ~atomicLoad(&hollow[1]);

    let org = corner_of_mode(F, job.at, job.level);
    let size_m = h * 16.0;
    pages[job.node] = Page(
      org, size_m,
      vec3<f32>(size_m * 0.5), size_m * 0.8661 + h * (1.0 + SLIDE),
      vec3<f32>(0.0, 1.0, 0.0), 1.0,
      h, kept, job.level, 1.0
    );
    let worth = atomicLoad(&octants) & 255u;
    nodes[job.node].state = BUILT | (worth << 8u);

    // Enqueue allocated chunks for the 'splats' pass.
    let q_chunks = (kept + CHUNK - 1u) / CHUNK;
    for (var c : u32 = 0u; c < q_chunks; c = c + 1u) {
      let live = min(CHUNK, kept - c * CHUNK);
      let qi = atomicAdd(&queue.count, 1u);
      if (qi < arrayLength(&queue.list)) {
        queue.list[qi] = vec2<u32>(j | (c << 12u) | ((live - 1u) << 18u), chunks[c]);
      }
      if (c == 0u) { atomicMax(&queue.x, (qi + 4u) / 4u); }
    }
    if (q_chunks > 0u) {
      atomicStore(&queue.x, (atomicLoad(&queue.count) + 3u) / 4u);
    }
  }
  workgroupBarrier();

  // Pack cell coordinates into place[id] for the 'splats' pass to consume.
  if (ti < 16u) {
    var out_at = before[ti];
    for (var k : u32 = 0u; k < 8u; k = k + 1u) {
      let w_idx = ti * 8u + k;
      var bits = atomicLoad(&mask[w_idx]);
      while (bits != 0u && out_at < total) {
        let bit = firstTrailingBit(bits);
        bits = bits & (bits - 1u);
        let m = (w_idx << 5u) + bit;
        let rank = m >> 9u;
        let r = m & 511u;
        let cx = ((r & 7u) << 1u) | (rank & 1u);
        let cy = (((r >> 3u) & 7u) << 1u) | ((rank >> 1u) & 1u);
        let cz = ((r >> 6u) << 1u) | ((rank >> 2u) & 1u);
        let chunk_i = out_at >> 6u;
        let sid = chunks[chunk_i] * CHUNK + (out_at & 63u);
        place[sid] = cx | (cy << 8u) | (cz << 16u);
        out_at = out_at + 1u;
      }
    }
  }
}

@compute @workgroup_size(64)
fn splats(@builtin(workgroup_id) group: vec3<u32>, @builtin(local_invocation_index) ti: u32) {
  let base_q = group.x * 4u;
  for (var lane : u32 = 0u; lane < 4u; lane = lane + 1u) {
    let qi = base_q + lane;
    if (qi >= arrayLength(&queue.list)) { return; }
    if (qi >= atomicLoad(&queue.count)) { return; }
    let entry = queue.list[qi];
    let live = ((entry.x >> 18u) & 63u) + 1u;
    if (ti >= live) { continue; }
    let j = entry.x & 4095u;
    let job = jobs[j];
    let sid = entry.y * CHUNK + ti;
    let packed_c = place[sid];
    var p = vec3<f32>(f32(packed_c & 255u), f32((packed_c >> 8u) & 255u), f32((packed_c >> 16u) & 255u)) + vec3<f32>(0.5);
    let h = cell_size_mode(F, job.level);
    let inv_h = 1.0 / max(h, 1e-6);

    // Pull splat onto the zero-crossing surface via 3 Newton steps.
    var d_c : f32 = 0.0;
    var n = vec3<f32>(0.0, 1.0, 0.0);
    let eps : f32 = 0.35;
    for (var it : i32 = 0; it < 3; it = it + 1) {
      let s = spot_of(F, job, p);
      d_c = field_density_m(F, s, job.level) * inv_h;
      let gx = (field_density_m(F, spot_of(F, job, p + vec3<f32>(eps, 0.0, 0.0)), job.level)
              - field_density_m(F, spot_of(F, job, p - vec3<f32>(eps, 0.0, 0.0)), job.level)) * (0.5 / eps) * inv_h;
      let gy = (field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, eps, 0.0)), job.level)
              - field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, eps, 0.0)), job.level)) * (0.5 / eps) * inv_h;
      let gz = (field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, 0.0, eps)), job.level)
              - field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, 0.0, eps)), job.level)) * (0.5 / eps) * inv_h;
      n = safe_norm(vec3<f32>(gx, gy, gz));
      p = clamp(p - n * clamp(d_c, -0.75, 0.75), vec3<f32>(0.02), vec3<f32>(15.98));
    }

    // Approximate mean curvature (bend = 1/radius in cell units) via Laplacian.
    let s_hit = spot_of(F, job, p);
    let d0 = field_density_m(F, s_hit, job.level) * inv_h;
    let d_px = field_density_m(F, spot_of(F, job, p + vec3<f32>(0.6, 0.0, 0.0)), job.level) * inv_h;
    let d_nx = field_density_m(F, spot_of(F, job, p - vec3<f32>(0.6, 0.0, 0.0)), job.level) * inv_h;
    let d_py = field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, 0.6, 0.0)), job.level) * inv_h;
    let d_ny = field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, 0.6, 0.0)), job.level) * inv_h;
    let d_pz = field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, 0.0, 0.6)), job.level) * inv_h;
    let d_nz = field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, 0.0, 0.6)), job.level) * inv_h;
    let lap = (d_px + d_nx + d_py + d_ny + d_pz + d_nz - 6.0 * d0) * (1.0 / 0.36);
    let bend = clamp(max(0.0, -lap) * 0.18, 0.0, 0.25);

    let mat = field_material(F, s_hit, n, h);
    var slide_amt : f32 = 0.0;
    var elder_n = n;
    var elder_c = mat.rgb;
    var elder_r = mat.a;
    var elder_b = bend;
    if (job.level > 0u) {
      let dp = field_density_m(F, s_hit, job.level - 1u) * inv_h;
      slide_amt = clamp(-dp, -SLIDE, SLIDE);
      let e_eps : f32 = 0.85;
      let ex = field_density_m(F, spot_of(F, job, p + vec3<f32>(e_eps, 0.0, 0.0)), job.level - 1u)
             - field_density_m(F, spot_of(F, job, p - vec3<f32>(e_eps, 0.0, 0.0)), job.level - 1u);
      let ey = field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, e_eps, 0.0)), job.level - 1u)
             - field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, e_eps, 0.0)), job.level - 1u);
      let ez = field_density_m(F, spot_of(F, job, p + vec3<f32>(0.0, 0.0, e_eps)), job.level - 1u)
             - field_density_m(F, spot_of(F, job, p - vec3<f32>(0.0, 0.0, e_eps)), job.level - 1u);
      elder_n = safe_norm(vec3<f32>(ex, ey, ez));
      let em = field_material(F, s_hit, elder_n, h * 2.0);
      elder_c = em.rgb;
      elder_r = em.a;
      elder_b = bend * 0.5;
    }

    place[sid] = pack_place(p * (1.0 / 16.0), slide_amt);
    place[elder_from(F) + sid] = pack_elder(n, mat.rgb, elder_n, elder_c);
    look[sid] = vec2<u32>(pack_normals(n, mat.a, elder_r), pack_colour(mat.rgb) | pack_bend(bend, elder_b));
  }
}
`;

export const MOTE_CUT_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> pages : array<Page>;
@group(0) @binding(2) var<storage, read_write> drawing : Drawing;
@group(0) @binding(3) var<storage, read_write> blocks : array<u32>;
@group(0) @binding(4) var<storage, read> nodes : array<Node>;
@group(0) @binding(5) var<storage, read> table : array<u32>;
@group(0) @binding(6) var<storage, read_write> in_picture : InPicture;

fn eighth(o: u32) -> vec2<u32> {
  let m = 0x00330033u << (((o & 1u) * 2u) + (((o >> 1u) & 1u) * 8u));
  return select(vec2<u32>(0u, m), vec2<u32>(m, 0u), o < 4u);
}

fn solid_of(e: u32) -> vec2<u32> {
  return vec2<u32>(table[hull_from(F) + 2u * e], table[hull_from(F) + 2u * e + 1u]);
}

fn hang(at: u32, page_idx: u32, faces: u32, cube: u32) {
  if (at < arrayLength(&blocks)) {
    blocks[at] = page_idx | (faces << 22u) | (cube << 25u);
  }
}

fn hang_hull(index: u32, page: Page, n: Node) {
  let low = from_eye(F, page.origin);
  if (!in_view(F, low + vec3<f32>(page.size * 0.5), page.size * 0.8661)) { return; }
  var solid = solid_of(index);
  if ((n.state & OPEN) != 0u) {
    let kin = n.kin;
    var keep = vec2<u32>(0u);
    for (var o : u32 = 0u; o < 8u; o = o + 1u) {
      if (((kin >> o) & 1u) == 0u) { keep = keep | eighth(o); }
    }
    solid = solid & keep;
  }
  if ((solid.x | solid.y) == 0u) { return; }
  if (solid.x == 0xffffffffu && solid.y == 0xffffffffu) {
    hang(atomicAdd(&drawing.work.hull_blocks, 1u), index, 7u, 72u);
    return;
  }
  var rem0 = solid.x;
  var rem1 = solid.y;
  for (var o : u32 = 0u; o < 8u; o = o + 1u) {
    let m = 0x00330033u << (((o & 1u) * 2u) + (((o >> 1u) & 1u) * 8u));
    if (o < 4u && (rem0 & m) == m) {
      rem0 = rem0 & ~m;
      hang(atomicAdd(&drawing.work.hull_blocks, 1u), index, 7u, 64u + o);
    } else if (o >= 4u && (rem1 & m) == m) {
      rem1 = rem1 & ~m;
      hang(atomicAdd(&drawing.work.hull_blocks, 1u), index, 7u, 64u + o);
    }
  }
  var bits = rem0;
  while (bits != 0u) {
    let b = firstTrailingBit(bits);
    bits = bits & (bits - 1u);
    hang(atomicAdd(&drawing.work.hull_blocks, 1u), index, 7u, b);
  }
  bits = rem1;
  while (bits != 0u) {
    let b = firstTrailingBit(bits);
    bits = bits & (bits - 1u);
    hang(atomicAdd(&drawing.work.hull_blocks, 1u), index, 7u, b + 32u);
  }
}

@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
  let index = id.x;
  if (index >= F.pages) { return; }
  let n = nodes[index];
  if ((n.state & BUILT) == 0u) { return; }
  if (n.parent != NONE && (nodes[n.parent].state & OPEN) == 0u) { return; }
  let page = pages[index];
  if ((n.state & OPEN) != 0u) {
    hang_hull(index, page, n);
    return;
  }
  if (n.parent == NONE) { hang_hull(index, page, n); }
  if (page.count == 0u) { return; }

  let rel = from_eye(F, page.origin) + page.centre;
  let away = length(rel);
  if ((F.flags & DRAW_EVERY_PAGE) == 0u) {
    if (!in_view(F, rel, page.reach)) { return; }
  }

  var share : f32 = 1.0;
  if ((F.flags & DRAW_EVERY_SPLAT) == 0u) {
    let pixels = page.spacing * F.focal * (1.0 / max(away - page.reach, F.near));
    let ratio = pixels * (1.0 / max(F.spacing, 0.5));
    share = clamp(ratio * ratio, 0.0, 1.0);
  }
  let count = clamp(u32(ceil(share * f32(page.count))), 1u, page.count);
  let footprint = F.radius * page.spacing * sqrt(f32(page.count) * (1.0 / f32(count)));
  drawing.list[index] = vec2<u32>(bitcast<u32>(footprint), bitcast<u32>(n.slide));
  let pi = atomicAdd(&drawing.work.pages, 1u);
  if (pi < arrayLength(&in_picture.list)) {
    let middles = max(0.0, page.reach - page.spacing * (1.0 + SLIDE * n.slide));
    in_picture.list[pi] = pack_in_picture(index, count, middles);
  }
  atomicAdd(&drawing.work.splats, count);
}

@compute @workgroup_size(1)
fn finish() {
  let np = min(atomicLoad(&drawing.work.pages), u32(arrayLength(&in_picture.list)));
  in_picture.count = np;
  in_picture.x = (np + 63u) / 64u;
  in_picture.y = 1u;
  in_picture.z = 1u;
  atomicMin(&drawing.work.hull_blocks, u32(arrayLength(&blocks)));
  drawing.work.hull_corners = 18u;
}
`;

export const MOTE_HULL_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> pages : array<Page>;
@group(0) @binding(2) var<storage, read> blocks : array<u32>;

fn quad_uv(k: u32) -> vec2<f32> {
  switch (k) {
    case 0u: { return vec2<f32>(0.0, 0.0); }
    case 1u: { return vec2<f32>(1.0, 0.0); }
    case 2u: { return vec2<f32>(0.0, 1.0); }
    case 3u: { return vec2<f32>(0.0, 1.0); }
    case 4u: { return vec2<f32>(1.0, 0.0); }
    default: { return vec2<f32>(1.0, 1.0); }
  }
}

@vertex
fn corner(@builtin(vertex_index) v: u32, @builtin(instance_index) i: u32) -> @builtin(position) vec4<f32> {
  if (i >= arrayLength(&blocks)) { return vec4<f32>(0.0, 0.0, 0.0, 1.0); }
  let entry = blocks[i];
  if (((entry >> (22u + v / 6u)) & 1u) == 0u) { return vec4<f32>(0.0, 0.0, 0.0, 1.0); }
  let page = pages[entry & 0x3fffffu];
  let cube = entry >> 25u;
  let unit = page.size * 0.25;
  var edge = unit;
  var b = vec3<u32>(cube & 3u, (cube >> 2u) & 3u, cube >> 4u);
  if (cube >= 64u) {
    edge = 2.0 * unit;
    b = 2u * vec3<u32>(cube & 1u, (cube >> 1u) & 1u, (cube >> 2u) & 1u);
  }
  if (cube == 72u) { edge = 4.0 * unit; b = vec3<u32>(0u); }
  let low = from_eye(F, page.origin) + unit * vec3<f32>(b);
  let axis = v / 6u;
  let q = quad_uv(v % 6u);
  var p = vec3<f32>(0.0);
  let p_a = select(0.0, 1.0, low[axis] + 0.5 * edge < 0.0);
  let p_1 = select(-0.002, 1.002, q.x > 0.5);
  let p_2 = select(-0.002, 1.002, q.y > 0.5);
  if (axis == 0u) { p = vec3<f32>(p_a, p_1, p_2); }
  else if (axis == 1u) { p = vec3<f32>(p_2, p_a, p_1); }
  else { p = vec3<f32>(p_1, p_2, p_a); }
  let rel = low + edge * p;
  let z = dot(rel, F.ahead);
  return vec4<f32>(
    (dot(rel, F.right) * F.focal + F.shift.x * z) * (2.0 / max(F.width, 1.0)),
    (dot(rel, F.up) * F.focal - F.shift.y * z) * (2.0 / max(F.height, 1.0)),
    F.near,
    z
  );
}
`;

export const MOTE_BEHIND_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var hull : texture_depth_2d;
@group(0) @binding(2) var by_8 : texture_storage_2d<r32float, write>;
@group(0) @binding(3) var by_16 : texture_storage_2d<r32float, write>;
@group(0) @binding(4) var by_32 : texture_storage_2d<r32float, write>;
@group(0) @binding(5) var by_64 : texture_storage_2d<r32float, write>;
@group(0) @binding(6) var hull_least : texture_2d<f32>;
@group(0) @binding(7) var<storage, read> pages : array<Page>;
@group(0) @binding(8) var<storage, read> in_picture : InPicture;
@group(0) @binding(9) var<storage, read> table : array<u32>;
@group(0) @binding(10) var<storage, read_write> drawing : Drawing;

var<workgroup> least_d : array<f32, 64>;

@compute @workgroup_size(8, 8)
fn shrink(@builtin(workgroup_id) group: vec3<u32>, @builtin(local_invocation_id) at: vec3<u32>, @builtin(local_invocation_index) i: u32) {
  let size = vec2<i32>(i32(F.width), i32(F.height));
  let base = vec2<i32>((group.xy * 8u + at.xy) * 8u);
  var d : f32 = 1.0;
  for (var y : i32 = 0; y < 8; y = y + 1) {
    for (var x : i32 = 0; x < 8; x = x + 1) {
      let c = clamp(base + vec2<i32>(x, y), vec2<i32>(0), size - vec2<i32>(1));
      d = min(d, textureLoad(hull, c, 0));
    }
  }
  let p8 = group.xy * 8u + at.xy;
  textureStore(by_8, p8, vec4<f32>(d, 0.0, 0.0, 0.0));
  least_d[i] = d;
  workgroupBarrier();
  if ((at.x & 1u) == 0u && (at.y & 1u) == 0u) {
    d = min(min(d, least_d[i + 1u]), min(least_d[i + 8u], least_d[i + 9u]));
    least_d[i] = d;
    textureStore(by_16, p8 >> vec2<u32>(1u), vec4<f32>(d, 0.0, 0.0, 0.0));
  }
  workgroupBarrier();
  if ((at.x & 3u) == 0u && (at.y & 3u) == 0u) {
    d = min(min(d, least_d[i + 2u]), min(least_d[i + 16u], least_d[i + 18u]));
    least_d[i] = d;
    textureStore(by_32, p8 >> vec2<u32>(2u), vec4<f32>(d, 0.0, 0.0, 0.0));
  }
  workgroupBarrier();
  if (i == 0u) {
    d = min(min(d, least_d[4u]), min(least_d[32u], least_d[36u]));
    textureStore(by_64, group.xy, vec4<f32>(d, 0.0, 0.0, 0.0));
  }
}

@compute @workgroup_size(64)
fn pick(@builtin(global_invocation_id) id: vec3<u32>) {
  if (id.x >= in_picture.count) { return; }
  let entry = in_picture.list[id.x];
  let index = entry.x & 0x3fffffu;
  let count = (entry.x >> 22u) + 1u;
  let reach = bitcast<f32>(entry.y);
  let page = pages[index];
  let rel = from_eye(F, page.origin) + page.centre;
  let z = dot(rel, F.ahead);
  if (z > reach + F.near && (F.flags & DRAW_EVERY_PAGE) == 0u) {
    let scale = F.focal * (1.0 / z);
    let mid = axis_of(F) + vec2<f32>(dot(rel, F.right), -dot(rel, F.up)) * scale;
    let r = reach * scale;
    let lo = clamp(vec2<i32>(floor(mid - vec2<f32>(r))), vec2<i32>(0), vec2<i32>(i32(F.width) - 1, i32(F.height) - 1));
    let hi = clamp(vec2<i32>(floor(mid + vec2<f32>(r))), vec2<i32>(0), vec2<i32>(i32(F.width) - 1, i32(F.height) - 1));
    let span = max(hi.x - lo.x, hi.y - lo.y);
    var mip : i32 = 0;
    if (span > 64) { mip = 3; }
    else if (span > 32) { mip = 2; }
    else if (span > 16) { mip = 1; }
    let div_s = 8 << u32(mip);
    let t_lo = lo / vec2<i32>(div_s);
    let t_hi = hi / vec2<i32>(div_s);
    let max_dim = textureDimensions(hull_least, mip) - vec2<u32>(1u);
    var least_h : f32 = 1.0;
    for (var y : i32 = t_lo.y; y <= min(t_hi.y, t_lo.y + 1); y = y + 1) {
      for (var x : i32 = t_lo.x; x <= min(t_hi.x, t_lo.x + 1); x = x + 1) {
        let uv = min(vec2<u32>(u32(max(x, 0)), u32(max(y, 0))), max_dim);
        least_h = min(least_h, textureLoad(hull_least, uv, mip).x);
      }
    }
    if (least_h * (z - reach) > F.near) { return; }
  }
  let n_chunks = (count + CHUNK - 1u) / CHUNK;
  let first = atomicAdd(&drawing.work.batches, n_chunks);
  for (var k : u32 = 0u; k < n_chunks; k = k + 1u) {
    let at = F.pages + first + k;
    if (at < arrayLength(&drawing.list)) {
      let live = min(CHUNK, count - k * CHUNK);
      let cidx = table[chunks_from(F) + index * 8u + k];
      drawing.list[at] = pack_batch(index, cidx, live);
    }
  }
}

@compute @workgroup_size(1)
fn finish() {
  let b = min(atomicLoad(&drawing.work.batches), u32(arrayLength(&drawing.list)) - F.pages);
  drawing.work.x = min(256u, b);
  drawing.work.y = (b + 255u) / 256u;
  drawing.work.z = 1u;
}
`;

export const MOTE_SPLAT_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> pages : array<Page>;
@group(0) @binding(2) var<storage, read> drawing : DrawingRead;
@group(0) @binding(3) var<storage, read> place : array<u32>;
@group(0) @binding(4) var<storage, read> look : array<vec2<u32>>;
@group(0) @binding(5) var<storage, read_write> seen : array<Pixel>;
@group(0) @binding(6) var hull : texture_depth_2d;
@group(0) @binding(7) var<storage, read_write> wide : Wide;
@group(0) @binding(8) var<storage, read_write> ties : Ties;

const MOST_TRIES : u32 = 1024u;

fn offer(pixel: u32, id: u32, nearness: f32) {
  let key = bitcast<u32>(nearness);
  if (atomicLoad(&seen[pixel].nearness) > key) { return; }
  let number = id | PUT;
  var held = atomicLoad(&seen[pixel].number);
  let before = atomicMax(&seen[nearest32_after(pixel, held)].nearness, key);
  if (before == key) {
    let k = atomicAdd(&ties.count, 1u);
    if (k < arrayLength(&ties.list)) { ties.list[k] = vec4<u32>(pixel, number, key, 0u); }
  }
  if (before >= key) { return; }
  for (var tries : u32 = 0u; tries < MOST_TRIES; tries = tries + 1u) {
    let put = atomicCompareExchangeWeak(&seen[pixel].number, held, number);
    if (put.exchanged) { return; }
    held = put.old_value;
    if (atomicOr(&seen[nearest32_after(pixel, held)].nearness, 0u) != key) { return; }
  }
}

@compute @workgroup_size(64)
fn main(@builtin(workgroup_id) group: vec3<u32>, @builtin(local_invocation_index) i: u32) {
  let batch = group.y * 256u + group.x;
  if (batch >= drawing.work.batches) { return; }
  let entry = drawing.list[F.pages + batch];
  if (i > (entry.y >> 24u)) { return; }
  let index = entry.x;
  let draw = drawing.list[index];
  let id = (entry.y & 0xffffffu) * CHUNK + i;
  let word = place[id];
  var rel = from_eye(F, pages[index].origin) + pages[index].size * unpack_place(word);
  let slide = bitcast<f32>(draw.y);
  var normal = unpack_normal(look[id].x);
  if (slide < 1.0) {
    let way = elder_normal(place[elder_from(F) + id], normal);
    rel = rel + way * (unpack_slide(word) * pages[index].spacing * (1.0 - slide));
    normal = safe_norm(mix(way, normal, slide));
  }
  let z = dot(rel, F.ahead);
  let footprint = bitcast<f32>(draw.x);
  if (z < footprint || footprint * F.focal > F.widest * z) {
    if (z + footprint > F.near) {
      let w = atomicAdd(&wide.count, 1u);
      if (w < arrayLength(&wide.ids)) { wide.ids[w] = id; }
    }
    return;
  }
  let inv_z = 1.0 / z;
  let scale = F.focal * inv_z;
  let at = axis_of(F) + vec2<f32>(dot(rel, F.right), -dot(rel, F.up)) * scale;
  let r = footprint * scale;
  let size = vec2<i32>(i32(F.width), i32(F.height));
  let row = u32(size.x);
  let home = vec2<i32>(floor(at));
  let on_screen = all(home >= vec2<i32>(0)) && all(home < size);
  if (on_screen && textureLoad(hull, home, 0) * z > F.near) { return; }
  if (r < 0.7072) {
    if (on_screen) { offer(u32(home.y) * row + u32(home.x), id, inv_z); }
    return;
  }

  let bend = min(unpack_bend(look[id].y, slide) * (1.0 / max(pages[index].spacing, 0.01)), 0.30 * (1.0 / max(footprint, 1e-4)));
  let far2 = dot(rel, rel);
  let d = dot(normal, rel);
  if (d >= min(bend * footprint, 0.30) * sqrt(far2)) { return; }

  let side = vec2<f32>(dot(rel, F.right), dot(rel, F.up));
  let n2 = vec2<f32>(dot(normal, F.right), dot(normal, F.up));
  let n_ahead = dot(normal, F.ahead);
  let tilt = side * inv_z;
  let faces = n2 - tilt * n_ahead;
  let sunk = 0.5 * bend * footprint;
  let nearest = max(F.near, z - footprint * (sqrt(max(0.0, 1.0 - n_ahead * n_ahead)) + sunk * abs(n_ahead)));
  let across = sqrt(max(vec2<f32>(0.0), vec2<f32>(1.0) + tilt * tilt - faces * faces)) + abs(faces) * sunk;
  let reach = min(vec2<f32>(r), across * (footprint * F.focal * (1.0 / nearest) * 1.001 + 0.002));
  let lo = max(vec2<i32>(ceil(at - reach - vec2<f32>(0.5))), vec2<i32>(0));
  let hi = min(vec2<i32>(floor(at + reach - vec2<f32>(0.5))), size - vec2<i32>(1));

  let inv_f = 1.0 / max(F.focal, 1.0);
  let k = bend * far2 - 2.0 * d;
  let turn = bend * side - n2;
  let rise = 2.0 * inv_z * (bend * d * side - (bend * far2 - d) * n2);
  let base = d * inv_z;
  let dims = max(hi - lo + vec2<i32>(1), vec2<i32>(0));
  var p = lo;
  for (var left : i32 = dims.x * dims.y; left > 0; left = left - 1) {
    let pixel = p;
    p.x = p.x + 1;
    if (p.x > hi.x) { p = vec2<i32>(lo.x, p.y + 1); }
    let way = vec2<f32>(f32(pixel.x) + 0.5 - at.x, at.y - f32(pixel.y) - 0.5) * inv_f;
    var g : f32 = 0.0;
    if (bend > 1e-6 && abs(k) > 1e-6) {
      let turned = dot(way, turn);
      let under = base * base + dot(way, rise) + turned * turned - bend * k * dot(way, way);
      if (under < 0.0) { continue; }
      g = (turned + sqrt(under) + base) * (1.0 / k);
    } else if (abs(d) > 1e-6) {
      g = dot(way, n2) * (1.0 / d);
    } else {
      continue;
    }
    let there = inv_z + g;
    if (there <= 0.0) { continue; }
    let off = vec3<f32>(way - side * g, z * g);
    if (dot(off, off) <= footprint * footprint * there * there) {
      offer(u32(pixel.y) * row + u32(pixel.x), id, there);
    }
  }
}
`;

export const MOTE_WIDE_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> pages : array<Page>;
@group(0) @binding(2) var<storage, read> drawing : DrawingRead;
@group(0) @binding(3) var<storage, read> owners : array<u32>;
@group(0) @binding(4) var<storage, read> place : array<u32>;
@group(0) @binding(5) var<storage, read> look : array<vec2<u32>>;
@group(0) @binding(6) var<storage, read> wide : WideRead;
@group(0) @binding(7) var<storage, read_write> seen : array<Pixel>;
@group(0) @binding(8) var hull : texture_depth_2d;
@group(0) @binding(9) var<storage, read_write> ties : Ties;

const MOST_TRIES : u32 = 1024u;

fn offer(pixel: u32, id: u32, nearness: f32) {
  let key = bitcast<u32>(nearness);
  if (atomicLoad(&seen[pixel].nearness) > key) { return; }
  let number = id | PUT;
  var held = atomicLoad(&seen[pixel].number);
  let before = atomicMax(&seen[nearest32_after(pixel, held)].nearness, key);
  if (before == key) {
    let k = atomicAdd(&ties.count, 1u);
    if (k < arrayLength(&ties.list)) { ties.list[k] = vec4<u32>(pixel, number, key, 0u); }
  }
  if (before >= key) { return; }
  for (var tries : u32 = 0u; tries < MOST_TRIES; tries = tries + 1u) {
    let put = atomicCompareExchangeWeak(&seen[pixel].number, held, number);
    if (put.exchanged) { return; }
    held = put.old_value;
    if (atomicOr(&seen[nearest32_after(pixel, held)].nearness, 0u) != key) { return; }
  }
}

fn wide_quad(v: u32) -> vec2<f32> {
  switch (v) {
    case 0u: { return vec2<f32>(-1.0, -1.0); }
    case 1u: { return vec2<f32>(1.0, -1.0); }
    case 2u: { return vec2<f32>(-1.0, 1.0); }
    case 3u: { return vec2<f32>(-1.0, 1.0); }
    case 4u: { return vec2<f32>(1.0, -1.0); }
    default: { return vec2<f32>(1.0, 1.0); }
  }
}

struct Disc {
  @builtin(position) at : vec4<f32>,
  @location(0) @interpolate(flat) rel : vec3<f32>,
  @location(1) @interpolate(flat) normal : vec3<f32>,
  @location(2) @interpolate(flat) radius : f32,
  @location(3) @interpolate(flat) id : u32,
  @location(4) @interpolate(flat) bend : f32,
};

@vertex
fn corner(@builtin(vertex_index) v: u32, @builtin(instance_index) i: u32) -> Disc {
  var out : Disc;
  out.at = vec4<f32>(2.0, 2.0, 2.0, 1.0);
  if (i >= arrayLength(&wide.ids)) { return out; }
  let id = wide.ids[i];
  let index = owners[id / CHUNK];
  let page = pages[index];
  let word = place[id];
  let slide = bitcast<f32>(drawing.list[index].y);
  let own = unpack_normal(look[id].x);
  let way = elder_normal(place[elder_from(F) + id], own);
  let normal = safe_norm(mix(way, own, slide));
  let rel = from_eye(F, page.origin) + page.size * unpack_place(word) + way * (unpack_slide(word) * page.spacing * (1.0 - slide));
  let radius = bitcast<f32>(drawing.list[index].x);
  let q = wide_quad(v);
  var low = vec2<f32>(-1.0);
  var high = vec2<f32>(1.0);
  let z = dot(rel, F.ahead);
  if (z > radius * 1.05 + F.near) {
    let side = vec2<f32>(dot(rel, F.right), dot(rel, F.up));
    let scale = vec2<f32>(2.0 * F.focal * (1.0 / max(F.width, 1.0)), 2.0 * F.focal * (1.0 / max(F.height, 1.0)));
    let a = (side - vec2<f32>(radius)) * scale;
    let b = (side + vec2<f32>(radius)) * scale;
    let shifted = vec2<f32>(2.0 * F.shift.x * (1.0 / max(F.width, 1.0)), -2.0 * F.shift.y * (1.0 / max(F.height, 1.0)));
    low = max(low, min(a * (1.0 / (z - radius)), a * (1.0 / (z + radius))) + shifted);
    high = min(high, max(b * (1.0 / (z - radius)), b * (1.0 / (z + radius))) + shifted);
  }
  out.bend = min(unpack_bend(look[id].y, slide) * (1.0 / max(page.spacing, 0.01)), 0.30 * (1.0 / max(radius, 1e-4)));
  if (dot(normal, rel) >= min(out.bend * radius, 0.30) * length(rel) || any(low >= high)) {
    return out;
  }
  out.at = vec4<f32>(mix(low, high, q * 0.5 + vec2<f32>(0.5)), 0.5, 1.0);
  out.rel = rel;
  out.normal = normal;
  out.radius = radius;
  out.id = id;
  return out;
}

@fragment
fn show(in: Disc, @builtin(sample_mask) covered: u32) {
  if (covered == 0u) { return; }
  let inv_f = 1.0 / max(F.focal, 1.0);
  let ax = axis_of(F);
  let ray = F.ahead + (F.right * (in.at.x - ax.x) + F.up * (ax.y - in.at.y)) * inv_f;
  let t = meet_splat(in.rel, in.normal, in.bend, in.radius, ray);
  if (t < F.near) { return; }
  let p = vec2<u32>(in.at.xy);
  if (p.x >= u32(F.width) || p.y >= u32(F.height)) { return; }
  if (textureLoad(hull, vec2<i32>(p), 0) * t > F.near) { return; }
  offer(p.y * u32(F.width) + p.x, in.id, 1.0 / t);
}
`;

export const MOTE_TIES_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<storage, read_write> seen : array<Pixel>;
@group(0) @binding(1) var<storage, read> ties : TiesRead;

@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
  if (id.x >= min(ties.count, u32(arrayLength(&ties.list)))) { return; }
  let tie = ties.list[id.x];
  if (tie.x < arrayLength(&seen) && atomicLoad(&seen[tie.x].nearness) == tie.z) {
    atomicMax(&seen[tie.x].number, tie.y);
  }
}
`;

export const MOTE_SHADE_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
struct PixelRead { number : u32, nearness : u32 };

@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var<storage, read> seen : array<PixelRead>;
@group(0) @binding(2) var<storage, read> look : array<vec2<u32>>;
@group(0) @binding(3) var picture : texture_storage_2d<rgba16float, write>;
@group(0) @binding(4) var offsets : texture_storage_2d<rg32uint, write>;
@group(0) @binding(5) var<storage, read> pages : array<Page>;
@group(0) @binding(6) var<storage, read> place : array<u32>;
@group(0) @binding(7) var hull : texture_depth_2d;
@group(0) @binding(8) var<storage, read_write> meter : array<atomic<u32>>;
@group(0) @binding(9) var<storage, read> drawing : DrawingRead;
@group(0) @binding(10) var<storage, read> owners : array<u32>;
@group(0) @binding(11) var<storage, read_write> sight : array<u32>;

fn page_tint(p: u32) -> vec3<f32> {
  let h = hash(p + 1u);
  return vec3<f32>(unit_f(h), unit_f(hash(h)), unit_f(hash(h ^ 0x5bd1e995u))) * 0.75 + vec3<f32>(0.2);
}

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
  let w = u32(F.width);
  let h = u32(F.height);
  if (id.x >= w || id.y >= h) { return; }
  let inv_f = 1.0 / max(F.focal, 1.0);
  let ax = axis_of(F);
  let ray = F.ahead + (F.right * (f32(id.x) + 0.5 - ax.x) + F.up * (ax.y - f32(id.y) - 0.5)) * inv_f;
  let ray_dir = safe_norm(ray);
  let pidx = id.y * w + id.x;

  var px = seen[pidx];
  var nearness = bitcast<f32>(px.nearness);
  var sid = px.number & NUMBER;
  var closed = false;

  // 1-pixel gap closing against the interior solid hull (strictly matches mote-ref).
  if (px.number == 0u && (F.flags & NO_CLOSING) == 0u) {
    let hd = textureLoad(hull, vec2<i32>(id.xy), 0);
    if (hd > 0.0) {
      let best_px_x = i32(id.x);
      let best_px_y = i32(id.y);
      var best_n : f32 = 0.0;
      for (var oy : i32 = -1; oy <= 1; oy = oy + 1) {
        for (var ox : i32 = -1; ox <= 1; ox = ox + 1) {
          if (ox == 0 && oy == 0) { continue; }
          let nx = best_px_x + ox;
          let ny = best_px_y + oy;
          if (nx < 0 || ny < 0 || nx >= i32(w) || ny >= i32(h)) { continue; }
          let np = seen[u32(ny) * w + u32(nx)];
          if (np.number != 0u) {
            let nn = bitcast<f32>(np.nearness);
            if (nn > best_n) {
              best_n = nn;
              px = np;
              sid = np.number & NUMBER;
              nearness = nn;
              closed = true;
            }
          }
        }
      }
      if (closed) {
        atomicAdd(&meter[0], 1u);
      } else {
        atomicAdd(&meter[1], 1u);
      }
    }
  }

  if (px.number == 0u || nearness <= 0.0) {
    var sky = world_sky_at(F, ray_dir);
    if (F.scene_mode == 1u && ray_dir.y < -0.002 && (F.flags & MAGENTA_SKY) == 0u) {
      let eye_y = f32(F.eye_at.y) * F.unit + F.eye_rest.y;
      if (eye_y > 0.0) {
        let t_lake = -eye_y / ray_dir.y;
        if (t_lake > 0.2 && t_lake < 260.0) {
          let lp = (vec3<f32>(F.eye_at) * F.unit + F.eye_rest) + ray_dir * t_lake;
          let rf = exp(-t_lake * 0.022);
          let rw1 = (sin(lp.x * 0.85 + F.time * 1.45) * 0.018 + cos(lp.z * 1.15 - F.time * 1.15) * 0.016) * rf;
          let wn = safe_norm(vec3<f32>(rw1, 1.0, -rw1 * 0.7));
          let rdir = reflect(ray_dir, wn);
          let sref = world_sky_at(F, vec3<f32>(rdir.x, max(0.01, rdir.y), rdir.z));
          let fres = 0.03 + 0.94 * pow(max(1e-5, 1.0 - max(0.0, dot(-ray_dir, wn))), 5.0);
          let sh = select(1.0, caldera_shadow(lp, safe_norm(F.sun)), (F.flags & NO_SHADOWS) == 0u);
          let hv = safe_norm(safe_norm(F.sun) - ray_dir);
          let spec = pow(max(1e-5, dot(wn, hv)), 240.0) * 10.0 * sh * vec3<f32>(1.25, 0.56, 0.22);
          sky = mix(vec3<f32>(0.005, 0.024, 0.036) * (0.28 + 0.72 * sh), sref * (0.36 + 0.64 * sh), fres * 0.88) + spec;
        }
      }
    }
    textureStore(picture, id.xy, vec4<f32>(sky, 0.0));
    textureStore(offsets, id.xy, vec4<u32>(0u));
    return;
  }

  let page_idx = owners[sid / CHUNK];
  sight[page_idx] = F.clock;
  let pg = pages[page_idx];
  let slide = bitcast<f32>(drawing.list[page_idx].y);
  let lk = look[sid];
  let own_n = unpack_normal(lk.x);
  let own_c = unpack_colour(lk.y);
  let ew = place[elder_from(F) + sid];
  let n = select(safe_norm(mix(elder_normal(ew, own_n), own_n, slide)), own_n, slide >= 0.999);
  var albedo = select(mix(elder_colour(ew, own_c), own_c, slide), own_c, slide >= 0.999);
  let rough = clamp(unpack_rough(lk.x, slide), 0.08, 0.98);
  if ((F.flags & SHOW_PAGES) != 0u) {
    albedo = page_tint(page_idx);
  }

  let t = 1.0 / nearness;
  let hit_rel = ray * t;
  let sun_dir = safe_norm(F.sun);
  let view_dir = -ray_dir;
  let ndl = max(0.0, dot(n, sun_dir));
  var sh : f32 = 1.0;
  if ((F.flags & NO_SHADOWS) == 0u && F.scene_mode == 1u) {
    let wpos = vec3<f32>(F.eye_at) * F.unit + F.eye_rest + hit_rel;
    sh = caldera_shadow(wpos, sun_dir);
  }

  let sun_tint = mix(vec3<f32>(1.38, 0.48, 0.16), vec3<f32>(1.08, 0.94, 0.78), clamp(sun_dir.y * 2.0, 0.0, 1.0));
  let hv = safe_norm(sun_dir + view_dir);
  let ndh = max(0.0, dot(n, hv));
  let ndv = max(0.001, dot(n, view_dir));
  let a = rough * rough;
  let a2 = a * a;
  let den = ndh * ndh * (a2 - 1.0) + 1.0;
  let d_ggx = a2 * (1.0 / max(3.14159265 * den * den, 0.0001));
  let fres = 0.04 + 0.96 * pow(max(1e-5, 1.0 - max(0.0, dot(hv, view_dir))), 5.0);
  let spec = sun_tint * (d_ggx * fres * ndl * sh * 0.30 * (1.0 / max(ndv, 0.25)));

  let up_dir = select(vec3<f32>(0.0, 1.0, 0.0), safe_norm(vec3<f32>(F.eye_at) * F.unit + F.eye_rest + hit_rel), F.scene_mode == 0u);
  let sky_f = clamp(0.5 + 0.5 * dot(n, up_dir), 0.0, 1.0);
  let sky_amb = mix(vec3<f32>(0.04, 0.06, 0.14), vec3<f32>(0.12, 0.20, 0.42), sky_f) * 0.58;
  let bounce = vec3<f32>(0.11, 0.065, 0.04) * F.bounce * clamp(0.5 - 0.5 * dot(n, up_dir), 0.0, 1.0);
  var col = albedo * (sun_tint * (ndl * sh * 2.15) + sky_amb + bounce) + spec;

  // Aerial perspective haze matching distance scale.
  let haze_scale = select(0.0042, 0.000018, F.scene_mode == 0u);
  let hz = clamp(1.0 - exp(-t * haze_scale * max(F.haze, 0.05)), 0.0, 0.78);
  let fog_col = world_sky_at(F, ray_dir);
  col = mix(col, fog_col, hz);

  // Pack subpixel splat offset + spacing + normal for plane-fitting filter.
  let word = place[sid];
  let splat_rel = from_eye(F, pg.origin) + pg.size * unpack_place(word);
  let sz = max(dot(splat_rel, F.ahead), F.near);
  let s_at = ax + vec2<f32>(dot(splat_rel, F.right), -dot(splat_rel, F.up)) * (F.focal * (1.0 / sz));
  let off = clamp((s_at - (vec2<f32>(f32(id.x), f32(id.y)) + vec2<f32>(0.5))) * (1.0 / 16.0) + vec2<f32>(0.5), vec2<f32>(0.0), vec2<f32>(1.0));
  let apart = u32(clamp(pg.spacing * F.focal * (1.0 / sz) * 16.0, 0.0, 255.0));
  let off_w = u32(round(off.x * 4095.0)) | (u32(round(off.y * 4095.0)) << 12u) | (apart << 24u);
  let n_w = pack4x8snorm(vec4<f32>(n, 0.0));

  textureStore(picture, id.xy, vec4<f32>(col, nearness * F.deep));
  textureStore(offsets, id.xy, vec4<u32>(off_w, n_w, 0u, 0u));
}
`;

// Exact plane-fitting depth- & normal-aware bilateral filter (3merillon/mote filter.wgsl).
export const MOTE_FILTER_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var<uniform> F : Frame;
@group(0) @binding(1) var picture : texture_2d<f32>;
@group(0) @binding(2) var offsets : texture_2d<u32>;
@group(0) @binding(3) var smoothed : texture_storage_2d<rgba16float, write>;

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
  if (id.x >= u32(F.width) || id.y >= u32(F.height)) { return; }
  let p = vec2<i32>(id.xy);
  let own = textureLoad(picture, p, 0);
  if (own.w == 0.0 || (F.flags & NO_FILTER) != 0u) {
    textureStore(smoothed, id.xy, own);
    return;
  }
  let last = vec2<i32>(i32(F.width) - 1, i32(F.height) - 1);
  var sum = vec3<f32>(0.0);
  var weights : f32 = 0.0;
  var lean = vec2<f32>(0.0);
  var spread = vec3<f32>(0.0);
  var along_x = vec3<f32>(0.0);
  var along_y = vec3<f32>(0.0);
  var lowest = own.rgb;
  var highest = own.rgb;

  let here = textureLoad(offsets, p, 0);
  let apart = f32(here.x >> 24u) * (1.0 / 16.0);
  let facing = unpack4x8snorm(here.y).xyz;
  let wide = select(1, 2, apart > 1.15);
  let reach = max(F.blend, 0.42 * min(apart, 2.2));
  let inv_2r2 = 0.5 / max(reach * reach, 1e-4);

  for (var y : i32 = -wide; y <= wide; y = y + 1) {
    for (var x : i32 = -wide; x <= wide; x = x + 1) {
      let step_v = vec2<i32>(x, y);
      let q = clamp(p + step_v, vec2<i32>(0), last);
      let c = textureLoad(picture, q, 0);
      if (abs(c.w - own.w) > 0.04 * own.w) { continue; }
      let there = textureLoad(offsets, q, 0);
      let alike = clamp((dot(facing, unpack4x8snorm(there.y).xyz) - 0.35) * 3.0, 0.0, 1.0);
      if (alike <= 0.0) { continue; }
      let word = there.x;
      let off = (vec2<f32>(f32(word & 4095u), f32((word >> 12u) & 4095u)) * (1.0 / 4095.0) - vec2<f32>(0.5)) * 16.0 + vec2<f32>(step_v);
      let w = (exp(-dot(off, off) * inv_2r2) + 1e-4) * alike;
      sum = sum + c.rgb * w;
      weights = weights + w;
      lean = lean + off * w;
      spread = spread + vec3<f32>(off.x * off.x, off.x * off.y, off.y * off.y) * w;
      along_x = along_x + c.rgb * (off.x * w);
      along_y = along_y + c.rgb * (off.y * w);
      lowest = min(lowest, c.rgb);
      highest = max(highest, c.rgb);
    }
  }
  if (weights <= 1e-6) {
    textureStore(smoothed, id.xy, own);
    return;
  }
  let inv_w = 1.0 / weights;
  let mean = sum * inv_w;
  let m = lean * inv_w;
  let v = spread * inv_w - vec3<f32>(m.x * m.x, m.x * m.y, m.y * m.y) + vec3<f32>(0.03, 0.0, 0.03);
  let cx = along_x * inv_w - mean * m.x;
  let cy = along_y * inv_w - mean * m.y;
  let det = v.x * v.z - v.y * v.y;
  var plane = mean;
  if (abs(det) > 1e-6) {
    let inv_d = 1.0 / det;
    plane = mean - (cx * v.z - cy * v.y) * (inv_d * m.x) - (cy * v.x - cx * v.y) * (inv_d * m.y);
  }
  textureStore(smoothed, id.xy, vec4<f32>(clamp(plane, lowest, highest), own.w));
}
`;

export const MOTE_PRESENT_WGSL = MOTE_COMMON_WGSL + /* wgsl */ `
@group(0) @binding(0) var smoothed : texture_2d<f32>;
@group(0) @binding(1) var samp : sampler;
@group(0) @binding(2) var<uniform> F : Frame;

struct VsOut {
  @builtin(position) at : vec4<f32>,
  @location(0) uv : vec2<f32>,
};

@vertex
fn corner(@builtin(vertex_index) v: u32) -> VsOut {
  let x = f32((v & 1u) << 2u) - 1.0;
  let y = f32((v & 2u) << 1u) - 1.0;
  var out : VsOut;
  out.at = vec4<f32>(x, y, 0.0, 1.0);
  out.uv = vec2<f32>(x * 0.5 + 0.5, 0.5 - y * 0.5);
  return out;
}

@fragment
fn show(in: VsOut) -> @location(0) vec4<f32> {
  let lin = textureSampleLevel(smoothed, samp, in.uv, 0.0).rgb;
  var col = agx_tonemap(lin, F.exposure);
  let px = vec2<u32>(in.at.xy);
  let grain = (unit_f(hash2(px.x, px.y ^ F.turn)) - 0.5) * (1.0 / 255.0);
  return vec4<f32>(clamp(col + vec3<f32>(grain), vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
`;

export const MOTE_ALL_SHADERS = Object.freeze({
  common: MOTE_COMMON_WGSL,
  empty: MOTE_EMPTY_WGSL,
  choose: MOTE_CHOOSE_WGSL,
  emit: MOTE_EMIT_WGSL,
  cut: MOTE_CUT_WGSL,
  hull: MOTE_HULL_WGSL,
  behind: MOTE_BEHIND_WGSL,
  splat: MOTE_SPLAT_WGSL,
  wide: MOTE_WIDE_WGSL,
  ties: MOTE_TIES_WGSL,
  shade: MOTE_SHADE_WGSL,
  filter: MOTE_FILTER_WGSL,
  present: MOTE_PRESENT_WGSL,
});
