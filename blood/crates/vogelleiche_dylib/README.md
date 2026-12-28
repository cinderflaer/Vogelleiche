# `vogelleiche_dylib`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/Tests-2%2F2-2f855a?style=flat-square" alt="2/2 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood dynamic-linking facade and ABI metadata manifest for the Vogelleiche engine.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_internal`](../vogelleiche_internal/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `DylibAbiVersion`, `AbiCompatibilityError`, `ExportedSubsystem`, `DylibDescriptor`, `DylibRuntimeState`, `dylib_manifest()`, `verify_abi_compatibility()`, `init_dylib_runtime()` |
| `src/vogelleiche_dylib_tests.blood` | Unit tests verifying ABI version compatibility rules, exported subsystem inventory, and runtime initialization |

## Verify

Run from [`/blood`](../../):

```sh
blood test vogelleiche_dylib
blood check crates/vogelleiche_dylib
blood lint crates/vogelleiche_dylib
```
