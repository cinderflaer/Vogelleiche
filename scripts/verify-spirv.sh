#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SHADER_SRC="${ROOT_DIR}/crates/vogelleiche_shader/src"

if ! command -v blood >/dev/null 2>&1; then
  echo "error: blood not found on PATH" >&2
  exit 1
fi
if ! command -v spirv-val >/dev/null 2>&1; then
  echo "error: spirv-val not found on PATH (install spirv-tools)" >&2
  exit 1
fi

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/vl-spirv-verify.XXXXXX")"
trap 'rm -rf "${TMP_DIR}"' EXIT

mkdir -p "${TMP_DIR}/pkg/src" "${TMP_DIR}/out"
cp "${SHADER_SRC}"/{preprocessor,shader,spirv,spirv_bloodtide,spirv_mote,spirv_p2,spirv_p3,spirv_p4,spirv_p5,spirv_r2,spirv_rt,wgsl_to_spirv}.blood "${TMP_DIR}/pkg/src/"

cat > "${TMP_DIR}/pkg/package.blood" <<'EOF'
Package {
    name: "vogelleiche_shader"
    version: "0.21.0"
    caps: [.Fs]
    deps: []
}
EOF

cat > "${TMP_DIR}/pkg/src/main.blood" <<EOF
namespace vogelleiche_shader

pub fn main() fails { std.sys.IoError, WgslCompileError } {
    provide { std.sys.Host } {
        let out = "${TMP_DIR}/out"
        std.sys.Fs.write("\${out}/pbr_3d.vert.spv", pbr_3d_vert_spv())?
        std.sys.Fs.write("\${out}/pbr_3d.frag.spv", pbr_3d_frag_spv())?
        std.sys.Fs.write("\${out}/quad_2d.vert.spv", quad_2d_vert_spv())?
        std.sys.Fs.write("\${out}/quad_2d.frag.spv", quad_2d_frag_spv())?
        std.sys.Fs.write("\${out}/compute_scale.comp.spv", compute_scale_spv())?
        std.sys.Fs.write("\${out}/shadow_depth.vert.spv", shadow_depth_vert_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_textured.vert.spv", pbr_3d_textured_vert_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_textured.frag.spv", pbr_3d_textured_frag_spv())?
        std.sys.Fs.write("\${out}/sprite_2d_textured.vert.spv", sprite_2d_textured_vert_spv())?
        std.sys.Fs.write("\${out}/sprite_2d_textured.frag.spv", sprite_2d_textured_frag_spv())?
        std.sys.Fs.write("\${out}/fullscreen_tri.vert.spv", fullscreen_tri_vert_spv())?
        std.sys.Fs.write("\${out}/bloom_extract.frag.spv", bloom_extract_frag_spv())?
        std.sys.Fs.write("\${out}/bloom_blur.frag.spv", bloom_blur_frag_spv())?
        std.sys.Fs.write("\${out}/composite_fxaa.frag.spv", composite_fxaa_frag_spv())?
        std.sys.Fs.write("\${out}/ui_sdf.vert.spv", ui_sdf_vert_spv())?
        std.sys.Fs.write("\${out}/ui_sdf.frag.spv", ui_sdf_frag_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_instanced.vert.spv", pbr_3d_instanced_vert_spv())?
        std.sys.Fs.write("\${out}/compute_particles.comp.spv", compute_particles_spv())?
        std.sys.Fs.write("\${out}/compute_frustum_cull.comp.spv", compute_frustum_cull_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_skinned.vert.spv", pbr_3d_skinned_vert_spv())?
        std.sys.Fs.write("\${out}/compute_cluster_lights.comp.spv", compute_cluster_lights_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_full.vert.spv", pbr_3d_full_vert_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_full.frag.spv", pbr_3d_full_frag_spv())?
        std.sys.Fs.write("\${out}/composite_hdr_r2.frag.spv", composite_hdr_r2_frag_spv())?
        std.sys.Fs.write("\${out}/ssao.frag.spv", ssao_frag_spv())?
        std.sys.Fs.write("\${out}/motion_blur.frag.spv", motion_blur_frag_spv())?
        std.sys.Fs.write("\${out}/smaa_edge.frag.spv", smaa_edge_frag_spv())?
        std.sys.Fs.write("\${out}/ui_rich.vert.spv", ui_rich_vert_spv())?
        std.sys.Fs.write("\${out}/ui_rich.frag.spv", ui_rich_frag_spv())?
        std.sys.Fs.write("\${out}/pbr_3d_skinned_morph.vert.spv", pbr_3d_skinned_morph_vert_spv())?
        std.sys.Fs.write("\${out}/compute_indirect_cull.comp.spv", compute_indirect_cull_spv())?
        std.sys.Fs.write("\${out}/compute_solari_restir.comp.spv", compute_solari_restir_spv())?
        std.sys.Fs.write("\${out}/mote_clear.comp.spv", mote_clear_comp_spv())?
        std.sys.Fs.write("\${out}/mote_hull.comp.spv", mote_hull_comp_spv())?
        std.sys.Fs.write("\${out}/mote_splat.comp.spv", mote_splat_comp_spv())?
        std.sys.Fs.write("\${out}/mote_shade_filter.comp.spv", mote_shade_filter_comp_spv())?
        std.sys.Fs.write("\${out}/rt_ray_query_shadow.comp.spv", rt_ray_query_shadow_comp_spv())?
        std.sys.Fs.write("\${out}/rt_ray_query_gi.comp.spv", rt_ray_query_gi_comp_spv())?
        std.sys.Fs.write("\${out}/bloodtide_flux.comp.spv", bloodtide_flux_comp_spv())?
        std.sys.Fs.write("\${out}/bloodtide_depth.comp.spv", bloodtide_depth_comp_spv())?
        std.sys.Fs.write("\${out}/bloodtide_render.comp.spv", bloodtide_render_comp_spv())?

        let wgsl_v = """
struct SceneUbo { view_proj: mat4x4<f32>, }
@group(0) @binding(0) var<uniform> scene: SceneUbo;
struct VsIn { @location(0) pos: vec3<f32>, @location(1) uv: vec2<f32>, }
struct VsOut { @builtin(position) clip: vec4<f32>, @location(0) uv: vec2<f32>, }
@vertex
fn main(in: VsIn) -> VsOut {
    let p = in.pos;
#ifdef SCALE_UP
    let scaled = p * 2.0;
#else
    let scaled = p;
#endif
    return VsOut(scene.view_proj * vec4<f32>(scaled, 1.0), in.uv);
}
"""
        let wgsl_f = """
@fragment
fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {
#ifdef PBR_MATH
    let n = normalize(vec3<f32>(uv.x - 0.5, uv.y - 0.5, 1.0));
    let l = normalize(vec3<f32>(0.5, 0.8, 0.4));
    let ndotl = max(dot(n, l), 0.0);
    let wave = abs(sin(uv.x * 6.28) * cos(uv.y * 6.28));
    let c = clamp(sqrt(ndotl) + wave * 0.2, 0.0, 1.0);
    return vec4<f32>(mix(vec3<f32>(c), vec3<f32>(1.0), 0.1), exp(-length(uv)));
#else
    return vec4<f32>(uv.x, uv.y, 0.0, 1.0);
#endif
}
"""
        let wgsl_c = """
struct Buf { data: array<f32>, }
@group(0) @binding(0) var<storage, read_write> buf: Buf;
@compute @workgroup_size(64, 1, 1)
fn main(@builtin(global_invocation_id) gid: vec3<u32>) {
    let idx = gid.x;
    var v: f32 = buf.data[idx];
    if (v > 0.0) {
        v = pow(max(v, 0.0001), 0.4545);
    } else {
        v = 0.0;
    }
    buf.data[idx] = v;
}
"""
        std.sys.Fs.write("\${out}/wgsl_compiled.vert.spv", compile_wgsl_with_defs(wgsl_v, [.Bool("SCALE_UP", true)])?)?
        std.sys.Fs.write("\${out}/wgsl_compiled.frag.spv", compile_wgsl_with_defs(wgsl_f, [.Bool("PBR_MATH", true)])?)?
        std.sys.Fs.write("\${out}/wgsl_compiled.comp.spv", compile_wgsl_to_spirv(wgsl_c)?)?

        let pp_r2 = ShaderPreprocessor.new()
        pp_r2.add_module("vl::common", "var<private> g_bias: f32 = 0.05;\n")
        let wgsl_r2 = """
#import vl::common
@group(0) @binding(0) var u_tex: texture_2d<f32>;
@group(0) @binding(1) var u_samp: sampler;
@fragment
fn main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {
    let basis = mat3x3<f32>(vec3<f32>(1.0, 0.0, 0.0), vec3<f32>(0.0, 1.0, 0.0), vec3<f32>(0.0, 0.0, 1.0));
    let n = basis * vec3<f32>(uv.x, uv.y, 1.0);
    let texel = textureSample(u_tex, u_samp, uv);
    var acc: f32 = g_bias;
    for (var i: i32 = 0; i < 4; i += 1) {
        switch (i) {
            case 0, 2: { acc += 0.1; }
            default: { acc += 0.05; }
        }
    }
    return vec4<f32>(texel.rgb * clamp(floor(n.z) + fract(acc), 0.0, 1.0), texel.a);
}
"""
        std.sys.Fs.write("\${out}/wgsl_r2_expanded.frag.spv", compile_wgsl_with_preprocessor(wgsl_r2, pp_r2, [])?)?
    }
}
EOF

(cd "${TMP_DIR}/pkg" && blood run vogelleiche_shader.main)

ok=0
bad=0
for f in "${TMP_DIR}"/out/*.spv; do
  name="$(basename "${f}")"
  printf "%-34s " "${name}"
  if spirv-val --target-env vulkan1.2 "${f}"; then
    echo "VALID"
    ok=$((ok + 1))
  else
    bad=$((bad + 1))
  fi
done

echo "SUMMARY: ${ok} valid, ${bad} invalid"
test "${bad}" -eq 0
