# `vogelleiche_transform`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,011-b8142c?style=flat-square" alt="1,011 lines">
  <img src="https://img.shields.io/badge/Tests-3%2F3-2f855a?style=flat-square" alt="3/3 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Local and global 3D transforms with cycle-safe ECS hierarchy propagation.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `5` `.blood` files · `1,011` lines · `3/3` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/transform.blood` | `Transform` (translation, rotation, scale, `looking_at`, `rotate_around`, `mul_transform`, affine/matrix/byte conversions) |
| `src/global_transform.blood` | `GlobalTransform` (`Affine3A`, `to_scale_rotation_translation`, `reparented_to`, directional axes) |
| `src/systems.blood` | `TransformTreeChanged`, `TransformComponents`, `register_transform_components`, cycle-safe BFS `propagate_transforms` |
| `src/vogelleiche_transform_tests.blood` | Unit tests for local/global math, reparenting, and multi-level ECS hierarchy propagation |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_transform
blood check crates/vogelleiche_transform
blood lint crates/vogelleiche_transform
```
