<p align="center">
  <img src="docs/assets/vogelleiche-header.svg" alt="Vogelleiche" width="100%">
</p>

<p align="center">
  <a href="https://cinderflaer.github.io/Vogelleiche/"><img src="https://img.shields.io/badge/Live%20WASM32%20Demos-Play%20in%20Browser-e51e3b?style=flat-square" alt="Play Live WASM32 Demos in Browser"></a>
  <a href="/workspace.blood"><img src="https://img.shields.io/badge/Blood-v0.0.30-18181b?style=flat-square" alt="Blood v0.0.30"></a>
  <!-- BLOOD-STATS:START -->
  <a href="#engine-packages"><img src="https://img.shields.io/badge/Packages-73%20lib%20%2B%209%20examples-18181b?style=flat-square" alt="73 Library Packages + 9 Examples"></a>
  <a href="#quick-start"><img src="https://img.shields.io/badge/Tests-740%2F740-2f855a?style=flat-square" alt="740/740 Tests Passing"></a>
  <!-- BLOOD-STATS:END -->
  <a href="/LICENSE"><img src="https://img.shields.io/badge/License-MIT-18181b?style=flat-square" alt="MIT License"></a>
</p>

<p align="center">
  <a href="https://cinderflaer.github.io/Vogelleiche/"><strong>Live Browser Demos</strong></a> ·
  <a href="#write-a-game-in-blood">Write a Game</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="#examples">Examples</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#engine-packages">Packages</a> ·
  <a href="/CONTRIBUTING.md">Contributing</a> ·
  <a href="/CHANGELOG.md">Changelog</a> ·
  <a href="/docs/README.md">Docs</a>
</p>

**Vogelleiche** is a code-first, data-driven game engine and ECS library written in Pure Blood `v0.0.30` with hardware-accelerated **Vulkan 1.2+** (native Linux) and **WebGPU / WebGL2** (browser WASM32) rendering & compute support. Zero Rust/Cargo toolchain, zero UI editor, and zero `std.Unsafe` across all `.blood` files; native GPU/windowing/audio FFI is isolated inside `vogelleiche_gpu_vulkan` and `vogelleiche_audio_native`.

Play the three Pure-Blood WebAssembly (`wasm32`, 640×360, `160.7 KB` / `164,521` bytes) demos live in your browser at **[cinderflaer.github.io/Vogelleiche](https://cinderflaer.github.io/Vogelleiche/)**: **Blood Arena**, **Space Arcade**, and **PBR 3D Orbit** — backed by WebGPU (WGSL 5-map PBR + 3-cascade CSM + 4× MSAA resolve + SSAO + motion blur + SMAA/FXAA + rich SDF UI + instanced terrain/tilemaps) with automatic WebGL2 (GLSL ES 3.00) and CPU Canvas fallbacks.

### What Ships in the Workspace

- **77 library packages and 6 examples**: `778` `.blood` files (`218,868` LOC), `168` `.wesl` shaders, and `23,329` C11 lines in `crates/vogelleiche_gpu_vulkan/csrc/` + `crates/vogelleiche_audio_native/csrc/`, pinned to Blood `v0.0.30`.
- **Hardware GPU rendering & compute**: Pure-Blood SPIR-V 1.3 binary emitter & expanded WGSL/WESL→SPIR-V compiler (`vogelleiche_shader`: `36/36` modules verified via external `spirv-val --target-env vulkan1.2`), backend-neutral GPU contracts (`vogelleiche_render`), 6 pure-Blood engine GPU bridges (`gltf`, `tilemap`, `terrain`, `text`, `ui_render`, `animation`), native Linux Vulkan 1.2+ backend (`vogelleiche_gpu_vulkan`: 5-map PBR, 3-cascade CSM, 4× MSAA resolve→HDR16F, SSAO, Motion Blur, Bloom, `composite_hdr_r2`, SMAA, generic `execute_render_graph`, atomic shader hot-reload, Rich UI w/ 9-slice UV remap + dynamic TTF glyph atlas, `vkCmdDrawIndexedIndirect` + indirect cull, morph+4-bone skinning, clustered lights, Solari ReSTIR GI), and browser WebGPU + WebGL2 (`vogelleiche_web` + `web/vogelleiche_gpu.js`). Verified live on `AMD Radeon RX 9060 XT (RADV GFX1200)` (`16304 MiB VRAM`, Vulkan API `1.4.363`, `20/20` tests) and under **`VK_LAYER_KHRONOS_validation` `1.4.341.0`** (`20/20` pass, `0` errors on headless `llvmpipe`).
- **Zero-unsafe typed ECS**: Generational `TypedStore<T>`, `TypedWorld`, `query1..3`, `BlobVec` over linear `OwningPtr`, `Observer` bubbling via `ChildOf`, `ComponentHooks`, and `ParallelScheduleExecutor`.
- **Simulation, world & audio subsystems**: 2D/3D rigid-body physics + joints/ragdolls (`vogelleiche_physics`), QuadTree/Octree/BVH (`vogelleiche_spatial`), A*/NavMesh/BehaviorTree (`vogelleiche_ai`), GPU-ready particles (`vogelleiche_particles`), WFC/autotile tilemaps (`vogelleiche_tilemap`), chunked LOD terrain + erosion (`vogelleiche_terrain`), OBB decals (`vogelleiche_decal`), CPU lightmap baker (`vogelleiche_lightmap`), audio DSP/Freeverb/HRTF/bus graph, and ABSM/BlendSpace animation.
- **Native codecs and OS drivers**: Pure-Blood PNG (zlib/DEFLATE), TrueType (`.ttf`) glyph rasterizer, glTF 2.0/GLB, RON, WAV/PipeWire audio, Linux `evdev` gamepads, Wayland/X11 clipboard, and a live TCP VRP server.
- **Modular library boundary**: `72` of `73` library packages declare `caps: []` (only the top-level `vogelleiche` SDK requests `.Stdio`). All `645` tests pass under `blood test --all-reaching`, alongside `blood check`, `blood lint` (0 warnings), green GitHub Actions GPU CI, and the `160.7 KB` WASM32 bundle build.

---

## Write a Game in Blood

Use the root [`workspace.blood`](/workspace.blood) and the top-level [`vogelleiche`](/crates/vogelleiche/README.md) SDK:

```blood
namespace my_game

pub fn main() -> u8 {
    let game = vogelleiche.Game.new("Hello Vogelleiche")
        .with_resolution(96, 48)
        .with_clear_color(vogelleiche_color.Color.srgb(0.03, 0.05, 0.10))

    let _ = game.transition_state("Playing")
    let player = game.spawn_sprite(
        "player", 10.0, 24.0, 8.0, 6.0,
        vogelleiche_color.Color.srgb(0.25, 0.92, 0.85),
    )
    game.sprites[player].velocity = vogelleiche_math.Vec2.new(28.0, 0.0)

    for _ in 0..12 {
        let _ = game.step(1.0 / 60.0)
    }

    game.renderer.draw_text(4, 2, "HELLO BLOOD", 1, vogelleiche_color.Color.WHITE)
    let frame = game.renderer.to_ansi_truecolor(48, 12)
    provide { std.sys.Host } {
        let _ = game.renderer.save_png("frame.png") catch { _ => {} }
        let _ = std.sys.Stdio.write_out(std.bytes.of_str("${frame}\n").view_of()) catch { _ => {} }
    }
    0
}
```

---

## Quick Start

Requires **Blood `v0.0.30`** and **Clang 16+**. Run every command from the repository root:

```sh
git clone https://github.com/cinderflaer/Vogelleiche.git
cd Vogelleiche

# Run all 645 unit and integration tests across all 82 workspace packages
blood test --all-reaching

# Type-check, ownership-check, and lint the workspace
blood check && blood lint

# Build the WebAssembly demos (160.7 KB, 640x360) and open them locally
./scripts/build-web.sh && python3 -m http.server 8080 --directory web

# Build and run the Vulkan hardware GPU showcase (R2 5-map PBR+CSM+MSAA4+SSAO+MBlur+SMAA+RichUI + indirect/cluster/ReSTIR + compute + window)
blood build --release gpu_showcase.main -o /tmp/vl_gpu_showcase
/tmp/vl_gpu_showcase --gpu --r2 --p34 --compute --save /tmp/gpu_showcase_r2.png
/tmp/vl_gpu_showcase --window

# Run the reproducible RX 9060 XT vs CPU FrameRenderer benchmark
./scripts/bench-gpu-vs-cpu.sh docs/GPU_BENCHMARK.md

# Build and run native release examples (--gpu, --window, or --cpu fallback)
blood build --release blood_arena.main -o /tmp/blood_arena && /tmp/blood_arena --soak 600 --gpu --save /tmp/blood_arena_gpu.png
blood build --release space_arcade.main -o /tmp/space_arcade && /tmp/space_arcade --gpu --save /tmp/space_arcade.png
blood build --release pbr_3d_scene.main -o /tmp/pbr_3d_scene && /tmp/pbr_3d_scene --gpu --save /tmp/pbr_3d.png
blood build --release hello_game.main -o /tmp/hello_game && /tmp/hello_game --ansi
blood run physics_sandbox.main
```

---

## Examples

All **9** runnable examples live under [`/examples`](/examples):

| Example | Target | Files | LOC | Tests | Description |
| :--- | :--- | ---: | ---: | ---: | :--- |
| [`gpu_showcase`](/examples/gpu_showcase/README.md) | `gpu_showcase.main` | 2 | 1,087 | 3 | Hardware Vulkan 1.2+ showcase: `--r2` 5-map PBR+CSM3+MSAA4+SSAO+MBlur+SMAA+RichUI, indirect terrain cull, clustered lights, Solari ReSTIR, instancing, compute particles & culling, live WGSL→SPIR-V, `--window` |
| [`gpu_bench`](/examples/gpu_bench/src/main.blood) | `gpu_bench.main` | 2 | 268 | 1 | Automated RX 9060 XT Vulkan vs `FrameRenderer` CPU benchmark across resolution/triangle tiers (`scripts/bench-gpu-vs-cpu.sh`, results in [`docs/GPU_BENCHMARK.md`](/docs/GPU_BENCHMARK.md)) |
| [`hello_game`](/examples/hello_game/README.md) | `hello_game.main` | 2 | 158 | 1 | Minimal Blood game loop: `Game.new`, state transition, 2D sprite motion, pixel-font HUD, `--ansi` TrueColor and `--save` PNG/BMP/PPM |
| [`space_arcade`](/examples/space_arcade/README.md) | `space_arcade.main` | 2 | 651 | 1 | 2D arcade game with `--gpu`/`--window`/`--cpu`, scissored sprite atlas, ship controls, lasers, alien wave, `Aabb2d` collisions, WAV synth SFX |
| [`pbr_3d_scene`](/examples/pbr_3d_scene/README.md) | `pbr_3d_scene.main` | 2 | 564 | 1 | 3D PBR scene with `--gpu`/`--window`/`--cpu`, textured PBR + PCF shadows, `Game.build_gpu_frame_packet`, clustered lighting, Solari ReSTIR, GLB round-trip |
| [`web_demos`](/examples/web_demos/README.md) | `wasm32 cdylib` (`160.7 KB`) | 7 | 4,201 | 8 | Browser bundle: WebGPU/WebGL2 with 5-map PBR, 3-cascade CSM, 4× MSAA resolve, SSAO, motion blur, SMAA/FXAA, rich SDF UI, SDF font atlas & instanced terrain/tilemaps |
| [`blood_arena`](/examples/blood_arena/README.md) | `blood_arena.main` | 4 | 3,564 | 3 | First-person retro shooter: `--gpu`/`--window` 3D PBR renderer + 256×144 DDA `--cpu` raycaster, movement tech, AI bots, particles, decals, audio DSP, VRP |
| [`physics_sandbox`](/examples/physics_sandbox/src/main.blood) | `physics_sandbox.main` | 2 | 230 | 1 | 3D physics showcase: stacked rigid-body boxes, revolute pendulum, raycast impulse shot, humanoid ragdoll drop, `FrameRenderer` ASCII/ANSI output |
| [`ecs_remote_ron`](/examples/ecs_remote_ron/README.md) | `ecs_remote_ron.main` | 2 | 197 | 1 | Headless tooling: ECS `World`, `Reflect`/`Reflect2`, VRP JSON-RPC 2.0 mutations, pretty RON round-trip, and `CiTestingRunner` |

*(File counts in this table reflect `src/*.blood` files; `examples/` contains `31` `.blood` files totaling `10,311` LOC including `package.blood` manifests.)*

---

## Architecture

<p align="center">
  <img src="docs/assets/vogelleiche-architecture.svg" alt="Vogelleiche engine architecture" width="100%">
</p>

All `77` engine packages live under [`/crates/`](/crates) and share [`/workspace.blood`](/workspace.blood) pinned to `toolchain: "0.0.30"`. `76` library packages declare `caps: []` (only top-level `vogelleiche` requests `.Stdio`); native Vulkan GPU/windowing and audio FFI are isolated inside `crates/vogelleiche_gpu_vulkan` and `crates/vogelleiche_audio_native` (`74` library packages have both `caps: []` and zero FFI).

---

## Engine Packages

All **73** engine library packages on `feat/gpu-support`:

| Layer | Package | Files | LOC | Tests | `.wesl` | Responsibilities |
| :--- | :--- | ---: | ---: | ---: | ---: | :--- |
| **0–1 · Foundation** | [`vogelleiche_android`](/crates/vogelleiche_android/README.md) | 2 | 27 | 1 | — | Android platform target probe and `AndroidAppHandle` |
| **0–1 · Foundation** | [`vogelleiche_annotations`](/crates/vogelleiche_annotations/README.md) | 3 | 168 | 3 | — | Standard reflection metadata (`ValueRange`, `Step`, `Precision`, `Unit`, `ReadOnly`, `Tooltip`, `DisplayName`, `SerializedAs`) |
| **0–1 · Foundation** | [`vogelleiche_bsn`](/crates/vogelleiche_bsn/README.md) | 8 | 1,448 | 6 | — | Zero-dependency BSN scene lexer, span tracker, AST, `ParseStream`, and recursive-descent parser |
| **0–1 · Foundation** | [`vogelleiche_fuzzy`](/crates/vogelleiche_fuzzy/README.md) | 3 | 872 | 20 | — | DP subsequence fuzzy matcher, Unicode case folding (incl. final sigma), ranking, and highlight `segments` |
| **0–1 · Foundation** | [`vogelleiche_platform`](/crates/vogelleiche_platform/README.md) | 11 | 1,530 | 22 | — | `Instant`/`Duration`, `FixedState`/FNV hashing, `HashMap`/`HashSet`/`AlignedVec`/`TypeId`, `OnceCell`/`Atomic*`/`MutexBox`, XDG `dirs` |
| **0–1 · Foundation** | [`vogelleiche_ptr`](/crates/vogelleiche_ptr/README.md) | 3 | 1,232 | 8 | — | Bounds- and alignment-checked `Ptr`/`PtrMut`, linear `OwningPtr`/`MovingPtr<T>`, `ThinSlicePtr<T>`, alignment math |
| **0–1 · Foundation** | [`vogelleiche_tasks`](/crates/vogelleiche_tasks/README.md) | 7 | 1,085 | 14 | — | `Task<T>`, `TaskPool`, thread assignment policy, `Compute`/`AsyncCompute`/`IoTaskPool`, `par_chunk_map`, `TaskScope` |
| **0–1 · Foundation** | [`vogelleiche_utils`](/crates/vogelleiche_utils/README.md) | 11 | 1,315 | 11 | — | `MemorySize`, `BloomFilter`, `Parallel<T>`, linear `BufferedChannel<T>`, `DebugName`/`ShortName`, `OnceFlag`, `AtomicId`, `PreHashMap` |
| **2 · Math & Color** | [`vogelleiche_math`](/crates/vogelleiche_math/README.md) | 16 | 4,732 | 15 | — | `Vec2/3/4`, `IVec`/`UVec`/`BVec`, `Mat2/3/4`, `Quat`, `Affine2/3A`, `Rot2`, `Dir2/3`, `Isometry2d/3d`, `Rect`/`IRect`/`URect`, `Compass`, `AspectRatio`, `FloatOrd` |
| **2 · Math & Color** | [`vogelleiche_curve`](/crates/vogelleiche_curve/README.md) | 8 | 1,788 | 4 | — | `Interval`, `Curve<T>`, 39 `EaseFunction` variants, `SampleAutoCurve`, cubic splines (Bezier, Hermite, Catmull-Rom, B-Spline), adaptors |
| **2 · Math & Color** | [`vogelleiche_shape`](/crates/vogelleiche_shape/README.md) | 9 | 2,191 | 5 | — | `Ray2d`/`3d`, `HalfSpace`, `ViewFrustum`, 2D/3D geometric primitives (`Measured2d/3d`, `Inset`), `Aabb2d/3d`, `BoundingCircle/Sphere`, `RayCast2d/3d` |
| **2 · Math & Color** | [`vogelleiche_color`](/crates/vogelleiche_color/README.md) | 24 | 5,445 | 12 | — | All 13 color spaces (`Srgba`–`Xyza`), exact `okcolor_convert` gamut mapping, unified `Color` enum, `Alpha`/`Mix`/`Luminance`/`Hue`, 434 Basic/CSS/Tailwind colors |
| **2 · Math & Color** | [`vogelleiche_spatial`](/crates/vogelleiche_spatial/README.md) | 6 | 2,232 | 4 | — | `QuadTree`, `Octree` (point/AABB/sphere/frustum/ray), `Bvh2d`/`Bvh3d` (SAH/midpoint + refit + closest/all ray), 2D/3D ear-clipping `Triangulator` |
| **3–4 · Kernel** | [`vogelleiche_reflect`](/crates/vogelleiche_reflect/README.md) | 9 | 4,442 | 7 | — | `TypePathTable`, `TypeInfo` (9 kinds), `CustomAttributes`, recursive `ReflectValue`/`Dynamic*`, `ParsedPath`, `TypeRegistry`, schema JSON bridge |
| **3–4 · Kernel** | [`vogelleiche_reflect2`](/crates/vogelleiche_reflect2/README.md) | 6 | 3,613 | 8 | — | v2 reflection metadata (`TypeMeta`, `TypeKind`, `StructMeta`/`EnumMeta`), safe `Reflect2Value` handles, `Reflect2Registry`, path access & patching, JSON codec |
| **3–4 · Kernel** | [`vogelleiche_ecs`](/crates/vogelleiche_ecs/README.md) | 27 | 8,611 | 42 | — | Generational `Entities`, `BlobVec`/`Table`/`SparseSet`, `Archetypes`, `World`, `Schedule`, `Observer` + `ChildOf` bubbling, `ComponentHooks`, `ParallelScheduleExecutor`, `TypedStore<T>`/`TypedResource<T>`/`TypedWorld`/`query1..3` |
| **5 · Runtime** | [`vogelleiche_app`](/crates/vogelleiche_app/README.md) | 9 | 1,921 | 8 | — | `App`, `SubApp`, `Plugin`/`PluginGroupBuilder`, `MainScheduleOrder`, `AppExit`, `ScheduleRunnerPlugin`, `TaskPoolPlugin` |
| **5 · Runtime** | [`vogelleiche_state`](/crates/vogelleiche_state/README.md) | 8 | 1,165 | 6 | — | `State<S>`, `NextState<S>`, `StateMachine<S>`, `OnEnter`/`OnExit`/`OnTransition`, `DespawnOnExit`/`Enter`, `ComputedStateMachine`, `SubStateMachine` |
| **5 · Runtime** | [`vogelleiche_time`](/crates/vogelleiche_time/README.md) | 8 | 1,297 | 8 | — | `TimeCore`, `RealTime`, `VirtualTime`, `FixedTime`, `Timer`, `Stopwatch`, `TimeUpdateStrategy` |
| **5 · Runtime** | [`vogelleiche_transform`](/crates/vogelleiche_transform/README.md) | 5 | 1,011 | 3 | — | `Transform`, `GlobalTransform`, `TransformTreeChanged`, hierarchy BFS `propagate_transforms` |
| **5 · Runtime** | [`vogelleiche_input`](/crates/vogelleiche_input/README.md) | 9 | 1,385 | 5 | — | `ButtonInput<T>`, `Axis<T>`, `KeyCode`/`Key`, mouse, multi-touch `Touches`, `Gamepad`/`GamepadSettings`, gestures |
| **5 · Runtime** | [`vogelleiche_log`](/crates/vogelleiche_log/README.md) | 3 | 456 | 4 | — | `Level`, module-prefix `LogFilter`, `LogRecord`, `RingLogBuffer`, `LogSink`, `log_once` |
| **5 · Runtime** | [`vogelleiche_a11y`](/crates/vogelleiche_a11y/README.md) | 3 | 389 | 4 | — | `AccessibilityRequested`, `AccessibilityNode`, `ActionRequestQueue`, `AccessibilitySystems` |
| **5 · Runtime** | [`vogelleiche_settings`](/crates/vogelleiche_settings/README.md) | 3 | 620 | 4 | — | `SettingValue`, `SettingsStore` (TOML + `VOGELLEICHE_SETTINGS_DIR` + `std.sys.Fs` persistence) |
| **5 · Runtime** | [`vogelleiche_diagnostic`](/crates/vogelleiche_diagnostic/README.md) | 5 | 555 | 4 | — | `DiagnosticPath`, bounded-history `Diagnostic` (EMA/average), `DiagnosticsStore`, wrapping `FrameCount` |
| **5 · Runtime** | [`vogelleiche_clipboard`](/crates/vogelleiche_clipboard/README.md) | 5 | 535 | 7 | — | `Clipboard`, `ClipboardContent`, pluggable `ClipboardBackend`, Linux Wayland/X11 `OsClipboardAdapter` (`wl-copy`/`wl-paste`/`xclip`) |
| **6 · Media & Assets** | [`vogelleiche_asset`](/crates/vogelleiche_asset/README.md) | 15 | 2,971 | 15 | — | `AssetId`/`AssetPath`, generational `Handle`/`Assets<A>`, `MemoryAssetReader`/`FsAssetReader`, `AssetServer`, dependency tracking & hot-reload |
| **6 · Media & Assets** | [`vogelleiche_window`](/crates/vogelleiche_window/README.md) | 8 | 1,545 | 6 | — | `Window`, `WindowResolution` DPI scaling, `CursorOptions`/35 cursor icons, `Monitor`/`VideoMode`, safe `RawHandleWrapper`, window events & `WindowPlugin` |
| **6 · Media & Assets** | [`vogelleiche_winit`](/crates/vogelleiche_winit/README.md) | 7 | 1,301 | 6 | — | `WinitSettings`, `UpdateMode`, `WinitEventLoop`, wake-up scheduler, window lifecycle bridge & cursor/scale synchronization |
| **6 · Media & Assets** | [`vogelleiche_gilrs`](/crates/vogelleiche_gilrs/README.md) | 8 | 1,278 | 6 | — | `GamepadMapping`, `RumbleQueue`, `GilrsBackend`, Linux 24-byte `evdev` binary input driver (`/dev/input/event*` -> `Gamepad`) |
| **6 · Media & Assets** | [`vogelleiche_audio`](/crates/vogelleiche_audio/README.md) | 15 | 3,610 | 15 | — | `Volume`, `SpatialListener`, RIFF WAV + IMA-ADPCM/OGG streaming, stereo `AudioMixer`, RBJ biquad DSP, Freeverb, cycle-safe `AudioBusGraph`, KEMAR HRTF, PipeWire/ALSA adapter |
| **6 · Media & Assets** | [`vogelleiche_image`](/crates/vogelleiche_image/README.md) | 9 | 3,092 | 12 | — | `Image` (10 formats, blit, mipmaps), Pure-Blood PNG (zlib/DEFLATE Stored/Fixed/Dynamic Huffman + 5 filters), PPM/BMP/TGA codecs, guillotine atlas |
| **6 · Media & Assets** | [`vogelleiche_mesh`](/crates/vogelleiche_mesh/README.md) | 7 | 2,330 | 7 | — | `Mesh`, `VertexAttributeValues`, `Indices`, 11 procedural 2D/3D builders, flat/smooth normals, tangents, packed vertex buffers, skinning & morphs |
| **6 · Media & Assets** | [`vogelleiche_shader`](/crates/vogelleiche_shader/README.md) | 17 | 6,529 | 14 | — | `Shader`, `ShaderPreprocessor`, `ShaderCache`, Pure-Blood SPIR-V 1.3 emitter & WGSL/WESL→SPIR-V compiler (`24` modules verified by external `spirv-val --target-env vulkan1.2`) |
| **6 · Media & Assets** | [`vogelleiche_scene`](/crates/vogelleiche_scene/README.md) | 9 | 2,547 | 5 | — | `DynamicScene` (JSON via `vogelleiche_reflect`), `Scene` world snapshots, `EntityMap`, `SceneSpawner` + hot-reload, composable `ScenePatch`/`SceneList` |
| **6 · Media & Assets** | [`vogelleiche_world_serialization`](/crates/vogelleiche_world_serialization/README.md) | 7 | 3,201 | 7 | — | Pure-Blood RON tokenizer/parser/formatter, `WorldFilter`, `DynamicWorldBuilder`, `WorldAssetLoader` & `WorldAssetSpawner` |
| **6 · Media & Assets** | [`vogelleiche_animation`](/crates/vogelleiche_animation/README.md) | 15 | 4,292 | 15 | — | `KeyframeTrack`, `AnimationClip`, `AnimationGraph`, `AnimationPlayer`, multi-layer ABSM, 1D/2D Delaunay `BlendSpace`, wrap-safe signals, `RootMotion`, `SpriteSheet` |
| **6 · Media & Assets** | [`vogelleiche_material`](/crates/vogelleiche_material/README.md) | 8 | 1,391 | 5 | — | `AlphaMode`, `RenderPhaseType`, `MaterialBindGroupLayout`, `MaterialPipelineKey`, `MaterialDescriptor`, `MaterialRegistry` |
| **6 · Media & Assets** | [`vogelleiche_text`](/crates/vogelleiche_text/README.md) | 12 | 4,059 | 9 | — | `Font`/`TextFont`, `TextPipeline` word-wrap & alignment, `FontAtlas`, Pure-Blood TrueType (`.ttf`) SFNT parser & anti-aliased Bezier glyph rasterizer, UTF-8 `TextEditBuffer` |
| **6 · Media & Assets** | [`vogelleiche_gltf`](/crates/vogelleiche_gltf/README.md) | 8 | 3,008 | 7 | — | glTF 2.0 JSON + GLB binary container parser, base64 data URIs, buffer/accessor decoders, PBR material, mesh, skin, camera & animation loader |
| **7–8 · Render & 3D** | [`vogelleiche_camera`](/crates/vogelleiche_camera/README.md) | 8 | 4,202 | 14 | — | Reverse-Z `Perspective`/`OrthographicProjection`, `Frustum`/`Aabb`/`Sphere` culling, `OcclusionGrid` + 64×36 conservative Hi-Z rasterizer, `RenderLayers`, `Exposure`, `Camera` |
| **7–8 · Render & 3D** | [`vogelleiche_camera_controller`](/crates/vogelleiche_camera_controller/README.md) | 4 | 624 | 5 | — | `FreeCamera` (WASD + mouselook + sprint/damping) and `PanCamera` (2D drag/zoom/rotate) controllers |
| **7–8 · Render & 3D** | [`vogelleiche_extract`](/crates/vogelleiche_extract/README.md) | 4 | 1,245 | 3 | — | `MainEntity`/`RenderEntity` bidirectional `WorldSyncState`, `ExtractRule`, `ExtractSchedule` & `ExtractPipeline` |
| **7–8 · Render & 3D** | [`vogelleiche_input_focus`](/crates/vogelleiche_input_focus/README.md) | 5 | 1,418 | 4 | — | `InputFocus`, bubbling `FocusedInput`, modal `TabNavigation`, explicit + 8-octant geometric 2D `DirectionalNavigation` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos`](/crates/vogelleiche_gizmos/README.md) | 11 | 2,684 | 7 | — | `GizmoBuffer` (2D/3D lines, arrows, axes, shapes, grids, curves), 95-glyph Simplex Hershey stroke font, `GizmoConfigStore` & `GizmoAsset` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos_render`](/crates/vogelleiche_gizmos_render/README.md) | 6 | 759 | 4 | 2 | std140 `LineGizmoUniform`, `LineGizmoVertex`, miter/bevel/round joint tessellation, 2D/3D extraction & `2` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_picking`](/crates/vogelleiche_picking/README.md) | 7 | 2,476 | 9 | — | `PointerInput`, `HoverMap` + `Pickable` blocking, full click/drag `PointerEventState`, Möller–Trumbore `MeshRayCast` |
| **7–8 · Render & 3D** | [`vogelleiche_light`](/crates/vogelleiche_light/README.md) | 8 | 3,713 | 11 | — | `Ambient`/`Point`/`Spot`/`DirectionalLight`, `CascadeShadowConfig`, probes, Bruneton `Atmosphere`, `VolumetricFog`, 3D `ClusteredLightsGrid` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite`](/crates/vogelleiche_sprite/README.md) | 7 | 1,630 | 8 | — | `Anchor`, 9-slice & tiled `TextureSlicer`, `Sprite`, `Text2d`/`Text2dShadow`, `BoundingBox` & `AlphaThreshold` `pick_sprite` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite_render`](/crates/vogelleiche_sprite_render/README.md) | 7 | 1,215 | 5 | 16 | `SpriteBatcher` z-sorting & texture batching, `Mesh2dUniform`, `ColorMaterial2d`, `TilemapChunkRender` & `16` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_render`](/crates/vogelleiche_render/README.md) | 18 | 5,473 | 17 | 11 | `RenderGraph` DAG, `Sorted`/`BinnedRenderPhase`, `DynamicUniformBuffer`, `SlabAllocator`, GPU packet/texture/shadow/post/instancing/particle/skinning contracts & `11` `.wesl` shaders |
| **7–8 · Render & 3D** | `vogelleiche_gpu_vulkan` | 9 | 4,141 | 20 | — | Isolated native Linux Vulkan 1.2+ backend (5-map PBR+CSM3, 4× MSAA, SSAO, MBlur, Bloom, `composite_hdr_r2`, SMAA, `execute_render_graph`, hot-reload, Rich UI, indirect cull, morph+skin, cluster lights, Solari ReSTIR; `9,513` LOC C11 `csrc/`) |
| **7–8 · Render & 3D** | [`vogelleiche_core_pipeline`](/crates/vogelleiche_core_pipeline/README.md) | 8 | 1,236 | 5 | 13 | Core 2D/3D render graph nodes, depth/normal/motion prepass, deferred lighting, OIT, skybox, 7 tonemappers & `13` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_anti_alias`](/crates/vogelleiche_anti_alias/README.md) | 7 | 484 | 5 | 4 | `Fxaa`, `SmaaPreset`, `TemporalAntiAliasing` (Halton jitter), `ContrastAdaptiveSharpening` & `4` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_post_process`](/crates/vogelleiche_post_process/README.md) | 9 | 794 | 6 | 9 | `Bloom`, `DepthOfField`, `MotionBlur`, `AutoExposure`, `ChromaticAberration`, `Vignette`, `LensDistortion` & `9` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_pbr`](/crates/vogelleiche_pbr/README.md) | 8 | 1,817 | 9 | 84 | `StandardMaterial`, `MeshPipelineKey`, `DistanceFog`, SSAO/SSR, Cook-Torrance GGX BRDF, clustered lighting & `84` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_solari`](/crates/vogelleiche_solari/README.md) | 7 | 1,102 | 5 | 19 | Realtime raytraced lighting: `SolariLighting`, `Pathtracer`, ReSTIR DI/GI `Reservoir`, `WorldCacheTable`, BLAS/TLAS bindings & `19` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_decal`](/crates/vogelleiche_decal/README.md) | 7 | 747 | 6 | — | OBB `DecalProjector` UV projection, `ViewFrustum` + layer culling, bounded `DecalPool`, `ExtractedDecal`/`DecalExtractBuffer`, `DecalPlugin` |
| **7–8 · Render & 3D** | [`vogelleiche_lightmap`](/crates/vogelleiche_lightmap/README.md) | 4 | 1,194 | 2 | — | `Uv2Unwrapper` (planar charts + shelf packing), `LightmapBaker` (`Bvh3d` shadow rays, Halton AO + 1-bounce GI, seam dilation), `LightmapAtlas`, `LightmapPlugin` |
| **7–8 · Render & 3D** | [`vogelleiche_particles`](/crates/vogelleiche_particles/README.md) | 8 | 1,319 | 7 | — | `ColorGradient`, SplitMix64 PRNG/ranges, 5 `EmitterShape`s, bursts, `ParticleSystem`, depth-sorted `BillboardBatch`, `ParticlesPlugin` |
| **7–8 · Render & 3D** | [`vogelleiche_tilemap`](/crates/vogelleiche_tilemap/README.md) | 9 | 1,892 | 6 | — | D4 `TileTransform`, `TileSet`/Wang edges, sparse multi-layer `TileMap`/flood-fill, 4/8-bit `AutoTiler`, AC-3 `WfcSolver`, greedy `TileColliderBuilder`, `TilemapPlugin` |
| **7–8 · Render & 3D** | [`vogelleiche_terrain`](/crates/vogelleiche_terrain/README.md) | 7 | 1,613 | 5 | — | Chunked heightfield `TerrainChunk`, hole bitmask, 8-layer splatmaps, T-junction-free quadtree LOD, fBm/thermal/hydraulic erosion, mesh/collider bridges, `TerrainPlugin` |
| **8B · Simulation & AI** | [`vogelleiche_physics`](/crates/vogelleiche_physics/README.md) | 12 | 6,092 | 13 | — | 2D/3D `RigidBody` (CCD, sleep/wake), 8 collider shapes (`TriMesh`/`Heightfield`), SAP broadphase, SAT+GJK/EPA narrowphase, SI solver, 4 joint types, queries, `Ragdoll`, `PhysicsPlugin` |
| **8B · Simulation & AI** | [`vogelleiche_ai`](/crates/vogelleiche_ai/README.md) | 6 | 1,954 | 4 | — | `AStarGraph`, 4/8-way `GridAStar`, `NavMesh` (BVH lookup, A*, Simple Stupid Funnel, off-mesh links), `NavMeshAgent`, stateful `BehaviorTree` + `Blackboard`, `AiPlugin` |
| **9 · In-Game UI** | [`vogelleiche_ui`](/crates/vogelleiche_ui/README.md) | 10 | 5,081 | 10 | — | Pure-Blood deterministic Flexbox & CSS Grid `LayoutTree`, `Val`/`UiRect`/`Node`/`ComputedNode`, rounded hit-testing, gradients, `UiStack` |
| **9 · In-Game UI** | [`vogelleiche_ui_widgets`](/crates/vogelleiche_ui_widgets/README.md) | 15 | 3,111 | 11 | — | Headless accessible in-game widgets: `Button`, `Checkbox`, `RadioGroup`, `Slider`, `Scrollbar`, `MenuPopup`, `Popover`, `TextInput`, `ProgressBar`, `RichText` (BBCode) |
| **9 · In-Game UI** | [`vogelleiche_ui_render`](/crates/vogelleiche_ui_render/README.md) | 7 | 1,037 | 4 | 7 | `ExtractedUiNode`, `UiBatcher` (z-stack, clip-rect & texture batching), 72B `UiVertex`, box-shadow/gradient/9-slice nodes & `7` `.wesl` shaders |
| **10 · Engine SDK & Tooling** | [`vogelleiche_remote`](/crates/vogelleiche_remote/README.md) | 11 | 4,498 | 9 | — | Vogelleiche Remote Protocol (VRP): JSON-RPC 2.0 router, live `VrpTcpListener` HTTP/1.1 TCP server & client (`std.sys.Net`), OpenRPC 1.3.2 & watch deltas |
| **10 · Engine SDK & Tooling** | [`vogelleiche_dev_tools`](/crates/vogelleiche_dev_tools/README.md) | 9 | 2,067 | 7 | 3 | `FpsOverlayPlugin` + rolling frame-time graph, `StateTransitionLogger`, `DebugPickingPlugin`, screenshot/record, `CiTestingPlugin` & `3` `.wesl` shaders |
| **10 · Engine SDK & Tooling** | [`vogelleiche_internal`](/crates/vogelleiche_internal/README.md) | 4 | 1,098 | 4 | — | Umbrella engine integration: `DefaultPlugins` (53 plugins), `MinimalPlugins`, `EnginePreset` (`Headless`/`Minimal`/`Default2d`/`Default3d`/`Full`) & `EngineContext` |
| **10 · Engine SDK & Tooling** | [`vogelleiche_dylib`](/crates/vogelleiche_dylib/README.md) | 3 | 323 | 2 | — | Dynamic-linking facade, `DylibAbiVersion`, compatibility verification & 47-subsystem export manifest |
| **10 · Engine SDK & Tooling** | [`vogelleiche_web`](/crates/vogelleiche_web/README.md) | 10 | 1,967 | 11 | — | Freestanding Pure-Blood WebAssembly (`wasm32-unknown-unknown`) runtime: `GpuStream`, textures/PCF shadows, HDR16F post, instancing, compute particles & font atlas |
| **10 · Engine SDK & Tooling** | [`vogelleiche`](/crates/vogelleiche/README.md) | 8 | 2,081 | 10 | — | Top-level Blood Game Engine SDK: `Game` facade (`build_gpu_frame_packet`), `FrameRenderer` (CPU 2D/3D/UI z-buffer, 5×7 font, ANSI `▀`, PNG/BMP/PPM) & E2E smoke |
| **Examples** | **9 Standalone Blood Examples** | **34** | **11,100** | **20** | — | `gpu_showcase`, `gpu_bench`, `web_demos` (WASM32), `blood_arena`, `physics_sandbox`, `hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron` |
| **Total** | **73 Library Packages + 9 Examples** | **671** | **178,539** | **645** | **168** | `blood test --all-reaching` (`645/645`) · `blood check` · `blood lint` · `wasm32` (`160.7 KB`) · `9,513` C11 LOC |

---

## Repository Layout

```text
Vogelleiche/
├── workspace.blood              # Root Blood v0.0.30 workspace (crates/*, examples/*)
├── system.conf / system.lock    # Reproducible vsection toolchain manifest
├── crates/
│   └── vogelleiche*/            # 72 Pure-Blood engine library packages + 168 .wesl shaders
├── examples/
│   ├── web_demos/               # Browser WASM32 bundle (Blood Arena, Space Arcade, PBR 3D Orbit)
│   ├── blood_arena/             # First-person retro shooter (DDA raycaster, AI bots, particles, decals, audio DSP, live TCP VRP)
│   ├── physics_sandbox/         # 3D rigid-body physics, joints, raycasts, and humanoid ragdoll showcase
│   ├── hello_game/              # Minimal Blood game loop + 2D sprite & pixel-font HUD
│   ├── space_arcade/            # 2D arcade game + AABB collision + WAV synth + TrueColor/PNG output
│   ├── pbr_3d_scene/            # 3D PBR + clustered light + Solari ReSTIR + GLB + TrueColor/PNG output
│   └── ecs_remote_ron/          # ECS + Reflect2 + VRP JSON-RPC 2.0 + RON + CiTesting
├── web/                         # Static browser host (index.html, styles.css, vogelleiche_web.js, dist/)
├── scripts/build-web.sh         # Builds examples/web_demos to wasm32-unknown-unknown
├── docs/
│   ├── README.md                # Documentation index
│   └── assets/                  # Header and architecture SVGs
├── CONTRIBUTING.md              # Contributor workflow and verification gate
├── CHANGELOG.md                 # Release notes
└── LICENSE                      # MIT License
```

---

<p align="center">
  <a href="/LICENSE">MIT License</a> · Vogelleiche (Pure Blood <code>v0.0.30</code>)
</p>
