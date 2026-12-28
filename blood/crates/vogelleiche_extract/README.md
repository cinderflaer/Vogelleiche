# `vogelleiche_extract`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,237-b8142c?style=flat-square" alt="1,237 lines">
  <img src="https://img.shields.io/badge/Tests-3%2F3-2f855a?style=flat-square" alt="3/3 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Main-world to render-world entity synchronization and frame-boundary component/resource extraction pipeline.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` source `.blood` files · `1,237` lines · `3/3` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_ecs`](../vogelleiche_ecs/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/sync_world.blood` | `MainEntity`, `RenderEntity`, `TemporaryRenderEntity`, `SyncToRenderWorld`, `MainEntityHashMap<V>`, `MainEntityHashSet`, `EntityRecord`, `PendingSyncEntity`, `WorldSyncState` (bidirectional mapping, slot-reuse generation safety, temporary entity cleanup) |
| `src/extract.blood` | `ExtractRule` (`Component`, `Resource`, `Custom`), `ComponentExtractOptions`, `ExtractSchedule`, `ExtractStats`, `ExtractPipeline` (`sync_world_entities`, `run_extract`, `despawn_temporary_entities`) |
| `src/lib_tests.blood` | Unit tests for entity wrapper byte roundtrips, `WorldSyncState` spawn/sync/despawn/generation reuse, and `ExtractPipeline` component/resource/custom extraction & temporary cleanup |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_extract
blood check crates/vogelleiche_extract
blood lint crates/vogelleiche_extract
```
