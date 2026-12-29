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
  const POST_UNIFORMS_SIZE = 64;
  const INSTANCE_HEADER_SIZE = 16;
  const INSTANCE_SIZE = 80;
  const MAX_INSTANCES = 256;
  const PARTICLE_COUNT = 256;
  const PARTICLE_SIZE = 64;
  const FONT_HEADER_SIZE = 16;
  const FONT_ATLAS_W = 512;
  const FONT_ATLAS_H = 8;
  const FONT_ATLAS_BYTES = FONT_ATLAS_W * FONT_ATLAS_H * 4;
  const SHADOW_MAP_SIZE = 1024;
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

  function buildFontBadgeQuads(text, xPx, yPx, scalePx, vpW, vpH, r, g, b, a) {
    const verts = new Float32Array(text.length * 4 * 8);
    const idx = new Uint32Array(text.length * 6);
    let vo = 0; let io = 0;
    for (let i = 0; i < text.length; i++) {
      const code = text.charCodeAt(i);
      const gi = Math.max(0, Math.min(63, code - 32));
      const u0 = (gi * 8) / FONT_ATLAS_W;
      const u1 = ((gi + 1) * 8) / FONT_ATLAS_W;
      const cw = 8 * scalePx; const ch = 8 * scalePx;
      const px = xPx + i * (6 * scalePx);
      const x0 = (px / vpW) * 2 - 1;
      const x1 = ((px + cw) / vpW) * 2 - 1;
      const y0 = 1 - (yPx / vpH) * 2;
      const y1 = 1 - ((yPx + ch) / vpH) * 2;
      const base = i * 4;
      const pts = [
        [x0, y1, u0, 1], [x1, y1, u1, 1],
        [x1, y0, u1, 0], [x0, y0, u0, 0],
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
      data[o + 13] = 0.0;
      data[o + 14] = 0.0;
      data[o + 15] = 0.0;
    }
    return data;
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

struct ShadowUniforms {
  light_view_proj: mat4x4<f32>,
  shadow_params: vec4<f32>,
};

@group(0) @binding(0) var<uniform> u: SceneUniforms;
@group(0) @binding(1) var<uniform> sh: ShadowUniforms;
@group(0) @binding(2) var t_albedo: texture_2d<f32>;
@group(0) @binding(3) var t_mr: texture_2d<f32>;
@group(0) @binding(4) var s_mat: sampler;
@group(0) @binding(5) var t_shadow: texture_depth_2d;
@group(0) @binding(6) var s_shadow: sampler_comparison;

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
  return (kd * albedo / PI + spec) * radiance * n_dot_l;
}

fn sample_shadow_pcf(world_pos: vec3<f32>, n_dot_l: f32) -> f32 {
  let strength = sh.shadow_params.w;
  if (strength <= 0.001) { return 1.0; }
  let light_clip = sh.light_view_proj * vec4<f32>(world_pos, 1.0);
  if (light_clip.w <= 0.0001) { return 1.0; }
  let ndc = light_clip.xyz / light_clip.w;
  let uv = vec2<f32>(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
  let depth = ndc.z;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || depth < 0.0 || depth > 1.0) {
    return 1.0;
  }
  let bias = max(sh.shadow_params.x * (1.0 - n_dot_l), sh.shadow_params.x * 0.45);
  let texel = sh.shadow_params.yz;
  var lit: f32 = 0.0;
  for (var dy: i32 = -1; dy <= 1; dy = dy + 1) {
    for (var dx: i32 = -1; dx <= 1; dx = dx + 1) {
      lit += textureSampleCompareLevel(t_shadow, s_shadow, uv + vec2<f32>(f32(dx), f32(dy)) * texel, depth - bias);
    }
  }
  return mix(1.0, lit / 9.0, strength);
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
  let tex_albedo = textureSample(t_albedo, s_mat, inp.uv).rgb;
  let tex_mr = textureSample(t_mr, s_mat, inp.uv).rgb;

  let dist = length(u.camera_pos.xyz - inp.world_pos);
  let fog_amt = clamp(1.0 - exp(-u.fog_color_density.w * dist), 0.0, 1.0);
  let base_linear = pow(max(inp.color.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));
  let fog_linear = pow(max(u.fog_color_density.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));

  var col: vec3<f32>;
  if (inp.color.a < 0.05) {
    // Emit true linear HDR radiance (>1.0) so bloom captures glowing orbs, conduits, and lasers.
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let n = normalize(inp.normal);
    let core = pow(clamp(abs(dot(n, v)), 0.0, 1.0), 2.2);
    col = base_linear * (1.85 + core * 1.45);
  } else {
    let n = normalize(inp.normal);
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let albedo = base_linear * pow(max(tex_albedo, vec3<f32>(0.0)), vec3<f32>(2.2));
    let metallic = clamp((inp.color.a * 0.65 + u.render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    let roughness = clamp(u.render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    let f0 = mix(vec3<f32>(0.04), albedo, metallic);

    let l_dir = normalize(u.sun_dir_intensity.xyz);
    let shadow = sample_shadow_pcf(inp.world_pos, max(dot(n, l_dir), 0.0));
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
    let ambient = albedo * u.sun_color_ambient.w * hemi;
    let rim = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 3.0) * 0.18;
    col = ambient + lit + mix(vec3<f32>(0.08, 0.12, 0.18), albedo, 0.4) * rim;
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

  const WGSL_POST = /* wgsl */ `
struct PostUniforms {
  screen_params: vec4<f32>,
  tone_params: vec4<f32>,
  vignette_aberration: vec4<f32>,
  flags: vec4<u32>,
};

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

@group(0) @binding(0) var t_in: texture_2d<f32>;
@group(0) @binding(1) var s_lin: sampler;
@group(0) @binding(2) var<uniform> pp: PostUniforms;

@fragment
fn fs_bloom_extract(inp: FsOut) -> @location(0) vec4<f32> {
  let col = textureSample(t_in, s_lin, inp.uv).rgb;
  let lum = dot(col, vec3<f32>(0.2126, 0.7152, 0.0722));
  let thresh = pp.screen_params.z;
  let knee = max(0.08, thresh * 0.35);
  let soft = clamp((lum - thresh + knee) / (2.0 * knee), 0.0, 1.0);
  let contrib = max(lum - thresh, 0.0) + soft * soft * knee * 0.5;
  let scale = contrib / max(lum, 0.0001);
  return vec4<f32>(col * scale, 1.0);
}

@group(0) @binding(0) var t_blur: texture_2d<f32>;
@group(0) @binding(1) var s_blur: sampler;
@group(0) @binding(2) var<uniform> blur_dir: vec4<f32>;

@fragment
fn fs_bloom_blur(inp: FsOut) -> @location(0) vec4<f32> {
  let step_uv = blur_dir.xy;
  var acc = textureSample(t_blur, s_blur, inp.uv).rgb * 0.227027;
  acc += textureSample(t_blur, s_blur, inp.uv + step_uv * 1.384615).rgb * 0.316216;
  acc += textureSample(t_blur, s_blur, inp.uv - step_uv * 1.384615).rgb * 0.316216;
  acc += textureSample(t_blur, s_blur, inp.uv + step_uv * 3.230769).rgb * 0.070270;
  acc += textureSample(t_blur, s_blur, inp.uv - step_uv * 3.230769).rgb * 0.070270;
  return vec4<f32>(acc, 1.0);
}

@group(0) @binding(0) var t_hdr: texture_2d<f32>;
@group(0) @binding(1) var t_bloom: texture_2d<f32>;
@group(0) @binding(2) var s_post: sampler;
@group(0) @binding(3) var<uniform> pc: PostUniforms;

fn luma(c: vec3<f32>) -> f32 {
  return dot(c, vec3<f32>(0.299, 0.587, 0.114));
}

fn aces_tonemap(x: vec3<f32>) -> vec3<f32> {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn agx_contrast(x: vec3<f32>) -> vec3<f32> {
  let x2 = x * x;
  let x4 = x2 * x2;
  return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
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
  c = (c - vec3<f32>(-12.47393)) / (4.026069 + 12.47393);
  c = agx_contrast(c);
  c = outset * max(c, vec3<f32>(0.0));
  return clamp(pow(max(c, vec3<f32>(0.0)), vec3<f32>(2.2)), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn sample_hdr_fxaa(uv: vec2<f32>) -> vec3<f32> {
  let ca = pc.vignette_aberration.z;
  let inv = pc.screen_params.xy;
  let base_r = textureSample(t_hdr, s_post, uv + vec2<f32>(ca, 0.0)).r;
  let base_g = textureSample(t_hdr, s_post, uv).g;
  let base_b = textureSample(t_hdr, s_post, uv - vec2<f32>(ca, 0.0)).b;
  var hdr = vec3<f32>(base_r, base_g, base_b);
  if (pc.flags.y != 0u) {
    let nw = textureSample(t_hdr, s_post, uv + vec2<f32>(-inv.x, -inv.y)).rgb;
    let ne = textureSample(t_hdr, s_post, uv + vec2<f32>(inv.x, -inv.y)).rgb;
    let sw = textureSample(t_hdr, s_post, uv + vec2<f32>(-inv.x, inv.y)).rgb;
    let se = textureSample(t_hdr, s_post, uv + vec2<f32>(inv.x, inv.y)).rgb;
    let lm = luma(hdr);
    let lnw = luma(nw);
    let lne = luma(ne);
    let lsw = luma(sw);
    let lse = luma(se);
    let lmin = min(lm, min(min(lnw, lne), min(lsw, lse)));
    let lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));
    if (lmax - lmin > 0.04) {
      let dir_raw = vec2<f32>(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
      let reduce = max((lnw + lne + lsw + lse) * (0.25 * pc.tone_params.w), 0.0078125);
      let rcp = 1.0 / (min(abs(dir_raw.x), abs(dir_raw.y)) + reduce);
      let span = pc.tone_params.z;
      let dir = clamp(dir_raw * rcp, vec2<f32>(-span), vec2<f32>(span)) * inv;
      let a = 0.5 * (
        textureSample(t_hdr, s_post, uv + dir * (1.0 / 3.0 - 0.5)).rgb +
        textureSample(t_hdr, s_post, uv + dir * (2.0 / 3.0 - 0.5)).rgb
      );
      let b = a * 0.5 + 0.25 * (
        textureSample(t_hdr, s_post, uv + dir * -0.5).rgb +
        textureSample(t_hdr, s_post, uv + dir * 0.5).rgb
      );
      let lb = luma(b);
      hdr = select(b, a, lb < lmin || lb > lmax);
    }
  }
  return hdr;
}

@fragment
fn fs_composite(inp: FsOut) -> @location(0) vec4<f32> {
  var hdr = sample_hdr_fxaa(inp.uv);
  if (pc.flags.x != 0u) {
    hdr += textureSample(t_bloom, s_post, inp.uv).rgb * pc.screen_params.w;
  }
  let exposed = hdr * pc.tone_params.x;
  var mapped = select(aces_tonemap(exposed), agx_tonemap(exposed), pc.flags.z == 1u);

  let d = length(inp.uv - vec2<f32>(0.5));
  let vig = 1.0 - smoothstep(pc.vignette_aberration.y * 0.55, pc.vignette_aberration.y, d) * pc.vignette_aberration.x;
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
  let col = base_lin * (u.sun_color_ambient.w + diff * 0.85);
  return vec4<f32>(col, 1.0);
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

  const WGSL_FONT_2D = /* wgsl */ `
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
  let mask = textureSample(t_font, s_font, inp.uv).a;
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

  const GLSL_SHADOW_VS = `#version 300 es
precision highp float;
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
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
uniform mat4 u_light_vp;
uniform vec4 u_shadow_params;
uniform sampler2D u_albedo_tex;
uniform sampler2D u_mr_tex;
uniform sampler2D u_shadow_map;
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

float sample_shadow_pcf(vec3 world_pos, float n_dot_l) {
  float strength = u_shadow_params.w;
  if (strength <= 0.001) return 1.0;
  vec4 light_clip = u_light_vp * vec4(world_pos, 1.0);
  light_clip.z = light_clip.z * 2.0 - light_clip.w;
  if (light_clip.w <= 0.0001) return 1.0;
  vec3 ndc = light_clip.xyz / light_clip.w;
  vec3 proj = ndc * 0.5 + 0.5;
  if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z < 0.0 || proj.z > 1.0) {
    return 1.0;
  }
  float bias = max(u_shadow_params.x * (1.0 - n_dot_l), u_shadow_params.x * 0.45);
  vec2 texel = u_shadow_params.yz;
  float lit = 0.0;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      float closest = texture(u_shadow_map, proj.xy + vec2(float(dx), float(dy)) * texel).r;
      lit += (proj.z - bias <= closest) ? 1.0 : 0.0;
    }
  }
  return mix(1.0, lit / 9.0, strength);
}

void main() {
  if (u_is_wire != 0) {
    vec3 wc = v_color.a < 0.05 ? v_color.rgb * (u_hdr_out != 0 ? 1.65 : 1.0) : (u_hdr_out != 0 ? vec3(1.45, 0.14, 0.30) : vec3(0.90, 0.14, 0.26));
    frag_color = vec4(wc, 1.0);
    return;
  }

  vec3 tex_albedo = texture(u_albedo_tex, v_uv).rgb;
  vec3 tex_mr = texture(u_mr_tex, v_uv).rgb;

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
    vec3 n = normalize(v_normal);
    vec3 v = normalize(u_camera_pos.xyz - v_world_pos);
    vec3 albedo = base_lin * pow(max(tex_albedo, vec3(0.0)), vec3(2.2));
    float metallic = clamp((v_color.a * 0.65 + u_render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    float rough = clamp(u_render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);

    vec3 l_dir = normalize(u_sun_dir_intensity.xyz);
    float shadow = sample_shadow_pcf(v_world_pos, max(dot(n, l_dir), 0.0));
    vec3 lit = eval_light(n, v, l_dir, u_sun_color_ambient.rgb * u_sun_dir_intensity.w * shadow, albedo, metallic, rough, f0);

    vec3 to_pt = u_pt_pos_radius.xyz - v_world_pos;
    float pt_dist = length(to_pt);
    float pt_r = max(u_pt_pos_radius.w, 0.1);
    if (pt_dist < pt_r) {
      float att = pow(clamp(1.0 - pt_dist / pt_r, 0.0, 1.0), 2.0);
      lit += eval_light(n, v, normalize(to_pt), u_pt_color_intensity.rgb * (u_pt_color_intensity.w * att), albedo, metallic, rough, f0);
    }

    float hemi = 0.55 + 0.45 * n.y;
    vec3 ambient = albedo * u_sun_color_ambient.w * hemi;
    float rim = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 3.0) * 0.18;
    col = ambient + lit + mix(vec3(0.08, 0.12, 0.18), albedo, 0.4) * rim;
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
uniform vec4 u_screen_params;
uniform vec4 u_tone_params;
uniform vec4 u_vig_ab;
uniform ivec4 u_flags;
out vec4 frag_color;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec3 aces(vec3 x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3(0.0), vec3(1.0));
}

vec3 agx_contrast(vec3 x) {
  vec3 x2 = x * x;
  vec3 x4 = x2 * x2;
  return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

vec3 agx(vec3 col) {
  mat3 inset = mat3(
    vec3(0.842479, 0.042328, 0.042376),
    vec3(0.078434, 0.878469, 0.078434),
    vec3(0.079224, 0.079166, 0.879143)
  );
  mat3 outset = mat3(
    vec3(1.196879, -0.052897, -0.052972),
    vec3(-0.098021, 1.151903, -0.098043),
    vec3(-0.099029, -0.098961, 1.151074)
  );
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
  if (u_flags.y != 0) {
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
      float span = u_tone_params.z;
      vec2 dir = clamp(dir_raw * rcp, vec2(-span), vec2(span)) * inv;
      vec3 a = 0.5 * (
        texture(u_hdr_tex, v_uv + dir * (1.0 / 3.0 - 0.5)).rgb +
        texture(u_hdr_tex, v_uv + dir * (2.0 / 3.0 - 0.5)).rgb
      );
      vec3 b = a * 0.5 + 0.25 * (
        texture(u_hdr_tex, v_uv + dir * -0.5).rgb +
        texture(u_hdr_tex, v_uv + dir * 0.5).rgb
      );
      float lb = luma(b);
      hdr = (lb < lmin || lb > lmax) ? a : b;
    }
  }
  if (u_flags.x != 0) {
    hdr += texture(u_bloom_tex, v_uv).rgb * u_screen_params.w;
  }
  vec3 exposed = hdr * u_tone_params.x;
  vec3 mapped = (u_flags.z == 1) ? agx(exposed) : aces(exposed);
  float d = length(v_uv - vec2(0.5));
  float vig = 1.0 - smoothstep(u_vig_ab.y * 0.55, u_vig_ab.y, d) * u_vig_ab.x;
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
out vec3 v_normal;
out vec4 v_color;
void main() {
  mat4 model = mat4(a_m0, a_m1, a_m2, a_m3);
  vec4 clip = u_view_proj * (model * vec4(a_pos, 1.0));
  clip.z = clip.z * 2.0 - clip.w;
  gl_Position = clip;
  v_normal = normalize((model * vec4(a_normal, 0.0)).xyz);
  v_color = a_tint;
}
`;

  const GLSL_INST_FS = `#version 300 es
precision highp float;
in vec3 v_normal;
in vec4 v_color;
uniform vec4 u_sun_dir_intensity;
uniform vec4 u_sun_color_ambient;
out vec4 frag_color;
void main() {
  vec3 base_lin = pow(max(v_color.rgb, vec3(0.0)), vec3(2.2));
  if (v_color.a < 0.05) {
    frag_color = vec4(base_lin * 2.1, 1.0);
    return;
  }
  vec3 n = normalize(v_normal);
  float diff = max(dot(n, normalize(u_sun_dir_intensity.xyz)), 0.0) * u_sun_dir_intensity.w;
  frag_color = vec4(base_lin * (u_sun_color_ambient.w + diff * 0.85), 1.0);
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

  const GLSL_FONT_FS = `#version 300 es
precision highp float;
in vec2 v_uv;
in vec4 v_color;
uniform sampler2D u_font_tex;
out vec4 frag_color;
void main() {
  float a = texture(u_font_tex, v_uv).a;
  frag_color = vec4(v_color.rgb, v_color.a * a);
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
  const ZERO_SHADOW = new Float32Array(20);
  const DEFAULT_POST = new Float32Array([
    1 / 640, 1 / 360, 0.82, 0.52,
    1.18, 2.2, 8.0, 0.125,
    0.22, 0.80, 0.0, 0.0,
    0, 0, 0, 0,
  ]);
  const DEFAULT_POST_U32 = new Uint32Array(DEFAULT_POST.buffer, 48, 4);
  DEFAULT_POST_U32[0] = 1; DEFAULT_POST_U32[1] = 1; DEFAULT_POST_U32[2] = 0; DEFAULT_POST_U32[3] = 1;
  const WHITE_1X1 = new Uint8Array([255, 255, 255, 255]);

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

  function createStreamReader(wasmMemory, streamPtr, shadowPtr, atlasPtr, postPtr, instPtr, fontPtr) {
    let cachedBuf = null;
    let f32 = null; let u32 = null;
    let uniformsView = null; let verts3dView = null; let idx3dView = null;
    let verts2dView = null; let idx2dView = null;
    let shadowView = null; let postF32 = null; let postU32 = null;
    let atlasHeader = null; let albedoView = null; let mrView = null;
    let instHeader = null; let instView = null;
    let fontHeader = null; let fontPixels = null;

    function sync() {
      const buf = wasmMemory.buffer;
      if (buf !== cachedBuf) {
        cachedBuf = buf;
        f32 = new Float32Array(buf, streamPtr, HEADER_SIZE / 4);
        u32 = new Uint32Array(buf, streamPtr, HEADER_SIZE / 4);
        uniformsView = new Float32Array(buf, streamPtr + UNIFORMS_OFFSET, UNIFORMS_SIZE / 4);
        verts3dView = new Uint8Array(buf, streamPtr + VERTS_3D_OFFSET, MAX_VERTS_3D * VERT_3D_SIZE);
        idx3dView = new Uint32Array(buf, streamPtr + INDICES_3D_OFFSET, MAX_INDICES_3D);
        verts2dView = new Uint8Array(buf, streamPtr + VERTS_2D_OFFSET, MAX_VERTS_2D * VERT_2D_SIZE);
        idx2dView = new Uint32Array(buf, streamPtr + INDICES_2D_OFFSET, MAX_INDICES_2D);
        shadowView = shadowPtr ? new Float32Array(buf, shadowPtr, SHADOW_UNIFORMS_SIZE / 4) : ZERO_SHADOW;
        postF32 = postPtr ? new Float32Array(buf, postPtr, POST_UNIFORMS_SIZE / 4) : DEFAULT_POST;
        postU32 = postPtr ? new Uint32Array(buf, postPtr, POST_UNIFORMS_SIZE / 4) : new Uint32Array(DEFAULT_POST.buffer);
        if (atlasPtr) {
          atlasHeader = new Uint32Array(buf, atlasPtr, ATLAS_HEADER_SIZE / 4);
          albedoView = new Uint8Array(buf, atlasPtr + ATLAS_HEADER_SIZE, ATLAS_PLANE_BYTES);
          mrView = new Uint8Array(buf, atlasPtr + ATLAS_HEADER_SIZE + ATLAS_PLANE_BYTES, ATLAS_PLANE_BYTES);
        }
        if (instPtr) {
          instHeader = new Uint32Array(buf, instPtr, INSTANCE_HEADER_SIZE / 4);
          instView = new Uint8Array(buf, instPtr + INSTANCE_HEADER_SIZE, MAX_INSTANCES * INSTANCE_SIZE);
        }
        if (fontPtr) {
          fontHeader = new Uint32Array(buf, fontPtr, FONT_HEADER_SIZE / 4);
          fontPixels = new Uint8Array(buf, fontPtr + FONT_HEADER_SIZE, FONT_ATLAS_BYTES);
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
          uniforms: uniformsView,
          shadowUniforms: shadowView,
          postUniforms: postF32,
          postFlags: postU32,
          verts3d: verts3dView, idx3d: idx3dView,
          verts2d: verts2dView, idx2d: idx2dView,
        };
      },
      readAtlas() {
        sync();
        if (!atlasHeader || !albedoView || !mrView) return null;
        return {
          width: atlasHeader[0] || ATLAS_SIZE,
          height: atlasHeader[1] || ATLAS_SIZE,
          albedo: albedoView, mr: mrView,
        };
      },
      readFontAtlas() {
        sync();
        if (!fontHeader || !fontPixels) return null;
        return {
          width: fontHeader[0] || FONT_ATLAS_W,
          height: fontHeader[1] || FONT_ATLAS_H,
          pixels: fontPixels,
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

  async function createWebGpuBackend(canvas, onLost, atlasData, fontAtlasData) {
    if (!navigator.gpu) throw new Error("navigator.gpu unavailable");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("No WebGPU adapter found");
    const info = adapter.info || (adapter.requestAdapterInfo ? await adapter.requestAdapterInfo().catch(() => null) : null);
    const adapterName = formatAdapterName(info);
    const isSoftware = SOFTWARE_HINT_RE.test(adapterName) || Boolean(info && info.isFallbackAdapter);

    const device = await adapter.requestDevice();
    if (typeof onLost === "function") {
      device.lost.then((lostInfo) => {
        if (lostInfo && lostInfo.reason !== "destroyed") onLost(lostInfo.message || "WebGPU device lost");
      });
    }

    const context = canvas.getContext("webgpu");
    if (!context) throw new Error("Failed to acquire WebGPU canvas context");
    let format = navigator.gpu.getPreferredCanvasFormat();
    if (format.endsWith("-srgb")) format = format.replace(/-srgb$/, "");
    context.configure({ device, format, alphaMode: "opaque" });

    const shaderShadow = device.createShaderModule({ code: WGSL_SHADOW });
    const shader3d = device.createShaderModule({ code: WGSL_3D });
    const shaderInst = device.createShaderModule({ code: WGSL_INST });
    const shaderCompute = device.createShaderModule({ code: WGSL_COMPUTE_PARTICLES });
    const shaderPost = device.createShaderModule({ code: WGSL_POST });
    const shaderFont = device.createShaderModule({ code: WGSL_FONT_2D });
    const shader2d = device.createShaderModule({ code: WGSL_2D });

    const v3dLayout = {
      arrayStride: VERT_3D_SIZE,
      attributes: [
        { shaderLocation: 0, offset: 0, format: "float32x3" },
        { shaderLocation: 1, offset: 12, format: "float32x3" },
        { shaderLocation: 2, offset: 24, format: "float32x2" },
        { shaderLocation: 3, offset: 32, format: "float32x4" },
      ],
    };

    const shadowBgl = device.createBindGroupLayout({
      entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX, buffer: { type: "uniform" } }],
    });
    const pipelineShadow = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [shadowBgl] }),
      vertex: { module: shaderShadow, entryPoint: "vs_shadow", buffers: [v3dLayout] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth32float", depthWriteEnabled: true, depthCompare: "less", depthBias: 2, depthBiasSlopeScale: 2.0 },
    });

    const bgl3d = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 3, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 4, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 5, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "depth" } },
        { binding: 6, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "comparison" } },
      ],
    });
    const layout3d = device.createPipelineLayout({ bindGroupLayouts: [bgl3d] });
    const hdrFmt = "rgba16float";

    const pipeline3d = device.createRenderPipeline({
      layout: layout3d,
      vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
      fragment: { module: shader3d, entryPoint: "fs_main_hdr", targets: [{ format: hdrFmt }] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
    });
    const pipeline3dWire = device.createRenderPipeline({
      layout: layout3d,
      vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
      fragment: { module: shader3d, entryPoint: "fs_wire_hdr", targets: [{ format: hdrFmt }] },
      primitive: { topology: "line-list", cullMode: "none" },
      depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less-equal" },
    });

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
    const bglInst = device.createBindGroupLayout({
      entries: [{ binding: 0, visibility: GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } }],
    });
    const pipelineInst = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglInst] }),
      vertex: { module: shaderInst, entryPoint: "vs_inst", buffers: [v3dLayout, instLayout] },
      fragment: { module: shaderInst, entryPoint: "fs_inst", targets: [{ format: hdrFmt }] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
    });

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

    const bglExtract = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineExtract = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglExtract] }),
      vertex: { module: shaderPost, entryPoint: "vs_full" },
      fragment: { module: shaderPost, entryPoint: "fs_bloom_extract", targets: [{ format: hdrFmt }] },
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
      vertex: { module: shaderPost, entryPoint: "vs_full" },
      fragment: { module: shaderPost, entryPoint: "fs_bloom_blur", targets: [{ format: hdrFmt }] },
      primitive: { topology: "triangle-list" },
    });

    const bglComp = device.createBindGroupLayout({
      entries: [
        { binding: 0, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 1, visibility: GPUShaderStage.FRAGMENT, texture: { sampleType: "float" } },
        { binding: 2, visibility: GPUShaderStage.FRAGMENT, sampler: { type: "filtering" } },
        { binding: 3, visibility: GPUShaderStage.FRAGMENT, buffer: { type: "uniform" } },
      ],
    });
    const pipelineComp = device.createRenderPipeline({
      layout: device.createPipelineLayout({ bindGroupLayouts: [bglComp] }),
      vertex: { module: shaderPost, entryPoint: "vs_full" },
      fragment: { module: shaderPost, entryPoint: "fs_composite", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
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
    const shadowBuf = device.createBuffer({ size: SHADOW_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const postBuf = device.createBuffer({ size: POST_UNIFORMS_SIZE, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const blurHBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const blurVBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const blurDirScratch = new Float32Array(4);
    const vbo3d = device.createBuffer({ size: MAX_VERTS_3D * VERT_3D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo3d = device.createBuffer({ size: MAX_INDICES_3D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const iboWire = device.createBuffer({ size: MAX_INDICES_3D * 2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const vbo2d = device.createBuffer({ size: MAX_VERTS_2D * VERT_2D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo2d = device.createBuffer({ size: MAX_INDICES_2D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const cubeVbo = device.createBuffer({ size: UNIT_CUBE.verts.byteLength, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const cubeIbo = device.createBuffer({ size: UNIT_CUBE.idx.byteLength, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const instVbo = device.createBuffer({ size: MAX_INSTANCES * INSTANCE_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    device.queue.writeBuffer(cubeVbo, 0, UNIT_CUBE.verts.buffer, UNIT_CUBE.verts.byteOffset, UNIT_CUBE.verts.byteLength);
    device.queue.writeBuffer(cubeIbo, 0, UNIT_CUBE.idx.buffer, UNIT_CUBE.idx.byteOffset, UNIT_CUBE.idx.byteLength);

    const storageUsage = typeof GPUBufferUsage.STORAGE === "number" ? GPUBufferUsage.STORAGE : 0x80;
    const particleBuf = device.createBuffer({ size: PARTICLE_COUNT * PARTICLE_SIZE, usage: storageUsage | GPUBufferUsage.COPY_DST });
    const initParticles = makeInitialParticles(PARTICLE_COUNT);
    device.queue.writeBuffer(particleBuf, 0, initParticles.buffer, 0, initParticles.byteLength);
    const simBuf = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
    const simScratch = new Float32Array([0.016, PARTICLE_COUNT, 0.0, 0.0]);
    const bgInst = device.createBindGroup({ layout: bglInst, entries: [{ binding: 0, resource: { buffer: uniformBuf } }] });
    const bgCompute = pipelineCompute ? device.createBindGroup({
      layout: bglCompute,
      entries: [{ binding: 0, resource: { buffer: particleBuf } }, { binding: 1, resource: { buffer: simBuf } }],
    }) : null;

    const fontBadge = buildFontBadgeQuads("WGPU INST+CS", 268, 344, 1.5, 640, 360, 0.36, 0.90, 0.98, 0.85);
    const fontVbo = device.createBuffer({ size: fontBadge.verts.byteLength, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const fontIbo = device.createBuffer({ size: fontBadge.idx.byteLength, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    device.queue.writeBuffer(fontVbo, 0, fontBadge.verts.buffer, fontBadge.verts.byteOffset, fontBadge.verts.byteLength);
    device.queue.writeBuffer(fontIbo, 0, fontBadge.idx.buffer, fontBadge.idx.byteOffset, fontBadge.idx.byteLength);
    const hasFont = Boolean(fontAtlasData && fontAtlasData.pixels);
    const texFont = hasFont
      ? uploadWebGpuTextureWithMips(device, fontAtlasData.pixels, fontAtlasData.width, fontAtlasData.height, 1)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const samplerFont = device.createSampler({ magFilter: "nearest", minFilter: "nearest", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
    const bgFont = device.createBindGroup({ layout: bglFont, entries: [{ binding: 0, resource: texFont.createView() }, { binding: 1, resource: samplerFont }] });
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const texAlbedo = hasAtlas
      ? uploadWebGpuTextureWithMips(device, atlasData.albedo, atlasData.width, atlasData.height, ATLAS_MIPS)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const texMr = hasAtlas
      ? uploadWebGpuTextureWithMips(device, atlasData.mr, atlasData.width, atlasData.height, ATLAS_MIPS)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const samplerMat = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });
    const samplerLin = device.createSampler({ magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });

    const shadowTex = device.createTexture({
      size: [SHADOW_MAP_SIZE, SHADOW_MAP_SIZE], format: "depth32float",
      usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING,
    });
    const shadowView = shadowTex.createView();
    const samplerShadow = device.createSampler({ compare: "less-equal", magFilter: "linear", minFilter: "linear", addressModeU: "clamp-to-edge", addressModeV: "clamp-to-edge" });

    const shadowBindGroup = device.createBindGroup({ layout: shadowBgl, entries: [{ binding: 0, resource: { buffer: shadowBuf } }] });
    const bindGroup3d = device.createBindGroup({
      layout: bgl3d,
      entries: [
        { binding: 0, resource: { buffer: uniformBuf } },
        { binding: 1, resource: { buffer: shadowBuf } },
        { binding: 2, resource: texAlbedo.createView() },
        { binding: 3, resource: texMr.createView() },
        { binding: 4, resource: samplerMat },
        { binding: 5, resource: shadowView },
        { binding: 6, resource: samplerShadow },
      ],
    });

    let rtW = 0; let rtH = 0;
    let depthTex = null; let hdrTex = null; let bloomA = null; let bloomB = null;
    let depthView = null; let hdrView = null; let bloomAView = null; let bloomBView = null;
    let bgExtract = null; let bgBlurH = null; let bgBlurV = null; let bgComp = null;

    function ensureTargets(w, h) {
      if (hdrTex && rtW === w && rtH === h) return;
      if (depthTex) depthTex.destroy();
      if (hdrTex) hdrTex.destroy();
      if (bloomA) bloomA.destroy();
      if (bloomB) bloomB.destroy();
      rtW = Math.max(1, w); rtH = Math.max(1, h);
      const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

      depthTex = device.createTexture({ size: [rtW, rtH], format: "depth24plus", usage: GPUTextureUsage.RENDER_ATTACHMENT });
      hdrTex = device.createTexture({ size: [rtW, rtH], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      bloomA = device.createTexture({ size: [bw, bh], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      bloomB = device.createTexture({ size: [bw, bh], format: hdrFmt, usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING });
      depthView = depthTex.createView();
      hdrView = hdrTex.createView();
      bloomAView = bloomA.createView();
      bloomBView = bloomB.createView();

      blurDirScratch[0] = 1.0 / bw; blurDirScratch[1] = 0.0; blurDirScratch[2] = 0.0; blurDirScratch[3] = 0.0;
      device.queue.writeBuffer(blurHBuf, 0, blurDirScratch.buffer, 0, 16);
      blurDirScratch[0] = 0.0; blurDirScratch[1] = 1.0 / bh;
      device.queue.writeBuffer(blurVBuf, 0, blurDirScratch.buffer, 0, 16);

      bgExtract = device.createBindGroup({ layout: bglExtract, entries: [{ binding: 0, resource: hdrView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: postBuf }] });
      bgBlurH = device.createBindGroup({ layout: bglBlur, entries: [{ binding: 0, resource: bloomAView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: blurHBuf }] });
      bgBlurV = device.createBindGroup({ layout: bglBlur, entries: [{ binding: 0, resource: bloomBView }, { binding: 1, resource: samplerLin }, { binding: 2, resource: blurVBuf }] });
      bgComp = device.createBindGroup({ layout: bglComp, entries: [{ binding: 0, resource: hdrView }, { binding: 1, resource: bloomAView }, { binding: 2, resource: samplerLin }, { binding: 3, resource: postBuf }] });
    }

    return {
      kind: "webgpu",
      shortLabel: "WebGPU",
      label: isSoftware ? "WebGPU (Software)" : "WebGPU (Hardware)",
      adapterName,
      isSoftware,
      features: "HDR16F • PCF • Bloom • FXAA • Inst+CS",
      render(frame) {
        const w = Math.max(1, canvas.width); const h = Math.max(1, canvas.height);
        ensureTargets(w, h);
        const swapView = context.getCurrentTexture().createView();
        const pp = frame.postUniforms || DEFAULT_POST;
        const ppFlags = frame.postFlags || DEFAULT_POST_U32;
        const bloomOn = ppFlags[12] !== 0;

        let draws = 0; let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;
        const hasInst = Boolean(frame.instanceCount > 0 && frame.instances);
        const has2d = (frame.flags & FLAG_2D) !== 0 && frame.idx2dCount >= 3 && frame.vert2dCount > 0;

        device.queue.writeBuffer(postBuf, 0, pp.buffer, pp.byteOffset, POST_UNIFORMS_SIZE);

        let wireCount = 0;
        if (has3d) {
          device.queue.writeBuffer(uniformBuf, 0, frame.uniforms.buffer, frame.uniforms.byteOffset, UNIFORMS_SIZE);
          const sh = frame.shadowUniforms || ZERO_SHADOW;
          device.queue.writeBuffer(shadowBuf, 0, sh.buffer, sh.byteOffset, SHADOW_UNIFORMS_SIZE);
          device.queue.writeBuffer(vbo3d, 0, frame.verts3d.buffer, frame.verts3d.byteOffset, frame.vert3dCount * VERT_3D_SIZE);
          device.queue.writeBuffer(ibo3d, 0, frame.idx3d.buffer, frame.idx3d.byteOffset, frame.idx3dCount * 4);
          if (frame.wireframe) {
            wireCount = buildWireIndices(frame.idx3d, frame.idx3dCount, wireScratch);
            device.queue.writeBuffer(iboWire, 0, wireScratch.buffer, 0, wireCount * 4);
          }
        }
        if (hasInst) {
          device.queue.writeBuffer(instVbo, 0, frame.instances.buffer, frame.instances.byteOffset, frame.instanceCount * INSTANCE_SIZE);
        }
        if (has2d) {
          device.queue.writeBuffer(vbo2d, 0, frame.verts2d.buffer, frame.verts2d.byteOffset, frame.vert2dCount * VERT_2D_SIZE);
          device.queue.writeBuffer(ibo2d, 0, frame.idx2d.buffer, frame.idx2d.byteOffset, frame.idx2dCount * 4);
        }

        const enc = device.createCommandEncoder();
        if (pipelineCompute && bgCompute && typeof enc.beginComputePass === "function") {
          simScratch[2] = frame.uniforms[43] || 0;
          device.queue.writeBuffer(simBuf, 0, simScratch.buffer, 0, 16);
          const cp = enc.beginComputePass();
          cp.setPipeline(pipelineCompute);
          cp.setBindGroup(0, bgCompute);
          cp.dispatchWorkgroups(Math.ceil(PARTICLE_COUNT / 64), 1, 1);
          cp.end();
        }
        if (has3d && !frame.wireframe) {
          const sp = enc.beginRenderPass({ colorAttachments: [], depthStencilAttachment: { view: shadowView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "store" } });
          sp.setPipeline(pipelineShadow);
          sp.setBindGroup(0, shadowBindGroup);
          sp.setVertexBuffer(0, vbo3d);
          sp.setIndexBuffer(ibo3d, "uint32");
          sp.drawIndexed(frame.idx3dCount);
          sp.end();
          draws++;
        }

        const p3 = enc.beginRenderPass({
          colorAttachments: [{
            view: hdrView,
            clearValue: { r: Math.pow(frame.clearR, 2.2), g: Math.pow(frame.clearG, 2.2), b: Math.pow(frame.clearB, 2.2), a: 1.0 },
            loadOp: "clear",
            storeOp: "store",
          }],
          depthStencilAttachment: { view: depthView, depthClearValue: 1.0, depthLoadOp: "clear", depthStoreOp: "discard" },
        });
        if (has3d) {
          p3.setBindGroup(0, bindGroup3d);
          p3.setVertexBuffer(0, vbo3d);
          if (frame.wireframe && wireCount >= 2) {
            p3.setPipeline(pipeline3dWire);
            p3.setIndexBuffer(iboWire, "uint32");
            p3.drawIndexed(wireCount);
          } else {
            p3.setPipeline(pipeline3d);
            p3.setIndexBuffer(ibo3d, "uint32");
            p3.drawIndexed(frame.idx3dCount);
          }
          tris += (frame.idx3dCount / 3) | 0;
          draws++;
        }
        if (hasInst && !frame.wireframe) {
          p3.setPipeline(pipelineInst);
          p3.setBindGroup(0, bgInst);
          p3.setVertexBuffer(0, cubeVbo);
          p3.setVertexBuffer(1, instVbo);
          p3.setIndexBuffer(cubeIbo, "uint32");
          p3.drawIndexed(36, frame.instanceCount);
          tris += frame.instanceCount * 12;
          draws++;
        }
        p3.end();

        if (bloomOn) {
          const pe = enc.beginRenderPass({ colorAttachments: [{ view: bloomAView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          pe.setPipeline(pipelineExtract); pe.setBindGroup(0, bgExtract); pe.draw(3); pe.end();
          const ph = enc.beginRenderPass({ colorAttachments: [{ view: bloomBView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          ph.setPipeline(pipelineBlur); ph.setBindGroup(0, bgBlurH); ph.draw(3); ph.end();
          const pv = enc.beginRenderPass({ colorAttachments: [{ view: bloomAView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
          pv.setPipeline(pipelineBlur); pv.setBindGroup(0, bgBlurV); pv.draw(3); pv.end();
          draws += 3;
        }

        const pc = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "clear", clearValue: { r: 0, g: 0, b: 0, a: 1 }, storeOp: "store" }] });
        pc.setPipeline(pipelineComp); pc.setBindGroup(0, bgComp); pc.draw(3); pc.end();
        draws++;

        if (has2d) {
          const p2 = enc.beginRenderPass({ colorAttachments: [{ view: swapView, loadOp: "load", storeOp: "store" }] });
          p2.setPipeline(pipeline2d);
          p2.setVertexBuffer(0, vbo2d);
          p2.setIndexBuffer(ibo2d, "uint32");
          p2.drawIndexed(frame.idx2dCount);
          if (hasFont) {
            p2.setPipeline(pipelineFont);
            p2.setBindGroup(0, bgFont);
            p2.setVertexBuffer(0, fontVbo);
            p2.setIndexBuffer(fontIbo, "uint32");
            p2.drawIndexed(fontBadge.idxCount);
            draws++;
          }
          p2.end();
          draws++;
          tris += (frame.idx2dCount / 3) | 0;
        }

        device.queue.submit([enc.finish()]);
        return { draws, tris };
      },
      dispose() {
        if (depthTex) depthTex.destroy();
        if (hdrTex) hdrTex.destroy();
        if (bloomA) bloomA.destroy();
        if (bloomB) bloomB.destroy();
        shadowTex.destroy(); texAlbedo.destroy(); texMr.destroy(); texFont.destroy();
        uniformBuf.destroy(); shadowBuf.destroy(); postBuf.destroy(); blurHBuf.destroy(); blurVBuf.destroy();
        cubeVbo.destroy(); cubeIbo.destroy(); instVbo.destroy(); particleBuf.destroy(); simBuf.destroy();
        fontVbo.destroy(); fontIbo.destroy();
        vbo3d.destroy(); ibo3d.destroy(); iboWire.destroy(); vbo2d.destroy(); ibo2d.destroy();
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

  function createWebGl2Backend(canvas, atlasData, fontAtlasData) {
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

    const progShadow = compileGlProgram(gl, GLSL_SHADOW_VS, GLSL_SHADOW_FS);
    const prog3d = compileGlProgram(gl, GLSL_3D_VS, GLSL_3D_FS);
    const progInst = compileGlProgram(gl, GLSL_INST_VS, GLSL_INST_FS);
    const progExtract = compileGlProgram(gl, GLSL_FULL_VS, GLSL_BLOOM_EXTRACT_FS);
    const progBlur = compileGlProgram(gl, GLSL_FULL_VS, GLSL_BLOOM_BLUR_FS);
    const progComp = compileGlProgram(gl, GLSL_FULL_VS, GLSL_COMPOSITE_FS);
    const progFont = compileGlProgram(gl, GLSL_FONT_VS, GLSL_FONT_FS);
    const prog2d = compileGlProgram(gl, GLSL_2D_VS, GLSL_2D_FS);

    const locInst = {
      vp: gl.getUniformLocation(progInst, "u_view_proj"),
      sunDir: gl.getUniformLocation(progInst, "u_sun_dir_intensity"),
      sunCol: gl.getUniformLocation(progInst, "u_sun_color_ambient"),
    };
    const locFontTex = gl.getUniformLocation(progFont, "u_font_tex");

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
      lightVp: gl.getUniformLocation(prog3d, "u_light_vp"),
      shadowParams: gl.getUniformLocation(prog3d, "u_shadow_params"),
      albedoTex: gl.getUniformLocation(prog3d, "u_albedo_tex"),
      mrTex: gl.getUniformLocation(prog3d, "u_mr_tex"),
      shadowMap: gl.getUniformLocation(prog3d, "u_shadow_map"),
      isWire: gl.getUniformLocation(prog3d, "u_is_wire"),
      hdrOut: gl.getUniformLocation(prog3d, "u_hdr_out"),
    };
    const locExt = { tex: gl.getUniformLocation(progExtract, "u_in_tex"), sp: gl.getUniformLocation(progExtract, "u_screen_params") };
    const locBlur = { tex: gl.getUniformLocation(progBlur, "u_blur_tex"), dir: gl.getUniformLocation(progBlur, "u_blur_dir") };
    const locComp = {
      hdr: gl.getUniformLocation(progComp, "u_hdr_tex"),
      bloom: gl.getUniformLocation(progComp, "u_bloom_tex"),
      sp: gl.getUniformLocation(progComp, "u_screen_params"),
      tp: gl.getUniformLocation(progComp, "u_tone_params"),
      vig: gl.getUniformLocation(progComp, "u_vig_ab"),
      flags: gl.getUniformLocation(progComp, "u_flags"),
    };

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const texAlbedo = hasAtlas ? createGlTexture(gl, atlasData.albedo, atlasData.width, atlasData.height, true) : createGlTexture(gl, WHITE_1X1, 1, 1, false);
    const texMr = hasAtlas ? createGlTexture(gl, atlasData.mr, atlasData.width, atlasData.height, true) : createGlTexture(gl, WHITE_1X1, 1, 1, false);

    const hasFont = Boolean(fontAtlasData && fontAtlasData.pixels);
    const texFont = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texFont);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, hasFont ? fontAtlasData.width : 1, hasFont ? fontAtlasData.height : 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, hasFont ? fontAtlasData.pixels : WHITE_1X1);

    const shadowTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, shadowTex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT32F, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, gl.DEPTH_COMPONENT, gl.FLOAT, null);
    const shadowFbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowTex, 0);
    gl.drawBuffers([gl.NONE]); gl.readBuffer(gl.NONE);
    let hasShadows = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    if (!hasShadows) {
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
      hasShadows = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);

    let rtW = 0; let rtH = 0;
    let hdrRt = null; let hdrDepth = null; let bloomARt = null; let bloomBRt = null;
    let hasPost = false;

    function destroyPostTargets() {
      if (hdrRt) { gl.deleteFramebuffer(hdrRt.fbo); gl.deleteTexture(hdrRt.tex); hdrRt = null; }
      if (hdrDepth) { gl.deleteRenderbuffer(hdrDepth); hdrDepth = null; }
      if (bloomARt) { gl.deleteFramebuffer(bloomARt.fbo); gl.deleteTexture(bloomARt.tex); bloomARt = null; }
      if (bloomBRt) { gl.deleteFramebuffer(bloomBRt.fbo); gl.deleteTexture(bloomBRt.tex); bloomBRt = null; }
    }

    function ensurePostTargets(w, h) {
      if (hdrRt && rtW === w && rtH === h) return;
      destroyPostTargets();
      rtW = Math.max(1, w); rtH = Math.max(1, h);
      const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

      hdrRt = makeColorTarget(gl, rtW, rtH, hdrInternalFmt, hdrType);
      hdrDepth = gl.createRenderbuffer();
      gl.bindRenderbuffer(gl.RENDERBUFFER, hdrDepth);
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, rtW, rtH);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, hdrDepth);
      let ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;

      if (!ok && hdrInternalFmt !== gl.RGBA8) {
        destroyPostTargets();
        hdrInternalFmt = gl.RGBA8; hdrType = gl.UNSIGNED_BYTE; hdrLabel = "RGBA8";
        hdrRt = makeColorTarget(gl, rtW, rtH, hdrInternalFmt, hdrType);
        hdrDepth = gl.createRenderbuffer();
        gl.bindRenderbuffer(gl.RENDERBUFFER, hdrDepth);
        gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, rtW, rtH);
        gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, hdrDepth);
        ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
      }

      if (ok) {
        bloomARt = makeColorTarget(gl, bw, bh, hdrInternalFmt, hdrType);
        const okA = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        bloomBRt = makeColorTarget(gl, bw, bh, hdrInternalFmt, hdrType);
        const okB = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
        hasPost = okA && okB;
      } else {
        hasPost = false;
      }
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    }

    const vaoEmpty = gl.createVertexArray();
    const vao3d = gl.createVertexArray();
    const vbo3d = gl.createBuffer();
    const ibo3d = gl.createBuffer();
    const iboWire = gl.createBuffer();
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);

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

    const vaoInst = gl.createVertexArray();
    const cubeVbo = gl.createBuffer();
    const cubeIbo = gl.createBuffer();
    const instVbo = gl.createBuffer();
    gl.bindVertexArray(vaoInst);
    gl.bindBuffer(gl.ARRAY_BUFFER, cubeVbo);
    gl.bufferData(gl.ARRAY_BUFFER, UNIT_CUBE.verts, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, VERT_3D_SIZE, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, VERT_3D_SIZE, 12);
    gl.bindBuffer(gl.ARRAY_BUFFER, instVbo);
    gl.bufferData(gl.ARRAY_BUFFER, MAX_INSTANCES * INSTANCE_SIZE, gl.DYNAMIC_DRAW);
    for (let c = 0; c < 5; c++) {
      const aLoc = 4 + c;
      gl.enableVertexAttribArray(aLoc);
      gl.vertexAttribPointer(aLoc, 4, gl.FLOAT, false, INSTANCE_SIZE, c * 16);
      gl.vertexAttribDivisor(aLoc, 1);
    }
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, cubeIbo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, UNIT_CUBE.idx, gl.STATIC_DRAW);
    gl.bindVertexArray(null);

    const fontBadge = buildFontBadgeQuads("GL2 INSTANCED", 272, 344, 1.5, 640, 360, 0.36, 0.90, 0.98, 0.88);
    const vaoFont = gl.createVertexArray();
    const fontVbo = gl.createBuffer();
    const fontIbo = gl.createBuffer();
    gl.bindVertexArray(vaoFont);
    gl.bindBuffer(gl.ARRAY_BUFFER, fontVbo);
    gl.bufferData(gl.ARRAY_BUFFER, fontBadge.verts, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, VERT_2D_SIZE, 0);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, VERT_2D_SIZE, 8);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.FLOAT, false, VERT_2D_SIZE, 16);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, fontIbo);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, fontBadge.idx, gl.STATIC_DRAW);
    gl.bindVertexArray(null);

    ensurePostTargets(canvas.width || 640, canvas.height || 360);

    return {
      kind: "webgl2",
      shortLabel: "WebGL2",
      label: isSoftware ? "WebGL2 (Software)" : "WebGL2 (Hardware)",
      adapterName,
      isSoftware,
      features: hasPost ? `${hdrLabel} • ${hasShadows ? "PCF • " : ""}Bloom • FXAA • Inst` : "PBR Atlas • Inst",
      render(frame) {
        ensurePostTargets(canvas.width, canvas.height);
        const pp = frame.postUniforms || DEFAULT_POST;
        const pf = frame.postFlags || DEFAULT_POST_U32;
        const bloomOn = hasPost && pf[12] !== 0;

        let draws = 0; let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;
        const sh = frame.shadowUniforms || ZERO_SHADOW;

        if (has3d) {
          gl.bindVertexArray(vao3d);
          gl.bindBuffer(gl.ARRAY_BUFFER, vbo3d);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.verts3d.subarray(0, frame.vert3dCount * VERT_3D_SIZE));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, frame.idx3d.subarray(0, frame.idx3dCount));

          if (hasShadows && !frame.wireframe) {
            gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
            gl.viewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
            gl.clearDepth(1.0); gl.clear(gl.DEPTH_BUFFER_BIT);
            gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS);
            gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK);
            gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(2.0, 2.0);
            gl.colorMask(false, false, false, false);
            gl.useProgram(progShadow);
            gl.uniformMatrix4fv(locShadowVp, false, sh.subarray(0, 16));
            gl.drawElements(gl.TRIANGLES, frame.idx3dCount, gl.UNSIGNED_INT, 0);
            gl.colorMask(true, true, true, true);
            gl.disable(gl.POLYGON_OFFSET_FILL);
            draws++;
          }
        }

        // Scene pass into HDR FBO (or directly to screen if post FBOs unavailable).
        gl.bindFramebuffer(gl.FRAMEBUFFER, hasPost ? hdrRt.fbo : null);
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
          gl.uniformMatrix4fv(loc.lightVp, false, sh.subarray(0, 16));
          gl.uniform4fv(loc.shadowParams, hasShadows ? sh.subarray(16, 20) : ZERO_SHADOW.subarray(0, 4));
          gl.uniform1i(loc.hdrOut, hasPost ? 1 : 0);

          gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, texAlbedo); gl.uniform1i(loc.albedoTex, 0);
          gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, texMr); gl.uniform1i(loc.mrTex, 1);
          gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, shadowTex); gl.uniform1i(loc.shadowMap, 2);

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
          tris += (frame.idx3dCount / 3) | 0;
          draws++;
        }

        if (frame.instanceCount > 0 && frame.instances && !frame.wireframe) {
          gl.useProgram(progInst);
          gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS); gl.disable(gl.BLEND);
          gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK); gl.frontFace(gl.CCW);
          const u = frame.uniforms;
          gl.uniformMatrix4fv(locInst.vp, false, u.subarray(0, 16));
          gl.uniform4fv(locInst.sunDir, u.subarray(20, 24));
          gl.uniform4fv(locInst.sunCol, u.subarray(24, 28));
          gl.bindVertexArray(vaoInst);
          gl.bindBuffer(gl.ARRAY_BUFFER, instVbo);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.instances.subarray(0, frame.instanceCount * INSTANCE_SIZE));
          gl.drawElementsInstanced(gl.TRIANGLES, 36, gl.UNSIGNED_INT, 0, frame.instanceCount);
          tris += frame.instanceCount * 12;
          draws++;
        }

        if (hasPost) {
          gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.disable(gl.BLEND);
          gl.bindVertexArray(vaoEmpty);
          const bw = Math.max(1, rtW >> 1); const bh = Math.max(1, rtH >> 1);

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

          gl.bindFramebuffer(gl.FRAMEBUFFER, null);
          gl.viewport(0, 0, canvas.width, canvas.height);
          gl.useProgram(progComp);
          gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, hdrRt.tex); gl.uniform1i(locComp.hdr, 0);
          gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, bloomARt.tex); gl.uniform1i(locComp.bloom, 1);
          gl.uniform4fv(locComp.sp, pp.subarray(0, 4));
          gl.uniform4fv(locComp.tp, pp.subarray(4, 8));
          gl.uniform4fv(locComp.vig, pp.subarray(8, 12));
          gl.uniform4i(locComp.flags, pf[12] | 0, pf[13] | 0, pf[14] | 0, pf[15] | 0);
          gl.drawArrays(gl.TRIANGLES, 0, 3);
          draws++;
        }

        // Crisp 2D HUD rendered directly to swapchain AFTER bloom/FXAA/tonemap.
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
          draws++;
          tris += (frame.idx2dCount / 3) | 0;
        }

        gl.bindVertexArray(null);
        return { draws, tris };
      },
      dispose() {
        destroyPostTargets();
        gl.deleteFramebuffer(shadowFbo); gl.deleteTexture(shadowTex);
        gl.deleteTexture(texAlbedo); gl.deleteTexture(texMr); gl.deleteTexture(texFont);
        gl.deleteVertexArray(vaoEmpty); gl.deleteVertexArray(vao3d); gl.deleteVertexArray(vao2d);
        gl.deleteVertexArray(vaoInst); gl.deleteVertexArray(vaoFont);
        gl.deleteBuffer(cubeVbo); gl.deleteBuffer(cubeIbo); gl.deleteBuffer(instVbo);
        gl.deleteBuffer(fontVbo); gl.deleteBuffer(fontIbo);
        gl.deleteBuffer(vbo3d); gl.deleteBuffer(ibo3d); gl.deleteBuffer(iboWire); gl.deleteBuffer(vbo2d); gl.deleteBuffer(ibo2d);
        gl.deleteProgram(progShadow); gl.deleteProgram(prog3d); gl.deleteProgram(progInst);
        gl.deleteProgram(progExtract); gl.deleteProgram(progBlur); gl.deleteProgram(progComp);
        gl.deleteProgram(progFont); gl.deleteProgram(prog2d);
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
      SHADOW_UNIFORMS_SIZE, POST_UNIFORMS_SIZE, SHADOW_MAP_SIZE, ATLAS_SIZE,
    },
  };
})();
