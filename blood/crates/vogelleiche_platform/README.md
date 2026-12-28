# `vogelleiche_platform`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,530-b8142c?style=flat-square" alt="1,530 lines">
  <img src="https://img.shields.io/badge/Tests-22%2F22-2f855a?style=flat-square" alt="22/22 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Platform abstractions for monotonic time, deterministic hashing, collections, sync primitives, and XDG directories.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `11` `.blood` files · `1,530` lines · `22/22` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/time.blood` | `Duration` and `Instant` (backed by `std.perf.now_ns()`) |
| `src/hash.blood` | `HashState`, `FixedState`, `NoOpHash`, pre-hashed `Hashed<V>`, FNV-1a helpers |
| `src/collections.blood` | `HashMap<K, V>`, `HashSet<T>`, power-of-two `AlignedVec`, `TypeId`, `TypeIdMap<V>` |
| `src/sync.blood` | `OnceCell<T>`, `AtomicCounter`, `AtomicBool`, linear `MutexBox<T>` (over `Shared<std.sync.Mutex<T>>`) |
| `src/dirs.blood` | `home_dir`, `config_dir`, `preferences_dir` (`VOGELLEICHE_SETTINGS_DIR`), `data_dir`, `cache_dir`, `state_dir` |
| `src/*_tests.blood` | 22 unit tests across time, hash, collections, sync, and deterministic mock-env dirs |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_platform
blood check crates/vogelleiche_platform
blood lint crates/vogelleiche_platform
```
