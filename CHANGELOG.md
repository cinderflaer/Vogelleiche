# Changelog

All notable changes to **Vogelleiche** are documented in this file.

## `v0.20.0` — Initial Public Pure-Blood Release

### Highlights
- **100% Pure Blood `v0.0.25` Engine Library:** `64` modular engine packages (`crates/vogelleiche*`) + `6` runnable examples (`examples/`), `0` Rust/Cargo files, `0` UI editor crates, `0` `std.Unsafe`, and `168` bundled `.wesl` GPU shaders.
- **Zero-Unsafe ECS & Reflection Kernel:** Generational entities, `BlobVec`/`Table`/`SparseSet`, archetypes, Kahn-sorted schedules, reactive `Observer`s with `ChildOf` bubbling, component lifecycle `ComponentHooks`, conflict-free `ParallelScheduleExecutor`, ergonomic `TypedStore<T>`/`TypedResource<T>`/`TypedWorld`/`query1..3`, and v1/v2 dynamic reflection (`vogelleiche_reflect`, `vogelleiche_reflect2`).
- **Rendering, Lighting & Asset Codecs:** `RenderGraph`, 2D/3D core pipelines, Cook-Torrance PBR (`84` `.wesl`), FXAA/SMAA/TAA/CAS, Bloom/DoF/MotionBlur, Solari ReSTIR raytracing (`19` `.wesl`), Pure-Blood **PNG** (zlib/DEFLATE Stored/Fixed/Dynamic Huffman + all 5 filters), **TrueType (`.ttf`)** SFNT parser & anti-aliased rasterizer, glTF 2.0/GLB, RON world serialization, and RIFF WAV stereo audio mixer.
- **Live OS & Network Backends (`0` FFI):** Live TCP HTTP/1.1 JSON-RPC 2.0 VRP server/client (`std.sys.Net`), Linux 24-byte `evdev` gamepad driver, Wayland/X11 clipboard adapter, and PipeWire/ALSA WAV playback adapter.
- **Native WebAssembly (`wasm32-unknown-unknown`) Browser Demos:** Freestanding `vogelleiche_web` runtime + 640×360 HD playable browser bundle (`web/dist/vogelleiche_demos.wasm`, 92.6 KB) live on GitHub Pages featuring **Blood Arena** (Retro FPS Boomer-Shooter with Bunny-Hop, Slam-Storage, Rocket-Jump, Wall-Kick, Ground-Dash & Low-G Air-Glide), **Space Arcade**, and **PBR 3D Orbit**.
