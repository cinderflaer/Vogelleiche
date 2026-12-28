# `vogelleiche_shader`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,038-b8142c?style=flat-square" alt="1,038 lines">
  <img src="https://img.shields.io/badge/Tests-4%2F4-2f855a?style=flat-square" alt="4/4 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Shader source representation (WGSL/WESL/GLSL/SPIR-V), import directive parsing, conditional/import preprocessor with cycle detection, and dependency-tracking shader cache.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `4` `.blood` files · `1,038` lines · `4/4` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** none

## Modules

| Module | Contents |
| :--- | :--- |
| `src/shader.blood` | `ShaderStage`, `ShaderSource`, `ShaderDefVal`, `ShaderImport`, `ValidateShader`, `Shader`, `parse_imports` |
| `src/preprocessor.blood` | `PreprocessError`, `ShaderPreprocessor` (`#ifdef`, `#ifndef`, `#if`, `#elif`, `#else`, `#endif`, `#define_import_path`, `#{DEF}` substitution, recursive `#import` with cycle detection) |
| `src/shader_cache.blood` | `ShaderId`, `CachedPipelineId`, `ShaderCacheError`, `ShaderCache` (caching, import graph, transitive invalidation, dirty pipeline tracking) |
| `src/vogelleiche_shader_tests.blood` | Unit tests for shader constructors, directive parsing, preprocessing, cycle detection, and transitive cache invalidation |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_shader
blood check crates/vogelleiche_shader
blood lint crates/vogelleiche_shader
```
