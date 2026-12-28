# `vogelleiche_math`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-4,732-b8142c?style=flat-square" alt="4,732 lines">
  <img src="https://img.shields.io/badge/Tests-15%2F15-2f855a?style=flat-square" alt="15/15 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Standalone Pure-Blood linear algebra, rotations, directions, isometries, rectangles, and interpolation math.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `16` `.blood` files · `4,732` lines · `15/15` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/ops.blood` | Constants (`PI`, `TAU`, `FRAC_PI_*`) and scalar math helpers (`sin_cos`, `atan2`, `cbrt`, `smoothstep`, `rem_euclid`, `approx_eq`) |
| `src/vec.blood`, `src/bvec.blood` | `Vec2`/`3`/`4`, `IVec2`/`3`/`4`, `UVec2`/`3`/`4`, `BVec2`/`3`/`4` |
| `src/quat.blood`, `src/mat.blood`, `src/affine.blood` | `Quat`, `Mat2`/`3`/`4` (incl. `perspective_rh`, `orthographic_rh`, `look_at_rh`), `Affine2`, `Affine3A` |
| `src/rotation2d.blood`, `src/direction.blood`, `src/isometry.blood` | `Rot2`, `Dir2`/`Dir3`/`Dir3A`, `InvalidDirectionError`, `Isometry2d`/`Isometry3d` |
| `src/rects.blood`, `src/compass.blood`, `src/aspect_ratio.blood`, `src/float_ord.blood`, `src/common_traits.blood` | `Rect`/`IRect`/`URect`, `CompassOctant`/`Quadrant`, `AspectRatio`, total-order `FloatOrd`, `VectorSpace`/`NormedVectorSpace`/`StableInterpolate` |
| `src/vogelleiche_math_tests.blood` | 15 comprehensive unit test suites across all math primitives |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_math
blood check crates/vogelleiche_math
blood lint crates/vogelleiche_math
```
