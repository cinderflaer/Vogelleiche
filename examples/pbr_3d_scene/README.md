# `pbr_3d_scene`

Full 3D PBR scene showcase in Pure Blood using Vogelleiche.

Demonstrates:
- Procedural cuboid and UV sphere generation (`vogelleiche_mesh`)
- `StandardMaterial` and `DistanceFog` (`vogelleiche_pbr`)
- `DirectionalLight`, `PointLight`, and `ClusteredLightsGrid` (`vogelleiche_light`)
- `PerspectiveProjection` camera (`vogelleiche_camera`)
- `RenderGraph` + `Bloom` + `Fxaa` + `Tonemapping` (`vogelleiche_render`, `vogelleiche_post_process`, `vogelleiche_anti_alias`, `vogelleiche_core_pipeline`)
- Solari ReSTIR `Reservoir` (`vogelleiche_solari`)
- GLB 2.0 binary container round-trip (`vogelleiche_gltf`)
- Z-buffered Lambertian 3D software rasterization via `vogelleiche.FrameRenderer` with 5×7 pixel-font `"VOGELLEICHE PBR 3D"` HUD overlay -> BMP/PPM export (`--save <path>`), 24-bit TrueColor ANSI (`--ansi`), and ASCII preview

## Run

```sh
blood test pbr_3d_scene
blood build pbr_3d_scene.main --release -o /tmp/vl_pbr_3d_scene
/tmp/vl_pbr_3d_scene --gpu --save /tmp/pbr_3d_scene.png
/tmp/vl_pbr_3d_scene --window
/tmp/vl_pbr_3d_scene --cpu --ansi
```
