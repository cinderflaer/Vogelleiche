# `vogelleiche_gilrs`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,278-b8142c?style=flat-square" alt="1,278 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pluggable gamepad backend, pure-Blood Linux `evdev` binary input driver (`/dev/input/event*`), raw-to-standard button/axis mapping with deadzone normalization, haptic rumble dispatch queue, and `vogelleiche_input.Gamepad` synchronization.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `1,278` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/types.blood` | `GamepadBackendError`, `GamepadDeviceInfo`, `RawButtonCode`, `RawAxisCode`, `RawGamepadEvent` |
| `src/mapping.blood` | `GamepadMapping` (button/axis translation, custom overrides, D-pad axis-to-button conversion, deadzone normalization) |
| `src/rumble.blood` | `RumbleMotorCommand`, `ActiveRumble`, `to_gilrs_magnitude`, `build_rumble_commands`, `RumbleQueue` |
| `src/backend.blood` | `GilrsBackend` (pluggable event pump, device registry, rumble dispatch, `update_gamepads`), `GilrsPlugin` |
| `src/evdev.blood` | Pure-Blood Linux 64-bit `struct input_event` (24-byte LE) binary decoder/encoder (`EvdevEvent`, `decode_evdev_stream`, `encode_evdev_stream`), standard `EV_*`/`BTN_*`/`ABS_*` constants, `EvdevAxisCalib`, `EvdevGamepadDriver`, and `read_evdev_device` (`std.sys.Fs`) |
| `src/gilrs_tests.blood` | Unit tests for button/axis mapping, deadzones, rumble magnitudes/expiration, and full `Gamepad` lifecycle sync |
| `src/evdev_tests.blood` | Unit tests for 24-byte kernel `evdev` round-trips, stick/trigger calibration & deadzones, D-pad hat axes, and `MemFs` device stream reading |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_gilrs
blood check crates/vogelleiche_gilrs
blood lint crates/vogelleiche_gilrs
```
