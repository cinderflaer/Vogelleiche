<p align="center">
  <img src="docs/assets/vogelleiche-header.svg" alt="Vogelleiche" width="100%">
</p>

<p align="center">
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/100%25%20Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="100% Pure Blood v0.0.25"></a>
  <!-- BLOOD-STATS:START -->
  <a href="/blood/README.md"><img src="https://img.shields.io/badge/Blood%20Packages-65-e51e3b?style=flat-square" alt="65 Pure Blood Packages"></a>
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Blood%20LOC-121,709-b8142c?style=flat-square" alt="121,709 lines of Pure Blood"></a>
  <a href="/blood/README.md"><img src="https://img.shields.io/badge/WESL%20Shaders-171-7c0719?style=flat-square" alt="171 WESL Shaders"></a>
  <a href="#quick-start"><img src="https://img.shields.io/badge/Tests-467%2F467%20Passing-2f855a?style=flat-square" alt="467/467 Tests Passing"></a>
  <!-- BLOOD-STATS:END -->
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Safety-0%20Unsafe%20%C2%B7%200%20Rust-2f855a?style=flat-square" alt="Zero Unsafe Zero Rust"></a>
  <a href="https://github.com/cinderflaer/rust2blood"><img src="https://img.shields.io/badge/Transpiler-rust2blood%200.1.0-4a5568?style=flat-square" alt="rust2blood 0.1.0"></a>
  <a href="/LICENSE-MIT"><img src="https://img.shields.io/badge/License-MIT%20%2F%20Apache--2.0-3a7ca5?style=flat-square" alt="MIT / Apache-2.0 License"></a>
</p>

<p align="center">
  <a href="#quick-start">Quick Start</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#workspace-packages">Packages</a> ·
  <a href="#rewrite-summary">Waves 0–10</a> ·
  <a href="#e2e-smoke-binary">Smoke Binary</a> ·
  <a href="/docs/README.md">Docs</a>
</p>

<br>

**Vogelleiche** is a data-driven game engine and ECS framework written in **100% Pure Blood `v0.0.25`** under [`/blood`](/blood). All `65` workspace packages compile natively with zero `std.Unsafe`, zero `TODO` stubs, and zero remaining Rust or Cargo sources anywhere in the repository.

> **Status:** Complete Pure-Blood rewrite (`65` packages · `498` `.blood` files · `121,709` lines of Pure Blood · `171` bundled `.wesl` shaders totaling `28,489` lines · `0` `.rs` files). Passes `blood test --all-reaching` (`467/467`), `blood check` (`ok`), `blood lint` (`0` findings), and compiles the native `vogelleiche.main` E2E smoke executable (`8/8` multi-subsystem checks passing).

<table width="100%">
  <tr>
    <td width="25%" valign="top">
      <strong>Zero-Unsafe ECS &amp; Reflection</strong><br>
      <code>vogelleiche_ecs</code>, <code>reflect</code>, and <code>reflect2</code> implement generational entities, <code>BlobVec</code> on linear <code>OwningPtr</code>, archetypes, Kahn schedules, and v1/v2 dynamic reflection with <code>0</code> unsafe blocks.
    </td>
    <td width="25%" valign="top">
      <strong>Full Rendering &amp; 171 Shaders</strong><br>
      <code>RenderGraph</code>, 2D/3D core pipelines, Cook-Torrance PBR, FXAA/SMAA/TAA/CAS, Bloom/DoF/MotionBlur, glTF 2.0/GLB, and Solari ReSTIR raytracing with <code>171</code> bundled <code>.wesl</code> shaders.
    </td>
    <td width="25%" valign="top">
      <strong>Pure-Blood UI &amp; Tooling</strong><br>
      Deterministic Flexbox &amp; CSS Grid layout engine, accessible widgets, Feathers dark theme, VRP JSON-RPC 2.0 remote protocol, FPS/CI dev tools, and a live world inspector.
    </td>
    <td width="25%" valign="top">
      <strong>467/467 Verified Gates</strong><br>
      Every package passes <code>blood test --all-reaching</code>, <code>blood check</code>, and <code>blood lint</code> (<code>0</code> findings), plus a compiled native ELF E2E smoke binary via <code>blood build</code>.
    </td>
  </tr>
</table>

---

## Quick Start

Requires **Blood `v0.0.25`** and **Clang 16+**.

```sh
git clone https://github.com/cinderflaer/Vogelleiche.git
cd Vogelleiche/blood

# Run all 467 workspace unit & integration tests across all 65 packages
blood test --all-reaching

# Type-check, ownership-check, and lint the entire Pure-Blood workspace
blood check && blood lint

# Compile and run the native headless E2E smoke binary
blood build vogelleiche.main -o /tmp/vogelleiche-smoke && /tmp/vogelleiche-smoke
```

<details>
<summary><strong>Targeted Package Commands</strong></summary>
<br>

```sh
blood test vogelleiche_ecs
blood test vogelleiche_ui
blood test vogelleiche_pbr vogelleiche_solari
blood test vogelleiche_remote vogelleiche_inspector
blood lint --json
```

</details>

---

## Architecture

<p align="center">
  <img src="docs/assets/vogelleiche-architecture.svg" alt="Vogelleiche 100% Pure Blood v0.0.25 workspace architecture" width="100%">
</p>

All `65` engine packages live under [`/blood/crates/`](/blood/crates) and share a single [`/blood/workspace.blood`](/blood/workspace.blood) pinned to `toolchain: "0.0.25"`. All `64` library packages declare `caps: []` and rely on Blood's zero-RC `buf<T>` buffers, linear ownership (`OwningPtr`, `MovingPtr<T>`, `MutexBox<T>`, `BufferedChannel<T>`), and explicit `needs`/`fails` effects; the executable smoke binary `vogelleiche` declares `caps: [.Stdio]`.

---

## Workspace Packages

All **65** Pure-Blood packages on `main` (see [`/blood/README.md`](/blood/README.md) for the full dependency graph):

| Layer | Package | Files | LOC | Tests | `.wesl` | Responsibilities |
| :--- | :--- | ---: | ---: | ---: | ---: | :--- |
| **0–1 · Foundation** | [`vogelleiche_android`](/blood/crates/vogelleiche_android/README.md) | 2 | 27 | 1 | — | Android platform target probe and `AndroidAppHandle` |
| **0–1 · Foundation** | [`vogelleiche_annotations`](/blood/crates/vogelleiche_annotations/README.md) | 3 | 168 | 3 | — | Standard reflection metadata (`ValueRange`, `Step`, `Precision`, `Unit`, `ReadOnly`, `Tooltip`, `DisplayName`, `SerializedAs`) |
| **0–1 · Foundation** | [`vogelleiche_bsn`](/blood/crates/vogelleiche_bsn/README.md) | 8 | 1,448 | 6 | — | Zero-dependency BSN scene lexer, span tracker, AST, `ParseStream`, and recursive-descent parser |
| **0–1 · Foundation** | [`vogelleiche_fuzzy`](/blood/crates/vogelleiche_fuzzy/README.md) | 3 | 872 | 20 | — | DP subsequence fuzzy matcher, Unicode case folding (incl. final sigma), ranking, and highlight `segments` |
| **0–1 · Foundation** | [`vogelleiche_platform`](/blood/crates/vogelleiche_platform/README.md) | 11 | 1,530 | 22 | — | `Instant`/`Duration`, `FixedState`/FNV hashing, `HashMap`/`HashSet`/`AlignedVec`/`TypeId`, `OnceCell`/`Atomic*`/`MutexBox`, XDG `dirs` |
| **0–1 · Foundation** | [`vogelleiche_ptr`](/blood/crates/vogelleiche_ptr/README.md) | 3 | 1,232 | 8 | — | Bounds- and alignment-checked `Ptr`/`PtrMut`, linear `OwningPtr`/`MovingPtr<T>`, `ThinSlicePtr<T>`, alignment math |
| **0–1 · Foundation** | [`vogelleiche_tasks`](/blood/crates/vogelleiche_tasks/README.md) | 7 | 1,085 | 14 | — | `Task<T>`, `TaskPool`, thread assignment policy, `Compute`/`AsyncCompute`/`IoTaskPool`, `par_chunk_map`, `TaskScope` |
| **0–1 · Foundation** | [`vogelleiche_utils`](/blood/crates/vogelleiche_utils/README.md) | 11 | 1,315 | 11 | — | `MemorySize`, `BloomFilter`, `Parallel<T>`, linear `BufferedChannel<T>`, `DebugName`/`ShortName`, `OnceFlag`, `AtomicId`, `PreHashMap` |
| **2 · Math & Color** | [`vogelleiche_math`](/blood/crates/vogelleiche_math/README.md) | 16 | 4,732 | 15 | — | `Vec2/3/4`, `IVec`/`UVec`/`BVec`, `Mat2/3/4`, `Quat`, `Affine2/3A`, `Rot2`, `Dir2/3`, `Isometry2d/3d`, `Rect`/`IRect`/`URect`, `Compass`, `AspectRatio`, `FloatOrd` |
| **2 · Math & Color** | [`vogelleiche_curve`](/blood/crates/vogelleiche_curve/README.md) | 8 | 1,788 | 4 | — | `Interval`, `Curve<T>`, 39 `EaseFunction` variants, `SampleAutoCurve`, cubic splines (Bezier, Hermite, Catmull-Rom, B-Spline), adaptors |
| **2 · Math & Color** | [`vogelleiche_shape`](/blood/crates/vogelleiche_shape/README.md) | 9 | 2,191 | 5 | — | `Ray2d`/`3d`, `HalfSpace`, `ViewFrustum`, 2D/3D geometric primitives (`Measured2d/3d`, `Inset`), `Aabb2d/3d`, `BoundingCircle/Sphere`, `RayCast2d/3d` |
| **2 · Math & Color** | [`vogelleiche_color`](/blood/crates/vogelleiche_color/README.md) | 24 | 5,445 | 12 | — | All 13 color spaces (`Srgba`–`Xyza`), exact `okcolor_convert` gamut mapping, unified `Color` enum, `Alpha`/`Mix`/`Luminance`/`Hue`, 434 Basic/CSS/Tailwind colors |
| **3–4 · Kernel** | [`vogelleiche_reflect`](/blood/crates/vogelleiche_reflect/README.md) | 9 | 4,442 | 7 | — | `TypePathTable`, `TypeInfo` (9 kinds), `CustomAttributes`, recursive `ReflectValue`/`Dynamic*`, `ParsedPath`, `TypeRegistry`, schema JSON bridge |
| **3–4 · Kernel** | [`vogelleiche_reflect2`](/blood/crates/vogelleiche_reflect2/README.md) | 6 | 3,613 | 8 | — | v2 reflection metadata (`TypeMeta`, `TypeKind`, `StructMeta`/`EnumMeta`), safe `Reflect2Value` handles, `Reflect2Registry`, path access & patching, JSON codec |
| **3–4 · Kernel** | [`vogelleiche_ecs`](/blood/crates/vogelleiche_ecs/README.md) | 19 | 5,025 | 25 | — | Generational `Entities`, wrapping `Tick` change detection, `Components`, `BlobVec`, `SparseSet`, `Table`, `Archetypes`, `World`, `CommandQueue`, `QueryFilter`, `Events<E>`, `Schedule`, `hierarchy` |
| **5 · Runtime** | [`vogelleiche_app`](/blood/crates/vogelleiche_app/README.md) | 9 | 1,921 | 8 | — | `App`, `SubApp`, `Plugin`/`PluginGroupBuilder`, `MainScheduleOrder`, `AppExit`, `ScheduleRunnerPlugin`, `TaskPoolPlugin` |
| **5 · Runtime** | [`vogelleiche_state`](/blood/crates/vogelleiche_state/README.md) | 8 | 1,165 | 6 | — | `State<S>`, `NextState<S>`, `StateMachine<S>`, `OnEnter`/`OnExit`/`OnTransition`, `DespawnOnExit`/`Enter`, `ComputedStateMachine`, `SubStateMachine` |
| **5 · Runtime** | [`vogelleiche_time`](/blood/crates/vogelleiche_time/README.md) | 8 | 1,297 | 8 | — | `TimeCore`, `RealTime`, `VirtualTime`, `FixedTime`, `Timer`, `Stopwatch`, `TimeUpdateStrategy` |
| **5 · Runtime** | [`vogelleiche_transform`](/blood/crates/vogelleiche_transform/README.md) | 5 | 1,011 | 3 | — | `Transform`, `GlobalTransform`, `TransformTreeChanged`, hierarchy BFS `propagate_transforms` |
| **5 · Runtime** | [`vogelleiche_input`](/blood/crates/vogelleiche_input/README.md) | 9 | 1,385 | 5 | — | `ButtonInput<T>`, `Axis<T>`, `KeyCode`/`Key`, mouse, multi-touch `Touches`, `Gamepad`/`GamepadSettings`, gestures |
| **5 · Runtime** | [`vogelleiche_log`](/blood/crates/vogelleiche_log/README.md) | 3 | 456 | 4 | — | `Level`, module-prefix `LogFilter`, `LogRecord`, `RingLogBuffer`, `LogSink`, `log_once` |
| **5 · Runtime** | [`vogelleiche_a11y`](/blood/crates/vogelleiche_a11y/README.md) | 3 | 389 | 4 | — | `AccessibilityRequested`, `AccessibilityNode`, `ActionRequestQueue`, `AccessibilitySystems` |
| **5 · Runtime** | [`vogelleiche_settings`](/blood/crates/vogelleiche_settings/README.md) | 3 | 620 | 4 | — | `SettingValue`, `SettingsStore` (TOML + `VOGELLEICHE_SETTINGS_DIR` + `std.sys.Fs` persistence) |
| **5 · Runtime** | [`vogelleiche_diagnostic`](/blood/crates/vogelleiche_diagnostic/README.md) | 5 | 555 | 4 | — | `DiagnosticPath`, bounded-history `Diagnostic` (EMA/average), `DiagnosticsStore`, wrapping `FrameCount` |
| **5 · Runtime** | [`vogelleiche_clipboard`](/blood/crates/vogelleiche_clipboard/README.md) | 3 | 221 | 3 | — | `Clipboard`, `ClipboardContent`, pluggable `ClipboardBackend` |
| **6 · Media & Assets** | [`vogelleiche_asset`](/blood/crates/vogelleiche_asset/README.md) | 15 | 2,971 | 15 | — | `AssetId`/`AssetPath`, generational `Handle`/`Assets<A>`, `MemoryAssetReader`/`FsAssetReader`, `AssetServer`, dependency tracking & hot-reload |
| **6 · Media & Assets** | [`vogelleiche_window`](/blood/crates/vogelleiche_window/README.md) | 8 | 1,545 | 6 | — | `Window`, `WindowResolution` DPI scaling, `CursorOptions`/35 cursor icons, `Monitor`/`VideoMode`, safe `RawHandleWrapper`, window events & `WindowPlugin` |
| **6 · Media & Assets** | [`vogelleiche_winit`](/blood/crates/vogelleiche_winit/README.md) | 7 | 1,301 | 6 | — | `WinitSettings`, `UpdateMode`, `WinitEventLoop`, wake-up scheduler, window lifecycle bridge & cursor/scale synchronization |
| **6 · Media & Assets** | [`vogelleiche_gilrs`](/blood/crates/vogelleiche_gilrs/README.md) | 6 | 796 | 3 | — | `GamepadMapping`, `RumbleQueue`, `GilrsBackend` & `GilrsPlugin` syncing directly into `vogelleiche_input.Gamepad` |
| **6 · Media & Assets** | [`vogelleiche_audio`](/blood/crates/vogelleiche_audio/README.md) | 7 | 1,088 | 6 | — | `Volume` (linear/dB), `PlaybackSettings`, `SpatialListener`/panning, RIFF WAV PCM codec, `AudioSink`, stereo software `AudioMixer` |
| **6 · Media & Assets** | [`vogelleiche_image`](/blood/crates/vogelleiche_image/README.md) | 7 | 1,966 | 6 | — | `Image` (10 formats, color conversion, blit, linear mipmaps), PPM/BMP/TGA codecs, `TextureAtlasLayout`, guillotine `DynamicTextureAtlasBuilder` |
| **6 · Media & Assets** | [`vogelleiche_mesh`](/blood/crates/vogelleiche_mesh/README.md) | 7 | 2,330 | 7 | — | `Mesh`, `VertexAttributeValues`, `Indices`, 11 procedural 2D/3D builders, flat/smooth normals, tangents, packed vertex buffers, skinning & morphs |
| **6 · Media & Assets** | [`vogelleiche_shader`](/blood/crates/vogelleiche_shader/README.md) | 5 | 1,044 | 4 | — | `Shader` (WGSL/WESL/GLSL/SPIR-V), `ShaderPreprocessor` (`#ifdef`/`#if`/`#import` + cycle detection), `ShaderCache` with transitive invalidation |
| **6 · Media & Assets** | [`vogelleiche_scene`](/blood/crates/vogelleiche_scene/README.md) | 9 | 2,547 | 5 | — | `DynamicScene` (JSON via `vogelleiche_reflect`), `Scene` world snapshots, `EntityMap`, `SceneSpawner` + hot-reload, composable `ScenePatch`/`SceneList` |
| **6 · Media & Assets** | [`vogelleiche_world_serialization`](/blood/crates/vogelleiche_world_serialization/README.md) | 7 | 3,229 | 7 | — | Full Pure-Blood RON tokenizer/parser/formatter, `WorldFilter`, `DynamicWorldBuilder`, `WorldAssetLoader` & `WorldAssetSpawner` |
| **6 · Media & Assets** | [`vogelleiche_animation`](/blood/crates/vogelleiche_animation/README.md) | 9 | 2,655 | 9 | — | `AnimationTargetId`, `KeyframeTrack` (linear/step/slerp/cubic Hermite), `AnimationClip`, `AnimationGraph` DAG + masks, `AnimationPlayer`, `AnimationTransitions` |
| **6 · Media & Assets** | [`vogelleiche_material`](/blood/crates/vogelleiche_material/README.md) | 8 | 1,391 | 5 | — | `AlphaMode`, `RenderPhaseType`, `MaterialBindGroupLayout`, `MaterialPipelineKey`, `MaterialDescriptor`, `MaterialRegistry` |
| **6 · Media & Assets** | [`vogelleiche_text`](/blood/crates/vogelleiche_text/README.md) | 10 | 2,580 | 6 | — | `Font`/`TextFont`, `TextPipeline` multi-line word-wrap & alignment, `FontAtlas`/`FontAtlasSet`, `TextMasking`, UTF-8-safe `TextEditBuffer` |
| **6 · Media & Assets** | [`vogelleiche_gltf`](/blood/crates/vogelleiche_gltf/README.md) | 8 | 3,008 | 7 | — | glTF 2.0 JSON + GLB binary container parser, base64 data URIs, buffer/accessor decoders, PBR material, mesh, skin, camera & animation loader |
| **7–8 · Render & 3D** | [`vogelleiche_camera`](/blood/crates/vogelleiche_camera/README.md) | 7 | 3,590 | 13 | — | Reverse-Z `Perspective`/`OrthographicProjection`, `Frustum`/`Aabb`/`Sphere` culling, `RenderLayers`, `VisibilityRange`, `Exposure`, `Camera` `world<->viewport` |
| **7–8 · Render & 3D** | [`vogelleiche_camera_controller`](/blood/crates/vogelleiche_camera_controller/README.md) | 4 | 624 | 5 | — | `FreeCamera` (WASD + mouselook + sprint/damping) and `PanCamera` (2D drag/zoom/rotate) controllers |
| **7–8 · Render & 3D** | [`vogelleiche_extract`](/blood/crates/vogelleiche_extract/README.md) | 4 | 1,245 | 3 | — | `MainEntity`/`RenderEntity` bidirectional `WorldSyncState`, `ExtractRule`, `ExtractSchedule` & `ExtractPipeline` |
| **7–8 · Render & 3D** | [`vogelleiche_input_focus`](/blood/crates/vogelleiche_input_focus/README.md) | 5 | 1,418 | 4 | — | `InputFocus`, bubbling `FocusedInput`, modal `TabNavigation`, explicit + 8-octant geometric 2D `DirectionalNavigation` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos`](/blood/crates/vogelleiche_gizmos/README.md) | 11 | 2,686 | 7 | — | `GizmoBuffer` (2D/3D lines, arrows, axes, shapes, grids, curves), 95-glyph Simplex Hershey stroke font, `GizmoConfigStore` & `GizmoAsset` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos_render`](/blood/crates/vogelleiche_gizmos_render/README.md) | 6 | 759 | 4 | 2 | std140 `LineGizmoUniform`, `LineGizmoVertex`, miter/bevel/round joint tessellation, 2D/3D extraction & `2` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_picking`](/blood/crates/vogelleiche_picking/README.md) | 7 | 2,476 | 9 | — | `PointerInput`, `HoverMap` + `Pickable` blocking, full click/drag `PointerEventState`, Möller–Trumbore `MeshRayCast` |
| **7–8 · Render & 3D** | [`vogelleiche_light`](/blood/crates/vogelleiche_light/README.md) | 8 | 3,743 | 11 | — | `Ambient`/`Point`/`Spot`/`DirectionalLight`, `CascadeShadowConfig`, probes, Bruneton `Atmosphere`, `VolumetricFog`, 3D `ClusteredLightsGrid` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite`](/blood/crates/vogelleiche_sprite/README.md) | 7 | 1,630 | 8 | — | `Anchor`, 9-slice & tiled `TextureSlicer`, `Sprite`, `Text2d`/`Text2dShadow`, `BoundingBox` & `AlphaThreshold` `pick_sprite` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite_render`](/blood/crates/vogelleiche_sprite_render/README.md) | 7 | 1,215 | 5 | 16 | `SpriteBatcher` z-sorting & texture batching, `Mesh2dUniform`, `ColorMaterial2d`, `TilemapChunkRender` & `16` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_render`](/blood/crates/vogelleiche_render/README.md) | 10 | 3,407 | 11 | 11 | `RenderGraph` DAG, `Sorted`/`BinnedRenderPhase`, `DynamicUniformBuffer`, `SlabAllocator`, `PipelineCache`, `TextureCache`, `ViewTarget`, `11` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_core_pipeline`](/blood/crates/vogelleiche_core_pipeline/README.md) | 8 | 1,236 | 5 | 13 | Core 2D/3D render graph nodes, depth/normal/motion prepass, deferred lighting, OIT, skybox, 7 tonemappers & `13` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_anti_alias`](/blood/crates/vogelleiche_anti_alias/README.md) | 7 | 484 | 5 | 4 | `Fxaa`, `SmaaPreset`, `TemporalAntiAliasing` (Halton jitter), `ContrastAdaptiveSharpening` & `4` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_post_process`](/blood/crates/vogelleiche_post_process/README.md) | 9 | 794 | 6 | 9 | `Bloom`, `DepthOfField`, `MotionBlur`, `AutoExposure`, `ChromaticAberration`, `Vignette`, `LensDistortion` & `9` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_pbr`](/blood/crates/vogelleiche_pbr/README.md) | 8 | 1,817 | 9 | 84 | `StandardMaterial`, `MeshPipelineKey`, `DistanceFog`, SSAO/SSR, Cook-Torrance GGX BRDF, clustered lighting & `84` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_solari`](/blood/crates/vogelleiche_solari/README.md) | 7 | 1,102 | 5 | 19 | Realtime raytraced lighting: `SolariLighting`, `Pathtracer`, ReSTIR DI/GI `Reservoir`, `WorldCacheTable`, BLAS/TLAS bindings & `19` `.wesl` shaders |
| **9 · UI & Feathers** | [`vogelleiche_ui`](/blood/crates/vogelleiche_ui/README.md) | 10 | 5,081 | 10 | — | Pure-Blood deterministic Flexbox & CSS Grid `LayoutTree`, `Val`/`UiRect`/`Node`/`ComputedNode`, rounded hit-testing, gradients, `UiStack` |
| **9 · UI & Feathers** | [`vogelleiche_ui_widgets`](/blood/crates/vogelleiche_ui_widgets/README.md) | 11 | 2,231 | 8 | — | Headless accessible widgets: `Button`, `Checkbox`, `RadioGroup`, `Slider`, `Scrollbar`, `MenuPopup`, `Popover`, `Activate`/`ValueChange<T>` |
| **9 · UI & Feathers** | [`vogelleiche_ui_render`](/blood/crates/vogelleiche_ui_render/README.md) | 7 | 1,037 | 4 | 7 | `ExtractedUiNode`, `UiBatcher` (z-stack, clip-rect & texture batching), 72B `UiVertex`, box-shadow/gradient/9-slice nodes & `7` `.wesl` shaders |
| **9 · UI & Feathers** | [`vogelleiche_feathers`](/blood/crates/vogelleiche_feathers/README.md) | 11 | 2,763 | 7 | 3 | Feathers dark-theme design token system, styled editor controls (`Button`, `Checkbox`, `Toggle`, `Slider`, `ColorSlider`, `ColorPlane`) & `3` `.wesl` shaders |
| **10 · Tooling & Facade** | [`vogelleiche_remote`](/blood/crates/vogelleiche_remote/README.md) | 9 | 4,128 | 7 | — | Vogelleiche Remote Protocol (VRP): JSON-RPC 2.0 single/batch router, live ECS world/resource CRUD & watch deltas, OpenRPC 1.3.2 & HTTP/1.1 framing |
| **10 · Tooling & Facade** | [`vogelleiche_dev_tools`](/blood/crates/vogelleiche_dev_tools/README.md) | 9 | 2,067 | 7 | 3 | `FpsOverlayPlugin` + rolling frame-time graph, `StateTransitionLogger`, `DebugPickingPlugin`, screenshot/record, `CiTestingPlugin` & `3` `.wesl` shaders |
| **10 · Tooling & Facade** | [`vogelleiche_inspector`](/blood/crates/vogelleiche_inspector/README.md) | 7 | 2,019 | 4 | — | Runtime world/entity hierarchy tree inspector, `EntityFilter`, recursive `ReflectValue`/`Reflect2Value` field editor & `WorldInspectorSnapshot` diffs |
| **10 · Tooling & Facade** | [`vogelleiche_internal`](/blood/crates/vogelleiche_internal/README.md) | 4 | 1,026 | 4 | — | Umbrella engine package: `DefaultPlugins` (48-plugin catalog), `MinimalPlugins`, `EnginePreset` & integrated `EngineContext` |
| **10 · Tooling & Facade** | [`vogelleiche_dylib`](/blood/crates/vogelleiche_dylib/README.md) | 3 | 323 | 2 | — | Dynamic-linking facade, `DylibAbiVersion`, compatibility verification & 42-subsystem export manifest |
| **10 · Tooling & Facade** | [`vogelleiche`](/blood/crates/vogelleiche/README.md) | 4 | 424 | 2 | — | Top-level engine crate + native executable headless E2E smoke binary (`vogelleiche.main`) exercising 20+ subsystems end-to-end |
| **Total** | **65 Pure Blood Packages** | **498** | **121,709** | **467** | **171** | `blood test --all-reaching` (`467/467`) · `blood check` OK · `blood lint` (`0` findings) |

---

## Rewrite Summary

<details>
<summary><strong>Completed Wave Breakdown (Waves 0–10 · 100% Pure Blood)</strong></summary>
<br>

| Wave | Scope | Status |
| :--- | :--- | :--- |
| **Wave 0** | `blood/workspace.blood` (`v0.0.25`), `rust2blood 0.1.0` pipeline, upstream CI removed | **Done** |
| **Wave 1** | Foundation (`android`, `annotations`, `bsn`, `fuzzy`, `platform`, `ptr`, `tasks`, `utils`) | **Done (`8/8`)** |
| **Wave 2** | Math, Geometry & Color (`math`, `curve`, `shape`, `color`) | **Done (`4/4`)** |
| **Wave 3–4** | Reflection Core (`reflect`) & Zero-Unsafe ECS Kernel (`ecs`) | **Done (`2/2`)** |
| **Wave 5** | App, Runtime & Input (`app`, `state`, `time`, `transform`, `input`, `log`, `a11y`, `settings`, `diagnostic`, `clipboard`) | **Done (`10/10`)** |
| **Wave 6** | Assets, Scene, Media, Text & Window (`asset`, `gilrs`, `audio`, `image`, `mesh`, `scene`, `shader`, `animation`, `material`, `text`, `window`) | **Done (`11/11`)** |
| **Wave 7** | Camera, Extract, Gizmos, Picking, World Serialization, Input Focus, Light, Sprite & Render Core (+ `11` `.wesl`) | **Done (`9/9`)** |
| **Wave 8** | Core Pipeline, Anti-Alias, Post-Process, PBR, glTF 2.0/GLB, Winit, Camera Controller, Sprite/Gizmo Render & Solari (+ `147` `.wesl`) | **Done (`10/10`)** |
| **Wave 9** | UI Flexbox/Grid Layout Engine, Accessible Widgets, UI Render & Feathers Design System (+ `10` `.wesl`) | **Done (`4/4`)** |
| **Wave 10** | `reflect2`, VRP Remote Protocol, DevTools (+ `3` `.wesl`), Inspector, `internal`, `dylib`, top-level `vogelleiche` E2E binary & complete Rust removal | **Done (`7/7`)** |

</details>

---

## E2E Smoke Binary

Compiling and running `blood build vogelleiche.main` verifies 20+ Vogelleiche packages together inside a single native ELF binary:

```text
Vogelleiche E2E Smoke Report (v0.20.0, ABI 0.20.0+blood-0.0.25)
  [PASS] internal+dylib: MinimalPlugins=4, DefaultPlugins=48, dylib_subsystems=42
  [PASS] math+color+transform: Mat4 finite=true, OKLCH->sRGB delta_r<0.02=true
  [PASS] ecs+app+time+state: entities=1, frame=1, state=Running
  [PASS] reflect+reflect2: registry=1, path hp=85 (true)
  [PASS] shape+mesh+shader+pbr: cuboid_aabb=true, wgsl_ifdef=true, pbr_fog_flag=true
  [PASS] render+solari: graph_order_ok=true, restir_reservoir_valid=true
  [PASS] ui+feathers: layout_nodes=2, dark_theme_window_bg_resolved=true
  [PASS] remote+dev_tools+inspector: vrp_discover=true, fps_samples=2, inspector_entities=1
Summary: 8/8 subsystem checks passed (OK)
```

---

## Repository Layout

```text
Vogelleiche/
├── blood/                       # 100% Pure Blood v0.0.25 workspace
│   ├── workspace.blood          # Pinned toolchain: "0.0.25", members: ["crates/*"]
│   ├── README.md                # Workspace index & dependency overview
│   └── crates/
│       └── vogelleiche*/        # 65 Pure-Blood packages + 171 .wesl shaders + per-package README.md
├── docs/
│   ├── README.md                # Documentation index
│   └── assets/                  # Header & architecture SVGs
├── LICENSE-APACHE
└── LICENSE-MIT
```

---

<p align="center">
  <a href="/LICENSE-MIT">MIT</a> or <a href="/LICENSE-APACHE">Apache-2.0</a> · Vogelleiche (100% Pure Blood <code>v0.0.25</code>)
</p>
