# `vogelleiche_reflect2`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,613-b8142c?style=flat-square" alt="3,613 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Reflection v2 type metadata, safe runtime reflection handles (`Reflect2Value` / `Reflect2Ref` / `Reflect2Mut`), type registry with default factories and custom `TypeData`, path navigation, structural diff/patching, and schema-guided JSON serialization.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `3,613` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_annotations`](../vogelleiche_annotations/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_ptr`](../vogelleiche_ptr/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/type_meta.blood` | `TypeId2`, `TypeLayout`, `TypeKind`, `PrimitiveKind`, `TypeMeta`, `NamedFieldMeta`, `UnnamedFieldMeta`, `VariantMeta`, and all 9 structural metadata descriptors (`OpaqueMeta`..`SetMeta`) with v1 `TypeInfo` bridge |
| `src/value.blood` | `Reflect2Error`, `Reflect2Value`, `Reflect2Ref`, and `Reflect2Mut` with dirty tracking, `ReadOnly` annotation enforcement, type-checked `replace`, path evaluation, `apply`/`patch`, and `diff` |
| `src/registry.blood` | `Reflect2Registry` & `TypeRegistration2` with built-in primitive defaults, full/short-path lookup, ambiguity detection, `TypeData` & attribute queries, default factories, and v1 `TypeRegistry` bridge |
| `src/serde_json.blood` | `std.json` codec supporting typed, wrapped-envelope, and dynamic serialization/deserialization with missing-field defaults and ignored-field initialization |
| `src/lib_tests.blood` | 8 test suites covering all 9 `TypeKind`s, layout validation, handles, registry, path navigation, patching/diffing, collection mutations, and JSON round-tripping |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_reflect2
blood check crates/vogelleiche_reflect2
blood lint crates/vogelleiche_reflect2
```
