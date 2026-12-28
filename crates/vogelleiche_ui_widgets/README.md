# `vogelleiche_ui_widgets`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,217-b8142c?style=flat-square" alt="2,217 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Headless, accessible UI widgets for Vogelleiche following controlled external state management: `Activate` and `ValueChange<T>` events, `InteractionDisabled`/`Checked`/`Pressed` state components, `Button`, `Checkbox`, `RadioButton`/`RadioGroup`, `Slider` (range clamping, precision rounding, stepping, track click & drag), `Scrollbar` (`CoreScrollbarThumb`, thumb layout & drag-to-scroll mapping), `MenuPopup`/`MenuItem`/`MenuAction`, `Popover` (anchor-relative positioning with viewport flip & clamping), and `UiWidgetsPlugins`.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `10` `.blood` files · `2,217` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_input_focus`](../vogelleiche_input_focus/README.md), [`vogelleiche_a11y`](../vogelleiche_a11y/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/core.blood` | `Activate`, `ValueChange<T>`, `InteractionDisabled`, `Checked`, `Pressed`, `WidgetKey`, `WidgetA11yState`, `PointerReleaseTarget` |
| `src/button.blood` | `Button` (release or press activation, keyboard `Enter`/`Space`, disabled gating, `Button` accessibility node) |
| `src/checkbox.blood` | `Checkbox` (toggle `Checked`, `ValueChange<bool>` emission, self-update helper, `CheckBox` accessibility node) |
| `src/radio.blood` | `RadioButton`, `RadioGroup` (mutually exclusive selection, arrow/`Home`/`End` navigation skipping disabled items) |
| `src/slider.blood` | `Slider`, `SliderOrientation`, `TrackClick`, `SliderThumb`, `SliderValue`, `SliderRange`, `SliderStep`, `SliderPrecision`, `SliderDragState` (clamping, snapping, normalized `0..1` ratio, track click & thumb-adjusted drag) |
| `src/scrollbar.blood` | `ControlOrientation`, `ScrollbarOrientation`, `Scrollbar`, `CoreScrollbarThumb`, `ScrollbarThumbLayout` (thumb size/offset, drag-to-scroll mapping, track paging) |
| `src/menu.blood` | `MenuAction`, `MenuEvent`, `MenuLayout`, `MenuFocusState`, `MenuItem`, `MenuPopup` (open/close, focus sync with `InputFocus`, arrow navigation, Escape root restore) |
| `src/popover.blood` | `PopoverSide`, `PopoverAlign`, `PopoverPlacement`, `PopoverAnchor`, `Popover`, `PopoverResolvedPosition` (ordered placements, opposite-side flip, viewport edge clamping) |
| `src/text_input.blood` | `TextInput`, `TextInputSelection`, `TextInputEvent` (headless UTF-8 text editing, `max_len`, selection replace, password masking, submit) |
| `src/progress_bar.blood` | `ProgressBar`, `ProgressDirection` (`Horizontal`/`Vertical`, range clamping, zero-range guard, indeterminate mode) |
| `src/rich_text.blood` | `RichText`, `RichSpan`, `RichStyle` (zero-panic BBCode parser for `[b]`, `[i]`, `[u]`, `[color=#RRGGBB]`, `[size=N]`, plain-text extraction) |
| `src/plugin.blood` | `UiWidgetsPlugins` (`plugin_entries`, `register` into `vogelleiche_app.App`) |
| `src/vogelleiche_ui_widgets_tests.blood` | Unit tests covering all widgets, accessibility nodes, keyboard/pointer flows, and plugin registration |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_ui_widgets
blood check
blood lint
```
