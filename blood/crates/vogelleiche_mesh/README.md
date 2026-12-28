# `vogelleiche_mesh`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,319-b8142c?style=flat-square" alt="2,319 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Vertex/index mesh storage, geometry processing (AABB, flat/smooth normals, tangents, merge, transform, interleaved vertex packing), procedural 2D/3D primitive builders, skinning, and morph weights.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `2,319` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/vertex.blood` | `PrimitiveTopology`, `VertexFormat`, `MeshVertexAttributeId`, `MeshVertexAttribute`, standard `ATTRIBUTE_*` constants, `U16x4`, `U8x4`, `VertexAttributeValues` |
| `src/index.blood` | `Indices` (`U16`, `U32`), widening iteration, little-endian byte serialization |
| `src/mesh.blood` | `Mesh`, `MeshError`, attribute/index management, `compute_aabb`, `duplicate_vertices`, `compute_flat_normals`, `compute_smooth_normals`, `generate_tangents`, `merge`, `transformed_by`, `create_packed_vertex_buffer_data` |
| `src/primitives.blood` | `SphereKind`, `mesh_circle`, `mesh_rectangle`, `mesh_regular_polygon`, `mesh_triangle2d`, `mesh_cuboid`, `mesh_sphere`, `mesh_plane3d`, `mesh_cylinder`, `mesh_capsule3d`, `mesh_cone`, `mesh_torus` |
| `src/skinning.blood` | `SkinnedMeshInverseBindposes`, `SkinnedMesh`, `MorphWeights` |
| `src/vogelleiche_mesh_tests.blood` | Unit tests for vertex/index packing, 2D/3D primitives, normals, tangents, merge, transform, skinning, and morph weights |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_mesh
blood check crates/vogelleiche_mesh
blood lint crates/vogelleiche_mesh
```
