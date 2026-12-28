# `vogelleiche_asset`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,965-b8142c?style=flat-square" alt="2,965 lines">
  <img src="https://img.shields.io/badge/Tests-15%2F15-2f855a?style=flat-square" alt="15/15 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Zero-unsafe asset management pipeline: generational asset IDs, virtual asset path parsing and resolution, reference-counted handles with drop notifications, typed generational asset storage with lifecycle events, in-memory and capability-based filesystem readers, metadata sidecars, and an extension-dispatching asset server with recursive dependency tracking and hot-reload queues.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `14` `.blood` files · `2,965` lines · `15/15` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** none (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/id.blood` | `Uuid128`, generational `AssetIndex` (bit-packed `to_bits`/`from_bits`), `AssetId` (`Index` / `Uuid`), `UntypedAssetId` |
| `src/path.blood` | `AssetSourceId` (`Default` / `Name`), `AssetPath` parser/formatter (`source://dir/file.ext#label`), `resolve`, `resolve_embed`, `get_full_extension`, `normalize_asset_path` |
| `src/handle.blood` | `Handle` (`Strong` / `Weak` / `Uuid`), `HandleId`, `DropEvent`, generational `AssetHandleAllocator` with strong reference counting and slot recycling |
| `src/assets.blood` | Generational `Assets<A>` storage (`add`, `insert`, `get`, `get_mut`, `remove`, `take`, `contains`, `len`, `is_empty`, `ids`, `iter`, `reserve_handle`, `flush_events`) and `AssetEvent<A>` |
| `src/io.blood` | `AssetIoError`, `MemoryDir`, `MemoryAssetReader`, `FsAssetReader` (`needs { std.sys.Fs }`), `AssetSource`, `AssetSources` registry |
| `src/server.blood` | `LoadState`, `DependencyLoadState`, `RecursiveDependencyLoadState`, `AssetLoadError`, `AssetLoaderEntry`, `AssetServer` (loader dispatch, cycle-safe dependency states, reload, hot-reload queue) |
| `src/meta.blood` | `META_FORMAT_VERSION`, `AssetHash`, `ProcessedInfo`, `ProcessDependencyInfo`, `AssetAction` (`Load` / `Process` / `Ignore`), `AssetMeta` |
| `src/*_tests.blood` | 15 dedicated unit tests covering all 7 asset subsystems |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_asset
blood check crates/vogelleiche_asset
blood lint crates/vogelleiche_asset
```
