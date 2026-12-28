# `vogelleiche_anti_alias`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-472-b8142c?style=flat-square" alt="472 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Post-process and temporal anti-aliasing and sharpening for Vogelleiche: Fast Approximate Anti-Aliasing (`Fxaa` + `Sensitivity`), Subpixel Morphological Anti-Aliasing (`Smaa` + `SmaaPreset`), Temporal Anti-Aliasing (`TemporalAntiAliasing` + `TemporalJitter` with Halton `(2, 3)` subpixel jitter generation), Contrast Adaptive Sharpening (`ContrastAdaptiveSharpening`), and `4` bundled WESL shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `472` lines · `4` `.wesl` shaders · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_core_pipeline`](../vogelleiche_core_pipeline/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/fxaa.blood` | `Sensitivity`, `Fxaa` (`default`, `new`, `disabled`, `is_active`, `shader_defs`) |
| `src/smaa.blood` | `SmaaPreset` (`Low`, `Medium`, `High`, `Ultra`), `Smaa` |
| `src/taa.blood` | `TemporalAntiAliasing`, `halton_sequence`, `jitter_for_frame`, `TemporalJitter` (`for_frame`, `advance`, `ndc_offset`) |
| `src/cas.blood` | `ContrastAdaptiveSharpening` (`default`, `new`, `disabled`, `clamped_strength`, `is_active`, `shader_defs`) |
| `src/shaders.blood` | `ANTI_ALIAS_SHADER_COUNT`, `ANTI_ALIAS_SHADER_PATHS`, `anti_alias_shader_paths` manifest for all `4` bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_anti_alias_tests.blood` | Unit tests for `Fxaa`, `Smaa`, Halton `(2, 3)` `TemporalJitter` distribution, `ContrastAdaptiveSharpening`, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_anti_alias
blood check crates/vogelleiche_anti_alias
blood lint crates/vogelleiche_anti_alias
```
