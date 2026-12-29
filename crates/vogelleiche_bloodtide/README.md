# vogelleiche_bloodtide

100% Pure-Blood (`v0.0.26`, `caps: []`, zero `unsafe`, zero FFI) 2.5D virtual pipe-model shallow water equation (SWE) fluid solver for Vogelleiche.

## Modules

- `src/grid.blood` — `BloodtideConfig`, `BloodtideUniforms` (exact 64-byte GPU ABI with `to_bytes`/`from_bytes`), `FluidCell`, `FluidSource` (`Waterfall`, `RiverInflow`, `WaveMaker`, `Drain`), `FluidSample`, and `BloodtideGrid` (terrain bed, depth, velocity, foam, caustics, and 4-direction outflow pipe flux buffers).
- `src/solver.blood` — 2-pass mass-conserving virtual pipe-model SWE solver (`step_flux_pass`, `step_depth_vel_foam_pass`, `step_bloodtide`), CFL substepping, hydraulic-jump and shoreline foam advection/decay, analytical refracted caustics from surface curvature, interactive wake impulses and fluid injection, `vogelleiche_terrain.Terrain` bed import bridge, `f64` volume accounting, bilinear sampling, and procedural presets (`canyon_waterfall_bed`, `coastal_shore_bed`, `caldera_basin_bed`).
- `src/buoyancy.blood` — Multi-pontoon Archimedes buoyancy, flow drag, angular damping, two-way splash/wake feedback into `BloodtideGrid`, and `vogelleiche_physics.RigidBody3d` stepping helper.
- `src/ecs.blood` — `BloodtideWorld`, `bloodtide_step_system`, `bloodtide_plugin()`, and `bloodtide_step_count()`.

## Verify

```sh
blood test crates/vogelleiche_bloodtide
blood check crates/vogelleiche_bloodtide
blood lint crates/vogelleiche_bloodtide
```
