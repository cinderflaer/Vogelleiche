# `vogelleiche_color`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-5,445-b8142c?style=flat-square" alt="5,445 lines">
  <img src="https://img.shields.io/badge/Tests-12%2F12-2f855a?style=flat-square" alt="12/12 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

All 13 perceptual and display color spaces, exact gamut conversions, color operations, and 434 palette constants.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `24` `.blood` files · `5,445` lines · `12/12` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** None (`std` only)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/srgba.blood`, `src/linear_rgba.blood`, `src/xyza.blood` | `Srgba` (hex parser `#RGB`–`#RRGGBBAA`, gamma encode/decode, u8/f32 arrays), `LinearRgba`, `Xyza`, `RgbPrimaries` (`src/primaries.blood`) |
| `src/hsla.blood`, `src/hsva.blood`, `src/hwba.blood` | Cylindrical sRGB models (`Hsla`, `Hsva`, `Hwba`) with exact conversions |
| `src/laba.blood`, `src/lcha.blood` | CIE `Laba` and `Lcha` perceptual spaces |
| `src/oklaba.blood`, `src/oklcha.blood`, `src/okhsla.blood`, `src/okhsva.blood`, `src/okhwba.blood`, `src/okcolor_convert.blood` | Björn Ottosson Oklab/Okhsl/Okhsv/Okhwb spaces with Halley-method gamut intersection |
| `src/color.blood`, `src/color_ops.blood`, `src/color_range.blood`, `src/color_difference.blood` | Unified `Color` enum, `Alpha`, `Mix`, `Luminance`, `Hue`, `Saturation`, `Gray`, `EuclideanDistance`, `ColorRange<T>` |
| `src/palettes_basic.blood`, `src/palettes_css.blood`, `src/palettes_tailwind.blood` | 16 Basic, 132 CSS4/X11, and 286 Tailwind v4.3.0 palette constants |
| `src/lib_tests.blood` | Round-trip conversion accuracy, hex parsing, mixing, luminance, hue, and palette tests |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_color
blood check crates/vogelleiche_color
blood lint crates/vogelleiche_color
```
