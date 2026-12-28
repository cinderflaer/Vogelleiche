# Vogelleiche Documentation

Technical documentation for **Vogelleiche**, a code-first game engine and ECS library written in Pure Blood `v0.0.25`.

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Engine overview, quick-start code, verified stats (`64` library packages, `6` examples, `133,218` LOC, `168` `.wesl` shaders, `513/513` tests), and full package index. |
| [Workspace Manifest](/workspace.blood) | Root Blood `0.0.25` workspace configuration (`crates/*`, `examples/*`). |
| [Game SDK (`vogelleiche`)](/crates/vogelleiche/README.md) | Top-level Blood game API (`Game`, `FrameRenderer` with pixel font, TrueColor `▀`, and PNG/BMP/PPM export). |
| [Examples](/examples/hello_game/README.md) | Six runnable Pure-Blood examples (`web_demos`, `blood_arena`, `hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron`). |

## Verification Gate

Run from the repository root:

```sh
blood test --all-reaching && blood check && blood lint
blood build --release space_arcade.main -o /tmp/space_arcade && /tmp/space_arcade --ansi --save /tmp/space_arcade.png
```

Expected output: `513/513` passing tests, `ok: check`, `0` lint findings, and native `--release` binaries exiting `0`.
