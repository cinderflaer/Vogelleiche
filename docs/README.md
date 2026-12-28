# Vogelleiche Documentation

Technical documentation for **Vogelleiche**: a code-first, data-driven game engine library written in **100% Pure Blood `v0.0.25`** (zero Rust, zero UI editor, zero FFI).

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Engine overview, Blood quick-start code, verified stats (`63` library packages + `4` runnable examples, `129,760` LOC, `168` `.wesl` shaders, `506/506` tests), and full package index. |
| [Workspace Manifest](/workspace.blood) | Root Blood `0.0.25` workspace configuration (`crates/*`, `examples/*`). |
| [Game SDK (`vogelleiche`)](/crates/vogelleiche/README.md) | Top-level Blood game authoring API (`Game`, `FrameRenderer` with pixel font, TrueColor `▀` & PNG/BMP/PPM export). |
| [Examples](/examples/hello_game/README.md) | 5 runnable Pure-Blood game examples (`blood_arena`, (`hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron`). |

## Verification Gate

Run directly from the repository root:

```sh
blood test --all-reaching && blood check && blood lint
blood build --release space_arcade.main -o /tmp/space_arcade && /tmp/space_arcade --ansi --save /tmp/space_arcade.png
```

Expected verified output: `506/506` passing tests, `ok: check`, `ok: 0 lint findings`, and all 6 native `--release` binaries exiting `0`.
