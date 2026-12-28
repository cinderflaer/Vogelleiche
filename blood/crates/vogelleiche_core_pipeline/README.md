# `vogelleiche_core_pipeline`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,220-b8142c?style=flat-square" alt="1,220 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Core 2D and 3D rendering pipelines for Vogelleiche: `Core2d` and `Core3d` `RenderGraph` builders with typed `TextureView` slot routing (`Prepass`, `Deferred`, `StartMainPass`, `MainOpaquePass`, `MainTransparentPass`, `OitResolve`, `Tonemapping`, `EndMainPassPostProcessing`, `Upscaling`), HDR tonemapping operators and CPU reference curves (`Reinhard`, `ReinhardLuminance`, `AcesFitted`, `AgX`, `SomewhatBoringDisplayTransform`, `TonyMcMapface`, `BlenderFilmic`), `DebandDither`, prepass and Order Independent Transparency settings, `Skybox`, `FullscreenShader`, `BlitPipeline`, and `13` bundled WESL shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `1,220` lines · `13` `.wesl` shaders · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/core_2d.blood` | `CORE_2D_GRAPH_NAME`, `CORE_2D_DEPTH_FORMAT`, `Core2dNode`, `Core2d` (`build`, `build_graph`, `graph_label`) |
| `src/core_3d.blood` | `CORE_3D_GRAPH_NAME`, `CORE_3D_DEPTH_FORMAT`, `Core3dNode`, `Core3dConfig`, `Core3d` (`build`, `build_with_config`, `build_graph`, `graph_label`) |
| `src/tonemapping.blood` | `Tonemapping`, `DebandDither`, `tonemapping_luminance`, `tonemap_reinhard`, `tonemap_reinhard_luminance`, `tonemap_aces_fitted`, `tonemap_agx_approx`, `tonemap_somewhat_boring` |
| `src/prepass.blood` | `NORMAL_PREPASS_FORMAT`, `MOTION_VECTOR_PREPASS_FORMAT`, `DEFERRED_PREPASS_FORMAT`, `DepthPrepass`, `NormalPrepass`, `MotionVectorPrepass`, `DeferredPrepass`, `PrepassConfig`, `OrderIndependentTransparencySettings` |
| `src/skybox.blood` | `Skybox`, `FullscreenShader`, `BlitPipelineKey`, `BlitPipeline` |
| `src/shaders.blood` | `CORE_PIPELINE_SHADER_COUNT`, `CORE_PIPELINE_SHADER_PATHS`, `core_pipeline_shader_paths` manifest for all `13` bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_core_pipeline_tests.blood` | Unit tests for `Core2d`/`Core3d` graph validation & topological execution, tonemapping curves, prepass/OIT/skybox/blit specialization, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_core_pipeline
blood check crates/vogelleiche_core_pipeline
blood lint crates/vogelleiche_core_pipeline
```
