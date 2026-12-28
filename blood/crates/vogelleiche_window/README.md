# `vogelleiche_window`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,533-b8142c?style=flat-square" alt="1,533 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Platform-agnostic window configuration, DPI resolution scaling, monitor/video-mode descriptors, cursor icons/options, safe raw handle descriptors, window events, and exit policy plugin.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `1,533` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/window.blood` | `Window`, `PrimaryWindow`, `ClosingWindow`, `WindowRef`, `WindowResolution`, `WindowPosition`, `WindowMode`, `WindowResizeConstraints`, `WindowLevel`, `WindowTheme`, `PresentMode`, `CompositeAlphaMode`, `EnabledButtons`, `InternalWindowState` |
| `src/cursor.blood` | `CursorOptions`, `CursorGrabMode`, `SystemCursorIcon`, `CustomCursorImage`, `CustomCursor`, `CursorIcon` |
| `src/monitor.blood` | `VideoMode`, `Monitor`, `PrimaryMonitor`, `MonitorSelection`, `VideoModeSelection` |
| `src/raw_handle.blood` | Safe numeric `RawDisplayHandle`, `RawWindowHandle`, and `RawHandleWrapper` descriptors (zero `std.Unsafe`) |
| `src/event.blood` | `WindowResized`, `WindowCreated`, `WindowClosed`, `WindowCloseRequested`, `WindowDestroyed`, `CursorMoved`, `CursorEntered`, `CursorLeft`, `WindowFocused`, `WindowOccluded`, `WindowMoved`, `WindowScaleFactorChanged`, `WindowBackendScaleFactorChanged`, `WindowThemeChanged`, `FileDragAndDrop`, `RequestRedraw`, `Ime`, `ApplicationLifetime`, `WindowEvent`, `translate_raw_cursor_moved` |
| `src/plugin.blood` | `ExitCondition`, `WindowPlugin` |
| `src/window_tests.blood` | Unit tests for DPI scaling, resize constraints, cursor bounds, monitors, raw handles, window events, and exit conditions |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_window
blood check crates/vogelleiche_window
blood lint crates/vogelleiche_window
```
