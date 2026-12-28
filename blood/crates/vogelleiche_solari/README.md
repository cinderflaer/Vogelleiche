# `vogelleiche_solari`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,082-b8142c?style=flat-square" alt="1,082 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Raytraced realtime direct/indirect lighting and progressive reference pathtracing for Vogelleiche: `SolariPlugins`, `RaytracingMesh3d` / `RaytracingMaterial3d`, `SolariLighting` (48-byte uniform packing), `Pathtracer`, `PresampleLightSample` (16-byte GPU packing), ReSTIR DI/GI `Reservoir` (48-byte GPU packing) with streaming RIS `ReservoirBuilder` and confidence-capped `merge_reservoirs`, `WorldCacheKey` PCG/Jenkins spatial hashing and `WorldCacheTable` EMA radiance cache, `BlasHandle` / `TlasInstance` / `SolariSceneBindings` acceleration structure descriptors, and all 19 bundled Solari WESL shader modules.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,082` lines · `19` `.wesl` shaders · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_light`](../vogelleiche_light/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_core_pipeline`](../vogelleiche_core_pipeline/README.md), [`vogelleiche_pbr`](../vogelleiche_pbr/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/reservoir.blood` | `SolariRng`, `PresampleLightSample` (`PRESAMPLE_LIGHT_SAMPLE_SIZE = 16`), `Reservoir` (`RESERVOIR_SIZE = 48`), `ReservoirBuilder` (streaming RIS weighted reservoir sampling), `merge_reservoirs` (ReSTIR confidence-capped merge) |
| `src/world_cache.blood` | `pcg_hash`, `jenkins_hash`, `compute_world_cache_cell_size`, `WorldCacheKey`, `WorldCacheEntry`, `WorldCacheTable` (linear-probing spatial radiance hash table with EMA updates and frame lifetime decay) |
| `src/scene.blood` | `RaytracingMesh3d`, `RaytracingMaterial3d`, `BlasHandle` (`BLAS_FLAG_*`, `triangle_count`), `TlasInstance` (`TLAS_INSTANCE_SIZE = 64`), `SolariSceneBindings` |
| `src/lighting.blood` | `SolariLighting` (`SOLARI_LIGHTING_UNIFORM_SIZE = 48`), `Pathtracer`, `SOLARI_FEATURE_*`, `SolariPlugins` (`build_group`, `register`) |
| `src/shaders.blood` | `SOLARI_SHADER_COUNT` (`19`), `SOLARI_SHADER_PATHS`, `solari_shader_paths` manifest for all bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_solari_tests.blood` | Unit tests for deterministic RIS reservoir sampling & ReSTIR merge, `PresampleLightSample` packing, `WorldCacheKey` hashing & `WorldCacheTable` EMA/decay, BLAS/TLAS/scene bindings, `SolariLighting`/`Pathtracer`/`SolariPlugins`, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_solari
blood check crates/vogelleiche_solari
blood lint crates/vogelleiche_solari
```
