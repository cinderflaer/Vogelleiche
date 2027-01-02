# vogelleiche_mote

100% Pure-Blood (`v0.0.30`, `caps: []`, zero `unsafe`, zero FFI) procedural density-field Gaussian splatting engine for Vogelleiche.

## Modules

- `src/packing.blood` — `WorldPlace` fixed-point world coordinates (`unit = 1/256 m`), packed 20-byte SoA (`MoteSplatSoA`) and 32-byte GPU (`MoteGpuSplat`) records, 64-byte `MoteGpuPage`, 32-byte `MoteGpuHullBlock`, 256-byte `MoteFrameUniform`, octahedral normal / sqrt color / curvature / elder-slide codecs, IEEE-754 binary16 pair packing, curved disc/sphere-cap `meet_splat` intersection, and PCG hashes.
- `src/field.blood` — 16×16×16 half-pair `MoteBrick`, procedural 3D density fields (`CalderaArch`, `PlanetTerrain`, `Marbles`, `OverhangCliff`, `MoteWorld` / `MoteWorldField` ported from `3merillon/mote` `field.wgsl`), `refine_brick`, and `emit_brick_splats` with 64-bit solid-cell hull masks, curvature `bend`, and cavity AO.
- `src/octree.blood` — Camera-driven adaptive LOD octree (up to 29 levels) with `update_for_camera` splitting & hysteresis coarsening, strict `max_splats` budget, empty-brick fast skip, free-page reuse & splat compaction, frustum culling, normal-cone backface culling, crack-free parent-to-child sliding (`0..1`), budgeted refine queue, and LRU eviction.
- `src/atmosphere.blood` — Nested orthographic sun shadow and top-down albedo/elevation light charts (`LightChartCascade`), Rayleigh/Mie atmosphere (3-band RGB and 12-band spectral), aerial perspective haze, day/night sun arc, AgX filmic tone map, and auto-exposure.
- `src/rasterizer.blood` — Pure-Blood multi-pass reference renderer implementing both `nearest64` and lock-free `nearest32` + `ties` (verified bit-for-bit identical), hidden hull early occlusion, gap closing (`settle`), shading, true-position bilateral filtering, Halton-jitter temporal accumulation, RCAS sharpening, and AgX output.
- `src/ecs.blood` — `MoteLook`, `MoteCamera`, `MoteWorld`, `MoteGpuStats`, and `mote_plugin()`.
- `src/wgsl_shaders.blood` — Clean Pure-Blood WGSL 1.0 shader source generators for WebGPU compute pipelines (`clear`, `hull`, `splat`, `ties`, `shade`, `filter_upscale`, `refine_emit`, `present`).

## Attribution

Ported procedural world density/material recipes (`MoteWorldField` from `src/shaders/field.wgsl`) and adaptive octree/curved-splat algorithms from [`3merillon/mote`](https://github.com/3merillon/mote), licensed under the MIT License (`Copyright (c) 2026 3merillon`). All Blood source code in this crate is Pure Blood `v0.0.30` (`caps: []`, zero `std.Unsafe`, zero `extern`).
