# `vogelleiche_sprite`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,616-b8142c?style=flat-square" alt="1,616 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D sprites, normalized anchors, 9-slice & tiled texture subdivision, proportional scaling modes, `Text2d` world-space text components, and alpha-aware 2D sprite picking.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,616` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_color`, `vogelleiche_image`, `vogelleiche_asset`, `vogelleiche_transform`, `vogelleiche_camera`, `vogelleiche_text`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/anchor.blood` | `Anchor` (`ANCHOR_CENTER`, `ANCHOR_BOTTOM_LEFT`, `ANCHOR_BOTTOM_CENTER`, `ANCHOR_BOTTOM_RIGHT`, `ANCHOR_CENTER_LEFT`, `ANCHOR_CENTER_RIGHT`, `ANCHOR_TOP_LEFT`, `ANCHOR_TOP_CENTER`, `ANCHOR_TOP_RIGHT`, preset constructors, `custom`, `as_vec`) |
| `src/texture_slice.blood` | `BorderRect` (`all`, `square`, `axes`, `new`, `min_inset`, `max_inset`, arithmetic), `SliceScaleMode` (`Stretch`, `Tile`), `TextureSlicer`, `TextureSlice`, `TileOptions`, `compute_slices` (9-slice with corner downscaling & tiled edge/center subdivision), `compute_tiled_slices` |
| `src/sprite.blood` | `ScalingMode` (`FillCenter`/`FillStart`/`FillEnd`/`FitCenter`/`FitStart`/`FitEnd`), `SpriteAlphaMode`, `SpriteImageMode`, `Sprite` (`from_image`, `from_color`, `from_atlas_image`, `sized`, `compute_texture_rect`, `compute_pixel_size`, `compute_slices`, `compute_aabb`, `compute_pixel_space_point`) |
| `src/text2d.blood` | `Text2d`, `Text2dShadow`, `Text2dBounds` (with `vogelleiche_text.TextBounds` conversions), `compute_text2d_aabb` |
| `src/picking.blood` | `SpritePickingMode` (`BoundingBox`, `AlphaThreshold`), `SpritePickingCamera`, `SpritePickingSettings`, `SpritePickHit`, `pick_sprite` (2D world-space hit testing with rotated/scaled `GlobalTransform`, `Anchor`, `flip_x`/`flip_y`, and pixel alpha lookup) |
| `src/vogelleiche_sprite_tests.blood` | Anchor presets, border rect math, 9-slice + tiling + corner downscaling, `Fill*`/`Fit*` scaling modes, AABB calculation, `Text2d`/`Text2dShadow`/`Text2dBounds`, atlas sub-rects, and rotated sprite bounding-box + alpha-threshold picking |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_sprite
blood check crates/vogelleiche_sprite
blood lint crates/vogelleiche_sprite
```
