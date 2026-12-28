# `vogelleiche_lightmap`

Automatic UV2 planar chart unwrapping + shelf atlas packing and deterministic CPU lightmap baking with `Bvh3d` shadow rays, hemisphere AO / 1-bounce GI, and conservative seam dilation.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_spatial`](../vogelleiche_spatial/README.md), [`vogelleiche_light`](../vogelleiche_light/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/uvgen.blood` | `Uv2Unwrapper`, `UvGenConfig`, `UvGenResult`, `Uv2Chart`, `LightmapUvRect` (6-axis planar charts, pixel gutters, `2x16unorm` packing) |
| `src/baker.blood` | `LightmapBaker`, `BakeScene`, `BakeConfig`, `BakeTriangle`, `LightmapAtlas`, `LightmapPlugin` (BVH shadow rays, directional/point/spot direct lighting, Halton hemisphere AO + 1-bounce GI, seam dilation, RGBA8/HDR `Image`) |
| `src/vogelleiche_lightmap_tests.blood` | Unit tests for cube 6-chart UV2 non-overlap, shadow occlusion, seam dilation, deterministic bake reproducibility, HDR output, and `LightmapPlugin` |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_lightmap
blood check vogelleiche_lightmap
blood lint vogelleiche_lightmap
```
