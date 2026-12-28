# Vogelleiche Documentation

Technical documentation for **Vogelleiche**: a data-driven game engine and ECS framework written in **100% Pure Blood `v0.0.25`**.

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Project overview, verified stats (`65` packages, `121,709` Blood LOC, `171` `.wesl` shaders, `467/467` tests), architecture diagram, and wave summary. |
| [Blood Workspace](/blood/README.md) | Complete dependency layers, workspace commands, package conventions, and links to all `65` per-package READMEs. |
| [Workspace Manifest](/blood/workspace.blood) | Pinned Blood `0.0.25` toolchain configuration and member glob (`crates/*`). |

## Verification Gate

Run from [`/blood`](/blood):

```sh
blood test --all-reaching && blood check && blood lint
blood build vogelleiche.main -o /tmp/vogelleiche-smoke && /tmp/vogelleiche-smoke
```

Expected verified output: `467/467` passing tests, `ok: check`, `ok: 0 lint findings`, and `8/8` passing E2E smoke checks.
