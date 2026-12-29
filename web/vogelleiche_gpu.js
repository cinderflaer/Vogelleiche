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
  const SHADOW_MAP_SIZE = 1024;
  const ATLAS_HEADER_SIZE = 16;
  const ATLAS_SIZE = 256;
  const ATLAS_PLANE_BYTES = ATLAS_SIZE * ATLAS_SIZE * 4;
  const ATLAS_MIPS = 5;

  const FLAG_3D = 1;
  const FLAG_2D = 2;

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
    // Exclude emissive light orbs, lasers, and sparks from casting shadows.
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

fn aces_tonemap(x: vec3<f32>) -> vec3<f32> {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3<f32>(0.0), vec3<f32>(1.0));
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
  if (n_dot_l <= 0.0) {
    return vec3<f32>(0.0);
  }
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
  if (strength <= 0.001) {
    return 1.0;
  }
  let light_clip = sh.light_view_proj * vec4<f32>(world_pos, 1.0);
  if (light_clip.w <= 0.0001) {
    return 1.0;
  }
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
      let off = vec2<f32>(f32(dx), f32(dy)) * texel;
      lit += textureSampleCompareLevel(t_shadow, s_shadow, uv + off, depth - bias);
    }
  }
  let avg = lit / 9.0;
  return mix(1.0, avg, strength);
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
fn fs_main(inp: VsOut) -> @location(0) vec4<f32> {
  // Sample material maps unconditionally in uniform control flow for valid mip derivatives.
  let tex_albedo = textureSample(t_albedo, s_mat, inp.uv).rgb;
  let tex_mr = textureSample(t_mr, s_mat, inp.uv).rgb;

  let dist = length(u.camera_pos.xyz - inp.world_pos);
  let fog_amt = clamp(1.0 - exp(-u.fog_color_density.w * dist), 0.0, 1.0);
  let base_linear = pow(max(inp.color.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));
  let fog_linear = pow(max(u.fog_color_density.rgb, vec3<f32>(0.0)), vec3<f32>(2.2));

  var col: vec3<f32>;
  if (inp.color.a < 0.05) {
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let n = normalize(inp.normal);
    let core = pow(clamp(abs(dot(n, v)), 0.0, 1.0), 2.5);
    col = base_linear * (1.15 + core * 0.85);
  } else {
    let n = normalize(inp.normal);
    let v = normalize(u.camera_pos.xyz - inp.world_pos);
    let albedo = base_linear * pow(max(tex_albedo, vec3<f32>(0.0)), vec3<f32>(2.2));
    let metallic = clamp((inp.color.a * 0.65 + u.render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    let roughness = clamp(u.render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    let f0 = mix(vec3<f32>(0.04), albedo, metallic);

    let l_dir = normalize(u.sun_dir_intensity.xyz);
    let sun_n_dot_l = max(dot(n, l_dir), 0.0);
    let shadow = sample_shadow_pcf(inp.world_pos, sun_n_dot_l);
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
  col = aces_tonemap(col * u.render_params.z);
  return vec4<f32>(pow(max(col, vec3<f32>(0.0)), vec3<f32>(1.0 / 2.2)), 1.0);
}

@fragment
fn fs_wire(inp: VsOut) -> @location(0) vec4<f32> {
  let c = select(inp.color.rgb, vec3<f32>(0.90, 0.14, 0.26), inp.color.a >= 0.05);
  return vec4<f32>(c, 1.0);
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
    vec3 wc = v_color.a < 0.05 ? v_color.rgb : vec3(0.90, 0.14, 0.26);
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
    float core = pow(clamp(abs(dot(n, v)), 0.0, 1.0), 2.5);
    col = base_lin * (1.15 + core * 0.85);
  } else {
    vec3 n = normalize(v_normal);
    vec3 v = normalize(u_camera_pos.xyz - v_world_pos);
    vec3 albedo = base_lin * pow(max(tex_albedo, vec3(0.0)), vec3(2.2));
    float metallic = clamp((v_color.a * 0.65 + u_render_params.x * 0.35) * tex_mr.b, 0.0, 1.0);
    float rough = clamp(u_render_params.y * tex_mr.g + 0.08, 0.08, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);

    vec3 l_dir = normalize(u_sun_dir_intensity.xyz);
    float nl = max(dot(n, l_dir), 0.0);
    float shadow = sample_shadow_pcf(v_world_pos, nl);
    vec3 lit = eval_light(
      n, v, l_dir,
      u_sun_color_ambient.rgb * u_sun_dir_intensity.w * shadow,
      albedo, metallic, rough, f0
    );

    vec3 to_pt = u_pt_pos_radius.xyz - v_world_pos;
    float pt_dist = length(to_pt);
    float pt_r = max(u_pt_pos_radius.w, 0.1);
    if (pt_dist < pt_r) {
      float att = pow(clamp(1.0 - pt_dist / pt_r, 0.0, 1.0), 2.0);
      lit += eval_light(
        n, v, normalize(to_pt),
        u_pt_color_intensity.rgb * (u_pt_color_intensity.w * att),
        albedo, metallic, rough, f0
      );
    }

    float hemi = 0.55 + 0.45 * n.y;
    vec3 ambient = albedo * u_sun_color_ambient.w * hemi;
    float rim = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 3.0) * 0.18;
    col = ambient + lit + mix(vec3(0.08, 0.12, 0.18), albedo, 0.4) * rim;
  }

  col = mix(col, fog_lin, fog_amt * (v_color.a < 0.05 ? 0.35 : 1.0));
  col = aces(col * u_render_params.z);
  frag_color = vec4(pow(max(col, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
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
  const WHITE_1X1 = new Uint8Array([255, 255, 255, 255]);

  function buildWireIndices(src, triIdxCount, dst) {
    let out = 0;
    const cap = dst.length;
    for (let i = 0; i + 2 < triIdxCount && out + 6 <= cap; i += 3) {
      const a = src[i];
      const b = src[i + 1];
      const c = src[i + 2];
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
          const sx = x * 2;
          const sy = y * 2;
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

  function createStreamReader(wasmMemory, streamPtr, shadowPtr, atlasPtr) {
    let cachedBuf = null;
    let f32 = null;
    let u32 = null;
    let uniformsView = null;
    let verts3dView = null;
    let idx3dView = null;
    let verts2dView = null;
    let idx2dView = null;
    let shadowView = null;
    let atlasHeader = null;
    let albedoView = null;
    let mrView = null;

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
        if (atlasPtr) {
          atlasHeader = new Uint32Array(buf, atlasPtr, ATLAS_HEADER_SIZE / 4);
          albedoView = new Uint8Array(buf, atlasPtr + ATLAS_HEADER_SIZE, ATLAS_PLANE_BYTES);
          mrView = new Uint8Array(buf, atlasPtr + ATLAS_HEADER_SIZE + ATLAS_PLANE_BYTES, ATLAS_PLANE_BYTES);
        }
      }
    }

    return {
      read() {
        sync();
        return {
          clearR: f32[0],
          clearG: f32[1],
          clearB: f32[2],
          clearA: f32[3],
          viewportW: u32[4],
          viewportH: u32[5],
          wireframe: u32[6],
          flags: u32[7],
          vert3dCount: Math.min(u32[8], MAX_VERTS_3D),
          idx3dCount: Math.min(u32[9], MAX_INDICES_3D),
          vert2dCount: Math.min(u32[10], MAX_VERTS_2D),
          idx2dCount: Math.min(u32[11], MAX_INDICES_2D),
          uniforms: uniformsView,
          shadowUniforms: shadowView,
          verts3d: verts3dView,
          idx3d: idx3dView,
          verts2d: verts2dView,
          idx2d: idx2dView,
        };
      },
      readAtlas() {
        sync();
        if (!atlasHeader || !albedoView || !mrView) return null;
        return {
          width: atlasHeader[0] || ATLAS_SIZE,
          height: atlasHeader[1] || ATLAS_SIZE,
          albedo: albedoView,
          mr: mrView,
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
      size: [width, height, 1],
      mipLevelCount: mipCount,
      format: "rgba8unorm",
      usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST,
    });
    const mips = buildMipLevels(rgba, width, height, mipCount);
    for (let lv = 0; lv < mips.length; lv++) {
      const m = mips[lv];
      device.queue.writeTexture(
        { texture: tex, mipLevel: lv },
        m.data,
        { bytesPerRow: m.width * 4, rowsPerImage: m.height },
        { width: m.width, height: m.height, depthOrArrayLayers: 1 },
      );
    }
    return tex;
  }

  async function createWebGpuBackend(canvas, onLost, atlasData) {
    if (!navigator.gpu) throw new Error("navigator.gpu unavailable");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("No WebGPU adapter found");

    const info = adapter.info || (adapter.requestAdapterInfo ? await adapter.requestAdapterInfo().catch(() => null) : null);
    const adapterName = formatAdapterName(info);
    const isSoftware = SOFTWARE_HINT_RE.test(adapterName) || Boolean(info && info.isFallbackAdapter);

    const device = await adapter.requestDevice();
    if (typeof onLost === "function") {
      device.lost.then((lostInfo) => {
        if (lostInfo && lostInfo.reason !== "destroyed") {
          onLost(lostInfo.message || "WebGPU device lost");
        }
      });
    }

    const context = canvas.getContext("webgpu");
    if (!context) throw new Error("Failed to acquire WebGPU canvas context");

    let format = navigator.gpu.getPreferredCanvasFormat();
    if (format.endsWith("-srgb")) format = format.replace(/-srgb$/, "");
    context.configure({ device, format, alphaMode: "opaque" });

    const shaderShadow = device.createShaderModule({ code: WGSL_SHADOW });
    const shader3d = device.createShaderModule({ code: WGSL_3D });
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
    const pipelineLayout3d = device.createPipelineLayout({ bindGroupLayouts: [bgl3d] });

    const pipeline3d = device.createRenderPipeline({
      layout: pipelineLayout3d,
      vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
      fragment: { module: shader3d, entryPoint: "fs_main", targets: [{ format }] },
      primitive: { topology: "triangle-list", cullMode: "back", frontFace: "ccw" },
      depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less" },
    });

    const pipeline3dWire = device.createRenderPipeline({
      layout: pipelineLayout3d,
      vertex: { module: shader3d, entryPoint: "vs_main", buffers: [v3dLayout] },
      fragment: { module: shader3d, entryPoint: "fs_wire", targets: [{ format }] },
      primitive: { topology: "line-list", cullMode: "none" },
      depthStencil: { format: "depth24plus", depthWriteEnabled: true, depthCompare: "less-equal" },
    });

    const pipeline2d = device.createRenderPipeline({
      layout: "auto",
      vertex: {
        module: shader2d,
        entryPoint: "vs_2d",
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
        module: shader2d,
        entryPoint: "fs_2d",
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
    const vbo3d = device.createBuffer({ size: MAX_VERTS_3D * VERT_3D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo3d = device.createBuffer({ size: MAX_INDICES_3D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const iboWire = device.createBuffer({ size: MAX_INDICES_3D * 2 * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const vbo2d = device.createBuffer({ size: MAX_VERTS_2D * VERT_2D_SIZE, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
    const ibo2d = device.createBuffer({ size: MAX_INDICES_2D * 4, usage: GPUBufferUsage.INDEX | GPUBufferUsage.COPY_DST });
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const texAlbedo = hasAtlas
      ? uploadWebGpuTextureWithMips(device, atlasData.albedo, atlasData.width, atlasData.height, ATLAS_MIPS)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const texMr = hasAtlas
      ? uploadWebGpuTextureWithMips(device, atlasData.mr, atlasData.width, atlasData.height, ATLAS_MIPS)
      : uploadWebGpuTextureWithMips(device, WHITE_1X1, 1, 1, 1);
    const samplerMat = device.createSampler({
      magFilter: "linear",
      minFilter: "linear",
      mipmapFilter: "linear",
      addressModeU: "clamp-to-edge",
      addressModeV: "clamp-to-edge",
    });

    const shadowTex = device.createTexture({
      size: [SHADOW_MAP_SIZE, SHADOW_MAP_SIZE],
      format: "depth32float",
      usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.TEXTURE_BINDING,
    });
    const shadowView = shadowTex.createView();
    const samplerShadow = device.createSampler({
      compare: "less-equal",
      magFilter: "linear",
      minFilter: "linear",
      addressModeU: "clamp-to-edge",
      addressModeV: "clamp-to-edge",
    });

    const shadowBindGroup = device.createBindGroup({
      layout: shadowBgl,
      entries: [{ binding: 0, resource: { buffer: shadowBuf } }],
    });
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

    let depthTex = null;
    let depthW = 0;
    let depthH = 0;

    function ensureDepth(w, h) {
      if (!depthTex || depthW !== w || depthH !== h) {
        if (depthTex) depthTex.destroy();
        depthW = Math.max(1, w);
        depthH = Math.max(1, h);
        depthTex = device.createTexture({
          size: [depthW, depthH],
          format: "depth24plus",
          usage: GPUTextureUsage.RENDER_ATTACHMENT,
        });
      }
      return depthTex.createView();
    }

    return {
      kind: "webgpu",
      shortLabel: "WebGPU",
      label: isSoftware ? "WebGPU (Software)" : "WebGPU (Hardware)",
      adapterName,
      isSoftware,
      features: hasAtlas ? "PCF Shadows + PBR Atlas" : "PCF Shadows",
      render(frame) {
        const w = Math.max(1, canvas.width);
        const h = Math.max(1, canvas.height);
        const colorView = context.getCurrentTexture().createView();
        const depthView = ensureDepth(w, h);

        let draws = 0;
        let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;
        const has2d = (frame.flags & FLAG_2D) !== 0 && frame.idx2dCount >= 3 && frame.vert2dCount > 0;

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
        if (has2d) {
          device.queue.writeBuffer(vbo2d, 0, frame.verts2d.buffer, frame.verts2d.byteOffset, frame.vert2dCount * VERT_2D_SIZE);
          device.queue.writeBuffer(ibo2d, 0, frame.idx2d.buffer, frame.idx2d.byteOffset, frame.idx2dCount * 4);
        }

        const enc = device.createCommandEncoder();
        if (has3d && !frame.wireframe) {
          const shadowPass = enc.beginRenderPass({
            colorAttachments: [],
            depthStencilAttachment: {
              view: shadowView,
              depthClearValue: 1.0,
              depthLoadOp: "clear",
              depthStoreOp: "store",
            },
          });
          shadowPass.setPipeline(pipelineShadow);
          shadowPass.setBindGroup(0, shadowBindGroup);
          shadowPass.setVertexBuffer(0, vbo3d);
          shadowPass.setIndexBuffer(ibo3d, "uint32");
          shadowPass.drawIndexed(frame.idx3dCount);
          shadowPass.end();
          draws++;
        }

        const pass3d = enc.beginRenderPass({
          colorAttachments: [{
            view: colorView,
            clearValue: { r: frame.clearR, g: frame.clearG, b: frame.clearB, a: 1.0 },
            loadOp: "clear",
            storeOp: "store",
          }],
          depthStencilAttachment: {
            view: depthView,
            depthClearValue: 1.0,
            depthLoadOp: "clear",
            depthStoreOp: "discard",
          },
        });
        if (has3d) {
          pass3d.setBindGroup(0, bindGroup3d);
          pass3d.setVertexBuffer(0, vbo3d);
          if (frame.wireframe && wireCount >= 2) {
            pass3d.setPipeline(pipeline3dWire);
            pass3d.setIndexBuffer(iboWire, "uint32");
            pass3d.drawIndexed(wireCount);
          } else {
            pass3d.setPipeline(pipeline3d);
            pass3d.setIndexBuffer(ibo3d, "uint32");
            pass3d.drawIndexed(frame.idx3dCount);
          }
          tris += (frame.idx3dCount / 3) | 0;
          draws++;
        }
        pass3d.end();

        if (has2d) {
          const pass2d = enc.beginRenderPass({
            colorAttachments: [{ view: colorView, loadOp: "load", storeOp: "store" }],
          });
          pass2d.setPipeline(pipeline2d);
          pass2d.setVertexBuffer(0, vbo2d);
          pass2d.setIndexBuffer(ibo2d, "uint32");
          pass2d.drawIndexed(frame.idx2dCount);
          pass2d.end();
          draws++;
          tris += (frame.idx2dCount / 3) | 0;
        }

        device.queue.submit([enc.finish()]);
        return { draws, tris };
      },
      dispose() {
        if (depthTex) depthTex.destroy();
        shadowTex.destroy();
        texAlbedo.destroy();
        texMr.destroy();
        uniformBuf.destroy();
        shadowBuf.destroy();
        vbo3d.destroy();
        ibo3d.destroy();
        iboWire.destroy();
        vbo2d.destroy();
        ibo2d.destroy();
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
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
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
    if (mipmap && width > 1 && height > 1) {
      gl.generateMipmap(gl.TEXTURE_2D);
    }
    return tex;
  }

  function createWebGl2Backend(canvas, atlasData) {
    const gl = canvas.getContext("webgl2", { antialias: true, alpha: false, depth: true, preserveDrawingBuffer: true });
    if (!gl) throw new Error("WebGL2 unavailable");

    let adapterName = gl.getParameter(gl.RENDERER) || "WebGL2 Adapter";
    const dbg = gl.getExtension("WEBGL_debug_renderer_info");
    if (dbg) {
      adapterName = gl.getParameter(dbg.UNMASKED_RENDERER_WEBGL) || adapterName;
    }
    const isSoftware = SOFTWARE_HINT_RE.test(adapterName);

    const progShadow = compileGlProgram(gl, GLSL_SHADOW_VS, GLSL_SHADOW_FS);
    const prog3d = compileGlProgram(gl, GLSL_3D_VS, GLSL_3D_FS);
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
      lightVp: gl.getUniformLocation(prog3d, "u_light_vp"),
      shadowParams: gl.getUniformLocation(prog3d, "u_shadow_params"),
      albedoTex: gl.getUniformLocation(prog3d, "u_albedo_tex"),
      mrTex: gl.getUniformLocation(prog3d, "u_mr_tex"),
      shadowMap: gl.getUniformLocation(prog3d, "u_shadow_map"),
      isWire: gl.getUniformLocation(prog3d, "u_is_wire"),
    };

    const hasAtlas = Boolean(atlasData && atlasData.albedo && atlasData.mr);
    const texAlbedo = hasAtlas
      ? createGlTexture(gl, atlasData.albedo, atlasData.width, atlasData.height, true)
      : createGlTexture(gl, WHITE_1X1, 1, 1, false);
    const texMr = hasAtlas
      ? createGlTexture(gl, atlasData.mr, atlasData.width, atlasData.height, true)
      : createGlTexture(gl, WHITE_1X1, 1, 1, false);

    // Real-time depth32float shadow map FBO (fallback to DEPTH_COMPONENT24 if unavailable).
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
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    let hasShadows = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    if (!hasShadows) {
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
      hasShadows = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);

    const vao3d = gl.createVertexArray();
    const vbo3d = gl.createBuffer();
    const ibo3d = gl.createBuffer();
    const iboWire = gl.createBuffer();
    const wireScratch = new Uint32Array(MAX_INDICES_3D * 2);

    gl.bindVertexArray(vao3d);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo3d);
    gl.bufferData(gl.ARRAY_BUFFER, MAX_VERTS_3D * VERT_3D_SIZE, gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 3, gl.FLOAT, false, VERT_3D_SIZE, 0);
    gl.enableVertexAttribArray(1);
    gl.vertexAttribPointer(1, 3, gl.FLOAT, false, VERT_3D_SIZE, 12);
    gl.enableVertexAttribArray(2);
    gl.vertexAttribPointer(2, 2, gl.FLOAT, false, VERT_3D_SIZE, 24);
    gl.enableVertexAttribArray(3);
    gl.vertexAttribPointer(3, 4, gl.FLOAT, false, VERT_3D_SIZE, 32);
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
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, VERT_2D_SIZE, 0);
    gl.enableVertexAttribArray(1);
    gl.vertexAttribPointer(1, 2, gl.FLOAT, false, VERT_2D_SIZE, 8);
    gl.enableVertexAttribArray(2);
    gl.vertexAttribPointer(2, 4, gl.FLOAT, false, VERT_2D_SIZE, 16);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo2d);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, MAX_INDICES_2D * 4, gl.DYNAMIC_DRAW);
    gl.bindVertexArray(null);

    return {
      kind: "webgl2",
      shortLabel: "WebGL2",
      label: isSoftware ? "WebGL2 (Software)" : "WebGL2 (Hardware)",
      adapterName,
      isSoftware,
      features: hasShadows ? "PCF Shadows + PBR Atlas" : "PBR Atlas",
      render(frame) {
        let draws = 0;
        let tris = 0;
        const has3d = (frame.flags & FLAG_3D) !== 0 && frame.idx3dCount >= 3 && frame.vert3dCount > 0;
        const sh = frame.shadowUniforms || ZERO_SHADOW;

        if (has3d) {
          gl.bindVertexArray(vao3d);
          gl.bindBuffer(gl.ARRAY_BUFFER, vbo3d);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.verts3d.subarray(0, frame.vert3dCount * VERT_3D_SIZE));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, frame.idx3d.subarray(0, frame.idx3dCount));

          // Pass 0: Real-time depth32float shadow-map pass.
          if (hasShadows && !frame.wireframe) {
            gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
            gl.viewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
            gl.clearDepth(1.0);
            gl.clear(gl.DEPTH_BUFFER_BIT);
            gl.enable(gl.DEPTH_TEST);
            gl.depthFunc(gl.LESS);
            gl.enable(gl.CULL_FACE);
            gl.cullFace(gl.BACK);
            gl.enable(gl.POLYGON_OFFSET_FILL);
            gl.polygonOffset(2.0, 2.0);
            gl.colorMask(false, false, false, false);
            gl.useProgram(progShadow);
            gl.uniformMatrix4fv(locShadowVp, false, sh.subarray(0, 16));
            gl.drawElements(gl.TRIANGLES, frame.idx3dCount, gl.UNSIGNED_INT, 0);
            gl.colorMask(true, true, true, true);
            gl.disable(gl.POLYGON_OFFSET_FILL);
            gl.bindFramebuffer(gl.FRAMEBUFFER, null);
            draws++;
          }
        }

        // Pass 1: Textured PBR 3D pass with 3x3 PCF shadows.
        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.clearColor(frame.clearR, frame.clearG, frame.clearB, 1.0);
        gl.clearDepth(1.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

        if (has3d) {
          gl.useProgram(prog3d);
          gl.enable(gl.DEPTH_TEST);
          gl.disable(gl.BLEND);
          gl.frontFace(gl.CCW);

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

          gl.activeTexture(gl.TEXTURE0);
          gl.bindTexture(gl.TEXTURE_2D, texAlbedo);
          gl.uniform1i(loc.albedoTex, 0);
          gl.activeTexture(gl.TEXTURE1);
          gl.bindTexture(gl.TEXTURE_2D, texMr);
          gl.uniform1i(loc.mrTex, 1);
          gl.activeTexture(gl.TEXTURE2);
          gl.bindTexture(gl.TEXTURE_2D, shadowTex);
          gl.uniform1i(loc.shadowMap, 2);

          if (frame.wireframe) {
            const wireCount = buildWireIndices(frame.idx3d, frame.idx3dCount, wireScratch);
            gl.disable(gl.CULL_FACE);
            gl.depthFunc(gl.LEQUAL);
            gl.uniform1i(loc.isWire, 1);
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, iboWire);
            gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, wireScratch.subarray(0, wireCount));
            gl.drawElements(gl.LINES, wireCount, gl.UNSIGNED_INT, 0);
          } else {
            gl.enable(gl.CULL_FACE);
            gl.cullFace(gl.BACK);
            gl.depthFunc(gl.LESS);
            gl.uniform1i(loc.isWire, 0);
            gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo3d);
            gl.drawElements(gl.TRIANGLES, frame.idx3dCount, gl.UNSIGNED_INT, 0);
          }
          tris += (frame.idx3dCount / 3) | 0;
          draws++;
        }

        // Pass 2: Alpha-blended 2D HUD/overlay pass.
        if ((frame.flags & FLAG_2D) !== 0 && frame.idx2dCount >= 3 && frame.vert2dCount > 0) {
          gl.useProgram(prog2d);
          gl.disable(gl.DEPTH_TEST);
          gl.disable(gl.CULL_FACE);
          gl.enable(gl.BLEND);
          gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);

          gl.bindVertexArray(vao2d);
          gl.bindBuffer(gl.ARRAY_BUFFER, vbo2d);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, frame.verts2d.subarray(0, frame.vert2dCount * VERT_2D_SIZE));
          gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibo2d);
          gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, 0, frame.idx2d.subarray(0, frame.idx2dCount));
          gl.drawElements(gl.TRIANGLES, frame.idx2dCount, gl.UNSIGNED_INT, 0);
          draws++;
          tris += (frame.idx2dCount / 3) | 0;
        }

        gl.bindVertexArray(null);
        return { draws, tris };
      },
      dispose() {
        gl.deleteFramebuffer(shadowFbo);
        gl.deleteTexture(shadowTex);
        gl.deleteTexture(texAlbedo);
        gl.deleteTexture(texMr);
        gl.deleteVertexArray(vao3d);
        gl.deleteVertexArray(vao2d);
        gl.deleteBuffer(vbo3d);
        gl.deleteBuffer(ibo3d);
        gl.deleteBuffer(iboWire);
        gl.deleteBuffer(vbo2d);
        gl.deleteBuffer(ibo2d);
        gl.deleteProgram(progShadow);
        gl.deleteProgram(prog3d);
        gl.deleteProgram(prog2d);
      },
    };
  }

  window.VogelleicheGpu = {
    createStreamReader,
    createWebGpuBackend,
    createWebGl2Backend,
    hasWebGpu: () => Boolean(navigator.gpu),
    constants: {
      HEADER_SIZE,
      UNIFORMS_OFFSET,
      UNIFORMS_SIZE,
      VERTS_3D_OFFSET,
      VERT_3D_SIZE,
      INDICES_3D_OFFSET,
      VERTS_2D_OFFSET,
      VERT_2D_SIZE,
      INDICES_2D_OFFSET,
      SHADOW_UNIFORMS_SIZE,
      SHADOW_MAP_SIZE,
      ATLAS_SIZE,
    },
  };
})();
