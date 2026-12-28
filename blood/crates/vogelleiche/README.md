# `vogelleiche`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B.Stdio%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps stdio zero unsafe">
</p>

Top-level Pure-Blood Vogelleiche Game Authoring SDK, 2D/3D/UI software framebuffer renderer, and headless E2E smoke binary.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `entry: "vogelleiche.main"`, `caps: [.Stdio]`)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/game.blood` | Ergonomic Pure-Blood game facade (`Game`, `GameConfig`, `GameInput`, `Entity2d`, `Entity3d`, `SpriteActor`, `MeshActor`, `GameLoopReport`) wiring ECS `World`, `VirtualTime`, `StateMachine`, `Transform`, `FrameCount`, `LayoutTree`, and `FrameRenderer` |
| `src/frame_renderer.blood` | Pure-Blood 2D/3D/UI software framebuffer renderer (`FrameRenderer`) backed by `vogelleiche_image.Image` (`Rgba8UnormSrgb`) + `Vec<f32>` depth buffer with alpha-blended rects, Bresenham lines, filled circles, gizmo segments, Flexbox/Grid UI layout drawing, z-buffered Lambertian 3D mesh rasterization, BMP/PPM encoding, and luminance ASCII previews |
| `src/engine_smoke.blood` | `SubsystemCheck`, `SmokeReport`, `engine_version()`, `dylib_descriptor()`, `run_e2e_smoke()` exercising 8 multi-subsystem groups across 20+ Vogelleiche crates |
| `src/main.blood` | Executable `main() -> u8` running `run_e2e_smoke()` and printing the formatted report to stdout |
| `src/vogelleiche_tests.blood` | End-to-end tests verifying all 8 subsystem groups pass and top-level facade metadata |
| `src/game_sdk_tests.blood` | Unit tests covering `FrameRenderer` (2D primitives, UI layout, 3D z-buffered shaded cuboid, BMP/PPM codecs, ASCII preview) and `Game` facade stepping |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche
blood check crates/vogelleiche
blood lint crates/vogelleiche
blood build vogelleiche.main -o /tmp/vogelleiche-smoke && /tmp/vogelleiche-smoke
```
