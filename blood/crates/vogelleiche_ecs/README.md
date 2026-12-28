# `vogelleiche_ecs`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-5,025-b8142c?style=flat-square" alt="5,025 lines">
  <img src="https://img.shields.io/badge/Tests-25%2F25-2f855a?style=flat-square" alt="25/25 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Zero-unsafe Entity Component System kernel: generational entities, change ticks, byte-backed columnar storage, archetypes, world, queries, events, schedules, and hierarchy.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `19` `.blood` files · `5,025` lines · `25/25` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_ptr`](../vogelleiche_ptr/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md), [`vogelleiche_tasks`](../vogelleiche_tasks/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/entity.blood` | Bit-packed 64-bit `Entity`, `EntityLocation`, generational `Entities` allocator with free-list recycling, `EntityHashMap`/`EntityHashSet` |
| `src/change_detection.blood` | Wrapping 32-bit `Tick`, `ComponentTicks`, `is_newer_than`, `CheckChangeTicks` clamping |
| `src/component.blood` | `ComponentId`, `StorageType` (`Table`/`SparseSet`), `ComponentDescriptor`, `Components` registry, transitive `RequiredComponents` |
| `src/storage.blood` | `BlobVec` (on `vogelleiche_ptr`, aligned stride + ZST support), `SparseSet`, `Table`, `Tables`, `Resources` |
| `src/archetype.blood` | `ArchetypeId`, sorted `ArchetypeComponents`, cached `Edges` transitions, `Archetypes` graph |
| `src/world.blood` | `World` (`spawn`, `despawn` with relocation, `insert`/`remove`/`get_component`, resources, `QueryFilter`, `CommandQueue`) |
| `src/event.blood` | Double-buffered `Events<E>` and `EventCursor<E>` |
| `src/schedule.blood` | `Schedule`, `SystemSet`, `SystemNode`, Kahn topological sort with cycle detection, `run_if` conditions |
| `src/hierarchy.blood` | `ChildOf`/`Children` tree helpers (`ancestors`, `descendants_bfs`/`dfs`, `despawn_recursive`) |
| `src/*_tests.blood` | 25 dedicated unit tests across all 9 ECS subsystems |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_ecs
blood check crates/vogelleiche_ecs
blood lint crates/vogelleiche_ecs
```
