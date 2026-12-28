# `vogelleiche_tilemap`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D multi-layer tilemaps, D4 orthogonal tile transforms, 4-bit/8-bit Wang bitmask autotiling, deterministic Wave Function Collapse (WFC), and greedy 2D AABB collider merging.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/transform.blood` | `TileTransform` (2D D4 dihedral group: flip/rotate composition, inversion, UV/vector transforms) |
| `src/tileset.blood` | `TileId`, `UvRect`, `CollisionFlags`, `TileProperty`, `WangEdges`, `TileDefinition`, `TileSet` |
| `src/tilemap.blood` | `TileCoord`, `TileCell`, `TileBounds`, `TileLayer` (sparse grid, `fill_rect`, `flood_fill`), `TileMap` |
| `src/autotile.blood` | `AutoTileMode` (`Mask4`, `Mask8`), `AutoTileRule`, `AutoTiler` |
| `src/wfc.blood` | `WfcDir`, `WfcPattern`, `WfcRuleSet`, `WfcGrid`, `WfcSolver` (Shannon entropy, AC-3 propagation, seeded retries) |
| `src/collider.blood` | `TileColliderBuilder` (greedy 2D rectangle merging to minimal `Aabb2d` boxes) |
| `src/plugin.blood` | `TileMaps`, `TilemapPlugin` |
| `src/vogelleiche_tilemap_tests.blood` | Unit tests for D4 group laws, multi-layer grids, 4/8-bit autotiling, WFC solver, greedy colliders, and plugin registration |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_tilemap
blood check crates/vogelleiche_tilemap
blood lint crates/vogelleiche_tilemap
```
