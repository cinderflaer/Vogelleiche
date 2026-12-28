# `vogelleiche_world_serialization`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,216-b8142c?style=flat-square" alt="3,216 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood RON (Rusty Object Notation) parser/pretty-printer, reflected `WorldFilter`, filtered `DynamicWorldBuilder`, `WorldAsset` (`.scn.ron` / `.scn.json`) serialization, `AssetServer` loader integration, and hot-reload `WorldAssetSpawner`.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `3,216` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_scene`](../vogelleiche_scene/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/error.blood` | `RonError` and `WorldSerializationError` with `std.Show` diagnostics |
| `src/ron.blood` | Pure-Blood RON tokenizer, recursive-descent parser, compact/pretty formatter (`RonValue`, `RonPrettyConfig`, `parse_ron`, `format_ron`, `format_ron_pretty`), and bidirectional `reflect_to_ron` / `ron_to_reflect` |
| `src/world_filter.blood` | `WorldFilter` (`AllowAll`, `DenyAll`, `AllowList`, `DenyList`, `allow_by_path`, `deny_by_path`, `is_allowed`, `is_denied`) |
| `src/dynamic_world.blood` | `WorldAssetRoot`, `DynamicWorldRoot`, and fluent `DynamicWorldBuilder` for filtered `World -> DynamicScene` extraction with `SceneCodecRegistry` |
| `src/world_asset.blood` | `WorldFormat`, `WorldAsset`, `serialize_dynamic_scene_ron` / `deserialize_dynamic_scene_ron`, `serialize_dynamic_scene_json` / `deserialize_dynamic_scene_json`, `WorldAssetLoader` (`.scn.ron` / `.scn` / `.scn.json` on `AssetServer`), and `WorldAssetSpawner` |
| `src/world_serialization_tests.blood` | 7 test suites covering RON lexing/parsing/formatting, `RonValue <-> ReflectValue`, `WorldFilter`, `DynamicWorldBuilder` + `World -> RON -> World` round-trip, `WorldAssetLoader`, and `WorldAssetSpawner` hot-reload |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_world_serialization
blood check crates/vogelleiche_world_serialization
blood lint crates/vogelleiche_world_serialization
```
