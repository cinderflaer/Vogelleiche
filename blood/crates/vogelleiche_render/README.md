# `vogelleiche_render`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,389-b8142c?style=flat-square" alt="3,389 lines">
  <img src="https://img.shields.io/badge/Tests-11%2F11-2f855a?style=flat-square" alt="11/11 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Core renderer architecture for Vogelleiche: backend settings and MSAA configuration, render graph DAG scheduling with typed slot routing and sub-graphs, sorted and binned render phases with batch merging, CPU-side GPU staging buffers and coalescing slab allocator, queued pipeline cache with shader invalidation cascades, transient texture pooling and eviction, view targets with A/B ping-pong post-processing swaps, and bundled core WESL shaders.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `3,389` lines · `11` `.wesl` shaders · `11/11` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_extract`](../vogelleiche_extract/README.md), [`vogelleiche_window`](../vogelleiche_window/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/settings.blood` | `WgpuBackend`, `PowerPreference`, `RenderCreation`, `Msaa`, `RenderSettings`, `RenderStages`, `RenderSystems`, `render_schedule_label`, `extract_schedule_label` |
| `src/render_graph.blood` | `RenderLabel`, `SlotLabel`, `SlotType`, `SlotValue`, `SlotInfo`, `Edge`, `RenderGraphError`, `RenderGraphContext`, `RenderGraphNode`, `RenderGraph` (DAG with typed slot edges, sub-graphs, validation, Kahn topological `execution_order`, and `run`) |
| `src/render_phase.blood` | `PhaseItemId`, `CachedRenderPipelineId`, `CachedComputePipelineId`, `BatchRange`, `SortOrder`, `SortedPhaseItem`, `SortedRenderPhase` (`sort`, `merge_batches`), `BinnedPhaseItem`, `BinnedRenderPhase` (grouped bins + non-mesh items + batch range merging) |
| `src/gpu_buffer.blood` | `BufferUsages`, `BufferDescriptor`, `DirtyRange`, `GpuBuffer`, `UniformBuffer`, `DynamicUniformBuffer` (256-byte `MIN_UNIFORM_BUFFER_OFFSET_ALIGNMENT`), `StorageBuffer`, `BufferVec`, `SlabId`, `SlabAllocation`, `SlabStats`, `SlabAllocator` (free-list slab allocator with adjacent block coalescing) |
| `src/pipeline_cache.blood` | `VertexStepMode`, `VertexAttribute`, `VertexBufferLayout`, `RenderPipelineDescriptor`, `ComputePipelineDescriptor`, `PipelineState`, `PipelineCache` (queued render/compute compilation via `vogelleiche_shader.ShaderCache` with transitive `invalidate_shader` cascades) |
| `src/texture_cache.blood` | `CachedTexture`, `TextureCache` (frame-generation transient render-target pooling and unused eviction after `N` frames) |
| `src/view.blood` | `ColorGradingSection`, `ColorGradingGlobal`, `ColorGrading`, `ExtractedView`, `PostProcessWrite`, `ViewTarget` (double-buffered A/B ping-pong `post_process_write`), `ExtractedWindow`, `ExtractedWindows`, `RenderAppError`, `RenderApp` (`SubApp` + `ExtractPipeline` frame runner) |
| `src/shaders.blood` | `RENDER_SHADER_COUNT`, `RENDER_SHADER_PATHS`, `render_shader_paths` manifest for all `11` bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_render_tests.blood` | Unit tests for render graph topological execution, cycle/slot-mismatch errors, sub-graphs, sorted/binned phase sorting & batch merging, dynamic uniform 256-byte alignment, slab allocator coalescing, pipeline cache shader invalidation, texture cache eviction, view target ping-pong, and `RenderApp` frame execution |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_render
blood check crates/vogelleiche_render
blood lint crates/vogelleiche_render
```
