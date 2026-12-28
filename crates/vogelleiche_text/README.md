# `vogelleiche_text`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-4,060-b8142c?style=flat-square" alt="4,060 lines">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood TrueType (`.ttf`) SFNT font parser & anti-aliased glyph rasterizer, multi-line text layout, RGBA8 dynamic glyph texture atlases, rich multi-span text buffers, password masking, viewport scrolling, and UTF-8 char-boundary-safe text editing.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `11` `.blood` files · `4,060` lines · `9/9` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_color`, `vogelleiche_image`, `vogelleiche_asset`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/error.blood` | `TextError` (`NoSuchFont`, `NoSuchFontFamily`, `FailedToAddGlyph`, `FailedToGetGlyphImage`, `MissingAtlasTexture`, `InconsistentAtlasState`, `DegenerateScaleFactor`) |
| `src/font.blood` | `Font`, `FontWeight` (100–900 presets, `is_bold`), `FontStyle`, `FontSmoothing`, `LineHeight` (`Px`, `RelativeToFont`), `TextFont`, `TextColor`, `TextBackgroundColor`, `Underline`, `Strikethrough` |
| `src/bounds.blood` | `Justify` (`Left`, `Center`, `Right`, `Justified`), `LineBreak` (`WordBoundary`, `AnyCharacter`, `WordOrCharacter`, `NoWrap`), `TextLayout`, `TextBounds` (`TEXT_BOUNDS_UNBOUNDED`, `from_width`, `new`) |
| `src/text.blood` | `SpanByteRange`, `TextSpan`, `TextBuffer` (multi-span rich text container with `full_text`, `span_at_byte_offset`, `span_byte_range`) |
| `src/glyph.blood` | `GlyphAtlasLocation`, `GlyphAtlasInfo`, `PositionedGlyph`, `SectionRect`, `TextLayoutInfo` |
| `src/font_atlas.blood` | `GlyphCacheKey`, `FontAtlasKey`, `FontAtlas`, `FontAtlasSet` (backed by `vogelleiche_image.DynamicTextureAtlasBuilder` & `Image` with glyph deduplication and overflow pages), `rasterize_glyph_bitmap` |
| `src/pipeline.blood` | `GlyphMetrics`, `measure_char_metrics`, `TextPipeline` (`measure`, `layout_text` with word/char/no-wrap, explicit `\n`, `Justify` alignment, `TextBounds`, `section_rects`, and `PositionedGlyph` generation) |
| `src/editing.blood` | `TextCursor`, `TextSelection`, `TextMasking`, `TextScroll`, `TextEditBuffer` (UTF-8 char-boundary-safe insert, backspace, delete, cursor/word/line navigation, select all, copy/cut/replace, `max_chars`) |
| `src/ttf.blood` | Pure-Blood TrueType (`.ttf`) SFNT binary parser (`TtfFont.parse` for `head`/`maxp`/`hhea`/`hmtx`/`cmap` Format 4 & 12/`loca` 16 & 32-bit/`glyf` simple outlines with implicit Bezier midpoints), 8x oversampled analytical scanline `rasterize_glyph`, `RasterizedGlyph.to_rgba_image`, `TtfFont.glyph_metrics`, and `rasterize_into_atlas` |
| `src/vogelleiche_text_tests.blood` | Unit tests for font metadata, span lookup, atlas caching/deduplication/overflow, wrapping modes, justification, bounds measurement, masking, scroll clamping, and UTF-8 text editing |
| `src/ttf_tests.blood` | Synthetic spec-compliant SFNT `.ttf` builder, `head`/`maxp`/`hhea`/`hmtx`/`cmap` (Format 4 & 12)/`loca`/`glyf` parsing, quadratic Bezier anti-aliased rasterization coverage, and `FontAtlas` packing tests |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_text
blood check crates/vogelleiche_text
blood lint crates/vogelleiche_text
```
