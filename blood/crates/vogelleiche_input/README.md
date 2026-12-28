# `vogelleiche_input`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,385-b8142c?style=flat-square" alt="1,385 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Keyboard, mouse, multi-touch, gamepad, axis, and gesture input state tracking.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `1,385` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/button.blood`, `src/axis.blood` | Generic `ButtonState`, `ButtonInput<T>` (`pressed`/`just_pressed`/`just_released`), clamped `Axis<T>` |
| `src/keyboard.blood`, `src/mouse.blood` | `KeyCode`, `NamedKey`, `Key`, `KeyboardInput`, `MouseButton`, `MouseMotion`, `MouseWheel` |
| `src/touch.blood`, `src/gestures.blood` | `TouchPhase`, `Touch`, multi-touch `Touches` tracker, `PinchGesture`/`RotationGesture`/`DoubleTapGesture`/`PanGesture` |
| `src/gamepad.blood` | `GamepadButton`, `GamepadAxis`, `AxisSettings` deadzones/thresholds, `Gamepad`, rumble requests |
| `src/lib_tests.blood` | Unit tests for button lifecycles, axis clamping, touch drag/release, and gamepad deadzone filtering |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_input
blood check crates/vogelleiche_input
blood lint crates/vogelleiche_input
```
