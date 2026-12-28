# `vogelleiche_winit`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,288-b8142c?style=flat-square" alt="1,288 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Platform-agnostic winit event-loop configuration, bidirectional window ID/entity mapping, raw platform event translation, reactive wait-deadline scheduling, and `App` runner plugin.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,288` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_window`](../vogelleiche_window/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/winit_config.blood` | `UpdateMode` (`Continuous`, `Reactive`, `reactive`, `reactive_low_power`), `WinitSettings` (`game`, `desktop_app`, `mobile`, `continuous`, `update_mode`) |
| `src/raw_event.blood` | `WinitUserEvent`, `RawPlatformEvent` (window, cursor, mouse, keyboard, touch, drag-and-drop, redraw, lifecycle, and user events) |
| `src/winit_windows.blood` | `WinitWindowMapping` (bidirectional `u64 <-> Entity` registry and `Window` state synchronization for resize, move, focus, DPI scale, theme, and cursor) |
| `src/state.blood` | `ControlFlowDecision`, `WinitEventLoopState` (event batch dispatcher translating raw events into `WindowEvent`, `ButtonInput`, `Touches`, `AppExit`, and reactive wait deadlines) |
| `src/plugin.blood` | `WinitPlugin` (`return_from_run`, `run_on_any_thread`, `build_runner`, `plugin_entry`), `winit_runner` |
| `src/winit_tests.blood` | Unit tests for `WinitSettings`, `WinitWindowMapping`, input/window event translation, `ExitCondition` exit handling, reactive wait deadlines, and `WinitPlugin` |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_winit
blood check crates/vogelleiche_winit
blood lint crates/vogelleiche_winit
```
