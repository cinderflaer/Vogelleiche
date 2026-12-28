# Changelog

All notable changes to **Vogelleiche** are recorded here.

## `v0.21.0`: Pure-Blood Simulation, World, Media & Tooling (Fyrox-Port Expansion)

- **8 new Pure-Blood library crates (`72` total, `71/72` `caps: []`, `0` `std.Unsafe`)**:
  - `vogelleiche_spatial`: `QuadTree`, `Octree`, `Bvh2d`/`Bvh3d` (SAH/midpoint + refit + ray queries), and 2D/3D ear-clipping `Triangulator`.
  - `vogelleiche_ai`: `AStarGraph`, 4/8-way `GridAStar`, `NavMesh` (BVH closest-point, A*, Simple Stupid Funnel, off-mesh links), `NavMeshAgent`, stateful `BehaviorTree` + typed `Blackboard`, and `AiPlugin`.
  - `vogelleiche_physics`: 2D/3D `RigidBody` (CCD, sleep/wake), 8 collider shapes (`TriMesh`/`Heightfield`), SAP broadphase, analytical+SAT+GJK/EPA narrowphase, Sequential-Impulse solver, `Fixed`/`Ball`/`Revolute`/`Prismatic` joints, spatial queries, `Ragdoll`, and `PhysicsPlugin`.
  - `vogelleiche_particles`: `ColorGradient`, SplitMix64 PRNG/ranges, 5 emitter shapes, bursts, `ParticleSystem`, depth-sorted `BillboardBatch`, and `ParticlesPlugin`.
  - `vogelleiche_tilemap`: D4 `TileTransform`, `TileSet`/Wang edges, sparse multi-layer `TileMap`/flood-fill, 4/8-bit `AutoTiler`, Shannon-entropy AC-3 `WfcSolver`, greedy AABB `TileColliderBuilder`, and `TilemapPlugin`.
  - `vogelleiche_terrain`: Chunked heightfield `TerrainChunk` (hole bitmask, 8-layer splatmaps), T-junction-free quadtree LOD stitching, fBm/ridged noise, thermal/hydraulic erosion, brushes, mesh/collider bridges, and `TerrainPlugin`.
  - `vogelleiche_decal`: OBB `DecalProjector` UV projection, frustum + layer culling, bounded `DecalPool`, `ExtractedDecal`/`DecalExtractBuffer`, and `DecalPlugin`.
  - `vogelleiche_lightmap`: `Uv2Unwrapper` (planar charts + shelf packing), `LightmapBaker` (`Bvh3d` shadow rays, Halton hemisphere AO + 1-bounce GI, seam dilation), `LightmapAtlas`, and `LightmapPlugin`.
- **Upgraded subsystems & demos**:
  - `vogelleiche_audio`: RBJ biquad filters, Freeverb, cycle-safe `AudioBusGraph`, KEMAR HRTF spatializer, and IMA-ADPCM/OGG streaming decoder.
  - `vogelleiche_animation`: Multi-layer ABSM + auto-consumed Rules, 1D/2D Delaunay `BlendSpace`, wrap-safe signals, `RootMotion`, and `SpriteSheet` animation.
  - `vogelleiche_camera`: `OcclusionGrid` + 64×36 conservative software Hi-Z occluder rasterizer.
  - `vogelleiche_ui_widgets`: `TextInput`, `ProgressBar`, and zero-panic BBCode `RichText`.
  - `vogelleiche_internal` & `vogelleiche_dylib`: `DefaultPlugins` expanded to `53` plugins (`47` exported subsystems), `EngineCapabilities` expanded to `22` flags.
  - `examples/physics_sandbox` (new 7th example) and `examples/blood_arena` upgraded with AI bots, particle bursts, decal scorch marks, and audio bus/reverb/EQ.
  - Reproducible `vsection` environment (`system.conf` + `system.lock`).
- **Verified workspace gate**: `614` `.blood` files (`156,626` LOC), `168` `.wesl` shaders (`28,346` lines), `579/579` tests passing (`blood test --all-reaching`), `blood check` ok, `blood lint` 0 errors, and `90.3 KB` (`92,444` bytes) WASM32 bundle.

## `v0.20.0`: Initial Public Pure-Blood Release

- **Pure Blood `v0.0.25` engine library**: `64` library packages (`crates/vogelleiche*`), `6` runnable examples (`examples/`), `0` Rust/Cargo files, `0` `std.Unsafe`, and `168` bundled `.wesl` shaders.
- **ECS and reflection kernel**: Generational entities, `BlobVec`/`Table`/`SparseSet`, archetypes, Kahn-sorted schedules, `Observer` bubbling with `ChildOf`, `ComponentHooks`, `ParallelScheduleExecutor`, `TypedStore<T>`/`TypedResource<T>`/`TypedWorld`/`query1..3`, and v1/v2 reflection (`vogelleiche_reflect`, `vogelleiche_reflect2`).
- **Rendering, lighting, and codecs**: `RenderGraph`, 2D/3D pipelines, Cook-Torrance PBR (`84` `.wesl`), FXAA/SMAA/TAA/CAS, Bloom/DoF/MotionBlur, Solari ReSTIR raytracing (`19` `.wesl`), Pure-Blood PNG (zlib/DEFLATE + 5 filters), TrueType (`.ttf`) rasterizer, glTF 2.0/GLB, RON serialization, and RIFF WAV stereo mixer.
- **OS and network drivers without FFI**: Live TCP HTTP/1.1 JSON-RPC 2.0 VRP server/client (`std.sys.Net`), Linux 24-byte `evdev` gamepad driver, Wayland/X11 clipboard adapter, and PipeWire/ALSA WAV playback.
- **WebAssembly (`wasm32-unknown-unknown`) browser demos**: Freestanding `vogelleiche_web` runtime and a `90.3 KB` 640×360 browser bundle (`web/dist/vogelleiche_demos.wasm`) shipping Blood Arena, Space Arcade, and PBR 3D Orbit.
