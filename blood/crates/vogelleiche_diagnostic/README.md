# `vogelleiche_diagnostic`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-555-b8142c?style=flat-square" alt="555 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Runtime diagnostics store, bounded measurement history with EMA smoothing, and frame counters.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `5` `.blood` files · `555` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/diagnostic.blood` | `DiagnosticPath` (FNV-1a hashed), `DiagnosticMeasurement`, bounded ring-buffer `Diagnostic` (`value`, `average`, `smoothed` EMA), `DiagnosticsStore` |
| `src/frame_count.blood` | Wrapping `u32` `FrameCount` counter (`@overflow(wrap)`) |
| `src/standard.blood` | Standard paths (`FRAME_TIME`, `FPS`, `FRAME_COUNT`, `ENTITY_COUNT`) and updaters |
| `src/lib_tests.blood` | Ring-buffer eviction, EMA smoothing, wrapping frame count, and store tests |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_diagnostic
blood check crates/vogelleiche_diagnostic
blood lint crates/vogelleiche_diagnostic
```
