# `vogelleiche_time`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,297-b8142c?style=flat-square" alt="1,297 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Real, virtual, and fixed-timestep clocks, timers, and stopwatches.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `1,297` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/time.blood`, `src/real.blood`, `src/virt.blood`, `src/fixed.blood` | `TimeCore`, `Time`, `RealTime`, `VirtualTime` (pause/speed/max-delta), `FixedTime` (accumulate/expend overstep loop), `TimeUpdateStrategy` |
| `src/timer.blood`, `src/stopwatch.blood` | `Timer` (`Once`/`Repeating` multi-wrap), `Stopwatch` |
| `src/vogelleiche_time_tests.blood` | 8 unit tests for time stepping, speed scaling, fixed overstep draining, timers, and stopwatches |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_time
blood check crates/vogelleiche_time
blood lint crates/vogelleiche_time
```
