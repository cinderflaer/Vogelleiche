# `vogelleiche_fuzzy`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-872-b8142c?style=flat-square" alt="872 lines">
  <img src="https://img.shields.io/badge/Tests-20%2F20-2f855a?style=flat-square" alt="20/20 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Case-insensitive Unicode subsequence fuzzy matcher with DP alignment scoring, ranking, and highlight segmentation.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `3` `.blood` files · `872` lines · `20/20` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `FuzzyPattern`, `FuzzyMatch`, `RankedMatch`, `segments` highlighter, full Unicode case folding (incl. Greek final sigma), word-boundary & camelCase bonuses |
| `src/lib_tests.blood` | 20 unit tests covering scoring order, Unicode folding, multi-atom queries, truncation limits, and segment spans |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_fuzzy
blood check crates/vogelleiche_fuzzy
blood lint crates/vogelleiche_fuzzy
```
