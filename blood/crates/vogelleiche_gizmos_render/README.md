# `vogelleiche_gizmos_render`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-738-b8142c?style=flat-square" alt="738 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D and 3D debug line gizmo rendering for Vogelleiche: 80-byte std140 `LineGizmoUniform` and 32-byte `LineGizmoVertex` GPU packing, `LineGizmoPipelineKey` 2D/3D shader-def specialization, `GizmoLineJoint` corner geometry modes, `GizmoRenderBatch` extraction from `vogelleiche_gizmos.GizmoBuffer` with miter, bevel, and round joint tessellation, `GizmoRenderPlugin`, and both bundled gizmo WESL shader modules (`lines.wesl`, `line_joints.wesl`).

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `5` `.blood` files · `738` lines · `2` `.wesl` shaders · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_gizmos`](../vogelleiche_gizmos/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_core_pipeline`](../vogelleiche_core_pipeline/README.md), [`vogelleiche_pbr`](../vogelleiche_pbr/README.md), [`vogelleiche_sprite_render`](../vogelleiche_sprite_render/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/uniform.blood` | `GizmoLineJoint`, `LineGizmoUniform` (`LINE_GIZMO_UNIFORM_SIZE = 80`, std140 `to_gpu_bytes`), `LineGizmoVertex` (`LINE_GIZMO_VERTEX_SIZE = 32`, `to_gpu_bytes`) |
| `src/pipeline.blood` | `GizmoDimension`, `LineGizmoPipelineKey` (`to_shader_defs`), `tessellate_strip_joints` (miter, bevel, and round corner fan tessellation), `GizmoRenderBatch`, `extract_gizmo_batch` |
| `src/plugin.blood` | `GizmoRenderSystems`, `GizmoRenderPlugin` (`plugin_entry`, `register`) |
| `src/shaders.blood` | `GIZMOS_RENDER_SHADER_COUNT` (`2`), `GIZMOS_RENDER_SHADER_PATHS`, `gizmos_render_shader_paths` manifest for bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_gizmos_render_tests.blood` | Unit tests for 80-byte `LineGizmoUniform` packing, 2D/3D `LineGizmoPipelineKey` shader defs, strip extraction and miter/bevel/round joint tessellation, plugin registration, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_gizmos_render
blood check crates/vogelleiche_gizmos_render
blood lint crates/vogelleiche_gizmos_render
```
