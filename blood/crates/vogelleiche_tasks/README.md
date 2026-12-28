# `vogelleiche_tasks`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,085-b8142c?style=flat-square" alt="1,085 lines">
  <img src="https://img.shields.io/badge/Tests-14%2F14-2f855a?style=flat-square" alt="14/14 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Task pools, thread assignment policies, parallel slice chunking, and scoped work queues.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `1,085` lines · `14/14` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/futures.blood` | `Poll<T>`, `TaskStatus`, `Task<T>`, `poll_once`, `now_or_never`, `block_on` |
| `src/task_pool.blood`, `src/usages.blood` | `TaskPool`, `TaskPoolBuilder`, `TaskPoolOptions`, `TaskPoolThreadAssignmentPolicy`, `Scope<T>`, `Compute`/`AsyncCompute`/`IoTaskPool` |
| `src/slice.blood`, `src/task_scope.blood` | `par_chunk_map`, `par_splat_map`, `TaskScope<T, L>` |
| `src/lib_tests.blood` | 14 unit tests for thread-assignment math, task lifecycles, pools, and parallel chunking |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_tasks
blood check crates/vogelleiche_tasks
blood lint crates/vogelleiche_tasks
```
