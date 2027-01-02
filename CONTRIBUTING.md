# Contributing to Vogelleiche

## Prerequisites

- **Blood `v0.0.30`** (`blood --version`)
- **Clang 16+** (native compilation)
- **`wasm-ld`** (only needed to rebuild the browser demos via `./scripts/build-web.sh`)

## Development Workflow

1. Fork the repository and create a feature branch or git worktree.
2. Follow Blood `v0.0.30` conventions:
   - Explicit `pub` / `priv` visibility on items and fields.
   - No `let mut` (bindings are reassignable by default).
   - Line comments `//` / `///` only (no `/* */`).
   - Quoted test names: `test "descriptive_name" { ... }`.
   - Do not name receiver parameters `self`.
   - Keep library crates at `caps: []` (except the top-level `vogelleiche` SDK), with zero `std.Unsafe` and no stubbed `TODO`/`FIXME`/`unimplemented` blocks.
   - Keep `crates/vogelleiche_web` and `examples/web_demos` freestanding for `wasm32-unknown-unknown` (no `libm` calls, `@repr(C)` heap state).
3. Run the verification gate from the repository root before opening a PR:

```sh
blood test --all-reaching
blood check
blood lint
```

4. If you change `crates/vogelleiche_web`, `examples/web_demos`, or `web/`, rebuild the WebAssembly bundle and test it in a browser:

```sh
./scripts/build-web.sh
python3 -m http.server 8080 --directory web
```

## License

Contributions submitted to Vogelleiche are licensed under the [MIT License](/LICENSE).
