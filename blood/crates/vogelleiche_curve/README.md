# `vogelleiche_curve`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,788-b8142c?style=flat-square" alt="1,788 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Parametric curves, intervals, 39 easing functions, cubic splines, and composable curve adaptors.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `1,788` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/interval.blood` | `Interval` (`unit`, `everywhere`, `contains`, `clamp`, `intersect`, `spaced_points`, `reparametrize_linear`) |
| `src/curve.blood` | `Curve<T>` trait, `WithDerivative<T>`, `WithTwoDerivatives<T>`, sampling helpers |
| `src/easing.blood` | `EaseFunction` (all 39 easing variants + `Steps`/`Elastic`), `Ease` trait, `EasingCurve<T>` |
| `src/sample_curves.blood` | `SampleAutoCurve<T>`, `UnevenSampleAutoCurve<T>`, piecewise interpolation |
| `src/adaptors.blood` | `ConstantCurve`, `FunctionCurve`, `ReverseCurve`, `PingPongCurve`, `ChainCurve`, `ReparametrizedCurve`, `MapCurve` |
| `src/cubic_splines.blood` | `CubicSegment`, `CubicCurve`, `CubicBezier`, `CubicHermite`, `CubicCardinalSpline` (Catmull-Rom), `CubicBSpline`, `CubicBezierEasing` |
| `src/vogelleiche_curve_tests.blood` | Interval, easing, spline evaluation/derivative, and adaptor unit tests |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_curve
blood check crates/vogelleiche_curve
blood lint crates/vogelleiche_curve
```
