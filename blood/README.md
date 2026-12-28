# Vogelleiche Blood Workspace

100% Pure-Blood `v0.0.25` workspace for the **Vogelleiche** engine ([`workspace.blood`](/blood/workspace.blood)).

- **Packages:** `65` (`vogelleiche` + `64` `vogelleiche_*` libraries)
- **Files / LOC:** `498` `.blood` files · `121,709` lines · `171` bundled `.wesl` shaders (`28,489` lines)
- **Verification:** `467/467` tests passing · `blood check` OK · `0` `blood lint` findings · `0` `std.Unsafe` · `0` `TODO` stubs · `0` `.rs` files

## Commands

Run from [`/blood`](/blood):

```sh
blood test --all-reaching                  # Run all 467 workspace tests
blood check                                # Typecheck & ownership check all 65 packages
blood lint                                 # Soundness, style & dead-code lints
blood build vogelleiche.main -o /tmp/vl    # Compile native headless E2E smoke binary
blood test vogelleiche_ecs                 # Target a single package
```

## Dependency Layers

```text
Layer 0–1 · Foundation (Zero internal deps)
  vogelleiche_android · vogelleiche_annotations · vogelleiche_bsn · vogelleiche_fuzzy
  vogelleiche_platform · vogelleiche_ptr · vogelleiche_tasks · vogelleiche_utils

Layer 2 · Math, Geometry & Color
  vogelleiche_math ──▶ vogelleiche_curve
                   └──▶ vogelleiche_shape
  vogelleiche_color (standalone)

Layer 3–4 · ECS & Reflection Kernel
  vogelleiche_reflect  ── depends on annotations, platform, utils
  vogelleiche_reflect2 ── depends on annotations, platform, ptr, reflect, utils
  vogelleiche_ecs      ── depends on ptr, platform, utils, tasks

Layer 5 · Runtime & Input
  vogelleiche_app · state · time · transform · input · log · a11y · settings · diagnostic · clipboard

Layer 6 · Assets, Media, Scene, Text, Windowing & glTF
  vogelleiche_asset · window · winit · gilrs · audio · image · mesh · shader
  vogelleiche_scene · world_serialization · animation · material · text · gltf

Layer 7–8 · Rendering, PBR, Post-FX & Raytracing (158 .wesl shaders)
  vogelleiche_camera · camera_controller · extract · input_focus · gizmos · gizmos_render
  vogelleiche_picking · light · sprite · sprite_render · render · core_pipeline
  vogelleiche_anti_alias · post_process · pbr · solari

Layer 9 · UI Stack & Feathers (10 .wesl shaders)
  vogelleiche_ui · ui_widgets · ui_render · feathers

Layer 10 · Remote, Tooling & Engine Facade (3 .wesl shaders)
  vogelleiche_remote · dev_tools · inspector · internal · dylib · vogelleiche
```

## Packages

| Package | Files | LOC | Tests | `.wesl` | Internal Deps | Docs |
| :--- | ---: | ---: | ---: | ---: | :--- | :--- |
| `vogelleiche` | 4 | 424 | 2 | — | `internal`, `dylib`, `app`, `color`, `dev_tools`, `ecs`, `feathers`, `inspector`, `math`, `mesh`, `pbr`, `platform`, `reflect`, `reflect2`, `remote`, `render`, `shader`, `shape`, `solari`, `state`, `time`, `transform`, `ui` | [README](crates/vogelleiche/README.md) |
| `vogelleiche_a11y` | 3 | 389 | 4 | — | `platform`, `math` | [README](crates/vogelleiche_a11y/README.md) |
| `vogelleiche_android` | 2 | 27 | 1 | — | — | [README](crates/vogelleiche_android/README.md) |
| `vogelleiche_animation` | 9 | 2,655 | 9 | — | `math`, `color`, `transform`, `ecs`, `asset` | [README](crates/vogelleiche_animation/README.md) |
| `vogelleiche_annotations` | 3 | 168 | 3 | — | — | [README](crates/vogelleiche_annotations/README.md) |
| `vogelleiche_anti_alias` | 7 | 484 | 5 | 4 | `math`, `ecs`, `shader`, `render`, `core_pipeline` | [README](crates/vogelleiche_anti_alias/README.md) |
| `vogelleiche_app` | 9 | 1,921 | 8 | — | `ecs`, `tasks`, `platform` | [README](crates/vogelleiche_app/README.md) |
| `vogelleiche_asset` | 15 | 2,971 | 15 | — | — | [README](crates/vogelleiche_asset/README.md) |
| `vogelleiche_audio` | 7 | 1,088 | 6 | — | `math`, `transform` | [README](crates/vogelleiche_audio/README.md) |
| `vogelleiche_bsn` | 8 | 1,448 | 6 | — | — | [README](crates/vogelleiche_bsn/README.md) |
| `vogelleiche_camera` | 7 | 3,590 | 13 | — | `math`, `shape`, `color`, `transform`, `window`, `asset`, `ecs`, `mesh` | [README](crates/vogelleiche_camera/README.md) |
| `vogelleiche_camera_controller` | 4 | 624 | 5 | — | `math`, `app`, `input`, `transform` | [README](crates/vogelleiche_camera_controller/README.md) |
| `vogelleiche_clipboard` | 3 | 221 | 3 | — | — | [README](crates/vogelleiche_clipboard/README.md) |
| `vogelleiche_color` | 24 | 5,445 | 12 | — | — | [README](crates/vogelleiche_color/README.md) |
| `vogelleiche_core_pipeline` | 8 | 1,236 | 5 | 13 | `math`, `color`, `ecs`, `app`, `asset`, `image`, `shader`, `camera`, `render` | [README](crates/vogelleiche_core_pipeline/README.md) |
| `vogelleiche_curve` | 8 | 1,788 | 4 | — | `math` | [README](crates/vogelleiche_curve/README.md) |
| `vogelleiche_dev_tools` | 9 | 2,067 | 7 | 3 | `app`, `camera`, `color`, `diagnostic`, `ecs`, `input`, `math`, `picking`, `platform`, `shader`, `state`, `text`, `time`, `ui` | [README](crates/vogelleiche_dev_tools/README.md) |
| `vogelleiche_diagnostic` | 5 | 555 | 4 | — | `platform` | [README](crates/vogelleiche_diagnostic/README.md) |
| `vogelleiche_dylib` | 3 | 323 | 2 | — | `internal` | [README](crates/vogelleiche_dylib/README.md) |
| `vogelleiche_ecs` | 19 | 5,025 | 25 | — | `ptr`, `platform`, `utils`, `tasks` | [README](crates/vogelleiche_ecs/README.md) |
| `vogelleiche_extract` | 4 | 1,245 | 3 | — | `ecs` | [README](crates/vogelleiche_extract/README.md) |
| `vogelleiche_feathers` | 11 | 2,763 | 7 | 3 | `math`, `color`, `ecs`, `app`, `text`, `ui`, `input_focus`, `shader`, `render`, `window` | [README](crates/vogelleiche_feathers/README.md) |
| `vogelleiche_fuzzy` | 3 | 872 | 20 | — | — | [README](crates/vogelleiche_fuzzy/README.md) |
| `vogelleiche_gilrs` | 6 | 796 | 3 | — | `input`, `platform`, `time`, `ecs`, `app` | [README](crates/vogelleiche_gilrs/README.md) |
| `vogelleiche_gizmos` | 11 | 2,686 | 7 | — | `math`, `shape`, `curve`, `color`, `transform`, `asset` | [README](crates/vogelleiche_gizmos/README.md) |
| `vogelleiche_gizmos_render` | 6 | 759 | 4 | 2 | `math`, `color`, `ecs`, `app`, `asset`, `mesh`, `shader`, `camera`, `transform`, `gizmos`, `render`, `core_pipeline`, `pbr`, `sprite_render` | [README](crates/vogelleiche_gizmos_render/README.md) |
| `vogelleiche_gltf` | 8 | 3,008 | 7 | — | `math`, `color`, `transform`, `mesh`, `material`, `animation`, `camera` | [README](crates/vogelleiche_gltf/README.md) |
| `vogelleiche_image` | 7 | 1,966 | 6 | — | `math`, `color` | [README](crates/vogelleiche_image/README.md) |
| `vogelleiche_input` | 9 | 1,385 | 5 | — | `math`, `platform` | [README](crates/vogelleiche_input/README.md) |
| `vogelleiche_input_focus` | 5 | 1,418 | 4 | — | `ecs`, `math`, `input` | [README](crates/vogelleiche_input_focus/README.md) |
| `vogelleiche_inspector` | 7 | 2,019 | 4 | — | `app`, `color`, `ecs`, `math`, `reflect`, `reflect2`, `ui` | [README](crates/vogelleiche_inspector/README.md) |
| `vogelleiche_internal` | 4 | 1,026 | 4 | — | `app`, `asset`, `color`, `dev_tools`, `diagnostic`, `ecs`, `inspector`, `math`, `platform`, `reflect`, `reflect2`, `remote`, `render`, `state`, `tasks`, `time`, `transform`, `ui` | [README](crates/vogelleiche_internal/README.md) |
| `vogelleiche_light` | 8 | 3,743 | 11 | — | `math`, `color`, `shape`, `transform`, `camera`, `asset`, `ecs` | [README](crates/vogelleiche_light/README.md) |
| `vogelleiche_log` | 3 | 456 | 4 | — | `utils`, `platform` | [README](crates/vogelleiche_log/README.md) |
| `vogelleiche_material` | 8 | 1,391 | 5 | — | `asset`, `shader` | [README](crates/vogelleiche_material/README.md) |
| `vogelleiche_math` | 16 | 4,732 | 15 | — | — | [README](crates/vogelleiche_math/README.md) |
| `vogelleiche_mesh` | 7 | 2,330 | 7 | — | `math`, `shape`, `transform`, `ecs` | [README](crates/vogelleiche_mesh/README.md) |
| `vogelleiche_pbr` | 8 | 1,817 | 9 | 84 | `math`, `color`, `ecs`, `app`, `asset`, `image`, `mesh`, `shader`, `material`, `camera`, `light`, `transform`, `render`, `extract` | [README](crates/vogelleiche_pbr/README.md) |
| `vogelleiche_picking` | 7 | 2,476 | 9 | — | `math`, `shape`, `transform`, `mesh`, `camera`, `window`, `input`, `ecs` | [README](crates/vogelleiche_picking/README.md) |
| `vogelleiche_platform` | 11 | 1,530 | 22 | — | — | [README](crates/vogelleiche_platform/README.md) |
| `vogelleiche_post_process` | 9 | 794 | 6 | 9 | `math`, `ecs`, `asset`, `image`, `shader`, `render`, `core_pipeline` | [README](crates/vogelleiche_post_process/README.md) |
| `vogelleiche_ptr` | 3 | 1,232 | 8 | — | — | [README](crates/vogelleiche_ptr/README.md) |
| `vogelleiche_reflect` | 9 | 4,442 | 7 | — | `annotations`, `platform`, `utils` | [README](crates/vogelleiche_reflect/README.md) |
| `vogelleiche_reflect2` | 6 | 3,613 | 8 | — | `annotations`, `platform`, `ptr`, `reflect`, `utils` | [README](crates/vogelleiche_reflect2/README.md) |
| `vogelleiche_remote` | 9 | 4,128 | 7 | — | `app`, `ecs`, `platform`, `reflect`, `utils` | [README](crates/vogelleiche_remote/README.md) |
| `vogelleiche_render` | 10 | 3,407 | 11 | 11 | `math`, `color`, `ecs`, `app`, `image`, `mesh`, `shader`, `camera`, `extract`, `window`, `transform` | [README](crates/vogelleiche_render/README.md) |
| `vogelleiche_scene` | 9 | 2,547 | 5 | — | `app`, `asset`, `ecs`, `platform`, `reflect`, `utils` | [README](crates/vogelleiche_scene/README.md) |
| `vogelleiche_settings` | 3 | 620 | 4 | — | `platform` | [README](crates/vogelleiche_settings/README.md) |
| `vogelleiche_shader` | 5 | 1,044 | 4 | — | — | [README](crates/vogelleiche_shader/README.md) |
| `vogelleiche_shape` | 9 | 2,191 | 5 | — | `math` | [README](crates/vogelleiche_shape/README.md) |
| `vogelleiche_solari` | 7 | 1,102 | 5 | 19 | `math`, `color`, `ecs`, `app`, `asset`, `mesh`, `shader`, `camera`, `light`, `transform`, `render`, `core_pipeline`, `pbr` | [README](crates/vogelleiche_solari/README.md) |
| `vogelleiche_sprite` | 7 | 1,630 | 8 | — | `math`, `color`, `image`, `asset`, `transform`, `camera`, `text` | [README](crates/vogelleiche_sprite/README.md) |
| `vogelleiche_sprite_render` | 7 | 1,215 | 5 | 16 | `math`, `color`, `ecs`, `app`, `asset`, `image`, `mesh`, `shader`, `material`, `camera`, `transform`, `sprite`, `render`, `core_pipeline` | [README](crates/vogelleiche_sprite_render/README.md) |
| `vogelleiche_state` | 8 | 1,165 | 6 | — | `app`, `ecs`, `platform` | [README](crates/vogelleiche_state/README.md) |
| `vogelleiche_tasks` | 7 | 1,085 | 14 | — | — | [README](crates/vogelleiche_tasks/README.md) |
| `vogelleiche_text` | 10 | 2,580 | 6 | — | `math`, `color`, `image`, `asset` | [README](crates/vogelleiche_text/README.md) |
| `vogelleiche_time` | 8 | 1,297 | 8 | — | `platform` | [README](crates/vogelleiche_time/README.md) |
| `vogelleiche_transform` | 5 | 1,011 | 3 | — | `math`, `ecs` | [README](crates/vogelleiche_transform/README.md) |
| `vogelleiche_ui` | 10 | 5,081 | 10 | — | `math`, `color`, `ecs`, `app`, `asset`, `image`, `text`, `sprite`, `picking`, `input_focus` | [README](crates/vogelleiche_ui/README.md) |
| `vogelleiche_ui_render` | 7 | 1,037 | 4 | 7 | `math`, `color`, `ecs`, `app`, `asset`, `image`, `shader`, `camera`, `text`, `ui`, `render` | [README](crates/vogelleiche_ui_render/README.md) |
| `vogelleiche_ui_widgets` | 11 | 2,231 | 8 | — | `math`, `color`, `ecs`, `app`, `input_focus`, `a11y`, `ui` | [README](crates/vogelleiche_ui_widgets/README.md) |
| `vogelleiche_utils` | 11 | 1,315 | 11 | — | — | [README](crates/vogelleiche_utils/README.md) |
| `vogelleiche_window` | 8 | 1,545 | 6 | — | `math`, `ecs`, `app`, `input`, `platform` | [README](crates/vogelleiche_window/README.md) |
| `vogelleiche_winit` | 7 | 1,301 | 6 | — | `math`, `ecs`, `app`, `input`, `window`, `platform` | [README](crates/vogelleiche_winit/README.md) |
| `vogelleiche_world_serialization` | 7 | 3,229 | 7 | — | `asset`, `ecs`, `platform`, `reflect`, `scene`, `utils` | [README](crates/vogelleiche_world_serialization/README.md) |

## Package Conventions

- **Syntax:** Pure Blood `v0.0.25` (`pub`/`priv`, no `let mut`, no `/* */`, explicit `needs`/`fails`, quoted `test "..."` blocks).
- **Capabilities:** All `64` library packages declare `caps: []`; host access (`std.sys.Env`, `std.sys.Fs`, `std.tasks.Tasks`) is requested via caller-provided `needs { ... }` effects. The `vogelleiche` E2E binary declares `caps: [.Stdio]`.
- **Naming:** Internal package names, namespaces, protocol methods (`vogelleiche/*`), environment variables (`VOGELLEICHE_SETTINGS_DIR`), and docs use `vogelleiche` consistently.
