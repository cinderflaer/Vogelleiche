# `vogelleiche_internal`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Internal Vogelleiche engine integration layer providing `DefaultPlugins`, `MinimalPlugins`, `PluginGroupBuilder`, engine capability metadata, and `EngineContext` presets wiring core subsystems together.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_dev_tools`](../vogelleiche_dev_tools/README.md), [`vogelleiche_diagnostic`](../vogelleiche_diagnostic/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_inspector`](../vogelleiche_inspector/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_reflect2`](../vogelleiche_reflect2/README.md), [`vogelleiche_remote`](../vogelleiche_remote/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_state`](../vogelleiche_state/README.md), [`vogelleiche_tasks`](../vogelleiche_tasks/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/default_plugins.blood` | `VogelleicheVersion`, `EngineCapabilities`, `PluginCategory`, `PluginSpec`, `PluginGroupBuilder`, `DefaultPlugins`, `MinimalPlugins` |
| `src/engine.blood` | `EnginePreset` (`Headless`, `Minimal`, `Default2d`, `Default3d`, `Editor`), `EngineTickSummary`, `EngineContext` wiring live ECS, App, Time, State, Transform, Asset, RenderGraph, UI LayoutTree, Remote VRP, DevTools FPS overlay, and WorldInspectorSnapshot |
| `src/vogelleiche_internal_tests.blood` | Unit and integration tests for version/capabilities metadata, `MinimalPlugins`, `DefaultPlugins` toggle/ordering/configuration, and multi-subsystem headless ticks |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_internal
blood check crates/vogelleiche_internal
blood lint crates/vogelleiche_internal
```
