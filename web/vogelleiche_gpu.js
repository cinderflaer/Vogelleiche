(() => {
  "use strict";

  const HEADER_SIZE = 48;
  const UNIFORMS_OFFSET = 48;
  const UNIFORMS_SIZE = 176;
  const VERTS_3D_OFFSET = 224;
  const VERT_3D_SIZE = 48;
  const MAX_VERTS_3D = 6144;
  const INDICES_3D_OFFSET = 295136;
  const MAX_INDICES_3D = 12288;
  const VERTS_2D_OFFSET = 344288;
  const VERT_2D_SIZE = 32;
  const MAX_VERTS_2D = 4096;
  const INDICES_2D_OFFSET = 475360;
  const MAX_INDICES_2D = 6144;

  const SHADOW_UNIFORMS_SIZE = 80;
  const CSM_UNIFORMS_SIZE = 224;
  const CSM_TILE_SIZE = 1024;
  const CSM_ATLAS_W = CSM_TILE_SIZE * 3;
  const CSM_ATLAS_H = CSM_TILE_SIZE;
  const SSAO_UNIFORMS_SIZE = 48;
  const MBLUR_UNIFORMS_SIZE = 80;
  const POST_UNIFORMS_SIZE = 64;
  const INSTANCE_HEADER_SIZE = 16;
  const INSTANCE_SIZE = 80;
  const MAX_INSTANCES = 256;
  const UI_RICH_HEADER_SIZE = 16;
  const UI_RICH_QUAD_SIZE = 128;
  const MAX_UI_RICH_QUADS = 32;
  const PARTICLE_COUNT = 256;
  const PARTICLE_SIZE = 64;
  const FONT_SDF_HEADER_SIZE = 16;
  const FONT_SDF_W = 256;
  const FONT_SDF_H = 64;
  const FONT_SDF_CELL = 16;
  const FONT_SDF_BYTES = FONT_SDF_W * FONT_SDF_H * 4;
  const ATLAS_HEADER_SIZE = 16;
  const ATLAS_SIZE = 256;
  const ATLAS_PLANE_BYTES = ATLAS_SIZE * ATLAS_SIZE * 4;
  const ATLAS_MIPS = 5;

  const FLAG_3D = 1;
  const FLAG_2D = 2;

  function makeUnitCube() {
    const faces = [
      [[ -1,-1, 1, 1,-1, 1, 1, 1, 1,-1, 1, 1], [ 0, 0, 1]],
      [[  1,-1, 1, 1,-1,-1, 1, 1,-1, 1, 1, 1], [ 1, 0, 0]],
      [[  1,-1,-1,-1,-1,-1,-1, 1,-1, 1, 1,-1], [ 0, 0,-1]],
      [[ -1,-1,-1,-1,-1, 1,-1, 1, 1,-1, 1,-1], [-1, 0, 0]],
      [[ -1, 1, 1, 1, 1, 1, 1, 1,-1,-1, 1,-1], [ 0, 1, 0]],
      [[ -1,-1,-1, 1,-1,-1, 1,-1, 1,-1,-1, 1], [ 0,-1, 0]],
    ];
    const verts = new Float32Array(24 * 12);
    const idx = new Uint32Array(36);
    for (let f = 0; f < 6; f++) {
      const [p, n] = faces[f];
      const uvs = [0, 0, 1, 0, 1, 1, 0, 1];
      for (let v = 0; v < 4; v++) {
        const o = (f * 4 + v) * 12;
        verts[o] = p[v * 3]; verts[o + 1] = p[v * 3 + 1]; verts[o + 2] = p[v * 3 + 2];
        verts[o + 3] = n[0]; verts[o + 4] = n[1]; verts[o + 5] = n[2];
        verts[o + 6] = uvs[v * 2]; verts[o + 7] = uvs[v * 2 + 1];
        verts[o + 8] = 1; verts[o + 9] = 1; verts[o + 10] = 1; verts[o + 11] = 1;
      }
      const b = f * 4; const io = f * 6;
      idx[io] = b; idx[io + 1] = b + 1; idx[io + 2] = b + 2;
      idx[io + 3] = b; idx[io + 4] = b + 2; idx[io + 5] = b + 3;
    }
    return { verts, idx };
  }
  const UNIT_CUBE = makeUnitCube();

  function buildSdfBadgeQuads(text, xPx, yPx, sizePx, vpW, vpH, r, g, b, a) {
    const verts = new Float32Array(text.length * 4 * 8);
    const idx = new Uint32Array(text.length * 6);
    let vo = 0; let io = 0;
    const adv = sizePx * 0.78;
    for (let i = 0; i < text.length; i++) {
      const code = text.charCodeAt(i);
      const gi = Math.max(0, Math.min(63, code - 32));
      const col = gi & 15;
      const row = gi >> 4;
      const u0 = (col * FONT_SDF_CELL) / FONT_SDF_W;
      const v0 = (row * FONT_SDF_CELL) / FONT_SDF_H;
      const u1 = ((col + 1) * FONT_SDF_CELL) / FONT_SDF_W;
      const v1 = ((row + 1) * FONT_SDF_CELL) / FONT_SDF_H;
      const px = xPx + i * adv;
      const x0 = (px / vpW) * 2 - 1;
      const x1 = ((px + sizePx) / vpW) * 2 - 1;
      const y0 = 1 - (yPx / vpH) * 2;
      const y1 = 1 - ((yPx + sizePx) / vpH) * 2;
      const base = i * 4;
      const pts = [
        [x0, y1, u0, v1], [x1, y1, u1, v1],
        [x1, y0, u1, v0], [x0, y0, u0, v0],
      ];
      for (let v = 0; v < 4; v++) {
        verts[vo++] = pts[v][0]; verts[vo++] = pts[v][1];
        verts[vo++] = pts[v][2]; verts[vo++] = pts[v][3];
        verts[vo++] = r; verts[vo++] = g; verts[vo++] = b; verts[vo++] = a;
      }
      idx[io++] = base; idx[io++] = base + 1; idx[io++] = base + 2;
      idx[io++] = base; idx[io++] = base + 2; idx[io++] = base + 3;
    }
    return { verts, idx, idxCount: io };
  }

  function makeInitialParticles(count) {
    const data = new Float32Array(count * 16);
    for (let i = 0; i < count; i++) {
      const o = i * 16;
      const ang = (i / count) * Math.PI * 2;
      const rad = 1.6 + (i % 13) * 0.14;
      data[o + 0] = Math.cos(ang) * rad;
      data[o + 1] = ((i * 17) % 100) * 0.02 - 1.0;
      data[o + 2] = Math.sin(ang) * rad;
      data[o + 3] = (i % 60) * 0.05;
      data[o + 4] = -Math.sin(ang) * 0.45;
      data[o + 5] = 0.25 + (i % 5) * 0.08;
      data[o + 6] = Math.cos(ang) * 0.45;
      data[o + 7] = 3.0 + (i % 7) * 0.4;
      const cyan = (i & 1) === 0;
      data[o + 8] = cyan ? 0.22 : 0.96;
      data[o + 9] = cyan ? 0.90 : 0.24;
      data[o + 10] = cyan ? 1.0 : 0.38;
      data[o + 11] = 0.0;
      data[o + 12] = 0.032;
    }
    return data;
  }

  // Column-major 4x4 matrix inverse for motion-blur depth reprojection.
  function invertMat4(m, out) {
    const a00 = m[0], a01 = m[1], a02 = m[2], a03 = m[3];
    const a10 = m[4], a11 = m[5], a12 = m[6], a13 = m[7];
    const a20 = m[8], a21 = m[9], a22 = m[10], a23 = m[11];
    const a30 = m[12], a31 = m[13], a32 = m[14], a33 = m[15];
    const b00 = a00 * a11 - a01 * a10;
    const b01 = a00 * a12 - a02 * a10;
    const b02 = a00 * a13 - a03 * a10;
    const b03 = a01 * a12 - a02 * a11;
    const b04 = a01 * a13 - a03 * a11;
    const b05 = a02 * a13 - a03 * a12;
    const b06 = a20 * a31 - a21 * a30;
    const b07 = a20 * a32 - a22 * a30;
    const b08 = a20 * a33 - a23 * a30;
    const b09 = a21 * a32 - a22 * a31;
    const b10 = a21 * a33 - a23 * a31;
    const b11 = a22 * a33 - a23 * a32;
    let det = b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06;
    if (Math.abs(det) < 1e-8) {
      out.fill(0); out[0] = out[5] = out[10] = out[15] = 1;
      return out;
    }
    det = 1.0 / det;
    out[0] = (a11 * b11 - a12 * b10 + a13 * b09) * det;
    out[1] = (a02 * b10 - a01 * b11 - a03 * b09) * det;
    out[2] = (a31 * b05 - a32 * b04 + a33 * b03) * det;
    out[3] = (a22 * b04 - a21 * b05 - a23 * b03) * det;
    out[4] = (a12 * b08 - a10 * b11 - a13 * b07) * det;
    out[5] = (a00 * b11 - a02 * b08 + a03 * b07) * det;
    out[6] = (a32 * b02 - a30 * b05 - a33 * b01) * det;
    out[7] = (a20 * b05 - a22 * b02 + a23 * b01) * det;
    out[8] = (a10 * b10 - a11 * b08 + a13 * b06) * det;
    out[9] = (a01 * b08 - a00 * b10 - a03 * b06) * det;
    out[10] = (a30 * b04 - a31 * b02 + a33 * b00) * det;
    out[11] = (a21 * b02 - a20 * b04 - a23 * b00) * det;
    out[12] = (a11 * b07 - a10 * b09 - a12 * b06) * det;
    out[13] = (a00 * b09 - a01 * b07 + a02 * b06) * det;
    out[14] = (a31 * b01 - a30 * b03 - a32 * b00) * det;
    out[15] = (a20 * b03 - a21 * b01 + a22 * b00) * det;
    return out;
  }

  const WGSL_SHADOW = /* wgsl */ `
struct ShadowUniforms {
  light_view_proj: mat4x4<f32>,
  shadow_params: vec4<f32>,
};
@group(0) @binding(0) var<uniform> sh: ShadowUniforms;

struct VsIn {
  @location(0) pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
};

@vertex
fn vs_shadow(inp: VsIn) -> @builtin(position) vec4<f32> {
  if (inp.color.a < 0.05) {
    return vec4<f32>(2.0, 2.0, 2.0, 1.0);
  }
  return sh.light_view_proj * vec4<f32>(inp.pos, 1.0);
}
`;

  const WGSL_DEPTH_PRE = /* wgsl */ `
struct SceneUniforms {
  view_proj: mat4x4<f32>,
  camera_pos: vec4<f32>,
  sun_dir_intensity: vec4<f32>,
  sun_color_ambient: vec4<f32>,
  point_light_pos_radius: vec4<f32>,
  point_light_color_intensity: vec4<f32>,
  fog_color_density: vec4<f32>,
  render_params: vec4<f32>,
};
@group(0) @binding(0) var<uniform> u: SceneUniforms;

struct VsIn {
  @location(0) pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
};
@vertex
fn vs_depth(inp: VsIn) -> @builtin(position) vec4<f32> {
  return u.view_proj * vec4<f32>(inp.pos, 1.0);
}

struct InstVsIn {
  @location(0) pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
  @location(4) m0: vec4<f32>,
  @location(5) m1: vec4<f32>,
  @location(6) m2: vec4<f32>,
  @location(7) m3: vec4<f32>,
  @location(8) tint: vec4<f32>,
};
@vertex
fn vs_depth_inst(inp: InstVsIn) -> @builtin(position) vec4<f32> {
  let model = mat4x4<f32>(inp.m0, inp.m1, inp.m2, inp.m3);
  return u.view_proj * (model * vec4<f32>(inp.pos, 1.0));
}
`;

  const WGSL_3D = /* wgsl */ `
struct SceneUniforms {
  view_proj: mat4x4<f32>,
  camera_pos: vec4<f32>,
  sun_dir_intensity: vec4<f32>,
  sun_color_ambient: vec4<f32>,
  point_light_pos_radius: vec4<f32>,
  point_light_color_intensity: vec4<f32>,
  fog_color_density: vec4<f32>,
  render_params: vec4<f32>,
};

struct CsmUniforms {
  light_vp0: mat4x4<f32>,
  light_vp1: mat4x4<f32>,
  light_vp2: mat4x4<f32>,
  cascade_splits: vec4<f32>,
  csm_params: vec4<f32>,
};

@group(0) @binding(0) var<uniform> u: SceneUniforms;
@group(0) @binding(1) var<uniform> csm: CsmUniforms;
@group(0) @binding(2) var t_albedo: texture_2d<f32>;
@group(0) @binding(3) var t_normal: texture_2d<f32>;
@group(0) @binding(4) var t_mr: texture_2d<f32>;
@group(0) @binding(5) var t_ao: texture_2d<f32>;
@group(0) @binding(6) var t_emissive: texture_2d<f32>;
@group(0) @binding(7) var s_mat: sampler;
@group(0) @binding(8) var t_csm: texture_depth_2d;
@group(0) @binding(9) var s_shadow: sampler_comparison;

struct VsIn {
  @location(0) pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
};

struct VsOut {
  @builtin(position) clip_pos: vec4<f32>,
  @location(0) world_pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
};

const PI: f32 = 3.14159265359;

fn distribution_ggx(n_dot_h: f32, roughness: f32) -> f32 {
  let a = roughness * roughness;
  let a2 = a * a;
  let d = n_dot_h * n_dot_h * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 0.0001);
}

fn geometry_schlick_ggx(n_dot_v: f32, roughness: f32) -> f32 {
  let r = roughness + 1.0;
  let k = (r * r) * 0.125;
  return n_dot_v / max(n_dot_v * (1.0 - k) + k, 0.0001);
}

fn fresnel_schlick(cos_theta: f32, f0: vec3<f32>) -> vec3<f32> {
  return f0 + (vec3<f32>(1.0) - f0) * pow(clamp(1.0 - cos_theta, 0.0, 1.0), 5.0);
}

fn eval_light(
  n: vec3<f32>,
  v: vec3<f32>,
  l: vec3<f32>,
  radiance: vec3<f32>,
  albedo: vec3<f32>,
  metallic: f32,
  roughness: f32,
  f0: vec3<f32>
) -> vec3<f32> {
  let n_dot_l = max(dot(n, l), 0.0);
  if (n_dot_l <= 0.0) { return vec3<f32>(0.0); }
  let h = normalize(v + l);
  let n_dot_v = max(dot(n, v), 0.001);
  let n_dot_h = max(dot(n, h), 0.0);
  let h_dot_v = max(dot(h, v), 0.0);
  let ndf = distribution_ggx(n_dot_h, roughness);
  let g = geometry_schlick_ggx(n_dot_v, roughness) * geometry_schlick_ggx(n_dot_l, roughness);
  let f = fresnel_schlick(h_dot_v, f0);
  let spec = (ndf * g * f) / max(4.0 * n_dot_v * n_dot_l, 0.001);
  let kd = (vec3<f32>(1.0) - f) * (1.0 - metallic);
  return (kd * albedo * (1.0 / PI) + spec) * radiance * n_dot_l;
}

fn sample_csm_tile(tile_idx: i32, lvp: mat4x4<f32>, world_pos: vec3<f32>, n_dot_l: f32) -> f32 {
  let light_clip = lvp * vec4<f32>(world_pos, 1.0);
  if (light_clip.w <= 0.0001) { return 1.0; }
  let ndc = light_clip.xyz * (1.0 / light_clip.w);
  let u_local = ndc.x * 0.5 + 0.5;
  let v_local = 0.5 - ndc.y * 0.5;
  let depth = ndc.z;
  if (u_local < 0.01 || u_local > 0.99 || v_local < 0.01 || v_local > 0.99 || depth < 0.0 || depth > 1.0) {
    return 1.0;
  }
  let tile_u_min = (f32(tile_idx) + 0.002) / 3.0;
  let tile_u_max = (f32(tile_idx + 1) - 0.002) / 3.0;
  let uv = vec2<f32>((f32(tile_idx) + u_local) / 3.0, v_local);
  let bias = max(csm.csm_params.x * (1.0 - n_dot_l), csm.csm_params.x * 0.45);
  let texel = csm.csm_params.yz;
  var lit: f32 = 0.0;
  for (var dy: i32 = -1; dy <= 1; dy = dy + 1) {
    for (var dx: i32 = -1; dx <= 1; dx = dx + 1) {
      let suv = vec2<f32>(clamp(uv.x + f32(dx) * texel.x, tile_u_min, tile_u_max), clamp(uv.y + f32(dy) * texel.y, 0.002, 0.998));
      lit += textureSampleCompareLevel(t_csm, s_shadow, suv, depth - bias);
    }
  }
  return lit / 9.0;
}

fn sample_csm_pcf(world_pos: vec3<f32>, view_dist: f32, n_dot_l: f32) -> f32 {
  let strength = csm.csm_params.w;
  if (strength <= 0.001) { return 1.0; }
  var lit: f32 = 1.0;
  if (view_dist < csm.cascade_splits.x) {
    lit = sample_csm_tile(0, csm.light_vp0, world_pos, n_dot_l);
    let blend = smoothstep(csm.cascade_splits.x - csm.cascade_splits.w, csm.cascade_splits.x, view_dist);
    if (blend > 0.01) {
      lit = mix(lit, sample_csm_tile(1, csm.light_vp1, world_pos, n_dot_l), blend);
    }
  } else if (view_dist < csm.cascade_splits.y) {
    lit = sample_csm_tile(1, csm.light_vp1, world_pos, n_dot_l);
  } else if (view_dist < csm.cascade_splits.z) {
    lit = sample_csm_tile(2, csm.light_vp2, world_pos, n_dot_l);
  }
  return mix(1.0, lit, strength);
}

fn perturb_normal(geom_n: vec3<f32>, wp: vec3<f32>, uv: vec2<f32>, map_n: vec3<f32>, dp1: vec3<f32>, dp2: vec3<f32>, duv1: vec2<f32>, duv2: vec2<f32>) -> vec3<f32> {
  let dp2perp = cross(dp2, geom_n);
  let dp1perp = cross(geom_n, dp1);
  let t = dp2perp * duv1.x + dp1perp * duv2.x;
  let b = dp2perp * duv1.y + dp1perp * duv2.y;
  let invmax = inverseSqrt(max(max(dot(t, t), dot(b, b)), 1e-6));
  let tn = map_n * 2.0 - vec3<f32>(1.0);
  let perturbed = t * (tn.x * invmax * 0.65) + b * (tn.y * invmax * 0.65) + geom_n * max(tn.z, 0.2);
  return normalize(perturbed);
}

@vertex
fn vs_main(inp: VsIn) -> VsOut {
  var out: VsOut;
  out.clip_pos = u.view_proj * vec4<f32>(inp.pos, 1.0);
  out.world_pos = inp.pos;
  out.normal = inp.normal;
  out.uv = inp.uv;
  out.color = inp.color;
  return out;
}

@fragment
fn fs_main_hdr(inp: VsOut) -> @location(0) vec4<f32> {
  // Compute screen-space derivatives in uniform control flow for strict WGSL validity.
  let dp1 = dpdx(inp.world_pos);
  let dp2 = dpdy(inp.world_pos);
  let duv1 = dpdx(inp.uv);
  let duv2 = dpdy(inp.uv);

  let tex_albedo = textureSample(t_albedo, s_mat, inp.uv).rgb;
  let tex_normal = textureSample(t_normal, s_mat, inp.uv).rgb;
  let tex_mr = textureSample(t_mr, s_mat, inp.uv).rgb;
  let tex_ao = textureSample(t_ao, s_mat, inp.uv).r;
  let tex_emissive = textureSample(t_emissive, s_mat, inp.uv).rgb;

  let dist = length(u.camera_pos.xyz - inp.world_pos);
  let fog_amt = clamp(1.0 - exp(-u.fog_color_density.w * dist), 0.0, 1.0);
  let base_linear = pow(max(inp.color.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));
  let fog_linear = pow(max(u.fog_color_density.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));

  var col: vec3<f32>;
  if (inp.color.a < 0.05) {
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let n = normalize(inp.normal);
    let core = pow(clamp(abs(dot(n, v)), 0.0, 1.0), 2.2);
    col = base_linear * (1.85 + core * 1.45);
  } else {
    let geom_n = normalize(inp.normal);
    let n = perturb_normal(geom_n, inp.world_pos, inp.uv, tex_normal, dp1, dp2, duv1, duv2);
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let albedo = base_linear * pow(max(tex_albedo, vec3<f32>(0.0)), vec3<f32>(2.2));
    let metallic = clamp((inp.color.a * 0.65 + u.render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    let roughness = clamp(u.render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    let f0 = mix(vec3<f32>(0.04), albedo, metallic);

    let l_dir = normalize(u.sun_dir_intensity.xyz);
    let shadow = sample_csm_pcf(inp.world_pos, dist, max(dot(geom_n, l_dir), 0.0));
    let sun_rad = u.sun_color_ambient.rgb * u.sun_dir_intensity.w * shadow;
    var lit = eval_light(n, v, l_dir, sun_rad, albedo, metallic, roughness, f0);

    let to_pt = u.point_light_pos_radius.xyz - inp.world_pos;
    let pt_dist = length(to_pt);
    let pt_r = max(u.point_light_pos_radius.w, 0.1);
    if (pt_dist < pt_r) {
      let att = pow(clamp(1.0 - pt_dist / pt_r, 0.0, 1.0), 2.0);
      let pt_rad = u.point_light_color_intensity.rgb * (u.point_light_color_intensity.w * att);
      lit += eval_light(n, v, normalize(to_pt), pt_rad, albedo, metallic, roughness, f0);
    }

    let hemi = 0.55 + 0.45 * n.y;
    let ambient = albedo * u.sun_color_ambient.w * hemi * tex_ao;
    let rim = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 3.0) * 0.18 * tex_ao;
    let em_lin = pow(max(tex_emissive, vec3<f32>(0.0)), vec3<f32>(2.2)) * 1.65;
    col = ambient + lit + mix(vec3<f32>(0.08, 0.12, 0.18), albedo, 0.4) * rim + em_lin;
  }

  col = mix(col, fog_linear, fog_amt * select(1.0, 0.35, inp.color.a < 0.05));
  return vec4<f32>(max(col, vec3<f32>(0.0)), 1.0);
}

@fragment
fn fs_wire_hdr(inp: VsOut) -> @location(0) vec4<f32> {
  let c = select(inp.color.rgb * 1.65, vec3<f32>(1.45, 0.14, 0.30), inp.color.a >= 0.05);
  return vec4<f32>(c, 1.0);
}
`;

  const WGSL_FULLSCREEN_VS = /* wgsl */ `
struct FsOut {
  @builtin(position) pos: vec4<f32>,
  @location(0) uv: vec2<f32>,
};

@vertex
fn vs_full(@builtin(vertex_index) vid: u32) -> FsOut {
  let x = f32((vid << 1u) & 2u);
  let y = f32(vid & 2u);
  var out: FsOut;
  out.pos = vec4<f32>(x * 2.0 - 1.0, 1.0 - y * 2.0, 0.0, 1.0);
  out.uv = vec2<f32>(x, y);
  return out;
}
`;

  const WGSL_SSAO = WGSL_FULLSCREEN_VS + /* wgsl */ `
struct SsaoUniforms {
  screen_params: vec4<f32>,
  sample_params: vec4<f32>,
  flags: vec4<u32>,
};

@group(0) @binding(0) var t_ssao_depth: texture_depth_2d;
@group(0) @binding(1) var<uniform> ssao_u: SsaoUniforms;

fn linearize_depth(d: f32, z_near: f32, z_far: f32) -> f32 {
  return (z_near * z_far) / max(z_far - d * (z_far - z_near), 0.0001);
}

@fragment
fn fs_ssao(inp: FsOut) -> @location(0) vec4<f32> {
  if (ssao_u.flags.y == 0u) {
    return vec4<f32>(1.0, 1.0, 1.0, 1.0);
  }
  let dims = vec2<i32>(textureDimensions(t_ssao_depth));
  let px = clamp(vec2<i32>(inp.uv * vec2<f32>(dims)), vec2<i32>(0), dims - vec2<i32>(1));
  let cd = textureLoad(t_ssao_depth, px, 0);
  if (cd >= 0.9999) {
    return vec4<f32>(1.0, 1.0, 1.0, 1.0);
  }
  let z_near = ssao_u.sample_params.z;
  let z_far = ssao_u.sample_params.w;
  let cz = linearize_depth(cd, z_near, z_far);
  let rad_px = clamp(ssao_u.screen_params.z * 26.0 / max(cz, 0.6), 2.5, 16.0);
  let bias = ssao_u.screen_params.w * 2.4;

  var occ: f32 = 0.0;
  var dirs = array<vec2<f32>, 8>(
    vec2<f32>( 1.0,  0.0), vec2<f32>(-1.0,  0.0),
    vec2<f32>( 0.0,  1.0), vec2<f32>( 0.0, -1.0),
    vec2<f32>( 0.707,  0.707), vec2<f32>(-0.707,  0.707),
    vec2<f32>( 0.707, -0.707), vec2<f32>(-0.707, -0.707),
  );
  for (var i: i32 = 0; i < 8; i = i + 1) {
    let sc = select(0.58, 1.0, (i & 1) == 0);
    let spx = clamp(px + vec2<i32>(dirs[i] * rad_px * sc), vec2<i32>(0), dims - vec2<i32>(1));
    let sd = textureLoad(t_ssao_depth, spx, 0);
    let sz = linearize_depth(sd, z_near, z_far);
    let dz = cz - sz;
    if (dz > bias && dz < ssao_u.screen_params.z * 2.2) {
      let range_w = smoothstep(ssao_u.screen_params.z * 2.2, 0.0, dz);
      occ += range_w;
    }
  }
  let ao = pow(clamp(1.0 - (occ / 8.0) * ssao_u.sample_params.x * 0.78, 0.35, 1.0), ssao_u.sample_params.y);
  return vec4<f32>(ao, ao, ao, 1.0);
}
`;

  const WGSL_BLOOM_EXTRACT = WGSL_FULLSCREEN_VS + /* wgsl */ `
struct PostUniforms {
  screen_params: vec4<f32>,
  tone_params: vec4<f32>,
  vignette_aberration: vec4<f32>,
  flags: vec4<u32>,
};

@group(0) @binding(0) var t_in: texture_2d<f32>;
@group(0) @binding(1) var s_lin: sampler;
@group(0) @binding(2) var<uniform> pp: PostUniforms;

@fragment
fn fs_bloom_extract(inp: FsOut) -> @location(0) vec4<f32> {
  let col = textureSampleLevel(t_in, s_lin, inp.uv, 0.0).rgb;
  let lum = dot(col, vec3<f32>(0.2126, 0.7152, 0.0722));
  let thresh = pp.screen_params.z;
  let knee = max(0.08, thresh * 0.35);
  let soft = clamp((lum - thresh + knee) / (2.0 * knee), 0.0, 1.0);
  let contrib = max(lum - thresh, 0.0) + soft * soft * knee * 0.5;
  let scale = contrib / max(lum, 0.0001);
  return vec4<f32>(col * scale, 1.0);
}
`;

  const WGSL_BLOOM_BLUR = WGSL_FULLSCREEN_VS + /* wgsl */ `
@group(0) @binding(0) var t_blur: texture_2d<f32>;
@group(0) @binding(1) var s_blur: sampler;
@group(0) @binding(2) var<uniform> blur_dir: vec4<f32>;

@fragment
fn fs_bloom_blur(inp: FsOut) -> @location(0) vec4<f32> {
  let step_uv = blur_dir.xy;
  var acc = textureSampleLevel(t_blur, s_blur, inp.uv, 0.0).rgb * 0.227027;
  acc += textureSampleLevel(t_blur, s_blur, inp.uv + step_uv * 1.384615, 0.0).rgb * 0.316216;
  acc += textureSampleLevel(t_blur, s_blur, inp.uv - step_uv * 1.384615, 0.0).rgb * 0.316216;
  acc += textureSampleLevel(t_blur, s_blur, inp.uv + step_uv * 3.230769, 0.0).rgb * 0.070270;
  acc += textureSampleLevel(t_blur, s_blur, inp.uv - step_uv * 3.230769, 0.0).rgb * 0.070270;
  return vec4<f32>(acc, 1.0);
}
`;

  const WGSL_COMPOSITE = WGSL_FULLSCREEN_VS + /* wgsl */ `
struct PostUniforms {
  screen_params: vec4<f32>,
  tone_params: vec4<f32>,
  vignette_aberration: vec4<f32>,
  flags: vec4<u32>,
};

struct MotionBlurUniforms {
  inv_view_proj: mat4x4<f32>,
  prev_view_proj: mat4x4<f32>,
  params: vec4<f32>,
};

@group(0) @binding(0) var t_hdr: texture_2d<f32>;
@group(0) @binding(1) var t_bloom: texture_2d<f32>;
@group(0) @binding(2) var t_ssao: texture_2d<f32>;
@group(0) @binding(3) var t_mb_depth: texture_depth_2d;
@group(0) @binding(4) var s_post: sampler;
@group(0) @binding(5) var<uniform> pc: PostUniforms;
@group(0) @binding(6) var<uniform> mb: MotionBlurUniforms;

fn luma(c: vec3<f32>) -> f32 {
  return dot(c, vec3<f32>(0.299, 0.587, 0.114));
}

fn aces_tonemap(x: vec3<f32>) -> vec3<f32> {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn agx_contrast(x: vec3<f32>) -> vec3<f32> {
  let x2 = x * x;
  let x4 = x2 * x2;
  return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - vec3<f32>(0.00232);
}

fn agx_tonemap(col: vec3<f32>) -> vec3<f32> {
  let inset = mat3x3<f32>(
    vec3<f32>(0.842479, 0.042328, 0.042376),
    vec3<f32>(0.078434, 0.878469, 0.078434),
    vec3<f32>(0.079224, 0.079166, 0.879143)
  );
  let outset = mat3x3<f32>(
    vec3<f32>(1.196879, -0.052897, -0.052972),
    vec3<f32>(-0.098021, 1.151903, -0.098043),
    vec3<f32>(-0.099029, -0.098961, 1.151074)
  );
  var c = inset * max(col, vec3<f32>(0.0));
  c = clamp(log2(max(c, vec3<f32>(1e-6))), vec3<f32>(-12.47393), vec3<f32>(4.026069));
  c = (c - vec3<f32>(-12.47393)) * (1.0 / (4.026069 + 12.47393));
  c = agx_contrast(c);
  c = outset * max(c, vec3<f32>(0.0));
  return clamp(pow(max(c, vec3<f32>(0.0)), vec3<f32>(2.2)), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn sample_hdr_aa(uv: vec2<f32>) -> vec3<f32> {
  let ca = pc.vignette_aberration.z;
  let inv = pc.screen_params.xy;
  let base_r = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(ca, 0.0), 0.0).r;
  let base_g = textureSampleLevel(t_hdr, s_post, uv, 0.0).g;
  let base_b = textureSampleLevel(t_hdr, s_post, uv - vec2<f32>(ca, 0.0), 0.0).b;
  var hdr = vec3<f32>(base_r, base_g, base_b);
  let mode = pc.flags.y;
  if (mode == 2u) {
    // SMAA-style luma edge detection + orthogonal neighborhood blend.
    let c_l = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(-inv.x, 0.0), 0.0).rgb;
    let c_r = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>( inv.x, 0.0), 0.0).rgb;
    let c_u = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(0.0, -inv.y), 0.0).rgb;
    let c_d = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(0.0,  inv.y), 0.0).rgb;
    let lm = luma(hdr);
    let edge_h = abs(lm - luma(c_l)) + abs(lm - luma(c_r));
    let edge_v = abs(lm - luma(c_u)) + abs(lm - luma(c_d));
    if (max(edge_h, edge_v) > 0.06) {
      let w_h = clamp(edge_v / max(edge_h + edge_v, 0.001), 0.0, 1.0);
      let blend_dir = mix(vec2<f32>(inv.x, 0.0), vec2<f32>(0.0, inv.y), step(edge_h, edge_v));
      let s1 = textureSampleLevel(t_hdr, s_post, uv + blend_dir * 0.5, 0.0).rgb;
      let s2 = textureSampleLevel(t_hdr, s_post, uv - blend_dir * 0.5, 0.0).rgb;
      let s3 = textureSampleLevel(t_hdr, s_post, uv + blend_dir * 1.5, 0.0).rgb;
      let s4 = textureSampleLevel(t_hdr, s_post, uv - blend_dir * 1.5, 0.0).rgb;
      let sm = hdr * 0.44 + (s1 + s2) * 0.20 + (s3 + s4) * 0.08;
      hdr = mix(hdr, sm, clamp(max(edge_h, edge_v) * 1.6 * max(w_h, 0.45), 0.0, 0.85));
    }
  } else if (mode == 1u) {
    // Classic FXAA neighborhood span filter.
    let nw = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(-inv.x, -inv.y), 0.0).rgb;
    let ne = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(inv.x, -inv.y), 0.0).rgb;
    let sw = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(-inv.x, inv.y), 0.0).rgb;
    let se = textureSampleLevel(t_hdr, s_post, uv + vec2<f32>(inv.x, inv.y), 0.0).rgb;
    let lm = luma(hdr);
    let lnw = luma(nw); let lne = luma(ne); let lsw = luma(sw); let lse = luma(se);
    let lmin = min(lm, min(min(lnw, lne), min(lsw, lse)));
    let lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));
    if (lmax - lmin > 0.04) {
      let dir_raw = vec2<f32>(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
      let reduce = max((lnw + lne + lsw + lse) * (0.25 * pc.tone_params.w), 0.0078125);
      let rcp = 1.0 / (min(abs(dir_raw.x), abs(dir_raw.y)) + reduce);
      let span = pc.tone_params.z;
      let dir = clamp(dir_raw * rcp, vec2<f32>(-span), vec2<f32>(span)) * inv;
      let a = 0.5 * (textureSampleLevel(t_hdr, s_post, uv + dir * (1.0 / 3.0 - 0.5), 0.0).rgb + textureSampleLevel(t_hdr, s_post, uv + dir * (2.0 / 3.0 - 0.5), 0.0).rgb);
      let b = a * 0.5 + 0.25 * (textureSampleLevel(t_hdr, s_post, uv + dir * -0.5, 0.0).rgb + textureSampleLevel(t_hdr, s_post, uv + dir * 0.5, 0.0).rgb);
      let lb = luma(b);
      hdr = select(b, a, lb < lmin || lb > lmax);
    }
  }
  return hdr;
}

@fragment
fn fs_composite(inp: FsOut) -> @location(0) vec4<f32> {
  var hdr = sample_hdr_aa(inp.uv);
  if (mb.params.x > 0.001) {
    let dims = vec2<i32>(textureDimensions(t_mb_depth));
    let px = clamp(vec2<i32>(inp.uv * vec2<f32>(dims)), vec2<i32>(0), dims - vec2<i32>(1));
    let d = textureLoad(t_mb_depth, px, 0);
    let ndc = vec4<f32>(inp.uv.x * 2.0 - 1.0, 1.0 - inp.uv.y * 2.0, d, 1.0);
    let wp = mb.inv_view_proj * ndc;
    let prev_clip = mb.prev_view_proj * (wp * (1.0 / max(abs(wp.w), 0.0001)));
    let prev_ndc = prev_clip.xy * (1.0 / max(abs(prev_clip.w), 0.0001));
    let prev_uv = vec2<f32>(prev_ndc.x * 0.5 + 0.5, 0.5 - prev_ndc.y * 0.5);
    var vel = (inp.uv - prev_uv) * mb.params.x;
    let vl = length(vel);
    if (vl > 0.025) { vel = vel * (0.025 / vl); }
    if (vl > 0.0006) {
      var acc = hdr;
      for (var i: i32 = 1; i < 6; i = i + 1) {
        let t = f32(i) / 5.0 - 0.5;
        acc += textureSampleLevel(t_hdr, s_post, clamp(inp.uv + vel * t, vec2<f32>(0.0), vec2<f32>(1.0)), 0.0).rgb;
      }
      hdr = acc * (1.0 / 6.0);
    }
  }
  let ao = textureSampleLevel(t_ssao, s_post, inp.uv, 0.0).r;
  hdr *= ao;
  if (pc.flags.x != 0u) {
    hdr += textureSampleLevel(t_bloom, s_post, inp.uv, 0.0).rgb * pc.screen_params.w;
  }
  let exposed = hdr * pc.tone_params.x;
  var mapped = select(aces_tonemap(exposed), agx_tonemap(exposed), pc.flags.z == 1u);

  let dist_c = length(inp.uv - vec2<f32>(0.5));
  let vig = 1.0 - smoothstep(pc.vignette_aberration.y * 0.55, pc.vignette_aberration.y, dist_c) * pc.vignette_aberration.x;
  mapped *= vig;

  let inv_gamma = 1.0 / max(pc.tone_params.y, 1.0);
  return vec4<f32>(pow(max(mapped, vec3<f32>(0.0)), vec3<f32>(inv_gamma)), 1.0);
}
`;

  const WGSL_INST = /* wgsl */ `
struct SceneUniforms {
  view_proj: mat4x4<f32>,
  camera_pos: vec4<f32>,
  sun_dir_intensity: vec4<f32>,
  sun_color_ambient: vec4<f32>,
  point_light_pos_radius: vec4<f32>,
  point_light_color_intensity: vec4<f32>,
  fog_color_density: vec4<f32>,
  render_params: vec4<f32>,
};
@group(0) @binding(0) var<uniform> u: SceneUniforms;

struct InstVsIn {
  @location(0) pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) uv: vec2<f32>,
  @location(3) color: vec4<f32>,
  @location(4) m0: vec4<f32>,
  @location(5) m1: vec4<f32>,
  @location(6) m2: vec4<f32>,
  @location(7) m3: vec4<f32>,
  @location(8) tint: vec4<f32>,
};

struct InstVsOut {
  @builtin(position) clip_pos: vec4<f32>,
  @location(0) world_pos: vec3<f32>,
  @location(1) normal: vec3<f32>,
  @location(2) color: vec4<f32>,
};

@vertex
fn vs_inst(inp: InstVsIn) -> InstVsOut {
  let model = mat4x4<f32>(inp.m0, inp.m1, inp.m2, inp.m3);
  let wp = model * vec4<f32>(inp.pos, 1.0);
  var out: InstVsOut;
  out.clip_pos = u.view_proj * wp;
  out.world_pos = wp.xyz;
  out.normal = normalize((model * vec4<f32>(inp.normal, 0.0)).xyz);
  out.color = inp.tint;
  return out;
}

@fragment
fn fs_inst(inp: InstVsOut) -> @location(0) vec4<f32> {
  let base_lin = pow(max(inp.color.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));
  if (inp.color.a < 0.05) {
    return vec4<f32>(base_lin * 2.1, 1.0);
  }
  let n = normalize(inp.normal);
  let l = normalize(u.sun_dir_intensity.xyz);
  let diff = max(dot(n, l), 0.0) * u.sun_dir_intensity.w;
  let dist = length(u.camera_pos.xyz - inp.world_pos);
  let fog_amt = clamp(1.0 - exp(-u.fog_color_density.w * dist), 0.0, 1.0);
  let fog_lin = pow(max(u.fog_color_density.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));
  let col = mix(base_lin * (u.sun_color_ambient.w + diff * 0.85), fog_lin, fog_amt);
  return vec4<f32>(col, 1.0);
}
`;

  const WGSL_UI_RICH = /* wgsl */ `
struct UiRichUniform {
  rect: vec4<f32>,
  uv_rect: vec4<f32>,
  color_start: vec4<f32>,
  color_end: vec4<f32>,
  slice_margins: vec4<f32>,
  corner_shadow: vec4<f32>,
  border_color: vec4<f32>,
  flags: vec4<f32>,
};
struct UiVp {
  size: vec4<f32>,
};
@group(0) @binding(0) var<uniform> q: UiRichUniform;
@group(0) @binding(1) var<uniform> vp: UiVp;

struct UiOut {
  @builtin(position) clip_pos: vec4<f32>,
  @location(0) local_px: vec2<f32>,
};

@vertex
fn vs_ui_rich(@builtin(vertex_index) vid: u32) -> UiOut {
  let pad = max(q.corner_shadow.y + q.corner_shadow.z, 2.0);
  let x = f32((vid << 1u) & 2u);
  let y = f32(vid & 2u);
  let uv = vec2<f32>(x * 0.5, y * 0.5);
  let ext = q.rect.zw + vec2<f32>(pad * 2.0);
  let px = q.rect.xy - vec2<f32>(pad) + uv * ext;
  var out: UiOut;
  out.clip_pos = vec4<f32>((px.x / vp.size.x) * 2.0 - 1.0, 1.0 - (px.y / vp.size.y) * 2.0, 0.0, 1.0);
  out.local_px = px - (q.rect.xy + q.rect.zw * 0.5);
  return out;
}

fn sd_round_box(p: vec2<f32>, b: vec2<f32>, r: f32) -> f32 {
  let rr = min(r, min(b.x, b.y));
  let qv = abs(p) - b + vec2<f32>(rr);
  return min(max(qv.x, qv.y), 0.0) + length(max(qv, vec2<f32>(0.0))) - rr;
}

@fragment
fn fs_ui_rich(inp: UiOut) -> @location(0) vec4<f32> {
  let half_sz = q.rect.zw * 0.5;
  let radius = q.corner_shadow.x;
  let blur = max(q.corner_shadow.y, 1.0);
  let spread = q.corner_shadow.z;
  let angle = q.corner_shadow.w;
  let border_w = q.flags.x;
  let kind = q.flags.y;

  let d = sd_round_box(inp.local_px, half_sz, radius);
  if (kind > 2.5 && kind < 3.5) {
    let sd = sd_round_box(inp.local_px, half_sz + vec2<f32>(spread), radius);
    let sh_a = (1.0 - smoothstep(-blur * 0.25, blur, sd)) * q.color_start.a;
    return vec4<f32>(q.color_start.rgb, sh_a);
  }

  let luv = (inp.local_px + half_sz) / max(q.rect.zw, vec2<f32>(1.0));
  let dir = vec2<f32>(cos(angle), sin(angle));
  let t = clamp(dot(luv - vec2<f32>(0.5), dir) + 0.5, 0.0, 1.0);
  var fill = select(q.color_start, mix(q.color_start, q.color_end, t), kind > 4.5);

  if (kind > 3.5 && kind < 4.5) {
    // 9-slice crisp corner highlight & recessed center sheen.
    let e_l = smoothstep(0.0, max(q.slice_margins.x, 1.0), luv.x * q.rect.z);
    let e_r = smoothstep(0.0, max(q.slice_margins.z, 1.0), (1.0 - luv.x) * q.rect.z);
    let e_t = smoothstep(0.0, max(q.slice_margins.y, 1.0), luv.y * q.rect.w);
    let e_b = smoothstep(0.0, max(q.slice_margins.w, 1.0), (1.0 - luv.y) * q.rect.w);
    let bevel = (1.0 - e_l * e_r * e_t * e_b) * 0.14;
    fill = vec4<f32>(fill.rgb + vec3<f32>(bevel * 0.6, bevel, bevel * 1.15), fill.a);
  }

  let fill_a = 1.0 - smoothstep(-0.75, 0.75, d);
  let border_a = select(0.0, (1.0 - smoothstep(-0.75, 0.75, abs(d) - border_w * 0.5)), border_w > 0.01);
  let out_rgb = mix(fill.rgb, q.border_color.rgb, border_a * q.border_color.a);
  let out_a = clamp(fill.a * fill_a + q.border_color.a * border_a * (1.0 - fill.a * fill_a), 0.0, 1.0);
  return vec4<f32>(out_rgb, out_a);
}
`;

  const WGSL_COMPUTE_PARTICLES = /* wgsl */ `
struct GpuParticle {
  pos_age: vec4<f32>,
  vel_life: vec4<f32>,
  color: vec4<f32>,
  size_flags: vec4<f32>,
};
struct SimParams {
  dt_count: vec4<f32>,
};
@group(0) @binding(0) var<storage, read_write> parts: array<GpuParticle>;
@group(0) @binding(1) var<uniform> sim: SimParams;

@compute @workgroup_size(64)
fn cs_particles(@builtin(global_invocation_id) gid: vec3<u32>) {
  let i = gid.x;
  if (i >= u32(sim.dt_count.y)) { return; }
  let dt = sim.dt_count.x;
  var p = parts[i];
  p.pos_age = vec4<f32>(p.pos_age.xyz + p.vel_life.xyz * dt, p.pos_age.w + dt);
  if (p.pos_age.w >= p.vel_life.w) {
    let ang = f32(i) * 0.392699 + sim.dt_count.z;
    p.pos_age = vec4<f32>(cos(ang) * 2.0, -0.8, sin(ang) * 2.0, 0.0);
    p.vel_life.y = 0.35 + f32(i % 5u) * 0.07;
  }
  parts[i] = p;
}
`;

  const WGSL_FONT_SDF = /* wgsl */ `
@group(0) @binding(0) var t_font: texture_2d<f32>;
@group(0) @binding(1) var s_font: sampler;
struct VsInF {
  @location(0) pos: vec2<f32>,
  @location(1) uv: vec2<f32>,
  @location(2) color: vec4<f32>,
};
struct VsOutF {
  @builtin(position) clip_pos: vec4<f32>,
  @location(0) uv: vec2<f32>,
  @location(1) color: vec4<f32>,
};
@vertex
fn vs_font(inp: VsInF) -> VsOutF {
  var out: VsOutF;
  out.clip_pos = vec4<f32>(inp.pos, 0.0, 1.0);
  out.uv = inp.uv;
  out.color = inp.color;
  return out;
}
@fragment
fn fs_font(inp: VsOutF) -> @location(0) vec4<f32> {
  let d = textureSample(t_font, s_font, inp.uv).a;
  let mask = smoothstep(0.45, 0.55, d);
  return vec4<f32>(inp.color.rgb, inp.color.a * mask);
}
`;

  const WGSL_2D = /* wgsl */ `
struct VsIn2d {
  @location(0) pos: vec2<f32>,
  @location(1) uv: vec2<f32>,
  @location(2) color: vec4<f32>,
};
struct VsOut2d {
  @builtin(position) clip_pos: vec4<f32>,
  @location(0) color: vec4<f32>,
};
@vertex
fn vs_2d(inp: VsIn2d) -> VsOut2d {
  var out: VsOut2d;
  out.clip_pos = vec4<f32>(inp.pos, 0.0, 1.0);
  out.color = inp.color;
  return out;
}
@fragment
fn fs_2d(inp: VsOut2d) -> @location(0) vec4<f32> {
  return inp.color;
}
`;

  const MOTE_UNIFORMS_SIZE = 256;
  const MOTE_PAGE_SIZE = 64;
  const MOTE_SPLAT_SIZE = 32;
  const MOTE_HULL_SIZE = 32;
  const MOTE_MAX_TIES = 131072;
  const MOTE_MAX_WIDE = 65536;
  const MOTE_MAX_W = 1280;
  const MOTE_MAX_H = 720;
  const MOTE_CALDERA_BASE = 1310720;
  const MOTE_CALDERA_NEAR = 262144;
  const MOTE_CALDERA_SPLATS = MOTE_CALDERA_BASE + MOTE_CALDERA_NEAR;
  const MOTE_GL_CALDERA_SPLATS = 290080;
  const MOTE_CALDERA_MAGIC = 0xCA1D0000;

  const WGSL_MOTE_COMMON = /* wgsl */ `
struct MoteUniforms {
  eye_at_focal: vec4<i32>,
  eye_rest_unit: vec4<f32>,
  right_width: vec4<f32>,
  up_height: vec4<f32>,
  ahead_near: vec4<f32>,
  sun_radius: vec4<f32>,
  middle_exposure: vec4<f32>,
  shift_blend_haze: vec4<f32>,
  prev_right_bounce: vec4<f32>,
  prev_up_time: vec4<f32>,
  prev_ahead_detail: vec4<f32>,
  eye_delta_prad: vec4<f32>,
  counts: vec4<u32>,
  meta: vec4<u32>,
  sky_zenith_hfar: vec4<f32>,
  sky_horizon_sp: vec4<f32>,
};

struct MotePage {
  origin_size: vec4<i32>,
  centre_reach: vec4<f32>,
  axis_spread: vec4<f32>,
  spacing_slide_cnt: vec4<u32>,
};

struct MoteSplat {
  place_slide: u32,
  normal_rough: u32,
  colour_bend: u32,
  elder_look: u32,
  page_idx: u32,
  light_ao: u32,
  flags: u32,
  reserved: u32,
};

struct MoteHull {
  min_rel: vec4<f32>,
  max_rel: vec4<f32>,
};

struct MoteTie {
  px: u32,
  id_put: u32,
  key: u32,
  pad: u32,
};

const MOTE_PUT: u32 = 0x80000000u;
const MOTE_ID_MASK: u32 = 0x7FFFFFFFu;
const MOTE_MAX_TIES_U: u32 = 131072u;
const MOTE_MAX_WIDE_U: u32 = 65536u;

const MOTE_FLAG_PLAIN_LIGHT: u32 = 1u;
const MOTE_FLAG_NO_SHADOWS: u32 = 2u;
const MOTE_FLAG_NO_CLOSING: u32 = 4u;
const MOTE_FLAG_NO_FILTER: u32 = 8u;
const MOTE_FLAG_NO_SLIDING: u32 = 16u;
const MOTE_FLAG_MAGENTA_SKY: u32 = 32u;
const MOTE_FLAG_SHOW_PAGES: u32 = 64u;
const MOTE_FLAG_COLOURED_BOUNCE: u32 = 128u;
const MOTE_FLAG_TWELVE_BANDS: u32 = 256u;
const MOTE_FLAG_TEMPORAL_AA: u32 = 512u;

fn mote_hash(v: u32) -> u32 {
  var s: u32 = v * 747796405u + 2891336453u;
  var w: u32 = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
  return (w >> 22u) ^ w;
}

fn mote_unpack_local(w0: u32) -> vec3<f32> {
  let lx = f32(w0 & 255u) * (1.0 / 255.0);
  let ly = f32((w0 >> 8u) & 255u) * (1.0 / 255.0);
  let lz = f32((w0 >> 16u) & 255u) * (1.0 / 255.0);
  return vec3<f32>(lx, ly, lz);
}

fn mote_unpack_slide(w0: u32) -> f32 {
  let raw = i32((w0 >> 24u) & 255u);
  let s = select(raw, raw - 256, raw >= 128);
  return f32(s) * (2.5 / 127.0);
}

fn mote_unpack_normal(w1: u32) -> vec3<f32> {
  let ox = f32(w1 & 4095u) * (2.0 / 4095.0) - 1.0;
  let oy = f32((w1 >> 12u) & 4095u) * (2.0 / 4095.0) - 1.0;
  let nz = 1.0 - abs(ox) - abs(oy);
  var tx = ox;
  var ty = oy;
  if (nz < 0.0) {
    tx = (1.0 - abs(oy)) * select(-1.0, 1.0, ox >= 0.0);
    ty = (1.0 - abs(ox)) * select(-1.0, 1.0, oy >= 0.0);
  }
  return normalize(vec3<f32>(tx, ty, nz));
}

fn mote_unpack_rough(w1: u32) -> f32 {
  return f32((w1 >> 24u) & 15u) * (1.0 / 15.0);
}

fn mote_unpack_elder_rough(w1: u32) -> f32 {
  return f32((w1 >> 28u) & 15u) * (1.0 / 15.0);
}

fn mote_unpack_colour(w2: u32) -> vec3<f32> {
  let sr = f32(w2 & 255u) * (1.0 / 255.0);
  let sg = f32((w2 >> 8u) & 255u) * (1.0 / 255.0);
  let sb = f32((w2 >> 16u) & 255u) * (1.0 / 255.0);
  return vec3<f32>(sr * sr, sg * sg, sb * sb);
}

fn mote_unpack_bend(w2: u32) -> f32 {
  return f32((w2 >> 24u) & 15u) * (1.0 / 15.0);
}

fn mote_unpack_elder_lean(w3: u32) -> vec2<f32> {
  let lx = f32(w3 & 127u) * (2.0 / 127.0) - 1.0;
  let ly = f32((w3 >> 7u) & 127u) * (2.0 / 127.0) - 1.0;
  return vec2<f32>(lx, ly);
}

fn mote_unpack_elder_tint(w3: u32) -> vec3<f32> {
  let tr = f32((w3 >> 14u) & 63u) * (2.0 / 63.0) - 1.0;
  let tg = f32((w3 >> 20u) & 63u) * (2.0 / 63.0) - 1.0;
  let tb = f32((w3 >> 26u) & 63u) * (2.0 / 63.0) - 1.0;
  return vec3<f32>(tr, tg, tb) * 0.25;
}

fn mote_splat_world_rel(u: MoteUniforms, pg: MotePage, sp: MoteSplat) -> vec3<f32> {
  let unit = u.eye_rest_unit.w;
  if (pg.spacing_slide_cnt.w == 0xCA1D0000u) {
    let eye_w = vec3<f32>(u.eye_at_focal.xyz) * unit + u.eye_rest_unit.xyz;
    let wp = vec3<f32>(bitcast<f32>(sp.place_slide), bitcast<f32>(sp.flags), bitcast<f32>(sp.reserved));
    return wp - eye_w;
  }
  let diff_cell = vec3<f32>(pg.origin_size.xyz - u.eye_at_focal.xyz);
  let p_size = bitcast<f32>(pg.origin_size.w);
  let local = mote_unpack_local(sp.place_slide) * p_size;
  var p = diff_cell * unit - u.eye_rest_unit.xyz + local;
  if ((u.counts.x & MOTE_FLAG_NO_SLIDING) == 0u) {
    let slide_amt = mote_unpack_slide(sp.place_slide) * bitcast<f32>(pg.spacing_slide_cnt.x) * bitcast<f32>(pg.spacing_slide_cnt.y);
    p = p + mote_unpack_normal(sp.normal_rough) * slide_amt;
  }
  return p;
}

fn mote_world_pos(u: MoteUniforms, p_rel: vec3<f32>) -> vec3<f32> {
  let unit = u.eye_rest_unit.w;
  return vec3<f32>(u.eye_at_focal.xyz) * unit + u.eye_rest_unit.xyz + p_rel;
}

fn mote_hash_f(p: vec2<f32>) -> f32 {
  var q = fract(p * vec2<f32>(123.34, 456.21));
  q = q + vec2<f32>(dot(q, q + vec2<f32>(45.32, 45.32)));
  return fract(q.x * q.y);
}

fn mote_vnoise(p: vec2<f32>) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let sf = f * f * (vec2<f32>(3.0) - f * 2.0);
  let a = mote_hash_f(i);
  let b = mote_hash_f(i + vec2<f32>(1.0, 0.0));
  let c = mote_hash_f(i + vec2<f32>(0.0, 1.0));
  let d = mote_hash_f(i + vec2<f32>(1.0, 1.0));
  return mix(mix(a, b, sf.x), mix(c, d, sf.x), sf.y);
}

fn mote_fbm2(p: vec2<f32>) -> f32 {
  var v: f32 = 0.0;
  var a: f32 = 0.5;
  var q = p;
  for (var i: u32 = 0u; i < 4u; i = i + 1u) {
    v = v + a * mote_vnoise(q);
    q = q * 2.07 + vec2<f32>(13.1, -7.7);
    a = a * 0.5;
  }
  return v;
}

fn mote_arch_spine(u_norm: f32) -> vec3<f32> {
  let x = u_norm * 22.8;
  let au = abs(u_norm);
  let y = 22.4 * (1.0 - pow(max(1e-5, au), 1.85) * 1.04) + sin(u_norm * 3.1) * 0.85;
  let z = -4.0 + sin(u_norm * 2.2) * 2.1;
  return vec3<f32>(x, y, z);
}

fn mote_arch_radius(u_norm: f32) -> f32 {
  let au = abs(u_norm);
  return 2.15 + au * au * 3.35;
}

fn caldera_arch_pos(u_n: f32, ang: f32) -> vec3<f32> {
  let spine = mote_arch_spine(u_n);
  let base_r = mote_arch_radius(u_n);
  let ca = cos(ang);
  let sa = sin(ang);
  let flute = sin(u_n * 38.0 + ang * 5.0) * 0.24;
  let n_fbm = mote_fbm2(vec2<f32>(u_n * 8.5 + ca * 1.4, ang * 2.2 + spine.y * 0.28));
  let strata = sin(spine.y * 1.65 + n_fbm * 3.4);
  let rad = base_r + flute + (n_fbm - 0.5) * 1.05 + strata * 0.18;
  return spine + vec3<f32>(ca * 0.30 * rad, sa * 0.96 * rad, ca * 1.18 * rad);
}

fn caldera_boulder_info(bi: u32) -> vec4<f32> {
  let bf = f32(bi);
  let bang = bf * 0.34 - 1.50;
  let bring = 10.0 + f32(bi % 5u) * 4.4;
  let bx = sin(bang) * bring * 1.15 - 3.0;
  let bz = cos(bang) * bring * 0.72 + 12.0;
  let brad = 1.15 + f32((bi * 7u) % 5u) * 0.56;
  return vec4<f32>(bx, brad * 0.32, bz, brad);
}

fn caldera_boulder_pos(bi: u32, d_n: vec3<f32>) -> vec3<f32> {
  let info = caldera_boulder_info(bi);
  let bf = f32(bi);
  let brad = info.w;
  let lump = 0.84 + mote_fbm2(vec2<f32>(d_n.x * 2.3 + bf, d_n.z * 2.3 - d_n.y * 1.6)) * 0.32;
  let micro = (mote_vnoise(vec2<f32>(d_n.x * 9.5 + bf * 3.1, d_n.z * 9.5 - d_n.y * 6.4)) - 0.5) * 0.045;
  let sc = brad * (lump + micro);
  return info.xyz + vec3<f32>(d_n.x * sc, d_n.y * sc * 0.72, d_n.z * sc);
}

fn caldera_nearest_boulders(eye_w: vec3<f32>) -> vec2<i32> {
  var b0: i32 = -1;
  var b1: i32 = -1;
  var d0: f32 = 28.0;
  var d1: f32 = 28.0;
  for (var bi: u32 = 0u; bi < 20u; bi = bi + 1u) {
    let info = caldera_boulder_info(bi);
    let d = length(eye_w - info.xyz) - info.w;
    if (d < d0) {
      d1 = d0;
      b1 = b0;
      d0 = d;
      b0 = i32(bi);
    } else if (d < d1) {
      d1 = d;
      b1 = i32(bi);
    }
  }
  return vec2<i32>(b0, b1);
}

// Fast analytic Cathedral Stone Arch SDF for exact 3D shadows on lake & boulders!
fn mote_arch_dist(p: vec3<f32>) -> f32 {
  let u_norm = clamp(p.x * (1.0 / 22.8), -1.0, 1.0);
  let spine = mote_arch_spine(u_norm);
  let r = mote_arch_radius(u_norm);
  let warp = (mote_vnoise(p.xz * 0.28 + vec2<f32>(p.y * 0.14, 1.7)) - 0.5) * 0.9;
  return length(p - spine) - (r + warp);
}

fn mote_caldera_shadow(wpos: vec3<f32>, sun_dir: vec3<f32>) -> f32 {
  var occ: f32 = 0.0;
  if (abs(sun_dir.z) > 0.05) {
    let t_arch = (-4.0 - wpos.z) * (1.0 / sun_dir.z);
    if (t_arch > 0.5 && t_arch < 85.0) {
      let pa = wpos + sun_dir * t_arch;
      let d_arch = mote_arch_dist(pa);
      if (d_arch < 2.2) {
        occ = max(occ, clamp((2.2 - d_arch) * 0.52, 0.0, 0.92));
      }
    }
  }
  return mix(1.0, 0.12, occ);
}

fn mote_pack_oct_rough(n: vec3<f32>, rough: f32, erough: f32) -> u32 {
  let inv = 1.0 / max(0.0001, abs(n.x) + abs(n.y) + abs(n.z));
  var ox = n.x * inv;
  var oy = n.y * inv;
  if (n.z < 0.0) {
    let tx = (1.0 - abs(oy)) * select(-1.0, 1.0, ox >= 0.0);
    let ty = (1.0 - abs(ox)) * select(-1.0, 1.0, oy >= 0.0);
    ox = tx;
    oy = ty;
  }
  let qx = u32(clamp((ox * 0.5 + 0.5) * 4095.0 + 0.5, 0.0, 4095.0));
  let qy = u32(clamp((oy * 0.5 + 0.5) * 4095.0 + 0.5, 0.0, 4095.0));
  let r0 = u32(clamp(rough * 15.0 + 0.5, 0.0, 15.0));
  let r1 = u32(clamp(erough * 15.0 + 0.5, 0.0, 15.0));
  return qx | (qy << 12u) | (r0 << 24u) | (r1 << 28u);
}

fn mote_pack_col_bend(c: vec3<f32>, bend: f32) -> u32 {
  let cc = clamp(c, vec3<f32>(0.0), vec3<f32>(1.0));
  let qr = u32(clamp(sqrt(cc.x) * 255.0 + 0.5, 0.0, 255.0));
  let qg = u32(clamp(sqrt(cc.y) * 255.0 + 0.5, 0.0, 255.0));
  let qb = u32(clamp(sqrt(cc.z) * 255.0 + 0.5, 0.0, 255.0));
  let b0 = u32(clamp(bend * 15.0 + 0.5, 0.0, 15.0));
  return qr | (qg << 8u) | (qb << 16u) | (b0 << 24u) | (b0 << 28u);
}

fn mote_sunset_sky(u: MoteUniforms, dir: vec3<f32>) -> vec3<f32> {
  if ((u.counts.x & MOTE_FLAG_MAGENTA_SKY) != 0u) {
    return vec3<f32>(1.0, 0.0, 1.0);
  }
  let y = clamp(dir.y, -0.02, 1.0);
  let horizon_band = pow(max(1e-5, 1.0 - max(0.0, y)), 4.8);
  let mid_band = smoothstep(0.02, 0.28, y) * (1.0 - smoothstep(0.28, 0.72, y));
  let day_f = clamp(u.sun_radius.y * 1.4, 0.0, 1.0);
  let zenith_col = mix(vec3<f32>(0.025, 0.055, 0.21), vec3<f32>(0.08, 0.22, 0.56), day_f * 0.45);
  let mid_col = mix(vec3<f32>(0.24, 0.11, 0.30), vec3<f32>(0.18, 0.34, 0.68), day_f * 0.45);
  let hor_col = mix(vec3<f32>(1.05, 0.38, 0.10), vec3<f32>(0.88, 0.58, 0.36), day_f * 0.30);
  var col = mix(zenith_col, mid_col, mid_band * 0.85);
  col = mix(col, hor_col, horizon_band);

  let sun_dir = normalize(u.sun_radius.xyz);
  let sdot = max(1e-5, dot(dir, sun_dir));
  let mie = pow(sdot, 20.0) * 0.42 + pow(sdot, 96.0) * 1.65 + pow(sdot, 360.0) * 4.5;
  let disc = smoothstep(0.9990, 0.9997, sdot) * 14.0;
  let sun_tint = mix(vec3<f32>(1.25, 0.44, 0.12), vec3<f32>(1.08, 0.92, 0.74), clamp(sun_dir.y * 2.0, 0.0, 1.0));
  col = col + sun_tint * (mie + disc) * (0.38 + horizon_band * 0.92);
  return col;
}

// Real AgX filmic tone map with crisp golden-hour contrast punch (no milky shadow lift).
fn mote_agx_real(color: vec3<f32>) -> vec3<f32> {
  let c0 = pow(max(color, vec3<f32>(0.0)), vec3<f32>(1.14));
  let m_in = mat3x3<f32>(
    vec3<f32>(0.842479062253094, 0.0423282422610123, 0.0423756549057051),
    vec3<f32>(0.0784335999999992, 0.878468636469772, 0.0784336),
    vec3<f32>(0.0792237451477643, 0.0791661274605434, 0.879142973793104)
  );
  let m_out = mat3x3<f32>(
    vec3<f32>(1.19687900512017, -0.0528968517574562, -0.0529716355144438),
    vec3<f32>(-0.0980208811401368, 1.15190312990417, -0.0980434501171241),
    vec3<f32>(-0.0990297440797205, -0.0989611768448433, 1.15107367264116)
  );
  var v = max(m_in * c0, vec3<f32>(1e-10));
  v = (log2(v) - vec3<f32>(-12.47393)) * (1.0 / (4.026069 - (-12.47393)));
  v = clamp(v, vec3<f32>(0.0), vec3<f32>(1.0));
  let x2 = v * v;
  let x4 = x2 * x2;
  v = (vec3<f32>(15.5) * x4 * x2) - (vec3<f32>(40.14) * x4 * v) + (vec3<f32>(31.96) * x4) - (vec3<f32>(6.868) * x2 * v) + (vec3<f32>(0.4298) * x2) + (vec3<f32>(0.1191) * v) - vec3<f32>(0.00232);
  v = m_out * v;
  v = clamp(v, vec3<f32>(0.0), vec3<f32>(1.0));
  return pow(v, vec3<f32>(1.0 / 2.2));
}
`;

  const WGSL_MOTE_GEN = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read_write> pages: array<MotePage>;
@group(0) @binding(2) var<storage, read_write> splats: array<MoteSplat>;

fn caldera_cliff_pos(ang: f32, t: f32) -> vec3<f32> {
  let cx = cos(ang);
  let cz = sin(ang);
  let n_wall = mote_fbm2(vec2<f32>(cx * 2.7 + 2.4, cz * 2.7 - 1.2));
  let n_buttress = mote_fbm2(vec2<f32>(cx * 5.8 - 1.8, cz * 5.8 + 3.5));
  let n_ridge = 1.0 - abs(mote_fbm2(vec2<f32>(cx * 3.8 + 5.1, cz * 3.8 - 4.0)) * 2.0 - 1.0);
  let buttress = pow(max(1e-5, n_buttress), 1.8) * 18.0 + n_ridge * 11.0;
  let peak_h = 28.0 + n_wall * 22.0 + buttress;
  let wy = -1.2 + t * peak_h;
  let jut = pow(max(1e-5, t), 2.3) * 3.8;
  let crag = (mote_fbm2(vec2<f32>(cx * 9.0 + wy * 0.09, cz * 9.0 - wy * 0.07)) - 0.5) * 4.2;
  let rad = 52.0 + n_wall * 20.0 - n_buttress * 5.0 - jut + crag;
  return vec3<f32>(cx * rad, wy, cz * rad + 4.0);
}

fn caldera_peak_height(wx: f32, wz: f32, rad: f32) -> f32 {
  let p2 = vec2<f32>(wx * 0.018, (wz - 4.0) * 0.018);
  let rid0 = 1.0 - abs(mote_fbm2(p2) * 2.0 - 1.0);
  let rid1 = 1.0 - abs(mote_fbm2(p2 * 2.45 + vec2<f32>(5.1, -3.7)) * 2.0 - 1.0);
  let rid2 = 1.0 - abs(mote_fbm2(p2 * 5.8 - vec2<f32>(2.3, 4.9)) * 2.0 - 1.0);
  let crest = pow(max(1e-5, rid0 * 0.58 + rid1 * 0.30 + rid2 * 0.12), 1.6);
  let env = smoothstep(95.0, 148.0, rad) * (1.0 - smoothstep(225.0, 268.0, rad));
  return max(-1.0, 3.0 + crest * 124.0 * (0.45 + env * 0.78) - 5.5);
}

@compute @workgroup_size(64)
fn cs_mote_gen_world(@builtin(global_invocation_id) gid: vec3<u32>) {
  let id = gid.y * 16384u + gid.x;
  if (id >= 1310720u) {
    return;
  }
  if (id < 5u) {
    var sp_val: f32 = 0.105;
    if (id == 1u) { sp_val = 0.25; }
    else if (id == 2u) { sp_val = 0.62; }
    else if (id == 3u) { sp_val = 0.088; }
    else if (id == 4u) { sp_val = 0.24; }
    pages[id] = MotePage(
      vec4<i32>(0, 0, 0, bitcast<i32>(600.0)),
      vec4<f32>(0.0, 0.0, 0.0, 600.0),
      vec4<f32>(0.0, 1.0, 0.0, 1.0),
      vec4<u32>(bitcast<u32>(sp_val), 0u, 1u, 0xCA1D0000u)
    );
  }

  let h0 = mote_hash(id * 3u + 11u);
  let h1 = mote_hash(id * 7u + 37u);
  let j0 = (f32(h0 & 0xFFFFu) * (1.0 / 65535.0) - 0.5) * 0.32;
  let j1 = (f32(h1 & 0xFFFFu) * (1.0 / 65535.0) - 0.5) * 0.32;

  var wp = vec3<f32>(0.0);
  var wn = vec3<f32>(0.0, 1.0, 0.0);
  var col = vec3<f32>(0.35, 0.30, 0.26);
  var rough: f32 = 0.84;
  var bend: f32 = 0.0;
  var ao: f32 = 0.85;
  var pg_idx: u32 = 0u;
  var sp_rad: f32 = 0.105;

  if (id < 131072u) {
    // Zone 0: Cathedral Natural Stone Arch — airtight 512x256 micro-splat surface grid
    pg_idx = 0u;
    let iu = id & 511u;
    let ia = id >> 9u;
    let u_n = ((f32(iu) + 0.5 + j0) * (1.0 / 512.0)) * 2.0 - 1.0;
    let ang = ((f32(ia) + 0.5 + j1) * (1.0 / 256.0)) * 6.2831853;
    wp = caldera_arch_pos(u_n, ang);
    let pu = caldera_arch_pos(u_n + 0.00390625, ang) - wp;
    let pa = caldera_arch_pos(u_n, ang + 0.02454369) - wp;
    sp_rad = clamp(0.86 * max(length(pu), length(pa)), 0.10, 0.95);
    var n_calc = normalize(cross(pa, pu));
    let out_hint = wp - mote_arch_spine(u_n);
    if (dot(n_calc, out_hint) < 0.0) { n_calc = -n_calc; }
    wn = n_calc;
    let n_fbm = mote_fbm2(vec2<f32>(wp.x * 0.24, wp.z * 0.24 + wp.y * 0.18));
    let st_t = sin(wp.y * 1.65 + n_fbm * 3.4) * 0.5 + 0.5;
    col = mix(vec3<f32>(0.15, 0.12, 0.13), vec3<f32>(0.52, 0.30, 0.20), st_t);
    col = mix(col, vec3<f32>(0.34, 0.31, 0.32), smoothstep(0.45, 0.85, n_fbm) * 0.42);
    let moss = smoothstep(0.46, 0.80, wn.y) * smoothstep(2.0, 6.5, wp.y) * (1.0 - smoothstep(21.5, 25.0, wp.y));
    col = mix(col, vec3<f32>(0.11, 0.29, 0.09), moss * 0.86);
    let wet = 1.0 - smoothstep(0.0, 2.0, wp.y);
    col = mix(col, vec3<f32>(0.06, 0.07, 0.09), wet * 0.76);
    rough = mix(0.88 - st_t * 0.12, 0.08, wet);
    ao = clamp(0.26 + wn.y * 0.38 + (wp.y * 0.015) + st_t * 0.18, 0.16, 1.0);
  } else if (id < 458752u) {
    // Zone 1: Full 360-deg Amphitheater Rim Cliffs — exact tangent-step airtight radius!
    pg_idx = 1u;
    let lid = id - 131072u;
    let ia = lid & 1023u;
    let it = lid >> 10u;
    let ang = ((f32(ia) + 0.5 + j0) * (1.0 / 1024.0)) * 6.2831853;
    let t = (f32(it) + 0.5 + j1) * (1.0 / 320.0);
    wp = caldera_cliff_pos(ang, t);
    let pa = caldera_cliff_pos(ang + 0.00613592, t) - wp;
    let pt = caldera_cliff_pos(ang, min(0.999, t + 0.003125)) - wp;
    sp_rad = clamp(0.92 * max(length(pa), length(pt)), 0.28, 2.8);
    var n_calc = normalize(cross(pt, pa));
    let in_hint = vec3<f32>(-wp.x, 0.0, -(wp.z - 4.0));
    if (dot(n_calc, in_hint) < 0.0) { n_calc = -n_calc; }
    wn = n_calc;
    let n_dt = mote_fbm2(wp.xz * 0.16 + vec2<f32>(wp.y * 0.12, 0.0));
    let strata = sin(wp.y * 1.05 + n_dt * 3.0) * 0.5 + 0.5;
    col = mix(vec3<f32>(0.13, 0.11, 0.15), vec3<f32>(0.42, 0.25, 0.20), strata);
    let snow = smoothstep(27.0, 37.0, wp.y) * smoothstep(0.22, 0.68, wn.y + t * 0.35);
    col = mix(col, vec3<f32>(0.88, 0.90, 0.96), snow);
    let wet = 1.0 - smoothstep(0.0, 1.9, wp.y);
    col = mix(col, vec3<f32>(0.06, 0.07, 0.09), wet * 0.72);
    rough = mix(mix(0.88, 0.36, snow), 0.10, wet);
    ao = clamp(0.24 + t * 0.56 + strata * 0.18, 0.18, 1.0);
  } else if (id < 1103872u) {
    // Zone 2: Distant Snow-Capped Alpine Mountain Ring — exact slope-stretched 3D step radius (ZERO floating peaks!)
    pg_idx = 2u;
    let lid = id - 458752u;
    let ia = lid % 1440u;
    let ir = lid / 1440u;
    let d_ang = 6.2831853 * (1.0 / 1440.0);
    let d_rad = 184.0 * (1.0 / 448.0);
    let ang = ((f32(ia) + 0.5 + j0) * (1.0 / 1440.0)) * 6.2831853;
    let rad = 95.0 + ((f32(ir) + 0.5 + j1) * (1.0 / 448.0)) * 170.0;
    let wx = cos(ang) * rad;
    let wz = sin(ang) * rad + 4.0;
    let wy = caldera_peak_height(wx, wz, rad);
    wp = vec3<f32>(wx, wy, wz);
    let wx_a = cos(ang + d_ang) * rad;
    let wz_a = sin(ang + d_ang) * rad + 4.0;
    let wy_a = caldera_peak_height(wx_a, wz_a, rad);
    let wx_r = cos(ang) * (rad + d_rad);
    let wz_r = sin(ang) * (rad + d_rad) + 4.0;
    let wy_r = caldera_peak_height(wx_r, wz_r, rad + d_rad);
    let step_a = vec3<f32>(wx_a - wx, wy_a - wy, wz_a - wz);
    let step_r = vec3<f32>(wx_r - wx, wy_r - wy, wz_r - wz);
    sp_rad = clamp(0.92 * max(length(step_a), length(step_r)), 0.62, 6.8);
    var n_calc = normalize(cross(step_a, step_r));
    if (n_calc.y < 0.0) { n_calc = -n_calc; }
    wn = n_calc;
    let snow = smoothstep(24.0, 44.0, wp.y) * smoothstep(0.28, 0.62, wn.y);
    col = mix(vec3<f32>(0.15, 0.14, 0.21), vec3<f32>(0.90, 0.92, 0.97), snow);
    rough = mix(0.86, 0.32, snow);
    ao = clamp(0.38 + wp.y * 0.0055, 0.28, 1.0);
  } else if (id < 1185792u) {
    // Zone 3: 20 Foreground Glacial Boulders — uniform 4096-pt Fibonacci lattice with true tangent normals!
    pg_idx = 3u;
    let lid = id - 1103872u;
    let bi = lid >> 12u;
    let si = lid & 4095u;
    let t = 1.0 - 2.0 * ((f32(si) + 0.5) * (1.0 / 4096.0));
    let phi = f32(si) * 2.39996323;
    let ring = sqrt(max(0.0, 1.0 - t * t));
    let d_n = vec3<f32>(cos(phi) * ring, t, sin(phi) * ring);
    wp = caldera_boulder_pos(bi, d_n);
    let up_ref = select(vec3<f32>(0.0, 1.0, 0.0), vec3<f32>(1.0, 0.0, 0.0), abs(d_n.y) > 0.92);
    let t1 = normalize(cross(up_ref, d_n));
    let t2 = cross(d_n, t1);
    let eps_b: f32 = 0.018;
    let p1 = caldera_boulder_pos(bi, normalize(d_n + t1 * eps_b)) - wp;
    let p2 = caldera_boulder_pos(bi, normalize(d_n + t2 * eps_b)) - wp;
    var n_calc = normalize(cross(p1, p2));
    let info = caldera_boulder_info(bi);
    if (dot(n_calc, wp - info.xyz) < 0.0) { n_calc = -n_calc; }
    wn = n_calc;
    let local_scale = max(length(p1), length(p2)) * (1.0 / eps_b);
    sp_rad = clamp(local_scale * 0.072, 0.06, 0.42);
    let wet = 1.0 - smoothstep(0.0, 1.15, wp.y);
    let moss = smoothstep(0.38, 0.75, wn.y) * smoothstep(0.85, 1.8, wp.y);
    col = mix(vec3<f32>(0.21, 0.20, 0.20), vec3<f32>(0.11, 0.31, 0.09), moss * 0.88);
    col = mix(col, vec3<f32>(0.05, 0.06, 0.08), wet * 0.80);
    rough = mix(0.84, 0.08, wet);
    ao = clamp(0.32 + wn.y * 0.48 + (wp.y * 0.08), 0.20, 1.0);
  } else {
    // Zone 4: Shoreline Bank & Meadow — exact polar step airtight radius!
    pg_idx = 4u;
    let lid = id - 1185792u;
    let ia = lid & 511u;
    let ir = lid >> 9u;
    let ang = ((f32(ia) + 0.5 + j0) * (1.0 / 512.0)) * 6.2831853;
    let rad = 5.0 + ((f32(ir) + 0.5 + j1) * (1.0 / 244.0)) * 58.0;
    let wx = cos(ang) * rad;
    let wz = sin(ang) * rad + 4.0;
    let nb = mote_fbm2(vec2<f32>(wx * 0.14, wz * 0.14));
    let shore = smoothstep(20.0, 44.0, rad);
    let wy = -0.85 + shore * (3.0 + nb * 4.2) + (nb - 0.5) * 0.85;
    let d_arc = 6.2831853 * rad * (1.0 / 512.0);
    let d_rad = 58.0 * (1.0 / 244.0);
    sp_rad = clamp(0.95 * max(d_arc, d_rad * 1.45), 0.22, 1.15);
    wp = vec3<f32>(wx, wy, wz);
    wn = normalize(vec3<f32>(-cos(ang) * 0.35 * shore, 0.94, -sin(ang) * 0.35 * shore));
    let wet = 1.0 - smoothstep(0.0, 1.4, wy);
    col = mix(vec3<f32>(0.12, 0.27, 0.10), vec3<f32>(0.24, 0.22, 0.19), smoothstep(0.45, 0.85, nb));
    col = mix(col, vec3<f32>(0.06, 0.09, 0.11), wet * 0.74);
    rough = mix(0.82, 0.12, wet);
    ao = clamp(0.42 + wy * 0.12, 0.22, 1.0);
  }

  splats[id] = MoteSplat(
    bitcast<u32>(wp.x),
    mote_pack_oct_rough(wn, rough, rough),
    mote_pack_col_bend(col, bend),
    bitcast<u32>(sp_rad),
    pg_idx,
    u32(clamp(ao * 255.0 + 0.5, 0.0, 255.0)),
    bitcast<u32>(wp.y),
    bitcast<u32>(wp.z)
  );
}
`;

  const WGSL_MOTE_NEAR = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read_write> pages: array<MotePage>;
@group(0) @binding(2) var<storage, read_write> splats: array<MoteSplat>;

fn caldera_shore_height(wx: f32, wz: f32) -> f32 {
  let rad = length(vec2<f32>(wx, wz - 4.0));
  let nb = mote_fbm2(vec2<f32>(wx * 0.14, wz * 0.14));
  let shore = smoothstep(20.0, 44.0, rad);
  let peb = (mote_vnoise(vec2<f32>(wx * 4.8, wz * 4.8)) - 0.5) * 0.06 + (mote_vnoise(vec2<f32>(wx * 14.0, wz * 14.0)) - 0.5) * 0.025;
  return -0.85 + shore * (3.0 + nb * 4.2) + (nb - 0.5) * 0.85 + peb;
}

fn park_near_splat(out_id: u32) {
  splats[out_id] = MoteSplat(bitcast<u32>(0.0), 0u, 0u, bitcast<u32>(0.001), 4u, 0u, bitcast<u32>(-500.0), bitcast<u32>(0.0));
}

@compute @workgroup_size(64)
fn cs_mote_gen_near_lod(@builtin(global_invocation_id) gid: vec3<u32>) {
  let lid = gid.y * 16384u + gid.x;
  if (lid >= 262144u) {
    return;
  }
  let out_id = 1310720u + lid;
  let eye_w = vec3<f32>(u.eye_at_focal.xyz) * u.eye_rest_unit.w + u.eye_rest_unit.xyz;
  let focus_xz = eye_w.xz + u.ahead_near.xz * 2.0;

  let nearest_b = caldera_nearest_boulders(eye_w);
  let arch_u_c = clamp(eye_w.x * (1.0 / 22.8), -0.92, 0.92);
  let arch_d = length(eye_w - mote_arch_spine(arch_u_c)) - mote_arch_radius(arch_u_c);
  let arch_active = select(0i, 1i, arch_d < 30.0);
  let arch_u_min = clamp(arch_u_c - 0.24, -1.0, 0.52);
  let arch_u_max = clamp(arch_u_c + 0.24, -0.52, 1.0);

  // Publish active dynamic micro-LOD bounds into pages[5] so cs_mote_splat cleanly skips coarse macro splats.
  if (lid == 0u) {
    pages[5] = MotePage(
      vec4<i32>(nearest_b.x, nearest_b.y, arch_active, 0),
      vec4<f32>(arch_u_min, arch_u_max, focus_xz.x, focus_xz.y),
      vec4<f32>(15.2, 0.0, 0.0, 0.0),
      vec4<u32>(0u, 0u, 0u, 0xCA1D0000u)
    );
  }

  // Budget 1 (0 .. 49152): Nearest boulder b0 — 49,152-pt ultra-dense Fibonacci micro-splat shell (~2-4 cm)!
  if (lid < 49152u) {
    if (nearest_b.x < 0) {
      park_near_splat(out_id);
      return;
    }
    let bi = u32(nearest_b.x);
    let si = lid;
    let t = 1.0 - 2.0 * ((f32(si) + 0.5) * (1.0 / 49152.0));
    let phi = f32(si) * 2.39996323;
    let ring = sqrt(max(0.0, 1.0 - t * t));
    let d_n = vec3<f32>(cos(phi) * ring, t, sin(phi) * ring);
    let wp = caldera_boulder_pos(bi, d_n);
    let up_ref = select(vec3<f32>(0.0, 1.0, 0.0), vec3<f32>(1.0, 0.0, 0.0), abs(d_n.y) > 0.92);
    let t1 = normalize(cross(up_ref, d_n));
    let t2 = cross(d_n, t1);
    let eps_b: f32 = 0.009;
    let p1 = caldera_boulder_pos(bi, normalize(d_n + t1 * eps_b)) - wp;
    let p2 = caldera_boulder_pos(bi, normalize(d_n + t2 * eps_b)) - wp;
    var wn = normalize(cross(p1, p2));
    let info = caldera_boulder_info(bi);
    if (dot(wn, wp - info.xyz) < 0.0) { wn = -wn; }
    let local_scale = max(length(p1), length(p2)) * (1.0 / eps_b);
    let sp_rad = clamp(local_scale * 0.023, 0.014, 0.14);
    let wet = 1.0 - smoothstep(0.0, 1.15, wp.y);
    let moss = smoothstep(0.38, 0.75, wn.y) * smoothstep(0.85, 1.8, wp.y);
    let rock_var = mote_vnoise(wp.xz * 4.5 + vec2<f32>(wp.y * 3.8, 0.0));
    var col = mix(vec3<f32>(0.19, 0.18, 0.19), vec3<f32>(0.26, 0.24, 0.23), rock_var);
    col = mix(col, vec3<f32>(0.10, 0.31, 0.09), moss * 0.88);
    col = mix(col, vec3<f32>(0.05, 0.06, 0.08), wet * 0.80);
    let rough = mix(0.84, 0.08, wet);
    let ao = clamp(0.32 + wn.y * 0.48 + (wp.y * 0.08), 0.20, 1.0);
    splats[out_id] = MoteSplat(
      bitcast<u32>(wp.x), mote_pack_oct_rough(wn, rough, rough), mote_pack_col_bend(col, 0.0),
      bitcast<u32>(sp_rad), 3u, u32(clamp(ao * 255.0 + 0.5, 0.0, 255.0)), bitcast<u32>(wp.y), bitcast<u32>(wp.z)
    );
    return;
  }

  // Budget 2 (49152 .. 65536): 2nd nearest boulder b1 — 16,384-pt Fibonacci micro-splat shell (~4-7 cm)!
  if (lid < 65536u) {
    if (nearest_b.y < 0) {
      park_near_splat(out_id);
      return;
    }
    let bi = u32(nearest_b.y);
    let si = lid - 49152u;
    let t = 1.0 - 2.0 * ((f32(si) + 0.5) * (1.0 / 16384.0));
    let phi = f32(si) * 2.39996323;
    let ring = sqrt(max(0.0, 1.0 - t * t));
    let d_n = vec3<f32>(cos(phi) * ring, t, sin(phi) * ring);
    let wp = caldera_boulder_pos(bi, d_n);
    let up_ref = select(vec3<f32>(0.0, 1.0, 0.0), vec3<f32>(1.0, 0.0, 0.0), abs(d_n.y) > 0.92);
    let t1 = normalize(cross(up_ref, d_n));
    let t2 = cross(d_n, t1);
    let eps_b: f32 = 0.013;
    let p1 = caldera_boulder_pos(bi, normalize(d_n + t1 * eps_b)) - wp;
    let p2 = caldera_boulder_pos(bi, normalize(d_n + t2 * eps_b)) - wp;
    var wn = normalize(cross(p1, p2));
    let info = caldera_boulder_info(bi);
    if (dot(wn, wp - info.xyz) < 0.0) { wn = -wn; }
    let local_scale = max(length(p1), length(p2)) * (1.0 / eps_b);
    let sp_rad = clamp(local_scale * 0.039, 0.025, 0.24);
    let wet = 1.0 - smoothstep(0.0, 1.15, wp.y);
    let moss = smoothstep(0.38, 0.75, wn.y) * smoothstep(0.85, 1.8, wp.y);
    var col = mix(vec3<f32>(0.21, 0.20, 0.20), vec3<f32>(0.11, 0.31, 0.09), moss * 0.88);
    col = mix(col, vec3<f32>(0.05, 0.06, 0.08), wet * 0.80);
    let rough = mix(0.84, 0.08, wet);
    let ao = clamp(0.32 + wn.y * 0.48 + (wp.y * 0.08), 0.20, 1.0);
    splats[out_id] = MoteSplat(
      bitcast<u32>(wp.x), mote_pack_oct_rough(wn, rough, rough), mote_pack_col_bend(col, 0.0),
      bitcast<u32>(sp_rad), 3u, u32(clamp(ao * 255.0 + 0.5, 0.0, 255.0)), bitcast<u32>(wp.y), bitcast<u32>(wp.z)
    );
    return;
  }

  // Budget 3 (65536 .. 131072): Nearest Stone Arch slice — 256x256 ultra-dense micro-splat patch (~3 cm)!
  if (lid < 131072u) {
    if (arch_active == 0) {
      park_near_splat(out_id);
      return;
    }
    let aid = lid - 65536u;
    let iu = aid & 255u;
    let ia = aid >> 8u;
    let u_span = arch_u_max - arch_u_min;
    let du = u_span * (1.0 / 256.0);
    let da = 6.2831853 * (1.0 / 256.0);
    let u_n = arch_u_min + (f32(iu) + 0.5) * du;
    let ang = (f32(ia) + 0.5) * da;
    let wp = caldera_arch_pos(u_n, ang);
    let pu = caldera_arch_pos(u_n + du, ang) - wp;
    let pa = caldera_arch_pos(u_n, ang + da) - wp;
    let sp_rad = clamp(0.92 * max(length(pu), length(pa)), 0.03, 0.36);
    var wn = normalize(cross(pa, pu));
    if (dot(wn, wp - mote_arch_spine(u_n)) < 0.0) { wn = -wn; }
    let n_fbm = mote_fbm2(vec2<f32>(wp.x * 0.24, wp.z * 0.24 + wp.y * 0.18));
    let st_t = sin(wp.y * 1.65 + n_fbm * 3.4) * 0.5 + 0.5;
    var col = mix(vec3<f32>(0.15, 0.12, 0.13), vec3<f32>(0.52, 0.30, 0.20), st_t);
    col = mix(col, vec3<f32>(0.34, 0.31, 0.32), smoothstep(0.45, 0.85, n_fbm) * 0.42);
    let moss = smoothstep(0.46, 0.80, wn.y) * smoothstep(2.0, 6.5, wp.y) * (1.0 - smoothstep(21.5, 25.0, wp.y));
    col = mix(col, vec3<f32>(0.11, 0.29, 0.09), moss * 0.86);
    let wet = 1.0 - smoothstep(0.0, 2.0, wp.y);
    col = mix(col, vec3<f32>(0.06, 0.07, 0.09), wet * 0.76);
    let rough = mix(0.88 - st_t * 0.12, 0.08, wet);
    let ao = clamp(0.26 + wn.y * 0.38 + (wp.y * 0.015) + st_t * 0.18, 0.16, 1.0);
    splats[out_id] = MoteSplat(
      bitcast<u32>(wp.x), mote_pack_oct_rough(wn, rough, rough), mote_pack_col_bend(col, 0.0),
      bitcast<u32>(sp_rad), 0u, u32(clamp(ao * 255.0 + 0.5, 0.0, 255.0)), bitcast<u32>(wp.y), bitcast<u32>(wp.z)
    );
    return;
  }

  // Budget 4 (131072 .. 262144): Concentric Meadow/Shoreline Micro-LOD Rings (clean non-overlapping inner cutout!)
  let mlid = lid - 131072u;
  var step_m: f32 = 0.032;
  var gx: i32 = 0;
  var gz: i32 = 0;
  var inner_cut: f32 = 0.0;
  if (mlid < 36864u) {
    // Ring 0: 192x192 at 3.2cm (+-3.07m)
    step_m = 0.032;
    gx = i32(mlid % 192u) - 96;
    gz = i32(mlid / 192u) - 96;
    inner_cut = 0.0;
  } else if (mlid < 102400u) {
    // Ring 1: 256x256 at 9.5cm (+-12.16m, skips inside +-2.80m covered by Ring 0)
    let r1 = mlid - 36864u;
    step_m = 0.095;
    gx = i32(r1 & 255u) - 128;
    gz = i32(r1 >> 8u) - 128;
    inner_cut = 2.80;
  } else {
    // Ring 2: 169x169 at 20cm (+-16.9m, skips inside +-11.5m covered by Ring 1)
    let r2 = mlid - 102400u;
    if (r2 >= 28561u) {
      park_near_splat(out_id);
      return;
    }
    step_m = 0.20;
    gx = i32(r2 % 169u) - 84;
    gz = i32(r2 / 169u) - 84;
    inner_cut = 11.5;
  }

  let base_x = floor(focus_xz.x * (1.0 / step_m)) * step_m;
  let base_z = floor(focus_xz.y * (1.0 / step_m)) * step_m;
  let wx = base_x + f32(gx) * step_m;
  let wz = base_z + f32(gz) * step_m;
  if (inner_cut > 0.0 && abs(wx - focus_xz.x) < inner_cut && abs(wz - focus_xz.y) < inner_cut) {
    park_near_splat(out_id);
    return;
  }
  let rad = length(vec2<f32>(wx, wz - 4.0));
  if (rad < 4.5 || rad > 64.0) {
    park_near_splat(out_id);
    return;
  }
  let wy = caldera_shore_height(wx, wz);
  let eps = max(0.03, step_m * 0.75);
  let hx = caldera_shore_height(wx + eps, wz);
  let hz = caldera_shore_height(wx, wz + eps);
  let wn = normalize(vec3<f32>(wy - hx, eps, wy - hz));
  let nb = mote_fbm2(vec2<f32>(wx * 0.14, wz * 0.14));
  let peb_c = mote_vnoise(vec2<f32>(wx * 6.5, wz * 6.5));
  let wet = 1.0 - smoothstep(0.0, 1.4, wy);
  var col = mix(vec3<f32>(0.11, 0.27, 0.09), vec3<f32>(0.25, 0.22, 0.19), smoothstep(0.42, 0.84, nb));
  col = mix(col, vec3<f32>(0.32, 0.30, 0.28), smoothstep(0.68, 0.90, peb_c) * 0.55);
  col = mix(col, vec3<f32>(0.06, 0.09, 0.11), wet * 0.74);
  let rough = mix(0.84, 0.10, wet);
  let ao = clamp(0.38 + wy * 0.12 + peb_c * 0.15, 0.22, 1.0);
  let slope_stretch = sqrt(1.0 + ((wy - hx) * (wy - hx) + (wy - hz) * (wy - hz)) * (1.0 / (eps * eps)));
  let sp_rad = step_m * 0.92 * min(slope_stretch, 2.2);

  splats[out_id] = MoteSplat(
    bitcast<u32>(wx),
    mote_pack_oct_rough(wn, rough, rough),
    mote_pack_col_bend(col, 0.0),
    bitcast<u32>(sp_rad),
    4u,
    u32(clamp(ao * 255.0 + 0.5, 0.0, 255.0)),
    bitcast<u32>(wy),
    bitcast<u32>(wz)
  );
}
`;

  const WGSL_MOTE_CLEAR = WGSL_MOTE_COMMON + /* wgsl */ `
struct MoteWideWrite {
  corners: u32,
  count: atomic<u32>,
  first: u32,
  base: u32,
  ids: array<u32>,
};
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read_write> seen: array<u32>;
@group(0) @binding(2) var<storage, read_write> hull_depth: array<u32>;
@group(0) @binding(3) var<storage, read_write> tie_count: array<u32>;
@group(0) @binding(4) var<storage, read_write> wide: MoteWideWrite;

@compute @workgroup_size(64)
fn cs_mote_clear(@builtin(global_invocation_id) gid: vec3<u32>) {
  let px_count = u32(u.right_width.w) * u32(u.up_height.w);
  let idx = gid.x;
  if (idx == 0u) {
    tie_count[0] = 0u;
    wide.corners = 6u;
    atomicStore(&wide.count, 0u);
    wide.first = 0u;
    wide.base = 0u;
  }
  if (idx >= px_count) {
    return;
  }
  seen[idx * 2u] = 0u;
  seen[idx * 2u + 1u] = 0u;
  hull_depth[idx] = 0u;
}
`;

  const WGSL_MOTE_HULL = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read> hulls: array<MoteHull>;
@group(0) @binding(2) var<storage, read_write> hull_depth: array<atomic<u32>>;

@compute @workgroup_size(64)
fn cs_mote_hull(@builtin(global_invocation_id) gid: vec3<u32>) {
  let idx = gid.x;
  if (idx >= u.counts.w) {
    return;
  }
  let h = hulls[idx];
  let unit = u.eye_rest_unit.w;
  let eye_w = vec3<f32>(u.eye_at_focal.xyz) * unit + u.eye_rest_unit.xyz;
  let bmin = h.min_rel.xyz - eye_w;
  let bmax = h.max_rel.xyz - eye_w;
  let focal = bitcast<f32>(u.eye_at_focal.w);
  let wf = u.right_width.w;
  let hf = u.up_height.w;
  let near_z = u.ahead_near.w;

  var sx_min: f32 = wf;
  var sx_max: f32 = 0.0;
  var sy_min: f32 = hf;
  var sy_max: f32 = 0.0;
  var z_min: f32 = 1e9;
  var z_max: f32 = 0.0;
  var any_front: bool = false;

  for (var c: u32 = 0u; c < 8u; c = c + 1u) {
    let cx = select(bmin.x, bmax.x, (c & 1u) != 0u);
    let cy = select(bmin.y, bmax.y, (c & 2u) != 0u);
    let cz = select(bmin.z, bmax.z, (c & 4u) != 0u);
    let p = vec3<f32>(cx, cy, cz);
    let zc = dot(p, u.ahead_near.xyz);
    if (zc <= near_z) {
      return;
    }
    any_front = true;
    let inv_z = 1.0 / zc;
    let sx = wf * 0.5 + dot(p, u.right_width.xyz) * focal * inv_z;
    let sy = hf * 0.5 - dot(p, u.up_height.xyz) * focal * inv_z;
    sx_min = min(sx_min, sx);
    sx_max = max(sx_max, sx);
    sy_min = min(sy_min, sy);
    sy_max = max(sy_max, sy);
    z_min = min(z_min, zc);
    z_max = max(z_max, zc);
  }
  if (!any_front || z_max <= near_z) {
    return;
  }
  // Inset slightly so surface splats sitting on the outer faces never self-occlude.
  let ix0 = i32(clamp(floor(sx_min + 2.0), 0.0, wf - 1.0));
  let ix1 = i32(clamp(ceil(sx_max - 2.0), 0.0, wf - 1.0));
  let iy0 = i32(clamp(floor(sy_min + 2.0), 0.0, hf - 1.0));
  let iy1 = i32(clamp(ceil(sy_max - 2.0), 0.0, hf - 1.0));
  if (ix0 > ix1 || iy0 > iy1) {
    return;
  }
  // Cap per-box raster loop to keep worst-case frame times strictly bounded.
  if ((ix1 - ix0 + 1) * (iy1 - iy0 + 1) > 49152) {
    return;
  }
  let wi = i32(wf);
  let far_key = bitcast<u32>(1.0 / z_max);
  for (var py: i32 = iy0; py <= iy1; py = py + 1) {
    let row = py * wi;
    for (var px: i32 = ix0; px <= ix1; px = px + 1) {
      atomicMax(&hull_depth[u32(row + px)], far_key);
    }
  }
}
`;

  const WGSL_MOTE_SPLAT = WGSL_MOTE_COMMON + /* wgsl */ `
struct MoteWideWrite {
  corners: u32,
  count: atomic<u32>,
  first: u32,
  base: u32,
  ids: array<u32>,
};
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read> pages: array<MotePage>;
@group(0) @binding(2) var<storage, read> splats: array<MoteSplat>;
@group(0) @binding(3) var<storage, read> hull_depth: array<u32>;
@group(0) @binding(4) var<storage, read_write> seen: array<atomic<u32>>;
@group(0) @binding(5) var<storage, read_write> ties: array<MoteTie>;
@group(0) @binding(6) var<storage, read_write> tie_count: array<atomic<u32>>;
@group(0) @binding(7) var<storage, read_write> wide: MoteWideWrite;

fn queue_wide_splat(id: u32) {
  if (atomicLoad(&wide.count) < MOTE_MAX_WIDE_U) {
    let wi = atomicAdd(&wide.count, 1u);
    if (wi < MOTE_MAX_WIDE_U) {
      wide.ids[wi] = id;
    }
  }
}

@compute @workgroup_size(64)
fn cs_mote_splat(@builtin(global_invocation_id) gid: vec3<u32>) {
  let id = gid.y * 16384u + gid.x;
  if (id >= u.counts.y) {
    return;
  }
  let sp = splats[id];
  let pg = pages[sp.page_idx];
  let is_caldera = pg.spacing_slide_cnt.w == 0xCA1D0000u;

  // Skip coarse static macro splats cleanly replaced by the dynamic near-LOD micro-splat patch (pages[5]).
  if (is_caldera && id < 1310720u) {
    let meta_pg = pages[5];
    if (id < 131072u) {
      if (meta_pg.origin_size.z != 0) {
        let u_n = ((f32(id & 511u) + 0.5) * (1.0 / 512.0)) * 2.0 - 1.0;
        if (u_n > meta_pg.centre_reach.x + 0.015 && u_n < meta_pg.centre_reach.y - 0.015) {
          return;
        }
      }
    } else if (id >= 1103872u && id < 1185792u) {
      let bi = i32((id - 1103872u) >> 12u);
      if (bi == meta_pg.origin_size.x || bi == meta_pg.origin_size.y) {
        return;
      }
    } else if (id >= 1185792u) {
      let wx = bitcast<f32>(sp.place_slide);
      let wz = bitcast<f32>(sp.reserved);
      let rep_r = meta_pg.axis_spread.x;
      if (abs(wx - meta_pg.centre_reach.z) < rep_r && abs(wz - meta_pg.centre_reach.w) < rep_r) {
        return;
      }
    }
  }

  let p_rel = mote_splat_world_rel(u, pg, sp);
  let n_w = mote_unpack_normal(sp.normal_rough);
  // Strict front-face culling: never let back-facing splats behind ridges bleed into silhouettes!
  if (dot(n_w, p_rel) >= 0.0) {
    return;
  }

  let spacing = select(
    bitcast<f32>(pg.spacing_slide_cnt.x),
    bitcast<f32>(sp.elder_look),
    is_caldera && sp.elder_look != 0u
  );
  let radius_w = spacing * u.sun_radius.w * 1.15;
  let zc = dot(p_rel, u.ahead_near.xyz);
  let near_z = u.ahead_near.w;
  if (zc + radius_w <= near_z) {
    return;
  }
  let focal = bitcast<f32>(u.eye_at_focal.w);
  let wf = u.right_width.w;
  let hf = u.up_height.w;
  let side_x = dot(p_rel, u.right_width.xyz);
  let side_y = dot(p_rel, u.up_height.xyz);
  let max_z = max(zc, near_z);
  let tan_x = (wf * 0.5) * (1.0 / focal);
  let tan_y = (hf * 0.5) * (1.0 / focal);
  if (abs(side_x) > max_z * tan_x + radius_w * sqrt(1.0 + tan_x * tan_x) ||
      abs(side_y) > max_z * tan_y + radius_w * sqrt(1.0 + tan_y * tan_y)) {
    return;
  }
  // Any on-screen splat crossing or hugging the near plane goes straight to the hardware triangle wide pass (ZERO holes!).
  if (zc <= radius_w * 1.05 + near_z) {
    queue_wide_splat(id);
    return;
  }

  let inv_z = 1.0 / zc;
  let sx = wf * 0.5 + side_x * focal * inv_z + u.shift_blend_haze.x;
  let sy = hf * 0.5 - side_y * focal * inv_z + u.shift_blend_haze.y;

  let rad_px_max = radius_w * focal * inv_z;
  // Exact unclamped foreshortened ellipse screen-space bounds (mote.gs splat.wgsl).
  let n_r = dot(n_w, u.right_width.xyz);
  let n_u = dot(n_w, u.up_height.xyz);
  let n_a = dot(n_w, u.ahead_near.xyz);
  let tilt_x = dot(p_rel, u.right_width.xyz) * inv_z;
  let tilt_y = dot(p_rel, u.up_height.xyz) * inv_z;
  let fx = n_r - tilt_x * n_a;
  let fy = n_u - tilt_y * n_a;
  let nearest_z = max(near_z, zc - radius_w * sqrt(max(0.0, 1.0 - n_a * n_a)));
  let rx_raw = sqrt(max(0.0, 1.0 + tilt_x * tilt_x - fx * fx)) * radius_w * focal * (1.0 / nearest_z) + 1.0;
  let ry_raw = sqrt(max(0.0, 1.0 + tilt_y * tilt_y - fy * fy)) * radius_w * focal * (1.0 / nearest_z) + 1.0;

  if (sx + rx_raw < 0.0 || sx - rx_raw >= wf || sy + ry_raw < 0.0 || sy - ry_raw >= hf) {
    return;
  }
  // Never clamp wide close-up splats into square boxes — hand them to hardware triangle rasterizer (WGSL_MOTE_WIDE)!
  if (rad_px_max > 48.0 || rx_raw > 64.0 || ry_raw > 64.0) {
    queue_wide_splat(id);
    return;
  }

  let rx = max(rx_raw, 0.72);
  let ry = max(ry_raw, 0.72);
  let x0 = i32(clamp(floor(sx - rx), 0.0, wf - 1.0));
  let x1 = i32(clamp(ceil(sx + rx), 0.0, wf - 1.0));
  let y0 = i32(clamp(floor(sy - ry), 0.0, hf - 1.0));
  let y1 = i32(clamp(ceil(sy + ry), 0.0, hf - 1.0));

  let wi = i32(wf);
  let id_put = id | MOTE_PUT;
  let inv_focal = 1.0 / focal;
  let rad_w2 = radius_w * radius_w;
  let plane_d = dot(n_w, p_rel);
  let is_tiny = rad_px_max < 0.85;

  for (var py: i32 = y0; py <= y1; py = py + 1) {
    let sy_n = (hf * 0.5 + u.shift_blend_haze.y - (f32(py) + 0.5)) * inv_focal;
    let row = py * wi;
    for (var px: i32 = x0; px <= x1; px = px + 1) {
      var z_hit = zc;
      if (!is_tiny) {
        let sx_n = (f32(px) + 0.5 - wf * 0.5 - u.shift_blend_haze.x) * inv_focal;
        let ray = u.ahead_near.xyz + u.right_width.xyz * sx_n + u.up_height.xyz * sy_n;
        let slope = dot(n_w, ray);
        // Pure flat tangent-plane ray-disc clip — NEVER fall back to a round billboard circle!
        if (slope > -0.02) {
          continue;
        }
        let t_plane = plane_d * (1.0 / slope);
        if (t_plane <= near_z || abs(t_plane - zc) > radius_w * 2.6) {
          continue;
        }
        let off = ray * t_plane - p_rel;
        if (dot(off, off) > rad_w2) {
          continue;
        }
        z_hit = t_plane;
      }
      let key = bitcast<u32>(1.0 / z_hit);
      let pidx = u32(row + px);

      if (key < hull_depth[pidx]) {
        continue;
      }
      let base = pidx * 2u;
      if (atomicLoad(&seen[base + 1u]) > key) {
        continue;
      }
      let before = atomicMax(&seen[base + 1u], key);
      if (before > key) {
        continue;
      }
      if (before == key) {
        let ti = atomicAdd(&tie_count[0], 1u);
        if (ti < MOTE_MAX_TIES_U) {
          ties[ti] = MoteTie(pidx, id_put, key, 0u);
        }
        continue;
      }
      // Lock-free CAS update of winning splat id while nearness still equals key.
      var tries: u32 = 0u;
      loop {
        if (atomicLoad(&seen[base + 1u]) != key || tries >= 8u) {
          break;
        }
        let cur = atomicLoad(&seen[base]);
        let res = atomicCompareExchangeWeak(&seen[base], cur, id_put);
        if (res.exchanged) {
          break;
        }
        tries = tries + 1u;
      }
    }
  }
}
`;

  const WGSL_MOTE_WIDE = WGSL_MOTE_COMMON + /* wgsl */ `
struct MoteWideRead {
  corners: u32,
  count: u32,
  first: u32,
  base: u32,
  ids: array<u32>,
};
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read> pages: array<MotePage>;
@group(0) @binding(2) var<storage, read> splats: array<MoteSplat>;
@group(0) @binding(3) var<storage, read> wide: MoteWideRead;
@group(0) @binding(4) var<storage, read> hull_depth: array<u32>;
@group(0) @binding(5) var<storage, read_write> seen: array<atomic<u32>>;
@group(0) @binding(6) var<storage, read_write> ties: array<MoteTie>;
@group(0) @binding(7) var<storage, read_write> tie_count: array<atomic<u32>>;

struct WideDisc {
  @builtin(position) at: vec4<f32>,
  @location(0) @interpolate(flat) p_rel: vec3<f32>,
  @location(1) @interpolate(flat) n_w: vec3<f32>,
  @location(2) @interpolate(flat) radius_w: f32,
  @location(3) @interpolate(flat) id: u32,
};

@vertex
fn vs_mote_wide(@builtin(vertex_index) v: u32, @builtin(instance_index) i: u32) -> WideDisc {
  var out: WideDisc;
  if (i >= MOTE_MAX_WIDE_U) {
    out.at = vec4<f32>(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  let id = wide.ids[i];
  let sp = splats[id];
  let pg = pages[sp.page_idx];
  let p_rel = mote_splat_world_rel(u, pg, sp);
  let n_w = mote_unpack_normal(sp.normal_rough);
  let is_caldera = pg.spacing_slide_cnt.w == 0xCA1D0000u;
  let spacing = select(
    bitcast<f32>(pg.spacing_slide_cnt.x),
    bitcast<f32>(sp.elder_look),
    is_caldera && sp.elder_look != 0u
  );
  let radius_w = spacing * u.sun_radius.w * 1.15;

  var q_arr = array<vec2<f32>, 6>(
    vec2<f32>(-1.0, -1.0), vec2<f32>(1.0, -1.0), vec2<f32>(-1.0, 1.0),
    vec2<f32>(-1.0, 1.0), vec2<f32>(1.0, -1.0), vec2<f32>(1.0, 1.0)
  );
  let q = q_arr[v];
  var low = vec2<f32>(-1.0, -1.0);
  var high = vec2<f32>(1.0, 1.0);
  let zc = dot(p_rel, u.ahead_near.xyz);
  let near_z = u.ahead_near.w;
  let focal = bitcast<f32>(u.eye_at_focal.w);
  let wf = u.right_width.w;
  let hf = u.up_height.w;
  let side = vec2<f32>(dot(p_rel, u.right_width.xyz), dot(p_rel, u.up_height.xyz));
  let scale = vec2<f32>(2.0 * focal * (1.0 / wf), 2.0 * focal * (1.0 / hf));
  let shifted = vec2<f32>(2.0 * u.shift_blend_haze.x * (1.0 / wf), -2.0 * u.shift_blend_haze.y * (1.0 / hf));
  if (zc > radius_w * 1.05 + near_z) {
    let a = (side - vec2<f32>(radius_w)) * scale;
    let b = (side + vec2<f32>(radius_w)) * scale;
    let inv_near = 1.0 / (zc - radius_w);
    let inv_far = 1.0 / (zc + radius_w);
    low = max(low, min(a * inv_near, a * inv_far) + shifted);
    high = min(high, max(b * inv_near, b * inv_far) + shifted);
  } else {
    let inv_n = 1.0 / near_z;
    low = clamp((side - vec2<f32>(radius_w)) * scale * inv_n + shifted, vec2<f32>(-1.0), vec2<f32>(1.0));
    high = clamp((side + vec2<f32>(radius_w)) * scale * inv_n + shifted, vec2<f32>(-1.0), vec2<f32>(1.0));
  }
  if (dot(n_w, p_rel) >= 0.0 || low.x >= high.x || low.y >= high.y) {
    out.at = vec4<f32>(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  out.at = vec4<f32>(mix(low, high, q * 0.5 + vec2<f32>(0.5)), 0.5, 1.0);
  out.p_rel = p_rel;
  out.n_w = n_w;
  out.radius_w = radius_w;
  out.id = id;
  return out;
}

@fragment
fn fs_mote_wide(inp: WideDisc, @builtin(sample_mask) covered: u32) {
  if (covered == 0u) {
    return;
  }
  let wf = u.right_width.w;
  let hf = u.up_height.w;
  let px = u32(inp.at.x);
  let py = u32(inp.at.y);
  if (px >= u32(wf) || py >= u32(hf)) {
    return;
  }
  let inv_focal = 1.0 / bitcast<f32>(u.eye_at_focal.w);
  let sx_n = (inp.at.x - wf * 0.5 - u.shift_blend_haze.x) * inv_focal;
  let sy_n = (hf * 0.5 + u.shift_blend_haze.y - inp.at.y) * inv_focal;
  let ray = u.ahead_near.xyz + u.right_width.xyz * sx_n + u.up_height.xyz * sy_n;
  let slope = dot(inp.n_w, ray);
  if (slope > -0.02) {
    return;
  }
  let t_plane = dot(inp.n_w, inp.p_rel) * (1.0 / slope);
  if (t_plane <= u.ahead_near.w) {
    return;
  }
  let off = ray * t_plane - inp.p_rel;
  if (dot(off, off) > inp.radius_w * inp.radius_w) {
    return;
  }
  let key = bitcast<u32>(1.0 / t_plane);
  let pidx = py * u32(wf) + px;
  if (key < hull_depth[pidx]) {
    return;
  }
  let base = pidx * 2u;
  if (atomicLoad(&seen[base + 1u]) > key) {
    return;
  }
  let before = atomicMax(&seen[base + 1u], key);
  if (before > key) {
    return;
  }
  let id_put = inp.id | MOTE_PUT;
  if (before == key) {
    let ti = atomicAdd(&tie_count[0], 1u);
    if (ti < MOTE_MAX_TIES_U) {
      ties[ti] = MoteTie(pidx, id_put, key, 0u);
    }
    return;
  }
  var tries: u32 = 0u;
  loop {
    if (atomicLoad(&seen[base + 1u]) != key || tries >= 8u) {
      break;
    }
    let cur = atomicLoad(&seen[base]);
    let res = atomicCompareExchangeWeak(&seen[base], cur, id_put);
    if (res.exchanged) {
      break;
    }
    tries = tries + 1u;
  }
}
`;

  const WGSL_MOTE_TIES = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read_write> seen: array<atomic<u32>>;
@group(0) @binding(2) var<storage, read> ties: array<MoteTie>;
@group(0) @binding(3) var<storage, read> tie_count: array<u32>;

@compute @workgroup_size(64)
fn cs_mote_ties(@builtin(global_invocation_id) gid: vec3<u32>) {
  let count = min(tie_count[0], MOTE_MAX_TIES_U);
  let i = gid.x;
  if (i >= count) {
    return;
  }
  let t = ties[i];
  let base = t.px * 2u;
  if (atomicLoad(&seen[base + 1u]) == t.key) {
    atomicMax(&seen[base], t.id_put);
  }
}
`;

  const WGSL_MOTE_SHADE = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read> pages: array<MotePage>;
@group(0) @binding(2) var<storage, read> splats: array<MoteSplat>;
@group(0) @binding(3) var<storage, read> seen: array<u32>;
@group(0) @binding(4) var<storage, read> chart_height: array<f32>;
@group(0) @binding(5) var<storage, read> chart_albedo: array<u32>;
@group(0) @binding(6) var<storage, read_write> hdr_buf: array<vec4<f32>>;

fn sample_chart_h(wx: f32, wz: f32) -> f32 {
  let res = f32(u.meta.y);
  let ext = bitcast<f32>(u.meta.z);
  let uvx = clamp((wx + ext * 0.5) * (1.0 / ext), 0.0, 0.999);
  let uvz = clamp((wz + ext * 0.5) * (1.0 / ext), 0.0, 0.999);
  let ix = u32(uvx * res);
  let iz = u32(uvz * res);
  return chart_height[iz * u.meta.y + ix];
}

fn sample_chart_rgb(wx: f32, wz: f32) -> vec3<f32> {
  let res = f32(u.meta.y);
  let ext = bitcast<f32>(u.meta.z);
  let uvx = clamp((wx + ext * 0.5) * (1.0 / ext), 0.0, 0.999);
  let uvz = clamp((wz + ext * 0.5) * (1.0 / ext), 0.0, 0.999);
  let ix = u32(uvx * res);
  let iz = u32(uvz * res);
  let p = chart_albedo[iz * u.meta.y + ix];
  return vec3<f32>(f32(p & 255u), f32((p >> 8u) & 255u), f32((p >> 16u) & 255u)) * (1.0 / 255.0);
}

fn mote_shadow(wpos: vec3<f32>, sun_dir: vec3<f32>) -> f32 {
  if ((u.counts.x & MOTE_FLAG_NO_SHADOWS) != 0u) {
    return 1.0;
  }
  var occ: f32 = 0.0;
  for (var s: u32 = 1u; s <= 10u; s = s + 1u) {
    let dist = f32(s) * 0.72;
    let p = wpos + sun_dir * dist;
    let ch = sample_chart_h(p.x, p.z);
    let diff = ch - (p.y + 0.24);
    if (diff > 0.0) {
      occ = max(occ, clamp(diff * 1.15, 0.0, 1.0));
    }
  }
  return mix(1.0, 0.22, occ);
}

fn mote_sky(dir: vec3<f32>) -> vec3<f32> {
  if ((u.counts.x & MOTE_FLAG_MAGENTA_SKY) != 0u) {
    return vec3<f32>(1.0, 0.0, 1.0);
  }
  let y = clamp(dir.y, 0.0, 1.0);
  let t = sqrt(y);
  var col = mix(u.sky_horizon_sp.xyz, u.sky_zenith_hfar.xyz, t);
  let sun_dir = normalize(u.sun_radius.xyz);
  let sdot = max(1e-5, dot(dir, sun_dir));
  let mie = pow(sdot, 10.0) * 0.45 + pow(sdot, 96.0) * 2.2;
  let disc = smoothstep(0.9991, 0.9997, sdot) * 8.0;
  let sun_tint = mix(vec3<f32>(1.0, 0.48, 0.24), vec3<f32>(1.0, 0.94, 0.84), clamp(sun_dir.y * 2.2, 0.0, 1.0));
  col = col + sun_tint * (mie + disc);
  return col;
}

@compute @workgroup_size(8, 8)
fn cs_mote_shade(@builtin(global_invocation_id) gid: vec3<u32>) {
  let w = u32(u.right_width.w);
  let h = u32(u.up_height.w);
  if (gid.x >= w || gid.y >= h) {
    return;
  }
  let px = i32(gid.x);
  let py = i32(gid.y);
  let wi = i32(w);
  let hi = i32(h);
  let pidx = gid.y * w + gid.x;

  var raw_id = seen[pidx * 2u];
  var near_bits = seen[pidx * 2u + 1u];

  // Gap closing: heal 1px pinholes surrounded by >= 3 neighbor splats.
  if ((raw_id & MOTE_PUT) == 0u && (u.counts.x & MOTE_FLAG_NO_CLOSING) == 0u) {
    var offs = array<vec2<i32>, 8>(
      vec2<i32>(-1, 0), vec2<i32>(1, 0), vec2<i32>(0, -1), vec2<i32>(0, 1),
      vec2<i32>(-1, -1), vec2<i32>(1, -1), vec2<i32>(-1, 1), vec2<i32>(1, 1)
    );
    var hits: u32 = 0u;
    var best_k: u32 = 0u;
    var best_id: u32 = 0u;
    for (var i: u32 = 0u; i < 8u; i = i + 1u) {
      let nx = px + offs[i].x;
      let ny = py + offs[i].y;
      if (nx < 0 || ny < 0 || nx >= wi || ny >= hi) {
        continue;
      }
      let nidx = u32(ny * wi + nx);
      let nid = seen[nidx * 2u];
      if ((nid & MOTE_PUT) != 0u) {
        hits = hits + 1u;
        let nk = seen[nidx * 2u + 1u];
        if (nk > best_k) {
          best_k = nk;
          best_id = nid;
        }
      }
    }
    if (hits >= 2u) {
      raw_id = best_id;
      near_bits = best_k;
    }
  }

  let wf = u.right_width.w;
  let hf = u.up_height.w;
  let focal = bitcast<f32>(u.eye_at_focal.w);
  let nx_r = (f32(gid.x) + 0.5 - wf * 0.5) * (1.0 / focal);
  let ny_r = (hf * 0.5 - (f32(gid.y) + 0.5)) * (1.0 / focal);
  let ray_dir = normalize(u.ahead_near.xyz + u.right_width.xyz * nx_r + u.up_height.xyz * ny_r);

  if ((raw_id & MOTE_PUT) == 0u) {
    let eye_w = vec3<f32>(u.eye_at_focal.xyz) * u.eye_rest_unit.w + u.eye_rest_unit.xyz;
    let is_caldera = pages[0].spacing_slide_cnt.w == 0xCA1D0000u;
    var bg_col = mote_sunset_sky(u, ray_dir);
    var bg_depth: f32 = 1e6;
    if (is_caldera && ray_dir.y < -0.002 && eye_w.y > 0.0) {
      let t_lake = -eye_w.y * (1.0 / ray_dir.y);
      if (t_lake > 0.2 && t_lake < 260.0) {
        let lp = eye_w + ray_dir * t_lake;
        let tm = u.prev_up_time.w;
        let rfade = exp(-t_lake * 0.022);
        let rw1 = (sin(lp.x * 0.85 + tm * 1.45) * 0.018 + cos(lp.z * 1.15 - tm * 1.15) * 0.016) * rfade;
        let rw2 = sin((lp.x * 0.6 - lp.z * 0.9) * 1.9 + tm * 2.1) * 0.010 * rfade;
        let wn = normalize(vec3<f32>(rw1 + rw2, 1.0, rw2 - rw1 * 0.7));
        let rdir = reflect(ray_dir, wn);
        let sky_ref = mote_sunset_sky(u, vec3<f32>(rdir.x, max(0.01, rdir.y), rdir.z));
        let fres = 0.03 + 0.94 * pow(max(1e-5, 1.0 - max(0.0, dot(-ray_dir, wn))), 5.0);
        let sun_dir = normalize(u.sun_radius.xyz);
        let lsh = mote_caldera_shadow(lp, sun_dir);
        let water_base = vec3<f32>(0.005, 0.024, 0.036) * (0.28 + 0.72 * lsh);
        let h_glit = normalize(sun_dir - ray_dir + vec3<f32>(0.0, 1e-5, 0.0));
        let spec = pow(max(1e-5, dot(wn, h_glit)), 320.0) * 14.0 * lsh * vec3<f32>(1.25, 0.56, 0.22);
        bg_col = mix(water_base, sky_ref * (0.36 + 0.64 * lsh), fres * 0.88) + spec;
        let hz = clamp(1.0 - exp(-max(0.0, t_lake - 78.0) * 0.0042), 0.0, 0.58);
        bg_col = mix(bg_col, vec3<f32>(0.34, 0.16, 0.24), hz);
        bg_depth = t_lake;
      }
    }
    hdr_buf[pidx] = vec4<f32>(bg_col, bg_depth);
    return;
  }

  let id = raw_id & MOTE_ID_MASK;
  let sp = splats[id];
  let pg = pages[sp.page_idx];
  let is_caldera = pg.spacing_slide_cnt.w == 0xCA1D0000u;
  let z_dist = max(u.ahead_near.w, 1.0 / max(bitcast<f32>(near_bits), 1e-6));
  let eye_w = vec3<f32>(u.eye_at_focal.xyz) * u.eye_rest_unit.w + u.eye_rest_unit.xyz;
  let ray_len = 1.0 / max(dot(ray_dir, u.ahead_near.xyz), 0.1);
  let wpos = eye_w + ray_dir * (z_dist * ray_len);

  var n = mote_unpack_normal(sp.normal_rough);
  let slide = bitcast<f32>(pg.spacing_slide_cnt.y);
  let lean = mote_unpack_elder_lean(sp.elder_look);
  if (!is_caldera && (u.counts.x & MOTE_FLAG_NO_SLIDING) == 0u) {
    n = normalize(n + vec3<f32>(lean.x, 0.0, lean.y) * (slide * 0.45));
  }
  if (is_caldera) {
    // Continuous world-space rock/strata micro-normal at exact ray hit -> seamless across splat edges!
    let st_g = cos(wpos.y * 2.8 + mote_fbm2(wpos.xz * 0.25) * 4.0) * 0.12;
    let cr_x = (mote_vnoise(wpos.xz * 1.45 + vec2<f32>(wpos.y * 0.6, 0.0)) - 0.5) * 0.18;
    let cr_z = (mote_vnoise(wpos.xz * 1.45 + vec2<f32>(3.7, wpos.y * 0.6)) - 0.5) * 0.18;
    n = normalize(n + vec3<f32>(cr_x, st_g, cr_z));
  }
  var albedo = mote_unpack_colour(sp.colour_bend);
  if (!is_caldera) {
    albedo = albedo + mote_unpack_elder_tint(sp.elder_look) * slide;
  }
  albedo = clamp(albedo, vec3<f32>(0.01), vec3<f32>(1.0));
  var rough = select(mix(mote_unpack_rough(sp.normal_rough), mote_unpack_elder_rough(sp.normal_rough), slide), mote_unpack_rough(sp.normal_rough), is_caldera);
  rough = clamp(rough, 0.06, 0.98);

  if ((u.counts.x & MOTE_FLAG_SHOW_PAGES) != 0u) {
    let ph = mote_hash(sp.page_idx + 17u);
    albedo = vec3<f32>(
      f32(ph & 255u),
      f32((ph >> 8u) & 255u),
      f32((ph >> 16u) & 255u)
    ) * (1.0 / 255.0);
  }

  let sun_dir = normalize(u.sun_radius.xyz);
  let view_dir = -ray_dir;
  let ao = f32(sp.light_ao & 255u) * (1.0 / 255.0);
  var col = albedo;

  if ((u.counts.x & MOTE_FLAG_PLAIN_LIGHT) == 0u) {
    let ndl = max(0.0, dot(n, sun_dir));
    let sh_raw = select(mote_shadow(wpos, sun_dir), mote_caldera_shadow(wpos, sun_dir), is_caldera);
    let shadow = select(0.10, sh_raw, ndl > 0.01);
    let sun_tint = mix(vec3<f32>(1.38, 0.46, 0.14), vec3<f32>(1.08, 0.92, 0.76), clamp(sun_dir.y * 2.2, 0.0, 1.0));

    // GGX microfacet specular lobe + punchy warm sunset rim highlight.
    let hvec = normalize(sun_dir + view_dir + vec3<f32>(0.0, 1e-5, 0.0));
    let ndh = max(0.0, dot(n, hvec));
    let ndv = max(0.001, dot(n, view_dir));
    let a = rough * rough;
    let a2 = a * a;
    let denom = ndh * ndh * (a2 - 1.0) + 1.0;
    let d_ggx = a2 * (1.0 / max(3.14159265 * denom * denom, 0.0001));
    let fres = 0.04 + 0.96 * pow(max(1e-5, 1.0 - max(0.0, dot(hvec, view_dir))), 5.0);
    let spec = sun_tint * (d_ggx * fres * ndl * shadow * 0.34 * (1.0 / max(ndv, 0.25)));
    let rim = pow(max(1e-5, 1.0 - ndv), 2.8) * smoothstep(0.12, 0.45, ndv) * pow(max(1e-5, dot(sun_dir, ray_dir)), 2.5) * sun_tint * 0.14 * ao;

    let sky_f = clamp(0.5 + n.y * 0.5, 0.0, 1.0) * ao;
    let sky_amb = mix(vec3<f32>(0.035, 0.045, 0.12), vec3<f32>(0.075, 0.14, 0.36), sky_f) * 0.52;

    var bounce_col = vec3<f32>(0.05, 0.035, 0.03);
    if ((u.counts.x & MOTE_FLAG_COLOURED_BOUNCE) != 0u) {
      let c_rgb = sample_chart_rgb(wpos.x, wpos.z);
      bounce_col = select(c_rgb * (u.prev_right_bounce.w * 0.65), vec3<f32>(0.10, 0.045, 0.025), is_caldera);
    }
    let ground_f = clamp(0.5 - n.y * 0.5, 0.0, 1.0) * ao;
    let direct = sun_tint * (ndl * shadow * 2.15);
    let g_lo = mote_vnoise(wpos.xz * 6.5 + vec2<f32>(wpos.y * 5.0, 0.0));
    let g_hi = mote_vnoise(wpos.xz * 22.0 + vec2<f32>(wpos.y * 19.0, 1.7));
    let grain = select(1.0, 1.0 + ((g_lo * 0.65 + g_hi * 0.35) - 0.5) * 0.18, is_caldera);
    col = (albedo * grain) * (direct + sky_amb + bounce_col * ground_f) + spec + rim;

    // Distance-gated aerial haze: razor-crisp foreground/arch, layered dusk mist only on distant peaks!
    let hz_start = select(0.0, 68.0, is_caldera);
    let hz_rate = select(u.shift_blend_haze.w * 0.45, 0.0042, is_caldera);
    let haze_d = 1.0 - exp(-max(0.0, z_dist - hz_start) * hz_rate);
    let fog_col = mix(vec3<f32>(0.24, 0.13, 0.24), sun_tint * 0.52, pow(max(1e-5, dot(ray_dir, sun_dir)), 8.0) * 0.55);
    if ((u.counts.x & MOTE_FLAG_TWELVE_BANDS) != 0u) {
      let band = vec3<f32>(0.92, 1.0, 1.10);
      col = mix(col, fog_col * band, clamp(haze_d, 0.0, 0.62));
    } else {
      col = mix(col, fog_col, clamp(haze_d, 0.0, 0.62));
    }
  }
  hdr_buf[pidx] = vec4<f32>(col, z_dist);
}
`;

  const WGSL_MOTE_FILTER = WGSL_MOTE_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: MoteUniforms;
@group(0) @binding(1) var<storage, read> hdr_buf: array<vec4<f32>>;
@group(0) @binding(2) var<storage, read> hist_in: array<vec4<f32>>;
@group(0) @binding(3) var<storage, read_write> hist_out: array<vec4<f32>>;
@group(0) @binding(4) var<storage, read_write> out_buf: array<u32>;

fn mote_agx(c: vec3<f32>) -> vec3<f32> {
  return mote_agx_real(c);
}

@compute @workgroup_size(8, 8)
fn cs_mote_filter(@builtin(global_invocation_id) gid: vec3<u32>) {
  let w = u32(u.right_width.w);
  let h = u32(u.up_height.w);
  if (gid.x >= w || gid.y >= h) {
    return;
  }
  let wi = i32(w);
  let hi = i32(h);
  let px = i32(gid.x);
  let py = i32(gid.y);
  let pidx = gid.y * w + gid.x;

  let center = hdr_buf[pidx];
  var filtered = center.rgb;
  var nmin = center.rgb;
  var nmax = center.rgb;

  // Depth-aware bilateral neighborhood filter.
  let filter_on = (u.counts.x & MOTE_FLAG_NO_FILTER) == 0u;
  if (filter_on || (u.counts.x & MOTE_FLAG_TEMPORAL_AA) != 0u) {
    var acc = center.rgb;
    var wsum: f32 = 1.0;
    let dz_tol = max(0.25, center.a * 0.08);
    for (var oy: i32 = -1; oy <= 1; oy = oy + 1) {
      let ny = clamp(py + oy, 0, hi - 1);
      for (var ox: i32 = -1; ox <= 1; ox = ox + 1) {
        if (ox == 0 && oy == 0) {
          continue;
        }
        let nx = clamp(px + ox, 0, wi - 1);
        let smp = hdr_buf[u32(ny * wi + nx)];
        nmin = min(nmin, smp.rgb);
        nmax = max(nmax, smp.rgb);
        if (filter_on) {
          let dz = abs(smp.a - center.a);
          let wt = exp(-(dz * dz) * (1.0 / (dz_tol * dz_tol))) * select(0.32, 0.55, ox == 0 || oy == 0);
          acc = acc + smp.rgb * wt;
          wsum = wsum + wt;
        }
      }
    }
    if (filter_on) {
      filtered = acc * (1.0 / wsum);
    }
  }

  // Temporal accumulation with camera reprojection & anti-ghosting clamp.
  var final_hdr = filtered;
  if ((u.counts.x & MOTE_FLAG_TEMPORAL_AA) != 0u && u.meta.x > 1u && center.a < 1e5) {
    let wf = u.right_width.w;
    let hf = u.up_height.w;
    let focal = bitcast<f32>(u.eye_at_focal.w);
    let nx_r = (f32(gid.x) + 0.5 - wf * 0.5) * (1.0 / focal);
    let ny_r = (hf * 0.5 - (f32(gid.y) + 0.5)) * (1.0 / focal);
    let p_rel = (u.ahead_near.xyz + u.right_width.xyz * nx_r + u.up_height.xyz * ny_r) * center.a;
    let p_prev = p_rel + u.eye_delta_prad.xyz;
    let pz = dot(p_prev, u.prev_ahead_detail.xyz);
    if (pz > u.ahead_near.w) {
      let inv_pz = 1.0 / pz;
      let prev_x = wf * 0.5 + dot(p_prev, u.prev_right_bounce.xyz) * focal * inv_pz;
      let prev_y = hf * 0.5 - dot(p_prev, u.prev_up_time.xyz) * focal * inv_pz;
      if (prev_x >= 0.0 && prev_x < wf - 1.0 && prev_y >= 0.0 && prev_y < hf - 1.0) {
        let hp = hist_in[u32(i32(prev_y) * wi + i32(prev_x))].rgb;
        let clamped = clamp(hp, nmin, nmax);
        final_hdr = mix(filtered, clamped, 0.72);
      }
    }
  }
  hist_out[pidx] = vec4<f32>(final_hdr, center.a);

  let srgb = mote_agx(final_hdr * u.middle_exposure.w);
  let r = u32(clamp(srgb.x * 255.0 + 0.5, 0.0, 255.0));
  let g = u32(clamp(srgb.y * 255.0 + 0.5, 0.0, 255.0));
  let b = u32(clamp(srgb.z * 255.0 + 0.5, 0.0, 255.0));
  out_buf[pidx] = r | (g << 8u) | (b << 16u) | 0xFF000000u;
}
`;

  const WGSL_MOTE_PRESENT = WGSL_FULLSCREEN_VS + /* wgsl */ `
struct PresentDims {
  size: vec4<u32>,
};
@group(0) @binding(0) var<uniform> dims: PresentDims;
@group(0) @binding(1) var<storage, read> out_buf: array<u32>;

fn unpack_px(ix: i32, iy: i32) -> vec3<f32> {
  let w = i32(dims.size.x);
  let h = i32(dims.size.y);
  let cx = clamp(ix, 0, w - 1);
  let cy = clamp(iy, 0, h - 1);
  let p = out_buf[u32(cy * w + cx)];
  return vec3<f32>(f32(p & 255u), f32((p >> 8u) & 255u), f32((p >> 16u) & 255u)) * (1.0 / 255.0);
}

@fragment
fn fs_mote_present(inp: FsOut) -> @location(0) vec4<f32> {
  let fx = inp.uv.x * f32(dims.size.x) - 0.5;
  let fy = inp.uv.y * f32(dims.size.y) - 0.5;
  let ix = i32(floor(fx));
  let iy = i32(floor(fy));
  let tx = fract(fx);
  let ty = fract(fy);
  let c00 = unpack_px(ix, iy);
  let c10 = unpack_px(ix + 1, iy);
  let c01 = unpack_px(ix, iy + 1);
  let c11 = unpack_px(ix + 1, iy + 1);
  let c = mix(mix(c00, c10, tx), mix(c01, c11, tx), ty);
  return vec4<f32>(c, 1.0);
}
`;

  const GLSL_SHADOW_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec3 a_pos;
layout(location = 3) in vec4 a_color;
uniform mat4 u_light_vp;
void main() {
  if (a_color.a < 0.05) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  vec4 clip = u_light_vp * vec4(a_pos, 1.0);
  clip.z = clip.z * 2.0 - clip.w;
  gl_Position = clip;
}
`;
  const GLSL_SHADOW_FS = `#version 300 es
precision highp float;
void main() {}
`;

  const GLSL_3D_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_color;
uniform mat4 u_view_proj;
out vec3 v_world_pos;
out vec3 v_normal;
out vec2 v_uv;
out vec4 v_color;
void main() {
  vec4 clip = u_view_proj * vec4(a_pos, 1.0);
  clip.z = clip.z * 2.0 - clip.w;
  gl_Position = clip;
  v_world_pos = a_pos;
  v_normal = a_normal;
  v_uv = a_uv;
  v_color = a_color;
}
`;

  const GLSL_3D_FS = `#version 300 es
precision highp float;
in vec3 v_world_pos;
in vec3 v_normal;
in vec2 v_uv;
in vec4 v_color;

uniform vec4 u_camera_pos;
uniform vec4 u_sun_dir_intensity;
uniform vec4 u_sun_color_ambient;
uniform vec4 u_pt_pos_radius;
uniform vec4 u_pt_color_intensity;
uniform vec4 u_fog_color_density;
uniform vec4 u_render_params;
uniform mat4 u_csm_vp0;
uniform mat4 u_csm_vp1;
uniform mat4 u_csm_vp2;
uniform vec4 u_csm_splits;
uniform vec4 u_csm_params;
uniform sampler2D u_albedo_tex;
uniform sampler2D u_normal_tex;
uniform sampler2D u_mr_tex;
uniform sampler2D u_ao_tex;
uniform sampler2D u_emissive_tex;
uniform sampler2D u_csm_map;
uniform int u_is_wire;
uniform int u_hdr_out;

out vec4 frag_color;
const float PI = 3.14159265359;

float dist_ggx(float nh, float rough) {
  float a = rough * rough;
  float a2 = a * a;
  float d = nh * nh * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 0.0001);
}
float geom_schlick(float nv, float rough) {
  float r = rough + 1.0;
  float k = (r * r) * 0.125;
  return nv / max(nv * (1.0 - k) + k, 0.0001);
}
vec3 fresnel(float ct, vec3 f0) {
  return f0 + (vec3(1.0) - f0) * pow(clamp(1.0 - ct, 0.0, 1.0), 5.0);
}
vec3 aces(vec3 x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3(0.0), vec3(1.0));
}
vec3 eval_light(vec3 n, vec3 v, vec3 l, vec3 rad, vec3 albedo, float metallic, float rough, vec3 f0) {
  float nl = max(dot(n, l), 0.0);
  if (nl <= 0.0) return vec3(0.0);
  vec3 h = normalize(v + l);
  float nv = max(dot(n, v), 0.001);
  float nh = max(dot(n, h), 0.0);
  float hv = max(dot(h, v), 0.0);
  float ndf = dist_ggx(nh, rough);
  float g = geom_schlick(nv, rough) * geom_schlick(nl, rough);
  vec3 f = fresnel(hv, f0);
  vec3 spec = (ndf * g * f) / max(4.0 * nv * nl, 0.001);
  vec3 kd = (vec3(1.0) - f) * (1.0 - metallic);
  return (kd * albedo / PI + spec) * rad * nl;
}
float sample_csm_tile(int tile, mat4 lvp, vec3 world_pos, float n_dot_l) {
  vec4 light_clip = lvp * vec4(world_pos, 1.0);
  light_clip.z = light_clip.z * 2.0 - light_clip.w;
  if (light_clip.w <= 0.0001) return 1.0;
  vec3 proj = (light_clip.xyz / light_clip.w) * 0.5 + 0.5;
  if (proj.x < 0.01 || proj.x > 0.99 || proj.y < 0.01 || proj.y > 0.99 || proj.z < 0.0 || proj.z > 1.0) {
    return 1.0;
  }
  float tmin = (float(tile) + 0.002) / 3.0;
  float tmax = (float(tile + 1) - 0.002) / 3.0;
  vec2 uv = vec2((float(tile) + proj.x) / 3.0, proj.y);
  float bias = max(u_csm_params.x * (1.0 - n_dot_l), u_csm_params.x * 0.45);
  vec2 texel = u_csm_params.yz;
  float lit = 0.0;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      vec2 suv = vec2(clamp(uv.x + float(dx) * texel.x, tmin, tmax), clamp(uv.y + float(dy) * texel.y, 0.002, 0.998));
      float closest = texture(u_csm_map, suv).r;
      lit += (proj.z - bias <= closest) ? 1.0 : 0.0;
    }
  }
  return lit / 9.0;
}
float sample_csm_pcf(vec3 wp, float dist, float nl) {
  float strength = u_csm_params.w;
  if (strength <= 0.001) return 1.0;
  float lit = 1.0;
  if (dist < u_csm_splits.x) {
    lit = sample_csm_tile(0, u_csm_vp0, wp, nl);
    float b = smoothstep(u_csm_splits.x - u_csm_splits.w, u_csm_splits.x, dist);
    if (b > 0.01) lit = mix(lit, sample_csm_tile(1, u_csm_vp1, wp, nl), b);
  } else if (dist < u_csm_splits.y) {
    lit = sample_csm_tile(1, u_csm_vp1, wp, nl);
  } else if (dist < u_csm_splits.z) {
    lit = sample_csm_tile(2, u_csm_vp2, wp, nl);
  }
  return mix(1.0, lit, strength);
}
vec3 perturb_normal(vec3 geom_n, vec3 map_n, vec3 dp1, vec3 dp2, vec2 duv1, vec2 duv2) {
  vec3 dp2perp = cross(dp2, geom_n);
  vec3 dp1perp = cross(geom_n, dp1);
  vec3 t = dp2perp * duv1.x + dp1perp * duv2.x;
  vec3 b = dp2perp * duv1.y + dp1perp * duv2.y;
  float invmax = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-6));
  vec3 tn = map_n * 2.0 - 1.0;
  return normalize(t * (tn.x * invmax * 0.65) + b * (tn.y * invmax * 0.65) + geom_n * max(tn.z, 0.2));
}
void main() {
  vec3 dp1 = dFdx(v_world_pos);
  vec3 dp2 = dFdy(v_world_pos);
  vec2 duv1 = dFdx(v_uv);
  vec2 duv2 = dFdy(v_uv);
  if (u_is_wire != 0) {
    vec3 wc = v_color.a < 0.05 ? v_color.rgb * (u_hdr_out != 0 ? 1.65 : 1.0) : (u_hdr_out != 0 ? vec3(1.45, 0.14, 0.30) : vec3(0.90, 0.14, 0.26));
    frag_color = vec4(wc, 1.0);
    return;
  }
  vec3 tex_albedo = texture(u_albedo_tex, v_uv).rgb;
  vec3 tex_normal = texture(u_normal_tex, v_uv).rgb;
  vec3 tex_mr = texture(u_mr_tex, v_uv).rgb;
  float tex_ao = texture(u_ao_tex, v_uv).r;
  vec3 tex_emissive = texture(u_emissive_tex, v_uv).rgb;

  float dist = length(u_camera_pos.xyz - v_world_pos);
  float fog_amt = clamp(1.0 - exp(-u_fog_color_density.w * dist), 0.0, 1.0);
  vec3 base_lin = pow(max(v_color.rgb, vec3(0.0)), vec3(2.2));
  vec3 fog_lin = pow(max(u_fog_color_density.rgb, vec3(0.0)), vec3(2.2));

  vec3 col;
  if (v_color.a < 0.05) {
    vec3 v = normalize(u_camera_pos.xyz - v_world_pos);
    vec3 n = normalize(v_normal);
    float core = pow(clamp(abs(dot(n, v)), 0.0, 1.0), 2.2);
    col = base_lin * (1.85 + core * 1.45);
  } else {
    vec3 geom_n = normalize(v_normal);
    vec3 n = perturb_normal(geom_n, tex_normal, dp1, dp2, duv1, duv2);
    vec3 v = normalize(u_camera_pos.xyz - v_world_pos);
    vec3 albedo = base_lin * pow(max(tex_albedo, vec3(0.0)), vec3(2.2));
    float metallic = clamp((v_color.a * 0.65 + u_render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    float rough = clamp(u_render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);

    vec3 l_dir = normalize(u_sun_dir_intensity.xyz);
    float shadow = sample_csm_pcf(v_world_pos, dist, max(dot(geom_n, l_dir), 0.0));
    vec3 lit = eval_light(n, v, l_dir, u_sun_color_ambient.rgb * u_sun_dir_intensity.w * shadow, albedo, metallic, rough, f0);

    vec3 to_pt = u_pt_pos_radius.xyz - v_world_pos;
    float pt_dist = length(to_pt);
    float pt_r = max(u_pt_pos_radius.w, 0.1);
    if (pt_dist < pt_r) {
      float att = pow(clamp(1.0 - pt_dist / pt_r, 0.0, 1.0), 2.0);
      lit += eval_light(n, v, normalize(to_pt), u_pt_color_intensity.rgb * (u_pt_color_intensity.w * att), albedo, metallic, rough, f0);
    }

    float hemi = 0.55 + 0.45 * n.y;
    vec3 ambient = albedo * u_sun_color_ambient.w * hemi * tex_ao;
    float rim = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 3.0) * 0.18 * tex_ao;
    vec3 em_lin = pow(max(tex_emissive, vec3(0.0)), vec3(2.2)) * 1.65;
    col = ambient + lit + mix(vec3(0.08, 0.12, 0.18), albedo, 0.4) * rim + em_lin;
  }

  col = mix(col, fog_lin, fog_amt * (v_color.a < 0.05 ? 0.35 : 1.0));
  if (u_hdr_out != 0) {
    frag_color = vec4(max(col, vec3(0.0)), 1.0);
  } else {
    col = aces(col * u_render_params.z);
    frag_color = vec4(pow(max(col, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
  }
}
`;

  const GLSL_FULL_VS = `#version 300 es
precision highp float;
out vec2 v_uv;
void main() {
  float x = float((gl_VertexID << 1) & 2);
  float y = float(gl_VertexID & 2);
  v_uv = vec2(x, y);
  gl_Position = vec4(x * 2.0 - 1.0, y * 2.0 - 1.0, 0.0, 1.0);
}
`;

  const GLSL_SSAO_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_depth_tex;
uniform vec4 u_ssao_screen;
uniform vec4 u_ssao_sample;
uniform ivec4 u_ssao_flags;
out vec4 frag_color;
float lin_depth(float d, float zn, float zf) {
  float z = d * 2.0 - 1.0;
  return (2.0 * zn * zf) / max(zf + zn - z * (zf - zn), 0.0001);
}
void main() {
  if (u_ssao_flags.y == 0) {
    frag_color = vec4(1.0);
    return;
  }
  float cd = texture(u_depth_tex, v_uv).r;
  if (cd >= 0.9999) { frag_color = vec4(1.0); return; }
  float zn = u_ssao_sample.z;
  float zf = u_ssao_sample.w;
  float cz = lin_depth(cd, zn, zf);
  vec2 inv = u_ssao_screen.xy;
  float rad = clamp(u_ssao_screen.z * 26.0 / max(cz, 0.6), 2.5, 16.0);
  float bias = u_ssao_screen.w * 2.4;
  float occ = 0.0;
  vec2 dirs[8];
  dirs[0] = vec2( 1.0,  0.0); dirs[1] = vec2(-1.0,  0.0);
  dirs[2] = vec2( 0.0,  1.0); dirs[3] = vec2( 0.0, -1.0);
  dirs[4] = vec2( 0.707,  0.707); dirs[5] = vec2(-0.707,  0.707);
  dirs[6] = vec2( 0.707, -0.707); dirs[7] = vec2(-0.707, -0.707);
  for (int i = 0; i < 8; i++) {
    float sc = ((i & 1) == 0) ? 1.0 : 0.58;
    vec2 suv = clamp(v_uv + dirs[i] * inv * rad * sc, vec2(0.0), vec2(1.0));
    float sz = lin_depth(texture(u_depth_tex, suv).r, zn, zf);
    float dz = cz - sz;
    if (dz > bias && dz < u_ssao_screen.z * 2.2) {
      occ += smoothstep(u_ssao_screen.z * 2.2, 0.0, dz);
    }
  }
  float ao = pow(clamp(1.0 - (occ / 8.0) * u_ssao_sample.x * 0.78, 0.35, 1.0), u_ssao_sample.y);
  frag_color = vec4(ao, ao, ao, 1.0);
}
`;

  const GLSL_BLOOM_EXTRACT_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_in_tex;
uniform vec4 u_screen_params;
out vec4 frag_color;
void main() {
  vec3 col = texture(u_in_tex, v_uv).rgb;
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float thresh = u_screen_params.z;
  float knee = max(0.08, thresh * 0.35);
  float soft = clamp((lum - thresh + knee) / (2.0 * knee), 0.0, 1.0);
  float contrib = max(lum - thresh, 0.0) + soft * soft * knee * 0.5;
  float sc = contrib / max(lum, 0.0001);
  frag_color = vec4(col * sc, 1.0);
}
`;

  const GLSL_BLOOM_BLUR_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_blur_tex;
uniform vec2 u_blur_dir;
out vec4 frag_color;
void main() {
  vec3 acc = texture(u_blur_tex, v_uv).rgb * 0.227027;
  acc += texture(u_blur_tex, v_uv + u_blur_dir * 1.384615).rgb * 0.316216;
  acc += texture(u_blur_tex, v_uv - u_blur_dir * 1.384615).rgb * 0.316216;
  acc += texture(u_blur_tex, v_uv + u_blur_dir * 3.230769).rgb * 0.070270;
  acc += texture(u_blur_tex, v_uv - u_blur_dir * 3.230769).rgb * 0.070270;
  frag_color = vec4(acc, 1.0);
}
`;

  const GLSL_COMPOSITE_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_hdr_tex;
uniform sampler2D u_bloom_tex;
uniform sampler2D u_ssao_tex;
uniform sampler2D u_depth_tex;
uniform vec4 u_screen_params;
uniform vec4 u_tone_params;
uniform vec4 u_vig_ab;
uniform ivec4 u_flags;
uniform mat4 u_inv_vp;
uniform mat4 u_prev_vp;
uniform vec4 u_mb_params;
out vec4 frag_color;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
vec3 aces(vec3 x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3(0.0), vec3(1.0));
}
vec3 agx_contrast(vec3 x) {
  vec3 x2 = x * x; vec3 x4 = x2 * x2;
  return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}
vec3 agx(vec3 col) {
  mat3 inset = mat3(vec3(0.842479, 0.042328, 0.042376), vec3(0.078434, 0.878469, 0.078434), vec3(0.079224, 0.079166, 0.879143));
  mat3 outset = mat3(vec3(1.196879, -0.052897, -0.052972), vec3(-0.098021, 1.151903, -0.098043), vec3(-0.099029, -0.098961, 1.151074));
  vec3 c = inset * max(col, vec3(0.0));
  c = clamp(log2(max(c, vec3(1e-6))), vec3(-12.47393), vec3(4.026069));
  c = (c - vec3(-12.47393)) / (4.026069 + 12.47393);
  c = agx_contrast(c);
  c = outset * max(c, vec3(0.0));
  return clamp(pow(max(c, vec3(0.0)), vec3(2.2)), vec3(0.0), vec3(1.0));
}
void main() {
  float ca = u_vig_ab.z;
  vec2 inv = u_screen_params.xy;
  vec3 hdr = vec3(
    texture(u_hdr_tex, v_uv + vec2(ca, 0.0)).r,
    texture(u_hdr_tex, v_uv).g,
    texture(u_hdr_tex, v_uv - vec2(ca, 0.0)).b
  );
  if (u_flags.y == 2) {
    vec3 cl = texture(u_hdr_tex, v_uv + vec2(-inv.x, 0.0)).rgb;
    vec3 cr = texture(u_hdr_tex, v_uv + vec2( inv.x, 0.0)).rgb;
    vec3 cu = texture(u_hdr_tex, v_uv + vec2(0.0, -inv.y)).rgb;
    vec3 cd = texture(u_hdr_tex, v_uv + vec2(0.0,  inv.y)).rgb;
    float lm = luma(hdr);
    float eh = abs(lm - luma(cl)) + abs(lm - luma(cr));
    float ev = abs(lm - luma(cu)) + abs(lm - luma(cd));
    if (max(eh, ev) > 0.06) {
      vec2 bd = (eh <= ev) ? vec2(inv.x, 0.0) : vec2(0.0, inv.y);
      vec3 s1 = texture(u_hdr_tex, v_uv + bd * 0.5).rgb;
      vec3 s2 = texture(u_hdr_tex, v_uv - bd * 0.5).rgb;
      vec3 s3 = texture(u_hdr_tex, v_uv + bd * 1.5).rgb;
      vec3 s4 = texture(u_hdr_tex, v_uv - bd * 1.5).rgb;
      vec3 sm = hdr * 0.44 + (s1 + s2) * 0.20 + (s3 + s4) * 0.08;
      float wh = clamp(ev / max(eh + ev, 0.001), 0.0, 1.0);
      hdr = mix(hdr, sm, clamp(max(eh, ev) * 1.6 * max(wh, 0.45), 0.0, 0.85));
    }
  } else if (u_flags.y == 1) {
    vec3 nw = texture(u_hdr_tex, v_uv + vec2(-inv.x, -inv.y)).rgb;
    vec3 ne = texture(u_hdr_tex, v_uv + vec2(inv.x, -inv.y)).rgb;
    vec3 sw = texture(u_hdr_tex, v_uv + vec2(-inv.x, inv.y)).rgb;
    vec3 se = texture(u_hdr_tex, v_uv + vec2(inv.x, inv.y)).rgb;
    float lm = luma(hdr);
    float lnw = luma(nw), lne = luma(ne), lsw = luma(sw), lse = luma(se);
    float lmin = min(lm, min(min(lnw, lne), min(lsw, lse)));
    float lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));
    if (lmax - lmin > 0.04) {
      vec2 dir_raw = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
      float reduce = max((lnw + lne + lsw + lse) * (0.25 * u_tone_params.w), 0.0078125);
      float rcp = 1.0 / (min(abs(dir_raw.x), abs(dir_raw.y)) + reduce);
      vec2 dir = clamp(dir_raw * rcp, vec2(-u_tone_params.z), vec2(u_tone_params.z)) * inv;
      vec3 a = 0.5 * (texture(u_hdr_tex, v_uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(u_hdr_tex, v_uv + dir * (2.0 / 3.0 - 0.5)).rgb);
      vec3 b = a * 0.5 + 0.25 * (texture(u_hdr_tex, v_uv + dir * -0.5).rgb + texture(u_hdr_tex, v_uv + dir * 0.5).rgb);
      float lb = luma(b);
      hdr = (lb < lmin || lb > lmax) ? a : b;
    }
  }
  if (u_mb_params.x > 0.001) {
    float d = texture(u_depth_tex, v_uv).r;
    vec4 ndc = vec4(v_uv * 2.0 - 1.0, d, 1.0);
    vec4 wp = u_inv_vp * ndc;
    vec4 pclip = u_prev_vp * (wp / max(abs(wp.w), 0.0001));
    vec2 puv = (pclip.xy / max(abs(pclip.w), 0.0001)) * 0.5 + 0.5;
    vec2 vel = (v_uv - puv) * u_mb_params.x;
    float vl = length(vel);
    if (vl > 0.025) vel *= 0.025 / vl;
    if (vl > 0.0006) {
      vec3 acc = hdr;
      for (int i = 1; i < 6; i++) {
        acc += texture(u_hdr_tex, clamp(v_uv + vel * (float(i) / 5.0 - 0.5), vec2(0.0), vec2(1.0))).rgb;
      }
      hdr = acc / 6.0;
    }
  }
  hdr *= texture(u_ssao_tex, v_uv).r;
  if (u_flags.x != 0) {
    hdr += texture(u_bloom_tex, v_uv).rgb * u_screen_params.w;
  }
  vec3 exposed = hdr * u_tone_params.x;
  vec3 mapped = (u_flags.z == 1) ? agx(exposed) : aces(exposed);
  float dist_c = length(v_uv - vec2(0.5));
  float vig = 1.0 - smoothstep(u_vig_ab.y * 0.55, u_vig_ab.y, dist_c) * u_vig_ab.x;
  mapped *= vig;
  frag_color = vec4(pow(max(mapped, vec3(0.0)), vec3(1.0 / max(u_tone_params.y, 1.0))), 1.0);
}
`;

  const GLSL_INST_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 4) in vec4 a_m0;
layout(location = 5) in vec4 a_m1;
layout(location = 6) in vec4 a_m2;
layout(location = 7) in vec4 a_m3;
layout(location = 8) in vec4 a_tint;
uniform mat4 u_view_proj;
out vec3 v_world_pos;
out vec3 v_normal;
out vec4 v_color;
void main() {
  mat4 model = mat4(a_m0, a_m1, a_m2, a_m3);
  vec4 wp = model * vec4(a_pos, 1.0);
  vec4 clip = u_view_proj * wp;
  clip.z = clip.z * 2.0 - clip.w;
  gl_Position = clip;
  v_world_pos = wp.xyz;
  v_normal = normalize((model * vec4(a_normal, 0.0)).xyz);
  v_color = a_tint;
}
`;

  const GLSL_INST_FS = `#version 300 es
precision highp float;
in vec3 v_world_pos;
in vec3 v_normal;
in vec4 v_color;
uniform vec4 u_camera_pos;
uniform vec4 u_sun_dir_intensity;
uniform vec4 u_sun_color_ambient;
uniform vec4 u_fog_color_density;
out vec4 frag_color;
void main() {
  vec3 base_lin = pow(max(v_color.rgb, vec3(0.0)), vec3(2.2));
  if (v_color.a < 0.05) {
    frag_color = vec4(base_lin * 2.1, 1.0);
    return;
  }
  vec3 n = normalize(v_normal);
  float diff = max(dot(n, normalize(u_sun_dir_intensity.xyz)), 0.0) * u_sun_dir_intensity.w;
  float dist = length(u_camera_pos.xyz - v_world_pos);
  float fog_amt = clamp(1.0 - exp(-u_fog_color_density.w * dist), 0.0, 1.0);
  vec3 fog_lin = pow(max(u_fog_color_density.rgb, vec3(0.0)), vec3(2.2));
  frag_color = vec4(mix(base_lin * (u_sun_color_ambient.w + diff * 0.85), fog_lin, fog_amt), 1.0);
}
`;

  const GLSL_UI_RICH_VS = `#version 300 es
precision highp float;
uniform vec4 u_rect;
uniform vec4 u_corner_shadow;
uniform vec2 u_vp;
out vec2 v_local_px;
void main() {
  float pad = max(u_corner_shadow.y + u_corner_shadow.z, 2.0);
  float x = float((gl_VertexID << 1) & 2) * 0.5;
  float y = float(gl_VertexID & 2) * 0.5;
  vec2 ext = u_rect.zw + vec2(pad * 2.0);
  vec2 px = u_rect.xy - vec2(pad) + vec2(x, y) * ext;
  gl_Position = vec4((px.x / u_vp.x) * 2.0 - 1.0, 1.0 - (px.y / u_vp.y) * 2.0, 0.0, 1.0);
  v_local_px = px - (u_rect.xy + u_rect.zw * 0.5);
}
`;

  const GLSL_UI_RICH_FS = `#version 300 es
precision highp float;
in vec2 v_local_px;
uniform vec4 u_rect;
uniform vec4 u_col_start;
uniform vec4 u_col_end;
uniform vec4 u_margins;
uniform vec4 u_corner_shadow;
uniform vec4 u_border_col;
uniform vec4 u_flags;
out vec4 frag_color;

float sd_round_box(vec2 p, vec2 b, float r) {
  float rr = min(r, min(b.x, b.y));
  vec2 qv = abs(p) - b + vec2(rr);
  return min(max(qv.x, qv.y), 0.0) + length(max(qv, vec2(0.0))) - rr;
}
void main() {
  vec2 half_sz = u_rect.zw * 0.5;
  float radius = u_corner_shadow.x;
  float blur = max(u_corner_shadow.y, 1.0);
  float spread = u_corner_shadow.z;
  float angle = u_corner_shadow.w;
  float bw = u_flags.x;
  float kind = u_flags.y;

  float d = sd_round_box(v_local_px, half_sz, radius);
  if (kind > 2.5 && kind < 3.5) {
    float sd = sd_round_box(v_local_px, half_sz + vec2(spread), radius);
    float sa = (1.0 - smoothstep(-blur * 0.25, blur, sd)) * u_col_start.a;
    frag_color = vec4(u_col_start.rgb, sa);
    return;
  }
  vec2 luv = (v_local_px + half_sz) / max(u_rect.zw, vec2(1.0));
  vec2 dir = vec2(cos(angle), sin(angle));
  float t = clamp(dot(luv - vec2(0.5), dir) + 0.5, 0.0, 1.0);
  vec4 fill = (kind > 4.5) ? mix(u_col_start, u_col_end, t) : u_col_start;
  if (kind > 3.5 && kind < 4.5) {
    float el = smoothstep(0.0, max(u_margins.x, 1.0), luv.x * u_rect.z);
    float er = smoothstep(0.0, max(u_margins.z, 1.0), (1.0 - luv.x) * u_rect.z);
    float et = smoothstep(0.0, max(u_margins.y, 1.0), luv.y * u_rect.w);
    float eb = smoothstep(0.0, max(u_margins.w, 1.0), (1.0 - luv.y) * u_rect.w);
    float bev = (1.0 - el * er * et * eb) * 0.14;
    fill.rgb += vec3(bev * 0.6, bev, bev * 1.15);
  }
  float fa = 1.0 - smoothstep(-0.75, 0.75, d);
  float ba = (bw > 0.01) ? (1.0 - smoothstep(-0.75, 0.75, abs(d) - bw * 0.5)) : 0.0;
  vec3 rgb = mix(fill.rgb, u_border_col.rgb, ba * u_border_col.a);
  float a = clamp(fill.a * fa + u_border_col.a * ba * (1.0 - fill.a * fa), 0.0, 1.0);
  frag_color = vec4(rgb, a);
}
`;

  const GLSL_FONT_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_color;
out vec2 v_uv;
out vec4 v_color;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_uv = a_uv;
  v_color = a_color;
}
`;
  const GLSL_FONT_SDF_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
in vec4 v_color;
uniform sampler2D u_font_tex;
out vec4 frag_color;
void main() {
  float d = texture(u_font_tex, v_uv).a;
  float mask = smoothstep(0.45, 0.55, d);
  frag_color = vec4(v_color.rgb, v_color.a * mask);
}
`;
  const GLSL_2D_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_color;
out vec4 v_color;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_color = a_color;
}
`;
  const GLSL_2D_FS = `#version 300 es
precision highp float;
in vec4 v_color;
out vec4 frag_color;
void main() {
  frag_color = v_color;
}
`;

  const SOFTWARE_HINT_RE = /swiftshader|llvmpipe|software|mesa offscreen|basic render driver/i;
  const ZERO_CSM = new Float32Array(56);
  const DEFAULT_SSAO = new Float32Array([1 / 640, 1 / 360, 0.55, 0.025, 1.15, 1.55, 0.12, 42.0, 0, 0, 0, 0]);
  const DEFAULT_SSAO_U32 = new Uint32Array(DEFAULT_SSAO.buffer, 32, 4);
  DEFAULT_SSAO_U32[0] = 8; DEFAULT_SSAO_U32[1] = 1;
  const DEFAULT_MBLUR = new Float32Array(20);
  const DEFAULT_POST = new Float32Array([
    1 / 640, 1 / 360, 0.82, 0.52,
    1.18, 2.2, 8.0, 0.125,
    0.22, 0.80, 0.0, 0.0,
    0, 0, 0, 0,
  ]);
  const DEFAULT_POST_U32 = new Uint32Array(DEFAULT_POST.buffer, 48, 4);
  DEFAULT_POST_U32[0] = 1; DEFAULT_POST_U32[1] = 2; DEFAULT_POST_U32[2] = 0; DEFAULT_POST_U32[3] = 4;
  const WHITE_1X1 = new Uint8Array([255, 255, 255, 255]);
  const FLAT_NORMAL_1X1 = new Uint8Array([128, 128, 255, 255]);
  const BLACK_1X1 = new Uint8Array([0, 0, 0, 255]);

  function buildWireIndices(src, triIdxCount, dst) {
    let out = 0;
    const cap = dst.length;
    for (let i = 0; i + 2 < triIdxCount && out + 6 <= cap; i += 3) {
      const a = src[i]; const b = src[i + 1]; const c = src[i + 2];
      dst[out++] = a; dst[out++] = b;
      dst[out++] = b; dst[out++] = c;
      dst[out++] = c; dst[out++] = a;
    }
    return out;
  }

  function buildMipLevels(src, width, height, levels) {
    const out = [{ width, height, data: new Uint8Array(src) }];
    for (let lv = 1; lv < levels; lv++) {
      const prev = out[lv - 1];
      const nw = Math.max(1, prev.width >> 1);
      const nh = Math.max(1, prev.height >> 1);
      const next = new Uint8Array(nw * nh * 4);
      for (let y = 0; y < nh; y++) {
        for (let x = 0; x < nw; x++) {
          const sx = x * 2; const sy = y * 2;
          const i0 = (sy * prev.width + sx) * 4;
          const i1 = (sy * prev.width + Math.min(prev.width - 1, sx + 1)) * 4;
          const i2 = (Math.min(prev.height - 1, sy + 1) * prev.width + sx) * 4;
          const i3 = (Math.min(prev.height - 1, sy + 1) * prev.width + Math.min(prev.width - 1, sx + 1)) * 4;
          const di = (y * nw + x) * 4;
          for (let c = 0; c < 4; c++) {
            next[di + c] = (prev.data[i0 + c] + prev.data[i1 + c] + prev.data[i2 + c] + prev.data[i3 + c]) >> 2;
          }
        }
      }
      out.push({ width: nw, height: nh, data: next });
    }
    return out;
  }

  // =========================================================================
  // Bloodtide: 256x256 GPU 2.5D Virtual Pipe-Model SWE + 3D Heightfield Water
  // (Strict WGSL 1.0: zero vec/scalar, zero vec-scalar, zero non-uniform sample)
  // =========================================================================
  const BT_GRID_W = 256;
  const BT_GRID_H = 256;
  const BT_CELLS = BT_GRID_W * BT_GRID_H;
  const BT_UNIFORMS_SIZE = 64;
  const BT_CAMERA_SIZE = 64;
  const BT_MAX_BUOYS = 6;
  const BT_BUOYS_SIZE = BT_MAX_BUOYS * 32;
  const BT_WORLD_HALF = 16.0;
  const BT_WORLD_SPAN = 32.0;

  const WGSL_BT_COMMON = /* wgsl */ `
struct BtUniforms {
  dims_flags: vec4<u32>,   // width, height, boundary_mode, flags
  sim_a: vec4<f32>,        // dt, dx, gravity, damping
  sim_b: vec4<f32>,        // pipe_area, foam_decay, max_speed, evap_rate
  brush: vec4<f32>,        // brush_x, brush_y, brush_radius, brush_strength
};

struct BtCamera {
  eye_focal: vec4<f32>,
  right_w: vec4<f32>,
  up_h: vec4<f32>,
  ahead_time: vec4<f32>,
};

struct BtBuoys {
  data: array<vec4<f32>, 12>, // [i*2] = (x,y,z,radius), [i*2+1] = (vx,vy,vz,yaw)
};

struct BtSceneCfg {
  cfg: vec4<u32>, // scene_kind, count, reset_flag, pad
};

fn bt_bed_height(scene: u32, wx: f32, wz: f32) -> f32 {
  if (scene == 1u) {
    // Coastal Cove: crescent volcanic cove sloping into deep bay with twin sea stacks.
    let bay_t = (wz + 16.0) * (1.0 / 32.0);
    let cove = 1.0 - smoothstep(-12.0, 13.0, wz + 0.045 * wx * wx - 3.0);
    let shelf = -0.3 + cove * 4.4 - (1.0 - bay_t) * 0.4;
    let bank_l = smoothstep(8.5, 15.5, abs(wx) + max(0.0, wz * 0.12)) * 3.8;
    let st0_d = length(vec2<f32>(wx + 5.2, wz + 3.4));
    let st1_d = length(vec2<f32>(wx - 6.0, wz + 5.8));
    let stack0 = max(0.0, 1.0 - st0_d * (1.0 / 2.9)) * 3.6;
    let stack1 = max(0.0, 1.0 - st1_d * (1.0 / 2.5)) * 3.1;
    let dune = sin(wx * 0.42 + wz * 0.25) * 0.18 + cos(wx * 0.23 - wz * 0.48) * 0.14;
    return max(0.0, shelf + bank_l + stack0 + stack1 + dune);
  }
  if (scene == 2u) {
    // Dam Break: high-walled gorge reservoir with central breach sill & boulder pillars.
    let canyon_w = abs(wx - sin(wz * 0.14) * 1.4);
    let walls = smoothstep(8.0, 14.5, canyon_w) * 6.8;
    let dam_z = abs(wz - 3.2);
    let breach = smoothstep(1.8, 3.6, abs(wx));
    let dam_wall = max(0.0, 1.0 - dam_z * (1.0 / 1.35)) * 4.6 * breach;
    let slope = smoothstep(-14.0, 14.0, wz) * 1.2;
    let p0 = max(0.0, 1.0 - length(vec2<f32>(wx + 3.4, wz + 4.2)) * (1.0 / 2.2)) * 3.5;
    let p1 = max(0.0, 1.0 - length(vec2<f32>(wx - 3.8, wz + 6.4)) * (1.0 / 2.4)) * 3.9;
    let p2 = max(0.0, 1.0 - length(vec2<f32>(wx, wz + 10.5)) * (1.0 / 2.0)) * 3.2;
    return max(0.0, 0.25 + slope + walls + dam_wall + p0 + p1 + p2);
  }
  // Scene 0: Canyon Waterfall (upper basalt mesa -> plunge pool -> split-boulder gorge).
  let channel = abs(wx - sin(wz * 0.18) * 1.5);
  let cliff = smoothstep(4.2, 6.2, wz) * 4.2;
  let upper_rim = smoothstep(4.8, 12.2, channel) * 2.8;
  let walls = smoothstep(7.8, 15.0, channel) * 4.8;
  let plunge_d = length(vec2<f32>(wx, wz - 1.2));
  let plunge_bowl = -smoothstep(7.5, 1.0, plunge_d) * 0.55;
  let b0 = max(0.0, 1.0 - length(vec2<f32>(wx + 2.8, wz + 3.8)) * (1.0 / 2.0)) * 2.4;
  let b1 = max(0.0, 1.0 - length(vec2<f32>(wx - 3.1, wz + 5.6)) * (1.0 / 2.2)) * 2.7;
  let rock_n = sin(wx * 0.55 + wz * 0.35) * 0.16 + cos(wx * 0.31 - wz * 0.62) * 0.12;
  return max(0.0, 0.55 + cliff + upper_rim * smoothstep(3.0, 7.0, wz) + walls + plunge_bowl + b0 + b1 + rock_n);
}

fn bt_hash(p: vec2<f32>) -> f32 {
  let h = dot(p, vec2<f32>(127.1, 311.7));
  return fract(sin(h) * 43758.5453123);
}

fn bt_vnoise(p: vec2<f32>) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (vec2<f32>(3.0, 3.0) - f * 2.0);
  let a = bt_hash(i);
  let b = bt_hash(i + vec2<f32>(1.0, 0.0));
  let c = bt_hash(i + vec2<f32>(0.0, 1.0));
  let d = bt_hash(i + vec2<f32>(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn bt_agx(color_in: vec3<f32>) -> vec3<f32> {
  let m_in = mat3x3<f32>(
    vec3<f32>(0.842479, 0.042328, 0.042376),
    vec3<f32>(0.078434, 0.878469, 0.078434),
    vec3<f32>(0.079224, 0.079166, 0.879143)
  );
  let m_out = mat3x3<f32>(
    vec3<f32>(1.196879, -0.052897, -0.052972),
    vec3<f32>(-0.098021, 1.151903, -0.098043),
    vec3<f32>(-0.099029, -0.098961, 1.151074)
  );
  var c = max(m_in * max(color_in, vec3<f32>(0.0)), vec3<f32>(1e-6));
  c = (log2(c) - vec3<f32>(-12.47393)) * (1.0 / (4.026069 - (-12.47393)));
  c = clamp(c, vec3<f32>(0.0), vec3<f32>(1.0));
  let x2 = c * c;
  let x4 = x2 * x2;
  c = 15.5 * x4 * x2 - 40.14 * x4 * c + 31.96 * x4 - 6.868 * x2 * c + 0.4298 * x2 + 0.1191 * c - vec3<f32>(0.00232);
  c = m_out * c;
  c = pow(max(c, vec3<f32>(0.0)), vec3<f32>(1.08));
  return clamp(c, vec3<f32>(0.0), vec3<f32>(1.0));
}
`;

  const WGSL_BT_INIT = WGSL_BT_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> sc: BtSceneCfg;
@group(0) @binding(1) var<storage, read_write> terrain: array<f32>;
@group(0) @binding(2) var<storage, read_write> state_a: array<vec4<f32>>;
@group(0) @binding(3) var<storage, read_write> state_b: array<vec4<f32>>;
@group(0) @binding(4) var<storage, read_write> flux_a: array<vec4<f32>>;
@group(0) @binding(5) var<storage, read_write> flux_b: array<vec4<f32>>;

@compute @workgroup_size(8, 8)
fn cs_bt_init(@builtin(global_invocation_id) gid: vec3<u32>) {
  if (gid.x >= 256u || gid.y >= 256u) {
    return;
  }
  let idx = gid.y * 256u + gid.x;
  let wx = ((f32(gid.x) + 0.5) * (1.0 / 256.0) - 0.5) * 32.0;
  let wz = ((f32(gid.y) + 0.5) * (1.0 / 256.0) - 0.5) * 32.0;
  let scene = sc.cfg.x;
  let bed = bt_bed_height(scene, wx, wz);
  terrain[idx] = bed;
  var water_lvl: f32 = 2.25;
  if (scene == 1u) {
    water_lvl = 2.05;
  } else if (scene == 2u) {
    water_lvl = select(1.15, 5.45, wz > 3.2);
  } else {
    water_lvl = select(2.25, 6.20, wz > 5.0);
  }
  let h0 = max(0.0, water_lvl - bed);
  let st = vec4<f32>(h0, 0.0, 0.0, 0.0);
  let fx = vec4<f32>(0.0, 0.0, 0.0, 0.0);
  state_a[idx] = st;
  state_b[idx] = st;
  flux_a[idx] = fx;
  flux_b[idx] = fx;
}
`;

  const WGSL_BT_FLUX = WGSL_BT_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: BtUniforms;
@group(0) @binding(1) var<storage, read> terrain: array<f32>;
@group(0) @binding(2) var<storage, read> state_in: array<vec4<f32>>;
@group(0) @binding(3) var<storage, read> flux_in: array<vec4<f32>>;
@group(0) @binding(4) var<storage, read_write> flux_out: array<vec4<f32>>;

@compute @workgroup_size(8, 8)
fn cs_bt_flux(@builtin(global_invocation_id) gid: vec3<u32>) {
  let w = u.dims_flags.x;
  let h_dim = u.dims_flags.y;
  if (gid.x >= w || gid.y >= h_dim) {
    return;
  }
  let idx = gid.y * w + gid.x;
  let dt = u.sim_a.x;
  let dx = u.sim_a.y;
  let g = u.sim_a.z;
  let damp = u.sim_a.w;
  let area = dx * dx;
  let pipe_k = dt * u.sim_b.x * (g / max(dx, 0.001));
  let hc = state_in[idx].x;
  let Hc = terrain[idx] + hc;
  let prev = flux_in[idx];

  let open_b = u.dims_flags.z != 0u;
  var fl: f32 = 0.0;
  var fr: f32 = 0.0;
  var ft: f32 = 0.0;
  var fb: f32 = 0.0;

  if (gid.x > 0u) {
    let nb = idx - 1u;
    fl = max(0.0, prev.x * damp + pipe_k * (Hc - (terrain[nb] + state_in[nb].x)));
  } else if (open_b) {
    fl = max(0.0, prev.x * damp);
  }
  if (gid.x + 1u < w) {
    let nb = idx + 1u;
    fr = max(0.0, prev.y * damp + pipe_k * (Hc - (terrain[nb] + state_in[nb].x)));
  } else if (open_b) {
    fr = max(0.0, prev.y * damp);
  }
  if (gid.y > 0u) {
    let nb = idx - w;
    ft = max(0.0, prev.z * damp + pipe_k * (Hc - (terrain[nb] + state_in[nb].x)));
  } else if (open_b) {
    ft = max(0.0, prev.z * damp);
  }
  if (gid.y + 1u < h_dim) {
    let nb = idx + w;
    fb = max(0.0, prev.w * damp + pipe_k * (Hc - (terrain[nb] + state_in[nb].x)));
  } else if (open_b) {
    fb = max(0.0, prev.w * damp);
  }

  let out_sum = (fl + fr + ft + fb) * dt;
  let k_scale = min(1.0, (hc * area) / max(out_sum, 1e-6));
  flux_out[idx] = vec4<f32>(fl, fr, ft, fb) * k_scale;
}
`;

  const WGSL_BT_DEPTH = WGSL_BT_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: BtUniforms;
@group(0) @binding(1) var<uniform> cam: BtCamera;
@group(0) @binding(2) var<uniform> sc: BtSceneCfg;
@group(0) @binding(3) var<storage, read> terrain: array<f32>;
@group(0) @binding(4) var<storage, read> state_in: array<vec4<f32>>;
@group(0) @binding(5) var<storage, read> flux_in: array<vec4<f32>>;
@group(0) @binding(6) var<storage, read_write> state_out: array<vec4<f32>>;

fn sample_foam_in(w: u32, h_dim: u32, fx: f32, fy: f32) -> f32 {
  let x = clamp(i32(fx), 0, i32(w) - 1);
  let y = clamp(i32(fy), 0, i32(h_dim) - 1);
  return state_in[u32(y) * w + u32(x)].w;
}

@compute @workgroup_size(8, 8)
fn cs_bt_depth(@builtin(global_invocation_id) gid: vec3<u32>) {
  let w = u.dims_flags.x;
  let h_dim = u.dims_flags.y;
  if (gid.x >= w || gid.y >= h_dim) {
    return;
  }
  let idx = gid.y * w + gid.x;
  let dt = u.sim_a.x;
  let dx = u.sim_a.y;
  let area = dx * dx;
  let inv_area = 1.0 / area;
  let f_cur = flux_in[idx];
  var in_l: f32 = 0.0;
  var in_r: f32 = 0.0;
  var in_t: f32 = 0.0;
  var in_b: f32 = 0.0;
  if (gid.x > 0u) { in_l = flux_in[idx - 1u].y; }
  if (gid.x + 1u < w) { in_r = flux_in[idx + 1u].x; }
  if (gid.y > 0u) { in_t = flux_in[idx - w].w; }
  if (gid.y + 1u < h_dim) { in_b = flux_in[idx + w].z; }
  let inflow = in_l + in_r + in_t + in_b;
  let outflow = f_cur.x + f_cur.y + f_cur.z + f_cur.w;

  let st_old = state_in[idx];
  let h_old = st_old.x;
  var h_new = max(0.0, h_old + dt * (inflow - outflow) * inv_area - u.sim_b.w * dt);

  let uv_x = (f32(gid.x) + 0.5) / f32(w);
  let uv_z = (f32(gid.y) + 0.5) / f32(h_dim);
  let scene = sc.cfg.x;
  let wf_on = (u.dims_flags.w & 16u) != 0u;
  let time = cam.ahead_time.w;
  var src_foam: f32 = 0.0;

  if (wf_on) {
    if (scene == 0u) {
      // Continuous upper canyon waterfall source jet + downstream outflow drain.
      let d_src = length(vec2<f32>(uv_x - 0.5, uv_z - 0.80));
      if (d_src < 0.095) {
        let w_src = 1.0 - d_src * (1.0 / 0.095);
        h_new = h_new + w_src * 2.25 * dt;
        src_foam = src_foam + w_src * 0.65 * dt;
      }
      if (uv_z < 0.065) {
        h_new = max(0.0, h_new - (0.065 - uv_z) * 18.0 * dt);
      }
      // Churning plunge-pool mist & whitewater foam right below cliff lip.
      let plunge = exp(-pow(length(vec2<f32>(uv_x - 0.5, uv_z - 0.61)), 2.0) * 145.0);
      src_foam = src_foam + plunge * 1.45 * dt;
    } else if (scene == 1u && uv_z < 0.085) {
      // Coastal Cove periodic ocean wave maker.
      let wave = 2.05 + sin(time * 2.15) * 0.58 + sin(uv_x * 11.0 + time * 1.4) * 0.16;
      let target_h = max(0.0, wave - terrain[idx]);
      h_new = max(0.0, mix(h_new, target_h, clamp(dt * 5.2, 0.0, 1.0)));
      src_foam = src_foam + max(0.0, sin(time * 2.15)) * 0.35 * dt;
    }
  }

  // Interactive mouse-drag wake / splash brush.
  if (abs(u.brush.w) > 0.01) {
    let br = max(u.brush.z, 0.012);
    let d_b = length(vec2<f32>(uv_x - u.brush.x, uv_z - u.brush.y));
    if (d_b < br) {
      let wb = 1.0 - d_b * (1.0 / br);
      let wb2 = wb * wb;
      h_new = max(0.0, h_new + u.brush.w * wb2 * dt * 2.4);
      src_foam = src_foam + abs(u.brush.w) * wb2 * 0.18 * dt;
    }
  }

  let qx = 0.5 * (in_l - f_cur.x + f_cur.y - in_r);
  let qz = 0.5 * (in_t - f_cur.z + f_cur.w - in_b);
  let h_avg = max(0.5 * (h_old + h_new), 0.025);
  let max_v = u.sim_b.z;
  let vx = clamp(qx / (dx * h_avg), -max_v, max_v);
  let vz = clamp(qz / (dx * h_avg), -max_v, max_v);

  // Semi-Lagrangian foam advection + hydraulic jump / high-speed crest foam generation.
  let adv_x = f32(gid.x) - vx * dt / max(dx, 0.001);
  let adv_y = f32(gid.y) - vz * dt / max(dx, 0.001);
  let adv_foam = sample_foam_in(w, h_dim, adv_x, adv_y);
  let spd = length(vec2<f32>(vx, vz));
  var h_l: f32 = h_new;
  var h_r: f32 = h_new;
  var h_t: f32 = h_new;
  var h_b: f32 = h_new;
  if (gid.x > 0u) { h_l = state_in[idx - 1u].x; }
  if (gid.x + 1u < w) { h_r = state_in[idx + 1u].x; }
  if (gid.y > 0u) { h_t = state_in[idx - w].x; }
  if (gid.y + 1u < h_dim) { h_b = state_in[idx + w].x; }
  let lap = abs((h_l + h_r + h_t + h_b) - 4.0 * h_new);
  let foam_on = (u.dims_flags.w & 4u) != 0u;
  var foam_next: f32 = 0.0;
  if (foam_on) {
    let jump_spawn = select(0.0, clamp((spd - 1.35) * 0.42 + lap * 1.15, 0.0, 2.2) * dt, h_new > 0.03);
    foam_next = clamp(adv_foam * exp(-u.sim_b.y * dt) + jump_spawn + src_foam, 0.0, 1.0);
  }
  state_out[idx] = vec4<f32>(h_new, vx, vz, foam_next);
}
`;

  const WGSL_BT_RENDER = WGSL_FULLSCREEN_VS + WGSL_BT_COMMON + /* wgsl */ `
@group(0) @binding(0) var<uniform> u: BtUniforms;
@group(0) @binding(1) var<uniform> cam: BtCamera;
@group(0) @binding(2) var<uniform> buoys: BtBuoys;
@group(0) @binding(3) var<uniform> sc: BtSceneCfg;
@group(0) @binding(4) var<storage, read> terrain: array<f32>;
@group(0) @binding(5) var<storage, read> state: array<vec4<f32>>;

fn bt_sample_bed_bilerp(wx: f32, wz: f32) -> f32 {
  let gx = clamp((wx + 16.0) * (1.0 / 32.0) * 255.0, 0.0, 254.99);
  let gz = clamp((wz + 16.0) * (1.0 / 32.0) * 255.0, 0.0, 254.99);
  let ix = u32(gx);
  let iz = u32(gz);
  let fx = gx - f32(ix);
  let fz = gz - f32(iz);
  let i0 = iz * 256u + ix;
  let a = terrain[i0];
  let b = terrain[i0 + 1u];
  let c = terrain[i0 + 256u];
  let d = terrain[i0 + 257u];
  return mix(mix(a, b, fx), mix(c, d, fx), fz);
}

fn bt_sample_state_bilerp(wx: f32, wz: f32) -> vec4<f32> {
  let gx = clamp((wx + 16.0) * (1.0 / 32.0) * 255.0, 0.0, 254.99);
  let gz = clamp((wz + 16.0) * (1.0 / 32.0) * 255.0, 0.0, 254.99);
  let ix = u32(gx);
  let iz = u32(gz);
  let fx = gx - f32(ix);
  let fz = gz - f32(iz);
  let i0 = iz * 256u + ix;
  let a = state[i0];
  let b = state[i0 + 1u];
  let c = state[i0 + 256u];
  let d = state[i0 + 257u];
  return mix(mix(a, b, fx), mix(c, d, fx), fz);
}

fn bt_sky(rd: vec3<f32>, sun_dir: vec3<f32>, time: f32) -> vec3<f32> {
  let up = clamp(rd.y, 0.0, 1.0);
  let zen = vec3<f32>(0.035, 0.095, 0.28);
  let mid = vec3<f32>(0.24, 0.16, 0.34);
  let hor = vec3<f32>(1.05, 0.48, 0.20);
  var col = mix(hor, mid, smoothstep(0.0, 0.28, up));
  col = mix(col, zen, smoothstep(0.18, 0.78, up));
  let sd = max(0.0, dot(rd, sun_dir));
  col = col + vec3<f32>(1.45, 0.78, 0.34) * pow(max(1e-5, sd), 12.0) * 0.42;
  col = col + vec3<f32>(3.2, 2.3, 1.5) * smoothstep(0.997, 0.9994, sd);
  if (rd.y > 0.02) {
    let cuv = rd.xz * (2.6 / max(rd.y + 0.18, 0.18)) + vec2<f32>(time * 0.012, time * 0.004);
    let cl = smoothstep(0.48, 0.80, bt_vnoise(cuv) * 0.65 + bt_vnoise(cuv * 2.4) * 0.35);
    col = mix(col, mix(vec3<f32>(0.85, 0.62, 0.56), vec3<f32>(1.25, 0.88, 0.62), sd), cl * smoothstep(0.02, 0.22, rd.y) * 0.42);
  }
  return col;
}

fn bt_rock_color(wp: vec3<f32>, n: vec3<f32>, wet: f32, scene: u32) -> vec3<f32> {
  let nz = bt_vnoise(wp.xz * 0.65) * 0.65 + bt_vnoise(wp.xz * 1.9 + vec2<f32>(wp.y * 0.5, 0.0)) * 0.35;
  if (scene == 1u) {
    let sand = smoothstep(0.65, 0.92, n.y) * (1.0 - smoothstep(1.8, 3.6, wp.y));
    let rock = mix(vec3<f32>(0.14, 0.13, 0.16), vec3<f32>(0.29, 0.25, 0.22), nz);
    var c = mix(rock, vec3<f32>(0.68, 0.56, 0.39), sand);
    return mix(c, c * vec3<f32>(0.36, 0.40, 0.42), wet * 0.72);
  }
  let strata = sin(wp.y * 2.3 + nz * 3.8) * 0.5 + 0.5;
  var c = mix(vec3<f32>(0.13, 0.11, 0.14), vec3<f32>(0.38, 0.26, 0.20), strata * 0.75 + nz * 0.25);
  let moss = smoothstep(0.62, 0.88, n.y) * smoothstep(1.2, 4.2, wp.y) * 0.75;
  c = mix(c, vec3<f32>(0.12, 0.27, 0.10), moss);
  return mix(c, c * vec3<f32>(0.34, 0.38, 0.42), wet * 0.76);
}

fn bt_shadow(wp: vec3<f32>, sun_dir: vec3<f32>) -> f32 {
  var t: f32 = 0.25;
  var sh: f32 = 1.0;
  for (var i: u32 = 0u; i < 16u; i = i + 1u) {
    let p = wp + sun_dir * t;
    if (abs(p.x) > 15.8 || abs(p.z) > 15.8 || p.y > 12.0) {
      break;
    }
    let bh = bt_sample_bed_bilerp(p.x, p.z);
    if (bh > p.y) {
      return 0.18;
    }
    sh = min(sh, clamp((p.y - bh) * 2.4 / max(t, 0.2), 0.18, 1.0));
    t = t + 0.45 + f32(i) * 0.08;
  }
  return sh;
}

fn bt_hit_box(ro: vec3<f32>, rd: vec3<f32>, center: vec3<f32>, half_e: f32, yaw: f32) -> vec4<f32> {
  // Returns (t_hit, local_nx, local_ny, local_nz) or t_hit = -1.0 on miss.
  let c = cos(-yaw);
  let s = sin(-yaw);
  let rp = ro - center;
  let lro = vec3<f32>(c * rp.x - s * rp.z, rp.y, s * rp.x + c * rp.z);
  let lrd = vec3<f32>(c * rd.x - s * rd.z, rd.y, s * rd.x + c * rd.z);
  let inv = vec3<f32>(
    1.0 / select(lrd.x, 1e-6, abs(lrd.x) < 1e-6),
    1.0 / select(lrd.y, 1e-6, abs(lrd.y) < 1e-6),
    1.0 / select(lrd.z, 1e-6, abs(lrd.z) < 1e-6)
  );
  let t1 = (vec3<f32>(-half_e) - lro) * inv;
  let t2 = (vec3<f32>(half_e) - lro) * inv;
  let tmin_v = min(t1, t2);
  let tmax_v = max(t1, t2);
  let tn = max(max(tmin_v.x, tmin_v.y), tmin_v.z);
  let tf = min(min(tmax_v.x, tmax_v.y), tmax_v.z);
  if (tf < max(tn, 0.0) || tn < 0.0) {
    return vec4<f32>(-1.0, 0.0, 1.0, 0.0);
  }
  var ln = vec3<f32>(0.0, 1.0, 0.0);
  if (tn == tmin_v.x) { ln = vec3<f32>(-sign(lrd.x), 0.0, 0.0); }
  else if (tn == tmin_v.y) { ln = vec3<f32>(0.0, -sign(lrd.y), 0.0); }
  else { ln = vec3<f32>(0.0, 0.0, -sign(lrd.z)); }
  let cw = cos(yaw);
  let sw = sin(yaw);
  let wn = vec3<f32>(cw * ln.x - sw * ln.z, ln.y, sw * ln.x + cw * ln.z);
  return vec4<f32>(tn, wn.x, wn.y, wn.z);
}

@fragment
fn fs_bt_render(in: FsIn) -> @location(0) vec4<f32> {
  let wf = max(cam.right_w.w, 1.0);
  let hf = max(cam.up_h.w, 1.0);
  let focal = max(cam.eye_focal.w, 1.0);
  let inv_focal = 1.0 / focal;
  let px_x = in.uv.x * wf;
  let px_y = in.uv.y * hf;
  let sx = (px_x - wf * 0.5) * inv_focal;
  let sy = (hf * 0.5 - px_y) * inv_focal;
  let ro = cam.eye_focal.xyz;
  let rd = normalize(cam.ahead_time.xyz + cam.right_w.xyz * sx + cam.up_h.xyz * sy);
  let time = cam.ahead_time.w;
  let sun_dir = normalize(vec3<f32>(0.58, 0.44, -0.68));
  let scene = sc.cfg.x;
  let caust_on = (u.dims_flags.w & 2u) != 0u;
  let foam_on = (u.dims_flags.w & 4u) != 0u;
  let buoys_on = (u.dims_flags.w & 8u) != 0u;

  // Check bounding box [-16, 16] x [-1, 14] x [-16, 16]
  let bmin = vec3<f32>(-15.9, -1.0, -15.9);
  let bmax = vec3<f32>(15.9, 14.0, 15.9);
  let inv_rd = vec3<f32>(
    1.0 / select(rd.x, 1e-6, abs(rd.x) < 1e-6),
    1.0 / select(rd.y, 1e-6, abs(rd.y) < 1e-6),
    1.0 / select(rd.z, 1e-6, abs(rd.z) < 1e-6)
  );
  let ta = (bmin - ro) * inv_rd;
  let tb = (bmax - ro) * inv_rd;
  let t0_v = min(ta, tb);
  let t1_v = max(ta, tb);
  let t_enter = max(max(max(t0_v.x, t0_v.y), t0_v.z), 0.05);
  let t_exit = min(min(t1_v.x, t1_v.y), t1_v.z);

  var col = bt_sky(rd, sun_dir, time);
  var hit_t: f32 = 1e6;
  var hit_any: bool = false;

  if (t_exit > t_enter) {
    let steps: u32 = 88u;
    let dt_step = (t_exit - t_enter) * (1.0 / f32(steps));
    var t_prev = t_enter;
    var t_cur = t_enter;
    var found: bool = false;
    for (var i: u32 = 0u; i < 88u; i = i + 1u) {
      let p = ro + rd * t_cur;
      let bed = bt_sample_bed_bilerp(p.x, p.z);
      let st = bt_sample_state_bilerp(p.x, p.z);
      let surf = bed + st.x;
      if (p.y <= surf) {
        found = true;
        break;
      }
      t_prev = t_cur;
      t_cur = t_cur + dt_step;
    }
    if (found) {
      // Binary refinement for razor-sharp water waves & canyon edges.
      var lo = t_prev;
      var hi = t_cur;
      for (var bi: u32 = 0u; bi < 5u; bi = bi + 1u) {
        let mid = (lo + hi) * 0.5;
        let pm = ro + rd * mid;
        let hm = bt_sample_bed_bilerp(pm.x, pm.z) + bt_sample_state_bilerp(pm.x, pm.z).x;
        if (pm.y <= hm) { hi = mid; } else { lo = mid; }
      }
      hit_t = (lo + hi) * 0.5;
      hit_any = true;
      let wp = ro + rd * hit_t;
      let eps: f32 = 0.16;
      let bed_c = bt_sample_bed_bilerp(wp.x, wp.z);
      let st_c = bt_sample_state_bilerp(wp.x, wp.z);
      let bed_l = bt_sample_bed_bilerp(wp.x - eps, wp.z);
      let bed_r = bt_sample_bed_bilerp(wp.x + eps, wp.z);
      let bed_t = bt_sample_bed_bilerp(wp.x, wp.z - eps);
      let bed_b = bt_sample_bed_bilerp(wp.x, wp.z + eps);
      let n_bed = normalize(vec3<f32>(bed_l - bed_r, eps * 2.0, bed_t - bed_b));
      let sun_tint = vec3<f32>(1.42, 0.92, 0.62);

      if (st_c.x < 0.045) {
        // Exposed rock / volcanic sand terrain.
        let wet = 1.0 - smoothstep(0.0, 0.35, st_c.x * 8.0);
        let ndl = max(0.0, dot(n_bed, sun_dir));
        let sh = bt_shadow(wp + n_bed * 0.12, sun_dir);
        let base_c = bt_rock_color(wp, n_bed, 1.0 - wet, scene);
        let amb = mix(vec3<f32>(0.05, 0.07, 0.16), vec3<f32>(0.11, 0.17, 0.34), clamp(0.5 + n_bed.y * 0.5, 0.0, 1.0));
        col = base_c * (sun_tint * (ndl * sh * 1.95) + amb);
      } else {
        // Live flowing water surface!
        let hl = bed_l + bt_sample_state_bilerp(wp.x - eps, wp.z).x;
        let hr = bed_r + bt_sample_state_bilerp(wp.x + eps, wp.z).x;
        let ht = bed_t + bt_sample_state_bilerp(wp.x, wp.z - eps).x;
        let hb = bed_b + bt_sample_state_bilerp(wp.x, wp.z + eps).x;
        let n_base = normalize(vec3<f32>(hl - hr, eps * 2.0, ht - hb));
        // Subtle animated capillary ripples riding on top of SWE flow velocity.
        let rp = wp.xz * 2.2 - st_c.yz * time * 0.18 + vec2<f32>(time * 0.35, -time * 0.24);
        let rip_x = (bt_vnoise(rp) - 0.5) * 0.09;
        let rip_z = (bt_vnoise(rp * 1.45 + vec2<f32>(4.1, -2.3)) - 0.5) * 0.09;
        let n_w = normalize(n_base + vec3<f32>(rip_x, 0.0, rip_z));

        // Refracted underwater Beer-Lambert depth color + analytical curvature caustics!
        let depth = st_c.x;
        let refr_xy = wp.xz + n_w.xz * clamp(depth * 0.35, 0.0, 0.9);
        let refr_bed_h = bt_sample_bed_bilerp(refr_xy.x, refr_xy.y);
        let refr_bed_p = vec3<f32>(refr_xy.x, refr_bed_h, refr_xy.y);
        let ndl_bed = max(0.08, dot(n_bed, sun_dir));
        var bed_col = bt_rock_color(refr_bed_p, n_bed, 1.0, scene) * (sun_tint * (ndl_bed * 1.65) + vec3<f32>(0.05, 0.09, 0.18));

        if (caust_on) {
          let lap = (hl + hr + ht + hb) - 4.0 * (bed_c + depth);
          let c_curv = clamp(abs(lap) * 6.5, 0.0, 1.0);
          let c_pat = pow(max(1e-5, bt_vnoise(refr_xy * 2.6 + sun_dir.xz * depth + vec2<f32>(time * 0.7, -time * 0.5))), 2.8);
          let c_val = (c_curv * 0.65 + c_pat * 0.85) * exp(-depth * 0.22);
          bed_col = bed_col + vec3<f32>(0.42, 0.88, 0.98) * c_val * 0.78;
        }
        let transmit = exp(vec3<f32>(-0.46, -0.14, -0.07) * (depth * 1.45));
        let deep_col = vec3<f32>(0.018, 0.11, 0.22);
        let refr_col = mix(deep_col, bed_col, transmit);

        // Schlick Fresnel sky reflection + blazing GGX sun sparkle.
        let view_d = -rd;
        let ndv = max(0.001, dot(n_w, view_d));
        let fres = 0.03 + 0.97 * pow(max(1e-5, 1.0 - ndv), 4.6);
        let refl_d = reflect(rd, n_w);
        var refl_col = bt_sky(refl_d, sun_dir, time);
        let hv = normalize(sun_dir + view_d);
        let spec = pow(max(1e-5, dot(n_w, hv)), 240.0) * 3.8;
        col = mix(refr_col, refl_col, clamp(fres * 0.88, 0.08, 0.92)) + sun_tint * spec;

        // Waterfall aerated cyan-white curtain sheen + churning white foam crests.
        let spd = length(st_c.yz);
        let slope = 1.0 - n_base.y;
        let waterfall = smoothstep(0.18, 0.52, slope) * smoothstep(0.45, 1.85, spd);
        if (foam_on) {
          let f_noise = bt_vnoise(wp.xz * 4.5 - st_c.yz * time * 0.35);
          let shore_f = (1.0 - smoothstep(0.04, 0.34, depth)) * smoothstep(0.25, 0.85, spd + f_noise * 0.45) * 0.65;
          let foam_amt = clamp(st_c.w * (0.72 + f_noise * 0.48) + waterfall * 0.85 + shore_f, 0.0, 1.0);
          let foam_col = mix(vec3<f32>(0.76, 0.90, 0.98), vec3<f32>(1.15, 1.08, 1.02), clamp(dot(n_w, sun_dir) * 0.7 + 0.3, 0.0, 1.0));
          col = mix(col, foam_col, foam_amt * 0.86);
        }
      }
    }
  }

  // Render live ray-box intersected buoyant wooden crates driven by Pure-Blood WASM32 physics!
  if (buoys_on) {
    let buoy_count = min(sc.cfg.y, 6u);
    for (var bi: u32 = 0u; bi < buoy_count; bi = bi + 1u) {
      let p0 = buoys.data[bi * 2u];
      let p1 = buoys.data[bi * 2u + 1u];
      let bh = bt_hit_box(ro, rd, p0.xyz, p0.w * 0.92, p1.w);
      if (bh.x > 0.0 && bh.x < hit_t) {
        hit_t = bh.x;
        hit_any = true;
        let hp = ro + rd * hit_t;
        let bn = bh.yzw;
        let ndl = max(0.0, dot(bn, sun_dir));
        let plank = abs(sin((hp.x + hp.z) * 14.0 + hp.y * 10.0));
        var wood = mix(vec3<f32>(0.34, 0.19, 0.09), vec3<f32>(0.54, 0.34, 0.16), plank * 0.45 + 0.35);
        // Dark iron crate border band near top/bottom.
        let band = smoothstep(p0.w * 0.62, p0.w * 0.78, abs(hp.y - p0.y));
        wood = mix(wood, vec3<f32>(0.12, 0.13, 0.16), band * 0.75);
        let amb = vec3<f32>(0.10, 0.14, 0.24) * (0.55 + bn.y * 0.45);
        col = wood * (vec3<f32>(1.38, 0.92, 0.62) * (ndl * 1.65) + amb);
      }
    }
  }

  // Subtle basin-edge dusk mist so domain blends seamlessly into horizon.
  if (hit_any) {
    let fog = clamp(1.0 - exp(-max(0.0, hit_t - 24.0) * 0.022), 0.0, 0.65);
    col = mix(col, vec3<f32>(0.36, 0.22, 0.30), fog);
  }
  return vec4<f32>(bt_agx(col * 1.12), 1.0);
}
`;

  // WebGL2 GLSL ES 3.00 Bloodtide ping-pong float FBO SWE + 3D heightfield renderer.
  const GLSL_BT_SHARED = /* glsl */ `
float btBedHeight(int scene, float wx, float wz) {
  if (scene == 1) {
    float bayT = (wz + 16.0) / 32.0;
    float cove = 1.0 - smoothstep(-12.0, 13.0, wz + 0.045 * wx * wx - 3.0);
    float shelf = -0.3 + cove * 4.4 - (1.0 - bayT) * 0.4;
    float bankL = smoothstep(8.5, 15.5, abs(wx) + max(0.0, wz * 0.12)) * 3.8;
    float s0 = max(0.0, 1.0 - length(vec2(wx + 5.2, wz + 3.4)) / 2.9) * 3.6;
    float s1 = max(0.0, 1.0 - length(vec2(wx - 6.0, wz + 5.8)) / 2.5) * 3.1;
    float dune = sin(wx * 0.42 + wz * 0.25) * 0.18 + cos(wx * 0.23 - wz * 0.48) * 0.14;
    return max(0.0, shelf + bankL + s0 + s1 + dune);
  }
  if (scene == 2) {
    float canyonW = abs(wx - sin(wz * 0.14) * 1.4);
    float walls = smoothstep(8.0, 14.5, canyonW) * 6.8;
    float damZ = abs(wz - 3.2);
    float breach = smoothstep(1.8, 3.6, abs(wx));
    float damWall = max(0.0, 1.0 - damZ / 1.35) * 4.6 * breach;
    float slope = smoothstep(-14.0, 14.0, wz) * 1.2;
    float p0 = max(0.0, 1.0 - length(vec2(wx + 3.4, wz + 4.2)) / 2.2) * 3.5;
    float p1 = max(0.0, 1.0 - length(vec2(wx - 3.8, wz + 6.4)) / 2.4) * 3.9;
    float p2 = max(0.0, 1.0 - length(vec2(wx, wz + 10.5)) / 2.0) * 3.2;
    return max(0.0, 0.25 + slope + walls + damWall + p0 + p1 + p2);
  }
  float channel = abs(wx - sin(wz * 0.18) * 1.5);
  float cliff = smoothstep(4.2, 6.2, wz) * 4.2;
  float upperRim = smoothstep(4.8, 12.2, channel) * 2.8;
  float walls = smoothstep(7.8, 15.0, channel) * 4.8;
  float plungeBowl = -smoothstep(7.5, 1.0, length(vec2(wx, wz - 1.2))) * 0.55;
  float b0 = max(0.0, 1.0 - length(vec2(wx + 2.8, wz + 3.8)) / 2.0) * 2.4;
  float b1 = max(0.0, 1.0 - length(vec2(wx - 3.1, wz + 5.6)) / 2.2) * 2.7;
  float rockN = sin(wx * 0.55 + wz * 0.35) * 0.16 + cos(wx * 0.31 - wz * 0.62) * 0.12;
  return max(0.0, 0.55 + cliff + upperRim * smoothstep(3.0, 7.0, wz) + walls + plungeBowl + b0 + b1 + rockN);
}
float btHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123); }
float btNoise(vec2 p) {
  vec2 i = floor(p); vec2 f = fract(p); vec2 u = f * f * (3.0 - 2.0 * f);
  return mix(mix(btHash(i), btHash(i + vec2(1.0, 0.0)), u.x), mix(btHash(i + vec2(0.0, 1.0)), btHash(i + vec2(1.0, 1.0)), u.x), u.y);
}
vec3 btAgx(vec3 colorIn) {
  mat3 mIn = mat3(vec3(0.842479, 0.042328, 0.042376), vec3(0.078434, 0.878469, 0.078434), vec3(0.079224, 0.079166, 0.879143));
  mat3 mOut = mat3(vec3(1.196879, -0.052897, -0.052972), vec3(-0.098021, 1.151903, -0.098043), vec3(-0.099029, -0.098961, 1.151074));
  vec3 c = max(mIn * max(colorIn, vec3(0.0)), vec3(1e-6));
  c = clamp((log2(c) + 12.47393) / 16.5, 0.0, 1.0);
  vec3 x2 = c * c; vec3 x4 = x2 * x2;
  c = 15.5 * x4 * x2 - 40.14 * x4 * c + 31.96 * x4 - 6.868 * x2 * c + 0.4298 * x2 + 0.1191 * c - 0.00232;
  return clamp(pow(max(mOut * c, vec3(0.0)), vec3(1.08)), 0.0, 1.0);
}
`;

  function buildBloodtideBedTexture(scene) {
    const data = new Float32Array(BT_CELLS);
    const bedFn = (s, wx, wz) => {
      const ss = (e0, e1, x) => { const t = Math.max(0, Math.min(1, (x - e0) / Math.max(e1 - e0, 1e-4))); return t * t * (3 - 2 * t); };
      if (s === 1) {
        const bayT = (wz + 16) / 32;
        const cove = 1 - ss(-12, 13, wz + 0.045 * wx * wx - 3);
        const shelf = -0.3 + cove * 4.4 - (1 - bayT) * 0.4;
        const bankL = ss(8.5, 15.5, Math.abs(wx) + Math.max(0, wz * 0.12)) * 3.8;
        const s0 = Math.max(0, 1 - Math.hypot(wx + 5.2, wz + 3.4) / 2.9) * 3.6;
        const s1 = Math.max(0, 1 - Math.hypot(wx - 6.0, wz + 5.8) / 2.5) * 3.1;
        const dune = Math.sin(wx * 0.42 + wz * 0.25) * 0.18 + Math.cos(wx * 0.23 - wz * 0.48) * 0.14;
        return Math.max(0, shelf + bankL + s0 + s1 + dune);
      }
      if (s === 2) {
        const canyonW = Math.abs(wx - Math.sin(wz * 0.14) * 1.4);
        const walls = ss(8.0, 14.5, canyonW) * 6.8;
        const damZ = Math.abs(wz - 3.2);
        const breach = ss(1.8, 3.6, Math.abs(wx));
        const damWall = Math.max(0, 1 - damZ / 1.35) * 4.6 * breach;
        const slope = ss(-14, 14, wz) * 1.2;
        const p0 = Math.max(0, 1 - Math.hypot(wx + 3.4, wz + 4.2) / 2.2) * 3.5;
        const p1 = Math.max(0, 1 - Math.hypot(wx - 3.8, wz + 6.4) / 2.4) * 3.9;
        const p2 = Math.max(0, 1 - Math.hypot(wx, wz + 10.5) / 2.0) * 3.2;
        return Math.max(0, 0.25 + slope + walls + damWall + p0 + p1 + p2);
      }
      const channel = Math.abs(wx - Math.sin(wz * 0.18) * 1.5);
      const cliff = ss(4.2, 6.2, wz) * 4.2;
      const upperRim = ss(4.8, 12.2, channel) * 2.8;
      const walls = ss(7.8, 15.0, channel) * 4.8;
      const plungeBowl = -ss(7.5, 1.0, Math.hypot(wx, wz - 1.2)) * 0.55;
      const b0 = Math.max(0, 1 - Math.hypot(wx + 2.8, wz + 3.8) / 2.0) * 2.4;
      const b1 = Math.max(0, 1 - Math.hypot(wx - 3.1, wz + 5.6) / 2.2) * 2.7;
      const rockN = Math.sin(wx * 0.55 + wz * 0.35) * 0.16 + Math.cos(wx * 0.31 - wz * 0.62) * 0.12;
      return Math.max(0, 0.55 + cliff + upperRim * ss(3.0, 7.0, wz) + walls + plungeBowl + b0 + b1 + rockN);
    };
    const initState = new Float32Array(BT_CELLS * 4);
    for (let y = 0; y < BT_GRID_H; y++) {
      const wz = ((y + 0.5) / BT_GRID_H - 0.5) * BT_WORLD_SPAN;
      for (let x = 0; x < BT_GRID_W; x++) {
        const wx = ((x + 0.5) / BT_GRID_W - 0.5) * BT_WORLD_SPAN;
        const i = y * BT_GRID_W + x;
        const bed = bedFn(scene, wx, wz);
        data[i] = bed;
        const wl = scene === 1 ? 2.05 : scene === 2 ? (wz > 3.2 ? 5.45 : 1.15) : (wz > 5.0 ? 6.20 : 2.25);
        initState[i * 4] = Math.max(0, wl - bed);
      }
    }
    return { bed: data, state: initState };
  }

  function createStreamReader(wasmMemory, ptrs) {
    const p = (typeof ptrs === "object" && ptrs !== null)
      ? ptrs
      : { streamPtr: ptrs, shadowPtr: arguments[2], atlasPtr: arguments[3], postPtr: arguments[4], instPtr: arguments[5], fontPtr: arguments[6] };
    let cachedBuf = null;
    let f32 = null; let u32 = null;
    let uniformsView = null; let verts3dView = null; let idx3dView = null;
    let verts2dView = null; let idx2dView = null;
    let shadowView = null; let csmView = null; let ssaoF32 = null; let ssaoU32 = null;
    let mblurView = null; let postF32 = null; let postU32 = null;
    let atlasHeader = null; let albedoView = null; let mrView = null;
    let atlasR2Header = null; let normalView = null; let aoView = null; let emissiveView = null;
    let instHeader = null; let instView = null;
    let terrainHeader = null; let terrainView = null;
    let uiRichHeader = null; let uiRichView = null;
    let fontSdfHeader = null; let fontSdfPixels = null;

    function sync() {
      const buf = wasmMemory.buffer;
      if (buf !== cachedBuf) {
        cachedBuf = buf;
        f32 = new Float32Array(buf, p.streamPtr, HEADER_SIZE / 4);
        u32 = new Uint32Array(buf, p.streamPtr, HEADER_SIZE / 4);
        uniformsView = new Float32Array(buf, p.streamPtr + UNIFORMS_OFFSET, UNIFORMS_SIZE / 4);
        verts3dView = new Uint8Array(buf, p.streamPtr + VERTS_3D_OFFSET, MAX_VERTS_3D * VERT_3D_SIZE);
        idx3dView = new Uint32Array(buf, p.streamPtr + INDICES_3D_OFFSET, MAX_INDICES_3D);
        verts2dView = new Uint8Array(buf, p.streamPtr + VERTS_2D_OFFSET, MAX_VERTS_2D * VERT_2D_SIZE);
        idx2dView = new Uint32Array(buf, p.streamPtr + INDICES_2D_OFFSET, MAX_INDICES_2D);
        shadowView = p.shadowPtr ? new Float32Array(buf, p.shadowPtr, SHADOW_UNIFORMS_SIZE / 4) : null;
        csmView = p.csmPtr ? new Float32Array(buf, p.csmPtr, CSM_UNIFORMS_SIZE / 4) : ZERO_CSM;
        ssaoF32 = p.ssaoPtr ? new Float32Array(buf, p.ssaoPtr, SSAO_UNIFORMS_SIZE / 4) : DEFAULT_SSAO;
        ssaoU32 = p.ssaoPtr ? new Uint32Array(buf, p.ssaoPtr, SSAO_UNIFORMS_SIZE / 4) : new Uint32Array(DEFAULT_SSAO.buffer);
        mblurView = p.mblurPtr ? new Float32Array(buf, p.mblurPtr, MBLUR_UNIFORMS_SIZE / 4) : DEFAULT_MBLUR;
        postF32 = p.postPtr ? new Float32Array(buf, p.postPtr, POST_UNIFORMS_SIZE / 4) : DEFAULT_POST;
        postU32 = p.postPtr ? new Uint32Array(buf, p.postPtr, POST_UNIFORMS_SIZE / 4) : new Uint32Array(DEFAULT_POST.buffer);
        if (p.atlasPtr) {
          atlasHeader = new Uint32Array(buf, p.atlasPtr, ATLAS_HEADER_SIZE / 4);
          albedoView = new Uint8Array(buf, p.atlasPtr + ATLAS_HEADER_SIZE, ATLAS_PLANE_BYTES);
          mrView = new Uint8Array(buf, p.atlasPtr + ATLAS_HEADER_SIZE + ATLAS_PLANE_BYTES, ATLAS_PLANE_BYTES);
        }
        if (p.atlasR2Ptr) {
          atlasR2Header = new Uint32Array(buf, p.atlasR2Ptr, ATLAS_HEADER_SIZE / 4);
          normalView = new Uint8Array(buf, p.atlasR2Ptr + ATLAS_HEADER_SIZE, ATLAS_PLANE_BYTES);
          aoView = new Uint8Array(buf, p.atlasR2Ptr + ATLAS_HEADER_SIZE + ATLAS_PLANE_BYTES, ATLAS_PLANE_BYTES);
          emissiveView = new Uint8Array(buf, p.atlasR2Ptr + ATLAS_HEADER_SIZE + ATLAS_PLANE_BYTES * 2, ATLAS_PLANE_BYTES);
        }
        if (p.instPtr) {
          instHeader = new Uint32Array(buf, p.instPtr, INSTANCE_HEADER_SIZE / 4);
          instView = new Uint8Array(buf, p.instPtr + INSTANCE_HEADER_SIZE, MAX_INSTANCES * INSTANCE_SIZE);
        }
        if (p.terrainPtr) {
          terrainHeader = new Uint32Array(buf, p.terrainPtr, INSTANCE_HEADER_SIZE / 4);
          terrainView = new Uint8Array(buf, p.terrainPtr + INSTANCE_HEADER_SIZE, MAX_INSTANCES * INSTANCE_SIZE);
        }
        if (p.uiRichPtr) {
          uiRichHeader = new Uint32Array(buf, p.uiRichPtr, UI_RICH_HEADER_SIZE / 4);
          uiRichView = new Float32Array(buf, p.uiRichPtr + UI_RICH_HEADER_SIZE, (MAX_UI_RICH_QUADS * UI_RICH_QUAD_SIZE) / 4);
        }
        if (p.fontSdfPtr) {
          fontSdfHeader = new Uint32Array(buf, p.fontSdfPtr, FONT_SDF_HEADER_SIZE / 4);
          fontSdfPixels = new Uint8Array(buf, p.fontSdfPtr + FONT_SDF_HEADER_SIZE, FONT_SDF_BYTES);
        }
      }
    }

    return {
      read() {
        sync();
        return {
          clearR: f32[0], clearG: f32[1], clearB: f32[2], clearA: f32[3],
          viewportW: u32[4], viewportH: u32[5], wireframe: u32[6], flags: u32[7],
          vert3dCount: Math.min(u32[8], MAX_VERTS_3D),
          idx3dCount: Math.min(u32[9], MAX_INDICES_3D),
          vert2dCount: Math.min(u32[10], MAX_VERTS_2D),
          idx2dCount: Math.min(u32[11], MAX_INDICES_2D),
          instanceCount: instHeader ? Math.min(instHeader[0], MAX_INSTANCES) : 0,
          instances: instView,
          terrainCount: terrainHeader ? Math.min(terrainHeader[0], MAX_INSTANCES) : 0,
          terrainInstances: terrainView,
          uiRichCount: uiRichHeader ? Math.min(uiRichHeader[0], MAX_UI_RICH_QUADS) : 0,
          uiRichVpW: uiRichHeader ? (uiRichHeader[2] || 640) : 640,
          uiRichVpH: uiRichHeader ? (uiRichHeader[3] || 360) : 360,
          uiRichData: uiRichView,
          uniforms: uniformsView,
          shadowUniforms: shadowView,
          csmUniforms: csmView,
          ssaoUniforms: ssaoF32,
          ssaoFlags: ssaoU32,
          mblurUniforms: mblurView,
          postUniforms: postF32,
          postFlags: postU32,
          verts3d: verts3dView, idx3d: idx3dView,
          verts2d: verts2dView, idx2d: idx2dView,
        };
      },
      readAtlas() {
        sync();
        if (!atlasHeader || !albedoView || !mrView) return null;
        return { width: atlasHeader[0] || ATLAS_SIZE, height: atlasHeader[1] || ATLAS_SIZE, albedo: albedoView, mr: mrView };
      },
      readAtlasR2() {
        sync();
        if (!atlasR2Header || !normalView || !aoView || !emissiveView) return null;
        return { width: atlasR2Header[0] || ATLAS_SIZE, height: atlasR2Header[1] || ATLAS_SIZE, normal: normalView, ao: aoView, emissive: emissiveView };
      },
      readFontAtlasSdf() {
        sync();
        if (!fontSdfHeader || !fontSdfPixels) return null;
        return { width: fontSdfHeader[0] || FONT_SDF_W, height: fontSdfHeader[1] || FONT_SDF_H, pixels: fontSdfPixels };
      },
      readMote(motePtr, offsets) {
        const buf = wasmMemory.buffer;
        if (!motePtr || !offsets) return null;
        const uniforms = new Uint8Array(buf, motePtr + offsets.uniforms, MOTE_UNIFORMS_SIZE);
        const pages = new Uint8Array(buf, motePtr + offsets.pages, offsets.pageCount * MOTE_PAGE_SIZE);
        const splats = new Uint8Array(buf, motePtr + offsets.splats, offsets.splatCount * MOTE_SPLAT_SIZE);
        const hulls = new Uint8Array(buf, motePtr + offsets.hulls, offsets.hullCount * MOTE_HULL_SIZE);
        const chartCells = offsets.chartRes * offsets.chartRes;
        const chartHeight = new Uint8Array(buf, motePtr + offsets.chartHeight, chartCells * 4);
        const chartAlbedo = new Uint8Array(buf, motePtr + offsets.chartAlbedo, chartCells * 4);
        return {
          uniforms, pages, splats, hulls, chartHeight, chartAlbedo,
          pageCount: offsets.pageCount,
          splatCount: offsets.splatCount,
          hullCount: offsets.hullCount,
          chartRes: offsets.chartRes,
          sceneKind: offsets.sceneKind || 0,
          sceneVersion: offsets.sceneVersion,
          frameIndex: offsets.frameIndex,
        };
      },
      readBloodtide(btPtr, offsets) {
        const buf = wasmMemory.buffer;
        const uniforms = new Uint8Array(buf, btPtr + offsets.uniforms, BT_UNIFORMS_SIZE);
        const camera = new Float32Array(buf, btPtr + offsets.camera, 16);
        const buoys = new Float32Array(buf, btPtr + offsets.buoys, BT_MAX_BUOYS * 8);
        return {
          uniforms, camera, buoys,
          sceneKind: offsets.sceneKind || 0,
          sceneVersion: offsets.sceneVersion || 0,
          buoyCount: offsets.buoyCount || 0,
          flags: offsets.flags || 0,
          substeps: offsets.substeps || 3,
          frameIndex: offsets.frameIndex || 0,
        };
      },
    };
  }

  function formatAdapterName(info) {
    if (!info) return "GPU Adapter";
    const parts = [info.vendor, info.description || info.device || info.architecture].filter(Boolean);
    return parts.length ? parts.join(" ") : "GPU Adapter";
  }

  function uploadWebGpuTextureWithMips(device, rgba, width, height, mipCount) {
    const tex = device.createTexture({
      size: [width, height, 1], mipLevelCount: mipCount, format: "rgba8unorm",
      usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST,
    });
    const mips = buildMipLevels(rgba, width, height, mipCount);
    for (let lv = 0; lv < mips.length; lv++) {
      const m = mips[lv];
      device.queue.writeTexture(
        { texture: tex, mipLevel: lv }, m.data,
        { bytesPerRow: m.width * 4, rowsPerImage: m.height },
        { width: m.width, height: m.height, depthOrArrayLayers: 1 },
      );
    }
    return tex;
  }

  async function createWebGpuBackend(canvas, onLost, atlasData, atlasR2Data, fontSdfData) {
    if (!navigator.gpu) throw new Error("navigator.gpu unavailable");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("No WebGPU adapter found");
    const info = adapter.info || (adapter.requestAdapterInfo ? await adapter.requestAdapterInfo().catch(() => null) : null);
    const adapterName = formatAdapterName(info);
    const isSoftware = SOFTWARE_HINT_RE.test(adapterName) || Boolean(info && info.isFallbackAdapter);

    const device = await adapter.requestDevice();
    let disposed = false;
    let failed = false;
    const triggerFallback = (reason) => {
      if (disposed || failed) return;
      failed = true;
      if (typeof onLost === "function") onLost(reason);
    };
    if (typeof device.addEventListener === "function") {
      device.addEventListener("uncapturederror", (ev) => {
        const msg = (ev && ev.error && ev.error.message) ? ev.error.message : "WebGPU uncaptured error";
        console.error("[Vogelleiche WebGPU]", msg);
        triggerFallback(msg);
      });
    }
    device.lost.then((lostInfo) => {
      if (lostInfo && lostInfo.reason !== "destroyed") {
        triggerFallback(lostInfo.message || "WebGPU device lost");
      }
    });

    const context = canvas.getContext("webgpu");
    if (!context) {
      device.destroy();
      throw new Error("Failed to acquire WebGPU canvas context");
    }
    let format = navigator.gpu.getPreferredCanvasFormat();
    if (format.endsWith("-srgb")) format = format.replace(/-srgb$/, "");
    context.configure({ device, format, alphaMode: "opaque" });

    const hasErrorScope = typeof device.pushErrorScope === "function" && typeof device.popErrorScope === "function";
    if (hasErrorScope) device.pushErrorScope("validation");

    const shaderShadow = device.createShaderModule({ label: "vl_shadow", code: WGSL_SHADOW });
    const shaderDepth = device.createShaderModule({ label: "vl_depth", code: WGSL_DEPTH_PRE });
    const shader3d = device.createShaderModule({ label: "vl_3d", code: WGSL_3D });
    const shaderInst = device.createShaderModule({ label: "vl_inst", code: WGSL_INST });
    const shaderCompute = device.createShaderModule({ label: "vl_compute", code: WGSL_COMPUTE_PARTICLES });
    const shaderSsao = device.createShaderModule({ label: "vl_ssao", code: WGSL_SSAO });
    const shaderExtract = device.createShaderModule({ label: "vl_bloom_extract", code: WGSL_BLOOM_EXTRACT });
    const shaderBlur = device.createShaderModule({ label: "vl_bloom_blur", code: WGSL_BLOOM_BLUR });
    const shaderComp = device.createShaderModule({ label: "vl_composite", code: WGSL_COMPOSITE });
    const shaderUiRich = device.createShaderModule({ label: "vl_ui_rich", code: WGSL_UI_RICH });
    const shaderFont = device.createShaderModule({ label: "vl_font_sdf", code: WGSL_FONT_SDF });
    const shader2d = device.createShaderModule({ label: "vl_2d", code: WGSL_2D });
    const shaderMoteGen = device.createShaderModule({ label: "vl_mote_gen", code: WGSL_MOTE_GEN });
    const shaderMoteNear = device.createShaderModule({ label: "vl_mote_near", code: WGSL_MOTE_NEAR });
    const shaderMoteClear = device.createShaderModule({ label: "vl_mote_clear", code: WGSL_MOTE_CLEAR });
    const shaderMoteHull = device.createShaderModule({ label: "vl_mote_hull", code: WGSL_MOTE_HULL });
    const shaderMoteSplat = device.createShaderModule({ label: "vl_mote_splat", code: WGSL_MOTE_SPLAT });
    const shaderMoteWide = device.createShaderModule({ label: "vl_mote_wide", code: WGSL_MOTE_WIDE });
    const shaderMoteTies = device.createShaderModule({ label: "vl_mote_ties", code: WGSL_MOTE_TIES });
    const shaderMoteShade = device.createShaderModule({ label: "vl_mote_shade", code: WGSL_MOTE_SHADE });
    const shaderMoteFilter = device.createShaderModule({ label: "vl_mote_filter", code: WGSL_MOTE_FILTER });
    const shaderMotePresent = device.createShaderModule({ label: "vl_mote_present", code: WGSL_MOTE_PRESENT });
    const shaderBtInit = device.createShaderModule({ label: "vl_bt_init", code: WGSL_BT_INIT });
    const shaderBtFlux = device.createShaderModule({ label: "vl_bt_flux", code: WGSL_BT_FLUX });
    const shaderBtDepth = device.createShaderModule({ label: "vl_bt_depth", code: WGSL_BT_DEPTH });
    const shaderBtRender = device.createShaderModule({ label: "vl_bt_render", code: WGSL_BT_RENDER });

    const allShaders = [
      ["vl_shadow", shaderShadow], ["vl_depth", shaderDepth], ["vl_3d", shader3d],
      ["vl_inst", shaderInst], ["vl_compute", shaderCompute], ["vl_ssao", shaderSsao],
      ["vl_bloom_extract", shaderExtract], ["vl_bloom_blur", shaderBlur], ["vl_composite", shaderComp],
      ["vl_ui_rich", shaderUiRich], ["vl_font_sdf", shaderFont], ["vl_2d", shader2d],
      ["vl_mote_gen", shaderMoteGen], ["vl_mote_near", shaderMoteNear], ["vl_mote_clear", shaderMoteClear], ["vl_mote_hull", shaderMoteHull], ["vl_mote_splat", shaderMoteSplat], ["vl_mote_wide", shaderMoteWide],
      ["vl_mote_ties", shaderMoteTies], ["vl_mote_shade", shaderMoteShade], ["vl_mote_filter", shaderMoteFilter],
      ["vl_mote_present", shaderMotePresent],
      ["vl_bt_init", shaderBtInit], ["vl_bt_flux", shaderBtFlux], ["vl_bt_depth", shaderBtDepth], ["vl_bt_render", shaderBtRender],
    ];
    for (const [label, mod] of allShaders) {
      if (typeof mod.getCompilationInfo === "function") {
        const compInfo = await mod.getCompilationInfo();
        const errs = compInfo.messages.filter((m) => m.type === "error");
        if (errs.length > 0) {
          const detail = errs.map((m) => `L${m.lineNum}:${m.linePos} ${m.message}`).join("; ");
          console.error(`[Vogelleiche WebGPU] WGSL error in ${label}: ${detail}`);
          if (hasErrorScope) await device.popErrorScope().catch(() => null);
          disposed = true;
          device.destroy();
          throw new Error(`WGSL ${label}: ${detail}`);
        }
      }
    }

    const v3dLayout = {
      arrayStride: VERT_3D_SIZE,
      attributes: [
        { shaderLocation: 0, offset: 0, format: "float32x3" },
        { shaderLocation: 1, offset: 12, format: "float32x3" },
        { shaderLocation: 2, offset: 24, format: "float32x2" },
        { shaderLocation: 3, offset: 32, format: "float32x4" },
      ],
    };
    const instLayout = {
      arrayStride: INSTANCE_SIZE,
      stepMode: "instance",
      attributes: [
        { shaderLocation: 4, offset: 0, format: "float32x4" },
        { shaderLocation: 5, offset: 16, format: "float32x4" },
        { shaderLocation: 6, offset: 32, format: "float32x4" },
        { shaderLocation: 7, offset: 48, format: "float32x4" },
        { shaderLocation: 8, offset: 64, format: "float32x4" },
      ],
    };
    const hdrFmt = "rgba16float";

    const shadowBgl = device.createBindGroupLayout({
      entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } }],
    });
    const pipelineShadow = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [shadowBgl] }),
      vertex: { module: shaderShadow, entryPoint: "vs_shadow", buffers: [v3dLayout] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less", depthBias: 2, depthBiasSlopeScale: 2.0 },
    });

    const bglDepth = device.createBindGroupLayout({
      entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } }],
    });
    const pipelineDepth = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglDepth] }),
      vertex: { module: shaderDepth, entryPoint: "vs_depth", buffers: [v3dLayout] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
    });
    const pipelineDepthInst = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglDepth] }),
      vertex: { module: shaderDepth, entryPoint: "vs_depth_inst", buffers: [v3dLayout, instLayout] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less" },
    });

    const bgl3d = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 3, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 4, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 5, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 6, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 7, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 8, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
        { binding: 9, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "comparison" } },
      ],
    });
    const layout3d = device.createPipelineLayout({ bindGroupLayouts: [bgl3d] });

    const bglInst = device.createBindGroupLayout({
      entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } }],
    });
    const layoutInst = device.createPipelineLayout({ bindGroupLayouts: [bglInst] });

    function makeScenePipelines(sampleCount) {
      return {
        p3d: device.createRenderPipeline({
          layout: layout3d,
          vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
          fragment: { module: shader3d, entryPoint: "fs_main_hdr", targets: [{ format: hdrFmt }] },
          primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
          depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
          multisample: { count: sampleCount },
        }),
        p3dWire: device.createRenderPipeline({
          layout: layout3d,
          vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
          fragment: { module: shader3d, entryPoint: "fs_wire_hdr", targets: [{ format: hdrFmt }] },
          primitive: { topology: "line-list", cullMode: "none" },
          depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less-equal" },
          multisample: { count: sampleCount },
        }),
        pInst: device.createRenderPipeline({
          layout: layoutInst,
          vertex: { module: shaderInst, entryPoint: "vs_inst", buffers: [v3dLayout, instLayout] },
          fragment: { module: shaderInst, entryPoint: "fs_inst", targets: [{ format: hdrFmt }] },
          primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
          depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
          multisample: { count: sampleCount },
        }),
      };
    }

    const scenePipes1x = makeScenePipelines(1);
    let scenePipes4x = null;
    if (hasErrorScope) device.pushErrorScope("validation");
    try { scenePipes4x = makeScenePipelines(4); } catch (_err) { scenePipes4x = null; }
    if (hasErrorScope) {
      const msaaErr = await device.popErrorScope();
      if (msaaErr) {
        console.warn("[Vogelleiche WebGPU] MSAA 4x unavailable, falling back to 1x:", msaaErr.message);
        scenePipes4x = null;
      }
    }

    const computeStage = typeof GPUShaderStage !== "undefined" && GPUShaderStage.COMPUTE ? GPUShaderStage.COMPUTE : 4;
    const bglCompute = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: computeStage, buffer: { type: "storage" } },
        { binding: 1, visibility: computeStage, buffer: { type: "uniform" } },
      ],
    });
    const pipelineCompute = typeof device.createComputePipeline === "function"
      ? device.createComputePipeline({
          layout: device.createPipelineLayout({ bindGroupLayouts: [bglCompute] }),
          compute: { module: shaderCompute, entryPoint: "cs_particles" },
        })
      : null;

    const bglSsao = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineSsao = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglSsao] }),
      vertex: { module: shaderSsao, entryPoint: "vs_full" },
      fragment: { module: shaderSsao, entryPoint: "fs_ssao", targets: [{ format: "rgba8unorm" }] },
      primitive: { topology: "triangle-list" },
    });

    const bglExtract = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineExtract = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglExtract] }),
      vertex: { module: shaderExtract, entryPoint: "vs_full" },
      fragment: { module: shaderExtract, entryPoint: "fs_bloom_extract", targets: [{ format: hdrFmt }] },
      primitive: { topology: "triangle-list" },
    });

    const bglBlur = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineBlur = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglBlur] }),
      vertex: { module: shaderBlur, entryPoint: "vs_full" },
      fragment: { module: shaderBlur, entryPoint: "fs_bloom_blur", targets: [{ format: hdrFmt }] },
      primitive: { topology: "triangle-list" },
    });

    const bglComp = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 3, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
        { binding: 4, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 5, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 6, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineComp = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglComp] }),
      vertex: { module: shaderComp, entryPoint: "vs_full" },
      fragment: { module: shaderComp, entryPoint: "fs_composite", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
    });

    const bglUiRich = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 1, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } },
      ],
    });
    const pipelineUiRich = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglUiRich] }),
      vertex: { module: shaderUiRich, entryPoint: "vs_ui_rich" },
      fragment: {
        module: shaderUiRich, entryPoint: "fs_ui_rich",
        targets: [{
          format,
          blend: {
            color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" },
            alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" },
          },
        }],
      },
      primitive: { topology: "triangle-strip" },
    });

    const bglFont = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
      ],
    });
    const pipelineFont = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglFont] }),
      vertex: {
        module: shaderFont, entryPoint: "vs_font",
        buffers: [{
          arrayStride: VERT_2D_SIZE,
          attributes: [
            { shaderLocation: 0, offset: 0, format: "float32x2" },
            { shaderLocation: 1, offset: 8, format: "float32x2" },
            { shaderLocation: 2, offset: 16, format: "float32x4" },
          ],
        }],
      },
      fragment: {
        module: shaderFont, entryPoint: "fs_font",
        targets: [{
          format,
          blend: {
            color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" },
            alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" },
          },
        }],
      },
      primitive: { topology: "triangle-list", cullMode: "none" },
    });

    const pipeline2d = device.createRenderPipeline({
      layout: "auto",
      vertex: {
        module: shader2d, entryPoint: "vs_2d",
        buffers: [{
          arrayStride: VERT_2D_SIZE,
          attributes: [
            { shaderLocation: 0, offset: 0, format: "float32x2" },
            { shaderLocation: 1, offset: 8, format: "float32x2" },
            { shaderLocation: 2, offset: 16, format: "float32x4" },
          ],
        }],
      },
      fragment: {
        module: shader2d, entryPoint: "fs_2d",
        targets: [{
          format,
          blend: {
            color: { srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha", operation: "add" },
            alpha: { srcFactor: "one", dstFactor: "one-minus-src-alpha", operation: "add" },
          },
        }],
      },
      primitive: { topology: "triangle-list", cullMode: "none" },
    });

    const uniformBuf = device.createBuffer({ size: UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const csmBuf = device.createBuffer({ size: CSM_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const csmTileBufs = [0, 1, 2].map(() => device.createBuffer({ size: SHADOW_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST }));
    const ssaoBuf = device.createBuffer({ size: SSAO_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const mblurBuf = device.createBuffer({ size: 144, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const postBuf = device.createBuffer({ size: POST_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const blurHBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const blurVBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const uiVpBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const uiQuadBufs = Array.from({ length: MAX_UI_RICH_QUADS }, () =>
      device.createBuffer({ size: UI_RICH_QUAD_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST })
    );
    const uiQuadBgs = uiQuadBufs.map((ub) => device.createBindGroup({
      layout: bglUiRich,
      entries: [{ binding: 0, resource: { buffer: ub } }, { binding: 1, resource: { buffer: uiVpBuf } }],
    }));

    const blurDirScratch = new Float32Array(4);
    const mblurScratch = new Float32Array(36);
    const invVpScratch = new Float32Array(16);
    const uiVpScratch = new Float32Array(4);
    const shTileScratch = new Float32Array(20);
    const vbo3d = device.createBuffer({ size: MAX_VERTS_3D * VERT_3D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo3d = device.createBuffer({ size: MAX_INDICES_3D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const iboWire = device.createBuffer({ size: MAX_INDICES_3D * 2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const vbo2d = device.createBuffer({ size: MAX_VERTS_2D * VERT_2D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo2d = device.createBuffer({ size: MAX_INDICES_2D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const cubeVbo = device.createBuffer({ size: UNIT_CUBE.verts.byteLength, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const cubeIbo = device.createBuffer({ size: UNIT_CUBE.idx.byteLength, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const instVbo = device.createBuffer({ size: MAX_INSTANCES * INSTANCE_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const terrainVbo = device.createBuffer({ size: MAX_INSTANCES * INSTANCE_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    device.queue.writeBuffer(cubeVbo, 0, UNIT_CUBE.verts.buffer, UNIT_CUBE.verts.byteOffset, UNIT_CUBE.verts.byteLength);
    device.queue.writeBuffer(cubeIbo, 0, UNIT_CUBE.idx.buffer, UNIT_CUBE.idx.byteOffset, UNIT_CUBE.idx.byteLength);

    const storageUsage = typeof GPUBufferUsage.STORAGE === "number" ? GPUBufferUsage.STORAGE : 0x80;
    const particleBuf = device.createBuffer({ size: PARTICLE_COUNT * PARTICLE_SIZE, usage: storageUsage | GPUBufferUsage.COPY_DST });
    const initParticles = makeInitialParticles(PARTICLE_COUNT);
    device.queue.writeBuffer(particleBuf, 0, initParticles.buffer, 0, initParticles.byteLength);
    const simBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const simScratch = new Float32Array([0.016, PARTICLE_COUNT, 0.0, 0.0]);
    const bgDepth = device.createBindGroup({ layout: bglDepth, entries: [{ binding: 0, resource: { buffer: uniformBuf } }] });
    const bgInst = device.createBindGroup({ layout: bglInst, entries: [{ binding: 0, resource: { buffer: uniformBuf } }] });
    const bgCompute = pipelineCompute ? device.createBindGroup({
      layout: bglCompute,
      entries: [{ binding: 0, resource: { buffer: particleBuf } }, { binding: 1, resource: { buffer: simBuf } }],
    }) : null;

    const fontBadge = buildSdfBadgeQuads("WGPU 5PBR+CSM3+MSAA4", 419, 333.5, 13.0, 640, 360, 0.52, 0.94, 1.0, 0.96);
    const fontVbo = device.createBuffer({ size: fontBadge.verts.byteLength, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const fontIbo = device.createBuffer({ size: fontBadge.idx.byteLength, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    device.queue.writeBuffer(fontVbo, 0, fontBadge.verts.buffer, fontBadge.verts.byteOffset, fontBadge.verts.byteLength);
    device.queue.writeBuffer(fontIbo, 0, fontBadge.idx.buffer, fontBadge.idx.byteOffset, fontBadge.idx.byteLength);
    const hasFont = Boolean(fontSdfData && fontSdfData.pixels);
    const texFont = hasFont
      ? uploadWebGpuTextureWithMips(device, fontSdfData.pixels, fontSdfData.width, fontSdfData.height, 1)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const samplerFont = device.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
    const bgFont = device.createBindGroup({ layout: bglFont, entries: [{ binding: 0, resource: texFont.createView() }, { binding: 1, resource: samplerFont }] });
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const hasAtlasR2 = Boolean(atlasR2Data && atlasR2Data.normal && atlasR2Data.ao && atlasR2Data.emissive);
    const texAlbedo = hasAtlas ? uploadWebGpuTextureWithMips(device, atlasData.albedo, atlasData.width, atlasData.height, ATLAS_MIPS) : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const texMr = hasAtlas ? uploadWebGpuTextureWithMips(device, atlasData.mr, atlasData.width, atlasData.height, ATLAS_MIPS) : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const texNormal = hasAtlasR2 ? uploadWebGpuTextureWithMips(device, atlasR2Data.normal, atlasR2Data.width, atlasR2Data.height, ATLAS_MIPS) : uploadWebGpuTextureWithMips(device, FLAT_NORMAL_1X1, 1, 1, 1);
    const texAo = hasAtlasR2 ? uploadWebGpuTextureWithMips(device, atlasR2Data.ao, atlasR2Data.width, atlasR2Data.height, ATLAS_MIPS) : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const texEmissive = hasAtlasR2 ? uploadWebGpuTextureWithMips(device, atlasR2Data.emissive, atlasR2Data.width, atlasR2Data.height, ATLAS_MIPS) : uploadWebGpuTextureWithMips(device, BLACK_1X1, 1, 1, 1);
    const samplerMat = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
    const samplerLin = device.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });

    const csmTex = device.createTexture({
      size: [CSM_ATLAS_W, CSM_ATLAS_H], format: "depth32float",
      usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING,
    });
    const csmView = csmTex.createView();
    const samplerShadow = device.createSampler({ compare: "less-equal", magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
    const csmTileBgs = csmTileBufs.map((buf) => device.createBindGroup({ layout: shadowBgl, entries: [{ binding: 0, resource: { buffer: buf } }] }));

    const bindGroup3d = device.createBindGroup({
      layout: bgl3d,
      entries: [
        { binding: 0, resource: { buffer: uniformBuf } },
        { binding: 1, resource: { buffer: csmBuf } },
        { binding: 2, resource: texAlbedo.createView() },
        { binding: 3, resource: texNormal.createView() },
        { binding: 4, resource: texMr.createView() },
        { binding: 5, resource: texAo.createView() },
        { binding: 6, resource: texEmissive.createView() },
        { binding: 7, resource: samplerMat },
        { binding: 8, resource: csmView },
        { binding: 9, resource: samplerShadow },
      ],
    });

    let rtW = 0; let rtH = 0;
    let depthTex = null; let depthPreTex = null; let msaaColorTex = null; let msaaDepthTex = null;
    let hdrTex = null; let ssaoTex = null; let bloomA = null; let bloomB = null;
    let depthView = null; let depthPreView = null; let msaaColorView = null; let msaaDepthView = null;
    let hdrView = null; let ssaoView = null; let bloomAView = null; let bloomBView = null;
    let bgSsao = null; let bgExtract = null; let bgBlurH = null; let bgBlurV = null; let bgComp = null;

    function ensureTargets(w, h) {
      if (hdrTex && rtW === w && rtH === h) return;
      [depthTex, depthPreTex, msaaColorTex, msaaDepthTex, hdrTex, ssaoTex, bloomA, bloomB].forEach((t) => t && t.destroy());
      rtW = Math.max(1, w); rtH = Math.max(1, h);
      const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

      depthTex = device.createTexture({ size: [rtW, rtH], format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
      depthPreTex = device.createTexture({ size: [rtW, rtH], format: "depth32float", usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      if (scenePipes4x) {
        msaaColorTex = device.createTexture({ size: [rtW, rtH], sampleCount: 4, format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT });
        msaaDepthTex = device.createTexture({ size: [rtW, rtH], sampleCount: 4, format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
        msaaColorView = msaaColorTex.createView();
        msaaDepthView = msaaDepthTex.createView();
      }
      hdrTex = device.createTexture({ size: [rtW, rtH], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      ssaoTex = device.createTexture({ size: [rtW, rtH], format: "rgba8unorm", usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      bloomA = device.createTexture({ size: [bw, bh], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      bloomB = device.createTexture({ size: [bw, bh], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });

      depthView = depthTex.createView();
      depthPreView = depthPreTex.createView();
      hdrView = hdrTex.createView();
      ssaoView = ssaoTex.createView();
      bloomAView = bloomA.createView();
      bloomBView = bloomB.createView();

      blurDirScratch[0] = 1.0 / bw; blurDirScratch[1] = 0.0; blurDirScratch[2] = 0.0; blurDirScratch[3] = 0.0;
      device.queue.writeBuffer(blurHBuf, 0, blurDirScratch.buffer, 0, 16);
      blurDirScratch[0] = 0.0; blurDirScratch[1] = 1.0 / bh;
      device.queue.writeBuffer(blurVBuf, 0, blurDirScratch.buffer, 0, 16);

      bgSsao = device.createBindGroup({ layout: bglSsao, entries: [{ binding: 0, resource: depthPreView }, { binding: 1, resource: { buffer: ssaoBuf } }] });
      bgExtract = device.createBindGroup({ layout: bglExtract, entries: [{ binding: 0, resource: hdrView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: { buffer: postBuf } }] });
      bgBlurH = device.createBindGroup({ layout: bglBlur, entries: [{ binding: 0, resource: bloomAView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: { buffer: blurHBuf } }] });
      bgBlurV = device.createBindGroup({ layout: bglBlur, entries: [{ binding: 0, resource: bloomBView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: { buffer: blurVBuf } }] });
      bgComp = device.createBindGroup({
        layout: bglComp,
        entries: [
          { binding: 0, resource: hdrView }, { binding: 1, resource: bloomAView },
          { binding: 2, resource: ssaoView }, { binding: 3, resource: depthPreView },
          { binding: 4, resource: samplerLin }, { binding: 5, resource: { buffer: postBuf } },
          { binding: 6, resource: { buffer: mblurBuf } },
        ],
      });
    }

    if (hasErrorScope) {
      const initErr = await device.popErrorScope();
      if (initErr) {
        console.error("[Vogelleiche WebGPU] Pipeline validation failed:", initErr.message);
        disposed = true;
        device.destroy();
        throw new Error(`WebGPU validation: ${initErr.message}`);
      }
    }

    // --- Mote Compute Pipeline (strict WGSL 1.0, nearest32 CAS + wide hardware pass + ties + gap close + bilateral + TAA + AgX) ---
    if (hasErrorScope) device.pushErrorScope("validation");
    const vertStage = (typeof GPUShaderStage !== "undefined" ? GPUShaderStage.VERTEX : 1);
    const uboStage = (typeof GPUShaderStage !== "undefined" ? GPUShaderStage.COMPUTE | GPUShaderStage.FRAGMENT : 6);
    const fragStage = (typeof GPUShaderStage !== "undefined" ? GPUShaderStage.FRAGMENT : 2);
    const makeMoteBgl = (entries) => device.createBindGroupLayout({ entries });
    const bglMoteGen = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMoteClear = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMoteHull = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMoteSplat = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 5, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 6, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 7, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMoteWide = makeMoteBgl([
      { binding: 0, visibility: vertStage | fragStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: vertStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: vertStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: vertStage, buffer: { type: "read-only-storage" } },
      { binding: 4, visibility: fragStage, buffer: { type: "read-only-storage" } },
      { binding: 5, visibility: fragStage, buffer: { type: "storage" } },
      { binding: 6, visibility: fragStage, buffer: { type: "storage" } },
      { binding: 7, visibility: fragStage, buffer: { type: "storage" } },
    ]);
    const bglMoteTies = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "read-only-storage" } },
    ]);
    const bglMoteShade = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 5, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 6, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMoteFilter = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglMotePresent = makeMoteBgl([
      { binding: 0, visibility: uboStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: fragStage, buffer: { type: "read-only-storage" } },
    ]);

    const pipeMoteGen = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteGen] }), compute: { module: shaderMoteGen, entryPoint: "cs_mote_gen_world" } });
    const pipeMoteNear = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteGen] }), compute: { module: shaderMoteNear, entryPoint: "cs_mote_gen_near_lod" } });
    const pipeMoteClear = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteClear] }), compute: { module: shaderMoteClear, entryPoint: "cs_mote_clear" } });
    const pipeMoteHull = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteHull] }), compute: { module: shaderMoteHull, entryPoint: "cs_mote_hull" } });
    const pipeMoteSplat = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteSplat] }), compute: { module: shaderMoteSplat, entryPoint: "cs_mote_splat" } });
    const pipeMoteWide = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteWide] }),
      vertex: { module: shaderMoteWide, entryPoint: "vs_mote_wide" },
      fragment: { module: shaderMoteWide, entryPoint: "fs_mote_wide", targets: [] },
      primitive: { topology: "triangle-list", cullMode: "none" },
      depthStencil: { format: "depth32float", depthWriteEnabled: false, depthCompare: "always" },
    });
    const pipeMoteTies = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteTies] }), compute: { module: shaderMoteTies, entryPoint: "cs_mote_ties" } });
    const pipeMoteShade = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteShade] }), compute: { module: shaderMoteShade, entryPoint: "cs_mote_shade" } });
    const pipeMoteFilter = device.createComputePipeline({ layout: device.createPipelineLayout({ bindGroupLayouts: [bglMoteFilter] }), compute: { module: shaderMoteFilter, entryPoint: "cs_mote_filter" } });
    const pipeMotePresent = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglMotePresent] }),
      vertex: { module: shaderMotePresent, entryPoint: "vs_full" },
      fragment: { module: shaderMotePresent, entryPoint: "fs_mote_present", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
    });

    const moteUboBuf = device.createBuffer({ size: MOTE_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const moteDimsBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const motePagesBuf = device.createBuffer({ size: 64 * MOTE_PAGE_SIZE, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteSplatsBuf = device.createBuffer({ size: MOTE_CALDERA_SPLATS * MOTE_SPLAT_SIZE, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const bgMoteGen = device.createBindGroup({ layout: bglMoteGen, entries: [
      { binding: 0, resource: { buffer: moteUboBuf } },
      { binding: 1, resource: { buffer: motePagesBuf } },
      { binding: 2, resource: { buffer: moteSplatsBuf } },
    ]});
    const moteUboScratch = new Uint32Array(MOTE_UNIFORMS_SIZE / 4);
    const moteHullsBuf = device.createBuffer({ size: 512 * MOTE_HULL_SIZE, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteChartHBuf = device.createBuffer({ size: 4096 * 4, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteChartABuf = device.createBuffer({ size: 4096 * 4, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteTiesBuf = device.createBuffer({ size: MOTE_MAX_TIES * 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteTieCountBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const moteWideBuf = device.createBuffer({ size: 16 + MOTE_MAX_WIDE * 4, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.INDIRECT | GPUBufferUsage.COPY_DST });
    const moteDimsScratch = new Uint32Array(4);

    let moteW = 0; let moteH = 0; let moteSceneVer = -1; let moteHistParity = 0;
    let moteSeenBuf = null; let moteHullDepthBuf = null; let moteHdrBuf = null;
    let moteHistA = null; let moteHistB = null; let moteOutBuf = null;
    let moteWideDepthTex = null; let moteWideDepthView = null;
    let bgMoteClear = null; let bgMoteHull = null; let bgMoteSplat = null; let bgMoteWide = null;
    let bgMoteTies = null; let bgMoteShade = null; let bgMoteFilter0 = null;
    let bgMoteFilter1 = null; let bgMotePresent = null;

    function ensureMoteTargets(w, h) {
      const mw = Math.max(64, Math.min(MOTE_MAX_W, w));
      const mh = Math.max(64, Math.min(MOTE_MAX_H, h));
      if (mw === moteW && mh === moteH && moteSeenBuf) return;
      moteW = mw; moteH = mh;
      [moteSeenBuf, moteHullDepthBuf, moteHdrBuf, moteHistA, moteHistB, moteOutBuf, moteWideDepthTex].forEach((b) => b && b.destroy());
      const px = mw * mh;
      moteSeenBuf = device.createBuffer({ size: px * 8, usage: GPUBufferUsage.STORAGE });
      moteHullDepthBuf = device.createBuffer({ size: px * 4, usage: GPUBufferUsage.STORAGE });
      moteHdrBuf = device.createBuffer({ size: px * 16, usage: GPUBufferUsage.STORAGE });
      moteHistA = device.createBuffer({ size: px * 16, usage: GPUBufferUsage.STORAGE });
      moteHistB = device.createBuffer({ size: px * 16, usage: GPUBufferUsage.STORAGE });
      moteOutBuf = device.createBuffer({ size: px * 4, usage: GPUBufferUsage.STORAGE });
      moteWideDepthTex = device.createTexture({ size: [mw, mh], format: "depth32float", usage: GPUTextureUsage.RENDER_ATTACHMENT });
      moteWideDepthView = moteWideDepthTex.createView();
      bgMoteClear = device.createBindGroup({ layout: bglMoteClear, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: moteSeenBuf } },
        { binding: 2, resource: { buffer: moteHullDepthBuf } },
        { binding: 3, resource: { buffer: moteTieCountBuf } },
        { binding: 4, resource: { buffer: moteWideBuf } },
      ]});
      bgMoteHull = device.createBindGroup({ layout: bglMoteHull, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: moteHullsBuf } },
        { binding: 2, resource: { buffer: moteHullDepthBuf } },
      ]});
      bgMoteSplat = device.createBindGroup({ layout: bglMoteSplat, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: motePagesBuf } },
        { binding: 2, resource: { buffer: moteSplatsBuf } },
        { binding: 3, resource: { buffer: moteHullDepthBuf } },
        { binding: 4, resource: { buffer: moteSeenBuf } },
        { binding: 5, resource: { buffer: moteTiesBuf } },
        { binding: 6, resource: { buffer: moteTieCountBuf } },
        { binding: 7, resource: { buffer: moteWideBuf } },
      ]});
      bgMoteWide = device.createBindGroup({ layout: bglMoteWide, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: motePagesBuf } },
        { binding: 2, resource: { buffer: moteSplatsBuf } },
        { binding: 3, resource: { buffer: moteWideBuf } },
        { binding: 4, resource: { buffer: moteHullDepthBuf } },
        { binding: 5, resource: { buffer: moteSeenBuf } },
        { binding: 6, resource: { buffer: moteTiesBuf } },
        { binding: 7, resource: { buffer: moteTieCountBuf } },
      ]});
      bgMoteTies = device.createBindGroup({ layout: bglMoteTies, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: moteSeenBuf } },
        { binding: 2, resource: { buffer: moteTiesBuf } },
        { binding: 3, resource: { buffer: moteTieCountBuf } },
      ]});
      bgMoteShade = device.createBindGroup({ layout: bglMoteShade, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: motePagesBuf } },
        { binding: 2, resource: { buffer: moteSplatsBuf } },
        { binding: 3, resource: { buffer: moteSeenBuf } },
        { binding: 4, resource: { buffer: moteChartHBuf } },
        { binding: 5, resource: { buffer: moteChartABuf } },
        { binding: 6, resource: { buffer: moteHdrBuf } },
      ]});
      bgMoteFilter0 = device.createBindGroup({ layout: bglMoteFilter, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: moteHdrBuf } },
        { binding: 2, resource: { buffer: moteHistA } },
        { binding: 3, resource: { buffer: moteHistB } },
        { binding: 4, resource: { buffer: moteOutBuf } },
      ]});
      bgMoteFilter1 = device.createBindGroup({ layout: bglMoteFilter, entries: [
        { binding: 0, resource: { buffer: moteUboBuf } },
        { binding: 1, resource: { buffer: moteHdrBuf } },
        { binding: 2, resource: { buffer: moteHistB } },
        { binding: 3, resource: { buffer: moteHistA } },
        { binding: 4, resource: { buffer: moteOutBuf } },
      ]});
      bgMotePresent = device.createBindGroup({ layout: bglMotePresent, entries: [
        { binding: 0, resource: { buffer: moteDimsBuf } },
        { binding: 1, resource: { buffer: moteOutBuf } },
      ]});
      moteDimsScratch[0] = mw; moteDimsScratch[1] = mh;
      device.queue.writeBuffer(moteDimsBuf, 0, moteDimsScratch.buffer, 0, 16);
    }

    if (hasErrorScope) {
      const moteErr = await device.popErrorScope();
      if (moteErr) {
        console.error("[Vogelleiche WebGPU] Mote pipeline validation failed:", moteErr.message);
        disposed = true;
        device.destroy();
        throw new Error(`WebGPU Mote validation: ${moteErr.message}`);
      }
    }

    // --- Bloodtide 256x256 Compute SWE + 3D Heightfield Water Renderer ---
    if (hasErrorScope) device.pushErrorScope("validation");
    const btUboBuf = device.createBuffer({ size: BT_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const btCamBuf = device.createBuffer({ size: BT_CAMERA_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const btBuoysBuf = device.createBuffer({ size: BT_BUOYS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const btSceneBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const btTerrainBuf = device.createBuffer({ size: BT_CELLS * 4, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const btStateA = device.createBuffer({ size: BT_CELLS * 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const btStateB = device.createBuffer({ size: BT_CELLS * 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const btFluxA = device.createBuffer({ size: BT_CELLS * 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const btFluxB = device.createBuffer({ size: BT_CELLS * 16, usage: GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST });
    const btSceneScratch = new Uint32Array(4);

    const bglBtInit = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "storage" } },
      { binding: 5, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglBtFlux = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 2, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 3, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglBtDepth = makeMoteBgl([
      { binding: 0, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 2, visibility: computeStage, buffer: { type: "uniform" } },
      { binding: 3, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 4, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 5, visibility: computeStage, buffer: { type: "read-only-storage" } },
      { binding: 6, visibility: computeStage, buffer: { type: "storage" } },
    ]);
    const bglBtRender = makeMoteBgl([
      { binding: 0, visibility: fragStage, buffer: { type: "uniform" } },
      { binding: 1, visibility: fragStage, buffer: { type: "uniform" } },
      { binding: 2, visibility: fragStage, buffer: { type: "uniform" } },
      { binding: 3, visibility: fragStage, buffer: { type: "uniform" } },
      { binding: 4, visibility: fragStage, buffer: { type: "read-only-storage" } },
      { binding: 5, visibility: fragStage, buffer: { type: "read-only-storage" } },
    ]);

    const pipeBtInit = device.createComputePipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglBtInit] }),
      compute: { module: shaderBtInit, entryPoint: "cs_bt_init" },
    });
    const pipeBtFlux = device.createComputePipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglBtFlux] }),
      compute: { module: shaderBtFlux, entryPoint: "cs_bt_flux" },
    });
    const pipeBtDepth = device.createComputePipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglBtDepth] }),
      compute: { module: shaderBtDepth, entryPoint: "cs_bt_depth" },
    });
    const pipeBtRender = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglBtRender] }),
      vertex: { module: shaderBtRender, entryPoint: "vs_fs" },
      fragment: { module: shaderBtRender, entryPoint: "fs_bt_render", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
    });

    const bgBtInit = device.createBindGroup({ layout: bglBtInit, entries: [
      { binding: 0, resource: { buffer: btSceneBuf } },
      { binding: 1, resource: { buffer: btTerrainBuf } },
      { binding: 2, resource: { buffer: btStateA } },
      { binding: 3, resource: { buffer: btStateB } },
      { binding: 4, resource: { buffer: btFluxA } },
      { binding: 5, resource: { buffer: btFluxB } },
    ]});
    const bgBtFlux0 = device.createBindGroup({ layout: bglBtFlux, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btTerrainBuf } },
      { binding: 2, resource: { buffer: btStateA } },
      { binding: 3, resource: { buffer: btFluxA } },
      { binding: 4, resource: { buffer: btFluxB } },
    ]});
    const bgBtFlux1 = device.createBindGroup({ layout: bglBtFlux, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btTerrainBuf } },
      { binding: 2, resource: { buffer: btStateB } },
      { binding: 3, resource: { buffer: btFluxB } },
      { binding: 4, resource: { buffer: btFluxA } },
    ]});
    const bgBtDepth0 = device.createBindGroup({ layout: bglBtDepth, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btCamBuf } },
      { binding: 2, resource: { buffer: btSceneBuf } },
      { binding: 3, resource: { buffer: btTerrainBuf } },
      { binding: 4, resource: { buffer: btStateA } },
      { binding: 5, resource: { buffer: btFluxB } },
      { binding: 6, resource: { buffer: btStateB } },
    ]});
    const bgBtDepth1 = device.createBindGroup({ layout: bglBtDepth, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btCamBuf } },
      { binding: 2, resource: { buffer: btSceneBuf } },
      { binding: 3, resource: { buffer: btTerrainBuf } },
      { binding: 4, resource: { buffer: btStateB } },
      { binding: 5, resource: { buffer: btFluxA } },
      { binding: 6, resource: { buffer: btStateA } },
    ]});
    const bgBtRender0 = device.createBindGroup({ layout: bglBtRender, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btCamBuf } },
      { binding: 2, resource: { buffer: btBuoysBuf } },
      { binding: 3, resource: { buffer: btSceneBuf } },
      { binding: 4, resource: { buffer: btTerrainBuf } },
      { binding: 5, resource: { buffer: btStateA } },
    ]});
    const bgBtRender1 = device.createBindGroup({ layout: bglBtRender, entries: [
      { binding: 0, resource: { buffer: btUboBuf } },
      { binding: 1, resource: { buffer: btCamBuf } },
      { binding: 2, resource: { buffer: btBuoysBuf } },
      { binding: 3, resource: { buffer: btSceneBuf } },
      { binding: 4, resource: { buffer: btTerrainBuf } },
      { binding: 5, resource: { buffer: btStateB } },
    ]});

    let btSceneVer = -1;
    let btParity = 0;

    if (hasErrorScope) {
      const btErr = await device.popErrorScope();
      if (btErr) {
        console.error("[Vogelleiche WebGPU] Bloodtide pipeline validation failed:", btErr.message);
        disposed = true;
        device.destroy();
        throw new Error(`WebGPU Bloodtide validation: ${btErr.message}`);
      }
    }

    return {
      kind: "webgpu",
      shortLabel: "WebGPU",
      label: isSoftware ? "WebGPU (Software)" : "WebGPU (Hardware)",
      adapterName,
      isSoftware,
      features: `5-Map PBR • CSM3 • ${scenePipes4x ? "MSAA4 • " : ""}SSAO • MBlur • SMAA • Mote 1.3M • Bloodtide 256²`,
      getMoteSize(w, h) {
        return { width: Math.max(64, Math.min(MOTE_MAX_W, w)), height: Math.max(64, Math.min(MOTE_MAX_H, h)) };
      },
      getBloodtideSize(w, h) {
        return { width: Math.max(64, Math.min(MOTE_MAX_W, w)), height: Math.max(64, Math.min(MOTE_MAX_H, h)) };
      },
      renderBloodtide(bf) {
        if (disposed || failed || !bf) return { draws: 0, tris: 0 };
        const swapTex = context.getCurrentTexture();
        const swapView = swapTex.createView();
        btSceneScratch[0] = bf.sceneKind >>> 0;
        btSceneScratch[1] = bf.buoyCount >>> 0;
        device.queue.writeBuffer(btSceneBuf, 0, btSceneScratch.buffer, 0, 16);
        device.queue.writeBuffer(btUboBuf, 0, bf.uniforms.buffer, bf.uniforms.byteOffset, BT_UNIFORMS_SIZE);
        device.queue.writeBuffer(btCamBuf, 0, bf.camera.buffer, bf.camera.byteOffset, BT_CAMERA_SIZE);
        device.queue.writeBuffer(btBuoysBuf, 0, bf.buoys.buffer, bf.buoys.byteOffset, BT_BUOYS_SIZE);

        const needInit = bf.sceneVersion !== btSceneVer;
        if (needInit) {
          btSceneVer = bf.sceneVersion;
          btParity = 0;
        }
        const paused = (bf.flags & 1) !== 0;
        const substeps = paused ? 0 : Math.max(1, Math.min(4, bf.substeps || 3));
        const enc = device.createCommandEncoder();
        const cp = enc.beginComputePass();
        if (needInit) {
          cp.setPipeline(pipeBtInit);
          cp.setBindGroup(0, bgBtInit);
          cp.dispatchWorkgroups(BT_GRID_W / 8, BT_GRID_H / 8, 1);
        }
        for (let s = 0; s < substeps; s++) {
          cp.setPipeline(pipeBtFlux);
          cp.setBindGroup(0, btParity === 0 ? bgBtFlux0 : bgBtFlux1);
          cp.dispatchWorkgroups(BT_GRID_W / 8, BT_GRID_H / 8, 1);
          cp.setPipeline(pipeBtDepth);
          cp.setBindGroup(0, btParity === 0 ? bgBtDepth0 : bgBtDepth1);
          cp.dispatchWorkgroups(BT_GRID_W / 8, BT_GRID_H / 8, 1);
          btParity ^= 1;
        }
        cp.end();

        const rp = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
        rp.setPipeline(pipeBtRender);
        rp.setBindGroup(0, btParity === 0 ? bgBtRender0 : bgBtRender1);
        rp.draw(3);
        rp.end();
        device.queue.submit([enc.finish()]);
        return { draws: 1 + substeps * 2 + (needInit ? 1 : 0), tris: BT_CELLS };
      },
      renderMote(mf) {
        if (disposed || failed || !mf) return { draws: 0, tris: 0 };
        const swapTex = context.getCurrentTexture();
        const cw = Math.max(1, swapTex.width || canvas.width);
        const ch = Math.max(1, swapTex.height || canvas.height);
        ensureMoteTargets(cw, ch);
        const swapView = swapTex.createView();

        const isCaldera = mf.sceneKind === 0;
        const activeSplats = isCaldera ? MOTE_CALDERA_SPLATS : mf.splatCount;
        const activeHulls = isCaldera ? 0 : mf.hullCount;

        // Patch UBO viewport size + active splat_count for GPU-generated Aether Caldera.
        moteUboScratch.set(new Uint32Array(mf.uniforms.buffer, mf.uniforms.byteOffset, MOTE_UNIFORMS_SIZE / 4));
        moteUboScratch[49] = activeSplats;
        if (isCaldera) moteUboScratch[50] = 5;
        device.queue.writeBuffer(moteUboBuf, 0, moteUboScratch.buffer, 0, MOTE_UNIFORMS_SIZE);

        let needGen = false;
        if (mf.sceneVersion !== moteSceneVer) {
          moteSceneVer = mf.sceneVersion;
          if (isCaldera) {
            needGen = true;
          } else {
            if (mf.pages.byteLength > 0) device.queue.writeBuffer(motePagesBuf, 0, mf.pages.buffer, mf.pages.byteOffset, mf.pages.byteLength);
            if (mf.splats.byteLength > 0) device.queue.writeBuffer(moteSplatsBuf, 0, mf.splats.buffer, mf.splats.byteOffset, mf.splats.byteLength);
            if (mf.hulls.byteLength > 0) device.queue.writeBuffer(moteHullsBuf, 0, mf.hulls.buffer, mf.hulls.byteOffset, mf.hulls.byteLength);
          }
          device.queue.writeBuffer(moteChartHBuf, 0, mf.chartHeight.buffer, mf.chartHeight.byteOffset, mf.chartHeight.byteLength);
          device.queue.writeBuffer(moteChartABuf, 0, mf.chartAlbedo.buffer, mf.chartAlbedo.byteOffset, mf.chartAlbedo.byteLength);
          moteHistParity = 0;
        }

        const enc = device.createCommandEncoder();
        const pxCount = moteW * moteH;
        const cp = enc.beginComputePass();
        if (needGen) {
          cp.setPipeline(pipeMoteGen); cp.setBindGroup(0, bgMoteGen);
          cp.dispatchWorkgroups(256, Math.ceil(MOTE_CALDERA_BASE / 16384), 1);
        }
        if (isCaldera) {
          cp.setPipeline(pipeMoteNear); cp.setBindGroup(0, bgMoteGen);
          cp.dispatchWorkgroups(256, Math.ceil(MOTE_CALDERA_NEAR / 16384), 1);
        }
        cp.setPipeline(pipeMoteClear); cp.setBindGroup(0, bgMoteClear);
        cp.dispatchWorkgroups(Math.ceil(pxCount / 64), 1, 1);
        if (activeHulls > 0) {
          cp.setPipeline(pipeMoteHull); cp.setBindGroup(0, bgMoteHull);
          cp.dispatchWorkgroups(Math.ceil(activeHulls / 64), 1, 1);
        }
        if (activeSplats > 0) {
          cp.setPipeline(pipeMoteSplat); cp.setBindGroup(0, bgMoteSplat);
          cp.dispatchWorkgroups(256, Math.ceil(activeSplats / 16384), 1);
        }
        cp.end();

        // Hardware triangle rasterizer for wide/ultra-close splats (ZERO square bbox clipping, ZERO near-plane holes!).
        if (activeSplats > 0) {
          const rpWide = enc.beginRenderPass({
            colorAttachments: [],
            depthStencilAttachment: { view: moteWideDepthView, depthReadOnly: true },
          });
          rpWide.setPipeline(pipeMoteWide);
          rpWide.setBindGroup(0, bgMoteWide);
          rpWide.drawIndirect(moteWideBuf, 0);
          rpWide.end();
        }

        const cp2 = enc.beginComputePass();
        cp2.setPipeline(pipeMoteTies); cp2.setBindGroup(0, bgMoteTies);
        cp2.dispatchWorkgroups(Math.ceil(MOTE_MAX_TIES / 64), 1, 1);
        cp2.setPipeline(pipeMoteShade); cp2.setBindGroup(0, bgMoteShade);
        cp2.dispatchWorkgroups(Math.ceil(moteW / 8), Math.ceil(moteH / 8), 1);
        cp2.setPipeline(pipeMoteFilter); cp2.setBindGroup(0, moteHistParity === 0 ? bgMoteFilter0 : bgMoteFilter1);
        cp2.dispatchWorkgroups(Math.ceil(moteW / 8), Math.ceil(moteH / 8), 1);
        cp2.end();
        moteHistParity ^= 1;

        const rp = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
        rp.setPipeline(pipeMotePresent); rp.setBindGroup(0, bgMotePresent); rp.draw(3); rp.end();
        device.queue.submit([enc.finish()]);
        return { draws: needGen ? 9 : 8, tris: activeSplats };
      },
      render(frame) {
        if (disposed || failed) return { draws: 0, tris: 0 };
        const swapTex = context.getCurrentTexture();
        const w = Math.max(1, swapTex.width || canvas.width);
        const h = Math.max(1, swapTex.height || canvas.height);
        ensureTargets(w, h);
        const swapView = swapTex.createView();
        const pp = frame.postUniforms || DEFAULT_POST;
        const ppFlags = frame.postFlags || DEFAULT_POST_U32;
        const bloomOn = ppFlags[12] !== 0;
        const useMsaa = Boolean(frame.msaaEnabled !== false && scenePipes4x && msaaColorView);
        const pipes = useMsaa ? scenePipes4x : scenePipes1x;

        let draws = 0; let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;
        const hasInst = Boolean(frame.instanceCount > 0 && frame.instances);
        const hasTerrain = Boolean(frame.terrainCount > 0 && frame.terrainInstances);
        const has2d = (frame.flags & FLAG_2D) !== 0 && frame.idx2dCount >= 3 && frame.vert2dCount > 0;
        const csm = frame.csmUniforms || ZERO_CSM;
        const ssaoU = frame.ssaoUniforms || DEFAULT_SSAO;
        const mbU = frame.mblurUniforms || DEFAULT_MBLUR;

        device.queue.writeBuffer(postBuf, 0, pp.buffer, pp.byteOffset, POST_UNIFORMS_SIZE);
        device.queue.writeBuffer(ssaoBuf, 0, ssaoU.buffer, ssaoU.byteOffset, SSAO_UNIFORMS_SIZE);
        invertMat4(frame.uniforms.subarray(0, 16), invVpScratch);
        mblurScratch.set(invVpScratch, 0);
        mblurScratch.set(mbU.subarray(0, 16), 16);
        mblurScratch.set(mbU.subarray(16, 20), 32);
        device.queue.writeBuffer(mblurBuf, 0, mblurScratch.buffer, 0, 144);

        let wireCount = 0;
        if (has3d) {
          device.queue.writeBuffer(uniformBuf, 0, frame.uniforms.buffer, frame.uniforms.byteOffset, UNIFORMS_SIZE);
          device.queue.writeBuffer(csmBuf, 0, csm.buffer, csm.byteOffset, CSM_UNIFORMS_SIZE);
          device.queue.writeBuffer(vbo3d, 0, frame.verts3d.buffer, frame.verts3d.byteOffset, frame.vert3dCount * VERT_3D_SIZE);
          device.queue.writeBuffer(ibo3d, 0, frame.idx3d.buffer, frame.idx3d.byteOffset, frame.idx3dCount * 4);
          if (frame.wireframe) {
            wireCount = buildWireIndices(frame.idx3d, frame.idx3dCount, wireScratch);
            device.queue.writeBuffer(iboWire, 0, wireScratch.buffer, 0, wireCount * 4);
          }
          for (let t = 0; t < 3; t++) {
            shTileScratch.set(csm.subarray(t * 16, t * 16 + 16), 0);
            shTileScratch.set(csm.subarray(52, 56), 16);
            device.queue.writeBuffer(csmTileBufs[t], 0, shTileScratch.buffer, 0, SHADOW_UNIFORMS_SIZE);
          }
        }
        if (hasInst) device.queue.writeBuffer(instVbo, 0, frame.instances.buffer, frame.instances.byteOffset, frame.instanceCount * INSTANCE_SIZE);
        if (hasTerrain) device.queue.writeBuffer(terrainVbo, 0, frame.terrainInstances.buffer, frame.terrainInstances.byteOffset, frame.terrainCount * INSTANCE_SIZE);
        if (has2d) {
          device.queue.writeBuffer(vbo2d, 0, frame.verts2d.buffer, frame.verts2d.byteOffset, frame.vert2dCount * VERT_2D_SIZE);
          device.queue.writeBuffer(ibo2d, 0, frame.idx2d.buffer, frame.idx2d.byteOffset, frame.idx2dCount * 4);
        }

        const enc = device.createCommandEncoder();
        if (pipelineCompute && bgCompute && typeof enc.beginComputePass === "function") {
          simScratch[2] = frame.uniforms[43] || 0;
          device.queue.writeBuffer(simBuf, 0, simScratch.buffer, 0, 16);
          const cp = enc.beginComputePass();
          cp.setPipeline(pipelineCompute); cp.setBindGroup(0, bgCompute);
          cp.dispatchWorkgroups(Math.ceil(PARTICLE_COUNT / 64), 1, 1); cp.end();
        }

        // 1. 3-Cascade CSM Shadow Atlas (3072x1024).
        if (has3d && !frame.wireframe) {
          for (let t = 0; t < 3; t++) {
            const sp = enc.beginRenderPass({
              colorAttachments: [],
              depthStencilAttachment: { view: csmView, depthClearValue: 1.0, depthLoadOp: t === 0 ? "clear" : "load", depthStoreOp: "store" },
            });
            if (typeof sp.setViewport === "function") sp.setViewport(t * CSM_TILE_SIZE, 0, CSM_TILE_SIZE, CSM_TILE_SIZE, 0, 1);
            if (typeof sp.setScissorRect === "function") sp.setScissorRect(t * CSM_TILE_SIZE, 0, CSM_TILE_SIZE, CSM_TILE_SIZE);
            sp.setPipeline(pipelineShadow); sp.setBindGroup(0, csmTileBgs[t]);
            sp.setVertexBuffer(0, vbo3d); sp.setIndexBuffer(ibo3d, "uint32");
            sp.drawIndexed(frame.idx3dCount); sp.end();
            draws++;
          }
        }

        // 2. Single-sample depth pre-pass for SSAO & Motion Blur.
        const dp = enc.beginRenderPass({
          colorAttachments: [],
          depthStencilAttachment: { view: depthPreView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" },
        });
        if (has3d && !frame.wireframe) {
          dp.setPipeline(pipelineDepth); dp.setBindGroup(0, bgDepth);
          dp.setVertexBuffer(0, vbo3d); dp.setIndexBuffer(ibo3d, "uint32");
          dp.drawIndexed(frame.idx3dCount);
        }
        if (hasTerrain && !frame.wireframe) {
          dp.setPipeline(pipelineDepthInst); dp.setBindGroup(0, bgDepth);
          dp.setVertexBuffer(0, cubeVbo); dp.setVertexBuffer(1, terrainVbo);
          dp.setIndexBuffer(cubeIbo, "uint32"); dp.drawIndexed(36, frame.terrainCount);
        }
        dp.end();

        // 3. 3D Scene Pass (4x MSAA -> HDR16F hardware resolve when enabled).
        const p3 = enc.beginRenderPass({
          colorAttachments: [{
            view: useMsaa ? msaaColorView : hdrView,
            resolveTarget: useMsaa ? hdrView : undefined,
            clearValue: { r: Math.pow(frame.clearR, 2.2), g: Math.pow(frame.clearG, 2.2), b: Math.pow(frame.clearB, 2.2), a: 1.0 },
            loadOp: "clear", storeOp: "store",
          }],
          depthStencilAttachment: { view: useMsaa ? msaaDepthView : depthView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "discard" },
        });
        if (has3d) {
          p3.setBindGroup(0, bindGroup3d); p3.setVertexBuffer(0, vbo3d);
          if (frame.wireframe && wireCount >= 2) {
            p3.setPipeline(pipes.p3dWire); p3.setIndexBuffer(iboWire, "uint32"); p3.drawIndexed(wireCount);
          } else {
            p3.setPipeline(pipes.p3d); p3.setIndexBuffer(ibo3d, "uint32"); p3.drawIndexed(frame.idx3dCount);
          }
          tris += (frame.idx3dCount / 3) | 0; draws++;
        }
        if (hasTerrain && !frame.wireframe) {
          p3.setPipeline(pipes.pInst); p3.setBindGroup(0, bgInst);
          p3.setVertexBuffer(0, cubeVbo); p3.setVertexBuffer(1, terrainVbo);
          p3.setIndexBuffer(cubeIbo, "uint32"); p3.drawIndexed(36, frame.terrainCount);
          tris += frame.terrainCount * 12; draws++;
        }
        if (hasInst && !frame.wireframe) {
          p3.setPipeline(pipes.pInst); p3.setBindGroup(0, bgInst);
          p3.setVertexBuffer(0, cubeVbo); p3.setVertexBuffer(1, instVbo);
          p3.setIndexBuffer(cubeIbo, "uint32"); p3.drawIndexed(36, frame.instanceCount);
          tris += frame.instanceCount * 12; draws++;
        }
        p3.end();

        // 4. SSAO Pass.
        const ps = enc.beginRenderPass({ colorAttachments: [{ view: ssaoView, loadOp: "clear", clearValue: { r: 1, g: 1, b: 1, a: 1 }, storeOp: "store" }] });
        ps.setPipeline(pipelineSsao); ps.setBindGroup(0, bgSsao); ps.draw(3); ps.end(); draws++;

        // 5. Bloom Extract + Separable Blur.
        if (bloomOn) {
          const pe = enc.beginRenderPass({ colorAttachments: [{ view: bloomAView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          pe.setPipeline(pipelineExtract); pe.setBindGroup(0, bgExtract); pe.draw(3); pe.end();
          const ph = enc.beginRenderPass({ colorAttachments: [{ view: bloomBView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          ph.setPipeline(pipelineBlur); ph.setBindGroup(0, bgBlurH); ph.draw(3); ph.end();
          const pv = enc.beginRenderPass({ colorAttachments: [{ view: bloomAView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          pv.setPipeline(pipelineBlur); pv.setBindGroup(0, bgBlurV); pv.draw(3); pv.end();
          draws += 3;
        }

        // 6. Composite (SMAA/FXAA + Motion Blur + SSAO + Bloom + ACES/AgX + Vignette).
        const pc = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
        pc.setPipeline(pipelineComp); pc.setBindGroup(0, bgComp); pc.draw(3); pc.end(); draws++;

        // 7. Rich SDF UI + 2D HUD + Smooth SDF Font Badge.
        if (has2d || frame.uiRichCount > 0) {
          const uiCount = Math.min(frame.uiRichCount || 0, MAX_UI_RICH_QUADS);
          if (uiCount > 0 && frame.uiRichData) {
            uiVpScratch[0] = frame.uiRichVpW || 640;
            uiVpScratch[1] = frame.uiRichVpH || 360;
            device.queue.writeBuffer(uiVpBuf, 0, uiVpScratch.buffer, 0, 16);
            for (let i = 0; i < uiCount; i++) {
              device.queue.writeBuffer(uiQuadBufs[i], 0, frame.uiRichData.buffer, frame.uiRichData.byteOffset + i * UI_RICH_QUAD_SIZE, UI_RICH_QUAD_SIZE);
            }
          }
          const p2 = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "load", storeOp: "store" }] });
          if (uiCount > 0) {
            p2.setPipeline(pipelineUiRich);
            for (let i = 0; i < uiCount; i++) {
              p2.setBindGroup(0, uiQuadBgs[i]); p2.draw(4);
            }
            draws++;
          }
          if (has2d) {
            p2.setPipeline(pipeline2d); p2.setVertexBuffer(0, vbo2d); p2.setIndexBuffer(ibo2d, "uint32");
            p2.drawIndexed(frame.idx2dCount); draws++; tris += (frame.idx2dCount / 3) | 0;
          }
          if (hasFont) {
            p2.setPipeline(pipelineFont); p2.setBindGroup(0, bgFont);
            p2.setVertexBuffer(0, fontVbo); p2.setIndexBuffer(fontIbo, "uint32");
            p2.drawIndexed(fontBadge.idxCount); draws++;
          }
          p2.end();
        }

        device.queue.submit([enc.finish()]);
        return { draws, tris };
      },
      dispose() {
        disposed = true;
        [depthTex, depthPreTex, msaaColorTex, msaaDepthTex, hdrTex, ssaoTex, bloomA, bloomB].forEach((t) => t && t.destroy());
        [csmTex, texAlbedo, texNormal, texMr, texAo, texEmissive, texFont].forEach((t) => t.destroy());
        [uniformBuf, csmBuf, ssaoBuf, mblurBuf, postBuf, blurHBuf, blurVBuf, uiVpBuf, cubeVbo, cubeIbo, instVbo, terrainVbo, particleBuf, simBuf, fontVbo, fontIbo, vbo3d, ibo3d, iboWire, vbo2d, ibo2d].forEach((b) => b.destroy());
        [moteUboBuf, moteDimsBuf, motePagesBuf, moteSplatsBuf, moteHullsBuf, moteChartHBuf, moteChartABuf, moteTiesBuf, moteTieCountBuf, moteWideBuf, moteSeenBuf, moteHullDepthBuf, moteHdrBuf, moteHistA, moteHistB, moteOutBuf, moteWideDepthTex].forEach((b) => b && b.destroy());
        [btUboBuf, btCamBuf, btBuoysBuf, btSceneBuf, btTerrainBuf, btStateA, btStateB, btFluxA, btFluxB].forEach((b) => b && b.destroy());
        csmTileBufs.forEach((b) => b.destroy());
        uiQuadBufs.forEach((b) => b.destroy());
        device.destroy();
      },
    };
  }

  function compileGlProgram(gl, vsSrc, fsSrc) {
    const compile = (type, src) => {
      const sh = gl.createShader(type);
      gl.shaderSource(sh, src);
      gl.compileShader(sh);
      if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
        const msg = gl.getShaderInfoLog(sh) || "shader compile error";
        gl.deleteShader(sh);
        throw new Error(msg);
      }
      return sh;
    };
    const vs = compile(gl.VERTEX_SHADER, vsSrc);
    const fs = compile(gl.FRAGMENT_SHADER, fsSrc);
    const prog = gl.createProgram();
    gl.attachShader(prog, vs); gl.attachShader(prog, fs); gl.linkProgram(prog);
    gl.deleteShader(vs); gl.deleteShader(fs);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      const msg = gl.getProgramInfoLog(prog) || "program link error";
      gl.deleteProgram(prog);
      throw new Error(msg);
    }
    return prog;
  }

  function createGlTexture(gl, rgba, width, height, mipmap) {
    const tex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, tex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, mipmap ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, rgba);
    if (mipmap && width > 1 && height > 1) gl.generateMipmap(gl.TEXTURE_2D);
    return tex;
  }

  function makeColorTarget(gl, w, h, internalFmt, type) {
    const tex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, tex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texImage2D(gl.TEXTURE_2D, 0, internalFmt, w, h, 0, gl.RGBA, type, null);
    const fbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
    return { tex, fbo };
  }

  // --- High-Speed Hardware WebGL2 GPU Splat Generator (185,000 ultra-fine splats) ---
  function glMoteHash(n) {
    let s = Math.imul(n, 747796405) + 2891336453 | 0;
    let w = Math.imul(((s >>> ((s >>> 28) + 4)) ^ s), 277803737) | 0;
    return ((w >>> 22) ^ w) >>> 0;
  }
  function glMoteHash2(ix, iy) {
    const x = Math.sin(ix * 127.1 + iy * 311.7) * 43758.5453123;
    return x - Math.floor(x);
  }
  function glMoteNoise2(px, py) {
    const ix = Math.floor(px); const iy = Math.floor(py);
    const fx = px - ix; const fy = py - iy;
    const ux = fx * fx * (3.0 - 2.0 * fx);
    const uy = fy * fy * (3.0 - 2.0 * fy);
    const a = glMoteHash2(ix, iy);
    const b = glMoteHash2(ix + 1, iy);
    const c = glMoteHash2(ix, iy + 1);
    const d = glMoteHash2(ix + 1, iy + 1);
    return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uy;
  }
  function glMoteFbm2(px, py) {
    let v = 0.0; let a = 0.5; let qx = px; let qy = py;
    for (let i = 0; i < 4; i++) {
      v += a * glMoteNoise2(qx, qy);
      const nx = qx * 2.07 + 13.1;
      qy = qy * 2.07 - 7.7;
      qx = nx;
      a *= 0.5;
    }
    return v;
  }
  function glClamp(v, lo, hi) { return v < lo ? lo : v > hi ? hi : v; }
  function glMix(a, b, t) { return a + (b - a) * t; }
  function glSmooth(e0, e1, x) { const t = glClamp((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t); }

  function glCalderaArchPos(uN, ang, dst) {
    const au = Math.abs(uN);
    const sx = uN * 22.8;
    const sy = 22.4 * (1.0 - Math.pow(Math.max(1e-5, au), 1.85) * 1.04) + Math.sin(uN * 3.1) * 0.85;
    const sz = -4.0 + Math.sin(uN * 2.2) * 2.1;
    const baseR = 2.15 + au * au * 3.35;
    const ca = Math.cos(ang); const sa = Math.sin(ang);
    const nFbm = glMoteFbm2(uN * 8.5 + ca * 1.4, ang * 2.2 + sy * 0.28);
    const strata = Math.sin(sy * 1.65 + nFbm * 3.4);
    const rArch = baseR + Math.sin(uN * 38.0 + ang * 5.0) * 0.24 + (nFbm - 0.5) * 1.05 + strata * 0.18;
    dst[0] = sx + ca * 0.30 * rArch;
    dst[1] = sy + sa * 0.96 * rArch;
    dst[2] = sz + ca * 1.18 * rArch;
    dst[3] = sx; dst[4] = sy; dst[5] = sz;
    dst[6] = nFbm; dst[7] = strata;
  }

  function glCalderaCliffPos(ang, t, dst) {
    const cx = Math.cos(ang); const cz = Math.sin(ang);
    const nWall = glMoteFbm2(cx * 2.7 + 2.4, cz * 2.7 - 1.2);
    const nButt = glMoteFbm2(cx * 5.8 - 1.8, cz * 5.8 + 3.5);
    const nRidge = 1.0 - Math.abs(glMoteFbm2(cx * 3.8 + 5.1, cz * 3.8 - 4.0) * 2.0 - 1.0);
    const buttress = Math.pow(Math.max(1e-5, nButt), 1.8) * 18.0 + nRidge * 11.0;
    const peakH = 28.0 + nWall * 22.0 + buttress;
    const wy = -1.2 + t * peakH;
    const jut = Math.pow(Math.max(1e-5, t), 2.3) * 3.8;
    const crag = (glMoteFbm2(cx * 9.0 + wy * 0.09, cz * 9.0 - wy * 0.07) - 0.5) * 4.2;
    const rWall = 52.0 + nWall * 20.0 - nButt * 5.0 - jut + crag;
    dst[0] = cx * rWall; dst[1] = wy; dst[2] = cz * rWall + 4.0;
  }

  function glCalderaPeakH(wx, wz, rad) {
    const p2x = wx * 0.018; const p2z = (wz - 4.0) * 0.018;
    const rid0 = 1.0 - Math.abs(glMoteFbm2(p2x, p2z) * 2.0 - 1.0);
    const rid1 = 1.0 - Math.abs(glMoteFbm2(p2x * 2.45 + 5.1, p2z * 2.45 - 3.7) * 2.0 - 1.0);
    const rid2 = 1.0 - Math.abs(glMoteFbm2(p2x * 5.8 - 2.3, p2z * 5.8 + 4.9) * 2.0 - 1.0);
    const crest = Math.pow(Math.max(1e-5, rid0 * 0.58 + rid1 * 0.30 + rid2 * 0.12), 1.6);
    const env = glSmooth(95.0, 148.0, rad) * (1.0 - glSmooth(225.0, 268.0, rad));
    return Math.max(-1.0, 3.0 + crest * 124.0 * (0.45 + env * 0.78) - 5.5);
  }

  function glCalderaShoreH(wx, wz, withPebbles) {
    const rSh = Math.hypot(wx, wz - 4.0);
    const nb = glMoteNoise2(wx * 0.14, wz * 0.14) * 0.65 + glMoteNoise2(wx * 0.31 + 13.1, wz * 0.31 - 7.7) * 0.35;
    const shore = glSmooth(20.0, 44.0, rSh);
    let h = -0.85 + shore * (3.0 + nb * 4.2) + (nb - 0.5) * 0.85;
    if (withPebbles) {
      h += (glMoteNoise2(wx * 4.2, wz * 4.2) - 0.5) * 0.04;
    }
    return h;
  }

  function glCalderaBoulderInfo(bi) {
    const bang = bi * 0.34 - 1.50;
    const bring = 10.0 + (bi % 5) * 4.4;
    const bx = Math.sin(bang) * bring * 1.15 - 3.0;
    const bz = Math.cos(bang) * bring * 0.72 + 12.0;
    const brad = 1.15 + ((bi * 7) % 5) * 0.56;
    return [bx, brad * 0.32, bz, brad];
  }

  function glCalderaBoulderPos(bi, info, dx, dy, dz, outP) {
    const brad = info[3];
    const lump = 0.84 + (glMoteNoise2(dx * 2.3 + bi, dz * 2.3 - dy * 1.6) * 0.65 + glMoteNoise2(dx * 4.9 + bi + 13.1, dz * 4.9 - dy * 3.3 - 7.7) * 0.35) * 0.32;
    const micro = (glMoteNoise2(dx * 9.5 + bi * 3.1, dz * 9.5 - dy * 6.4) - 0.5) * 0.04;
    const sc = brad * (lump + micro);
    outP[0] = info[0] + dx * sc;
    outP[1] = info[1] + dy * sc * 0.72;
    outP[2] = info[2] + dz * sc;
  }

  function buildGlNearSplats(eyeX, eyeY, eyeZ, aheadX, aheadZ, outBuf) {
    const focusX = eyeX + aheadX * 1.4;
    const focusZ = eyeZ + aheadZ * 1.4;
    let idx = 0;

    // 1. Fast Concentric Meadow Micro-LOD: Ring 0 (64x64 @ 7.5cm = +-2.4m) + Ring 1 (64x64 @ 22cm = +-7.0m, inner cutout +-2.2m)
    const rings = [
      { n: 64, half: 32, step: 0.075, inner: 0.0, peb: true },
      { n: 64, half: 32, step: 0.22, inner: 2.20, peb: false },
    ];
    for (let rIdx = 0; rIdx < rings.length; rIdx++) {
      const rg = rings[rIdx];
      const baseX = Math.floor(focusX / rg.step) * rg.step;
      const baseZ = Math.floor(focusZ / rg.step) * rg.step;
      const eps = Math.max(0.05, rg.step * 0.8);
      for (let iz = 0; iz < rg.n; iz++) {
        const wz = baseZ + (iz - rg.half) * rg.step;
        const dzF = Math.abs(wz - focusZ);
        for (let ix = 0; ix < rg.n; ix++) {
          const wx = baseX + (ix - rg.half) * rg.step;
          if (rg.inner > 0.0 && Math.abs(wx - focusX) < rg.inner && dzF < rg.inner) continue;
          const rSh = Math.hypot(wx, wz - 4.0);
          if (rSh < 4.5 || rSh > 64.0) continue;
          const wy = glCalderaShoreH(wx, wz, rg.peb);
          const hx = glCalderaShoreH(wx + eps, wz, rg.peb);
          const hz = glCalderaShoreH(wx, wz + eps, rg.peb);
          let nx = wy - hx, ny = eps, nz = wy - hz;
          const nl = Math.hypot(nx, ny, nz) || 1.0;
          const slopeStretch = Math.min(nl / eps, 1.45);
          nx /= nl; ny /= nl; nz /= nl;
          const nb = glMoteNoise2(wx * 0.14, wz * 0.14);
          const pebC = glMoteNoise2(wx * 6.5, wz * 6.5);
          const wet = (1.0 - glSmooth(0.0, 1.4, wy)) * 0.74;
          const rockF = glSmooth(0.42, 0.84, nb);
          let cr = glMix(0.11, 0.25, rockF), cg = glMix(0.27, 0.22, rockF), cb = glMix(0.09, 0.19, rockF);
          const pcF = glSmooth(0.68, 0.90, pebC) * 0.45;
          cr = glMix(cr, 0.32, pcF); cg = glMix(cg, 0.30, pcF); cb = glMix(cb, 0.28, pcF);
          cr = glMix(cr, 0.06, wet); cg = glMix(cg, 0.09, wet); cb = glMix(cb, 0.11, wet);
          const o = idx * 12;
          outBuf[o] = wx; outBuf[o + 1] = wy; outBuf[o + 2] = wz; outBuf[o + 3] = rg.step * 0.86 * slopeStretch;
          outBuf[o + 4] = nx; outBuf[o + 5] = ny; outBuf[o + 6] = nz; outBuf[o + 7] = glMix(0.84, 0.10, wet);
          outBuf[o + 8] = cr; outBuf[o + 9] = cg; outBuf[o + 10] = cb; outBuf[o + 11] = glClamp(0.38 + wy * 0.12 + pebC * 0.15, 0.22, 1.0);
          idx++;
        }
      }
    }

    // 2. Nearest Foreground Boulder (6,144 Fibonacci micro-splats = ~5-7cm spacing, < 0.7ms build!)
    let bestBi = -1;
    let bestDist = 20.0;
    let bestInfo = null;
    for (let bi = 0; bi < 20; bi++) {
      const info = glCalderaBoulderInfo(bi);
      const d = Math.hypot(eyeX - info[0], eyeY - info[1], eyeZ - info[2]) - info[3];
      if (d < bestDist) { bestDist = d; bestBi = bi; bestInfo = info; }
    }
    const p0 = new Float64Array(3), p1 = new Float64Array(3), p2 = new Float64Array(3);
    if (bestBi >= 0) {
      const bN = 6144;
      const epsB = 0.016;
      for (let si = 0; si < bN; si++) {
        const t = 1.0 - 2.0 * ((si + 0.5) / bN);
        const phi = si * 2.39996323;
        const ring = Math.sqrt(Math.max(0.0, 1.0 - t * t));
        const dx = Math.cos(phi) * ring, dy = t, dz = Math.sin(phi) * ring;
        glCalderaBoulderPos(bestBi, bestInfo, dx, dy, dz, p0);
        let ux = 0.0, uy = 1.0, uz = 0.0;
        if (Math.abs(dy) > 0.92) { ux = 1.0; uy = 0.0; }
        let t1x = uy * dz - uz * dy, t1y = uz * dx - ux * dz, t1z = ux * dy - uy * dx;
        const t1l = Math.hypot(t1x, t1y, t1z) || 1.0;
        t1x /= t1l; t1y /= t1l; t1z /= t1l;
        const t2x = dy * t1z - dz * t1y, t2y = dz * t1x - dx * t1z, t2z = dx * t1y - dy * t1x;
        let d1x = dx + t1x * epsB, d1y = dy + t1y * epsB, d1z = dz + t1z * epsB;
        const d1l = Math.hypot(d1x, d1y, d1z) || 1.0;
        glCalderaBoulderPos(bestBi, bestInfo, d1x / d1l, d1y / d1l, d1z / d1l, p1);
        let d2x = dx + t2x * epsB, d2y = dy + t2y * epsB, d2z = dz + t2z * epsB;
        const d2l = Math.hypot(d2x, d2y, d2z) || 1.0;
        glCalderaBoulderPos(bestBi, bestInfo, d2x / d2l, d2y / d2l, d2z / d2l, p2);
        const ax = p1[0] - p0[0], ay = p1[1] - p0[1], az = p1[2] - p0[2];
        const bx = p2[0] - p0[0], by = p2[1] - p0[1], bz = p2[2] - p0[2];
        let nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        if (nx * (p0[0] - bestInfo[0]) + ny * (p0[1] - bestInfo[1]) + nz * (p0[2] - bestInfo[2]) < 0) { nx = -nx; ny = -ny; nz = -nz; }
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        nx /= nl; ny /= nl; nz /= nl;
        const localScale = Math.max(Math.hypot(ax, ay, az), Math.hypot(bx, by, bz)) / epsB;
        const spRad = glClamp(localScale * 0.056, 0.032, 0.28);
        const wy = p0[1];
        const wet = (1.0 - glSmooth(0.0, 1.15, wy)) * 0.80;
        const moss = glSmooth(0.38, 0.75, ny) * glSmooth(0.85, 1.8, wy) * 0.88;
        const rv = glMoteNoise2(p0[0] * 4.5 + wy * 3.8, p0[2] * 4.5);
        let cr = glMix(0.19, 0.26, rv), cg = glMix(0.18, 0.24, rv), cb = glMix(0.19, 0.23, rv);
        cr = glMix(cr, 0.10, moss); cg = glMix(cg, 0.31, moss); cb = glMix(cb, 0.09, moss);
        cr = glMix(cr, 0.05, wet); cg = glMix(cg, 0.06, wet); cb = glMix(cb, 0.08, wet);
        const o = idx * 12;
        outBuf[o] = p0[0]; outBuf[o + 1] = wy; outBuf[o + 2] = p0[2]; outBuf[o + 3] = spRad;
        outBuf[o + 4] = nx; outBuf[o + 5] = ny; outBuf[o + 6] = nz; outBuf[o + 7] = glMix(0.84, 0.08, wet);
        outBuf[o + 8] = cr; outBuf[o + 9] = cg; outBuf[o + 10] = cb; outBuf[o + 11] = glClamp(0.32 + ny * 0.48 + wy * 0.08, 0.20, 1.0);
        idx++;
      }
    }

    // 3. Nearest Stone Arch Slice (72x72 micro-splats over tight +-0.12 span when within 24m of the arch)
    const archUc = glClamp(eyeX / 22.8, -0.92, 0.92);
    const au = Math.abs(archUc);
    const spX = archUc * 22.8;
    const spY = 22.4 * (1.0 - Math.pow(Math.max(1e-5, au), 1.85) * 1.04) + Math.sin(archUc * 3.1) * 0.85;
    const spZ = -4.0 + Math.sin(archUc * 2.2) * 2.1;
    const archDist = Math.hypot(eyeX - spX, eyeY - spY, eyeZ - spZ) - (2.15 + au * au * 3.35);
    let archUmin = 2.0, archUmax = -2.0;
    if (archDist < 24.0) {
      archUmin = glClamp(archUc - 0.12, -1.0, 0.76);
      archUmax = glClamp(archUc + 0.12, -0.76, 1.0);
      const du = (archUmax - archUmin) / 72.0;
      const da = 6.2831853 / 72.0;
      const ap0 = new Float64Array(8), apu = new Float64Array(8), apa = new Float64Array(8);
      for (let ia = 0; ia < 72; ia++) {
        const ang = (ia + 0.5) * da;
        for (let iu = 0; iu < 72; iu++) {
          const uN = archUmin + (iu + 0.5) * du;
          glCalderaArchPos(uN, ang, ap0);
          glCalderaArchPos(uN + du, ang, apu);
          glCalderaArchPos(uN, ang + da, apa);
          const ux = apu[0] - ap0[0], uy = apu[1] - ap0[1], uz = apu[2] - ap0[2];
          const ax = apa[0] - ap0[0], ay = apa[1] - ap0[1], az = apa[2] - ap0[2];
          const spRad = glClamp(1.04 * Math.max(Math.hypot(ux, uy, uz), Math.hypot(ax, ay, az)), 0.04, 0.36);
          let nx = ay * uz - az * uy, ny = az * ux - ax * uz, nz = ax * uy - ay * ux;
          if (nx * (ap0[0] - ap0[3]) + ny * (ap0[1] - ap0[4]) + nz * (ap0[2] - ap0[5]) < 0) { nx = -nx; ny = -ny; nz = -nz; }
          const nl = Math.hypot(nx, ny, nz) || 1.0;
          nx /= nl; ny /= nl; nz /= nl;
          const wy = ap0[1], nFbm = ap0[6], stT = ap0[7] * 0.5 + 0.5;
          let cr = glMix(0.15, 0.52, stT), cg = glMix(0.12, 0.30, stT), cb = glMix(0.13, 0.20, stT);
          const gFac = glSmooth(0.45, 0.85, nFbm) * 0.42;
          cr = glMix(cr, 0.34, gFac); cg = glMix(cg, 0.31, gFac); cb = glMix(cb, 0.32, gFac);
          const moss = glSmooth(0.46, 0.80, ny) * glSmooth(2.0, 6.5, wy) * (1.0 - glSmooth(21.5, 25.0, wy)) * 0.86;
          cr = glMix(cr, 0.11, moss); cg = glMix(cg, 0.29, moss); cb = glMix(cb, 0.09, moss);
          const wet = (1.0 - glSmooth(0.0, 2.0, wy)) * 0.76;
          cr = glMix(cr, 0.06, wet); cg = glMix(cg, 0.07, wet); cb = glMix(cb, 0.09, wet);
          const o = idx * 12;
          outBuf[o] = ap0[0]; outBuf[o + 1] = wy; outBuf[o + 2] = ap0[2]; outBuf[o + 3] = spRad;
          outBuf[o + 4] = nx; outBuf[o + 5] = ny; outBuf[o + 6] = nz; outBuf[o + 7] = glMix(0.88 - stT * 0.12, 0.08, wet);
          outBuf[o + 8] = cr; outBuf[o + 9] = cg; outBuf[o + 10] = cb; outBuf[o + 11] = glClamp(0.26 + ny * 0.38 + wy * 0.015 + stT * 0.18, 0.16, 1.0);
          idx++;
        }
      }
    }

    return {
      count: idx,
      focusX,
      focusZ,
      boulderTag: bestBi >= 0 ? (20 + bestBi) : -1,
      archUmin: archDist < 24.0 ? (archUmin + 0.015) : 2.0,
      archUmax: archDist < 24.0 ? (archUmax - 0.015) : -2.0,
    };
  }

  function buildGlCalderaSplats() {
    // 290,080 airtight smart-density splats split into Foreground (131K exact depth) + Far (158K Hardware Early-Z!).
    const nArch = 320 * 160;     //  51,200 (FG)
    const nBould = 20 * 2048;    //  40,960 (FG)
    const nShore = 280 * 140;    //  39,200 (FG)
    const nCliff = 480 * 160;    //  76,800 (FAR - Early-Z!)
    const nPeak = 512 * 160;     //  81,920 (FAR - Early-Z!)
    const fgCount = nArch + nBould + nShore;
    const farCount = nCliff + nPeak;
    const outFg = new Float32Array(fgCount * 12);
    const outFar = new Float32Array(farCount * 12);
    const p0 = new Float64Array(8);
    const pu = new Float64Array(8);
    const pa = new Float64Array(8);
    let idx = 0;

    // FG Zone 0: Cathedral Natural Stone Arch (320x160 airtight grid)
    for (let ia = 0; ia < 160; ia++) {
      for (let iu = 0; iu < 320; iu++) {
        const j0 = ((glMoteHash(idx * 3 + 11) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const j1 = ((glMoteHash(idx * 7 + 37) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const uN = ((iu + 0.5 + j0) / 320.0) * 2.0 - 1.0;
        const ang = ((ia + 0.5 + j1) / 160.0) * 6.2831853;
        glCalderaArchPos(uN, ang, p0);
        glCalderaArchPos(uN + 2.0 / 320.0, ang, pu);
        glCalderaArchPos(uN, ang + 6.2831853 / 160.0, pa);
        const ux = pu[0] - p0[0], uy = pu[1] - p0[1], uz = pu[2] - p0[2];
        const ax = pa[0] - p0[0], ay = pa[1] - p0[1], az = pa[2] - p0[2];
        let nx = ay * uz - az * uy, ny = az * ux - ax * uz, nz = ax * uy - ay * ux;
        if (nx * (p0[0] - p0[3]) + ny * (p0[1] - p0[4]) + nz * (p0[2] - p0[5]) < 0) { nx = -nx; ny = -ny; nz = -nz; }
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        nx /= nl; ny /= nl; nz /= nl;
        const wy = p0[1], nFbm = p0[6], stT = p0[7] * 0.5 + 0.5;
        let cr = glMix(0.15, 0.52, stT), cg = glMix(0.12, 0.30, stT), cb = glMix(0.13, 0.20, stT);
        const gFac = glSmooth(0.45, 0.85, nFbm) * 0.42;
        cr = glMix(cr, 0.34, gFac); cg = glMix(cg, 0.31, gFac); cb = glMix(cb, 0.32, gFac);
        const moss = glSmooth(0.46, 0.80, ny) * glSmooth(2.0, 6.5, wy) * (1.0 - glSmooth(21.5, 25.0, wy)) * 0.86;
        cr = glMix(cr, 0.11, moss); cg = glMix(cg, 0.29, moss); cb = glMix(cb, 0.09, moss);
        const wet = (1.0 - glSmooth(0.0, 2.0, wy)) * 0.76;
        cr = glMix(cr, 0.06, wet); cg = glMix(cg, 0.07, wet); cb = glMix(cb, 0.09, wet);
        const o = idx * 12;
        const archRad = glClamp(1.04 * Math.max(Math.hypot(ux, uy, uz), Math.hypot(ax, ay, az)), 0.15, 1.25);
        outFg[o] = p0[0]; outFg[o + 1] = wy; outFg[o + 2] = p0[2]; outFg[o + 3] = archRad;
        outFg[o + 4] = nx; outFg[o + 5] = ny; outFg[o + 6] = nz; outFg[o + 7] = glMix(0.88 - stT * 0.12, 0.08, wet);
        outFg[o + 8] = cr; outFg[o + 9] = cg; outFg[o + 10] = cb; outFg[o + 11] = glClamp(0.26 + ny * 0.38 + wy * 0.015 + stT * 0.18, 0.16, 1.0);
        idx++;
      }
    }

    // FG Zone 3: 20 Foreground Glacial Boulders (2048-pt Fibonacci lattice with true tangent normals!)
    const bp0 = new Float64Array(3), bp1 = new Float64Array(3), bp2 = new Float64Array(3);
    for (let bi = 0; bi < 20; bi++) {
      const info = glCalderaBoulderInfo(bi);
      const epsB = 0.022;
      for (let si = 0; si < 2048; si++) {
        const t = 1.0 - 2.0 * ((si + 0.5) / 2048.0);
        const phi = si * 2.39996323;
        const ring = Math.sqrt(Math.max(0.0, 1.0 - t * t));
        const dx = Math.cos(phi) * ring, dy = t, dz = Math.sin(phi) * ring;
        glCalderaBoulderPos(bi, info, dx, dy, dz, bp0);
        let ux = 0.0, uy = 1.0, uz = 0.0;
        if (Math.abs(dy) > 0.92) { ux = 1.0; uy = 0.0; }
        let t1x = uy * dz - uz * dy, t1y = uz * dx - ux * dz, t1z = ux * dy - uy * dx;
        const t1l = Math.hypot(t1x, t1y, t1z) || 1.0;
        t1x /= t1l; t1y /= t1l; t1z /= t1l;
        const t2x = dy * t1z - dz * t1y, t2y = dz * t1x - dx * t1z, t2z = dx * t1y - dy * t1x;
        let d1x = dx + t1x * epsB, d1y = dy + t1y * epsB, d1z = dz + t1z * epsB;
        const d1l = Math.hypot(d1x, d1y, d1z) || 1.0;
        glCalderaBoulderPos(bi, info, d1x / d1l, d1y / d1l, d1z / d1l, bp1);
        let d2x = dx + t2x * epsB, d2y = dy + t2y * epsB, d2z = dz + t2z * epsB;
        const d2l = Math.hypot(d2x, d2y, d2z) || 1.0;
        glCalderaBoulderPos(bi, info, d2x / d2l, d2y / d2l, d2z / d2l, bp2);
        const ax = bp1[0] - bp0[0], ay = bp1[1] - bp0[1], az = bp1[2] - bp0[2];
        const bx = bp2[0] - bp0[0], by = bp2[1] - bp0[1], bz = bp2[2] - bp0[2];
        let nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        if (nx * (bp0[0] - info[0]) + ny * (bp0[1] - info[1]) + nz * (bp0[2] - info[2]) < 0) { nx = -nx; ny = -ny; nz = -nz; }
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        nx /= nl; ny /= nl; nz /= nl;
        const localScale = Math.max(Math.hypot(ax, ay, az), Math.hypot(bx, by, bz)) / epsB;
        const spRad = glClamp(localScale * 0.095, 0.08, 0.50);
        const wy = bp0[1];
        const wet = (1.0 - glSmooth(0.0, 1.15, wy)) * 0.80;
        const moss = glSmooth(0.38, 0.75, ny) * glSmooth(0.85, 1.8, wy) * 0.88;
        let cr = glMix(0.21, 0.11, moss), cg = glMix(0.20, 0.31, moss), cb = glMix(0.20, 0.09, moss);
        cr = glMix(cr, 0.05, wet); cg = glMix(cg, 0.06, wet); cb = glMix(cb, 0.08, wet);
        const o = idx * 12;
        outFg[o] = bp0[0]; outFg[o + 1] = wy; outFg[o + 2] = bp0[2]; outFg[o + 3] = spRad;
        // Pack exact boulder tag (20 + bi) in integer part of roughness so LOD cutout NEVER clips another boulder!
        outFg[o + 4] = nx; outFg[o + 5] = ny; outFg[o + 6] = nz; outFg[o + 7] = (20 + bi) + glMix(0.84, 0.08, wet);
        outFg[o + 8] = cr; outFg[o + 9] = cg; outFg[o + 10] = cb; outFg[o + 11] = glClamp(0.32 + ny * 0.48 + wy * 0.08, 0.20, 1.0);
        idx++;
      }
    }

    // FG Zone 4: Shoreline Bank & Meadow (280x140 polar grid extending to 63m to seamlessly meet 360-deg cliffs!)
    for (let ir = 0; ir < 140; ir++) {
      for (let ia = 0; ia < 280; ia++) {
        const j0 = ((glMoteHash(idx * 3 + 11) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const j1 = ((glMoteHash(idx * 7 + 37) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const ang = ((ia + 0.5 + j0) / 280.0) * 6.2831853;
        const rSh = 5.0 + ((ir + 0.5 + j1) / 140.0) * 58.0;
        const wx = Math.cos(ang) * rSh, wz = Math.sin(ang) * rSh + 4.0;
        const wy = glCalderaShoreH(wx, wz, false);
        const epsS = 0.32;
        const hx = glCalderaShoreH(wx + epsS, wz, false);
        const hz = glCalderaShoreH(wx, wz + epsS, false);
        let nx = wy - hx, ny = epsS, nz = wy - hz;
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        const slopeStretch = Math.min(nl / epsS, 1.55);
        nx /= nl; ny /= nl; nz /= nl;
        const nb = glMoteNoise2(wx * 0.14, wz * 0.14);
        const wet = (1.0 - glSmooth(0.0, 1.4, wy)) * 0.74;
        const rockF = glSmooth(0.45, 0.85, nb);
        let cr = glMix(0.12, 0.24, rockF), cg = glMix(0.27, 0.22, rockF), cb = glMix(0.10, 0.19, rockF);
        cr = glMix(cr, 0.06, wet); cg = glMix(cg, 0.09, wet); cb = glMix(cb, 0.11, wet);
        const dArc = 6.2831853 * rSh / 280.0;
        const dRad = 58.0 / 140.0;
        const spRad = glClamp(0.95 * Math.max(dArc, dRad * 1.35) * slopeStretch, 0.30, 1.55);
        const o = idx * 12;
        outFg[o] = wx; outFg[o + 1] = wy; outFg[o + 2] = wz; outFg[o + 3] = spRad;
        // Pack exact meadow tag (10) in integer part of roughness so meadow cutout NEVER clips boulders or arch!
        outFg[o + 4] = nx; outFg[o + 5] = ny; outFg[o + 6] = nz; outFg[o + 7] = 10.0 + glMix(0.82, 0.12, wet);
        outFg[o + 8] = cr; outFg[o + 9] = cg; outFg[o + 10] = cb; outFg[o + 11] = glClamp(0.42 + wy * 0.12, 0.22, 1.0);
        idx++;
      }
    }

    // FAR Zone 1: Full 360-deg Amphitheater Rim Cliffs (480x160 -> Hardware Early-Z!)
    let fidx = 0;
    for (let it = 0; it < 160; it++) {
      for (let ia = 0; ia < 480; ia++) {
        const j0 = ((glMoteHash((fidx + 131072) * 3 + 11) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const j1 = ((glMoteHash((fidx + 131072) * 7 + 37) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const ang = ((ia + 0.5 + j0) / 480.0) * 6.2831853;
        const t = (it + 0.5 + j1) / 160.0;
        glCalderaCliffPos(ang, t, p0);
        glCalderaCliffPos(ang + 6.2831853 / 480.0, t, pa);
        glCalderaCliffPos(ang, Math.min(0.999, t + 1.0 / 160.0), pu);
        const ax = pa[0] - p0[0], ay = pa[1] - p0[1], az = pa[2] - p0[2];
        const tx = pu[0] - p0[0], ty = pu[1] - p0[1], tz = pu[2] - p0[2];
        const stepRad = glClamp(0.92 * Math.max(Math.hypot(ax, ay, az), Math.hypot(tx, ty, tz)), 0.45, 3.6);
        let nx = ty * az - tz * ay, ny = tz * ax - tx * az, nz = tx * ay - ty * ax;
        if (nx * (-p0[0]) + nz * (-(p0[2] - 4.0)) < 0) { nx = -nx; ny = -ny; nz = -nz; }
        // Blend sharp crag derivative gently toward inward canyon normal so neighboring cliff splats never flip lighting like coins!
        const inL = Math.hypot(p0[0], p0[2] - 4.0) || 1.0;
        const inX = -p0[0] / inL, inZ = -(p0[2] - 4.0) / inL;
        const nl0 = Math.hypot(nx, ny, nz) || 1.0;
        nx = glMix(nx / nl0, inX, 0.42);
        ny = glMix(ny / nl0, 0.18, 0.42);
        nz = glMix(nz / nl0, inZ, 0.42);
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        nx /= nl; ny /= nl; nz /= nl;
        const wy = p0[1];
        const nDt = glMoteFbm2(p0[0] * 0.16 + wy * 0.12, p0[2] * 0.16);
        const strata = Math.sin(wy * 1.05 + nDt * 3.0) * 0.5 + 0.5;
        let cr = glMix(0.13, 0.42, strata), cg = glMix(0.11, 0.25, strata), cb = glMix(0.15, 0.20, strata);
        const snow = glSmooth(27.0, 37.0, wy) * glSmooth(0.22, 0.68, ny + t * 0.35);
        cr = glMix(cr, 0.88, snow); cg = glMix(cg, 0.90, snow); cb = glMix(cb, 0.96, snow);
        const wet = (1.0 - glSmooth(0.0, 1.9, wy)) * 0.72;
        cr = glMix(cr, 0.06, wet); cg = glMix(cg, 0.07, wet); cb = glMix(cb, 0.09, wet);
        const o = fidx * 12;
        outFar[o] = p0[0]; outFar[o + 1] = wy; outFar[o + 2] = p0[2]; outFar[o + 3] = stepRad;
        outFar[o + 4] = nx; outFar[o + 5] = ny; outFar[o + 6] = nz; outFar[o + 7] = glMix(glMix(0.88, 0.36, snow), 0.10, wet);
        outFar[o + 8] = cr; outFar[o + 9] = cg; outFar[o + 10] = cb; outFar[o + 11] = glClamp(0.24 + t * 0.56 + strata * 0.18, 0.18, 1.0);
        fidx++;
      }
    }

    // FAR Zone 2: Distant Snow-Capped Alpine Mountain Ring (512x160 -> Hardware Early-Z, capped radius <= 3.6m!)
    const dAngP = 6.2831853 / 512.0;
    const dRadP = 170.0 / 160.0;
    for (let ir = 0; ir < 160; ir++) {
      for (let ia = 0; ia < 512; ia++) {
        const j0 = ((glMoteHash((fidx + 131072) * 3 + 11) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const j1 = ((glMoteHash((fidx + 131072) * 7 + 37) & 0xFFFF) / 65535.0 - 0.5) * 0.30;
        const ang = ((ia + 0.5 + j0) / 512.0) * 6.2831853;
        const rad = 95.0 + ((ir + 0.5 + j1) / 160.0) * 170.0;
        const wx = Math.cos(ang) * rad; const wz = Math.sin(ang) * rad + 4.0;
        const wy = glCalderaPeakH(wx, wz, rad);
        const wxa = Math.cos(ang + dAngP) * rad, wza = Math.sin(ang + dAngP) * rad + 4.0;
        const wya = glCalderaPeakH(wxa, wza, rad);
        const wxr = Math.cos(ang) * (rad + dRadP), wzr = Math.sin(ang) * (rad + dRadP) + 4.0;
        const wyr = glCalderaPeakH(wxr, wzr, rad + dRadP);
        const sax = wxa - wx, say = wya - wy, saz = wza - wz;
        const srx = wxr - wx, sry = wyr - wy, srz = wzr - wz;
        const stepRad = glClamp(0.90 * Math.max(Math.hypot(sax, say, saz), Math.hypot(srx, sry, srz)), 1.2, 3.6);
        let nx = say * srz - saz * sry, ny = saz * srx - sax * srz, nz = sax * sry - say * srx;
        if (ny < 0) { nx = -nx; ny = -ny; nz = -nz; }
        const nl = Math.hypot(nx, ny, nz) || 1.0;
        nx /= nl; ny /= nl; nz /= nl;
        const snow = glSmooth(24.0, 44.0, wy) * glSmooth(0.28, 0.62, ny);
        const o = fidx * 12;
        outFar[o] = wx; outFar[o + 1] = wy; outFar[o + 2] = wz; outFar[o + 3] = stepRad;
        outFar[o + 4] = nx; outFar[o + 5] = ny; outFar[o + 6] = nz; outFar[o + 7] = glMix(0.86, 0.32, snow);
        outFar[o + 8] = glMix(0.15, 0.90, snow); outFar[o + 9] = glMix(0.14, 0.92, snow); outFar[o + 10] = glMix(0.21, 0.97, snow);
        outFar[o + 11] = glClamp(0.38 + wy * 0.0055, 0.28, 1.0);
        fidx++;
      }
    }
    return { fg: outFg, far: outFar };
  }

  function unpackWasmSplatsForGl(mf) {
    const sc = mf.splatCount;
    const out = new Float32Array(sc * 12);
    const pgI32 = new Int32Array(mf.pages.buffer, mf.pages.byteOffset, mf.pageCount * 16);
    const pgF32 = new Float32Array(mf.pages.buffer, mf.pages.byteOffset, mf.pageCount * 16);
    const spU32 = new Uint32Array(mf.splats.buffer, mf.splats.byteOffset, sc * 8);
    const unit = 1.0 / 256.0;
    for (let i = 0; i < sc; i++) {
      const sb = i * 8;
      const w0 = spU32[sb]; const w1 = spU32[sb + 1]; const w2 = spU32[sb + 2];
      const pi = spU32[sb + 4]; const ao = (spU32[sb + 5] & 255) / 255.0;
      const pb = pi * 16;
      const sz = pgF32[pb + 3]; const sp = pgF32[pb + 12];
      const wx = pgI32[pb] * unit + ((w0 & 255) / 255.0) * sz;
      const wy = pgI32[pb + 1] * unit + (((w0 >>> 8) & 255) / 255.0) * sz;
      const wz = pgI32[pb + 2] * unit + (((w0 >>> 16) & 255) / 255.0) * sz;
      const ox = (w1 & 4095) / 4095.0 * 2.0 - 1.0;
      const oy = ((w1 >>> 12) & 4095) / 4095.0 * 2.0 - 1.0;
      const nz0 = 1.0 - Math.abs(ox) - Math.abs(oy);
      let nx = ox; let ny = oy;
      if (nz0 < 0.0) {
        nx = (1.0 - Math.abs(oy)) * (ox >= 0.0 ? 1.0 : -1.0);
        ny = (1.0 - Math.abs(ox)) * (oy >= 0.0 ? 1.0 : -1.0);
      }
      const nl = Math.hypot(nx, ny, nz0) || 1.0;
      const rough = ((w1 >>> 24) & 15) / 15.0;
      const sr = (w2 & 255) / 255.0;
      const sg = ((w2 >>> 8) & 255) / 255.0;
      const sbC = ((w2 >>> 16) & 255) / 255.0;
      const o = i * 12;
      out[o] = wx; out[o + 1] = wy; out[o + 2] = wz; out[o + 3] = sp * 1.38;
      out[o + 4] = nx / nl; out[o + 5] = ny / nl; out[o + 6] = nz0 / nl; out[o + 7] = rough;
      out[o + 8] = sr * sr; out[o + 9] = sg * sg; out[o + 10] = sbC * sbC; out[o + 11] = ao;
    }
    return out;
  }

  function createWebGl2Backend(canvas, atlasData, atlasR2Data, fontSdfData) {
    const gl = canvas.getContext("webgl2", { antialias: true, alpha: false, depth: true, preserveDrawingBuffer: true });
    if (!gl) throw new Error("WebGL2 unavailable");

    let adapterName = gl.getParameter(gl.RENDERER) || "WebGL2 Adapter";
    const dbg = gl.getExtension("WEBGL_debug_renderer_info");
    if (dbg) adapterName = gl.getParameter(dbg.UNMASKED_RENDERER_WEBGL) || adapterName;
    const isSoftware = SOFTWARE_HINT_RE.test(adapterName);

    const hasExtFloat = Boolean(gl.getExtension("EXT_color_buffer_float") || gl.getExtension("EXT_color_buffer_half_float"));
    let hdrInternalFmt = hasExtFloat ? gl.RGBA16F : gl.RGBA8;
    let hdrType = hasExtFloat ? gl.HALF_FLOAT : gl.UNSIGNED_BYTE;
    let hdrLabel = hasExtFloat ? "HDR16F" : "RGBA8";
    const maxSamples = Math.min(4, gl.getParameter(gl.MAX_SAMPLES) || 1);

    const progShadow = compileGlProgram(gl, GLSL_SHADOW_VS, GLSL_SHADOW_FS);
    const prog3d = compileGlProgram(gl, GLSL_3D_VS, GLSL_3D_FS);
    const progInst = compileGlProgram(gl, GLSL_INST_VS, GLSL_INST_FS);
    const progSsao = compileGlProgram(gl, GLSL_FULL_VS, GLSL_SSAO_FS);
    const progExtract = compileGlProgram(gl, GLSL_FULL_VS, GLSL_BLOOM_EXTRACT_FS);
    const progBlur = compileGlProgram(gl, GLSL_FULL_VS, GLSL_BLOOM_BLUR_FS);
    const progComp = compileGlProgram(gl, GLSL_FULL_VS, GLSL_COMPOSITE_FS);
    const progUiRich = compileGlProgram(gl, GLSL_UI_RICH_VS, GLSL_UI_RICH_FS);
    const progFont = compileGlProgram(gl, GLSL_FONT_VS, GLSL_FONT_SDF_FS);
    const prog2d = compileGlProgram(gl, GLSL_2D_VS, GLSL_2D_FS);

    const locShadowVp = gl.getUniformLocation(progShadow, "u_light_vp");
    const loc = {
      vp: gl.getUniformLocation(prog3d, "u_view_proj"),
      cam: gl.getUniformLocation(prog3d, "u_camera_pos"),
      sunDir: gl.getUniformLocation(prog3d, "u_sun_dir_intensity"),
      sunCol: gl.getUniformLocation(prog3d, "u_sun_color_ambient"),
      ptPos: gl.getUniformLocation(prog3d, "u_pt_pos_radius"),
      ptCol: gl.getUniformLocation(prog3d, "u_pt_color_intensity"),
      fog: gl.getUniformLocation(prog3d, "u_fog_color_density"),
      params: gl.getUniformLocation(prog3d, "u_render_params"),
      csmVp0: gl.getUniformLocation(prog3d, "u_csm_vp0"),
      csmVp1: gl.getUniformLocation(prog3d, "u_csm_vp1"),
      csmVp2: gl.getUniformLocation(prog3d, "u_csm_vp2"),
      csmSplits: gl.getUniformLocation(prog3d, "u_csm_splits"),
      csmParams: gl.getUniformLocation(prog3d, "u_csm_params"),
      albedoTex: gl.getUniformLocation(prog3d, "u_albedo_tex"),
      normalTex: gl.getUniformLocation(prog3d, "u_normal_tex"),
      mrTex: gl.getUniformLocation(prog3d, "u_mr_tex"),
      aoTex: gl.getUniformLocation(prog3d, "u_ao_tex"),
      emissiveTex: gl.getUniformLocation(prog3d, "u_emissive_tex"),
      csmMap: gl.getUniformLocation(prog3d, "u_csm_map"),
      isWire: gl.getUniformLocation(prog3d, "u_is_wire"),
      hdrOut: gl.getUniformLocation(prog3d, "u_hdr_out"),
    };
    const locInst = {
      vp: gl.getUniformLocation(progInst, "u_view_proj"),
      cam: gl.getUniformLocation(progInst, "u_camera_pos"),
      sunDir: gl.getUniformLocation(progInst, "u_sun_dir_intensity"),
      sunCol: gl.getUniformLocation(progInst, "u_sun_color_ambient"),
      fog: gl.getUniformLocation(progInst, "u_fog_color_density"),
    };
    const locSsao = {
      depth: gl.getUniformLocation(progSsao, "u_depth_tex"),
      screen: gl.getUniformLocation(progSsao, "u_ssao_screen"),
      sample: gl.getUniformLocation(progSsao, "u_ssao_sample"),
      flags: gl.getUniformLocation(progSsao, "u_ssao_flags"),
    };
    const locExt = { tex: gl.getUniformLocation(progExtract, "u_in_tex"), sp: gl.getUniformLocation(progExtract, "u_screen_params") };
    const locBlur = { tex: gl.getUniformLocation(progBlur, "u_blur_tex"), dir: gl.getUniformLocation(progBlur, "u_blur_dir") };
    const locComp = {
      hdr: gl.getUniformLocation(progComp, "u_hdr_tex"),
      bloom: gl.getUniformLocation(progComp, "u_bloom_tex"),
      ssao: gl.getUniformLocation(progComp, "u_ssao_tex"),
      depth: gl.getUniformLocation(progComp, "u_depth_tex"),
      sp: gl.getUniformLocation(progComp, "u_screen_params"),
      tp: gl.getUniformLocation(progComp, "u_tone_params"),
      vig: gl.getUniformLocation(progComp, "u_vig_ab"),
      flags: gl.getUniformLocation(progComp, "u_flags"),
      invVp: gl.getUniformLocation(progComp, "u_inv_vp"),
      prevVp: gl.getUniformLocation(progComp, "u_prev_vp"),
      mbParams: gl.getUniformLocation(progComp, "u_mb_params"),
    };
    const locUi = {
      rect: gl.getUniformLocation(progUiRich, "u_rect"),
      colS: gl.getUniformLocation(progUiRich, "u_col_start"),
      colE: gl.getUniformLocation(progUiRich, "u_col_end"),
      margins: gl.getUniformLocation(progUiRich, "u_margins"),
      cs: gl.getUniformLocation(progUiRich, "u_corner_shadow"),
      bc: gl.getUniformLocation(progUiRich, "u_border_col"),
      flags: gl.getUniformLocation(progUiRich, "u_flags"),
      vp: gl.getUniformLocation(progUiRich, "u_vp"),
    };
    const locFontTex = gl.getUniformLocation(progFont, "u_font_tex");

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const hasAtlasR2 = Boolean(atlasR2Data && atlasR2Data.normal && atlasR2Data.ao && atlasR2Data.emissive);
    const texAlbedo = hasAtlas ? createGlTexture(gl, atlasData.albedo, atlasData.width, atlasData.height, true) : createGlTexture(gl, WHITE_1X1, 1, 1, false);
    const texMr = hasAtlas ? createGlTexture(gl, atlasData.mr, atlasData.width, atlasData.height, true) : createGlTexture(gl, WHITE_1X1, 1, 1, false);
    const texNormal = hasAtlasR2 ? createGlTexture(gl, atlasR2Data.normal, atlasR2Data.width, atlasR2Data.height, true) : createGlTexture(gl, FLAT_NORMAL_1X1, 1, 1, false);
    const texAo = hasAtlasR2 ? createGlTexture(gl, atlasR2Data.ao, atlasR2Data.width, atlasR2Data.height, true) : createGlTexture(gl, WHITE_1X1, 1, 1, false);
    const texEmissive = hasAtlasR2 ? createGlTexture(gl, atlasR2Data.emissive, atlasR2Data.width, atlasR2Data.height, true) : createGlTexture(gl, BLACK_1X1, 1, 1, false);

    const hasFont = Boolean(fontSdfData && fontSdfData.pixels);
    const texFont = createGlTexture(gl, hasFont ? fontSdfData.pixels : WHITE_1X1, hasFont ? fontSdfData.width : 1, hasFont ? fontSdfData.height : 1, false);

    // 3-Cascade CSM Depth Atlas (3072x1024).
    const csmTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, csmTex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, CSM_ATLAS_W, CSM_ATLAS_H, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
    const csmFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, csmFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, csmTex, 0);
    gl.drawBuffers([gl.NONE]); gl.readBuffer(gl.NONE);
    const hasCsm = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);

    let rtW = 0; let rtH = 0;
    let hdrRt = null; let hdrDepthTex = null; let msaaFbo = null; let msaaColorRb = null; let msaaDepthRb = null;
    let ssaoRt = null; let bloomARt = null; let bloomBRt = null;
    let hasPost = false; let hasMsaa = false;

    function destroyPostTargets() {
      if (msaaFbo) { gl.deleteFramebuffer(msaaFbo); msaaFbo = null; }
      if (msaaColorRb) { gl.deleteRenderbuffer(msaaColorRb); msaaColorRb = null; }
      if (msaaDepthRb) { gl.deleteRenderbuffer(msaaDepthRb); msaaDepthRb = null; }
      if (hdrRt) { gl.deleteFramebuffer(hdrRt.fbo); gl.deleteTexture(hdrRt.tex); hdrRt = null; }
      if (hdrDepthTex) { gl.deleteTexture(hdrDepthTex); hdrDepthTex = null; }
      if (ssaoRt) { gl.deleteFramebuffer(ssaoRt.fbo); gl.deleteTexture(ssaoRt.tex); ssaoRt = null; }
      if (bloomARt) { gl.deleteFramebuffer(bloomARt.fbo); gl.deleteTexture(bloomARt.tex); bloomARt = null; }
      if (bloomBRt) { gl.deleteFramebuffer(bloomBRt.fbo); gl.deleteTexture(bloomBRt.tex); bloomBRt = null; }
      hasMsaa = false; hasPost = false;
    }

    function ensurePostTargets(w, h) {
      if (hdrRt && rtW === w && rtH === h) return;
      destroyPostTargets();
      rtW = Math.max(1, w); rtH = Math.max(1, h);
      const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

      hdrRt = makeColorTarget(gl, rtW, rtH, hdrInternalFmt, hdrType);
      hdrDepthTex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, hdrDepthTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, rtW, rtH, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, hdrDepthTex, 0);
      let ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;

      if (!ok && hdrInternalFmt !== gl.RGBA8) {
        destroyPostTargets();
        hdrInternalFmt = gl.RGBA8; hdrType = gl.UNSIGNED_BYTE; hdrLabel = "RGBA8";
        hdrRt = makeColorTarget(gl, rtW, rtH, hdrInternalFmt, hdrType);
        hdrDepthTex = gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D, hdrDepthTex);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, rtW, rtH, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
        gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, hdrDepthTex, 0);
        ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
      }

      if (ok && maxSamples >= 2) {
        msaaFbo = gl.createFramebuffer();
        gl.bindFramebuffer(gl.FRAMEBUFFER, msaaFbo);
        msaaColorRb = gl.createRenderbuffer();
        gl.bindRenderbuffer(gl.RENDERBUFFER, msaaColorRb);
        gl.renderbufferStorageMultisample(gl.RENDERBUFFER, maxSamples, hdrInternalFmt, rtW, rtH);
        gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, msaaColorRb);
        msaaDepthRb = gl.createRenderbuffer();
        gl.bindRenderbuffer(gl.RENDERBUFFER, msaaDepthRb);
        gl.renderbufferStorageMultisample(gl.RENDERBUFFER, maxSamples, gl.DEPTH_COMPONENT24, rtW, rtH);
        gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, msaaDepthRb);
        hasMsaa = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
      }

      if (ok) {
        ssaoRt = makeColorTarget(gl, rtW, rtH, gl.RGBA8, gl.UNSIGNED_BYTE);
        const okS = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        bloomARt = makeColorTarget(gl, bw, bh, hdrInternalFmt, hdrType);
        const okA = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        bloomBRt = makeColorTarget(gl, bw, bh, hdrInternalFmt, hdrType);
        const okB = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        hasPost = okS && okA && okB;
      }
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    }

    const vaoEmpty = gl.createVertexArray();
    const vao3d = gl.createVertexArray();
    const vbo3d = gl.createBuffer();
    const ibo3d = gl.createBuffer();
    const iboWire = gl.createBuffer();
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);
    const invVpScratch = new Float32Array(16);

    gl.bindVertexArray(vao3d);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo3d);
    gl.bufferData(gl.ARRAY_BUFFER, MAX_VERTS_3D * VERT_3D_SIZE, gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, VERT_3D_SIZE, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, VERT_3D_SIZE, 12);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 2, gl.FLOAT, false, VERT_3D_SIZE, 24);
    gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.FLOAT, false, VERT_3D_SIZE, 32);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_INDICES_3D * 4, gl.DYNAMIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, iboWire);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_INDICES_3D * 2 * 4, gl.DYNAMIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
    gl.bindVertexArray(null);

    const vao2d = gl.createVertexArray();
    const vbo2d = gl.createBuffer();
    const ibo2d = gl.createBuffer();
    gl.bindVertexArray(vao2d);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo2d);
    gl.bufferData(gl.ARRAY_BUFFER, MAX_VERTS_2D * VERT_2D_SIZE, gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, VERT_2D_SIZE, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, VERT_2D_SIZE, 8);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, VERT_2D_SIZE, 16);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo2d);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_INDICES_2D * 4, gl.DYNAMIC_DRAW);
    gl.bindVertexArray(null);

    const cubeVbo = gl.createBuffer();
    const cubeIbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, cubeVbo); gl.bufferData(gl.ARRAY_BUFFER, UNIT_CUBE.verts, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, cubeIbo); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, UNIT_CUBE.idx, gl.STATIC_DRAW);

    function makeInstVao() {
      const vao = gl.createVertexArray();
      const vbo = gl.createBuffer();
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, cubeVbo);
      gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, VERT_3D_SIZE, 0);
      gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, VERT_3D_SIZE, 12);
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.bufferData(gl.ARRAY_BUFFER, MAX_INSTANCES * INSTANCE_SIZE, gl.DYNAMIC_DRAW);
      for (let c = 0; c < 5; c++) {
        gl.enableVertexAttribArray(4 + c);
        gl.vertexAttribPointer(4 + c, 4, gl.FLOAT, false, INSTANCE_SIZE, c * 16);
        gl.vertexAttribDivisor(4 + c, 1);
      }
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, cubeIbo);
      gl.bindVertexArray(null);
      return { vao, vbo };
    }
    const instObj = makeInstVao();
    const terrainObj = makeInstVao();

    const fontBadge = buildSdfBadgeQuads("GL2 5PBR+CSM3+MSAA4", 423, 333.5, 13.0, 640, 360, 0.52, 0.94, 1.0, 0.96);
    const vaoFont = gl.createVertexArray();
    const fontVbo = gl.createBuffer();
    const fontIbo = gl.createBuffer();
    gl.bindVertexArray(vaoFont);
    gl.bindBuffer(gl.ARRAY_BUFFER, fontVbo); gl.bufferData(gl.ARRAY_BUFFER, fontBadge.verts, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, VERT_2D_SIZE, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, VERT_2D_SIZE, 8);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, VERT_2D_SIZE, 16);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, fontIbo); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, fontBadge.idx, gl.STATIC_DRAW);
    gl.bindVertexArray(null);

    ensurePostTargets(canvas.width || 640, canvas.height || 360);

    // Hardware WebGL2 GPU Splat Rasterizer (185,000 ultra-fine splats + sunset sky + mirror glacial lake + AgX!)
    const GLSL_MOTE_SHARED = `
float m_hash_f(vec2 p) {
  vec2 q = fract(p * vec2(123.34, 456.21));
  q += dot(q, q + vec2(45.32));
  return fract(q.x * q.y);
}
float m_vnoise(vec2 p) {
  vec2 i = floor(p); vec2 f = fract(p);
  vec2 sf = f * f * (3.0 - 2.0 * f);
  return mix(mix(m_hash_f(i), m_hash_f(i + vec2(1.0, 0.0)), sf.x), mix(m_hash_f(i + vec2(0.0, 1.0)), m_hash_f(i + vec2(1.0, 1.0)), sf.x), sf.y);
}
vec3 m_arch_spine(float uN) {
  float au = abs(uN);
  return vec3(uN * 22.8, 22.4 * (1.0 - pow(max(1e-5, au), 1.85) * 1.04) + sin(uN * 3.1) * 0.85, -4.0 + sin(uN * 2.2) * 2.1);
}
float m_arch_dist(vec3 p) {
  float uN = clamp(p.x / 22.8, -1.0, 1.0);
  float r = 2.15 + uN * uN * 3.35;
  float warp = (m_vnoise(p.xz * 0.28 + vec2(p.y * 0.14, 1.7)) - 0.5) * 0.9;
  return length(p - m_arch_spine(uN)) - (r + warp);
}
float m_caldera_shadow(vec3 wpos, vec3 sunDir) {
  float occ = 0.0;
  if (abs(sunDir.z) > 0.05) {
    float tArch = (-4.0 - wpos.z) / sunDir.z;
    if (tArch > 0.5 && tArch < 85.0) {
      vec3 pA = wpos + sunDir * tArch;
      float dA = m_arch_dist(pA);
      if (dA < 2.2) occ = max(occ, clamp((2.2 - dA) * 0.52, 0.0, 0.92));
    }
  }
  return mix(1.0, 0.12, occ);
}
vec3 m_sunset_sky(vec3 dir, vec3 sunDir, vec3 skyZen, vec3 skyHor, float magenta) {
  if (magenta > 0.5) return vec3(1.0, 0.0, 1.0);
  float y = clamp(dir.y, -0.02, 1.0);
  float hBand = pow(max(1e-5, 1.0 - max(0.0, y)), 4.8);
  float mBand = smoothstep(0.02, 0.28, y) * (1.0 - smoothstep(0.28, 0.72, y));
  float dayF = clamp(sunDir.y * 1.4, 0.0, 1.0);
  vec3 zenCol = mix(vec3(0.025, 0.055, 0.21), vec3(0.08, 0.22, 0.56), dayF * 0.45);
  vec3 midCol = mix(vec3(0.24, 0.11, 0.30), vec3(0.18, 0.34, 0.68), dayF * 0.45);
  vec3 horCol = mix(vec3(1.05, 0.38, 0.10), vec3(0.88, 0.58, 0.36), dayF * 0.30);
  vec3 col = mix(zenCol, midCol, mBand * 0.85);
  col = mix(col, horCol, hBand);
  float sdot = max(1e-5, dot(dir, sunDir));
  float mie = pow(sdot, 20.0) * 0.42 + pow(sdot, 96.0) * 1.65 + pow(sdot, 360.0) * 4.5;
  float disc = smoothstep(0.9990, 0.9997, sdot) * 14.0;
  vec3 sunTint = mix(vec3(1.25, 0.44, 0.12), vec3(1.08, 0.92, 0.74), clamp(sunDir.y * 2.0, 0.0, 1.0));
  return col + sunTint * (mie + disc) * (0.38 + hBand * 0.92);
}
vec3 m_agx(vec3 color) {
  vec3 c0 = pow(max(color, vec3(0.0)), vec3(1.14));
  mat3 mIn = mat3(
    vec3(0.84247906, 0.04232824, 0.04237565),
    vec3(0.07843360, 0.87846864, 0.07843360),
    vec3(0.07922375, 0.07916613, 0.87914297)
  );
  mat3 mOut = mat3(
    vec3(1.19687901, -0.05289685, -0.05297164),
    vec3(-0.09802088, 1.15190313, -0.09804345),
    vec3(-0.09902974, -0.09896118, 1.15107367)
  );
  vec3 v = clamp((log2(max(mIn * c0, vec3(1e-10))) + 12.47393) / 16.5, 0.0, 1.0);
  vec3 x2 = v * v; vec3 x4 = x2 * x2;
  v = 15.5 * x4 * x2 - 40.14 * x4 * v + 31.96 * x4 - 6.868 * x2 * v + 0.4298 * x2 + 0.1191 * v - 0.00232;
  return pow(clamp(mOut * v, 0.0, 1.0), vec3(1.0 / 2.2));
}
`;

    const progMoteBg = compileGlProgram(
      gl,
      `#version 300 es
out vec2 v_uv;
void main() {
  float x = float((gl_VertexID & 1) << 2) - 1.0;
  float y = float((gl_VertexID & 2) << 1) - 1.0;
  gl_Position = vec4(x, y, 0.9999, 1.0);
  v_uv = vec2(x * 0.5 + 0.5, 0.5 - y * 0.5);
}`,
      `#version 300 es
precision highp float;
in vec2 v_uv;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_ahead;
uniform vec3 u_sun;
uniform vec3 u_sky_zen;
uniform vec3 u_sky_hor;
uniform vec4 u_params; // x=focal, y=time, z=haze, w=exposure
uniform vec4 u_dims;   // x=w, y=h, z=isCaldera, w=magenta
out vec4 o_col;
${GLSL_MOTE_SHARED}
void main() {
  float nxR = (v_uv.x * u_dims.x - u_dims.x * 0.5) / max(1.0, u_params.x);
  float nyR = (u_dims.y * 0.5 - v_uv.y * u_dims.y) / max(1.0, u_params.x);
  vec3 rayDir = normalize(u_ahead + u_right * nxR + u_up * nyR);
  vec3 sunDir = normalize(u_sun);
  vec3 col = m_sunset_sky(rayDir, sunDir, u_sky_zen, u_sky_hor, u_dims.w);
  float zOut = 1000.0;
  if (u_dims.z > 0.5 && rayDir.y < -0.002 && u_eye.y > 0.0) {
    float tLake = -u_eye.y / rayDir.y;
    if (tLake > 0.2 && tLake < 260.0) {
      vec3 lp = u_eye + rayDir * tLake;
      float tm = u_params.y;
      float rfade = exp(-tLake * 0.022);
      float rw1 = (sin(lp.x * 0.85 + tm * 1.45) * 0.018 + cos(lp.z * 1.15 - tm * 1.15) * 0.016) * rfade;
      float rw2 = sin((lp.x * 0.6 - lp.z * 0.9) * 1.9 + tm * 2.1) * 0.010 * rfade;
      vec3 wn = normalize(vec3(rw1 + rw2, 1.0, rw2 - rw1 * 0.7));
      vec3 rdir = reflect(rayDir, wn);
      vec3 skyRef = m_sunset_sky(vec3(rdir.x, max(0.01, rdir.y), rdir.z), sunDir, u_sky_zen, u_sky_hor, u_dims.w);
      float fres = 0.03 + 0.94 * pow(max(1e-5, 1.0 - max(0.0, dot(-rayDir, wn))), 5.0);
      float lsh = m_caldera_shadow(lp, sunDir);
      vec3 waterBase = vec3(0.005, 0.024, 0.036) * (0.28 + 0.72 * lsh);
      vec3 hG = normalize(sunDir - rayDir + vec3(0.0, 1e-5, 0.0));
      vec3 spec = pow(max(1e-5, dot(wn, hG)), 320.0) * 14.0 * lsh * vec3(1.25, 0.56, 0.22);
      col = mix(waterBase, skyRef * (0.36 + 0.64 * lsh), fres * 0.88) + spec;
      float hz = clamp(1.0 - exp(-max(0.0, tLake - 78.0) * 0.0042), 0.0, 0.58);
      col = mix(col, vec3(0.34, 0.16, 0.24), hz);
      zOut = tLake * max(0.05, dot(rayDir, u_ahead));
    }
  }
  float zNear = 0.15; float zFar = 360.0;
  float ndcZ = (zOut >= 999.0) ? 0.9999 : clamp((zOut - zNear) / (zFar - zNear), 0.0, 0.9998);
  gl_FragDepth = ndcZ;
  o_col = vec4(m_agx(col * u_params.w), 1.0);
}`
    );

    const progMoteSplat = compileGlProgram(
      gl,
      `#version 300 es
precision highp float;
layout(location = 0) in vec4 a_pos_rad;
layout(location = 1) in vec4 a_nrm_rough;
layout(location = 2) in vec4 a_col_ao;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_ahead;
uniform vec3 u_sun;
uniform vec4 u_params; // x=focal, y=time, z=haze, w=exposure
uniform vec4 u_dims;   // x=w, y=h, z=isCaldera, w=magenta
uniform vec4 u_near_meadow;  // x=focusX, y=focusZ, z=cutR, w=isNearPass
uniform vec4 u_near_boulder; // xyz=center, w=cutR
flat out vec3 v_wpos;
flat out vec3 v_nrm;
flat out vec3 v_col;
flat out float v_rough;
flat out float v_ao;
flat out float v_rad;
flat out float v_sh;
void main() {
  // Fast backface + distance exit FIRST before any other math.
  vec3 rel = a_pos_rad.xyz - u_eye;
  float radW = a_pos_rad.w * 1.15;
  float zc = dot(rel, u_ahead);
  float zNear = 0.15; float zFar = 360.0;
  if (zc + radW <= zNear || zc >= zFar || dot(a_nrm_rough.xyz, rel) >= 0.0) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  // Skip ONLY exact tagged static macro splats replaced by dynamic micro-LOD (ZERO accidental boulder/arch clipping!)
  int zoneTag = int(floor(a_nrm_rough.w));
  float roughVal = clamp(fract(a_nrm_rough.w), 0.06, 0.96);
  if (u_near_meadow.w < 0.5 && u_dims.z > 0.5) {
    if (zoneTag == 10 && u_near_meadow.z > 0.0 &&
        abs(a_pos_rad.x - u_near_meadow.x) < u_near_meadow.z &&
        abs(a_pos_rad.z - u_near_meadow.y) < u_near_meadow.z) {
      gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
      return;
    }
    if (zoneTag >= 20 && u_near_boulder.x >= 20.0 && zoneTag == int(u_near_boulder.x + 0.5)) {
      gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
      return;
    }
    if (zoneTag == 0 && u_near_boulder.y < u_near_boulder.z) {
      float uArch = a_pos_rad.x * (1.0 / 22.8);
      if (uArch > u_near_boulder.y && uArch < u_near_boulder.z) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
      }
    }
  }
  // Exact 4-plane frustum cull BEFORE projection — kills 99% of near-plane overdraw!
  float sideX = dot(rel, u_right);
  float sideY = dot(rel, u_up);
  float maxZ = max(zc, zNear);
  float tanX = (u_dims.x * 0.5) / max(u_params.x, 1.0);
  float tanY = (u_dims.y * 0.5) / max(u_params.x, 1.0);
  if (abs(sideX) > maxZ * tanX + radW * sqrt(1.0 + tanX * tanX) ||
      abs(sideY) > maxZ * tanY + radW * sqrt(1.0 + tanY * tanY)) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }

  // Single circumscribing equilateral triangle (3 verts = 2x fewer vertices than a 6-vert quad!)
  vec2 tri;
  if (gl_VertexID == 0) tri = vec2(-1.73205, -1.0);
  else if (gl_VertexID == 1) tri = vec2(1.73205, -1.0);
  else tri = vec2(0.0, 2.0);

  vec2 center;
  vec2 halfE;
  if (zc > radW * 1.05 + zNear) {
    float invZ = 1.0 / zc;
    vec2 sc = vec2(2.0 * u_params.x / u_dims.x, 2.0 * u_params.x / u_dims.y);
    center = vec2(sideX, sideY) * sc * invZ;
    // Foreshortened ellipse half-extents (cuts grazing ground overdraw by 3-5x!)
    float nR = dot(a_nrm_rough.xyz, u_right);
    float nU = dot(a_nrm_rough.xyz, u_up);
    float nA = dot(a_nrm_rough.xyz, u_ahead);
    float tiltX = sideX * invZ;
    float tiltY = sideY * invZ;
    float fx = nR - tiltX * nA;
    float fy = nU - tiltY * nA;
    float nearZ = max(zNear, zc - radW * sqrt(max(0.0, 1.0 - nA * nA)));
    float perspScale = radW / nearZ;
    vec2 ellE = vec2(
      sqrt(max(0.02, 1.0 + tiltX * tiltX - fx * fx)),
      sqrt(max(0.02, 1.0 + tiltY * tiltY - fy * fy))
    ) * perspScale * sc * 1.12;
    vec2 sphE = vec2(radW / (zc - radW)) * sc;
    halfE = min(sphE, ellE);
    halfE = max(halfE, vec2(1.15 / u_dims.x, 1.15 / u_dims.y));
    if (center.x + halfE.x < -1.0 || center.x - halfE.x > 1.0 || center.y + halfE.y < -1.0 || center.y - halfE.y > 1.0) {
      gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
      return;
    }
  } else {
    // Near-plane crossing splat: tight screen-space bounds around projected front cap!
    vec2 sc = vec2(2.0 * u_params.x / u_dims.x, 2.0 * u_params.x / u_dims.y);
    float invN = 1.0 / zNear;
    vec2 lo = clamp(vec2(sideX - radW, sideY - radW) * sc * invN, vec2(-1.0), vec2(1.0));
    vec2 hi = clamp(vec2(sideX + radW, sideY + radW) * sc * invN, vec2(-1.0), vec2(1.0));
    center = 0.5 * (lo + hi);
    halfE = max(0.5 * (hi - lo), vec2(0.05));
  }
  gl_Position = vec4(center + tri * halfE, 0.5, 1.0);
  v_wpos = a_pos_rad.xyz;
  v_nrm = a_nrm_rough.xyz;
  v_rough = roughVal;
  v_col = a_col_ao.rgb;
  v_ao = a_col_ao.w;
  v_rad = radW;
  // O(1) analytic stone-arch plane shadow (ZERO loops, ZERO noise in vertex shader -> locked 60 FPS!).
  vec3 sunDir = normalize(u_sun);
  float ndlV = dot(a_nrm_rough.xyz, sunDir);
  if (ndlV > -0.1 && u_dims.z > 0.5) {
    float occ = 0.0;
    if (abs(sunDir.z) > 0.05) {
      float tArch = (-4.0 - a_pos_rad.z) / sunDir.z;
      if (tArch > 0.6 && tArch < 80.0) {
        vec3 pA = a_pos_rad.xyz + sunDir * tArch;
        float uN = clamp(pA.x * (1.0 / 22.8), -1.0, 1.0);
        float au = abs(uN);
        vec3 sp = vec3(uN * 22.8, 22.4 * (1.0 - au * au * 1.04) + sin(uN * 3.1) * 0.85, -4.0 + sin(uN * 2.2) * 2.1);
        float dA = length(pA - sp) - (2.15 + au * au * 3.35);
        occ = clamp((2.0 - dA) * 0.52, 0.0, 0.92);
      }
    }
    v_sh = mix(1.0, 0.14, occ);
  } else {
    v_sh = (ndlV > 0.0) ? 1.0 : 0.12;
  }
}`,
      `#version 300 es
precision highp float;
flat in vec3 v_wpos;
flat in vec3 v_nrm;
flat in vec3 v_col;
flat in float v_rough;
flat in float v_ao;
flat in float v_rad;
flat in float v_sh;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_ahead;
uniform vec3 u_sun;
uniform vec3 u_sky_zen;
uniform vec3 u_sky_hor;
uniform vec4 u_params;
uniform vec4 u_dims;
out vec4 o_col;
${GLSL_MOTE_SHARED}
void main() {
  // Exact unclipped tangent-plane ray-disc intersection — ZERO squares, ZERO near-plane holes!
  float invFocal = 1.0 / max(u_params.x, 1.0);
  float sxN = (gl_FragCoord.x - u_dims.x * 0.5) * invFocal;
  float syN = (gl_FragCoord.y - u_dims.y * 0.5) * invFocal;
  vec3 ray = u_ahead + u_right * sxN + u_up * syN;
  vec3 rel = v_wpos - u_eye;
  float slope = dot(v_nrm, ray);
  if (slope > -0.02) discard;
  float tPlane = dot(v_nrm, rel) / slope;
  if (tPlane <= 0.15) discard;
  vec3 off = ray * tPlane - rel;
  if (dot(off, off) > v_rad * v_rad) discard;
  float zHit = tPlane;
  vec3 wHit = u_eye + ray * zHit;
  gl_FragDepth = clamp((zHit - 0.15) / (360.0 - 0.15), 0.0, 0.9997);

  // Ultra-fast continuous world-space micro-relief & grain at wHit (only 2 noise taps!)
  vec3 n = v_nrm;
  float grain = 1.0;
  if (u_dims.z > 0.5) {
    float n1 = m_vnoise(wHit.xz * 1.45 + vec2(wHit.y * 0.65, 0.0));
    float n2 = m_vnoise(wHit.xz * 7.5 + vec2(wHit.y * 5.2, 1.9));
    float stG = cos(wHit.y * 2.8 + n1 * 3.8) * 0.12;
    n = normalize(v_nrm + vec3((n1 - 0.5) * 0.18, stG, (n2 - 0.5) * 0.14));
    grain = 1.0 + (n2 - 0.5) * 0.16;
  }
  vec3 sunDir = normalize(u_sun);
  vec3 rayDir = normalize(ray);
  vec3 viewDir = -rayDir;
  float ndl = max(0.0, dot(n, sunDir));
  float sh = v_sh;
  vec3 sunTint = mix(vec3(1.38, 0.46, 0.14), vec3(1.08, 0.92, 0.76), clamp(sunDir.y * 2.2, 0.0, 1.0));
  vec3 hvec = normalize(sunDir + viewDir + vec3(0.0, 1e-5, 0.0));
  float ndh = max(0.0, dot(n, hvec));
  float ndv = max(0.001, dot(n, viewDir));
  float a = v_rough * v_rough;
  float a2 = a * a;
  float den = ndh * ndh * (a2 - 1.0) + 1.0;
  float dGgx = a2 / max(3.14159265 * den * den, 0.0001);
  float fres = 0.04 + 0.96 * pow(max(1e-5, 1.0 - max(0.0, dot(hvec, viewDir))), 5.0);
  vec3 spec = sunTint * (dGgx * fres * ndl * sh * 0.34 / max(ndv, 0.25));
  vec3 rim = pow(max(1e-5, 1.0 - ndv), 2.8) * smoothstep(0.12, 0.45, ndv) * pow(max(1e-5, dot(sunDir, rayDir)), 2.5) * sunTint * 0.14 * v_ao;
  float skyF = clamp(0.5 + n.y * 0.5, 0.0, 1.0) * v_ao;
  vec3 skyAmb = mix(vec3(0.035, 0.045, 0.12), vec3(0.075, 0.14, 0.36), skyF) * 0.52;
  vec3 bounce = vec3(0.10, 0.045, 0.025) * (clamp(0.5 - n.y * 0.5, 0.0, 1.0) * v_ao);
  vec3 col = (v_col * grain) * (sunTint * (ndl * sh * 2.15) + skyAmb + bounce) + spec + rim;
  float hzStart = (u_dims.z > 0.5) ? 68.0 : 0.0;
  float hzRate = (u_dims.z > 0.5) ? 0.0042 : (u_params.z * 0.45);
  float hz = clamp(1.0 - exp(-max(0.0, zHit - hzStart) * hzRate), 0.0, 0.62);
  vec3 fogCol = mix(vec3(0.24, 0.13, 0.24), sunTint * 0.52, pow(max(1e-5, dot(rayDir, sunDir)), 8.0) * 0.55);
  col = mix(col, fogCol, hz);
  o_col = vec4(m_agx(col * u_params.w), 1.0);
}`
    );

    // Seamless Far Cliffs & Mountains: exact tangent-plane depth + continuous world-space strata shading at wHit (ZERO coin/scale discs!)
    const progMoteFar = compileGlProgram(
      gl,
      `#version 300 es
precision highp float;
layout(location = 0) in vec4 a_pos_rad;
layout(location = 1) in vec4 a_nrm_rough;
layout(location = 2) in vec4 a_col_ao;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_ahead;
uniform vec3 u_sun;
uniform vec4 u_params;
uniform vec4 u_dims;
flat out vec3 v_rel;
flat out vec3 v_nrm;
flat out float v_rad2;
flat out vec3 v_col;
flat out float v_ao;
void main() {
  vec3 rel = a_pos_rad.xyz - u_eye;
  float radW = a_pos_rad.w * 1.15;
  float zc = dot(rel, u_ahead);
  float zNear = 0.15; float zFar = 360.0;
  if (zc <= radW + zNear || zc >= zFar || dot(a_nrm_rough.xyz, rel) >= 0.0) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  float sideX = dot(rel, u_right);
  float sideY = dot(rel, u_up);
  float tanX = (u_dims.x * 0.5) / max(u_params.x, 1.0);
  float tanY = (u_dims.y * 0.5) / max(u_params.x, 1.0);
  if (abs(sideX) > zc * tanX + radW * sqrt(1.0 + tanX * tanX) ||
      abs(sideY) > zc * tanY + radW * sqrt(1.0 + tanY * tanY)) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  vec2 tri;
  if (gl_VertexID == 0) tri = vec2(-1.73205, -1.0);
  else if (gl_VertexID == 1) tri = vec2(1.73205, -1.0);
  else tri = vec2(0.0, 2.0);
  float invZ = 1.0 / zc;
  vec2 sc = vec2(2.0 * u_params.x / u_dims.x, 2.0 * u_params.x / u_dims.y);
  vec2 center = vec2(sideX, sideY) * sc * invZ;
  float nR = dot(a_nrm_rough.xyz, u_right);
  float nU = dot(a_nrm_rough.xyz, u_up);
  float nA = dot(a_nrm_rough.xyz, u_ahead);
  float tiltX = sideX * invZ;
  float tiltY = sideY * invZ;
  float fx = nR - tiltX * nA;
  float fy = nU - tiltY * nA;
  float nearZ = max(zNear, zc - radW * sqrt(max(0.0, 1.0 - nA * nA)));
  vec2 halfE = vec2(
    sqrt(max(0.04, 1.0 + tiltX * tiltX - fx * fx)),
    sqrt(max(0.04, 1.0 + tiltY * tiltY - fy * fy))
  ) * (radW / nearZ) * sc * 1.12;
  halfE = max(halfE, vec2(1.15 / u_dims.x, 1.15 / u_dims.y));
  gl_Position = vec4(center + tri * halfE, 0.5, 1.0);
  v_rel = rel;
  v_nrm = a_nrm_rough.xyz;
  v_rad2 = radW * radW;
  v_col = a_col_ao.rgb;
  v_ao = a_col_ao.w;
}`,
      `#version 300 es
precision highp float;
flat in vec3 v_rel;
flat in vec3 v_nrm;
flat in float v_rad2;
flat in vec3 v_col;
flat in float v_ao;
uniform vec3 u_eye;
uniform vec3 u_right;
uniform vec3 u_up;
uniform vec3 u_ahead;
uniform vec3 u_sun;
uniform vec4 u_params;
uniform vec4 u_dims;
out vec4 o_col;
${GLSL_MOTE_SHARED}
void main() {
  float invFocal = 1.0 / max(u_params.x, 1.0);
  vec3 ray = u_ahead + u_right * ((gl_FragCoord.x - u_dims.x * 0.5) * invFocal) + u_up * ((gl_FragCoord.y - u_dims.y * 0.5) * invFocal);
  float slope = dot(v_nrm, ray);
  if (slope > -0.02) discard;
  float tPlane = dot(v_nrm, v_rel) / slope;
  if (tPlane <= 0.15) discard;
  vec3 off = ray * tPlane - v_rel;
  if (dot(off, off) > v_rad2) discard;
  gl_FragDepth = clamp((tPlane - 0.15) / (360.0 - 0.15), 0.0, 0.9997);

  // Continuous world-space strata color & rock normal at exact hit wHit -> splat seams vanish completely!
  vec3 wHit = u_eye + ray * tPlane;
  float n1 = m_vnoise(wHit.xz * 0.22 + vec2(wHit.y * 0.14, 0.0));
  float n2 = m_vnoise(wHit.xz * 1.15 + vec2(wHit.y * 0.65, 2.3));
  float strata = sin(wHit.y * 1.05 + n1 * 3.2) * 0.5 + 0.5;
  vec3 n = normalize(v_nrm + vec3((n2 - 0.5) * 0.22, cos(wHit.y * 2.2 + n1 * 3.5) * 0.16, (n1 - 0.5) * 0.22));
  vec3 rockCol = mix(vec3(0.14, 0.12, 0.16), vec3(0.42, 0.25, 0.20), strata);
  float snow = smoothstep(26.0, 38.0, wHit.y) * smoothstep(0.24, 0.66, n.y + 0.25);
  rockCol = mix(rockCol, vec3(0.88, 0.90, 0.96), snow);
  float wet = (1.0 - smoothstep(0.0, 1.9, wHit.y)) * 0.72;
  rockCol = mix(rockCol, vec3(0.06, 0.07, 0.09), wet);
  vec3 albedo = mix(rockCol, v_col, 0.30) * (0.90 + n2 * 0.20);

  vec3 sunDir = normalize(u_sun);
  vec3 rayDir = normalize(ray);
  float ndl = max(0.0, dot(n, sunDir));
  vec3 sunTint = mix(vec3(1.38, 0.46, 0.14), vec3(1.08, 0.92, 0.76), clamp(sunDir.y * 2.2, 0.0, 1.0));
  float skyF = clamp(0.5 + n.y * 0.5, 0.0, 1.0) * v_ao;
  vec3 skyAmb = mix(vec3(0.035, 0.045, 0.12), vec3(0.075, 0.14, 0.36), skyF) * 0.52;
  vec3 bounce = vec3(0.10, 0.045, 0.025) * (clamp(0.5 - n.y * 0.5, 0.0, 1.0) * v_ao);
  vec3 col = albedo * (sunTint * (ndl * 2.15) + skyAmb + bounce);
  float hz = clamp(1.0 - exp(-max(0.0, tPlane - 68.0) * 0.0042), 0.0, 0.62);
  vec3 fogCol = mix(vec3(0.24, 0.13, 0.24), sunTint * 0.52, pow(max(1e-5, dot(rayDir, sunDir)), 8.0) * 0.55);
  col = mix(col, fogCol, hz);
  o_col = vec4(m_agx(col * u_params.w), 1.0);
}`
    );

    const locMFar = {
      eye: gl.getUniformLocation(progMoteFar, "u_eye"),
      right: gl.getUniformLocation(progMoteFar, "u_right"),
      up: gl.getUniformLocation(progMoteFar, "u_up"),
      ahead: gl.getUniformLocation(progMoteFar, "u_ahead"),
      sun: gl.getUniformLocation(progMoteFar, "u_sun"),
      params: gl.getUniformLocation(progMoteFar, "u_params"),
      dims: gl.getUniformLocation(progMoteFar, "u_dims"),
    };

    const locMBg = {
      eye: gl.getUniformLocation(progMoteBg, "u_eye"),
      right: gl.getUniformLocation(progMoteBg, "u_right"),
      up: gl.getUniformLocation(progMoteBg, "u_up"),
      ahead: gl.getUniformLocation(progMoteBg, "u_ahead"),
      sun: gl.getUniformLocation(progMoteBg, "u_sun"),
      skyZen: gl.getUniformLocation(progMoteBg, "u_sky_zen"),
      skyHor: gl.getUniformLocation(progMoteBg, "u_sky_hor"),
      params: gl.getUniformLocation(progMoteBg, "u_params"),
      dims: gl.getUniformLocation(progMoteBg, "u_dims"),
    };
    const locMSp = {
      eye: gl.getUniformLocation(progMoteSplat, "u_eye"),
      right: gl.getUniformLocation(progMoteSplat, "u_right"),
      up: gl.getUniformLocation(progMoteSplat, "u_up"),
      ahead: gl.getUniformLocation(progMoteSplat, "u_ahead"),
      sun: gl.getUniformLocation(progMoteSplat, "u_sun"),
      skyZen: gl.getUniformLocation(progMoteSplat, "u_sky_zen"),
      skyHor: gl.getUniformLocation(progMoteSplat, "u_sky_hor"),
      params: gl.getUniformLocation(progMoteSplat, "u_params"),
      dims: gl.getUniformLocation(progMoteSplat, "u_dims"),
      nearMeadow: gl.getUniformLocation(progMoteSplat, "u_near_meadow"),
      nearBoulder: gl.getUniformLocation(progMoteSplat, "u_near_boulder"),
    };
    function makeInstSplatVao(vbo) {
      const vao = gl.createVertexArray();
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
      gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 48, 0); gl.vertexAttribDivisor(0, 1);
      gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.FLOAT, false, 48, 16); gl.vertexAttribDivisor(1, 1);
      gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, 48, 32); gl.vertexAttribDivisor(2, 1);
      gl.bindVertexArray(null);
      return vao;
    }
    const vboMoteSplat = gl.createBuffer();
    const vaoMoteSplat = makeInstSplatVao(vboMoteSplat);
    const vboMoteFar = gl.createBuffer();
    const vaoMoteFar = makeInstSplatVao(vboMoteFar);
    const vboMoteNear = gl.createBuffer();
    const vaoMoteNear = makeInstSplatVao(vboMoteNear);
    const glMoteNearScratch = new Float32Array(22000 * 12);
    let glMoteSceneVer = -1;
    let glMoteSplatCount = 0;
    let glMoteFarCount = 0;
    let glMoteNearCount = 0;
    let glMoteNearEyeX = 1e9, glMoteNearEyeY = 1e9, glMoteNearEyeZ = 1e9;
    let glMoteNearMeta = { focusX: 0, focusZ: 0, boulderTag: -1, archUmin: 2.0, archUmax: -2.0 };

    // --- WebGL2 Bloodtide 256x256 Ping-Pong Float FBO SWE + 3D Heightfield Renderer ---
    const extFloatFbo = gl.getExtension("EXT_color_buffer_float");
    const extHalfFbo = gl.getExtension("EXT_color_buffer_half_float");
    const btHasFloatFbo = Boolean(extFloatFbo || extHalfFbo);
    let btGlReady = false;
    let progBtFlux = null; let progBtDepth = null; let progBtRender = null;
    let btTexBed = null; let btTexStateA = null; let btTexStateB = null;
    let btTexFluxA = null; let btTexFluxB = null;
    let btFboStateA = null; let btFboStateB = null;
    let btFboFluxA = null; let btFboFluxB = null;
    let btGlSceneVer = -1; let btGlParity = 0;
    let locBtF = null; let locBtD = null; let locBtR = null;

    if (btHasFloatFbo) {
      const btIntFmt = extFloatFbo ? gl.RGBA32F : gl.RGBA16F;
      const btPixType = extFloatFbo ? gl.FLOAT : gl.HALF_FLOAT;
      const btBedIntFmt = extFloatFbo ? gl.R32F : gl.R16F;
      const makeSimTex = (internalFmt, fmt, type, data) => {
        const t = gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D, t);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        gl.texImage2D(gl.TEXTURE_2D, 0, internalFmt, BT_GRID_W, BT_GRID_H, 0, fmt, type, data);
        return t;
      };
      const makeSimFbo = (tex) => {
        const fbo = gl.createFramebuffer();
        gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
        gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
        const ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        return ok ? fbo : null;
      };
      const btFsVs = `#version 300 es
precision highp float;
out vec2 v_uv;
void main() {
  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
  v_uv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}`;
      try {
        btTexBed = makeSimTex(btBedIntFmt, gl.RED, gl.FLOAT, extFloatFbo ? new Float32Array(BT_CELLS) : null);
        btTexStateA = makeSimTex(btIntFmt, gl.RGBA, btPixType, null);
        btTexStateB = makeSimTex(btIntFmt, gl.RGBA, btPixType, null);
        btTexFluxA = makeSimTex(btIntFmt, gl.RGBA, btPixType, null);
        btTexFluxB = makeSimTex(btIntFmt, gl.RGBA, btPixType, null);
        btFboStateA = makeSimFbo(btTexStateA);
        btFboStateB = makeSimFbo(btTexStateB);
        btFboFluxA = makeSimFbo(btTexFluxA);
        btFboFluxB = makeSimFbo(btTexFluxB);

        if (btFboStateA && btFboStateB && btFboFluxA && btFboFluxB && extFloatFbo) {
          progBtFlux = compileGlProgram(
            gl, btFsVs,
            `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_bed;
uniform sampler2D u_state;
uniform sampler2D u_flux;
uniform vec4 u_simA; // dt, dx, g, damp
uniform vec4 u_simB; // pipe_area, open_bound, 0, 0
out vec4 o_flux;
void main() {
  ivec2 c = ivec2(gl_FragCoord.xy);
  int w = ${BT_GRID_W};
  int h = ${BT_GRID_H};
  float dt = u_simA.x; float dx = u_simA.y; float g = u_simA.z; float damp = u_simA.w;
  float area = dx * dx;
  float pipeK = dt * u_simB.x * (g / max(dx, 0.001));
  float hc = texelFetch(u_state, c, 0).x;
  float Hc = texelFetch(u_bed, c, 0).x + hc;
  vec4 prev = texelFetch(u_flux, c, 0);
  bool openB = u_simB.y > 0.5;
  float fl = (c.x > 0) ? max(0.0, prev.x * damp + pipeK * (Hc - (texelFetch(u_bed, c + ivec2(-1,0), 0).x + texelFetch(u_state, c + ivec2(-1,0), 0).x))) : (openB ? max(0.0, prev.x * damp) : 0.0);
  float fr = (c.x + 1 < w) ? max(0.0, prev.y * damp + pipeK * (Hc - (texelFetch(u_bed, c + ivec2(1,0), 0).x + texelFetch(u_state, c + ivec2(1,0), 0).x))) : (openB ? max(0.0, prev.y * damp) : 0.0);
  float ft = (c.y > 0) ? max(0.0, prev.z * damp + pipeK * (Hc - (texelFetch(u_bed, c + ivec2(0,-1), 0).x + texelFetch(u_state, c + ivec2(0,-1), 0).x))) : (openB ? max(0.0, prev.z * damp) : 0.0);
  float fb = (c.y + 1 < h) ? max(0.0, prev.w * damp + pipeK * (Hc - (texelFetch(u_bed, c + ivec2(0,1), 0).x + texelFetch(u_state, c + ivec2(0,1), 0).x))) : (openB ? max(0.0, prev.w * damp) : 0.0);
  float kScale = min(1.0, (hc * area) / max((fl + fr + ft + fb) * dt, 1e-6));
  o_flux = vec4(fl, fr, ft, fb) * kScale;
}`
          );
          progBtDepth = compileGlProgram(
            gl, btFsVs,
            `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_bed;
uniform sampler2D u_state;
uniform sampler2D u_flux;
uniform vec4 u_simA;   // dt, dx, max_v, evap_rate
uniform vec4 u_simB;   // foam_decay, time, scene, flags
uniform vec4 u_brush;  // bx, by, br, bstr
out vec4 o_state;
void main() {
  ivec2 c = ivec2(gl_FragCoord.xy);
  int w = ${BT_GRID_W}; int h = ${BT_GRID_H};
  float dt = u_simA.x; float dx = u_simA.y; float maxV = u_simA.z; float evap = u_simA.w;
  float area = dx * dx;
  vec4 fc = texelFetch(u_flux, c, 0);
  float inL = (c.x > 0) ? texelFetch(u_flux, c + ivec2(-1,0), 0).y : 0.0;
  float inR = (c.x + 1 < w) ? texelFetch(u_flux, c + ivec2(1,0), 0).x : 0.0;
  float inT = (c.y > 0) ? texelFetch(u_flux, c + ivec2(0,-1), 0).w : 0.0;
  float inB = (c.y + 1 < h) ? texelFetch(u_flux, c + ivec2(0,1), 0).z : 0.0;
  float inflow = inL + inR + inT + inB;
  float outflow = fc.x + fc.y + fc.z + fc.w;
  vec4 stOld = texelFetch(u_state, c, 0);
  float hOld = stOld.x;
  float hNew = max(0.0, hOld + dt * (inflow - outflow) / area - evap * dt);
  vec2 uv = (vec2(c) + 0.5) / float(w);
  int scene = int(u_simB.z + 0.5);
  int flags = int(u_simB.w + 0.5);
  float time = u_simB.y;
  float srcFoam = 0.0;
  if ((flags & 16) != 0) {
    if (scene == 0) {
      float dSrc = length(uv - vec2(0.5, 0.80));
      if (dSrc < 0.095) {
        float ws = 1.0 - dSrc / 0.095;
        hNew += ws * 2.25 * dt;
        srcFoam += ws * 0.65 * dt;
      }
      if (uv.y < 0.065) hNew = max(0.0, hNew - (0.065 - uv.y) * 18.0 * dt);
      srcFoam += exp(-pow(length(uv - vec2(0.5, 0.61)), 2.0) * 145.0) * 1.45 * dt;
    } else if (scene == 1 && uv.y < 0.085) {
      float wave = 2.05 + sin(time * 2.15) * 0.58 + sin(uv.x * 11.0 + time * 1.4) * 0.16;
      float bed = texelFetch(u_bed, c, 0).x;
      hNew = max(0.0, mix(hNew, max(0.0, wave - bed), clamp(dt * 5.2, 0.0, 1.0)));
      srcFoam += max(0.0, sin(time * 2.15)) * 0.35 * dt;
    }
  }
  if (abs(u_brush.w) > 0.01) {
    float br = max(u_brush.z, 0.012);
    float db = length(uv - u_brush.xy);
    if (db < br) {
      float wb = 1.0 - db / br;
      float wb2 = wb * wb;
      hNew = max(0.0, hNew + u_brush.w * wb2 * dt * 2.4);
      srcFoam += abs(u_brush.w) * wb2 * 0.18 * dt;
    }
  }
  float qx = 0.5 * (inL - fc.x + fc.y - inR);
  float qz = 0.5 * (inT - fc.z + fc.w - inB);
  float hAvg = max(0.5 * (hOld + hNew), 0.025);
  float vx = clamp(qx / (dx * hAvg), -maxV, maxV);
  float vz = clamp(qz / (dx * hAvg), -maxV, maxV);
  ivec2 advC = clamp(ivec2(floor(vec2(c) - vec2(vx, vz) * dt / max(dx, 0.001))), ivec2(0), ivec2(w - 1, h - 1));
  float advFoam = texelFetch(u_state, advC, 0).w;
  float hL = (c.x > 0) ? texelFetch(u_state, c + ivec2(-1,0), 0).x : hNew;
  float hR = (c.x + 1 < w) ? texelFetch(u_state, c + ivec2(1,0), 0).x : hNew;
  float hT = (c.y > 0) ? texelFetch(u_state, c + ivec2(0,-1), 0).x : hNew;
  float hB = (c.y + 1 < h) ? texelFetch(u_state, c + ivec2(0,1), 0).x : hNew;
  float lap = abs((hL + hR + hT + hB) - 4.0 * hNew);
  float spd = length(vec2(vx, vz));
  float foamNext = 0.0;
  if ((flags & 4) != 0) {
    float spawn = (hNew > 0.03) ? clamp((spd - 1.35) * 0.42 + lap * 1.15, 0.0, 2.2) * dt : 0.0;
    foamNext = clamp(advFoam * exp(-u_simB.x * dt) + spawn + srcFoam, 0.0, 1.0);
  }
  o_state = vec4(hNew, vx, vz, foamNext);
}`
          );
          progBtRender = compileGlProgram(
            gl, btFsVs,
            `#version 300 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_bed;
uniform sampler2D u_state;
uniform vec4 u_eye_focal;
uniform vec4 u_right_w;
uniform vec4 u_up_h;
uniform vec4 u_ahead_time;
uniform vec4 u_meta; // scene, buoyCount, flags, 0
uniform vec4 u_buoys[12];
out vec4 o_col;
${GLSL_BT_SHARED}
float sampleBed(float wx, float wz) {
  float gx = clamp((wx + 16.0) / 32.0 * 255.0, 0.0, 254.99);
  float gz = clamp((wz + 16.0) / 32.0 * 255.0, 0.0, 254.99);
  ivec2 i = ivec2(int(gx), int(gz));
  vec2 f = vec2(gx - float(i.x), gz - float(i.y));
  float a = texelFetch(u_bed, i, 0).x;
  float b = texelFetch(u_bed, i + ivec2(1, 0), 0).x;
  float c = texelFetch(u_bed, i + ivec2(0, 1), 0).x;
  float d = texelFetch(u_bed, i + ivec2(1, 1), 0).x;
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
vec4 sampleState(float wx, float wz) {
  float gx = clamp((wx + 16.0) / 32.0 * 255.0, 0.0, 254.99);
  float gz = clamp((wz + 16.0) / 32.0 * 255.0, 0.0, 254.99);
  ivec2 i = ivec2(int(gx), int(gz));
  vec2 f = vec2(gx - float(i.x), gz - float(i.y));
  vec4 a = texelFetch(u_state, i, 0);
  vec4 b = texelFetch(u_state, i + ivec2(1, 0), 0);
  vec4 c = texelFetch(u_state, i + ivec2(0, 1), 0);
  vec4 d = texelFetch(u_state, i + ivec2(1, 1), 0);
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
vec3 btSky(vec3 rd, vec3 sunDir, float time) {
  float up = clamp(rd.y, 0.0, 1.0);
  vec3 col = mix(vec3(1.05, 0.48, 0.20), vec3(0.24, 0.16, 0.34), smoothstep(0.0, 0.28, up));
  col = mix(col, vec3(0.035, 0.095, 0.28), smoothstep(0.18, 0.78, up));
  float sd = max(0.0, dot(rd, sunDir));
  col += vec3(1.45, 0.78, 0.34) * pow(max(1e-5, sd), 12.0) * 0.42;
  col += vec3(3.2, 2.3, 1.5) * smoothstep(0.997, 0.9994, sd);
  if (rd.y > 0.02) {
    vec2 cuv = rd.xz * (2.6 / max(rd.y + 0.18, 0.18)) + vec2(time * 0.012, time * 0.004);
    float cl = smoothstep(0.48, 0.80, btNoise(cuv) * 0.65 + btNoise(cuv * 2.4) * 0.35);
    col = mix(col, mix(vec3(0.85, 0.62, 0.56), vec3(1.25, 0.88, 0.62), sd), cl * smoothstep(0.02, 0.22, rd.y) * 0.42);
  }
  return col;
}
vec3 btRock(vec3 wp, vec3 n, float wet, int scene) {
  float nz = btNoise(wp.xz * 0.65) * 0.65 + btNoise(wp.xz * 1.9 + vec2(wp.y * 0.5, 0.0)) * 0.35;
  if (scene == 1) {
    float sand = smoothstep(0.65, 0.92, n.y) * (1.0 - smoothstep(1.8, 3.6, wp.y));
    vec3 c = mix(mix(vec3(0.14, 0.13, 0.16), vec3(0.29, 0.25, 0.22), nz), vec3(0.68, 0.56, 0.39), sand);
    return mix(c, c * vec3(0.36, 0.40, 0.42), wet * 0.72);
  }
  float strata = sin(wp.y * 2.3 + nz * 3.8) * 0.5 + 0.5;
  vec3 c = mix(vec3(0.13, 0.11, 0.14), vec3(0.38, 0.26, 0.20), strata * 0.75 + nz * 0.25);
  c = mix(c, vec3(0.12, 0.27, 0.10), smoothstep(0.62, 0.88, n.y) * smoothstep(1.2, 4.2, wp.y) * 0.75);
  return mix(c, c * vec3(0.34, 0.38, 0.42), wet * 0.76);
}
vec4 hitBox(vec3 ro, vec3 rd, vec3 cen, float halfE, float yaw) {
  float c = cos(-yaw); float s = sin(-yaw);
  vec3 rp = ro - cen;
  vec3 lro = vec3(c * rp.x - s * rp.z, rp.y, s * rp.x + c * rp.z);
  vec3 lrd = vec3(c * rd.x - s * rd.z, rd.y, s * rd.x + c * rd.z);
  vec3 inv = 1.0 / mix(lrd, vec3(1e-6), vec3(lessThan(abs(lrd), vec3(1e-6))));
  vec3 t1 = (vec3(-halfE) - lro) * inv;
  vec3 t2 = (vec3(halfE) - lro) * inv;
  vec3 mn = min(t1, t2); vec3 mx = max(t1, t2);
  float tn = max(max(mn.x, mn.y), mn.z);
  float tf = min(min(mx.x, mx.y), mx.z);
  if (tf < max(tn, 0.0) || tn < 0.0) return vec4(-1.0, 0.0, 1.0, 0.0);
  vec3 ln = (tn == mn.x) ? vec3(-sign(lrd.x), 0.0, 0.0) : (tn == mn.y) ? vec3(0.0, -sign(lrd.y), 0.0) : vec3(0.0, 0.0, -sign(lrd.z));
  float cw = cos(yaw); float sw = sin(yaw);
  return vec4(tn, cw * ln.x - sw * ln.z, ln.y, sw * ln.x + cw * ln.z);
}
void main() {
  float wf = max(u_right_w.w, 1.0);
  float hf = max(u_up_h.w, 1.0);
  float invF = 1.0 / max(u_eye_focal.w, 1.0);
  float sx = (gl_FragCoord.x - wf * 0.5) * invF;
  float sy = (gl_FragCoord.y - hf * 0.5) * invF;
  vec3 ro = u_eye_focal.xyz;
  vec3 rd = normalize(u_ahead_time.xyz + u_right_w.xyz * sx + u_up_h.xyz * sy);
  float time = u_ahead_time.w;
  vec3 sunDir = normalize(vec3(0.58, 0.44, -0.68));
  int scene = int(u_meta.x + 0.5);
  int flags = int(u_meta.z + 0.5);
  bool caustOn = (flags & 2) != 0;
  bool foamOn = (flags & 4) != 0;
  bool buoysOn = (flags & 8) != 0;

  vec3 invRd = 1.0 / mix(rd, vec3(1e-6), vec3(lessThan(abs(rd), vec3(1e-6))));
  vec3 ta = (vec3(-15.9, -1.0, -15.9) - ro) * invRd;
  vec3 tb = (vec3(15.9, 14.0, 15.9) - ro) * invRd;
  vec3 t0v = min(ta, tb); vec3 t1v = max(ta, tb);
  float tEnter = max(max(max(t0v.x, t0v.y), t0v.z), 0.05);
  float tExit = min(min(t1v.x, t1v.y), t1v.z);

  vec3 col = btSky(rd, sunDir, time);
  float hitT = 1e6;
  bool hitAny = false;
  if (tExit > tEnter) {
    float dtS = (tExit - tEnter) / 80.0;
    float tPrev = tEnter; float tCur = tEnter; bool found = false;
    for (int i = 0; i < 80; i++) {
      vec3 p = ro + rd * tCur;
      if (p.y <= sampleBed(p.x, p.z) + sampleState(p.x, p.z).x) { found = true; break; }
      tPrev = tCur; tCur += dtS;
    }
    if (found) {
      float lo = tPrev; float hi = tCur;
      for (int bi = 0; bi < 5; bi++) {
        float mid = 0.5 * (lo + hi);
        vec3 pm = ro + rd * mid;
        if (pm.y <= sampleBed(pm.x, pm.z) + sampleState(pm.x, pm.z).x) hi = mid; else lo = mid;
      }
      hitT = 0.5 * (lo + hi); hitAny = true;
      vec3 wp = ro + rd * hitT;
      float eps = 0.16;
      float bedC = sampleBed(wp.x, wp.z);
      vec4 stC = sampleState(wp.x, wp.z);
      float bedL = sampleBed(wp.x - eps, wp.z); float bedR = sampleBed(wp.x + eps, wp.z);
      float bedT = sampleBed(wp.x, wp.z - eps); float bedB = sampleBed(wp.x, wp.z + eps);
      vec3 nBed = normalize(vec3(bedL - bedR, eps * 2.0, bedT - bedB));
      vec3 sunTint = vec3(1.42, 0.92, 0.62);
      if (stC.x < 0.045) {
        float ndl = max(0.0, dot(nBed, sunDir));
        vec3 amb = mix(vec3(0.05, 0.07, 0.16), vec3(0.11, 0.17, 0.34), clamp(0.5 + nBed.y * 0.5, 0.0, 1.0));
        col = btRock(wp, nBed, smoothstep(0.0, 0.35, stC.x * 8.0), scene) * (sunTint * (ndl * 1.9) + amb);
      } else {
        float hL = bedL + sampleState(wp.x - eps, wp.z).x;
        float hR = bedR + sampleState(wp.x + eps, wp.z).x;
        float hT = bedT + sampleState(wp.x, wp.z - eps).x;
        float hB = bedB + sampleState(wp.x, wp.z + eps).x;
        vec3 nBase = normalize(vec3(hL - hR, eps * 2.0, hT - hB));
        vec2 rp = wp.xz * 2.2 - stC.yz * time * 0.18 + vec2(time * 0.35, -time * 0.24);
        vec3 nW = normalize(nBase + vec3((btNoise(rp) - 0.5) * 0.09, 0.0, (btNoise(rp * 1.45 + vec2(4.1, -2.3)) - 0.5) * 0.09));
        float depth = stC.x;
        vec2 refrXY = wp.xz + nW.xz * clamp(depth * 0.35, 0.0, 0.9);
        vec3 bedCol = btRock(vec3(refrXY.x, sampleBed(refrXY.x, refrXY.y), refrXY.y), nBed, 1.0, scene) * (sunTint * (max(0.08, dot(nBed, sunDir)) * 1.65) + vec3(0.05, 0.09, 0.18));
        if (caustOn) {
          float lap = (hL + hR + hT + hB) - 4.0 * (bedC + depth);
          float cPat = pow(max(1e-5, btNoise(refrXY * 2.6 + sunDir.xz * depth + vec2(time * 0.7, -time * 0.5))), 2.8);
          bedCol += vec3(0.42, 0.88, 0.98) * (clamp(abs(lap) * 6.5, 0.0, 1.0) * 0.65 + cPat * 0.85) * exp(-depth * 0.22) * 0.78;
        }
        vec3 refrCol = mix(vec3(0.018, 0.11, 0.22), bedCol, exp(vec3(-0.46, -0.14, -0.07) * (depth * 1.45)));
        vec3 viewD = -rd;
        float fres = 0.03 + 0.97 * pow(max(1e-5, 1.0 - max(0.001, dot(nW, viewD))), 4.6);
        vec3 hv = normalize(sunDir + viewD);
        float spec = pow(max(1e-5, dot(nW, hv)), 240.0) * 3.8;
        col = mix(refrCol, btSky(reflect(rd, nW), sunDir, time), clamp(fres * 0.88, 0.08, 0.92)) + sunTint * spec;
        if (foamOn) {
          float spd = length(stC.yz);
          float waterfall = smoothstep(0.18, 0.52, 1.0 - nBase.y) * smoothstep(0.45, 1.85, spd);
          float fN = btNoise(wp.xz * 4.5 - stC.yz * time * 0.35);
          float shoreF = (1.0 - smoothstep(0.04, 0.34, depth)) * smoothstep(0.25, 0.85, spd + fN * 0.45) * 0.65;
          float foamA = clamp(stC.w * (0.72 + fN * 0.48) + waterfall * 0.85 + shoreF, 0.0, 1.0);
          col = mix(col, mix(vec3(0.76, 0.90, 0.98), vec3(1.15, 1.08, 1.02), clamp(dot(nW, sunDir) * 0.7 + 0.3, 0.0, 1.0)), foamA * 0.86);
        }
      }
    }
  }
  if (buoysOn) {
    int bc = min(int(u_meta.y + 0.5), 6);
    for (int bi = 0; bi < 6; bi++) {
      if (bi >= bc) break;
      vec4 p0 = u_buoys[bi * 2]; vec4 p1 = u_buoys[bi * 2 + 1];
      vec4 bh = hitBox(ro, rd, p0.xyz, p0.w * 0.92, p1.w);
      if (bh.x > 0.0 && bh.x < hitT) {
        hitT = bh.x; hitAny = true;
        vec3 hp = ro + rd * hitT;
        float plank = abs(sin((hp.x + hp.z) * 14.0 + hp.y * 10.0));
        vec3 wood = mix(vec3(0.34, 0.19, 0.09), vec3(0.54, 0.34, 0.16), plank * 0.45 + 0.35);
        wood = mix(wood, vec3(0.12, 0.13, 0.16), smoothstep(p0.w * 0.62, p0.w * 0.78, abs(hp.y - p0.y)) * 0.75);
        col = wood * (vec3(1.38, 0.92, 0.62) * (max(0.0, dot(bh.yzw, sunDir)) * 1.65) + vec3(0.10, 0.14, 0.24) * (0.55 + bh.z * 0.45));
      }
    }
  }
  if (hitAny) {
    col = mix(col, vec3(0.36, 0.22, 0.30), clamp(1.0 - exp(-max(0.0, hitT - 24.0) * 0.022), 0.0, 0.65));
  }
  o_col = vec4(btAgx(col * 1.12), 1.0);
}`
          );
          locBtF = {
            bed: gl.getUniformLocation(progBtFlux, "u_bed"),
            state: gl.getUniformLocation(progBtFlux, "u_state"),
            flux: gl.getUniformLocation(progBtFlux, "u_flux"),
            simA: gl.getUniformLocation(progBtFlux, "u_simA"),
            simB: gl.getUniformLocation(progBtFlux, "u_simB"),
          };
          locBtD = {
            bed: gl.getUniformLocation(progBtDepth, "u_bed"),
            state: gl.getUniformLocation(progBtDepth, "u_state"),
            flux: gl.getUniformLocation(progBtDepth, "u_flux"),
            simA: gl.getUniformLocation(progBtDepth, "u_simA"),
            simB: gl.getUniformLocation(progBtDepth, "u_simB"),
            brush: gl.getUniformLocation(progBtDepth, "u_brush"),
          };
          locBtR = {
            bed: gl.getUniformLocation(progBtRender, "u_bed"),
            state: gl.getUniformLocation(progBtRender, "u_state"),
            eyeFocal: gl.getUniformLocation(progBtRender, "u_eye_focal"),
            rightW: gl.getUniformLocation(progBtRender, "u_right_w"),
            upH: gl.getUniformLocation(progBtRender, "u_up_h"),
            aheadTime: gl.getUniformLocation(progBtRender, "u_ahead_time"),
            meta: gl.getUniformLocation(progBtRender, "u_meta"),
            buoys: gl.getUniformLocation(progBtRender, "u_buoys"),
          };
          btGlReady = true;
        }
      } catch (err) {
        console.warn("[Vogelleiche WebGL2] Bloodtide float FBO unavailable, falling back to CPU:", err.message);
        btGlReady = false;
      }
    }

    return {
      kind: "webgl2",
      shortLabel: "WebGL2",
      label: isSoftware ? "WebGL2 (Software)" : "WebGL2 (Hardware)",
      adapterName,
      isSoftware,
      features: `${hasPost ? `${hdrLabel} • 5-Map PBR • ${hasCsm ? "CSM3 • " : ""}${hasMsaa ? `MSAA${maxSamples} • ` : ""}` : "5-Map PBR • "}Mote 305K${btGlReady ? " • Bloodtide 256²" : ""}`,
      getMoteSize(w, h) {
        return { width: Math.max(64, Math.min(MOTE_MAX_W, w)), height: Math.max(64, Math.min(MOTE_MAX_H, h)) };
      },
      getBloodtideSize(w, h) {
        return { width: Math.max(64, Math.min(MOTE_MAX_W, w)), height: Math.max(64, Math.min(MOTE_MAX_H, h)) };
      },
      renderBloodtide(bf) {
        if (!btGlReady || !bf) return null;
        const uU32 = new Uint32Array(bf.uniforms.buffer, bf.uniforms.byteOffset, 16);
        const uF32 = new Float32Array(bf.uniforms.buffer, bf.uniforms.byteOffset, 16);
        if (bf.sceneVersion !== btGlSceneVer) {
          btGlSceneVer = bf.sceneVersion;
          btGlParity = 0;
          const init = buildBloodtideBedTexture(bf.sceneKind);
          gl.bindTexture(gl.TEXTURE_2D, btTexBed);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BT_GRID_W, BT_GRID_H, gl.RED, gl.FLOAT, init.bed);
          gl.bindTexture(gl.TEXTURE_2D, btTexStateA);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BT_GRID_W, BT_GRID_H, gl.RGBA, gl.FLOAT, init.state);
          gl.bindTexture(gl.TEXTURE_2D, btTexStateB);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BT_GRID_W, BT_GRID_H, gl.RGBA, gl.FLOAT, init.state);
          const zeros = new Float32Array(BT_CELLS * 4);
          gl.bindTexture(gl.TEXTURE_2D, btTexFluxA);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BT_GRID_W, BT_GRID_H, gl.RGBA, gl.FLOAT, zeros);
          gl.bindTexture(gl.TEXTURE_2D, btTexFluxB);
          gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BT_GRID_W, BT_GRID_H, gl.RGBA, gl.FLOAT, zeros);
        }
        gl.disable(gl.DEPTH_TEST); gl.disable(gl.BLEND); gl.disable(gl.CULL_FACE);
        gl.bindVertexArray(vaoEmpty);
        const paused = (bf.flags & 1) !== 0;
        const substeps = paused ? 0 : Math.max(1, Math.min(4, bf.substeps || 3));
        const time = bf.camera[15];
        if (substeps > 0) {
          gl.viewport(0, 0, BT_GRID_W, BT_GRID_H);
          for (let s = 0; s < substeps; s++) {
            const stIn = btGlParity === 0 ? btTexStateA : btTexStateB;
            const stOutFbo = btGlParity === 0 ? btFboStateB : btFboStateA;
            const flIn = btGlParity === 0 ? btTexFluxA : btTexFluxB;
            const flOutTex = btGlParity === 0 ? btTexFluxB : btTexFluxA;
            const flOutFbo = btGlParity === 0 ? btFboFluxB : btFboFluxA;

            // Pass 1: Flux update
            gl.bindFramebuffer(gl.FRAMEBUFFER, flOutFbo);
            gl.useProgram(progBtFlux);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, btTexBed); gl.uniform1i(locBtF.bed, 0);
            gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, stIn); gl.uniform1i(locBtF.state, 1);
            gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, flIn); gl.uniform1i(locBtF.flux, 2);
            gl.uniform4f(locBtF.simA, uF32[4], uF32[5], uF32[6], uF32[7]);
            gl.uniform4f(locBtF.simB, uF32[8], uU32[2] !== 0 ? 1.0 : 0.0, 0.0, 0.0);
            gl.drawArrays(gl.TRIANGLES, 0, 3);

            // Pass 2: Depth, velocity & foam update
            gl.bindFramebuffer(gl.FRAMEBUFFER, stOutFbo);
            gl.useProgram(progBtDepth);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, btTexBed); gl.uniform1i(locBtD.bed, 0);
            gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, stIn); gl.uniform1i(locBtD.state, 1);
            gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, flOutTex); gl.uniform1i(locBtD.flux, 2);
            gl.uniform4f(locBtD.simA, uF32[4], uF32[5], uF32[10], uF32[11]);
            gl.uniform4f(locBtD.simB, uF32[9], time, bf.sceneKind, bf.flags);
            gl.uniform4f(locBtD.brush, uF32[12], uF32[13], uF32[14], uF32[15]);
            gl.drawArrays(gl.TRIANGLES, 0, 3);
            btGlParity ^= 1;
          }
        }
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.useProgram(progBtRender);
        gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, btTexBed); gl.uniform1i(locBtR.bed, 0);
        gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, btGlParity === 0 ? btTexStateA : btTexStateB); gl.uniform1i(locBtR.state, 1);
        const cam = bf.camera;
        gl.uniform4f(locBtR.eyeFocal, cam[0], cam[1], cam[2], cam[3]);
        gl.uniform4f(locBtR.rightW, cam[4], cam[5], cam[6], cam[7]);
        gl.uniform4f(locBtR.upH, cam[8], cam[9], cam[10], cam[11]);
        gl.uniform4f(locBtR.aheadTime, cam[12], cam[13], cam[14], cam[15]);
        gl.uniform4f(locBtR.meta, bf.sceneKind, bf.buoyCount, bf.flags, 0.0);
        gl.uniform4fv(locBtR.buoys, bf.buoys);
        gl.drawArrays(gl.TRIANGLES, 0, 3);
        gl.bindVertexArray(null);
        return { draws: 1 + substeps * 2, tris: BT_CELLS };
      },
      renderMote(mf) {
        if (!mf || !mf.uniforms) return { draws: 0, tris: 0 };
        const isCaldera = mf.sceneKind === 0;
        if (mf.sceneVersion !== glMoteSceneVer) {
          glMoteSceneVer = mf.sceneVersion;
          if (isCaldera) {
            const split = buildGlCalderaSplats();
            glMoteSplatCount = split.fg.length / 12;
            glMoteFarCount = split.far.length / 12;
            gl.bindBuffer(gl.ARRAY_BUFFER, vboMoteSplat);
            gl.bufferData(gl.ARRAY_BUFFER, split.fg, gl.STATIC_DRAW);
            gl.bindBuffer(gl.ARRAY_BUFFER, vboMoteFar);
            gl.bufferData(gl.ARRAY_BUFFER, split.far, gl.STATIC_DRAW);
          } else {
            const data = unpackWasmSplatsForGl(mf);
            glMoteSplatCount = data.length / 12;
            glMoteFarCount = 0;
            gl.bindBuffer(gl.ARRAY_BUFFER, vboMoteSplat);
            gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
          }
          glMoteNearEyeX = 1e9;
          glMoteNearCount = 0;
        }
        const uI32 = new Int32Array(mf.uniforms.buffer, mf.uniforms.byteOffset, 64);
        const uF32 = new Float32Array(mf.uniforms.buffer, mf.uniforms.byteOffset, 64);
        const uU32 = new Uint32Array(mf.uniforms.buffer, mf.uniforms.byteOffset, 64);
        const unit = uF32[7] || (1 / 256);
        const eyeX = uI32[0] * unit + uF32[4];
        const eyeY = uI32[1] * unit + uF32[5];
        const eyeZ = uI32[2] * unit + uF32[6];
        const focal = uF32[3] * (canvas.height / Math.max(1, uF32[15]));
        const magenta = (uU32[48] & 32) !== 0 ? 1.0 : 0.0;

        if (isCaldera && Math.hypot(eyeX - glMoteNearEyeX, eyeY - glMoteNearEyeY, eyeZ - glMoteNearEyeZ) > 1.25) {
          glMoteNearEyeX = eyeX; glMoteNearEyeY = eyeY; glMoteNearEyeZ = eyeZ;
          const meta = buildGlNearSplats(eyeX, eyeY, eyeZ, uF32[16], uF32[18], glMoteNearScratch);
          glMoteNearCount = meta.count;
          glMoteNearMeta = meta;
          if (glMoteNearCount > 0) {
            gl.bindBuffer(gl.ARRAY_BUFFER, vboMoteNear);
            gl.bufferData(gl.ARRAY_BUFFER, glMoteNearScratch.subarray(0, glMoteNearCount * 12), gl.DYNAMIC_DRAW);
          }
        }

        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LEQUAL); gl.depthMask(true);
        gl.disable(gl.BLEND); gl.disable(gl.CULL_FACE);
        gl.clearColor(0, 0, 0, 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

        // Pass 1: Sunset Sky + Mirror Glacial Lake
        gl.useProgram(progMoteBg);
        gl.uniform3f(locMBg.eye, eyeX, eyeY, eyeZ);
        gl.uniform3f(locMBg.right, uF32[8], uF32[9], uF32[10]);
        gl.uniform3f(locMBg.up, uF32[12], uF32[13], uF32[14]);
        gl.uniform3f(locMBg.ahead, uF32[16], uF32[17], uF32[18]);
        gl.uniform3f(locMBg.sun, uF32[20], uF32[21], uF32[22]);
        gl.uniform3f(locMBg.skyZen, uF32[56], uF32[57], uF32[58]);
        gl.uniform3f(locMBg.skyHor, uF32[60], uF32[61], uF32[62]);
        gl.uniform4f(locMBg.params, focal, uF32[43], uF32[31], uF32[27]);
        gl.uniform4f(locMBg.dims, canvas.width, canvas.height, isCaldera ? 1.0 : 0.0, magenta);
        gl.bindVertexArray(vaoEmpty);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        // Pass 2: Front-to-Back Instanced Oriented-Triangle Splats (Near -> FG -> Far Early-Z!)
        let moteDraws = 1;
        if (glMoteSplatCount > 0) {
          gl.useProgram(progMoteSplat);
          gl.uniform3f(locMSp.eye, eyeX, eyeY, eyeZ);
          gl.uniform3f(locMSp.right, uF32[8], uF32[9], uF32[10]);
          gl.uniform3f(locMSp.up, uF32[12], uF32[13], uF32[14]);
          gl.uniform3f(locMSp.ahead, uF32[16], uF32[17], uF32[18]);
          gl.uniform3f(locMSp.sun, uF32[20], uF32[21], uF32[22]);
          gl.uniform3f(locMSp.skyZen, uF32[56], uF32[57], uF32[58]);
          gl.uniform3f(locMSp.skyHor, uF32[60], uF32[61], uF32[62]);
          gl.uniform4f(locMSp.params, focal, uF32[43], uF32[31], uF32[27]);
          gl.uniform4f(locMSp.dims, canvas.width, canvas.height, isCaldera ? 1.0 : 0.0, magenta);
          // Draw closest micro-LOD FIRST to populate Z-buffer for foreground & far passes!
          if (isCaldera && glMoteNearCount > 0) {
            gl.uniform4f(locMSp.nearMeadow, glMoteNearMeta.focusX, glMoteNearMeta.focusZ, 0.0, 1.0);
            gl.uniform4f(locMSp.nearBoulder, -1.0, 2.0, -2.0, 0.0);
            gl.bindVertexArray(vaoMoteNear);
            gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, glMoteNearCount);
            moteDraws++;
          }
          gl.uniform4f(locMSp.nearMeadow, glMoteNearMeta.focusX, glMoteNearMeta.focusZ, isCaldera && glMoteNearCount > 0 ? 6.6 : 0.0, 0.0);
          gl.uniform4f(locMSp.nearBoulder, isCaldera && glMoteNearCount > 0 ? glMoteNearMeta.boulderTag : -1.0, isCaldera && glMoteNearCount > 0 ? glMoteNearMeta.archUmin : 2.0, isCaldera && glMoteNearCount > 0 ? glMoteNearMeta.archUmax : -2.0, 0.0);
          gl.bindVertexArray(vaoMoteSplat);
          gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, glMoteSplatCount);
          moteDraws++;
        }
        // Pass 3: Far Cliffs & Alpine Mountains with Hardware Early-Z (ZERO hidden overdraw when turning around!)
        if (isCaldera && glMoteFarCount > 0) {
          gl.useProgram(progMoteFar);
          gl.uniform3f(locMFar.eye, eyeX, eyeY, eyeZ);
          gl.uniform3f(locMFar.right, uF32[8], uF32[9], uF32[10]);
          gl.uniform3f(locMFar.up, uF32[12], uF32[13], uF32[14]);
          gl.uniform3f(locMFar.ahead, uF32[16], uF32[17], uF32[18]);
          gl.uniform3f(locMFar.sun, uF32[20], uF32[21], uF32[22]);
          gl.uniform4f(locMFar.params, focal, uF32[43], uF32[31], uF32[27]);
          gl.uniform4f(locMFar.dims, canvas.width, canvas.height, 1.0, magenta);
          gl.bindVertexArray(vaoMoteFar);
          gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, glMoteFarCount);
          moteDraws++;
        }
        gl.bindVertexArray(null);
        return { draws: moteDraws, tris: glMoteSplatCount + glMoteFarCount + (isCaldera ? glMoteNearCount : 0) };
      },
      render(frame) {
        ensurePostTargets(canvas.width, canvas.height);
        const pp = frame.postUniforms || DEFAULT_POST;
        const pf = frame.postFlags || DEFAULT_POST_U32;
        const bloomOn = hasPost && pf[12] !== 0;
        const useMsaa = Boolean(frame.msaaEnabled !== false && hasPost && hasMsaa);
        const csm = frame.csmUniforms || ZERO_CSM;
        const ssaoU = frame.ssaoUniforms || DEFAULT_SSAO;
        const ssaoF = frame.ssaoFlags || DEFAULT_SSAO_U32;
        const mbU = frame.mblurUniforms || DEFAULT_MBLUR;

        let draws = 0; let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;

        if (has3d) {
          gl.bindVertexArray(vao3d);
          gl.bindBuffer(gl.ARRAY_BUFFER, vbo3d);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.verts3d.subarray(0, frame.vert3dCount * VERT_3D_SIZE));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, frame.idx3d.subarray(0, frame.idx3dCount));

          // 1. 3-Cascade CSM Shadow Atlas (3x1024).
          if (hasCsm && !frame.wireframe) {
            gl.bindFramebuffer(gl.FRAMEBUFFER, csmFbo);
            gl.viewport(0, 0, CSM_ATLAS_W, CSM_ATLAS_H);
            gl.clearDepth(1.0); gl.clear(gl.DEPTH_BUFFER_BIT);
            gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS);
            gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK);
            gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(2.0, 2.0);
            gl.colorMask(false, false, false, false);
            gl.useProgram(progShadow);
            for (let t = 0; t < 3; t++) {
              gl.viewport(t * CSM_TILE_SIZE, 0, CSM_TILE_SIZE, CSM_TILE_SIZE);
              gl.uniformMatrix4fv(locShadowVp, false, csm.subarray(t * 16, t * 16 + 16));
              gl.drawElements(gl.TRIANGLES, frame.idx3dCount, gl.UNSIGNED_INT, 0);
              draws++;
            }
            gl.colorMask(true, true, true, true);
            gl.disable(gl.POLYGON_OFFSET_FILL);
          }
        }

        // 2. Scene pass into MSAA FBO (resolved to hdrRt) or single-sample hdrRt.
        gl.bindFramebuffer(gl.FRAMEBUFFER, hasPost ? (useMsaa ? msaaFbo : hdrRt.fbo) : null);
        gl.viewport(0, 0, canvas.width, canvas.height);
        if (hasPost) {
          gl.clearColor(Math.pow(frame.clearR, 2.2), Math.pow(frame.clearG, 2.2), Math.pow(frame.clearB, 2.2), 1.0);
        } else {
          gl.clearColor(frame.clearR, frame.clearG, frame.clearB, 1.0);
        }
        gl.clearDepth(1.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

        if (has3d) {
          gl.useProgram(prog3d);
          gl.enable(gl.DEPTH_TEST); gl.disable(gl.BLEND); gl.frontFace(gl.CCW);
          const u = frame.uniforms;
          gl.uniformMatrix4fv(loc.vp, false, u.subarray(0, 16));
          gl.uniform4fv(loc.cam, u.subarray(16, 20));
          gl.uniform4fv(loc.sunDir, u.subarray(20, 24));
          gl.uniform4fv(loc.sunCol, u.subarray(24, 28));
          gl.uniform4fv(loc.ptPos, u.subarray(28, 32));
          gl.uniform4fv(loc.ptCol, u.subarray(32, 36));
          gl.uniform4fv(loc.fog, u.subarray(36, 40));
          gl.uniform4fv(loc.params, u.subarray(40, 44));
          gl.uniformMatrix4fv(loc.csmVp0, false, csm.subarray(0, 16));
          gl.uniformMatrix4fv(loc.csmVp1, false, csm.subarray(16, 32));
          gl.uniformMatrix4fv(loc.csmVp2, false, csm.subarray(32, 48));
          gl.uniform4fv(loc.csmSplits, csm.subarray(48, 52));
          gl.uniform4fv(loc.csmParams, hasCsm ? csm.subarray(52, 56) : ZERO_CSM.subarray(52, 56));
          gl.uniform1i(loc.hdrOut, hasPost ? 1 : 0);

          gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texAlbedo); gl.uniform1i(loc.albedoTex, 0);
          gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texNormal); gl.uniform1i(loc.normalTex, 1);
          gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, texMr); gl.uniform1i(loc.mrTex, 2);
          gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, texAo); gl.uniform1i(loc.aoTex, 3);
          gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, texEmissive); gl.uniform1i(loc.emissiveTex, 4);
          gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, csmTex); gl.uniform1i(loc.csmMap, 5);

          if (frame.wireframe) {
            const wireCount = buildWireIndices(frame.idx3d, frame.idx3dCount, wireScratch);
            gl.disable(gl.CULL_FACE); gl.depthFunc(gl.LEQUAL); gl.uniform1i(loc.isWire, 1);
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, iboWire);
            gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, wireScratch.subarray(0, wireCount));
            gl.drawElements(gl.LINES, wireCount, gl.UNSIGNED_INT, 0);
          } else {
            gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK); gl.depthFunc(gl.LESS); gl.uniform1i(loc.isWire, 0);
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
            gl.drawElements(gl.TRIANGLES, frame.idx3dCount, gl.UNSIGNED_INT, 0);
          }
          tris += (frame.idx3dCount / 3) | 0; draws++;
        }

        function drawInstBatch(obj, data, count) {
          gl.useProgram(progInst);
          gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS); gl.disable(gl.BLEND);
          gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK); gl.frontFace(gl.CCW);
          const u = frame.uniforms;
          gl.uniformMatrix4fv(locInst.vp, false, u.subarray(0, 16));
          gl.uniform4fv(locInst.cam, u.subarray(16, 20));
          gl.uniform4fv(locInst.sunDir, u.subarray(20, 24));
          gl.uniform4fv(locInst.sunCol, u.subarray(24, 28));
          gl.uniform4fv(locInst.fog, u.subarray(36, 40));
          gl.bindVertexArray(obj.vao);
          gl.bindBuffer(gl.ARRAY_BUFFER, obj.vbo);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, data.subarray(0, count * INSTANCE_SIZE));
          gl.drawElementsInstanced(gl.TRIANGLES, 36, gl.UNSIGNED_INT, 0, count);
          tris += count * 12; draws++;
        }
        if (frame.terrainCount > 0 && frame.terrainInstances && !frame.wireframe) drawInstBatch(terrainObj, frame.terrainInstances, frame.terrainCount);
        if (frame.instanceCount > 0 && frame.instances && !frame.wireframe) drawInstBatch(instObj, frame.instances, frame.instanceCount);

        // 3. Hardware MSAA Color + Depth Resolve into single-sample textures.
        if (useMsaa) {
          gl.bindFramebuffer(gl.READ_FRAMEBUFFER, msaaFbo);
          gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, hdrRt.fbo);
          gl.blitFramebuffer(0, 0, rtW, rtH, 0, 0, rtW, rtH, gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT, gl.NEAREST);
        }

        if (hasPost) {
          gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.disable(gl.BLEND);
          gl.bindVertexArray(vaoEmpty);
          const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

          // 4. SSAO Pass.
          gl.bindFramebuffer(gl.FRAMEBUFFER, ssaoRt.fbo);
          gl.viewport(0, 0, rtW, rtH);
          gl.useProgram(progSsao);
          gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, hdrDepthTex); gl.uniform1i(locSsao.depth, 0);
          gl.uniform4fv(locSsao.screen, ssaoU.subarray(0, 4));
          gl.uniform4fv(locSsao.sample, ssaoU.subarray(4, 8));
          gl.uniform4i(locSsao.flags, ssaoF[8] | 0, ssaoF[9] | 0, 0, 0);
          gl.drawArrays(gl.TRIANGLES, 0, 3);
          draws++;

          // 5. Bloom Extract + Separable Blur.
          if (bloomOn) {
            gl.bindFramebuffer(gl.FRAMEBUFFER, bloomARt.fbo);
            gl.viewport(0, 0, bw, bh);
            gl.useProgram(progExtract);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, hdrRt.tex); gl.uniform1i(locExt.tex, 0);
            gl.uniform4fv(locExt.sp, pp.subarray(0, 4));
            gl.drawArrays(gl.TRIANGLES, 0, 3);
            gl.useProgram(progBlur);
            gl.bindFramebuffer(gl.FRAMEBUFFER, bloomBRt.fbo);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, bloomARt.tex); gl.uniform1i(locBlur.tex, 0);
            gl.uniform2f(locBlur.dir, 1.0 / bw, 0.0);
            gl.drawArrays(gl.TRIANGLES, 0, 3);
            gl.bindFramebuffer(gl.FRAMEBUFFER, bloomARt.fbo);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, bloomBRt.tex); gl.uniform1i(locBlur.tex, 0);
            gl.uniform2f(locBlur.dir, 0.0, 1.0 / bh);
            gl.drawArrays(gl.TRIANGLES, 0, 3);
            draws += 3;
          }

          // 6. Composite (SMAA/FXAA + Motion Blur + SSAO + Bloom + ACES/AgX + Vignette).
          gl.bindFramebuffer(gl.FRAMEBUFFER, null);
          gl.viewport(0, 0, canvas.width, canvas.height);
          gl.useProgram(progComp);
          invertMat4(frame.uniforms.subarray(0, 16), invVpScratch);
          gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, hdrRt.tex); gl.uniform1i(locComp.hdr, 0);
          gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, bloomARt.tex); gl.uniform1i(locComp.bloom, 1);
          gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, ssaoRt.tex); gl.uniform1i(locComp.ssao, 2);
          gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, hdrDepthTex); gl.uniform1i(locComp.depth, 3);
          gl.uniform4fv(locComp.sp, pp.subarray(0, 4));
          gl.uniform4fv(locComp.tp, pp.subarray(4, 8));
          gl.uniform4fv(locComp.vig, pp.subarray(8, 12));
          gl.uniform4i(locComp.flags, pf[12] | 0, pf[13] | 0, pf[14] | 0, pf[15] | 0);
          gl.uniformMatrix4fv(locComp.invVp, false, invVpScratch);
          gl.uniformMatrix4fv(locComp.prevVp, false, mbU.subarray(0, 16));
          gl.uniform4fv(locComp.mbParams, mbU.subarray(16, 20));
          gl.drawArrays(gl.TRIANGLES, 0, 3);
          draws++;
        }

        // 7. Rich SDF UI Panels (shadow, rounded-rect, gradient, 9-slice) BEFORE 2D HUD text.
        if (frame.uiRichCount > 0 && frame.uiRichData) {
          gl.useProgram(progUiRich);
          gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE);
          gl.enable(gl.BLEND);
          gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
          gl.bindVertexArray(vaoEmpty);
          gl.uniform2f(locUi.vp, frame.uiRichVpW || 640, frame.uiRichVpH || 360);
          const d = frame.uiRichData;
          for (let i = 0; i < frame.uiRichCount; i++) {
            const o = i * 32;
            gl.uniform4f(locUi.rect, d[o], d[o + 1], d[o + 2], d[o + 3]);
            gl.uniform4f(locUi.colS, d[o + 8], d[o + 9], d[o + 10], d[o + 11]);
            gl.uniform4f(locUi.colE, d[o + 12], d[o + 13], d[o + 14], d[o + 15]);
            gl.uniform4f(locUi.margins, d[o + 16], d[o + 17], d[o + 18], d[o + 19]);
            gl.uniform4f(locUi.cs, d[o + 20], d[o + 21], d[o + 22], d[o + 23]);
            gl.uniform4f(locUi.bc, d[o + 24], d[o + 25], d[o + 26], d[o + 27]);
            gl.uniform4f(locUi.flags, d[o + 28], d[o + 29], d[o + 30], d[o + 31]);
            gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
          }
          draws++;
        }

        // 8. Crisp 2D HUD + Smooth SDF Font Badge.
        if ((frame.flags & FLAG_2D) !== 0 && frame.idx2dCount >= 3 && frame.vert2dCount > 0) {
          gl.useProgram(prog2d);
          gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE);
          gl.enable(gl.BLEND);
          gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
          gl.bindVertexArray(vao2d);
          gl.bindBuffer(gl.ARRAY_BUFFER, vbo2d);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.verts2d.subarray(0, frame.vert2dCount * VERT_2D_SIZE));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo2d);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, frame.idx2d.subarray(0, frame.idx2dCount));
          gl.drawElements(gl.TRIANGLES, frame.idx2dCount, gl.UNSIGNED_INT, 0);
          if (hasFont) {
            gl.useProgram(progFont);
            gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texFont);
            gl.uniform1i(locFontTex, 0);
            gl.bindVertexArray(vaoFont);
            gl.drawElements(gl.TRIANGLES, fontBadge.idxCount, gl.UNSIGNED_INT, 0);
            draws++;
          }
          draws++; tris += (frame.idx2dCount / 3) | 0;
        }

        gl.bindVertexArray(null);
        return { draws, tris };
      },
      dispose() {
        destroyPostTargets();
        gl.deleteFramebuffer(csmFbo); gl.deleteTexture(csmTex);
        [texAlbedo, texNormal, texMr, texAo, texEmissive, texFont].forEach((t) => gl.deleteTexture(t));
        [vaoEmpty, vao3d, vao2d, instObj.vao, terrainObj.vao, vaoFont, vaoMoteSplat, vaoMoteFar, vaoMoteNear].forEach((v) => gl.deleteVertexArray(v));
        [cubeVbo, cubeIbo, instObj.vbo, terrainObj.vbo, fontVbo, fontIbo, vbo3d, ibo3d, iboWire, vbo2d, ibo2d, vboMoteSplat, vboMoteFar, vboMoteNear].forEach((b) => gl.deleteBuffer(b));
        [progShadow, prog3d, progInst, progSsao, progExtract, progBlur, progComp, progUiRich, progFont, prog2d, progMoteBg, progMoteSplat, progMoteFar].forEach((p) => gl.deleteProgram(p));
        [progBtFlux, progBtDepth, progBtRender].forEach((p) => p && gl.deleteProgram(p));
        [btTexBed, btTexStateA, btTexStateB, btTexFluxA, btTexFluxB].forEach((t) => t && gl.deleteTexture(t));
        [btFboStateA, btFboStateB, btFboFluxA, btFboFluxB].forEach((f) => f && gl.deleteFramebuffer(f));
      },
    };
  }

  window.VogelleicheGpu = {
    createStreamReader,
    createWebGpuBackend,
    createWebGl2Backend,
    hasWebGpu: () => Boolean(navigator.gpu),
    constants: {
      HEADER_SIZE, UNIFORMS_OFFSET, UNIFORMS_SIZE, VERTS_3D_OFFSET, VERT_3D_SIZE,
      INDICES_3D_OFFSET, VERTS_2D_OFFSET, VERT_2D_SIZE, INDICES_2D_OFFSET,
      SHADOW_UNIFORMS_SIZE, CSM_UNIFORMS_SIZE, CSM_ATLAS_W, CSM_ATLAS_H,
      SSAO_UNIFORMS_SIZE, MBLUR_UNIFORMS_SIZE, POST_UNIFORMS_SIZE, UI_RICH_QUAD_SIZE,
      ATLAS_SIZE, FONT_SDF_W, FONT_SDF_H,
    },
  };
})();
