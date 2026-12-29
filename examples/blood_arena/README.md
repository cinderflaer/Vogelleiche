# Blood Arena — Retro First-Person Boomer-Shooter (Pure Blood)

A complete multi-system retro first-person boomer-shooter built in 100% Pure Blood (`v0.0.26`) on **Vogelleiche**, featuring fast Quake/Ultrakill-style movement, 5 weird jump mechanics, a 256×144 DDA raycaster with true 3D elevation & pitch, Z-buffered billboard enemies with `vogelleiche_ai` (`NavMesh` + `BehaviorTree` + `Blackboard`) tactical navigation, `vogelleiche_particles` (`ColorGradient` rocket/muzzle bursts), `vogelleiche_decal` (`DecalPool` lifetime-fading scorch/impact marks), retro launcher viewmodel, speed-lines, mini-radar, Flexbox HUD, `vogelleiche_audio` (`AudioBusGraph` + `Freeverb` hall ambience + `BiquadFilter` weapon EQ) 44.1kHz WAV SFX synthesis, RON savegames, and a live VRP JSON-RPC 2.0 TCP server.

## Movement & Weird Jump Mechanics

- **Bunny-Hopping (Air-Strafe Momentum Stacking):** Landing-window jumps stack horizontal speed (`320 → 700–1000+ UPS`) and increment `BHOP xN`.
- **Slam-Storage Super-Jump:** Midair ground-slam (`vel.y = -28`) arms `slam_charge`; jumping within the landing window launches vertically (`+23..+31 m/s`) high over pillars and enemies.
- **Rocket / Recoil Jump:** Downward rocket blast propels the player diagonally skyward while dealing splash damage to nearby enemies.
- **Wall-Kick / Wall-Vault:** Airborne wall contact kicks off along the wall normal with vertical + horizontal speed bursts.
- **Gravity-Flip / Repulsor Jump-Pad:** Arena jump-pads and anti-gravity flip pulses briefly invert gravity to vault over cover.

## CLI Usage

```sh
# Build optimized release binary
blood build --release blood_arena.main -o /tmp/vl_blood_arena

# Default 600-frame soak benchmark (10s @ 60 FPS)
/tmp/vl_blood_arena --soak 600

# Render final 3D arena frame via hardware Vulkan GPU to PNG (or --cpu fallback)
/tmp/vl_blood_arena --soak 120 --gpu --save /tmp/blood_arena_gpu.png

# Open live interactive Vulkan 3D arena window
/tmp/vl_blood_arena --window

# Export 4 PNG keyframes, stereo WAV SFX mix, and pretty RON savegame
/tmp/vl_blood_arena --soak 600 --save-dir /tmp/vl_arena_out

# Render final frame as 24-bit TrueColor ANSI half-block art
/tmp/vl_blood_arena --soak 240 --ansi

# Run 120 frames and serve live VRP JSON-RPC 2.0 over HTTP/1.1 TCP
/tmp/vl_blood_arena --serve-vrp 15702 4
```

## Verification

```sh
blood test examples/blood_arena
blood check
blood lint
```
