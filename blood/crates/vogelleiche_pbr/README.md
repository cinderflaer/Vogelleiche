# `vogelleiche_pbr`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,796-b8142c?style=flat-square" alt="1,796 lines">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Physically-based 3D rendering and material system for Vogelleiche: metallic-roughness `StandardMaterial` with std140 GPU uniform packing and `MaterialDescriptor` specialization, distance and atmospheric fog falloff curves, screen-space ambient occlusion (SSAO), screen-space reflections (SSR), and screen-space specular transmission settings, `MeshPipelineKey` shader-def generation, per-mesh 3x4 affine `MeshUniform` packing, wireframe/lightmap/decal components, a Pure-Blood Cook-Torrance PBR BRDF evaluator, and all 84 bundled PBR WESL shader modules.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `1,796` lines · `84` `.wesl` shaders · `9/9` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_material`](../vogelleiche_material/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_light`](../vogelleiche_light/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_extract`](../vogelleiche_extract/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/standard_material.blood` | `UvChannel`, `ParallaxMappingMethod`, `StandardMaterialFlags`, `StandardMaterial` (complete PBR surface properties, UV flipping, `flags`, `to_uniform`, `to_material_descriptor`), `StandardMaterialUniform` (`STANDARD_MATERIAL_UNIFORM_SIZE = 192`, std140 `to_gpu_bytes`) |
| `src/fog.blood` | `REVISED_KOSCHMIEDER_CONTRAST_THRESHOLD`, `FogFalloff` (`Linear`, `Exponential`, `ExponentialSquared`, `Atmospheric` + Koschmieder visibility helpers), `DistanceFog` (`compute_fog_factor`, `apply_fog`) |
| `src/ssao_ssr.blood` | `ScreenSpaceAmbientOcclusionQualityLevel`, `ScreenSpaceAmbientOcclusion` (`to_gpu_bytes`), `ScreenSpaceReflections` (`to_gpu_bytes`), `ScreenSpaceTransmissionQuality`, `ScreenSpaceTransmission` |
| `src/mesh_pipeline.blood` | `MeshPipelineKey` bitflags (`to_shader_defs`), `MeshFlags`, `MeshUniform` (3x4 transposed affine + previous transform + flags + tag, 128-byte std140 `to_gpu_bytes`), `MeshMaterial3d`, `Wireframe`, `WireframeConfig`, `WireframeColor`, `Lightmap`, `ForwardDecal`, `Decal` |
| `src/brdf.blood` | Pure-Blood Cook-Torrance PBR BRDF evaluator: `perceptual_roughness_to_roughness`, `f0_dielectric`, `fresnel_schlick`, `distribution_ggx`, `geometry_smith_ggx`, `evaluate_pbr_direct` (with clearcoat layer) |
| `src/shaders.blood` | `PBR_SHADER_COUNT` (`84`), `PBR_SHADER_PATHS`, `pbr_shader_paths` manifest for all bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_pbr_tests.blood` | Unit tests covering `StandardMaterial` defaults/flags/std140 packing/`MaterialDescriptor` integration, `DistanceFog` falloff curves, `MeshPipelineKey` shader defs, `MeshUniform` packing, SSAO/SSR/transmission configs, Cook-Torrance BRDF energy conservation & metallic/roughness behavior, and `PBR_SHADER_COUNT` verification |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_pbr
blood check crates/vogelleiche_pbr
blood lint crates/vogelleiche_pbr
```
