# Changelog

All notable changes to **Vogelleiche** are recorded here.

## `v0.2.1`: Blood `v0.0.30` Toolchain Port

- **Toolchain upgrade (`0.0.26 -> 0.0.30`):**
  - Updated `workspace.blood` to `toolchain: "0.0.30"`, `system.conf` (+ synced `system.lock`) with verified `v0.0.30` SHA-256 sums, `.github/workflows/gpu-ci.yml`, `CONTRIBUTING.md`, `docs/README.md`, `README.md`, and 70 crate `README.md` badges.
  - Migrated `crates/vogelleiche_audio_native/package.blood` and `crates/vogelleiche_gpu_vulkan/package.blood` from legacy `Ffi.linux` to `Ffi.links` (`target: "linux"`) via `blood rewrite --pass ffi-links --apply`.
  - Updated `blood_toolchain` metadata and tests in `vogelleiche_internal`, `vogelleiche_dylib`, and `vogelleiche` from `0.0.26` to `0.0.30`.
  - Rebuilt `web/dist/vogelleiche_demos.wasm` (`73,569` bytes / `71.8 KB`, 0 imports) with Blood `v0.0.30` and `clang`/`wasm-ld` 19.1.1.
- **Verified on Colab VM (`blood 0.0.30`, `clang 19.1.1`, `node v22.23.5`):**
  - `blood check --all-errors`: `ok: check`.
  - `blood lint`: `0` errors (`22` warnings: `21` `unwired_export`, `1` `unused_local`; `24` advice).
  - `blood test --all-reaching`: `740/740` passed (`0` failed, `0` skipped, `0` refused).
  - Native `--release` builds passed for `vogelleiche`, `aether_1k`, `alagaesia_slice`, `mesh2svg3d`, `solaris_vk`, and `svg3d_1k`; `vogelleiche-linux-x86_64` E2E smoke passed `8/8`.
  - `scripts/build-web.sh` built `web/dist/vogelleiche_demos.wasm` (`73,569` B, 0 imports); `node --check web/*.js` passed.

## `v0.1.0`: Native Vulkan 1.2+ & Browser WebGPU/WebGL2 Hardware GPU Support (Blood `v0.0.26`)

> Version reset to `v0.1.0` for the first hardware-GPU release on Blood `v0.0.26` (superseding the CPU-only `v0.20.0`/`v0.21.0` pre-GPU prototypes).

### Round 2 — Complete GPU Roadmap (R2 Pipeline, Validation & Pure-Blood Bridges)

- **Core GPU contracts & expanded SPIR-V 1.3 (`vogelleiche_render`, `vogelleiche_shader`, `caps: []`, 0 `std.Unsafe`)**:
  - Added `gpu_r2.blood` (`GpuCsmUniforms` 224B, `GpuSsaoUniforms` 48B, `GpuMotionBlurUniforms` 80B, `GpuMorphWeights` 32B, `GpuSolariReservoir` 48B, `GpuUiRichQuad` 128B), `RenderGraph.compile_gpu_plan()`, and procedural normal/AO/emissive maps.
  - Added `spirv_r2.blood` (`pbr_3d_full_{vert,frag}`, `ssao_frag`, `motion_blur_frag`, `composite_hdr_r2_frag`, `smaa_edge_frag`, `ui_rich_{vert,frag}`, `pbr_3d_skinned_morph_vert`, `compute_indirect_cull`, `compute_solari_restir`) — **`36/36` modules validated via `spirv-val --target-env vulkan1.2`**.
  - Linear unclamped HDR output from `pbr_3d_full_frag_spv`, 9-slice UV remapping in `ui_rich_frag_spv`, and unbiased probabilistic RIS spatial accept in `compute_solari_restir_spv`.
  - Expanded `wgsl_to_spirv.blood` (`for`, `switch`, `var<private>`, `mat3x3`, `textureSample`, `#import` via `ShaderPreprocessor`) + 168-`.wesl` corpus scan test.
- **Native Vulkan 1.2+ R2 backend (`crates/vogelleiche_gpu_vulkan`, `9,513` C11 LOC: `5,477` + `1,379` + `2,657`)**:
  - Added 5-map PBR + 3-cascade CSM horizontal shadow atlas, 4× MSAA resolve→HDR16F, SSAO, Motion Blur, Bloom→`composite_hdr_r2`→SMAA chain with strict DAG order check, generic `execute_render_graph`, atomic `reload_shader_spv` (16 slots), Rich UI + dynamic UBO pool (`VL_MAX_TEXTURES + 1`) + scissor + glyph atlas, `vkCmdDrawIndexedIndirect` + indirect cull, morph+4-bone skinning (with `vcount * 64` bounds check), live clustered light grid, and live Solari ReSTIR GI compute.
  - Verified **`20/20` passing on AMD Radeon RX 9060 XT (RADV GFX1200)** and **`20/20` passing with `0` errors under `VK_LAYER_KHRONOS_validation` `1.4.341.0`** (`VL_VK_REQUIRE_VALIDATION=1` on headless `llvmpipe`; caught & fixed 3 real VUIDs).
- **WebGPU / WebGL2 R2 backend (`crates/vogelleiche_web`, `examples/web_demos`, `web/`)**:
  - Upgraded `vogelleiche_gpu.js` (WebGPU WGSL + WebGL2 GLSL ES 3.00) with 5-map PBR, 3-cascade CSM, 4× MSAA resolve, SSAO, motion blur, SMAA/FXAA/Off toggles, rich SDF UI cards, SDF font badge, and batched terrain/tilemap instancing.
  - Rebuilt `web/dist/vogelleiche_demos.wasm` (`164,521` bytes / `160.7 KB`, 0 imports); verified via `WebKitWebDriver` (`glErr: 0`).
- **6 Pure-Blood Engine Subsystem GPU Bridges (`caps: []`, 0 `std.Unsafe`)**:
  - `vogelleiche_gltf`: `glb_to_gpu_scene` / `gltf_json_to_gpu_scene` (meshes, embedded PNG/BMP/PPM textures, joints, bone palettes, morph targets).
  - `vogelleiche_tilemap`: `tilemap_to_gpu_sprites` (z-ordered, culled, D4-transformed textured `GpuVertex2d` + `GpuSpriteDraw` batches).
  - `vogelleiche_terrain`: `terrain_chunks_to_gpu` (stitched LOD meshes, `GpuCullSphere`s, `GpuDrawIndexedIndirectCmd`s).
  - `vogelleiche_ui_render`: `ui_batcher_to_gpu_quads` (rounded-rect, border, 9-slice, box-shadow, linear gradient, glyph -> `GpuUiRichQuad`).
  - `vogelleiche_text`: `pack_ttf_glyph_atlas` / `pack_ttf_string_atlas` / `pack_ttf_ascii_atlas` (runtime `.ttf` shelf packer -> `GpuGlyphAtlasBridge`).
  - `vogelleiche_animation`: `pose_to_gpu_bone_palette` / `absm_to_gpu_bone_palette` / `blendspace_to_gpu_bone_palette`.
- **Benchmark, Showcase & CI**:
  - Added `examples/gpu_bench` + `scripts/bench-gpu-vs-cpu.sh` + `docs/GPU_BENCHMARK.md` (measured on RX 9060 XT vs Ryzen 5 7600 CPU).
  - Upgraded `examples/gpu_showcase` with `--r2` exercising all R2 features live on RX 9060 XT.
  - Verified GitHub Actions `GPU CI` green on `main`.
- **Verified workspace gate**: `73` library packages (`72/73` `caps: []`), `9` examples, `671` `.blood` files (`178,539` LOC), `168` `.wesl` shaders (`28,346` lines), `9,513` C11 lines, `0` `std.Unsafe` hits, **`645/645` tests passing** (`blood test --all-reaching`), `blood check` ok, `blood lint` exit 0 (0 warnings).

### Round 1 — Real Hardware GPU Support (Vulkan 1.2+ & WebGPU/WebGL2)

- **Pure-Blood GPU contracts, SPIR-V 1.3 emitter & WGSL→SPIR-V compiler (`caps: []`, 0 `std.Unsafe`)**:
  - `vogelleiche_render`: `gpu_frame.blood` (`GpuVertex3d` 48B, `GpuVertex2d` 32B, `GpuSceneUniforms` 176B std140, `GpuFramePacket`), `gpu_texture.blood` (`GpuTextureData`, `GpuSamplerDesc`, `GpuMaterialMaps`, `GpuShadowUniforms` 80B, procedural textures/atlases), `gpu_post.blood` (`Rgba16Float`, `GpuPostProcessUniforms` 64B, `GpuRenderGraphPlan`, `GpuUiQuad`, `GpuGlyphAtlasBridge`), and `gpu_compute.blood` (`GpuInstanceData` 80B, `GpuSkinVertex3d` 80B, `GpuBonePalette`, `GpuParticle` 64B, `GpuCullSphere`/`GpuCullUniforms`).
  - `vogelleiche_shader`: `spirv.blood` (fixed `OpFOrd*` opcodes `184`/`186`/`188`), `spirv_p2..p5.blood`, and `wgsl_to_spirv.blood` (pure-Blood WGSL/WESL→SPIR-V 1.3 compiler). `24` modules verified externally via `spirv-val --target-env vulkan1.2` in `vsection`; added `scripts/verify-spirv.sh` and `.github/workflows/gpu-ci.yml`.
- **Native Linux Vulkan 1.2+ backend (`crates/vogelleiche_gpu_vulkan`, `6,797` C11 LOC)**:
  - Isolated C11 FFI crate (`csrc/vl_vulkan.c` `5,418`L + `csrc/vl_vulkan_p34.inc` `1,379`L; `dlopen("libvulkan.so.1")` + `VL_VULKAN_LOADER`, X11/XWayland + Wayland swapchain, compile-only `#ifdef` hooks for Win32/macOS/Android).
  - Fixed all 8 `#25` audit defects (fence reset/wait ordering, truncated UBO reject, `INT32_MAX` & index-vs-`vcount` bounds, partial DSL/layout rollback, Wayland NULL checks + xdg-shell `destroy`, `vkFreeCommandBuffers` leak, swapchain return checks, UTF-8 title truncation).
  - Textures/mipmaps, `1024×1024` `D32_SFLOAT` PCF shadows, scissored sprites, HDR16F (`R16G16B16A16_SFLOAT` w/ RGBA8 fallback) Bloom/FXAA/AgX, R8 glyph SDF UI, hardware instancing, 4-bone GPU skinning, compute particles, compute frustum culling, and live `compile_wgsl_to_spirv` execution verified on `AMD Radeon RX 9060 XT (RADV GFX1200)` (`16304 MiB VRAM`, Vulkan API `1.4.363`).
- **WebAssembly WebGPU + WebGL2 backend (`crates/vogelleiche_web`, `examples/web_demos`, `web/`)**:
  - Zero-alloc `GpuStream`, procedural texture/atlas mipmaps, `1024×1024` `depth32float` PCF shadows, HDR16F Bloom/FXAA/ACES-AgX toggles, hardware instancing, WebGPU `@compute` particles, GPU font atlas, and status-pill overlap fix.
  - Rebuilt `web/dist/vogelleiche_demos.wasm` (`137,217` bytes / `134.0 KB`, 0 imports).
- **SDK & examples**:
  - Added pure-Blood `Game.build_gpu_frame_packet` to `crates/vogelleiche` (kept `caps: [.Stdio]`).
  - Added `examples/gpu_showcase` (`--gpu`, `--hdr`, `--p34`, `--compute`, `--window` at `314` avg FPS on RX 9060 XT, `--cpu`).
  - Upgraded `pbr_3d_scene`, `space_arcade` (scissored sprite atlas), and `blood_arena` (`305` avg FPS live Vulkan 3D window) with `--gpu`, `--window`, and `--cpu`.
- **Verified workspace gate**: `73` library packages (`72/73` `caps: []`), `8` examples, `648` `.blood` files (`171,286` LOC), `168` `.wesl` shaders (`28,346` lines), `6,797` C11 lines, `0` `std.Unsafe` code references, `623/623` tests passing (`blood test --all-reaching`), `blood check` ok, `blood lint` exit 0 (0 warnings).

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
