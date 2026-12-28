# `vogelleiche_state`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,165-b8142c?style=flat-square" alt="1,165 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Finite state machines, transition schedules, computed/sub-states, and state-scoped entity lifecycles.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `1,165` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/resources.blood`, `src/transitions.blood` | `State<S>`, `PreviousState<S>`, `NextState<S>`, `StateTransitionEvent<S>`, `StateTransitionSteps`, `OnEnter`/`OnExit`/`OnTransition` |
| `src/state_machine.blood`, `src/state_scoped.blood` | `StateMachine<S>`, `ComputedStateMachine`, `SubStateMachine`, `DespawnOnExit<S>`/`DespawnOnEnter<S>` |
| `src/condition.blood`, `src/app_ext.blood` | `in_state` run-condition helpers and `vogelleiche_app` integration (`init_state`, `apply_state_transition`) |
| `src/state_tests.blood` | Unit tests for transition ordering (`OnExit` -> `OnTransition` -> `OnEnter`), no-op `set_if_neq`, scoped despawns, and computed states |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_state
blood check crates/vogelleiche_state
blood lint crates/vogelleiche_state
```
