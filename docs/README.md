# Vogelleiche Documentation

Technical documentation for **Vogelleiche**: a data-driven game engine and ECS framework rewritten incrementally in **Pure Blood `v0.0.25`**.

## Navigation

| Document | Contents |
| :--- | :--- |
| [Root README](/README.md) | Project overview, verified stats (`24` packages, `40,320` LOC, `202/202` tests), architecture diagram, and wave progress. |
| [Blood Workspace](/blood/README.md) | Complete dependency layers, workspace commands, package conventions, and links to all `24` per-package READMEs. |
| [Workspace Manifest](/blood/workspace.blood) | Pinned Blood `0.0.25` toolchain configuration and member glob (`crates/*`). |

## Verification Gate

Run from [`/blood`](/blood):

```sh
blood test && blood check && blood lint
```

Expected verified output: `202/202` passing tests, `ok: check`, and `ok: 0 lint findings`.
