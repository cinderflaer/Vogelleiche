# `vogelleiche_bsn`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,448-b8142c?style=flat-square" alt="1,448 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Zero-dependency lexer, span tracker, AST, and recursive-descent parser for Vogelleiche scene notation (BSN).

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `1,448` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/span.blood` | Byte offset / line-column `Span` tracking and diagnostics |
| `src/lex.blood` | Hand-written BSN tokenizer with string escapes, numeric literals, comments, and keyword boundaries |
| `src/types.blood` | BSN AST node types (`BsnValue`, `BsnEntity`, properties, templates, typed tokens) |
| `src/parse_stream.blood` | `ParseStream` cursor and generic `bracketed`/`parenthesized`/`braced` combinators |
| `src/parse.blood` | Top-level BSN grammar parser (`parse_root`) |
| `src/lib.blood` | Public entry points and module exports |
| `src/lib_tests.blood` | Lexer, escape, span, and full scene parser unit tests |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_bsn
blood check crates/vogelleiche_bsn
blood lint crates/vogelleiche_bsn
```
