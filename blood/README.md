# Vogelleiche Blood Workspace

Pure-Blood `v0.0.25` workspace for the **Vogelleiche** engine ([`workspace.blood`](/blood/workspace.blood)).

- **Packages:** `44` (`vogelleiche_*`)
- **Files / LOC:** `346` `.blood` files · `84,657` lines · `11` bundled `.wesl` shaders
- **Verification:** `347/347` tests passing · `blood check` OK · `0` `blood lint` findings · `0` `std.Unsafe` · `0` `TODO` stubs

## Commands

Run from [`/blood`](/blood):

```sh
blood test                      # Run all 347 workspace unit tests
blood check                     # Typecheck & ownership check all 44 packages
blood lint                      # Soundness, style & dead-code lints
blood test crates/vogelleiche_ecs   # Target a single package
blood map --outline crates/vogelleiche_math
```

## Dependency Layers

```text
Layer 0–1 (Zero internal deps)
  vogelleiche_android · vogelleiche_annotations · vogelleiche_bsn · vogelleiche_fuzzy
  vogelleiche_platform · vogelleiche_ptr · vogelleiche_tasks · vogelleiche_utils

Layer 2–5 (Math, Geometry & Color)
  vogelleiche_math ──▶ vogelleiche_curve
                   └──▶ vogelleiche_shape
  vogelleiche_color (standalone)

Layer 2–3 (Kernel)
  vogelleiche_reflect ── depends on annotations, platform, utils
  vogelleiche_ecs     ── depends on ptr, platform, utils, tasks

Layer 4–6 (Runtime & Input)
  vogelleiche_app       ── depends on ecs, tasks, platform
  vogelleiche_state     ── depends on app, ecs, platform
  vogelleiche_time      ── depends on platform
  vogelleiche_transform ── depends on math, ecs
  vogelleiche_input     ── depends on math, platform
  vogelleiche_log       ── depends on utils, platform
  vogelleiche_a11y      ── depends on platform, math
  vogelleiche_settings  ── depends on platform
  vogelleiche_diagnostic ── depends on platform
  vogelleiche_clipboard (zero deps)

Layer 7–9 (Assets, Media, Scene, Text & Window)
  vogelleiche_asset     (zero deps)
  vogelleiche_window    ── depends on math, ecs, app, input, platform
  vogelleiche_gilrs     ── depends on input, app, ecs, platform, time
  vogelleiche_image     ── depends on math, color
  vogelleiche_audio     ── depends on math, transform
  vogelleiche_mesh      ── depends on math, shape, transform, ecs
  vogelleiche_shader    (zero deps)
  vogelleiche_scene     ── depends on ecs, reflect, asset, app
  vogelleiche_animation ── depends on math, color, transform, ecs, asset
  vogelleiche_material  ── depends on asset, shader
  vogelleiche_text      ── depends on math, color, image, asset

Layer 10–12 (Camera, Extract, Gizmos, Picking, Light, Sprite & Render Core)
  vogelleiche_camera              ── depends on math, shape, color, transform, window, asset, ecs, mesh
  vogelleiche_extract             ── depends on ecs
  vogelleiche_input_focus         ── depends on ecs, math, input
  vogelleiche_gizmos              ── depends on math, shape, curve, color, transform, asset
  vogelleiche_world_serialization ── depends on ecs, reflect, scene, asset, platform
  vogelleiche_picking             ── depends on math, shape, transform, mesh, camera, window, input, ecs
  vogelleiche_light               ── depends on math, color, shape, transform, camera, asset, ecs
  vogelleiche_sprite              ── depends on math, color, image, asset, transform, camera, text, ecs
  vogelleiche_render              ── depends on math, color, ecs, app, asset, image, mesh, shader, material, camera, extract, window, transform
```

## Packages

| Package | Files | LOC | Tests | Internal Deps | Docs |
| :--- | ---: | ---: | ---: | :--- | :--- |
| `vogelleiche_a11y` | 3 | 389 | 4 | `platform`, `math` | [README](crates/vogelleiche_a11y/README.md) |
| `vogelleiche_android` | 2 | 27 | 1 | — | [README](crates/vogelleiche_android/README.md) |
| `vogelleiche_animation` | 9 | 2,655 | 9 | `math`, `color`, `transform`, `ecs`, `asset` | [README](crates/vogelleiche_animation/README.md) |
| `vogelleiche_annotations` | 3 | 168 | 3 | — | [README](crates/vogelleiche_annotations/README.md) |
| `vogelleiche_app` | 9 | 1,921 | 8 | `ecs`, `tasks`, `platform` | [README](crates/vogelleiche_app/README.md) |
| `vogelleiche_asset` | 15 | 2,971 | 15 | — | [README](crates/vogelleiche_asset/README.md) |
| `vogelleiche_audio` | 7 | 1,088 | 6 | `math`, `transform` | [README](crates/vogelleiche_audio/README.md) |
| `vogelleiche_bsn` | 8 | 1,448 | 6 | — | [README](crates/vogelleiche_bsn/README.md) |
| `vogelleiche_camera` | 7 | 3,590 | 13 | `math`, `shape`, `color`, `transform`, `window`, `asset`, `ecs`, `mesh` | [README](crates/vogelleiche_camera/README.md) |
| `vogelleiche_clipboard` | 3 | 221 | 3 | — | [README](crates/vogelleiche_clipboard/README.md) |
| `vogelleiche_color` | 24 | 5,445 | 12 | — | [README](crates/vogelleiche_color/README.md) |
| `vogelleiche_curve` | 8 | 1,788 | 4 | `math` | [README](crates/vogelleiche_curve/README.md) |
| `vogelleiche_diagnostic` | 5 | 555 | 4 | `platform` | [README](crates/vogelleiche_diagnostic/README.md) |
| `vogelleiche_ecs` | 19 | 5,025 | 25 | `ptr`, `platform`, `utils`, `tasks` | [README](crates/vogelleiche_ecs/README.md) |
| `vogelleiche_extract` | 4 | 1,245 | 3 | `ecs` | [README](crates/vogelleiche_extract/README.md) |
| `vogelleiche_fuzzy` | 3 | 872 | 20 | — | [README](crates/vogelleiche_fuzzy/README.md) |
| `vogelleiche_gilrs` | 6 | 796 | 3 | `input`, `app`, `ecs`, `platform`, `time` | [README](crates/vogelleiche_gilrs/README.md) |
| `vogelleiche_gizmos` | 11 | 2,686 | 7 | `math`, `shape`, `curve`, `color`, `transform`, `asset` | [README](crates/vogelleiche_gizmos/README.md) |
| `vogelleiche_image` | 7 | 1,966 | 6 | `math`, `color` | [README](crates/vogelleiche_image/README.md) |
| `vogelleiche_input` | 9 | 1,385 | 5 | `math`, `platform` | [README](crates/vogelleiche_input/README.md) |
| `vogelleiche_input_focus` | 5 | 1,418 | 4 | `ecs`, `math`, `input` | [README](crates/vogelleiche_input_focus/README.md) |
| `vogelleiche_light` | 8 | 3,743 | 11 | `math`, `color`, `shape`, `transform`, `camera`, `asset`, `ecs` | [README](crates/vogelleiche_light/README.md) |
| `vogelleiche_log` | 3 | 456 | 4 | `utils`, `platform` | [README](crates/vogelleiche_log/README.md) |
| `vogelleiche_material` | 8 | 1,391 | 5 | `asset`, `shader` | [README](crates/vogelleiche_material/README.md) |
| `vogelleiche_math` | 16 | 4,732 | 15 | — | [README](crates/vogelleiche_math/README.md) |
| `vogelleiche_mesh` | 7 | 2,330 | 7 | `math`, `shape`, `transform`, `ecs` | [README](crates/vogelleiche_mesh/README.md) |
| `vogelleiche_picking` | 7 | 2,476 | 9 | `math`, `shape`, `transform`, `mesh`, `camera`, `window`, `input`, `ecs` | [README](crates/vogelleiche_picking/README.md) |
| `vogelleiche_platform` | 11 | 1,530 | 22 | — | [README](crates/vogelleiche_platform/README.md) |
| `vogelleiche_ptr` | 3 | 1,232 | 8 | — | [README](crates/vogelleiche_ptr/README.md) |
| `vogelleiche_reflect` | 9 | 4,442 | 7 | `annotations`, `platform`, `utils` | [README](crates/vogelleiche_reflect/README.md) |
| `vogelleiche_render` | 10 | 3,407 | 11 | `math`, `color`, `ecs`, `app`, `asset`, `image`, `mesh`, `shader`, `material`, `camera`, `extract`, `window`, `transform` | [README](crates/vogelleiche_render/README.md) |
| `vogelleiche_scene` | 9 | 2,547 | 5 | `ecs`, `reflect`, `asset`, `app` | [README](crates/vogelleiche_scene/README.md) |
| `vogelleiche_settings` | 3 | 620 | 4 | `platform` | [README](crates/vogelleiche_settings/README.md) |
| `vogelleiche_shader` | 5 | 1,044 | 4 | — | [README](crates/vogelleiche_shader/README.md) |
| `vogelleiche_shape` | 9 | 2,191 | 5 | `math` | [README](crates/vogelleiche_shape/README.md) |
| `vogelleiche_sprite` | 7 | 1,630 | 8 | `math`, `color`, `image`, `asset`, `transform`, `camera`, `text`, `ecs` | [README](crates/vogelleiche_sprite/README.md) |
| `vogelleiche_state` | 8 | 1,165 | 6 | `app`, `ecs`, `platform` | [README](crates/vogelleiche_state/README.md) |
| `vogelleiche_tasks` | 7 | 1,085 | 14 | — | [README](crates/vogelleiche_tasks/README.md) |
| `vogelleiche_text` | 10 | 2,580 | 6 | `math`, `color`, `image`, `asset` | [README](crates/vogelleiche_text/README.md) |
| `vogelleiche_time` | 8 | 1,297 | 8 | `platform` | [README](crates/vogelleiche_time/README.md) |
| `vogelleiche_transform` | 5 | 1,011 | 3 | `math`, `ecs` | [README](crates/vogelleiche_transform/README.md) |
| `vogelleiche_utils` | 11 | 1,315 | 11 | — | [README](crates/vogelleiche_utils/README.md) |
| `vogelleiche_window` | 8 | 1,545 | 6 | `math`, `ecs`, `app`, `input`, `platform` | [README](crates/vogelleiche_window/README.md) |
| `vogelleiche_world_serialization` | 7 | 3,229 | 7 | `ecs`, `reflect`, `scene`, `asset`, `platform` | [README](crates/vogelleiche_world_serialization/README.md) |

## Package Conventions

- **Syntax:** Pure Blood `v0.0.25` (`pub`/`priv`, no `let mut`, no `/* */`, explicit `needs`/`fails`, quoted `test "..."` blocks).
- **Capabilities:** All library packages declare `caps: []`; host access (`std.sys.Env`, `std.sys.Fs`, `std.tasks.Tasks`) is requested via caller-provided `needs { ... }` effects.
- **Naming:** Internal package names, namespaces, environment variables (`VOGELLEICHE_SETTINGS_DIR`), and docs use `vogelleiche_*` consistently.
