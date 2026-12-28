# `space_arcade`

Full 2D arcade game simulation in Pure Blood using Vogelleiche.

Demonstrates:
- Scripted player ship movement & laser firing with `vogelleiche.Game`
- 2x4 alien formation with playfield edge bouncing
- 2D AABB hit detection via `vogelleiche_shape.Aabb2d.intersects`
- Flexbox HUD layout via `vogelleiche_ui.LayoutTree` + `vogelleiche_ui_widgets.Button`
- Procedural laser SFX WAV synthesis via `vogelleiche_audio.encode_wav`
- `128x72` RGBA8 software framebuffer rendering -> BMP encoding + ASCII preview

## Run

```sh
cd blood
blood test space_arcade
blood build space_arcade.main -o /tmp/vl_space_arcade && /tmp/vl_space_arcade
```
