# Contributing to Vogelleiche

Thank you for your interest in contributing to **Vogelleiche**, a 100% Pure Blood (`v0.0.25`) game engine and ECS library.

## Prerequisites

- **Blood `v0.0.25`** (`blood --version`)
- **Clang 16+** (for native compilation)
- **`wasm-ld`** (optional, only for rebuilding WebAssembly browser demos via `./scripts/build-web.sh`)

## Development Workflow

1. Fork the repository and create a feature branch (or isolated git worktree).
2. Make your changes using idiomatic **Blood `v0.0.25`** syntax:
   - Explicit `pub` / `priv` visibility on all items and fields
   - No `let mut` (bindings are reassignable by default)
   - Line comments `//` / `///` only (no `/* */`)
   - Quoted test names: `test "descriptive_name" { ... }`
   - Do not name receiver parameters `self`
   - Keep library crates at `caps: []` with **zero `std.Unsafe`** and **zero `TODO`/`FIXME`/`unimplemented` stubs**
   - Keep `crates/vogelleiche_web` and `examples/web_demos` freestanding (no `libm` calls, `@repr(C)` heap state for `wasm32-unknown-unknown`)
3. Run the full verification gate from the repository root before opening a PR:

```sh
blood test --all-reaching
blood check
blood lint
```

4. If you touched `crates/vogelleiche_web`, `examples/web_demos`, or `web/`, rebuild the WebAssembly bundle and verify it loads cleanly in a browser:

```sh
./scripts/build-web.sh
python3 -m http.server 8080 --directory web
```

## License

Unless you explicitly state otherwise, any contribution intentionally submitted for inclusion in Vogelleiche shall be dual-licensed under the [MIT License](/LICENSE-MIT) and [Apache-2.0 License](/LICENSE-APACHE), without any additional terms or conditions.
