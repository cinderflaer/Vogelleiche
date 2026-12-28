# `vogelleiche_scene`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,547-b8142c?style=flat-square" alt="2,547 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Serializable dynamic scenes, world snapshots, entity remapping, deferred/hot-reload scene spawning, and composable scene patches.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `2,547` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/error.blood`, `src/entity_map.blood` | `SceneSpawnError` and `EntityMap` source-to-destination entity remapping |
| `src/codec.blood` | `ComponentCodec`, `SceneCodecRegistry`, and default byte/`ChildOf` reflection codecs |
| `src/dynamic_scene.blood` | `DynamicComponent`, `DynamicEntity`, `DynamicScene` (`from_world`, `write_to_world`, `to_json`/`from_json` via `vogelleiche_reflect`) |
| `src/scene.blood` | `Scene` world snapshot wrapper with `clone_world_into` and `write_to_world_with` |
| `src/spawner.blood` | `SceneRoot`, `DynamicSceneRoot`, `InstanceId`, `SceneInstance`, `SceneInstanceReady`, and `SceneSpawner` (spawn, child-spawn, despawn, hot-reload) |
| `src/scene_patch.blood` | `EntityPatch`, `ScenePatch`, and `SceneList` for composable diffs and recursive component merging |
| `src/scene_tests.blood` | 5 test suites covering JSON round-trips, entity/hierarchy remapping, world snapshots, spawner lifecycle/hot-reload, and patch composition |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_scene
blood check crates/vogelleiche_scene
blood lint crates/vogelleiche_scene
```
