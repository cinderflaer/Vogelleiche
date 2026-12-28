<p align="center">
  <img src="docs/assets/vogelleiche-header.svg" alt="Vogelleiche" width="100%">
</p>

<p align="center">
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25"></a>
  <!-- BLOOD-STATS:START -->
  <a href="/blood/README.md"><img src="https://img.shields.io/badge/Blood%20Packages-44-e51e3b?style=flat-square" alt="44 Pure Blood Packages"></a>
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Blood%20LOC-84,657-b8142c?style=flat-square" alt="84,657 lines of Pure Blood"></a>
  <a href="#quick-start"><img src="https://img.shields.io/badge/Tests-347%2F347%20Passing-2f855a?style=flat-square" alt="347/347 Tests Passing"></a>
  <!-- BLOOD-STATS:END -->
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Safety-0%20Unsafe%20%C2%B7%20caps%3A%20%5B%5D-2f855a?style=flat-square" alt="Zero Unsafe caps empty"></a>
  <a href="https://github.com/cinderflaer/rust2blood"><img src="https://img.shields.io/badge/Transpiler-rust2blood%200.1.0-4a5568?style=flat-square" alt="rust2blood 0.1.0"></a>
  <a href="/LICENSE-MIT"><img src="https://img.shields.io/badge/License-MIT%20%2F%20Apache--2.0-3a7ca5?style=flat-square" alt="MIT / Apache-2.0 License"></a>
</p>

<p align="center">
  <a href="#quick-start">Quick Start</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#workspace-packages">Packages</a> ·
  <a href="#porting-progress">Porting Progress</a> ·
  <a href="#transpilation--verification">Transpilation</a> ·
  <a href="/docs/README.md">Docs</a>
</p>

<br>

**Vogelleiche** is a data-driven game engine and ECS framework rewritten piece by piece in **Pure Blood `v0.0.25`** under [`/blood`](/blood) — starting from a clean single-commit Rust snapshot under [`/crates`](/crates) that remains in-tree as a runnable reference oracle for behavior and differential verification. Every ported package under `blood/crates/vogelleiche_*` compiles with zero `std.Unsafe`, zero `TODO` stubs, and `caps: []`.

> **Status:** `44` Blood packages (`346` `.blood` files, `84,657` lines, `11` bundled `.wesl` shaders) compile cleanly on Blood `v0.0.25` with `347/347` passing workspace tests, `ok: check`, `0` `blood lint` findings, and `0` stray upstream references inside `blood/crates/`. Waves 0, 1, 2, 5, 6, and 7 — plus Reflection Core and the ECS Kernel — are complete; Waves 8–10 (Render Pipelines, PBR, glTF, UI, Inspector) are queued next.

<table width="100%">
  <tr>
    <td width="25%" valign="top">
      <strong>Zero-Unsafe ECS Kernel</strong><br>
      <code>vogelleiche_ecs</code> implements generational entities, change ticks, <code>BlobVec</code> on linear <code>OwningPtr</code>, archetypes, queries, events, and Kahn schedules with <code>0</code> unsafe blocks.
    </td>
    <td width="25%" valign="top">
      <strong>84,657 LOC Pure Blood</strong><br>
      <code>44</code> workspace packages across <code>346</code> <code>.blood</code> files — covering foundation, math, color, reflection, ECS, app, input, assets, scenes, meshes, shaders, cameras, picking, lights, sprites, gizmos, RON serialization, and render core.
    </td>
    <td width="25%" valign="top">
      <strong>Strict Compiler Gates</strong><br>
      Every merge into <code>main</code> passes <code>blood test</code> (<code>347/347</code>), <code>blood check</code>, and <code>blood lint</code> (<code>0</code> findings) inside isolated git worktrees with zero <code>TODO</code> stubs.
    </td>
    <td width="25%" valign="top">
      <strong>Transpiler + Oracle Tree</strong><br>
      Bootstrapped with Pure-Blood <a href="https://github.com/cinderflaer/rust2blood"><code>rust2blood 0.1.0</code></a> and manually hardened into idiomatic Blood <code>v0.0.25</code> against the preserved Rust reference tree.
    </td>
  </tr>
</table>

---

## Quick Start

Requires **Blood `v0.0.25`** and **Clang 16+**.

```sh
git clone https://github.com/cinderflaer/Vogelleiche.git
cd Vogelleiche/blood

# Run all 347 workspace unit tests across all 44 packages
blood test

# Type-check, ownership-check, and lint the entire Blood workspace
blood check && blood lint
```

<details>
<summary><strong>Targeted Package Checks &amp; <code>rust2blood</code> Workflow</strong></summary>
<br>

Run tests or checks for a single package inside `blood/`:

```sh
blood test crates/vogelleiche_ecs
blood test crates/vogelleiche_math
blood test crates/vogelleiche_color
blood check crates/vogelleiche_app
blood lint --json
```

Transpile an upcoming Rust reference crate with [`rust2blood`](https://github.com/cinderflaer/rust2blood) before manual Blood `v0.0.25` hardening:

```sh
rust2blood workspace crates/bevy_mesh/Cargo.toml /tmp/vl_mesh --namespace vogelleiche_mesh --json
```

</details>

---

## Architecture

<p align="center">
  <img src="docs/assets/vogelleiche-architecture.svg" alt="Vogelleiche Pure Blood v0.0.25 workspace architecture" width="100%">
</p>

All ported engine packages live under [`/blood/crates/`](/blood/crates) and share a single [`/blood/workspace.blood`](/blood/workspace.blood) pinned to `toolchain: "0.0.25"`. Each package declares `caps: []` and relies on Blood's zero-RC `buf<T>` buffers, linear ownership (`OwningPtr`, `MovingPtr<T>`, `MutexBox<T>`, `BufferedChannel<T>`), and explicit `needs`/`fails` effects.

---

## Workspace Packages

All **44** ported packages currently live on `main` (see [`/blood/README.md`](/blood/README.md) for the full dependency graph):

| Layer | Package | Files | LOC | Tests | Responsibilities |
| :--- | :--- | ---: | ---: | ---: | :--- |
| **0–1 · Foundation** | [`vogelleiche_android`](/blood/crates/vogelleiche_android/README.md) | 2 | 27 | 1 | Android platform target probe and `AndroidAppHandle` |
| **0–1 · Foundation** | [`vogelleiche_annotations`](/blood/crates/vogelleiche_annotations/README.md) | 3 | 168 | 3 | Standard reflection metadata (`ValueRange`, `Step`, `Precision`, `Unit`, `ReadOnly`, `Tooltip`, `DisplayName`, `SerializedAs`) |
| **0–1 · Foundation** | [`vogelleiche_bsn`](/blood/crates/vogelleiche_bsn/README.md) | 8 | 1,448 | 6 | Zero-dependency BSN scene lexer, span tracker, AST, `ParseStream`, and recursive-descent parser |
| **0–1 · Foundation** | [`vogelleiche_fuzzy`](/blood/crates/vogelleiche_fuzzy/README.md) | 3 | 872 | 20 | DP subsequence fuzzy matcher, Unicode case folding (incl. final sigma), ranking, and highlight `segments` |
| **0–1 · Foundation** | [`vogelleiche_platform`](/blood/crates/vogelleiche_platform/README.md) | 11 | 1,530 | 22 | `Instant`/`Duration`, `FixedState`/FNV hashing, `HashMap`/`HashSet`/`AlignedVec`/`TypeId`, `OnceCell`/`Atomic*`/`MutexBox`, XDG `dirs` |
| **0–1 · Foundation** | [`vogelleiche_ptr`](/blood/crates/vogelleiche_ptr/README.md) | 3 | 1,232 | 8 | Bounds- and alignment-checked `Ptr`/`PtrMut`, linear `OwningPtr`/`MovingPtr<T>`, `ThinSlicePtr<T>`, alignment math |
| **0–1 · Foundation** | [`vogelleiche_tasks`](/blood/crates/vogelleiche_tasks/README.md) | 7 | 1,085 | 14 | `Task<T>`, `TaskPool`, thread assignment policy, `Compute`/`AsyncCompute`/`IoTaskPool`, `par_chunk_map`, `TaskScope` |
| **0–1 · Foundation** | [`vogelleiche_utils`](/blood/crates/vogelleiche_utils/README.md) | 11 | 1,315 | 11 | `MemorySize`, `BloomFilter`, `Parallel<T>`, linear `BufferedChannel<T>`, `DebugName`/`ShortName`, `OnceFlag`, `AtomicId`, `PreHashMap` |
| **2–5 · Math & Color** | [`vogelleiche_math`](/blood/crates/vogelleiche_math/README.md) | 16 | 4,732 | 15 | `Vec2/3/4`, `IVec`/`UVec`/`BVec`, `Mat2/3/4`, `Quat`, `Affine2/3A`, `Rot2`, `Dir2/3`, `Isometry2d/3d`, `Rect`/`IRect`/`URect`, `Compass`, `AspectRatio`, `FloatOrd` |
| **2–5 · Math & Color** | [`vogelleiche_curve`](/blood/crates/vogelleiche_curve/README.md) | 8 | 1,788 | 4 | `Interval`, `Curve<T>`, 39 `EaseFunction` variants, `SampleAutoCurve`, cubic splines (Bezier, Hermite, Catmull-Rom, B-Spline), adaptors |
| **2–5 · Math & Color** | [`vogelleiche_shape`](/blood/crates/vogelleiche_shape/README.md) | 9 | 2,191 | 5 | `Ray2d`/`3d`, `HalfSpace`, `ViewFrustum`, 2D/3D geometric primitives (`Measured2d/3d`, `Inset`), `Aabb2d/3d`, `BoundingCircle/Sphere`, `RayCast2d/3d` |
| **2–5 · Math & Color** | [`vogelleiche_color`](/blood/crates/vogelleiche_color/README.md) | 24 | 5,445 | 12 | All 13 color spaces (`Srgba`–`Xyza`), exact `okcolor_convert` gamut mapping, unified `Color` enum, `Alpha`/`Mix`/`Luminance`/`Hue`, 434 Basic/CSS/Tailwind colors |
| **2–3 · Kernel** | [`vogelleiche_reflect`](/blood/crates/vogelleiche_reflect/README.md) | 9 | 4,442 | 7 | `TypePathTable`, `TypeInfo` (9 kinds), `CustomAttributes`, recursive `ReflectValue`/`Dynamic*`, `ParsedPath`, `TypeRegistry`, schema JSON bridge |
| **2–3 · Kernel** | [`vogelleiche_ecs`](/blood/crates/vogelleiche_ecs/README.md) | 19 | 5,025 | 25 | Generational `Entities`, wrapping `Tick` change detection, `Components`, `BlobVec`, `SparseSet`, `Table`, `Archetypes`, `World`, `CommandQueue`, `QueryFilter`, `Events<E>`, `Schedule`, `hierarchy` |
| **4–6 · Runtime** | [`vogelleiche_app`](/blood/crates/vogelleiche_app/README.md) | 9 | 1,921 | 8 | `App`, `SubApp`, `Plugin`/`PluginGroupBuilder`, `MainScheduleOrder`, `AppExit`, `ScheduleRunnerPlugin`, `TaskPoolPlugin` |
| **4–6 · Runtime** | [`vogelleiche_state`](/blood/crates/vogelleiche_state/README.md) | 8 | 1,165 | 6 | `State<S>`, `NextState<S>`, `StateMachine<S>`, `OnEnter`/`OnExit`/`OnTransition`, `DespawnOnExit`/`Enter`, `ComputedStateMachine`, `SubStateMachine` |
| **4–6 · Runtime** | [`vogelleiche_time`](/blood/crates/vogelleiche_time/README.md) | 8 | 1,297 | 8 | `TimeCore`, `RealTime`, `VirtualTime`, `FixedTime`, `Timer`, `Stopwatch`, `TimeUpdateStrategy` |
| **4–6 · Runtime** | [`vogelleiche_transform`](/blood/crates/vogelleiche_transform/README.md) | 5 | 1,011 | 3 | `Transform`, `GlobalTransform`, `TransformTreeChanged`, hierarchy BFS `propagate_transforms` |
| **4–6 · Runtime** | [`vogelleiche_input`](/blood/crates/vogelleiche_input/README.md) | 9 | 1,385 | 5 | `ButtonInput<T>`, `Axis<T>`, `KeyCode`/`Key`, mouse, multi-touch `Touches`, `Gamepad`/`GamepadSettings`, gestures |
| **4–6 · Runtime** | [`vogelleiche_log`](/blood/crates/vogelleiche_log/README.md) | 3 | 456 | 4 | `Level`, module-prefix `LogFilter`, `LogRecord`, `RingLogBuffer`, `LogSink`, `log_once` |
| **4–6 · Runtime** | [`vogelleiche_a11y`](/blood/crates/vogelleiche_a11y/README.md) | 3 | 389 | 4 | `AccessibilityRequested`, `AccessibilityNode`, `ActionRequestQueue`, `AccessibilitySystems` |
| **4–6 · Runtime** | [`vogelleiche_settings`](/blood/crates/vogelleiche_settings/README.md) | 3 | 620 | 4 | `SettingValue`, `SettingsStore` (TOML + `VOGELLEICHE_SETTINGS_DIR` + `std.sys.Fs` persistence) |
| **4–6 · Runtime** | [`vogelleiche_diagnostic`](/blood/crates/vogelleiche_diagnostic/README.md) | 5 | 555 | 4 | `DiagnosticPath`, bounded-history `Diagnostic` (EMA/average), `DiagnosticsStore`, wrapping `FrameCount` |
| **4–6 · Runtime** | [`vogelleiche_clipboard`](/blood/crates/vogelleiche_clipboard/README.md) | 3 | 221 | 3 | `Clipboard`, `ClipboardContent`, pluggable `ClipboardBackend` |
| **7–9 · Media & Assets** | [`vogelleiche_asset`](/blood/crates/vogelleiche_asset/README.md) | 15 | 2,971 | 15 | `AssetId`/`AssetPath`, generational `Handle`/`Assets<A>`, `MemoryAssetReader`/`FsAssetReader`, `AssetServer`, dependency tracking & hot-reload |
| **7–9 · Media & Assets** | [`vogelleiche_gilrs`](/blood/crates/vogelleiche_gilrs/README.md) | 6 | 796 | 3 | `GamepadMapping`, `RumbleQueue`, `GilrsBackend` & `GilrsPlugin` syncing directly into `vogelleiche_input.Gamepad` |
| **7–9 · Media & Assets** | [`vogelleiche_audio`](/blood/crates/vogelleiche_audio/README.md) | 7 | 1,088 | 6 | `Volume` (linear/dB), `PlaybackSettings`, `SpatialListener`/panning, RIFF WAV PCM codec, `AudioSink`, stereo software `AudioMixer` |
| **7–9 · Media & Assets** | [`vogelleiche_image`](/blood/crates/vogelleiche_image/README.md) | 7 | 1,966 | 6 | `Image` (10 formats, color conversion, blit, linear mipmaps), PPM/BMP/TGA codecs, `TextureAtlasLayout`, guillotine `DynamicTextureAtlasBuilder` |
| **7–9 · Media & Assets** | [`vogelleiche_mesh`](/blood/crates/vogelleiche_mesh/README.md) | 7 | 2,330 | 7 | `Mesh`, `VertexAttributeValues`, `Indices`, 11 procedural 2D/3D builders, flat/smooth normals, tangents, packed vertex buffers, skinning & morphs |
| **7–9 · Media & Assets** | [`vogelleiche_scene`](/blood/crates/vogelleiche_scene/README.md) | 9 | 2,547 | 5 | `DynamicScene` (JSON via `vogelleiche_reflect`), `Scene` world snapshots, `EntityMap`, `SceneSpawner` + hot-reload, composable `ScenePatch`/`SceneList` |
| **7–9 · Media & Assets** | [`vogelleiche_shader`](/blood/crates/vogelleiche_shader/README.md) | 5 | 1,044 | 4 | `Shader` (WGSL/WESL/GLSL/SPIR-V), `ShaderPreprocessor` (`#ifdef`/`#if`/`#import` + cycle detection), `ShaderCache` with transitive invalidation |
| **7–9 · Media & Assets** | [`vogelleiche_animation`](/blood/crates/vogelleiche_animation/README.md) | 9 | 2,655 | 9 | `AnimationTargetId`, `KeyframeTrack` (linear/step/slerp/cubic Hermite), `AnimationClip`, `AnimationGraph` DAG + masks, `AnimationPlayer`, `AnimationTransitions`, `AnimationEvaluator` |
| **7–9 · Media & Assets** | [`vogelleiche_material`](/blood/crates/vogelleiche_material/README.md) | 8 | 1,391 | 5 | `AlphaMode`, `RenderPhaseType`, `MaterialBindGroupLayout`, `MaterialPipelineKey`, `MaterialDescriptor`, `MaterialRegistry` |
| **7–9 · Media & Assets** | [`vogelleiche_text`](/blood/crates/vogelleiche_text/README.md) | 10 | 2,580 | 6 | `Font`/`TextFont`, `TextPipeline` multi-line word-wrap & alignment, `FontAtlas`/`FontAtlasSet`, `TextMasking`, UTF-8-safe `TextEditBuffer` |
| **7–9 · Media & Assets** | [`vogelleiche_window`](/blood/crates/vogelleiche_window/README.md) | 8 | 1,545 | 6 | `Window`, `WindowResolution` DPI scaling, `CursorOptions`/35 cursor icons, `Monitor`/`VideoMode`, safe `RawHandleWrapper`, all window events & `WindowPlugin` |
| **10–12 · Render & Scene** | [`vogelleiche_camera`](/blood/crates/vogelleiche_camera/README.md) | 7 | 3,590 | 13 | Reverse-Z `Perspective`/`OrthographicProjection`, `Frustum`/`Aabb`/`Sphere` culling, `RenderLayers`, `VisibilityRange`, `Exposure`, `Camera` `world<->viewport` |
| **10–12 · Render & Scene** | [`vogelleiche_extract`](/blood/crates/vogelleiche_extract/README.md) | 4 | 1,245 | 3 | `MainEntity`/`RenderEntity` bidirectional `WorldSyncState`, `ExtractRule`, `ExtractSchedule` & `ExtractPipeline` |
| **10–12 · Render & Scene** | [`vogelleiche_gizmos`](/blood/crates/vogelleiche_gizmos/README.md) | 11 | 2,686 | 7 | `GizmoBuffer` (2D/3D lines, arrows, axes, shapes, grids, curves), 95-glyph Simplex Hershey stroke font, `GizmoConfigStore` & `GizmoAsset` |
| **10–12 · Render & Scene** | [`vogelleiche_input_focus`](/blood/crates/vogelleiche_input_focus/README.md) | 5 | 1,418 | 4 | `InputFocus`, bubbling `FocusedInput`, modal `TabNavigation`, explicit + 8-octant geometric 2D `DirectionalNavigation` |
| **10–12 · Render & Scene** | [`vogelleiche_light`](/blood/crates/vogelleiche_light/README.md) | 8 | 3,743 | 11 | `Ambient`/`Point`/`Spot`/`DirectionalLight`, `CascadeShadowConfig`, probes, Bruneton `Atmosphere`, `VolumetricFog`, 3D `ClusteredLightsGrid` |
| **10–12 · Render & Scene** | [`vogelleiche_picking`](/blood/crates/vogelleiche_picking/README.md) | 7 | 2,476 | 9 | `PointerInput`, `HoverMap` + `Pickable` blocking, full click/drag `PointerEventState`, Möller–Trumbore `MeshRayCast` |
| **10–12 · Render & Scene** | [`vogelleiche_render`](/blood/crates/vogelleiche_render/README.md) | 10 | 3,407 | 11 | `RenderGraph` DAG, `Sorted`/`BinnedRenderPhase`, `DynamicUniformBuffer`, `SlabAllocator`, `PipelineCache`, `TextureCache`, `ViewTarget`, 11 `.wesl` shaders |
| **10–12 · Render & Scene** | [`vogelleiche_sprite`](/blood/crates/vogelleiche_sprite/README.md) | 7 | 1,630 | 8 | `Anchor`, 9-slice & tiled `TextureSlicer`, `Sprite`, `Text2d`/`Text2dShadow`, `BoundingBox` & `AlphaThreshold` `pick_sprite` |
| **10–12 · Render & Scene** | [`vogelleiche_world_serialization`](/blood/crates/vogelleiche_world_serialization/README.md) | 7 | 3,229 | 7 | Full Pure-Blood RON tokenizer/parser/formatter, `WorldFilter`, `DynamicWorldBuilder`, `WorldAssetLoader` & `WorldAssetSpawner` |
| **Total** | **44 Pure Blood Packages** | **346** | **84,657** | **347** | `blood test` (`347/347`) · `blood check` OK · `blood lint` (`0` findings) · `11` `.wesl` shaders |

---

## Porting Progress

<details>
<summary><strong>Wave Breakdown (Waves 0–10)</strong></summary>
<br>

| Wave | Scope | Status |
| :--- | :--- | :--- |
| **Wave 0** | `blood/workspace.blood` (`v0.0.25`), `rust2blood` pipeline, upstream CI removed | **Done** |
| **Wave 1** | Foundation (`android`, `annotations`, `bsn`, `fuzzy`, `platform`, `ptr`, `tasks`, `utils`) | **Done (`8/8`)** |
| **Wave 2** | Math, Geometry & Color (`math`, `curve`, `shape`, `color`) | **Done (`4/4`)** |
| **Wave 3** | Reflection Core (`reflect`) + Blood `@deriver` replacements for Rust proc-macros | **Core done** (`reflect2` & `@deriver` queued) |
| **Wave 4** | ECS Kernel (`ecs`: entities, ticks, storage, archetypes, world, queries, events, schedules, hierarchy) | **Core done** (observers/hooks/parallel executor queued) |
| **Wave 5** | App, Runtime & Input (`app`, `state`, `time`, `transform`, `input`, `log`, `a11y`, `settings`, `diagnostic`, `clipboard`) | **Done (`10/10`)** |
| **Wave 6** | Assets, Scene, Media, Text & Window (`asset`, `gilrs`, `audio`, `image`, `mesh`, `scene`, `shader`, `animation`, `material`, `text`, `window`) | **Done (`11/11`)** |
| **Wave 7** | Camera, Extract, Gizmos, Picking, World Serialization, Input Focus, Light, Sprite & Render Core (`9/9` + 11 `.wesl`) | **Done (`9/9`)** |
| **Wave 8** | Render Pipelines, PBR, glTF, Anti-Alias, Post-Process, Solari & Windowing (+ 25.3k LOC `.wesl` shaders) | **Next** |
| **Wave 9–10** | UI Stack (`ui`, `ui_widgets`, `ui_render`, `feathers`), DevTools, Remote, Inspector & Umbrella | Queued |

</details>

---

## Transpilation & Verification

- **Primary Transpiler:** [`rust2blood 0.1.0`](https://github.com/cinderflaer/rust2blood) (Pure Blood `v0.0.25`) performs fast workspace-level Rust-to-Blood translation before manual Blood hardening.
- **Preserved Rust Reference:** [`/crates`](/crates) stays untouched as the behavioral oracle alongside [`/blood`](/blood).
- **Mandatory Gates:** Every wave runs `blood test && blood check && blood lint` across the entire workspace before merging into `main`.

---

## Repository Layout

```text
Vogelleiche/
├── blood/                       # Pure Blood v0.0.25 workspace (Vogelleiche engine)
│   ├── workspace.blood          # Pinned toolchain: "0.0.25", members: ["crates/*"]
│   ├── README.md                # Blood workspace index & dependency overview
│   └── crates/
│       └── vogelleiche_*/       # 44 ported Pure-Blood packages (+ per-package README.md)
├── docs/
│   ├── README.md                # Documentation index
│   └── assets/                  # Header & architecture SVGs
├── crates/                      # Untouched Rust reference oracle (upstream snapshot)
├── examples/                    # Reference examples
├── LICENSE-APACHE
└── LICENSE-MIT
```

---

<p align="center">
  <a href="/LICENSE-MIT">MIT</a> or <a href="/LICENSE-APACHE">Apache-2.0</a> · Vogelleiche (Pure Blood <code>v0.0.25</code>)
</p>
