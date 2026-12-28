# `vogelleiche_ptr`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,232-b8142c?style=flat-square" alt="1,232 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Safe, bounds- and alignment-checked type-erased byte-buffer cursors and linear owning pointers for ECS storage.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `1,232` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `Aligned`/`Unaligned`, `PtrError`, `Ptr`, `PtrMut`, linear `OwningPtr`, linear `MovingPtr<T>`, `ThinSlicePtr<T>`, `ConstNonNull<T>`, alignment & non-overlapping copy helpers |
| `src/lib_tests.blood` | 8 unit tests covering alignment math, little-endian typed reads/writes, linear ownership consumption, and overlap detection |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_ptr
blood check crates/vogelleiche_ptr
blood lint crates/vogelleiche_ptr
```
