# `hello_game`

Minimal Pure-Blood game example built on the `vogelleiche` Game Authoring SDK.

Demonstrates:
- `vogelleiche.Game.new(...)` builder configuration (`with_resolution`, `with_clear_color`)
- `vogelleiche_state.StateMachine` transition (`Playing`)
- 2D sprite spawning and velocity integration via `Game.step(dt)`
- In-game HUD bar via `vogelleiche_ui.LayoutTree` with crisp 5×7 pixel-font `"HELLO BLOOD"` title
- Pure-Blood software framebuffer rendering to BMP/PPM bytes, ASCII preview, 24-bit TrueColor ANSI (`--ansi`), and disk export (`--save <path>`)

## Run

```sh
blood test hello_game
blood build hello_game.main --release -o /tmp/vl_hello_game
/tmp/vl_hello_game
/tmp/vl_hello_game --ansi
/tmp/vl_hello_game --save /tmp/hello_frame.bmp
```
