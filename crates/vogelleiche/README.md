# `vogelleiche`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B.Stdio%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps stdio zero unsafe">
</p>

Top-level Pure-Blood Vogelleiche Game Authoring SDK, 2D/3D/UI software framebuffer renderer, and headless E2E smoke binary.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `entry: "vogelleiche.main"`, `caps: [.Stdio]`)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/game.blood` | Ergonomic Pure-Blood game facade (`Game`, `GameConfig`, `GameInput`, `Entity2d`, `Entity3d`, `SpriteActor`, `MeshActor`, `GameLoopReport`) wiring ECS `World`, `VirtualTime`, `StateMachine`, `Transform`, `FrameCount`, `LayoutTree`, and `FrameRenderer` |
| `src/pixel_font.blood` | Zero-dependency Pure-Blood 5×7 bitmap font (`glyph_bitmap_5x7`, `FONT_5X7_*` metrics) covering printable ASCII `32..=126` |
| `src/frame_renderer.blood` | Pure-Blood 2D/3D/UI software framebuffer renderer (`FrameRenderer`) backed by `vogelleiche_image.Image` (`Rgba8UnormSrgb`) + `Vec<f32>` depth buffer with alpha-blended rects, Bresenham lines, filled circles, gizmo segments, scaled 5×7 pixel-font `draw_text` / `measure_text_width`, Flexbox/Grid UI layout drawing, z-buffered Lambertian 3D mesh rasterization, BMP/PPM encoding and `save_bmp` / `save_ppm` disk export, 24-bit ANSI TrueColor half-block (`▀`) terminal rendering (`to_ansi_truecolor`), and luminance ASCII previews |
| `src/engine_smoke.blood` | `SubsystemCheck`, `SmokeReport`, `engine_version()`, `dylib_descriptor()`, `run_e2e_smoke()` exercising 8 multi-subsystem groups across 20+ Vogelleiche crates |
| `src/main.blood` | Executable `main() -> u8` running `run_e2e_smoke()` and printing the formatted report to stdout |
| `src/vogelleiche_tests.blood` | End-to-end tests verifying all 8 subsystem groups pass and top-level facade metadata |
| `src/game_sdk_tests.blood` | Unit tests covering `FrameRenderer` (2D primitives, 5×7 pixel-font text scaling & clipping, UI layout, 3D z-buffered shaded cuboid, BMP/PPM codecs & `MemFs` disk export, 24-bit ANSI TrueColor half-block rendering, ASCII preview) and `Game` facade stepping |

## Verify

Run from the repository root:

```sh
blood test vogelleiche
blood check crates/vogelleiche
blood lint crates/vogelleiche
blood build vogelleiche.main -o /tmp/vogelleiche-smoke && /tmp/vogelleiche-smoke
```
