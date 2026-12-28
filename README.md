<p align="center">
  <img src="docs/assets/vogelleiche-header.svg" alt="Vogelleiche" width="100%">
</p>

<p align="center">
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25"></a>
  <!-- BLOOD-STATS:START -->
  <a href="/blood/README.md"><img src="https://img.shields.io/badge/Blood%20Packages-24-e51e3b?style=flat-square" alt="24 Pure Blood Packages"></a>
  <a href="/blood/workspace.blood"><img src="https://img.shields.io/badge/Blood%20LOC-40,320-b8142c?style=flat-square" alt="40,320 lines of Pure Blood"></a>
  <a href="#quick-start"><img src="https://img.shields.io/badge/Tests-202%2F202%20Passing-2f855a?style=flat-square" alt="202/202 Tests Passing"></a>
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

> **Status:** `24` Blood packages (`189` `.blood` files, `40,320` lines) compile cleanly on Blood `v0.0.25` with `202/202` passing workspace tests, `ok: check`, `0` `blood lint` findings, and `0` stray upstream references inside `blood/crates/`. Waves 0, 1, 2, 5, plus Reflection Core and the ECS Kernel are complete; Waves 6–10 (Assets, Media, Render, PBR, UI, Inspector) are queued next.

<table width="100%">
  <tr>
    <td width="25%" valign="top">
      <strong>Zero-Unsafe ECS Kernel</strong><br>
      <code>vogelleiche_ecs</code> implements generational entities, change ticks, <code>BlobVec</code> on linear <code>OwningPtr</code>, archetypes, queries, events, and Kahn schedules with <code>0</code> unsafe blocks.
    </td>
    <td width="25%" valign="top">
      <strong>40,320 LOC Pure Blood</strong><br>
      <code>24</code> workspace packages across <code>189</code> <code>.blood</code> files — covering math, curves, 2D/3D shapes, 13 color spaces, reflection, app lifecycle, state machines, time, transforms, and input.
    </td>
    <td width="25%" valign="top">
      <strong>Strict Compiler Gates</strong><br>
      Every merge into <code>main</code> passes <code>blood test</code> (<code>202/202</code>), <code>blood check</code>, and <code>blood lint</code> (<code>0</code> findings) inside isolated git worktrees with zero <code>TODO</code> stubs.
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

# Run all 202 workspace unit tests across all 24 packages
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

All **24** ported packages currently live on `main` (see [`/blood/README.md`](/blood/README.md) for the full dependency graph):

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
| **Total** | **24 Pure Blood Packages** | **189** | **40,320** | **202** | `blood test` (`202/202`) · `blood check` OK · `blood lint` (`0` findings) |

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
| **Wave 6** | Assets, Scene, Media, Text & Window (`asset`, `gilrs`, `audio`, `image`, `mesh`, `scene`, `shader`, `animation`, `material`, `text`, `window`) | **Next** |
| **Wave 7–8** | Camera, Picking, Gizmos, Render Core, PBR, glTF, Solari & Windowing (+ 28.5k LOC `.wesl` shaders) | Queued |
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
│       └── vogelleiche_*/       # 24 ported Pure-Blood packages (+ per-package README.md)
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
