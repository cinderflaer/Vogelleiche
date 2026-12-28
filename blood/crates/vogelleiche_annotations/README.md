# `vogelleiche_annotations`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-168-b8142c?style=flat-square" alt="168 lines">
  <img src="https://img.shields.io/badge/Tests-3%2F3-2f855a?style=flat-square" alt="3/3 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Zero-dependency standard reflection metadata annotations shared across Vogelleiche tools and inspectors.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `168` lines · `3/3` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `ValueRange` (`min`, `max`, `contains`), `Step`, `Precision`, `Unit`, `ReadOnly`, `Tooltip`, `DisplayName`, `SerializedAs` (`Array`, `Object`, `Text`, `Integer` + presets) |
| `src/lib_tests.blood` | Unit tests for range containment, defaults, labels, and `SerializedAs` presets |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_annotations
blood check crates/vogelleiche_annotations
blood lint crates/vogelleiche_annotations
```
