# `vogelleiche_utils`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,315-b8142c?style=flat-square" alt="1,315 lines">
  <img src="https://img.shields.io/badge/Tests-11%2F11-2f855a?style=flat-square" alt="11/11 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Engine utilities: memory-size formatting, bloom filters, parallel slot queues, chunked channels, and type-name shorteners.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `11` `.blood` files · `1,315` lines · `11/11` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/memory_size.blood`, `src/bloom_filter.blood` | `MemorySize` (`KiB`/`MiB`/`GiB`/`TiB`), fixed-width bitset `BloomFilter` |
| `src/parallel_queue.blood`, `src/buffered_channel.blood` | `Parallel<T>` per-slot queue and linear recycled-buffer `BufferedChannel<T>` |
| `src/debug_info.blood`, `src/once.blood`, `src/atomic_id.blood`, `src/map.blood`, `src/default.blood` | `DebugName`/`ShortName`, `OnceFlag`, monotonic `AtomicId`, `PreHashMap`/`TypeIdHashMap`/`TypeIdIndexMap`, `default<T>` |
| `src/lib_tests.blood` | 11 unit tests covering all utility data structures |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_utils
blood check crates/vogelleiche_utils
blood lint crates/vogelleiche_utils
```
