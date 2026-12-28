# Vogelleiche Blood Workspace

Pure-Blood `v0.0.25` workspace for the **Vogelleiche** engine ([`workspace.blood`](/blood/workspace.blood)).

- **Packages:** `24` (`vogelleiche_*`)
- **Files / LOC:** `189` `.blood` files · `40,320` lines
- **Verification:** `202/202` tests passing · `blood check` OK · `0` `blood lint` findings · `0` `std.Unsafe` · `0` `TODO` stubs

## Commands

Run from [`/blood`](/blood):

```sh
blood test                      # Run all 202 workspace unit tests
blood check                     # Typecheck & ownership check all 24 packages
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
```

## Packages

| Package | Files | LOC | Tests | Internal Deps | Docs |
| :--- | ---: | ---: | ---: | :--- | :--- |
| `vogelleiche_a11y` | 3 | 389 | 4 | `platform`, `math` | [README](crates/vogelleiche_a11y/README.md) |
| `vogelleiche_android` | 2 | 27 | 1 | — | [README](crates/vogelleiche_android/README.md) |
| `vogelleiche_annotations` | 3 | 168 | 3 | — | [README](crates/vogelleiche_annotations/README.md) |
| `vogelleiche_app` | 9 | 1,921 | 8 | `ecs`, `tasks`, `platform` | [README](crates/vogelleiche_app/README.md) |
| `vogelleiche_bsn` | 8 | 1,448 | 6 | — | [README](crates/vogelleiche_bsn/README.md) |
| `vogelleiche_clipboard` | 3 | 221 | 3 | — | [README](crates/vogelleiche_clipboard/README.md) |
| `vogelleiche_color` | 24 | 5,445 | 12 | — | [README](crates/vogelleiche_color/README.md) |
| `vogelleiche_curve` | 8 | 1,788 | 4 | `math` | [README](crates/vogelleiche_curve/README.md) |
| `vogelleiche_diagnostic` | 5 | 555 | 4 | `platform` | [README](crates/vogelleiche_diagnostic/README.md) |
| `vogelleiche_ecs` | 19 | 5,025 | 25 | `ptr`, `platform`, `utils`, `tasks` | [README](crates/vogelleiche_ecs/README.md) |
| `vogelleiche_fuzzy` | 3 | 872 | 20 | — | [README](crates/vogelleiche_fuzzy/README.md) |
| `vogelleiche_input` | 9 | 1,385 | 5 | `math`, `platform` | [README](crates/vogelleiche_input/README.md) |
| `vogelleiche_log` | 3 | 456 | 4 | `utils`, `platform` | [README](crates/vogelleiche_log/README.md) |
| `vogelleiche_math` | 16 | 4,732 | 15 | — | [README](crates/vogelleiche_math/README.md) |
| `vogelleiche_platform` | 11 | 1,530 | 22 | — | [README](crates/vogelleiche_platform/README.md) |
| `vogelleiche_ptr` | 3 | 1,232 | 8 | — | [README](crates/vogelleiche_ptr/README.md) |
| `vogelleiche_reflect` | 9 | 4,442 | 7 | `annotations`, `platform`, `utils` | [README](crates/vogelleiche_reflect/README.md) |
| `vogelleiche_settings` | 3 | 620 | 4 | `platform` | [README](crates/vogelleiche_settings/README.md) |
| `vogelleiche_shape` | 9 | 2,191 | 5 | `math` | [README](crates/vogelleiche_shape/README.md) |
| `vogelleiche_state` | 8 | 1,165 | 6 | `app`, `ecs`, `platform` | [README](crates/vogelleiche_state/README.md) |
| `vogelleiche_tasks` | 7 | 1,085 | 14 | — | [README](crates/vogelleiche_tasks/README.md) |
| `vogelleiche_time` | 8 | 1,297 | 8 | `platform` | [README](crates/vogelleiche_time/README.md) |
| `vogelleiche_transform` | 5 | 1,011 | 3 | `math`, `ecs` | [README](crates/vogelleiche_transform/README.md) |
| `vogelleiche_utils` | 11 | 1,315 | 11 | — | [README](crates/vogelleiche_utils/README.md) |

## Package Conventions

- **Syntax:** Pure Blood `v0.0.25` (`pub`/`priv`, no `let mut`, no `/* */`, explicit `needs`/`fails`, quoted `test "..."` blocks).
- **Capabilities:** All library packages declare `caps: []`; host access (`std.sys.Env`, `std.sys.Fs`, `std.tasks.Tasks`) is requested via caller-provided `needs { ... }` effects.
- **Naming:** Internal package names, namespaces, environment variables (`VOGELLEICHE_SETTINGS_DIR`), and docs use `vogelleiche_*` consistently.
