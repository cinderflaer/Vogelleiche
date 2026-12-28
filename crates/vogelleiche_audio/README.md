# `vogelleiche_audio`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-1,219-b8142c?style=flat-square" alt="1,219 lines">
  <img src="https://img.shields.io/badge/Tests-8%2F8-2f855a?style=flat-square" alt="8/8 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Volume & decibel math, playback settings, 3D spatial stereo panning, pure-Blood RIFF/WAVE PCM codec, controllable `AudioSink`, software `AudioMixer`, and OS WAV file I/O & PipeWire/ALSA playback output.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `1,219` lines · `8/8` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** `vogelleiche_math`, `vogelleiche_transform`

## Modules

| Module | Contents |
| :--- | :--- |
| `src/volume.blood` | `Volume` (`Linear(f32)`, `Decibels(f32)` with `to_linear`, `to_decibels`, `scale`, `mul`, `VOLUME_SILENT`, `fade_towards`, percentage adjustments), `GlobalVolume` |
| `src/playback.blood` | `PlaybackMode` (`Once`, `Loop`, `Despawn`, `Remove`), `SpatialScale` (`new`, `new_2d`), `PlaybackSettings` (`PLAYBACK_ONCE`/`LOOP`/`DESPAWN`/`REMOVE`, `with_volume`, `with_speed`, `with_spatial`, `paused`, `muted`) |
| `src/spatial.blood` | `SpatialListener` (left/right ear offsets, `new`, `from_gap`), `SpatialGains`, `SpatialSettings` (stereo panning + inverse-distance attenuation from `vogelleiche_transform.GlobalTransform`) |
| `src/audio_source.blood` | `AudioSource`, `DecodedAudio`, `WavError`, RIFF/WAVE 8/16-bit mono/stereo PCM `decode_wav` & 16-bit `encode_wav` |
| `src/sink.blood` | `AudioSink` (`volume`, `speed`, `is_paused`, `is_muted`, `empty`, `position_secs`, `play`, `pause`, `toggle_playback`, `mute`, `unmute`, `stop`, `set_volume`, `set_speed`, `set_spatial`), `AudioMixer` (stereo software mixer with speed resampling, looping, and spatial panning) |
| `src/os_output.blood` | `AudioCodecError`, `save_wav_file` / `load_wav_file` (`std.sys.Fs`), `AudioOutputBackend` (`PipeWire`, `Alsa`, `Null`), `audio_play_command` (`pw-play`/`aplay`), and `play_wav_file` (`std.sys.Process`) |
| `src/dsp.blood` | `BiquadKind` (`LowPass`, `HighPass`, `BandPass`, `AllPass`, `LowShelf`, `HighShelf`), RBJ Cookbook `BiquadCoeffs`, stateful stereo `BiquadFilter` with NaN/denormal guards |
| `src/reverb.blood` | `ReverbConfig`, stereo `Freeverb` / Schroeder reverberator (8 parallel damped comb filters + 4 series allpass diffusers per channel) |
| `src/bus.blood` | `AudioBusId`, `MASTER_BUS_ID`, `AudioBus`, `AudioBusGraph` (hierarchical sub-bus routing, cycle rejection, per-bus Biquad + Freeverb chains, topological mixing) |
| `src/hrtf.blood` | `HrtfConfig`, `HrtfCoords`, `HrtfSpatializer` (Pure-Blood KEMAR-modeled binaural ITD fractional delay, head-shadow ILD low-pass, pinna elevation notch, air absorption) |
| `src/stream.blood` | `ImaAdpcmState`, 4:1 RIFF/WAVE IMA-ADPCM (`0x0011`) encoder/decoder, RFC 3533 `OggPage` + `ogg_crc32` + `OggDemuxer`, chunked seekable `AudioStreamDecoder` |
| `src/vogelleiche_audio_tests.blood` | Linear↔dB conversions, playback builders, mono/stereo/8-bit WAV round-trips, spatial panning, and multi-sink software mixing tests |
| `src/dsp_hrtf_stream_tests.blood` | Biquad frequency response, Freeverb tail decay & dry passthrough, BusGraph routing & cycle rejection, HRTF ITD/ILD/elevation, IMA-ADPCM SNR & streaming seek, and OGG CRC-32 tests |
| `src/os_output_tests.blood` | `MemFs` WAV file save/load round-trip tests and PipeWire/ALSA/Null command builder & playback tests |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_audio
blood check crates/vogelleiche_audio
blood lint crates/vogelleiche_audio
```
