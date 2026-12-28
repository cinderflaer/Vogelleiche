# `vogelleiche_android`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/LOC-27-b8142c?style=flat-square" alt="27 lines">
  <img src="https://img.shields.io/badge/Tests-1%2F1-2f855a?style=flat-square" alt="1/1 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Lightweight Android platform handle and target availability probe for Vogelleiche.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Stats:** `2` `.blood` files · `27` lines · `1/1` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `AndroidAppHandle` (`raw_id`), `is_android_target`, and non-Android target smoke test |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_android
blood check crates/vogelleiche_android
blood lint crates/vogelleiche_android
```
