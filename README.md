<p align="center">
  <img src="docs/assets/vogelleiche-header.svg" alt="Vogelleiche" width="100%">
</p>

<p align="center">
  <a href="https://cinderflaer.github.io/Vogelleiche/"><img src="https://img.shields.io/badge/Live%20WASM32%20Demos-Play%20in%20Browser-e51e3b?style=flat-square" alt="Play Live WASM32 Demos in Browser"></a>
  <a href="/workspace.blood"><img src="https://img.shields.io/badge/100%25%20Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="100% Pure Blood v0.0.25"></a>
  <!-- BLOOD-STATS:START -->
  <a href="#engine-packages"><img src="https://img.shields.io/badge/Engine%20Packages-64%20%2B%206%20Ex-e51e3b?style=flat-square" alt="64 Engine Packages + 6 Examples"></a>
  <a href="/workspace.blood"><img src="https://img.shields.io/badge/Blood%20LOC-133,284-b8142c?style=flat-square" alt="133,284 lines of Pure Blood"></a>
  <a href="#engine-packages"><img src="https://img.shields.io/badge/WESL%20Shaders-168-7c0719?style=flat-square" alt="168 WESL Shaders"></a>
  <a href="#quick-start"><img src="https://img.shields.io/badge/Tests-513%2F513%20Passing-2f855a?style=flat-square" alt="513/513 Tests Passing"></a>
  <!-- BLOOD-STATS:END -->
  <a href="/workspace.blood"><img src="https://img.shields.io/badge/Pure%20Library-0%20Unsafe%20%C2%B7%200%20FFI%20%C2%B7%200%20Editor-2f855a?style=flat-square" alt="Pure Library Zero Unsafe Zero FFI Zero Editor"></a>
  <a href="https://github.com/cinderflaer/rust2blood"><img src="https://img.shields.io/badge/Transpiler-rust2blood%200.1.2-4a5568?style=flat-square" alt="rust2blood 0.1.2"></a>
  <a href="/LICENSE-MIT"><img src="https://img.shields.io/badge/License-MIT%20%2F%20Apache--2.0-3a7ca5?style=flat-square" alt="MIT / Apache-2.0 License"></a>
</p>

<p align="center">
  <a href="https://cinderflaer.github.io/Vogelleiche/"><strong>Live Browser Demos</strong></a> ·
  <a href="#write-a-game-in-blood">Write a Game in Blood</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="#examples">Examples</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#engine-packages">Packages</a> ·
  <a href="/CONTRIBUTING.md">Contributing</a> ·
  <a href="/CHANGELOG.md">Changelog</a> ·
  <a href="/docs/README.md">Docs</a>
</p>

<br>

**Vogelleiche** is a code-first, data-driven game engine and ECS library written in **100% Pure Blood `v0.0.25`** — built so you write games directly in **Blood** instead of Rust, with zero UI editor bloat, zero FFI, zero `std.Unsafe`, zero `TODO` stubs, and zero Rust/Cargo files anywhere in the repository.

> **Live Browser Demos:** Play all 3 Pure-Blood WebAssembly (`wasm32`, 640×360 HD) demos directly in your browser at **[cinderflaer.github.io/Vogelleiche](https://cinderflaer.github.io/Vogelleiche/)** — **Blood Arena** (Retro FPS Boomer-Shooter with Bunny-Hop, Slam-Storage, Rocket-Jump, Wall-Kick, Ground-Dash & Fullscreen Pointer Lock), **Space Arcade**, and **PBR 3D Orbit**.

> **Verified Workspace:** `64` engine library packages + `6` standalone runnable Blood examples (`533` `.blood` files · `133,284` lines of Pure Blood · `168` bundled `.wesl` shaders totaling `28,346` lines · `0` `.rs` files). Passes `blood test --all-reaching` (`513/513`), `blood check` (`ok`), `blood lint` (`0` findings), and compiles native `--release` ELF binaries plus the `89.8 KB` `wasm32` browser bundle cleanly.

<table width="100%">
  <tr>
    <td width="25%" valign="top">
      <strong>Write Games in Pure Blood</strong><br>
      Top-level <code>vogelleiche</code> SDK with <code>Game</code>, <code>FrameRenderer</code> (2D/3D/UI z-buffer, 5×7 pixel font, 24-bit TrueColor <code>▀</code>, PNG/BMP/PPM export), and 6 runnable Blood examples — including a **89.8 KB Pure-Blood WebAssembly (`wasm32`, 640×360 HD) browser bundle** with 3 playable games live on GitHub Pages.
    </td>
    <td width="25%" valign="top">
      <strong>Zero-Unsafe Typed ECS</strong><br>
      Generational <code>TypedStore&lt;T&gt;</code>, <code>TypedWorld</code>, <code>query1..3</code>, <code>BlobVec</code> on linear <code>OwningPtr</code>, <code>Observer</code>s + <code>ChildOf</code> bubbling, lifecycle <code>ComponentHooks</code>, and <code>ParallelScheduleExecutor</code>.
    </td>
    <td width="25%" valign="top">
      <strong>Codecs, OS Drivers &amp; 168 Shaders</strong><br>
      Pure-Blood <strong>PNG</strong> (zlib/DEFLATE), <strong>TrueType (.ttf)</strong> rasterizer, glTF 2.0/GLB, RON, WAV/PipeWire, Linux <code>evdev</code> gamepads, Wayland clipboard, live TCP VRP, PBR, and Solari ReSTIR.
    </td>
    <td width="25%" valign="top">
      <strong>Pure API / Library Only</strong><br>
      Zero UI editor — modular offline-compiling Blood game engine library (<code>caps: []</code> across all <code>63</code> library crates) with Flexbox/Grid in-game HUDs, audio, physics shapes, and VRP JSON-RPC.
    </td>
  </tr>
</table>

---

## Write a Game in Blood

Write your game directly in Pure Blood `v0.0.25` using the root [`workspace.blood`](/workspace.blood) and [`vogelleiche`](/crates/vogelleiche/README.md):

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

Requires **Blood `v0.0.25`** and **Clang 16+**. Every command runs directly in the repository root:

```sh
git clone https://github.com/cinderflaer/Vogelleiche.git
cd Vogelleiche

# Run all 513 unit & integration tests across all 70 workspace packages
blood test --all-reaching

# Type-check, ownership-check, and lint the entire Pure-Blood workspace
blood check && blood lint

# Build and run Pure-Blood game examples natively (with 24-bit TrueColor & PNG export)
# Compile Pure-Blood demos to WebAssembly (89.8 KB, 640x360 HD) and play in your browser
./scripts/build-web.sh && python3 -m http.server 8080 --directory web

# Or run native release binaries
blood build --release blood_arena.main -o /tmp/blood_arena && /tmp/blood_arena --soak 600 --save-dir /tmp/arena_out
blood build --release space_arcade.main -o /tmp/space_arcade && /tmp/space_arcade --ansi --save /tmp/space_arcade.png
blood build --release pbr_3d_scene.main -o /tmp/pbr_3d_scene && /tmp/pbr_3d_scene --ansi --save /tmp/pbr_3d.png
blood build --release hello_game.main -o /tmp/hello_game && /tmp/hello_game --ansi
```

---

## Examples

All **6** standalone Pure-Blood examples live under [`/examples`](/examples) and compile natively with `blood build --release`:

| Example | Entrypoint | Files | LOC | Tests | What It Demonstrates |
| :--- | :--- | ---: | ---: | ---: | :--- |
| [`hello_game`](/examples/hello_game/README.md) | `hello_game.main` | 3 | 170 | 1 | Minimal Pure-Blood game: `Game.new`, state transition, 2D sprite motion, pixel-font HUD, `--ansi` TrueColor & `--save` PNG/BMP/PPM |
| [`space_arcade`](/examples/space_arcade/README.md) | `space_arcade.main` | 3 | 347 | 1 | 40-frame 2D arcade simulation: ship controls, lasers, alien wave, `Aabb2d` collisions, pixel-font HUD, WAV synth SFX, `--ansi` & `--save` PNG/BMP/PPM |
| [`pbr_3d_scene`](/examples/pbr_3d_scene/README.md) | `pbr_3d_scene.main` | 3 | 306 | 1 | 3D PBR scene: procedural cuboid/sphere, `StandardMaterial`, clustered lighting, `RenderGraph` + Bloom/FXAA, Solari ReSTIR, GLB round-trip, `--ansi` & `--save` PNG/BMP/PPM |
| [`web_demos`](/examples/web_demos/README.md) | `wasm32 cdylib` (`89.8 KB`) | 7 | 2,848 | 3 | **Playable Browser Bundle (`web/`, [Play Live](https://cinderflaer.github.io/Vogelleiche/))**: 3 Pure-Blood 640×360 HD games compiled to WebAssembly (`BLOOD ARENA` Retro FPS + `SPACE ARCADE` 2D + `PBR 3D ORBIT`) with Fullscreen, Pointer Lock & Web Audio |
| [`blood_arena`](/examples/blood_arena/README.md) | `blood_arena.main` | 4 | 2,770 | 2 | **Retro First-Person Boomer-Shooter** (256×144 DDA raycaster, Bhop, Slam-Storage, Rocket-Jump, Wall-Kick, Grav-Flip, stereo WAV, RON save, live TCP VRP, 5,000+ FPS) |
| [`ecs_remote_ron`](/examples/ecs_remote_ron/README.md) | `ecs_remote_ron.main` | 3 | 213 | 1 | Headless engine tooling: ECS `World`, `Reflect`/`Reflect2`, VRP JSON-RPC 2.0 mutations, pretty RON round-trip & deterministic `CiTestingRunner` |

---

## Architecture

<p align="center">
  <img src="docs/assets/vogelleiche-architecture.svg" alt="Vogelleiche 100% Pure Blood v0.0.25 engine architecture" width="100%">
</p>

All `64` engine packages live under [`/crates/`](/crates) and share the root [`/workspace.blood`](/workspace.blood) pinned to `toolchain: "0.0.25"`. All `62` library crates declare `caps: []` and rely on Blood's zero-RC `buf<T>` buffers, linear ownership (`OwningPtr`, `MovingPtr<T>`, `MutexBox<T>`, `BufferedChannel<T>`), and explicit `needs`/`fails` effects.

---

## Engine Packages

All **64** Pure-Blood engine library packages on `main`:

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
| **3–4 · Kernel** | [`vogelleiche_reflect`](/crates/vogelleiche_reflect/README.md) | 9 | 4,442 | 7 | — | `TypePathTable`, `TypeInfo` (9 kinds), `CustomAttributes`, recursive `ReflectValue`/`Dynamic*`, `ParsedPath`, `TypeRegistry`, schema JSON bridge |
| **3–4 · Kernel** | [`vogelleiche_reflect2`](/crates/vogelleiche_reflect2/README.md) | 6 | 3,613 | 8 | — | v2 reflection metadata (`TypeMeta`, `TypeKind`, `StructMeta`/`EnumMeta`), safe `Reflect2Value` handles, `Reflect2Registry`, path access & patching, JSON codec |
| **3–4 · Kernel** | [`vogelleiche_ecs`](/crates/vogelleiche_ecs/README.md) | 27 | 8,611 | 42 | — | Generational `Entities`, `BlobVec`/`Table`/`SparseSet`, `Archetypes`, `World`, `Schedule`, `Observer` + `ChildOf` bubbling, `ComponentHooks`, `ParallelScheduleExecutor`, ergonomic `TypedStore<T>`/`TypedResource<T>`/`TypedWorld`/`query1..3` |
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
| **6 · Media & Assets** | [`vogelleiche_audio`](/crates/vogelleiche_audio/README.md) | 9 | 1,219 | 8 | — | `Volume`, `PlaybackSettings`, `SpatialListener`, RIFF WAV codec + disk export, stereo `AudioMixer`, PipeWire/ALSA playback adapter (`pw-play`/`aplay`) |
| **6 · Media & Assets** | [`vogelleiche_image`](/crates/vogelleiche_image/README.md) | 9 | 3,100 | 12 | — | `Image` (10 formats, blit, mipmaps), Pure-Blood **PNG** (zlib/DEFLATE Stored/Fixed/Dynamic Huffman + 5 filters), PPM/BMP/TGA codecs, guillotine atlas |
| **6 · Media & Assets** | [`vogelleiche_mesh`](/crates/vogelleiche_mesh/README.md) | 7 | 2,330 | 7 | — | `Mesh`, `VertexAttributeValues`, `Indices`, 11 procedural 2D/3D builders, flat/smooth normals, tangents, packed vertex buffers, skinning & morphs |
| **6 · Media & Assets** | [`vogelleiche_shader`](/crates/vogelleiche_shader/README.md) | 5 | 1,044 | 4 | — | `Shader` (WGSL/WESL/GLSL/SPIR-V), `ShaderPreprocessor` (`#ifdef`/`#if`/`#import` + cycle detection), `ShaderCache` with transitive invalidation |
| **6 · Media & Assets** | [`vogelleiche_scene`](/crates/vogelleiche_scene/README.md) | 9 | 2,547 | 5 | — | `DynamicScene` (JSON via `vogelleiche_reflect`), `Scene` world snapshots, `EntityMap`, `SceneSpawner` + hot-reload, composable `ScenePatch`/`SceneList` |
| **6 · Media & Assets** | [`vogelleiche_world_serialization`](/crates/vogelleiche_world_serialization/README.md) | 7 | 3,229 | 7 | — | Full Pure-Blood RON tokenizer/parser/formatter, `WorldFilter`, `DynamicWorldBuilder`, `WorldAssetLoader` & `WorldAssetSpawner` |
| **6 · Media & Assets** | [`vogelleiche_animation`](/crates/vogelleiche_animation/README.md) | 9 | 2,655 | 9 | — | `AnimationTargetId`, `KeyframeTrack` (linear/step/slerp/cubic Hermite), `AnimationClip`, `AnimationGraph` DAG + masks, `AnimationPlayer`, `AnimationTransitions` |
| **6 · Media & Assets** | [`vogelleiche_material`](/crates/vogelleiche_material/README.md) | 8 | 1,391 | 5 | — | `AlphaMode`, `RenderPhaseType`, `MaterialBindGroupLayout`, `MaterialPipelineKey`, `MaterialDescriptor`, `MaterialRegistry` |
| **6 · Media & Assets** | [`vogelleiche_text`](/crates/vogelleiche_text/README.md) | 12 | 4,071 | 9 | — | `Font`/`TextFont`, `TextPipeline` word-wrap & alignment, `FontAtlas`, Pure-Blood **TrueType (`.ttf`)** SFNT parser & anti-aliased Bezier glyph rasterizer, UTF-8 `TextEditBuffer` |
| **6 · Media & Assets** | [`vogelleiche_gltf`](/crates/vogelleiche_gltf/README.md) | 8 | 3,008 | 7 | — | glTF 2.0 JSON + GLB binary container parser, base64 data URIs, buffer/accessor decoders, PBR material, mesh, skin, camera & animation loader |
| **7–8 · Render & 3D** | [`vogelleiche_camera`](/crates/vogelleiche_camera/README.md) | 7 | 3,590 | 13 | — | Reverse-Z `Perspective`/`OrthographicProjection`, `Frustum`/`Aabb`/`Sphere` culling, `RenderLayers`, `VisibilityRange`, `Exposure`, `Camera` `world<->viewport` |
| **7–8 · Render & 3D** | [`vogelleiche_camera_controller`](/crates/vogelleiche_camera_controller/README.md) | 4 | 624 | 5 | — | `FreeCamera` (WASD + mouselook + sprint/damping) and `PanCamera` (2D drag/zoom/rotate) controllers |
| **7–8 · Render & 3D** | [`vogelleiche_extract`](/crates/vogelleiche_extract/README.md) | 4 | 1,245 | 3 | — | `MainEntity`/`RenderEntity` bidirectional `WorldSyncState`, `ExtractRule`, `ExtractSchedule` & `ExtractPipeline` |
| **7–8 · Render & 3D** | [`vogelleiche_input_focus`](/crates/vogelleiche_input_focus/README.md) | 5 | 1,418 | 4 | — | `InputFocus`, bubbling `FocusedInput`, modal `TabNavigation`, explicit + 8-octant geometric 2D `DirectionalNavigation` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos`](/crates/vogelleiche_gizmos/README.md) | 11 | 2,686 | 7 | — | `GizmoBuffer` (2D/3D lines, arrows, axes, shapes, grids, curves), 95-glyph Simplex Hershey stroke font, `GizmoConfigStore` & `GizmoAsset` |
| **7–8 · Render & 3D** | [`vogelleiche_gizmos_render`](/crates/vogelleiche_gizmos_render/README.md) | 6 | 759 | 4 | 2 | std140 `LineGizmoUniform`, `LineGizmoVertex`, miter/bevel/round joint tessellation, 2D/3D extraction & `2` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_picking`](/crates/vogelleiche_picking/README.md) | 7 | 2,476 | 9 | — | `PointerInput`, `HoverMap` + `Pickable` blocking, full click/drag `PointerEventState`, Möller–Trumbore `MeshRayCast` |
| **7–8 · Render & 3D** | [`vogelleiche_light`](/crates/vogelleiche_light/README.md) | 8 | 3,743 | 11 | — | `Ambient`/`Point`/`Spot`/`DirectionalLight`, `CascadeShadowConfig`, probes, Bruneton `Atmosphere`, `VolumetricFog`, 3D `ClusteredLightsGrid` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite`](/crates/vogelleiche_sprite/README.md) | 7 | 1,630 | 8 | — | `Anchor`, 9-slice & tiled `TextureSlicer`, `Sprite`, `Text2d`/`Text2dShadow`, `BoundingBox` & `AlphaThreshold` `pick_sprite` |
| **7–8 · Render & 3D** | [`vogelleiche_sprite_render`](/crates/vogelleiche_sprite_render/README.md) | 7 | 1,215 | 5 | 16 | `SpriteBatcher` z-sorting & texture batching, `Mesh2dUniform`, `ColorMaterial2d`, `TilemapChunkRender` & `16` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_render`](/crates/vogelleiche_render/README.md) | 10 | 3,407 | 11 | 11 | `RenderGraph` DAG, `Sorted`/`BinnedRenderPhase`, `DynamicUniformBuffer`, `SlabAllocator`, `PipelineCache`, `TextureCache`, `ViewTarget`, `11` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_core_pipeline`](/crates/vogelleiche_core_pipeline/README.md) | 8 | 1,236 | 5 | 13 | Core 2D/3D render graph nodes, depth/normal/motion prepass, deferred lighting, OIT, skybox, 7 tonemappers & `13` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_anti_alias`](/crates/vogelleiche_anti_alias/README.md) | 7 | 484 | 5 | 4 | `Fxaa`, `SmaaPreset`, `TemporalAntiAliasing` (Halton jitter), `ContrastAdaptiveSharpening` & `4` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_post_process`](/crates/vogelleiche_post_process/README.md) | 9 | 794 | 6 | 9 | `Bloom`, `DepthOfField`, `MotionBlur`, `AutoExposure`, `ChromaticAberration`, `Vignette`, `LensDistortion` & `9` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_pbr`](/crates/vogelleiche_pbr/README.md) | 8 | 1,817 | 9 | 84 | `StandardMaterial`, `MeshPipelineKey`, `DistanceFog`, SSAO/SSR, Cook-Torrance GGX BRDF, clustered lighting & `84` `.wesl` shaders |
| **7–8 · Render & 3D** | [`vogelleiche_solari`](/crates/vogelleiche_solari/README.md) | 7 | 1,102 | 5 | 19 | Realtime raytraced lighting: `SolariLighting`, `Pathtracer`, ReSTIR DI/GI `Reservoir`, `WorldCacheTable`, BLAS/TLAS bindings & `19` `.wesl` shaders |
| **9 · In-Game UI** | [`vogelleiche_ui`](/crates/vogelleiche_ui/README.md) | 10 | 5,081 | 10 | — | Pure-Blood deterministic Flexbox & CSS Grid `LayoutTree`, `Val`/`UiRect`/`Node`/`ComputedNode`, rounded hit-testing, gradients, `UiStack` |
| **9 · In-Game UI** | [`vogelleiche_ui_widgets`](/crates/vogelleiche_ui_widgets/README.md) | 11 | 2,231 | 8 | — | Headless accessible in-game widgets: `Button`, `Checkbox`, `RadioGroup`, `Slider`, `Scrollbar`, `MenuPopup`, `Popover`, `Activate`/`ValueChange<T>` |
| **9 · In-Game UI** | [`vogelleiche_ui_render`](/crates/vogelleiche_ui_render/README.md) | 7 | 1,037 | 4 | 7 | `ExtractedUiNode`, `UiBatcher` (z-stack, clip-rect & texture batching), 72B `UiVertex`, box-shadow/gradient/9-slice nodes & `7` `.wesl` shaders |
| **10 · Engine SDK & Tooling** | [`vogelleiche_remote`](/crates/vogelleiche_remote/README.md) | 11 | 4,498 | 9 | — | Vogelleiche Remote Protocol (VRP): JSON-RPC 2.0 router, live `VrpTcpListener` HTTP/1.1 TCP server & client (`std.sys.Net`), OpenRPC 1.3.2 & watch deltas |
| **10 · Engine SDK & Tooling** | [`vogelleiche_dev_tools`](/crates/vogelleiche_dev_tools/README.md) | 9 | 2,067 | 7 | 3 | `FpsOverlayPlugin` + rolling frame-time graph, `StateTransitionLogger`, `DebugPickingPlugin`, screenshot/record, `CiTestingPlugin` & `3` `.wesl` shaders |
| **10 · Engine SDK & Tooling** | [`vogelleiche_internal`](/crates/vogelleiche_internal/README.md) | 4 | 983 | 4 | — | Umbrella engine integration: `DefaultPlugins` (46 plugins), `MinimalPlugins`, `EnginePreset` (`Headless`/`Minimal`/`Default2d`/`Default3d`/`Full`) & `EngineContext` |
| **10 · Engine SDK & Tooling** | [`vogelleiche_dylib`](/crates/vogelleiche_dylib/README.md) | 3 | 323 | 2 | — | Dynamic-linking facade, `DylibAbiVersion`, compatibility verification & 40-subsystem export manifest |
| **10 · Engine SDK & Tooling** | [`vogelleiche_web`](/crates/vogelleiche_web/README.md) | 6 | 679 | 4 | — | Freestanding Pure-Blood WebAssembly (`wasm32-unknown-unknown`) runtime: zero-`libm` trig, zero-alloc RGBA `u32` canvas + 5×7 font, `@repr(C)` input & SFX ring buffer |
| **10 · Engine SDK & Tooling** | [`vogelleiche`](/crates/vogelleiche/README.md) | 8 | 1,986 | 9 | — | Top-level Blood Game Engine SDK: ergonomic `Game` facade, `FrameRenderer` (2D/3D/UI z-buffer, 5×7 pixel font, 24-bit ANSI TrueColor `▀`, PNG/BMP/PPM export) & E2E smoke |
| **Examples** | **6 Standalone Blood Examples** | **26** | **6,654** | **9** | `web_demos` (WASM32), `blood_arena`, `hello_game`, `space_arcade`, `pbr_3d_scene`, `ecs_remote_ron` |
| **Total** | **64 Library Packages + 6 Examples** | **533** | **133,284** | **513** | **168** | `blood test --all-reaching` (`513/513`) · `blood check` OK · `blood lint` (`0` findings) · `wasm32` (`89.8 KB`) |

---

## Repository Layout

```text
Vogelleiche/
├── workspace.blood              # Root Pure Blood v0.0.25 workspace (crates/*, examples/*)
├── crates/
│   └── vogelleiche*/            # 63 Pure-Blood engine library packages + 168 .wesl shaders
├── examples/
│   ├── blood_arena/             # Retro FPS Boomer-Shooter (DDA raycaster, Bhop/Slam-Storage/Rocket-Jump/Wall-Kick/Grav-Flip)
│   ├── hello_game/              # Minimal Blood game loop + 2D sprite & pixel-font HUD
│   ├── space_arcade/            # 2D arcade game + AABB collision + WAV synth + TrueColor/PNG output
│   ├── pbr_3d_scene/            # 3D PBR + clustered light + Solari ReSTIR + GLB + TrueColor/PNG output
│   └── ecs_remote_ron/          # ECS + Reflect2 + VRP JSON-RPC 2.0 + RON + CiTesting
├── web/                         # Playable Browser Host (index.html, vogelleiche_web.js, dist/vogelleiche_demos.wasm)
├── scripts/build-web.sh         # One-command Blood -> wasm32-unknown-unknown release build
├── docs/
│   ├── README.md                # Documentation index
│   └── assets/                  # Header & architecture SVGs
├── CONTRIBUTING.md              # Pure-Blood contributor & gate guidelines
├── SECURITY.md                  # Safety invariants & vulnerability reporting
├── CHANGELOG.md                 # Release changelog
├── LICENSE-APACHE
└── LICENSE-MIT
```

---

<p align="center">
  <a href="/LICENSE-MIT">MIT</a> or <a href="/LICENSE-APACHE">Apache-2.0</a> · Vogelleiche (100% Pure Blood <code>v0.0.25</code>)
</p>
