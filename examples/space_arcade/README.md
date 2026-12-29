# `space_arcade`

Full 2D arcade game simulation in Pure Blood using Vogelleiche.

Demonstrates:
- Scripted player ship movement & laser firing with `vogelleiche.Game`
- 2x4 alien formation with playfield edge bouncing
- 2D AABB hit detection via `vogelleiche_shape.Aabb2d.intersects`
- Flexbox HUD layout via `vogelleiche_ui.LayoutTree` + `vogelleiche_ui_widgets.Button` + 5×7 pixel-font `"SCORE <n>  LIVES <n>"` HUD text
- Procedural laser SFX WAV synthesis via `vogelleiche_audio.encode_wav`
- `128x72` RGBA8 software framebuffer rendering -> BMP/PPM export (`--save <path>`), 24-bit TrueColor ANSI (`--ansi`), and ASCII preview

## Run

```sh
blood test space_arcade
blood build space_arcade.main --release -o /tmp/vl_space_arcade
/tmp/vl_space_arcade --gpu --save /tmp/space_arcade.png
/tmp/vl_space_arcade --window
/tmp/vl_space_arcade --cpu --ansi
```
