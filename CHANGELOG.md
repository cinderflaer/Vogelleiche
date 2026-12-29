# Changelog

All notable changes to **Vogelleiche** are recorded here.

## `feat/gpu-support`: Real Hardware GPU Support (Vulkan 1.2+ & WebGPU/WebGL2)

- **Pure-Blood GPU contract & SPIR-V 1.3 emitter (`caps: []`, 0 `std.Unsafe`)**:
  - `vogelleiche_render/src/gpu_frame.blood`: `GpuVertex3d` (48B LE), `GpuVertex2d` (32B LE), `GpuSceneUniforms` (176B std140), `GpuDrawRange`, `GpuFramePacket`, `GpuDeviceInfo`, `GpuRenderStats`, `GpuError`, and `mesh_to_gpu_vertices`.
  - `vogelleiche_shader/src/spirv.blood`: `SpirvBuilder`, `validate_spirv`, and 5 modules (`pbr_3d_{vert,frag}_spv`, `quad_2d_{vert,frag}_spv`, `compute_scale_spv`), checked by `validate_spirv` in tests and verified with external `spirv-val --target-env vulkan1.2`.
- **Native Linux Vulkan 1.2+ backend (`crates/vogelleiche_gpu_vulkan`)**:
  - Isolated C11 FFI crate (`dlopen("libvulkan.so.1")` + `VL_VULKAN_LOADER`, X11/XWayland + Wayland swapchain, generation-tagged handles).
  - Offscreen RGBA8 + `D32_SFLOAT` depth render pass, multi-draw `GpuDrawRange`, compute shader dispatch, and interactive `VulkanWindow` pumping `vogelleiche_winit.RawPlatformEvent`.
  - Verified live on `AMD Radeon RX 9060 XT (RADV GFX1200)` (`16304 MiB VRAM`, Vulkan API `1.4.363`, `compute_scale` `1024` elements `max_err=0.0`).
- **WebAssembly WebGPU + WebGL2 backend (`crates/vogelleiche_web`, `examples/web_demos`, `web/`)**:
  - Zero-alloc `@repr(C)` `GpuStream` (499,936B) matching the shared GPU contract across all 3 browser demos.
  - `web/vogelleiche_gpu.js` providing WebGPU (WGSL GGX PBR + `depth24plus` + 2D HUD), automatic WebGL2 (GLSL ES 3.00) fallback, and explicit CPU Canvas toggle.
  - Rebuilt `web/dist/vogelleiche_demos.wasm` (`126,355` bytes / `123.4 KB`).
- **SDK & examples**:
  - Added pure-Blood `Game.build_gpu_frame_packet` to `crates/vogelleiche` (kept `caps: [.Stdio]`).
  - Added `examples/gpu_showcase` (hardware GPU detection, 8-mesh PBR scene, `compute_scale` check, `--window` at `314` avg FPS on RX 9060 XT, `--cpu` fallback).
  - Upgraded `pbr_3d_scene`, `space_arcade`, and `blood_arena` (`305` avg FPS live Vulkan 3D window) with `--gpu`, `--window`, and `--cpu`.
- **Verified workspace gate**: `73` library packages (`72/73` `caps: []`), `8` examples, `627` `.blood` files (`163,251` LOC), `168` `.wesl` shaders (`28,346` lines), `0` `std.Unsafe` code references, `597/597` tests passing (`blood test --all-reaching`), `blood check` ok.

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
