# `vogelleiche_log`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-456-b8142c?style=flat-square" alt="456 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Structured logging levels, module-prefix filter parsing, ring-buffered sinks, and log-once helpers.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `456` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_utils`](../vogelleiche_utils/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `Level`, `LogFilter` (`"warn,vogelleiche_ecs=debug"` longest-prefix matching), `LogRecord`, `RingLogBuffer`, `LogSink`, `LogSettings`, `log_once` |
| `src/lib_tests.blood` | Unit tests for filter precedence, ring-buffer drop accounting, and one-shot logging |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_log
blood check crates/vogelleiche_log
blood lint crates/vogelleiche_log
```
