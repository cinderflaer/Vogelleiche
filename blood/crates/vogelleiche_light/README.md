# `vogelleiche_light`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,729-b8142c?style=flat-square" alt="3,729 lines">
  <img src="https://img.shields.io/badge/Tests-11%2F11-2f855a?style=flat-square" alt="11/11 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Physically-based lighting, cascaded shadow maps, light probes, planetary atmosphere scattering, volumetric fog, and 3D clustered-forward light assignment.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `3,729` lines · `11/11` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/ambient.blood` | `AmbientLight`, `GlobalAmbientLight`, `NotShadowCaster`, `NotShadowReceiver`, `TransmittedShadowReceiver`, `ShadowFilteringMethod` (`Hardware2x2`, `Gaussian`, `Temporal`) |
| `src/lights.blood` | Lumen/lux physical constants, `PointLight` (with `cubemap_frusta`), `SpotLight` (with `orthonormalize`, `spot_light_world_from_view`, `spot_light_clip_from_view`, `frustum`), `DirectionalLight`, `SunDisk`, `RectLight`, `PointLightShadowMap`, `DirectionalLightShadowMap`, physical `get_distance_attenuation`, `light_attenuation`, `spot_attenuation`, `spot_light_attenuation` |
| `src/cascade.blood` | `CascadeConfigError`, `CascadeShadowConfig`, `CascadeShadowConfigBuilder` (geometric cascade bounds), `Cascade`, `Cascades`, `calculate_cascade`, `CascadeViewInput`, `build_view_cascades`, `build_directional_light_cascades` |
| `src/probe.blood` | `LightProbe`, `EnvironmentMapLight`, `GeneratedEnvironmentMapLight`, `AtmosphereEnvironmentMapLight`, `IrradianceVolume`, `Skybox`, `ParallaxCorrection` |
| `src/atmosphere.blood` | `Falloff`, `PhaseFunction`, `Aerosol`, `ScatteringTerm`, `ScatteringMedium`, `Atmosphere` (`earthlike`, `earth`, `mars`), `AtmosphereSettings`, `VolumetricFog`, `VolumetricLight`, `FogVolume` |
| `src/cluster.blood` | `ClusterFarZMode`, `ClusterZConfig`, `ClusterConfig` (`None`, `Single`, `XYZ`, `FixedZ`), `CalculatedClusterDimensions`, `ClusteredLightKind`, `ClusteredLight`, `ClusterCell`, `ClusteredLightsGrid` (`calculate_cluster_dimensions`, `fragment_cluster_index`, `assign_lights_to_clusters` with Iterative Sphere Refinement & Wronski cone culling), `ClusteredDecal` |
| `src/vogelleiche_light_tests.blood` | Unit tests for ambient/markers, point/spot attenuation & frusta, geometric cascade splits & render-layer filtering, probes, `Atmosphere.earthlike` scattering, cluster tiling, and perspective/orthographic 3D cluster light assignment |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_light
blood check crates/vogelleiche_light
blood lint crates/vogelleiche_light
```
