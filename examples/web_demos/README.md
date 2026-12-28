# `web_demos`

Three playable Pure-Blood WebAssembly demos compiled directly to freestanding `wasm32-unknown-unknown --emit cdylib`:

1. **`0` — `BLOOD ARENA`**: 320×180 retro first-person boomer-shooter with DDA textured raycaster, Z-buffered enemies, rocket launcher viewmodel, mini-radar, AI Auto-Pilot, and 5 fast-movement mechanics (Bunny-Hopping, Slam-Storage Super-Jump, Rocket/Recoil Jump, Wall-Kick, Gravity-Flip Pulse + Emerald Jump-Pads).
2. **`1` — `SPACE ARCADE`**: 320×180 2D arcade space shooter with parallax starfield, twin-lasers, phase-dash, diving alien waves, and AI Auto-Pilot.
3. **`2` — `PBR 3D ORBIT`**: 320×180 pure-Blood 3D software rasterizer with Painter's algorithm triangle sorting, dual orbiting crimson/cyan lights, Lambert + Blinn-Phong specular shading, and solid/wireframe toggle.

## Build

```sh
./scripts/build-web.sh
```
