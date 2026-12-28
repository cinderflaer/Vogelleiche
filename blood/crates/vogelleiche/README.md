# `vogelleiche`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/Tests-2%2F2-2f855a?style=flat-square" alt="2/2 tests">
  <img src="https://img.shields.io/badge/caps-%5B.Stdio%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps stdio zero unsafe">
</p>

Top-level Pure-Blood Vogelleiche engine umbrella crate and executable headless E2E smoke binary verifying 20+ integrated engine subsystems end-to-end.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `entry: "vogelleiche.main"`, `caps: [.Stdio]`)
- **Workspace Dependencies:** [`vogelleiche_internal`](../vogelleiche_internal/README.md), [`vogelleiche_dylib`](../vogelleiche_dylib/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_dev_tools`](../vogelleiche_dev_tools/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_feathers`](../vogelleiche_feathers/README.md), [`vogelleiche_inspector`](../vogelleiche_inspector/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_pbr`](../vogelleiche_pbr/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_reflect2`](../vogelleiche_reflect2/README.md), [`vogelleiche_remote`](../vogelleiche_remote/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_solari`](../vogelleiche_solari/README.md), [`vogelleiche_state`](../vogelleiche_state/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/engine_smoke.blood` | `SubsystemCheck`, `SmokeReport`, `engine_version()`, `dylib_descriptor()`, `run_e2e_smoke()` exercising 8 multi-subsystem groups across 20+ Vogelleiche crates |
| `src/main.blood` | Executable `main() -> u8` running `run_e2e_smoke()` and printing the formatted report to stdout |
| `src/vogelleiche_tests.blood` | End-to-end tests verifying all 8 subsystem groups pass and top-level facade metadata |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche
blood check crates/vogelleiche
blood lint crates/vogelleiche
blood build vogelleiche.main -o /tmp/vogelleiche-smoke && /tmp/vogelleiche-smoke
```
