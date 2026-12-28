# Changelog

All notable changes to **Vogelleiche** are recorded here.

## `v0.20.0`: Initial Public Pure-Blood Release

- **Pure Blood `v0.0.25` engine library**: `64` library packages (`crates/vogelleiche*`), `6` runnable examples (`examples/`), `0` Rust/Cargo files, `0` `std.Unsafe`, and `168` bundled `.wesl` shaders.
- **ECS and reflection kernel**: Generational entities, `BlobVec`/`Table`/`SparseSet`, archetypes, Kahn-sorted schedules, `Observer` bubbling with `ChildOf`, `ComponentHooks`, `ParallelScheduleExecutor`, `TypedStore<T>`/`TypedResource<T>`/`TypedWorld`/`query1..3`, and v1/v2 reflection (`vogelleiche_reflect`, `vogelleiche_reflect2`).
- **Rendering, lighting, and codecs**: `RenderGraph`, 2D/3D pipelines, Cook-Torrance PBR (`84` `.wesl`), FXAA/SMAA/TAA/CAS, Bloom/DoF/MotionBlur, Solari ReSTIR raytracing (`19` `.wesl`), Pure-Blood PNG (zlib/DEFLATE + 5 filters), TrueType (`.ttf`) rasterizer, glTF 2.0/GLB, RON serialization, and RIFF WAV stereo mixer.
- **OS and network drivers without FFI**: Live TCP HTTP/1.1 JSON-RPC 2.0 VRP server/client (`std.sys.Net`), Linux 24-byte `evdev` gamepad driver, Wayland/X11 clipboard adapter, and PipeWire/ALSA WAV playback.
- **WebAssembly (`wasm32-unknown-unknown`) browser demos**: Freestanding `vogelleiche_web` runtime and a `90.3 KB` 640×360 browser bundle (`web/dist/vogelleiche_demos.wasm`) shipping Blood Arena, Space Arcade, and PBR 3D Orbit.
