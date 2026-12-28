# Vogelleiche Documentation

Technical documentation for **Vogelleiche**: a code-first, data-driven game engine library written in **100% Pure Blood `v0.0.25`** (zero Rust, zero UI editor).

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Engine overview, Blood quick-start code, verified stats (`63` library packages + `4` runnable examples, `121,176` LOC, `168` `.wesl` shaders, `474/474` tests), and full package index. |
| [Workspace Manifest](/workspace.blood) | Root Blood `0.0.25` workspace configuration (`crates/*`, `examples/*`). |
| [Game SDK (`vogelleiche`)](/crates/vogelleiche/README.md) | Top-level Blood game authoring API (`Game`, `FrameRenderer`, E2E smoke suite). |
| [Examples](/examples/hello_game/README.md) | 4 runnable Pure-Blood game examples (`hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron`). |

## Verification Gate

Run directly from the repository root:

```sh
blood test --all-reaching && blood check && blood lint
blood build --release hello_game.main -o /tmp/hello_game && /tmp/hello_game
```

Expected verified output: `474/474` passing tests, `ok: check`, `ok: 0 lint findings`, and all 5 native `--release` binaries exiting `0`.
