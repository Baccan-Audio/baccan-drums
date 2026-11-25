# Baccan Drum Machine (`baccan-drums`)

First-party 16-pad analog drum synthesizer & WAV sample drum machine for **Baccan Studio** (and any **CLAP 1.2.2** host via `baccan-drums.clap`).

## Features

- **16 Polyphonic Drum Voices (GM MIDI 36–51)**: synthesized drum engines with deterministic xorshift32 noise, closed/pedal hi-hat choking of the open hi-hat, subtle stereo panning, and modulo wrapping so every MIDI key (`0..127`) triggers a drum cleanly.
- **Per-Pad Sample Slots** (built into Baccan Studio; not available in the standalone `.clap`): any pad (`0..15`) can hold a preloaded stereo `AudioClipBuffer` that replaces its synth voice, played with linear interpolation and sample-rate conversion. The audio can be changed while the plugin processes (`set_sample_slot`): immutable holders are handed over atomically and returned through a lock-free queue, so the audio thread never allocates, frees or locks.
- **Master Bus Shaping**: soft-clipping `tanh` Drive, 1-pole Master Tone low-pass filter, and smoothed Master Gain.
- **4 Factory Kits**: *Classic 808 Analog*, *Punchy 909 Club*, *Lo-Fi Dusty Kit*, and *Industrial Crunch*.
- **100 % AI / MCP & CLI Controllable**: every parameter and factory kit is self-describing and controllable via the Baccan Studio MCP JSON-RPC 2.0 server and `tools/baccan_ctl.py`.

## Pad Map (GM MIDI 36–51)

| Pad | MIDI Key | Drum Voice | Synthesis / Behavior |
| --- | --- | --- | --- |
| 0 | 36 | Kick | Pitch-enveloped sine + click transient |
| 1 | 37 | Rimshot | Resonant dual-oscillator triangle/sine + filtered click |
| 2 | 38 | Analog Snare | Pitched dual body + high-passed noise snare wires |
| 3 | 39 | Hand Clap | Multi-burst band-pass filtered noise envelope |
| 4 | 40 | Electric Snare | FM percussive tone + snappy high-passed noise |
| 5 | 41 | Low Tom | Pitch-swept low sine + attack transient |
| 6 | 42 | Closed Hat | Metallic 6-oscillator bank + noise HPF (chokes Open Hat) |
| 7 | 43 | Mid Tom | Pitch-swept mid sine + attack transient |
| 8 | 44 | Pedal Hat | Tight metallic bank + noise HPF (chokes Open Hat) |
| 9 | 45 | High Tom | Pitch-swept high sine + attack transient |
| 10 | 46 | Open Hat | Long metallic shimmer HPF (choked by Closed/Pedal Hat) |
| 11 | 47 | Crash Cymbal | Wide-band metallic bank + long noise wash |
| 12 | 48 | Ride Cymbal | Metallic shimmer + dual bell partials |
| 13 | 49 | Cowbell | Classic dual square (`540 Hz` / `800 Hz`) band-pass |
| 14 | 50 | Conga | Pitch-bent resonant sine + hand slap transient |
| 15 | 51 | Shaker | Soft-attack high-passed noise percussive shaker |

## Parameters (84, 20 in the CLAP build)

| ID | Name | Slug | Group | Unit |
| --- | --- | --- | --- | --- |
| 0 | Kick Pitch | `kick_pitch` | `KICK` | `Hz` |
| 1 | Kick Decay | `kick_decay` | `KICK` | `ms` |
| 2 | Kick Punch | `kick_punch` | `KICK` | `%` |
| 3 | Kick Level | `kick_level` | `KICK` | `%` |
| 4 | Snare Tune | `snare_tune` | `SNARE & CLAP` | `Hz` |
| 5 | Snare Decay | `snare_decay` | `SNARE & CLAP` | `ms` |
| 6 | Snare Snappy | `snare_snappy` | `SNARE & CLAP` | `%` |
| 7 | Snare Level | `snare_level` | `SNARE & CLAP` | `%` |
| 8 | Clap Level | `clap_level` | `SNARE & CLAP` | `%` |
| 9 | Hat Decay | `hat_decay` | `HATS & CYMBALS` | `ms` |
| 10 | Hat Tone | `hat_tone` | `HATS & CYMBALS` | `%` |
| 11 | Hat Level | `hat_level` | `HATS & CYMBALS` | `%` |
| 12 | Cymbal Level | `cymbal_level` | `HATS & CYMBALS` | `%` |
| 13 | Tom Tune | `tom_tune` | `TOMS & PERC` | `Hz` |
| 14 | Tom Decay | `tom_decay` | `TOMS & PERC` | `ms` |
| 15 | Tom Level | `tom_level` | `TOMS & PERC` | `%` |
| 16 | Perc Level | `perc_level` | `TOMS & PERC` | `%` |
| 17 | Drive | `drive` | `MASTER` | `%` |
| 18 | Master Tone | `master_tone` | `MASTER` | `Hz` |
| 19 | Master Gain | `master_gain` | `MASTER` | `dB` |

### Pad sample parameters (IDs 20–83, built into Baccan Studio)

Parameter `20 + pad * 4 + n`, named after the pad (for example `Kick Sample Gain`, slug `kick_sample_gain`), group `PAD SAMPLE: <pad>`. They act only on a pad that holds a sample.

| n | Name suffix | Range | Default |
| --- | --- | --- | --- |
| 0 | Sample Gain | -24 .. +24 dB | 0 dB |
| 1 | Sample Tune | -24 .. +24 semitones (changes length too) | 0 |
| 2 | Sample Start | 0 .. 100 % of the sample (1 ms fade-in when above 0) | 0 % |
| 3 | Sample Decay | 10 ms .. 8 s to -60 dB, or `Full` | Full |

Samples pass through the pad group's level and the master section. Factory kits set parameters 0–19 only.

## AI / MCP & CLI Control

`baccan-drums` conforms to the Baccan First-Party AI Control Standard:

- Every parameter exposes `id`, `name`, `slug`, `group`, `unit`, `default_normalized`, and lock-free formatted display values.
- All 4 factory kits and all parameters are inspectable via `baccan://plugins/catalog` and `baccan://plugins/{instance_id}/parameters`, and controllable via `plugin_set_param`, `plugin_set_params_batch`, `plugin_load_preset`, and `tools/baccan_ctl.py` with full `CommandBus` Undo/Redo support.

## License

GPL-3.0-or-later — Copyright (c) 2026 Baccan Audio / Daino Selvatico.
