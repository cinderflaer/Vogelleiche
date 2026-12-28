# `vogelleiche_ui`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-5,064-b8142c?style=flat-square" alt="5,064 lines">
  <img src="https://img.shields.io/badge/Tests-10%2F10-2f855a?style=flat-square" alt="10/10 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood UI layout engine (Flexbox, CSS Grid, Block, Absolute positioning), responsive units & geometry, visual components, z-ordered rounded-corner picking & focus, intrinsic leaf measurement, and multi-space color gradients.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `5,064` lines · `10/10` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_color`, `vogelleiche_ecs`, `vogelleiche_app`, `vogelleiche_asset`, `vogelleiche_image`, `vogelleiche_text`, `vogelleiche_sprite`, `vogelleiche_picking`, `vogelleiche_input_focus`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/geometry.blood` | `ResolveContext`, `Val` (`Auto`, `Px`, `Percent`, `Vw`, `Vh`, `VMin`, `VMax`), `Val2`, `UiRect`, `ResolvedUiRect`, `BorderRadius`, `ResolvedBorderRadius` (proportional corner clamping), `UiPosition` |
| `src/ui_node.blood` | `Display`, `PositionType`, `FlexDirection`, `FlexWrap`, `AlignItems`, `AlignSelf`, `AlignContent`, `JustifyItems`, `JustifySelf`, `JustifyContent`, `BoxSizing`, `Overflow`, `OverflowAxis`, `OverflowClipMargin`, `GridTrack`, `RepeatedGridTrack`, `GridPlacement`, `GridAutoFlow`, `Node`, `ComputedNode`, `ComputedUiRenderTargetInfo`, `UiTransform`, `ScrollPosition`, `ZIndex`, `GlobalZIndex`, `UiScale`, `UiTargetCamera`, `IsDefaultUiCamera`, `UiStack` |
| `src/visual.blood` | `BackgroundColor`, `BorderColor`, `Outline`, `ShadowStyle`, `BoxShadow`, `NodeImageMode`, `ImageNode`, `ImageNodeSize`, `TextShadow`, `ViewportNode` |
| `src/focus.blood` | `Interaction`, `FocusPolicy`, `RelativeCursorPosition`, `UiPickingSettings`, `UiPickingCamera`, `UiPickableNode`, rounded-corner `contains_point`, `contains_point_clipped`, `pick_ui_nodes`, `pick_top_ui_node`, `build_pointer_hits`, `apply_ui_pointer_focus` |
| `src/measurement.blood` | `AvailableSpace`, `MeasureArgs`, `FixedMeasure`, `ImageMeasure` (aspect-preserving), `TextMeasure` (line-wrapping), `ContentSize` |
| `src/gradients.blood` | `InterpolationColorSpace`, `ColorStop`, `AngularColorStop`, `LinearGradient`, `RadialGradient`, `RadialGradientShape`, `ConicGradient`, `Gradient`, `BackgroundGradient`, `BorderGradient`, color stop resolution & midpoint-hint interpolation |
| `src/layout.blood` | Pure-Blood deterministic `LayoutTree` solver supporting `Display.None`, `Display.Block`, `Display.Flex` (`Row`/`Column`/reverse, `flex_grow`/`flex_shrink`/`flex_basis`, `justify_content`, `align_items`/`align_self`/`align_content`, `flex_wrap`, gaps), `Display.Grid` (`Px`/`Percent`/`Fr`/`Auto`/`MinMax` tracks, `grid_column`/`grid_row` placement, gaps), `PositionType.Absolute`, `min`/`max` constraints, `aspect_ratio`, `BoxSizing`, hierarchical clip-rect propagation, and `UiStack` z-sorting |
| `src/plugin.blood` | `UiSystems`, `UiPlugin`, `AccessibilityRole`, `UiAccessibilityNode`, `UiLayoutTree` facade |
| `src/vogelleiche_ui_tests.blood` | Unit tests for `Val`/geometry resolution, Flexbox grow/shrink/justify/align/wrap, Block & None, CSS Grid tracks & placement, Absolute positioning & aspect ratio, leaf measurement, clipping & z-order hit testing, gradients, and plugin/accessibility helpers |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_ui
blood check crates/vogelleiche_ui
blood lint crates/vogelleiche_ui
```
