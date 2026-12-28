# `vogelleiche_gizmos`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,673-b8142c?style=flat-square" alt="2,673 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D and 3D immediate-mode and retained debug gizmos, line styling configuration, curve sampling, AABB wireframes, and Simplex Hershey vector stroke text.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `10` `.blood` files · `2,673` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_curve`](../vogelleiche_curve/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/config.blood` | `GizmoLineJoint`, `GizmoLineStyle`, `GizmoLineConfig`, `GizmoDepthBias`, `GizmoConfig`, `GizmoConfigStore` |
| `src/buffer.blood` | `GizmoBuffer` (`line`, `line_gradient`, `line_2d`, `line_gradient_2d`, `ray`, `ray_2d`, `linestrip`, `linestrip_2d`, `linestrip_gradient`, `linestrip_gradient_2d`, `merge`, `clear`) |
| `src/arrows.blood` | `arrow`, `arrow_with_tip`, `arrow_2d`, `arrow_2d_with_tip`, `axes`, `axes_2d`, `cross`, `cross_2d` |
| `src/shapes_2d.blood` | `GridOuterEdges2d`, `rect_2d`, `rounded_rect_2d`, `circle_2d`, `ellipse_2d`, `arc_2d`, `short_arc_2d_between`, `grid_2d` |
| `src/shapes_3d.blood` | `GridOuterEdges3d`, `rect`, `cuboid`, `sphere`, `circle`, `arc_3d`, `grid`, `grid_3d`, `aabb_3d`, `aabb_2d` |
| `src/curves.blood` | `curve_2d`, `curve_2d_gradient`, `curve_3d`, `curve_3d_gradient`, `cubic_curve_2d`, `cubic_curve_3d` |
| `src/simplex_stroke_font.blood`, `src/stroke_text.blood` | 95-glyph Simplex Hershey vector font (`SIMPLEX_POSITIONS`, `SIMPLEX_STROKES`, `SIMPLEX_GLYPHS`), `StrokeTextLayout`, `StrokeTextSection`, `TextAnchor`, `text_2d`, `text_3d` |
| `src/retained.blood` | `GizmoAsset` retained buffer asset and `Gizmo` component |
| `src/vogelleiche_gizmos_tests.blood` | Unit tests for lines, strips, gradients, arrows, axes, 2D/3D shapes, AABBs, cubic curves, stroke text, config groups, and retained assets |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_gizmos
blood check crates/vogelleiche_gizmos
blood lint crates/vogelleiche_gizmos
```
