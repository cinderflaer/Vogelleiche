# Vogelleiche GPU Roadmap

> **Goal:** Expand Vogelleiche's hardware-accelerated 2D/3D GPU rendering stack while keeping core pure-Blood library crates `caps: []` with zero `std.Unsafe` and isolating platform FFI inside dedicated backend crates.

---

## Phase 1 — Textures, Shadows & PBR Materials

**Goal:** Move from untextured vertex-colored geometry to textured 2D/3D game scenes with real-time shadows.

- [x] **GPU Textures & Samplers (`VkImage` / `GPUTexture` / `WebGLTexture`):** Staging upload, `vkCmdBlitImage` / box-filter mipmaps, samplers, and descriptor sets implemented and verified on RX 9060 XT (Vulkan) and WebGL2 (with WebGPU mock tests).
- [~] **PBR Material Maps (`vogelleiche_pbr`, `vogelleiche_gltf`):** Procedural albedo + metallic-roughness maps implemented and bound on Vulkan & WebGPU/WebGL2 (`GpuMaterialMaps` 32B); **remaining:** normal maps, AO, emissive maps, and automatic glTF 2.0/GLB texture import wiring.
- [x] **2D Sprite Atlases on GPU (`vogelleiche_render`, `vogelleiche_gpu_vulkan`, `web/`):** Batched textured quads with alpha blending, UV atlas regions, and per-draw `vkCmdSetScissor`. *(Full `vogelleiche_tilemap` GPU batching remains.)*
- [~] **Real-Time Shadow Mapping:** `1024×1024` `D32_SFLOAT` light-space depth pass + 3×3 PCF soft shadow sampling verified on RX 9060 XT and WebGL2; **remaining:** Cascaded Shadow Maps (CSM) for large directional scenes.

---

## Phase 2 — GPU UI, Crisp Text & Post-Processing

**Goal:** Production-ready in-game HUDs and modern HDR image quality.

- [~] **HDR Pipeline & RenderGraph Execution:** `R16G16B16A16_SFLOAT` (`Rgba16Float`, with `RGBA8` fallback) offscreen render target verified on RX 9060 XT and WebGL2; `GpuRenderGraphPlan` data model added; **remaining:** full generic DAG execution driven directly by `vogelleiche_render.RenderGraph`.
- [~] **Post-Processing & Anti-Aliasing (`vogelleiche_post_process`, `vogelleiche_anti_alias`):** Bloom extract + separable H/V blur, FXAA, vignette, chromatic aberration (web), and ACES/AgX tonemapping implemented & verified; **remaining:** 4x MSAA resolve, SMAA, SSAO, and motion blur.
- [~] **GPU UI Rendering (`vogelleiche_ui_render`):** Scissored UI quads (`vkCmdSetScissor`) and `ui_sdf_{vert,frag}` shaders verified on RX 9060 XT; **remaining:** full `UiBatcher` 9-slice, rounded-rect, box-shadow, and gradient wiring.
- [~] **GPU Font Atlas (`vogelleiche_text`):** `GpuGlyphAtlasBridge` (`R8Unorm` expanded to RGBA8 on Vulkan) and 512×8 GPU bitmap font atlas (web) verified; **remaining:** dynamic TrueType (`.ttf`) runtime glyph packing into the GPU atlas.

---

## Phase 3 — Shader Toolchain, Instancing & Compute-Driven Rendering

**Goal:** Scale to high scene complexity, skeletal animation, and execute bundled `.wesl` shaders on real GPUs.

- [~] **WESL/WGSL → SPIR-V Compiler (`vogelleiche_shader`):** Pure-Blood `compile_wgsl_to_spirv` / `compile_wgsl_with_defs` implemented and verified executing live on RX 9060 XT (compute + 24 `spirv-val`-verified modules from `feat/gpu-p5-ci-shaders`); **remaining:** full coverage & hot-reload compilation of all `168` bundled `.wesl` shaders.
- [~] **Hardware Instancing & Indirect Draw:** `GpuInstanceData` (80B) instancing verified on RX 9060 XT (`64` cubes in `1` draw call), WebGL2 (`drawElementsInstanced`), and WebGPU mock (`stepMode: "instance"`); **remaining:** `vkCmdDrawIndexedIndirect` and `vogelleiche_terrain` GPU chunk streaming.
- [~] **GPU Skinning & Morph Targets (`vogelleiche_animation`, `vogelleiche_gltf`):** 4-bone LBS skinning (`GpuSkinVertex3d` + `GpuBonePalette` SSBO `0:1`) verified on RX 9060 XT; **remaining:** morph targets and automatic glTF/ABSM animation binding.
- [x] **Compute Particles & Frustum Culling (`vogelleiche_particles`):** `compute_particles_spv` (`256` particles / `4` workgroups), `compute_frustum_cull_spv` (`128` spheres → `64` visible / `64` culled), and WebGPU `@compute` particle pass implemented & verified on RX 9060 XT / WebGPU mock.
- [~] **Clustered Lighting & Solari GI (`vogelleiche_light`, `vogelleiche_solari`):** `compute_cluster_lights_spv` SPIR-V module emitted (`spirv-val` valid on `feat/gpu-p5-ci-shaders`); **remaining:** live clustered forward light-grid dispatch integration and GPU Solari ReSTIR GI passes.

---

## Phase 4 — Multi-Platform Backends, Validation & CI Hardening

**Goal:** Cross-platform native GPU support and automated regression gates.

- [~] **Vulkan Validation & SPIR-V Gate:** `scripts/verify-spirv.sh` and optional `VK_LAYER_KHRONOS_validation` test mode (`create_with_validation`) added; `24/24` SPIR-V modules validated externally via `spirv-val` in `vsection`. **Remaining:** host/CI installation of `VK_LAYER_KHRONOS_validation` (not installed on test host, fell back cleanly with 0 errors) and running `verify-spirv.sh` in CI.
- [ ] **Windows Native Backend:** `#ifdef _WIN32` loader/surface hooks added in `vl_vulkan.c` (compile-only, **untested on Windows**).
- [ ] **macOS Native Backend:** `#ifdef __APPLE__` MoltenVK/Metal surface hooks added in `vl_vulkan.c` (compile-only, **untested on macOS**).
- [ ] **Android Native Backend (`vogelleiche_android`):** `#ifdef __ANDROID__` surface hooks added in `vl_vulkan.c` (compile-only, **untested on Android**).
- [~] **CI & GPU Benchmarks:** `.github/workflows/gpu-ci.yml` added (Blood `v0.0.26` check/lint/test on Mesa `llvmpipe` + `spirv-val` + WASM build + `node --check`); **remaining:** first live GitHub Actions green run and automated GPU-vs-CPU benchmark tracking.

---

## Legend

- `[x]` Implemented and verified end-to-end on target hardware/runtime.
- `[~]` Core slice implemented and verified; specific sub-items remain open.
- `[ ]` Not yet runtime-tested or not yet implemented.

See [`docs/README.md`](README.md) and [`CONTRIBUTING.md`](../CONTRIBUTING.md) for workspace setup and the verification gate (`blood test --all-reaching && blood check && blood lint`).
