# `hello_game`

Minimal ~60-line Pure-Blood game example built on the `vogelleiche` Game Authoring SDK.

Demonstrates:
- `vogelleiche.Game.new(...)` builder configuration (`with_resolution`, `with_clear_color`)
- `vogelleiche_state.StateMachine` transition (`Playing`)
- 2D sprite spawning and velocity integration via `Game.step(dt)`
- In-game HUD bar via `vogelleiche_ui.LayoutTree`
- Pure-Blood software framebuffer rendering to BMP bytes and ASCII preview

## Run

```sh
cd blood
blood test hello_game
blood build hello_game.main -o /tmp/vl_hello_game && /tmp/vl_hello_game
```
