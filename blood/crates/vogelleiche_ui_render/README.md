# `vogelleiche_ui_render`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,019-b8142c?style=flat-square" alt="1,019 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

UI rendering extraction, z-stack sorting, clip-rect and texture-handle batching, vertex & view uniform GPU packing, box shadows, gradients, 9-slice textures, debug overlay configuration, `UiRenderPlugin`, and all 7 bundled UI WESL shader modules for Vogelleiche.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,019` lines · `7` `.wesl` shaders · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_text`](../vogelleiche_text/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/types.blood` | `STACK_Z_*` offsets, `UiAntiAlias`, `BoxShadowSamples`, `UiDebugOptions`, `UiNodeType`, `UiTextureSlice` (`compute_nine_slice_rects`), `BoxShadowRenderNode` (`shadow_bounds`), `GradientRenderNode` (`gradient_line_length`), `ExtractedUiItem`, `ExtractedUiNode` |
| `src/vertex.blood` | `UiVertex` (`UI_VERTEX_SIZE = 72`), `UiViewUniform` (`UI_VIEW_UNIFORM_SIZE = 80`), `UiPipelineKey` (`to_shader_defs`) |
| `src/batcher.blood` | `UiRenderBatch`, `UiBatcher` (node/text/box-shadow/gradient extraction, z-stack sorting, clip-rect splitting, texture-handle batching, quad vertex/index generation, GPU vertex buffer packing) |
| `src/plugin.blood` | `UiRenderPlugin` (`plugin_entry`, `register`) |
| `src/shaders.blood` | `UI_RENDER_SHADER_COUNT` (`7`), `UI_RENDER_SHADER_PATHS`, `ui_render_shader_paths` manifest for all bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_ui_render_tests.blood` | Unit tests for z-stack sorting, clip/texture batch splitting, GPU vertex & view uniform packing, box shadow bounds, gradients, 9-slice rects, debug options, plugin registration, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_ui_render
blood check
blood lint
```
