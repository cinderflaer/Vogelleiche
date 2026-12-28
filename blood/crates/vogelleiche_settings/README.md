# `vogelleiche_settings`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-620-b8142c?style=flat-square" alt="620 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Grouped application settings store with TOML serialization and `std.sys.Fs` persistence.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `620` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_platform`](../vogelleiche_platform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `SettingsError`, `SettingValue` (`Bool`/`I64`/`F64`/`Str`/`List`), `SettingsStore` (dirty tracking, `to_toml`/`from_toml`, `save_to_file`/`load_from_file`), `resolve_settings_path` via `VOGELLEICHE_SETTINGS_DIR` |
| `src/lib_tests.blood` | Unit tests for TOML parsing/escaping, dirty tracking, and `std.sys.MemFs` round-trips |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_settings
blood check crates/vogelleiche_settings
blood lint crates/vogelleiche_settings
```
