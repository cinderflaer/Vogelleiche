# `vogelleiche_image`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-3,091-b8142c?style=flat-square" alt="3,091 lines">
  <img src="https://img.shields.io/badge/Tests-12%2F12-2f855a?style=flat-square" alt="12/12 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

CPU-side texture images, GPU descriptor & sampler metadata, pure-Blood PNG (RFC 2083 + RFC 1950 zlib + RFC 1951 DEFLATE)/PPM/BMP/TGA codecs, magic-byte format detection, and guillotine dynamic texture atlases.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Stats:** `8` `.blood` files · `3,091` lines · `12/12` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_color`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/texture.blood` | `Extent3d`, `TextureDimension` (`D1`/`D2`/`D3`), `TextureFormat` (10 formats with `pixel_size_bytes`, `is_srgb`, `is_depth`, sRGB suffix helpers), `TextureUsages` bitflags, `TextureDescriptor` |
| `src/sampler.blood` | `ImageAddressMode`, `ImageFilterMode`, `ImageCompareFunction`, `ImageSamplerBorderColor`, `ImageSamplerDescriptor`, `ImageSampler` (`Default`, `Descriptor`) |
| `src/image.blood` | `Image` (`new`, `new_fill`, `new_uninit`, `transparent`, `width`, `height`, `depth`, `size`, `size_f32`, `aspect_ratio`, `pixel_bytes`, `get_color_at`, `set_color_at`, `convert`, `resize`, `reinterpret_size`, `blit_rect`, `flip_vertical`, `generate_mip_level` linear-space 2x2 box-filter) |
| `src/codec.blood` | `ImageFormat.from_magic_bytes` (PNG, JPEG, GIF, WebP, BMP, TGA, DDS, KTX2, PNM, HDR, EXR), `CodecError`, pure-Blood PPM (`P6`) encode/decode, 24/32-bit BMP encode/decode, uncompressed TGA encode/decode |
| `src/png.blood` | Pure-Blood IEEE 802.3 `crc32`, zlib `adler32`, RFC 1950 `zlib_compress`/`zlib_decompress`, RFC 1951 `deflate_decompress` (stored, fixed Huffman, dynamic Huffman + LZ77), and RFC 2083 `encode_png`/`decode_png` (color types 0/2/3/4/6, `PLTE`+`tRNS`, all 5 scanline filters including Paeth) |
| `src/texture_atlas.blood` | `TextureAtlasLayout` (`new_empty`, `from_grid`, `add_texture`, `len`, `is_empty`, `get_rect`, `get_uv_rect`), `TextureAtlas`, `DynamicTextureAtlasBuilder` (2D guillotine packer) |
| `src/vogelleiche_image_tests.blood` | Format metadata, pixel color access & format conversion, blitting/flip/mipmaps, PPM/BMP/TGA round-trips, grid & dynamic atlas packing tests |
| `src/png_tests.blood` | CRC-32/Adler-32 test vectors, stored/fixed/dynamic DEFLATE decompression, PNG RGBA & grayscale round-trips, all 5 scanline filters, indexed `PLTE`+`tRNS`, and corrupt signature/CRC/Adler-32 rejection tests |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_image
blood check crates/vogelleiche_image
blood lint crates/vogelleiche_image
```
