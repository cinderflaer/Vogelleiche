# Security Policy

## Scope & Safety Invariants

Vogelleiche is engineered in **Pure Blood `v0.0.25`** with strict memory-safety and capability guarantees:

- **Zero `std.Unsafe`** across all engine library crates and examples.
- **Minimal Capabilities:** All library crates under `crates/` declare `caps: []`; host effects (`std.sys.Fs`, `std.sys.Net`, `std.sys.Env`, `std.sys.Process`) are explicitly requested via `needs { ... }` and supplied only by application entrypoints.
- **No Unaudited Cryptography:** Vogelleiche does not bundle custom cryptographic primitives or TLS implementations.
- **Remote Protocol (`vogelleiche_remote`):** `VrpTcpListener` is intended for local development and loopback (`127.0.0.1`) tooling; do not expose unauthenticated VRP sockets on untrusted public networks.

## Reporting a Vulnerability

If you discover a security vulnerability (such as a parser DoS/OOM in RON/PNG/TTF/glTF/WAV codecs, path traversal in `vogelleiche_asset`, or HTTP framing bug in `vogelleiche_remote`), please report it privately via **GitHub Security Advisories** on `cinderflaer/Vogelleiche` rather than opening a public issue.

Please include:
- A minimal reproducer (input bytes, command, or Blood snippet)
- The Blood toolchain version (`blood --version`)
- Observed vs. expected behavior
