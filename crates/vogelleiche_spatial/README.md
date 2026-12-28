# `vogelleiche_spatial`

2D and 3D spatial indexing (`QuadTree`, `Octree`, `Bvh2d`, `Bvh3d`) and 2D/3D ear-clipping polygon triangulation (`Triangulator`).

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/quadtree.blood` | `QuadTree`, `QuadEntry`, `SpatialRayHit`, `aabb2d_contains_point` |
| `src/octree.blood` | `Octree`, `OctEntry`, `aabb3d_contains_point`, `aabb3d_intersects_frustum` |
| `src/bvh.blood` | `Bvh2d`, `Bvh3d`, `BvhItem2d`, `BvhItem3d`, `BvhRayHit` (SAH/midpoint build, bottom-up refit, ray/AABB/sphere/frustum queries) |
| `src/triangulator.blood` | `Triangulator`, `TriIndex`, `polygon_signed_area_2d` (2D & 3D ear-clipping with winding normalization and degenerate guards) |
| `src/vogelleiche_spatial_tests.blood` | Differential brute-force equivalence tests and concave triangulation tests |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_spatial
blood check vogelleiche_spatial
blood lint vogelleiche_spatial
```
