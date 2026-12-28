# `vogelleiche_inspector`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,005-b8142c?style=flat-square" alt="2,005 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Runtime world, entity hierarchy, component, and resource inspector with reflected value editing, UI row generation, and snapshot diffing.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `2,005` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_reflect2`](../vogelleiche_reflect2/README.md), [`vogelleiche_ui`](../vogelleiche_ui/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/config.blood` | `InspectorConfig`, `EntityFilter` (case-insensitive name substring, component type name, hierarchy depth), `InspectorTab`, `InspectorState` (selection & expand/collapse state) |
| `src/hierarchy.blood` | `EntityInspectorEntry`, `HierarchyTreeNode`, `extract_entity_entries`, `build_hierarchy_tree`, `flatten_visible_tree`, `count_tree_nodes` |
| `src/editor.blood` | `FieldValueKind`, `ComponentFieldView`, `FieldEditAction`, `InspectorEditError`, `InspectorValueEditor` (inspect & edit `ReflectValue` and `Reflect2Value` trees: bool toggle, numeric step/clamp, string edit, enum variant cycle, nested struct/list/array/map paths) |
| `src/snapshot.blood` | `ResourceInspectorEntry`, `InspectorUiRow`, `SnapshotDiffKind`, `SnapshotDiffEntry`, `SnapshotDiff`, `WorldInspectorSnapshot` (`capture`, `diff`, `build_inspector_ui_rows`, `apply_resource_edit`) |
| `src/plugin.blood` | `INSPECTOR_CONFIG_RESOURCE_NAME`, `InspectorPlugin` |
| `src/vogelleiche_inspector_tests.blood` | Unit tests for config/state/filtering, entity hierarchy extraction & expand/collapse, `ReflectValue`/`Reflect2Value` recursive inspection & editing, snapshot capture/diffing, resource edits, and `InspectorPlugin` |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_inspector
blood check crates/vogelleiche_inspector
blood lint crates/vogelleiche_inspector
```
