# `vogelleiche_terrain`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/LOC-1,597-b8142c?style=flat-square" alt="1,597 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Code-first 3D heightmap terrain system with quadtree frustum-culled LOD, crack-free border stitching, 8-layer splat maps, hole bitmasks, procedural fBm/ridged noise, erosion, brush stamps, and mesh/physics/AI bridges.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,597` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_spatial`](../vogelleiche_spatial/README.md), [`vogelleiche_physics`](../vogelleiche_physics/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/chunk.blood` | `SplatWeights` (8-layer normalized), `TerrainChunk` (bilinear `sample_height`, central-diff `sample_normal`, packed 64-bit hole bitmask, `aabb`) |
| `src/quadtree.blood` | `ChunkLodSelection`, `TerrainQuadNode`, `aabb_in_frustum`, `select_lod_chunks` (quadtree culling + neighbor LOD delta `<= 1`), `build_stitched_indices` |
| `src/generator.blood` | `NoiseGenParams`, `value_noise_2d`, `fbm_noise_2d`, `ridged_multifractal_2d`, `generate_chunk_heights`, `thermal_erosion_pass`, `hydraulic_erosion_pass`, `brush_{raise,lower,flatten,smooth,paint_splat,carve_hole}` |
| `src/mesh_bridge.blood` | `build_chunk_mesh`, `build_stitched_chunk_mesh`, `to_heightfield_collider`, `extract_walkable_triangles`, `WalkableGeometry` |
| `src/terrain.blood` | `Terrain` multi-chunk ECS component, `terrain_plugin()`, `terrain_update_system`, `terrain_update_count` |
| `src/vogelleiche_terrain_tests.blood` | Unit & bridge tests for bilinear sampling, quadtree LOD/stitching, splat normalization, hole carving, fBm determinism, erosion conservation, and mesh/physics/AI bridges |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_terrain
blood check vogelleiche_terrain
blood lint vogelleiche_terrain
```
