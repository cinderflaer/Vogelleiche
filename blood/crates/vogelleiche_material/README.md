# `vogelleiche_material`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,382-b8142c?style=flat-square" alt="1,382 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Material pipeline core: alpha blending modes, render phase routing, declarative bind group layouts with validation, hashable pipeline cache keys, material descriptors with specialization hooks, and a dirty-tracking material registry.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `1,382` lines · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_asset`, `vogelleiche_shader`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/alpha.blood` | `AlphaMode` (`Opaque`, `Mask(f32)`, `Blend`, `Premultiplied`, `AlphaToCoverage`, `Add`, `Multiply`, `is_opaque`, `is_mask`, `is_transparent`, `mask_cutoff`, `default_render_phase`, canonical `Eq`/`Hash`) |
| `src/phase.blood` | `RenderPhaseType` (`Opaque`, `AlphaMask`, `Transmissive`, `Transparent`, `Deferred`), `DrawFunctionId`, `OpaqueRendererMethod` (`Forward`, `Deferred`, `Auto`), `MaterialRenderPhase`, `classify_render_phase` |
| `src/bind_group.blood` | `ShaderStageVisibility`, `MaterialBindGroupSlot`, `MaterialBindingKind` (`UniformBuffer`, `StorageBuffer`, `Texture2d`, `Sampler`), `MaterialBindGroupEntry`, `BindGroupLayoutError`, `MaterialBindGroupLayout` with `validate` |
| `src/key.blood` | `ErasedMaterialKey`, `MaterialPipelineKey` (`mesh_key_bits`, `bind_group_data`, `alpha_mode`, `shader_defs`, `std.Eq` + `std.Hash` for pipeline cache maps) |
| `src/descriptor.blood` | `CullMode`, `SpecializedMaterialPipeline`, `MaterialDescriptor` (vertex/fragment/prepass/deferred shader handles, alpha/opaque/cull/depth-bias/unlit settings, `build_shader_defs`, `specialize_pipeline` hook) |
| `src/registry.blood` | `MaterialRegistry` (descriptor storage by `AssetId`, draw function mapping, phase computation, shader def generation, specialization dispatch, and dirty tracking for render extraction) |
| `src/vogelleiche_material_tests.blood` | Unit tests covering `AlphaMode` phase classification, `MaterialPipelineKey` hashing/equality/cache lookup, `MaterialBindGroupLayout` validation, `MaterialDescriptor` specialization, and `MaterialRegistry` lifecycle/dirty tracking |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_material
blood check crates/vogelleiche_material
blood lint crates/vogelleiche_material
```
