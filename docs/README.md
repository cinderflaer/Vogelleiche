# Vogelleiche Documentation

Technical documentation for **Vogelleiche**, a code-first game engine and ECS library written in Pure Blood `v0.0.26`.

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Engine overview, quick-start code, verified stats (`73` library packages, `8` examples, `163,251` LOC, `168` `.wesl` shaders, `597/597` tests), and full package index. |
| [Workspace Manifest](/workspace.blood) | Root Blood `0.0.26` workspace configuration (`crates/*`, `examples/*`). |
| [Game SDK (`vogelleiche`)](/crates/vogelleiche/README.md) | Top-level Blood game API (`Game`, `Game.build_gpu_frame_packet`, `FrameRenderer` CPU fallback with pixel font, TrueColor `▀`, and PNG/BMP/PPM export). |
| [Examples](/examples/gpu_showcase/README.md) | Eight runnable examples (`gpu_showcase`, `web_demos`, `blood_arena`, `physics_sandbox`, `hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron`). |
| [GPU Roadmap](/docs/GPU_ROADMAP.md) | Phased roadmap for hardware GPU textures, shadows, HDR post-processing, WESL-to-SPIR-V, instancing, compute, and multi-platform backends. |

## Verification Gate

Run from the repository root:

```sh
blood test --all-reaching && blood check && blood lint
blood build --release gpu_showcase.main -o /tmp/vl_gpu_showcase && /tmp/vl_gpu_showcase --gpu --compute --save /tmp/gpu_showcase.png
```

Expected output: `597/597` passing tests, `ok: check`, `0` lint errors, and native `--release` binaries exiting `0`.
