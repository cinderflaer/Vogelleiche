# `vogelleiche_decal`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

3D OBB-projected decals with angle/lifetime fade, bounded ring-buffer pooling, exact frustum/layer culling, and `decal/forward.wesl`-compatible extraction buffers.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/decal.blood` | `Decal` ECS component (`half_extents`, `layer_mask`, `angle_fade_cos`, `lifetime`, `fade_out_duration`) |
| `src/projector.blood` | `DecalSample`, `DecalProjector` (OBB UV projection, `world_aabb`, exact `ViewFrustum` culling, layer mask) |
| `src/pool.blood` | `PooledDecal`, `DecalPool` (bounded ring-buffer eviction + lifetime ticking) |
| `src/extract.blood` | `ExtractedDecal`, `DecalExtractBuffer` (culled GPU-ready extraction matching `decal/forward.wesl`) |
| `src/plugin.blood` | `Decals`, `DecalPlugin` |
| `src/vogelleiche_decal_tests.blood` | Unit tests for OBB UV projection, angle/lifetime fade, pool eviction, frustum/layer culling, and plugin registration |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_decal
blood check crates/vogelleiche_decal
blood lint crates/vogelleiche_decal
```
