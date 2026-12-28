# `vogelleiche_dev_tools`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,046-b8142c?style=flat-square" alt="2,046 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Developer diagnostics, FPS & frame-time graph overlays, state transition logging, picking debug logging, screenshot/screen-recording helpers, deterministic frame-scripted CI testing, render-layer & UI debug overlays, and bundled WESL debug shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `3` `.wesl` shaders · `2,046` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_diagnostic`](../vogelleiche_diagnostic/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_picking`](../vogelleiche_picking/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_state`](../vogelleiche_state/README.md), [`vogelleiche_text`](../vogelleiche_text/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/shaders.blood` | `DEV_TOOLS_SHADER_COUNT`, `DEV_TOOLS_SHADER_PATHS`, `dev_tools_shader_paths`, `has_dev_tools_shader`, `dev_tools_shader_stub` (`debug_overlay.wesl`, `frame_time_graph/frame_time_graph.wesl`, `infinite_grid.wesl`) |
| `src/fps_overlay.blood` | `FPS_OVERLAY_ZINDEX`, `FrameTimeGraphConfig`, `FpsOverlayConfig`, `FpsOverlayStats`, `FrameTimeBar`, `FpsOverlayState` (ring buffer, smoothed FPS, min/max/avg ms, normalized & color-mapped graph bars), `FpsOverlayPlugin` |
| `src/states.blood` | `StateTransitionRecord`, `format_state_transition`, `StateTransitionLogger` (ring history built on `vogelleiche_state.StateTransitionEvent`) |
| `src/picking_debug.blood` | `DebugPickingMode`, `is_noisy_picking_event`, `format_picking_event`, `DebugPickingLogEntry`, `DebugPickingLog`, `DebugPickingPlugin` |
| `src/easy_screenshot.blood` | `ScreenshotFormat`, `ScreenshotSequence`, `EasyScreenshotPlugin`, `RecordPreset`, `RecordTune`, `RecordScreen`, `ScreenRecorderState`, `EasyScreenRecordPlugin` |
| `src/ci_testing.blood` | `CiTestingSetup`, `CiTestingEvent`, `CiTestingEventOnFrame`, `CiTestingConfig`, `CiTestingAction`, `CiTestingRunner`, `CiTestingPlugin` |
| `src/overlays.blood` | `RenderDebugOverlayMode`, `RenderLayersOverlay`, `UiDebugOverlayConfig` |
| `src/vogelleiche_dev_tools_tests.blood` | Unit tests for FPS ring stats & graph bars, state transition log, picking debug mode filtering, CI frame script execution, screenshot & recording state, overlays, plugins, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_dev_tools
blood check crates/vogelleiche_dev_tools
blood lint crates/vogelleiche_dev_tools
```
