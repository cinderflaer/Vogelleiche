# `vogelleiche_web`

Freestanding, zero-dependency, zero-`libm`, zero-`Unsafe` Pure-Blood WebAssembly runtime primitives for Vogelleiche browser games and demos.

## Modules

- `math.blood` — Freestanding `f32` math (`sin_f32`, `cos_f32`, `atan2_f32`, `sqrt_f32`, `floor_f32`, `clamp_f32`, `lerp_f32`) and `@overflow(wrap)` `Rng32`.
- `canvas.blood` — Zero-allocation packed RGBA `u32` software drawing (`pack_rgba`, `blend_pixel`, `clear`, `put_pixel`, `fill_rect`, `fill_rect_alpha`, `stroke_rect`, `draw_line`, `draw_circle`, `draw_text_5x7`, `draw_int_5x7`, `measure_text_5x7`).
- `input.blood` — Normalized button bitmasks (`BTN_*`) and edge-detection helpers.
- `sfx.blood` — `@repr(C)` 16-slot ring buffer `SfxQueue` and `SFX_*` event codes for Web Audio synthesis.
