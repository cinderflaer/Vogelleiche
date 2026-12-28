# `vogelleiche_a11y`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-389-b8142c?style=flat-square" alt="389 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Accessibility node tree, action request queues, and activation toggles for Vogelleiche.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `389` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `AccessibilityRequested` (atomic toggle), `ManageAccessibilityUpdates`, `NodeId`, `AccessibilityRole`, `AccessibilityNode` (label, value, `Rect` bounds, state flags, children), `Action`, `ActionData`, `ActionRequest`, `ActionRequestQueue`, `AccessibilitySystems` |
| `src/lib_tests.blood` | Unit tests for activation toggles, node tree state, and FIFO action queue semantics |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_a11y
blood check crates/vogelleiche_a11y
blood lint crates/vogelleiche_a11y
```
