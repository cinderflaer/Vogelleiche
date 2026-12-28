# `vogelleiche_reflect`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-4,442-b8142c?style=flat-square" alt="4,442 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Runtime reflection type metadata, dynamic value trees, path evaluation, type registry, and schema-guided JSON serialization.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `4,442` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_annotations`](../vogelleiche_annotations/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/type_path.blood`, `src/attributes.blood` | `TypePathTable`, `DynamicTypePath`, `CustomAttributes` integrated with all 8 `vogelleiche_annotations` |
| `src/type_info.blood` | `TypeInfo` covering all 9 reflect kinds (`Struct`, `TupleStruct`, `Tuple`, `List`, `Array`, `Map`, `Set`, `Enum`, `Opaque`) |
| `src/dynamic.blood` | Recursive `ReflectValue` & `DynamicStruct`/`Enum`/`List`/`Map`/`Set`/`Tuple` with `apply`/`patch` semantics |
| `src/path.blood` | `ParsedPath` parser and nested reader/mutator (`a.b[0].c`, `.0`, `#0`, escaped map keys) |
| `src/type_registry.blood`, `src/serde_json.blood` | `TypeRegistry` with short-path disambiguation and schema-guided JSON encode/decode |
| `src/lib_tests.blood` | 7 comprehensive test suites across metadata, dynamic patching, path access, registry, and JSON round-trips |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_reflect
blood check crates/vogelleiche_reflect
blood lint crates/vogelleiche_reflect
```
