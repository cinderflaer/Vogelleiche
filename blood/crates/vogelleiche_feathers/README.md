# `vogelleiche_feathers`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,746-b8142c?style=flat-square" alt="2,746 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood Feathers design system and styled editor control library: semantic dark-theme color tokens with contextual surface elevation overrides, segmented `RoundedCorners`, styled button/checkbox/radio/toggle/slider/color-slider/color-plane/color-swatch/virtual-keyboard builders, checkerboard alpha pattern and cursor icon state, and bundled WESL shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `10` `.blood` files · `2,746` lines · `3` `.wesl` shaders · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_color`, `vogelleiche_ecs`, `vogelleiche_app`, `vogelleiche_text`, `vogelleiche_ui`, `vogelleiche_input_focus`, `vogelleiche_shader`, `vogelleiche_render`, `vogelleiche_window`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/palette.blood` | Feathers Oklcha standard dark-theme palette (`GRAY_0`–`GRAY_3`, `WARM_GRAY_1`, `LIGHT_GRAY_1`/`2`, `ACCENT`, `X_AXIS`–`W_AXIS`, `MISSING_TOKEN_COLOR`) |
| `src/theme.blood` | `SurfaceLevel`, `ThemeContext`, `ThemeToken`, `SemanticToken`, `ThemeProps`, `UiTheme`, `ThemeBackgroundColor`, `ThemeBorderColor`, `ThemeFontColor`, `ThemedText`, `RoundedCorners` |
| `src/tokens.blood` | Complete Feathers design tokens, semantic tokens, and non-themable spacing, radius, border, size, and font-size constants |
| `src/dark_theme.blood` | `create_dark_theme` populating all semantic base colors, contextual surface elevation overrides (`Higher`, `Highest`, `Floating`), and design token assignments |
| `src/alpha_pattern.blood` | `AlphaPattern`, `AlphaPatternDescriptor` checkerboard sampling, `OverrideCursor`, `DefaultCursor`, `CursorIconState`, `CursorIconPlugin` |
| `src/color_plane.blood` | `ColorChannel`, `ChannelRange`, `ChannelGradientEnds`, channel gradient stop & linear gradient generation, `ColorPlane`, `ColorPlaneValue`, Pure-Blood sRGB/HSL/HSV/OKHSL plane sampling |
| `src/controls.blood` | `StyledControlStyle`, `ButtonVariant`, `ButtonProps`, `CheckboxProps`, `RadioProps`, `ToggleSwitchProps`, `SliderProps`, `ColorSliderProps`, `ColorPlaneProps`, `ColorSwatchProps`, `VirtualKeyboardProps`, and `build_*` control builders |
| `src/shaders.blood` | Manifest (`FEATHERS_SHADER_COUNT`, `FEATHERS_SHADER_PATHS`, `feathers_shader_paths`) for `shaders/alpha_pattern.wesl`, `shaders/color_plane.wesl`, `shaders/color_wheel.wesl` |
| `src/plugin.blood` | `FeathersSystems`, `FeathersPlugin` |
| `src/vogelleiche_feathers_tests.blood` | Unit tests covering dark theme tokens & overrides, `RoundedCorners`, all control builders, color channel/plane sampling, alpha pattern & cursor priority, plugin hooks, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_feathers
blood check crates/vogelleiche_feathers
blood lint crates/vogelleiche_feathers
```
