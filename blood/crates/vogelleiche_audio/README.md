# `vogelleiche_audio`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,079-b8142c?style=flat-square" alt="1,079 lines">
  <img src="https://img.shields.io/badge/Tests-6%2F6-2f855a?style=flat-square" alt="6/6 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Volume & decibel math, playback settings, 3D spatial stereo panning, pure-Blood RIFF/WAVE PCM codec, controllable `AudioSink`, and software `AudioMixer`.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `1,079` lines · `6/6` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_transform`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/volume.blood` | `Volume` (`Linear(f32)`, `Decibels(f32)` with `to_linear`, `to_decibels`, `scale`, `mul`, `VOLUME_SILENT`, `fade_towards`, percentage adjustments), `GlobalVolume` |
| `src/playback.blood` | `PlaybackMode` (`Once`, `Loop`, `Despawn`, `Remove`), `SpatialScale` (`new`, `new_2d`), `PlaybackSettings` (`PLAYBACK_ONCE`/`LOOP`/`DESPAWN`/`REMOVE`, `with_volume`, `with_speed`, `with_spatial`, `paused`, `muted`) |
| `src/spatial.blood` | `SpatialListener` (left/right ear offsets, `new`, `from_gap`), `SpatialGains`, `SpatialSettings` (stereo panning + inverse-distance attenuation from `vogelleiche_transform.GlobalTransform`) |
| `src/audio_source.blood` | `AudioSource`, `DecodedAudio`, `WavError`, RIFF/WAVE 8/16-bit mono/stereo PCM `decode_wav` & 16-bit `encode_wav` |
| `src/sink.blood` | `AudioSink` (`volume`, `speed`, `is_paused`, `is_muted`, `empty`, `position_secs`, `play`, `pause`, `toggle_playback`, `mute`, `unmute`, `stop`, `set_volume`, `set_speed`, `set_spatial`), `AudioMixer` (stereo software mixer with speed resampling, looping, and spatial panning) |
| `src/vogelleiche_audio_tests.blood` | Linear↔dB conversions, playback builders, mono/stereo/8-bit WAV round-trips, spatial panning, and multi-sink software mixing tests |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_audio
blood check crates/vogelleiche_audio
blood lint crates/vogelleiche_audio
```
