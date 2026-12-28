# `vogelleiche_sprite_render`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,194-b8142c?style=flat-square" alt="1,194 lines">
  <img src="https://img.shields.io/badge/Tests-5%2F5-2f855a?style=flat-square" alt="5/5 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

2D sprite, 2D mesh, `ColorMaterial2d`, and tilemap chunk rendering pipeline for Vogelleiche: sprite extraction, z-depth sorting and texture batch merging (`SpriteBatch`, `SpriteBatcher`), 80-byte GPU `SpriteInstance` packing, `Mesh2dPipelineKey` shader-def specialization, 64-byte `Mesh2dUniform` and 80-byte `ColorMaterial2dUniform` std140 packing, `Material2dPipeline`, `TilemapChunkRender` `Rgba16Uint` tile packing, `SpriteRenderPlugin`, and all 16 bundled 2D WESL shader modules.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,194` lines · `16` `.wesl` shaders · `5/5` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md), [`vogelleiche_image`](../vogelleiche_image/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_shader`](../vogelleiche_shader/README.md), [`vogelleiche_material`](../vogelleiche_material/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_sprite`](../vogelleiche_sprite/README.md), [`vogelleiche_render`](../vogelleiche_render/README.md), [`vogelleiche_core_pipeline`](../vogelleiche_core_pipeline/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/sprite_render.blood` | `SpritePipelineKey`, `ExtractedSprite`, `SpriteInstance` (`SPRITE_INSTANCE_SIZE = 80`), `SpriteBatch`, `SpriteBatcher` (back-to-front z-sorting, contiguous texture batch merging, GPU instance buffer packing) |
| `src/mesh2d.blood` | `Mesh2dPipelineKey` (`to_shader_defs`, MSAA encoding), `Mesh2dUniform` (`MESH2D_UNIFORM_SIZE = 64`), `AlphaMode2d`, `Material2dKey`, `Material2dPipeline`, `ColorMaterial2d`, `ColorMaterial2dUniform` (`COLOR_MATERIAL_2D_UNIFORM_SIZE = 80`), `Wireframe2d`, `Wireframe2dConfig` |
| `src/tilemap_chunk.blood` | `TileOrientation`, `TileData`, `PackedTileData` (`PACKED_TILE_DATA_SIZE = 8`), `TilemapChunkRender` (`set_tile`, `get_tile`, `visible_tile_count`, `pack_tile_data_bytes`) |
| `src/plugin.blood` | `SpriteRenderPlugin` (`plugin_entry`, `register`) |
| `src/shaders.blood` | `SPRITE_RENDER_SHADER_COUNT` (`16`), `SPRITE_RENDER_SHADER_PATHS`, `sprite_render_shader_paths` manifest for all bundled `.wesl` shaders under `shaders/` |
| `src/vogelleiche_sprite_render_tests.blood` | Unit tests for sprite extraction/sorting/batching, 80-byte `SpriteInstance` packing, `Mesh2dPipelineKey`/`Mesh2dUniform`/`ColorMaterial2d` packing, `TilemapChunkRender`, plugin registration, and shader manifest |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_sprite_render
blood check crates/vogelleiche_sprite_render
blood lint crates/vogelleiche_sprite_render
```
