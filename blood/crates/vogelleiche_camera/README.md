# `vogelleiche_camera`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,575-b8142c?style=flat-square" alt="3,575 lines">
  <img src="https://img.shields.io/badge/Tests-13%2F13-2f855a?style=flat-square" alt="13/13 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Camera components, reverse-Z perspective and orthographic projections, bounding primitives, frustum culling, render layers, and ECS visibility propagation.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `3,575` lines · `13/13` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_window`](../vogelleiche_window/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/clear_color.blood` | `ClearColor`, `ClearColorConfig`, `MsaaWriteback` |
| `src/projection.blood` | `ScalingMode`, `CameraProjection`, `PerspectiveProjection` (reverse-Z infinite + Lengyel oblique clip plane + sub-view), `OrthographicProjection`, `Projection` |
| `src/primitives.blood` | `Aabb`, `Sphere`, `Frustum`, `FrustumPlaneTest`, `CubeMapFace`, `CubemapFrusta`, `CubemapLayout`, `CascadesFrusta`, `MeshAabb` |
| `src/visibility.blood` | `RenderLayers`, `Visibility`, `InheritedVisibility`, `ViewVisibility`, `VisibilityRange`, `VisibleEntityRanges`, `VisibleEntities`, `NoFrustumCulling`, `NoCpuCulling`, `VisibilityComponents`, `propagate_visibility`, `check_visibility` |
| `src/camera.blood` | `Viewport`, `MainPassResolutionOverride`, `SubCameraView`, `RenderTargetInfo`, `ComputedCameraValues`, `PhysicalCameraParameters`, `Exposure`, `ViewportConversionError`, `CameraOutputMode`, `RenderTarget`, `NormalizedRenderTarget`, `CameraMainTextureUsages`, `Camera`, `Camera2d`, `Camera3d`, `Hdr`, `TonemappingPass`, `CompositingSpace`, `ShadowLodOrigin` |
| `src/vogelleiche_camera_tests.blood` | Unit tests for projections, reverse-Z depth, world/viewport round-trips, frustum culling, `RenderLayers`, `VisibilityRange`, hierarchy `propagate_visibility`, and `check_visibility` |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_camera
blood check crates/vogelleiche_camera
blood lint crates/vogelleiche_camera
```
