# `vogelleiche_shape`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,191-b8142c?style=flat-square" alt="2,191 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D and 3D geometric primitives, rays, frustums, bounding volumes, and analytical raycasts.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `2,191` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/ray.blood`, `src/half_space.blood`, `src/view_frustum.blood` | `Ray2d`, `Ray3d`, `HalfSpace`, `ViewFrustum` |
| `src/dim2.blood`, `src/inset.blood` | `Circle`, `Arc2d`, `CircularSector`, `CircularSegment`, `Ellipse`, `Annulus`, `Rhombus`, `Rectangle`, `RegularPolygon`, `Triangle2d`, `Segment2d`, `Polyline2d`, `Polygon`, `ConvexPolygon`, `Capsule2d`, `Measured2d`, `Inset` |
| `src/dim3.blood` | `Sphere`, `Plane3d`, `InfinitePlane3d`, `Line3d`, `Segment3d`, `Cuboid`, `Cylinder`, `Capsule3d`, `Cone`, `ConicalFrustum`, `Torus`, `Triangle3d`, `Tetrahedron`, `Measured3d` |
| `src/bounding.blood` | `Aabb2d`, `BoundingCircle`, `Aabb3d`, `BoundingSphere`, `RayCast2d`, `RayCast3d` |
| `src/vogelleiche_shape_tests.blood` | Unit tests for 2D/3D measures, frustum culling, AABB/sphere intersections, and raycasts |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_shape
blood check crates/vogelleiche_shape
blood lint crates/vogelleiche_shape
```
