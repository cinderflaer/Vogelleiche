# Vogelleiche GPU Roadmap

> **Goal:** Expand Vogelleiche's hardware-accelerated 2D/3D GPU rendering stack while keeping core pure-Blood library crates `caps: []` with zero `std.Unsafe` and isolating platform FFI inside dedicated backend crates.

---

## Phase 1 — Textures, Shadows & PBR Materials

**Goal:** Move from untextured vertex-colored geometry to textured 2D/3D game scenes with real-time shadows.

- [ ] **GPU Textures & Samplers (`VkImage` / `GPUTexture`):** Upload `vogelleiche_image.Image` via staging buffers, generate mipmaps, bind `VkSampler` (nearest/linear/anisotropic) and descriptor sets.
- [ ] **PBR Material Maps (`vogelleiche_pbr`, `vogelleiche_gltf`):** Albedo, normal, metallic-roughness, ambient occlusion, and emissive texture bindings for `StandardMaterial` and glTF 2.0/GLB imports.
- [ ] **2D Sprite Atlases & Tilemaps on GPU (`vogelleiche_sprite_render`, `vogelleiche_tilemap`):** Batched textured quads with alpha blending and UV atlas regions.
- [ ] **Real-Time Shadow Mapping:** Depth-only light-space pass (`D32_SFLOAT` shadow map), PCF soft shadow sampling in the PBR fragment shader, and optional Cascaded Shadow Maps (CSM) for directional lights.

**Exit Criteria:** Textured glTF 2.0 models cast real-time shadows on both Vulkan and WebGPU; 2D sprites render from texture atlases with proper alpha blending.

---

## Phase 2 — GPU UI, Crisp Text & Post-Processing

**Goal:** Production-ready in-game HUDs and modern HDR image quality.

- [ ] **HDR Pipeline & RenderGraph Execution:** `RGBA16F` offscreen color target and real GPU pass execution driven by `vogelleiche_render.RenderGraph`.
- [ ] **Post-Processing & Anti-Aliasing (`vogelleiche_post_process`, `vogelleiche_anti_alias`):** 4x MSAA resolve, multi-mip Bloom (downsample/upsample chain), FXAA/SMAA, SSAO, motion blur, and ACES/AgX tonemapping.
- [ ] **GPU UI Rendering (`vogelleiche_ui_render`):** Connect `UiBatcher` to GPU scissor/clip rects (`vkCmdSetScissor`), 9-slice panels, rounded rects, box shadows, and gradients.
- [ ] **GPU Font Atlas (`vogelleiche_text`):** Dynamic TrueType (`.ttf`) glyph atlas uploaded as an `R8`/`RGBA8` GPU texture, replacing the 5×7 bitmap pixel font for HUDs.

**Exit Criteria:** Crisp TTF HUDs, HDR bloom, and MSAA/FXAA run smoothly at >=60 FPS in native windows and in the browser.

---

## Phase 3 — Shader Toolchain, Instancing & Compute-Driven Rendering

**Goal:** Scale to high scene complexity, skeletal animation, and execute all 168 bundled `.wesl` shaders on real GPUs.

- [ ] **WESL/WGSL → SPIR-V Compiler / Bridge (`vogelleiche_shader`):** Compile the 168 existing `.wesl` shaders across `crates/*/shaders/` directly to SPIR-V for Vulkan (with hot-reload support).
- [ ] **Hardware Instancing & Indirect Draw:** Per-instance buffers (`vertex_buffers[1]`) and `vkCmdDrawIndexedIndirect` for foliage, crowds, and chunked terrain (`vogelleiche_terrain`).
- [ ] **GPU Skinning & Morph Targets (`vogelleiche_animation`, `vogelleiche_gltf`):** Upload bone matrices via storage buffers (SSBO) for hardware vertex skinning.
- [ ] **Compute Particles & Frustum Culling (`vogelleiche_particles`):** Run particle simulation and GPU frustum/occlusion culling in compute shaders (`vkCmdDispatch`).
- [ ] **Clustered Lighting & Solari GI (`vogelleiche_light`, `vogelleiche_solari`):** Move clustered forward light grid assignment and Solari ReSTIR passes onto GPU compute.

**Exit Criteria:** 10k+ instanced meshes, skinned animated characters, and GPU-simulated particles sustain stable frame times.

---

## Phase 4 — Multi-Platform Backends, Validation & CI Hardening

**Goal:** Cross-platform native GPU support and automated regression gates.

- [ ] **Vulkan Validation & SPIR-V Gate:** Optional `VK_LAYER_KHRONOS_validation` test mode (zero validation errors) plus automated `spirv-val` verification across all emitted SPIR-V binaries.
- [ ] **Windows Native Backend:** `LoadLibraryA("vulkan-1.dll")`, `VK_KHR_win32_surface`, and Win32 window/event loop integration.
- [ ] **macOS Native Backend:** Metal backend (or MoltenVK) with Cocoa surface integration.
- [ ] **Android Native Backend (`vogelleiche_android`):** `VK_KHR_android_surface` and `ANativeWindow` lifecycle integration.
- [ ] **CI & GPU Benchmarks:** GitHub Actions workflow running headless Vulkan tests on Mesa `llvmpipe`, headless browser smoke tests for WebGPU/WebGL2, and reproducible GPU-vs-CPU frame-time benchmarks.

---

## Good Starting Tracks for Contributors

| Track | Scope | Focus |
| :--- | :--- | :--- |
| **Track A — Textures & Shadows** | Phase 1 (`VkImage`/`GPUTexture`, samplers, shadow map pass) | High visual impact for both 3D PBR and 2D sprites. |
| **Track B — Validation & CI** | Phase 4 (`VK_LAYER_KHRONOS_validation`, `spirv-val` test, GitHub Actions `llvmpipe` + WebGL2 CI) | Independent quality gate and regression coverage. |
| **Track C — Platform Surfaces** | Phase 4 (Windows `VK_KHR_win32_surface` or macOS Metal/MoltenVK) | Isolated per-OS window/surface support. |

See [`docs/README.md`](README.md) and [`CONTRIBUTING.md`](../CONTRIBUTING.md) for workspace setup and the verification gate (`blood test --all-reaching && blood check && blood lint`).
