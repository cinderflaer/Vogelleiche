# `vogelleiche_input_focus`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,408-b8142c?style=flat-square" alt="1,408 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

UI input focus tracking, bubbling focused input events, sequential tab-group navigation, and 2D compass-octant directional navigation.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `4` source `.blood` files · `1,408` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/focus.blood` | `Focusable`, `AutoFocus`, `FocusCause`, `FocusChange`, `InputFocus` (`set`, `clear`, `get`, `is_focused`, `drain_changes`), `InputFocusVisible`, `FocusedInput<E>` (hierarchy bubbling + `stop_propagation`) |
| `src/tab_navigation.blood` | `TabIndex`, `TabGroup` (`order`, `modal`), `NavAction` (`Next`, `Previous`, `First`, `Last`, `from_key`), `TabNavigationError`, `TabNavigation` (group order, `(tab_index, entity)` sorting, modal isolation, wrap-around) |
| `src/directional_navigation.blood` | `AutoNavigationConfig`, `FocusableArea`, `NavNeighbor`, `NavNeighbors`, `DirectionalNavigationMap` (`add_edge`, `add_symmetrical_edge`, `add_edges`, `add_looping_edges`, `block_edge`, `remove`, `get_neighbor`), `find_best_candidate`, `auto_generate_navigation_edges`, `DirectionalNavigation` |
| `src/lib_tests.blood` | Unit tests for focus transitions/bubbling, tab ordering/wrapping/modal isolation, explicit directional map edges, and 8-octant geometric auto-navigation with alignment cosine & distance filtering |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_input_focus
blood check crates/vogelleiche_input_focus
blood lint crates/vogelleiche_input_focus
```
