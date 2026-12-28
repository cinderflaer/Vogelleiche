# `vogelleiche_clipboard`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/LOC-535-b8142c?style=flat-square" alt="535 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Clipboard resource, pluggable backend hooks, and pure-Blood Linux Wayland (`wl-clipboard`) / X11 (`xclip`, `xsel`) OS clipboard adapter with automatic in-memory fallback.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Stats:** `5` `.blood` files · `535` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/lib.blood` | `ClipboardError`, `ClipboardContent` (`Text`/`Empty`), `ClipboardBackendHooks`, `ClipboardBackend` (`InMemory`/`Custom`), `Clipboard` |
| `src/os_backend.blood` | `ClipboardDriverKind` (`WaylandWlClipboard`, `X11Xclip`, `X11Xsel`, `Memory`), `detect_linux_driver`, `detect_linux_driver_from_env`, `clipboard_read_command`, `clipboard_write_command`, and `OsClipboardAdapter` (`std.sys.Process` + `std.sys.Env`) |
| `src/lib_tests.blood` | Unit tests for in-memory and custom clipboard backends |
| `src/os_backend_tests.blood` | Deterministic tests for Linux Wayland/X11/Memory driver selection, env detection, command construction, and memory fallback |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_clipboard
blood check crates/vogelleiche_clipboard
blood lint crates/vogelleiche_clipboard
```
