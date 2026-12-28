# `vogelleiche_gltf`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,994-b8142c?style=flat-square" alt="2,994 lines">
  <img src="https://img.shields.io/badge/Tests-7%2F7-2f855a?style=flat-square" alt="7/7 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood glTF 2.0 and GLB binary asset loader with Base64 / `data:` URI decoding, GLB container parsing and encoding, full glTF 2.0 JSON schema parsing, strided binary accessor reading, and conversion into `vogelleiche_mesh.Mesh`, `vogelleiche_transform.Transform`, `vogelleiche_material.AlphaMode`, `vogelleiche_camera.Projection`, and `vogelleiche_animation.AnimationClip`.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `7` `.blood` files · `2,994` lines · `7/7` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_material`](../vogelleiche_material/README.md), [`vogelleiche_animation`](../vogelleiche_animation/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/error.blood` | `GltfError` and `GltfError.message` |
| `src/base64.blood` | RFC 4648 `encode_base64`, `decode_base64`, `DataUri`, `is_data_uri`, `decode_data_uri` |
| `src/glb.blood` | GLB 2.0 constants (`GLB_MAGIC`, `GLB_CHUNK_JSON`, `GLB_CHUNK_BIN`), `GlbContainer`, `parse_glb`, `encode_glb` |
| `src/document.blood` | Full glTF 2.0 JSON schema (`GltfDocument`, `GltfAssetHeader`, `GltfBuffer`, `GltfBufferView`, `GltfAccessor`, `GltfPrimitive`, `GltfMeshDef`, `GltfMaterialDef`, `GltfNodeDef`, `GltfSceneDef`, `GltfCameraDef`, `GltfSkinDef`, `GltfAnimationDef`, `GltfImageDef`, `GltfTextureDef`) and `parse_gltf_document` |
| `src/accessor.blood` | Strided and normalized binary accessor readers (`read_accessor_f32`, `read_accessor_u32`, `read_accessor_vec2`, `read_accessor_vec3`, `read_accessor_vec4`, `read_accessor_quat`, `read_accessor_mat4`, `read_accessor_u16x4`) |
| `src/loader.blood` | `GltfAssetLabel`, `GltfLoaderSettings`, `GltfMaterial`, `GltfNode`, `GltfScene`, `GltfCamera`, `GltfSkin`, `GltfMesh`, `Gltf`, `load_gltf_json`, `load_gltf_json_with_settings`, `load_glb`, `load_glb_with_settings` |
| `src/vogelleiche_gltf_tests.blood` | Unit tests for Base64 + `data:` URIs, GLB round-trip mesh loading, TRS/matrix transform decomposition, material alpha modes, camera extraction, animation clip decoding, interleaved strides, and skinning |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_gltf
blood check crates/vogelleiche_gltf
blood lint crates/vogelleiche_gltf
```
