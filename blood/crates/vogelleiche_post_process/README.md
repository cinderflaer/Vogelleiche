# `vogelleiche_post_process`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-780-b8142c?style=flat-square" alt="780 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Post-processing effects and render-graph composition for Vogelleiche: HDR `Bloom` (`NATURAL`, `OLD_SCHOOL`, `ANAMORPHIC` presets, `BloomPrefilter`, `BloomCompositeMode`, `mip_chain_count`), `MotionBlur`, `DepthOfField` (`Bokeh`/`Gaussian`, `PhysicalCameraParameters`, `from_physical_camera`, `coc_scale_factor`), `ChromaticAberration`, `AutoExposure` (linear-to-exponential EV100 adaptation), `EffectStack`, `PostProcessGraphBuilder` wiring enabled effects into `vogelleiche_render.RenderGraph`, and `9` bundled WESL shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `780` lines · `9` `.wesl` shaders · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_core_pipeline`](../vogelleiche_core_pipeline/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/bloom.blood` | `BLOOM_DEFAULT_MAX_MIP_DIMENSION`, `BloomPrefilter`, `BloomCompositeMode`, `Bloom`, `BLOOM_NATURAL`, `BLOOM_OLD_SCHOOL`, `BLOOM_ANAMORPHIC`, `mip_chain_count` |
| `src/motion_blur.blood` | `MotionBlur` (`default`, `new`, `is_active`, `total_tap_count`) |
| `src/dof.blood` | `DepthOfFieldMode`, `PhysicalCameraParameters`, `DepthOfField` (`default`, `from_physical_camera`, `coc_scale_factor`) |
| `src/chromatic_aberration.blood` | `ChromaticAberration` (`default`, `new`, `is_active`) |
| `src/auto_exposure.blood` | `EvRange`, `AutoExposure` (`default`, `adapt_exposure`) |
| `src/effect_stack.blood` | `POST_PROCESS_GRAPH_NAME`, `EffectStack`, `PostProcessGraphBuilder` (`build`, `attach_sub_graph`) |
| `src/shaders.blood` | `POST_PROCESS_SHADER_COUNT`, `POST_PROCESS_SHADER_PATHS`, `post_process_shader_paths` manifest for all `9` bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_post_process_tests.blood` | Unit tests for `Bloom` presets & mip chain, `MotionBlur`, `DepthOfField`, `ChromaticAberration`, `AutoExposure`, `PostProcessGraphBuilder`, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_post_process
blood check crates/vogelleiche_post_process
blood lint crates/vogelleiche_post_process
```
