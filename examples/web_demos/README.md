# `web_demos`

Three playable Pure-Blood WebAssembly demos compiled directly to freestanding `wasm32-unknown-unknown --emit cdylib`:

1. **`0` — `BLOOD ARENA`**: 640×360 HD retro first-person boomer-shooter with 64×64 DDA textured raycaster, perspective floor grid, Z-buffered multi-part enemies, rocket launcher viewmodel, altitude HUD, mini-radar, and fast-movement mechanics (Bunny-Hopping, Slam-Storage Super-Jump, Rocket-Jump, Wall-Kick, Ground-Dash & Low-G Air-Glide).
2. **`1` — `SPACE ARCADE`**: 640×360 HD 2D arcade space shooter with parallax starfield, twin-lasers, phase-dash, and diving alien waves.
3. **`2` — `PBR 3D ORBIT`**: 320×180 pure-Blood 3D software rasterizer with Painter's algorithm triangle sorting, dual orbiting crimson/cyan lights, Lambert + Blinn-Phong specular shading, and solid/wireframe toggle.

## Build

```sh
./scripts/build-web.sh
```
