# `vogelleiche_ecs`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-8,611-b8142c?style=flat-square" alt="8,611 lines">
  <img src="https://img.shields.io/badge/Tests-42%2F42-2f855a?style=flat-square" alt="42/42 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Zero-unsafe Entity Component System kernel: generational entities, change ticks, byte-backed columnar storage, archetypes, world, queries, events, schedules, hierarchy, reactive observers, component lifecycle hooks, and conflict-free parallel wave execution.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `27` `.blood` files · `8,611` lines · `42/42` passing tests · `0` `std.Unsafe`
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
| `src/observer.blood` | Reactive observers (`ObserverId`, `ObserverTriggerKind`, `ObserverTarget`, `TriggerEvent`, `TriggerContext` with `stop_propagation`, `ObserverRegistry`, `trigger_with_hierarchy` bubbling, deferred `TriggerQueue`) |
| `src/hooks.blood` | Component lifecycle hooks (`LifecyclePhase`, `HookContext`, `ComponentHooks`, `ComponentHookRegistry`, `insert_with_hooks`, `remove_with_hooks`, `despawn_with_hooks`) |
| `src/parallel_executor.blood` | Conflict-free parallel wave scheduler (`SystemAccess`, `AccessConflict`, `conflicts_with`, `ParallelSystemNode`, `ExecutionWave`, `ParallelExecutionPlan`, `ParallelScheduleExecutor`, `ParallelRunStats` over `vogelleiche_tasks`) |
| `src/typed.blood` | Ergonomic typed ECS layer (`TypedStore<T>` generational sparse-set with change ticks, `TypedResource<T>`, `QueryItem1`/`2`/`3`, `TypedQuery` free & associated queries `query1`/`2`/`3`/`query2_without`/`query1_changed`/`for_each1`/`2`/`update_each2`, and `TypedWorld` facade over `World` + `ObserverRegistry` + `ComponentHookRegistry` + `TriggerQueue`) |
| `src/*_tests.blood` | 42 dedicated unit tests across all 13 ECS subsystems |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_ecs
blood check crates/vogelleiche_ecs
blood lint crates/vogelleiche_ecs
```
