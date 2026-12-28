# `vogelleiche_camera_controller`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-613-b8142c?style=flat-square" alt="613 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

3D free-fly and 2D orthographic pan/rotate/zoom camera controllers with clamped pitch, exponential friction damping, scroll-wheel speed scaling, and `vogelleiche_app` plugins.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `613` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/free_camera.blood` | `RADIANS_PER_DOT`, `VerticalMovementAxis`, `FreeCamera`, `FreeCameraState`, `quat_to_yaw_pitch`, `update_free_camera`, `FreeCameraPlugin` |
| `src/pan_camera.blood` | `ZoomTarget`, `PanCamera`, `update_pan_camera`, `update_pan_camera_state`, `PanCameraPlugin` |
| `src/camera_controller_tests.blood` | Unit tests for `FreeCamera` yaw/pitch clamping, WASD+QE movement, run speed, friction damping, scroll speed scaling, cursor grab toggle, `PanCamera` 2D pan/rotate/clamped zoom, and plugin registration |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_camera_controller
blood check crates/vogelleiche_camera_controller
blood lint crates/vogelleiche_camera_controller
```
