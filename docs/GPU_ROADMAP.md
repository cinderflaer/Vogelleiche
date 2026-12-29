# Vogelleiche GPU Roadmap

> **Goal:** Expand Vogelleiche's hardware-accelerated 2D/3D GPU rendering stack while keeping core pure-Blood library crates `caps: []` with zero `std.Unsafe` and isolating platform FFI inside dedicated backend crates.

---

## Phase 1 — Textures, Shadows & PBR Materials

**Goal:** Move from untextured vertex-colored geometry to textured 2D/3D game scenes with real-time shadows.

- [x] **GPU Textures & Samplers (`VkImage` / `GPUTexture` / `WebGLTexture`):** Staging upload, `vkCmdBlitImage` / box-filter mipmaps, samplers, and descriptor sets verified on RX 9060 XT (Vulkan) and WebGL2 (with WebGPU mock tests).
- [x] **PBR Material Maps (`vogelleiche_pbr`, `vogelleiche_gltf`):** Full 5-map PBR (albedo, normal, metallic-roughness, AO, emissive) bound and verified on RX 9060 XT (`pbr_3d_full_{vert,frag}_spv`) and WebGPU/WebGL2; pure-Blood `glb_to_gpu_scene` / `gltf_json_to_gpu_scene` extract meshes, embedded PNG/BMP/PPM textures, skin joints, and morph targets (`caps: []`, 0 `std.Unsafe`).
- [x] **2D Sprite Atlases & Tilemap Batching (`vogelleiche_render`, `vogelleiche_tilemap`, `vogelleiche_gpu_vulkan`, `web/`):** Batched textured quads with alpha blending, UV atlas regions, per-draw `vkCmdSetScissor`, pure-Blood `tilemap_to_gpu_sprites`, and browser instanced tilemap rendering.
- [x] **Real-Time Shadow Mapping & 3-Cascade CSM:** `1024×1024` `D32_SFLOAT` light-space depth pass + **3-cascade CSM horizontal shadow atlas** (`GpuCsmUniforms` 224B, 3×3 PCF) verified live on RX 9060 XT and WebGL2/WebGPU mock.

---

## Phase 2 — GPU UI, Crisp Text & Post-Processing

**Goal:** Production-ready in-game HUDs and modern HDR image quality.

- [x] **HDR Pipeline & Generic `RenderGraph` Execution:** `R16G16B16A16_SFLOAT` (`Rgba16Float`, with `RGBA8` fallback) offscreen target and `RenderGraph.compile_gpu_plan()` → `execute_render_graph` topological pass execution verified live on RX 9060 XT.
- [x] **Post-Processing & Anti-Aliasing (`vogelleiche_post_process`, `vogelleiche_anti_alias`):** 4× MSAA (`VK_SAMPLE_COUNT_4_BIT` / WebGPU `sampleCount: 4` / WebGL2 `renderbufferStorageMultisample`) resolve into HDR16F, SSAO, Motion Blur, Bloom H/V blur, FXAA, SMAA edge-detection, vignette, chromatic aberration (web), and ACES/AgX tonemapping verified on RX 9060 XT and WebKitWebDriver (WebGL2).
- [x] **GPU UI Rendering (`vogelleiche_ui_render`):** `GpuUiRichQuad` (128B) + `ui_rich_{vert,frag}_spv` + pure-Blood `ui_batcher_to_gpu_quads` supporting 9-slice, rounded-rect SDF, box-shadow, linear gradient, and `vkCmdSetScissor` verified live on RX 9060 XT and browser demos.
- [x] **Dynamic GPU Font Atlas (`vogelleiche_text`):** Pure-Blood `pack_ttf_glyph_atlas` / `pack_ttf_string_atlas` / `pack_ttf_ascii_atlas` rasterizing TrueType (`.ttf`) glyphs into shelf-packed `R8Unorm`/`Rgba8UnormSrgb` `GpuGlyphAtlasBridge` atlases + Vulkan upload & browser SDF font atlas verified.

---

## Phase 3 — Shader Toolchain, Instancing & Compute-Driven Rendering

**Goal:** Scale to high scene complexity, skeletal animation, and execute bundled `.wesl` shaders on real GPUs.

- [~] **WESL/WGSL → SPIR-V Compiler (`vogelleiche_shader`):** Pure-Blood `compile_wgsl_to_spirv` / `compile_wgsl_with_preprocessor` expanded with `for`, `switch`, `var<private>`, `mat3x3`, `textureSample`, and `#import` (`35/35` `spirv-val`-valid modules), plus atomic Vulkan `reload_shader_spv` (15 slots) and a 168-`.wesl` corpus scan test (`preprocessed_ok >= 100`, `tokenized_ok >= 10`, `with_entry >= 40`). **Remaining:** full end-to-end SPIR-V compilation of all `168` bundled `.wesl` shaders.
- [x] **Hardware Instancing, Indirect Draw & Terrain Streaming (`vogelleiche_terrain`):** `GpuInstanceData` (80B), `compute_indirect_cull_spv` → `vkCmdDrawIndexedIndirect` with `COMPUTE -> DRAW_INDIRECT` barrier, and pure-Blood `terrain_chunks_to_gpu` (LOD meshes + `GpuCullSphere` + `GpuDrawIndexedIndirectCmd`) verified live on RX 9060 XT (`gpu_showcase --r2`).
- [x] **GPU Skinning, Morph Targets & Animation Bridge (`vogelleiche_animation`, `vogelleiche_gltf`):** 4-bone LBS skinning + 4 morph-target delta blends (`pbr_3d_skinned_morph_vert_spv`), plus pure-Blood `pose_to_gpu_bone_palette` / `absm_to_gpu_bone_palette` / `blendspace_to_gpu_bone_palette` verified live on RX 9060 XT.
- [x] **Compute Particles & Frustum Culling (`vogelleiche_particles`):** `compute_particles_spv` (`256` particles / `4` workgroups), `compute_frustum_cull_spv` (`128` spheres → `64` visible / `64` culled), `compute_indirect_cull_spv`, and WebGPU `@compute` particle pass verified on RX 9060 XT / WebGPU mock.
- [x] **Clustered Lighting & Solari ReSTIR GI (`vogelleiche_light`, `vogelleiche_solari`):** Live `compute_cluster_lights_spv` (`masks=[1,2]`) and `compute_solari_restir_spv` (candidate RIS + temporal/spatial reuse returning `GpuSolariReservoir` `48B`) dispatched and numerically asserted live on RX 9060 XT (`gpu_showcase --r2`).

---

## Phase 4 — Multi-Platform Backends, Validation & CI Hardening

**Goal:** Cross-platform native GPU support and automated regression gates.

- [x] **Vulkan Validation & SPIR-V Gate:** `VK_LAYER_KHRONOS_validation` `1.4.341.0` run via `vsection` (`VL_VK_REQUIRE_VALIDATION=1` on headless `llvmpipe`): **19/19 pass, 0 validation errors** (caught & fixed 3 real VUIDs during bring-up). `35/35` emitted SPIR-V 1.3 modules validated via `spirv-val --target-env vulkan1.2` (`scripts/verify-spirv.sh`).
- [ ] **Windows Native Backend:** `#ifdef _WIN32` loader/surface hooks in `vl_vulkan.c` (compile-only, **untested on Windows**).
- [ ] **macOS Native Backend:** `#ifdef __APPLE__` MoltenVK/Metal surface hooks in `vl_vulkan.c` (compile-only, **untested on macOS**).
- [ ] **Android Native Backend (`vogelleiche_android`):** `#ifdef __ANDROID__` surface hooks in `vl_vulkan.c` (compile-only, **untested on Android**).
- [x] **CI & GPU Benchmarks:** `.github/workflows/gpu-ci.yml` live and green on GitHub Actions (`native-vulkan-and-spirv` on Mesa `llvmpipe` + `spirv-val`, `webgpu-wasm` build + `node --check`), plus automated reproducible RX 9060 XT vs `FrameRenderer` CPU benchmark (`examples/gpu_bench` + `scripts/bench-gpu-vs-cpu.sh` + [`docs/GPU_BENCHMARK.md`](GPU_BENCHMARK.md)).

---

## Legend

- `[x]` Implemented and verified end-to-end on target hardware/runtime.
- `[~]` Core slice implemented and verified; specific sub-items remain open.
- `[ ]` Not yet runtime-tested or not yet implemented.

See [`docs/README.md`](README.md), [`docs/GPU_BENCHMARK.md`](GPU_BENCHMARK.md), and [`CONTRIBUTING.md`](../CONTRIBUTING.md) for workspace setup and the verification gate (`blood test --all-reaching && blood check && blood lint`).
