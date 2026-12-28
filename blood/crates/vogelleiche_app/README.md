# `vogelleiche_app`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,921-b8142c?style=flat-square" alt="1,921 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Core application lifecycle, plugin registry, sub-apps, main schedule ordering, and runner loop.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `1,921` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_tasks`](../vogelleiche_tasks/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/app.blood` | `App` (`new`, `empty`, `add_plugin`, `add_plugin_group`, `add_system`/`add_systems`, `insert_sub_app`, `update`, `run`, `should_exit`) |
| `src/sub_app.blood` | `SubApp` owning a `World`, schedule map, and extraction callback |
| `src/main_schedule.blood` | Standard schedule labels (`PreStartup`..`Last`, `FixedFirst`..`FixedLast`) and `MainScheduleOrder` |
| `src/plugin.blood` | `PluginsState`, `PluginEntry`, duplicate detection, and `PluginGroupBuilder` (`add_before`/`after`, `enable`/`disable`) |
| `src/app_exit.blood` | `AppExit` (`Success`/`Error(u8)`) with error-precedence world sync |
| `src/schedule_runner.blood` | `ScheduleRunnerPlugin` (`RunMode.Once` / `RunMode.Loop`) |
| `src/task_pool_plugin.blood` | `TaskPoolPlugin` wiring `vogelleiche_tasks.TaskPoolOptions` into `App` |
| `src/app_tests.blood` | Unit tests for startup-once scheduling, multi-frame updates, `SubApp` extraction, plugin groups, and `AppExit` |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_app
blood check crates/vogelleiche_app
blood lint crates/vogelleiche_app
```
