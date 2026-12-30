# De-Esser (de-esser-plugin)

De-esser that tells sibilants from bright vowels. One of nine plugins built on [plugin-core](https://github.com/GiorgosChr/plugin-core); the collection, development guides and Claude Code skills are in [plugins](https://github.com/GiorgosChr/plugins).

Keep this file, `docs/manual.md` and `docs/dsp.md` in step with the code. `docs/test-results.md`, `docs/parameters.md` and `docs/screenshot.png` are generated; never edit them by hand.

## Architecture

| File | Contents |
|---|---|
| `source/Processor.h`, `.cpp` | detector, dynamic shelf, parameters, presets |
| `source/Editor.h`, `.cpp` | history, detector range display, controls |
| `tests/Tests.cpp` | Plugin-specific measurements, screenshot settings, list of transparent settings |
| `CMakeLists.txt` | One `pc_add_plugin` call |
| `libs/plugin-core` | Submodule: DSP, `PluginBase`, UI kit, test harness, `pc_add_plugin` |
| `libs/JUCE` | Submodule, pinned to 9.0.7 |

`Processor` derives from `pc::PluginBase` and overrides `prepare`, `clear`, `render`, `latency`, `maxLatency` and `createEditor`. The base class handles buses, state, presets, undo, A/B, bypass, metering and the 64-sample grid. `render()` works in place on at most 64 samples of 64-bit audio.

The plugin has an optional stereo sidechain bus; `render()` receives it as the second argument, or null when the host leaves it unconnected.

Parameters are declared in `layout()` at the top of `Processor.cpp` and read through `pc::ParamRef`. **IDs and choice orders are part of saved projects: append, never rename or reorder.** The plugin code `Dees` and manufacturer code `Gchr` must not change either.

`Editor` derives from `pc::EditorBase`. Its constructor must call `open()` as the last statement.

## DSP

### Detector

A 24 dB/oct band pass (low cut plus high cut) isolates the sibilant range. Two peak envelopes run in parallel: the band (4 ms fall) and the whole signal (15 ms fall). In Voice mode the band level is multiplied by the square of its share of the whole signal. A sibilant is almost all band and keeps its level; a bright vowel is mostly body and falls far below the threshold.

The result feeds the shared soft-knee curve (ratio 6:1, knee 6 dB) with the reduction limited by **Range**.

### Split band

The reduction drives a second-order high shelf that starts at 0.8 times the band's lower edge, redesigned every 16 samples and interpolated per sample. At rest the shelf has exactly 0 dB and the signal passes unchanged. No crossover is involved, so the plugin does not colour the phase while idle.

## Technical decisions

- A dynamic shelf instead of a crossover: nothing happens to the signal while there is nothing to remove.
- Lookahead on by default, because sibilants start abruptly.
- Nothing from ZL-Audio's (A)GPL code is reused, so that this source can be MIT.

## Dependencies

JUCE 9.0.7 (AGPLv3 or commercial) and plugin-core (MIT, includes the Inter typeface under OFL 1.1). See `THIRD_PARTY.md`.

## Build

```sh
git submodule update --init            # not --recursive
cmake -B build && cmake --build build --config Release --parallel
```

When the plugin is part of the `plugins` workspace, that build supplies JUCE and plugin-core, and the submodules here stay empty.

## Testing

```sh
./build/de-esser-plugin-tests                       # all cases, each in its own process; CPU cases last, alone
./build/de-esser-plugin-tests --filter=CPU          # cases whose name contains the text
./build/de-esser-plugin-tests --no-timing           # on shared machines: CPU figures without limits
./build/de-esser-plugin-tests --report=docs/test-results.md
./build/de-esser-plugin-tests --parameters=docs/parameters.md
./build/de-esser-plugin-tests --screenshot=docs/screenshot.png
PC_RECORDINGS=~/some/audio ./build/de-esser-plugin-tests     # adds real recordings, every preset
```

A failing measurement is a bug until proven otherwise: fix the code, or show that the expectation was wrong and write down why. Do not widen a limit to make a test pass.

## Actual results

2026-12-30, Apple Silicon, macOS: **85 of 85 checks passed**. pluginval 1.0.4 (VST3, strictness 10) and `auval -strict` (AU) passed. Selected figures; the full list is in `docs/test-results.md`:

| Measurement | Result |
|---|---|
| Split band, 48.0 kHz: "s" segments | -6.941 dB |
| Split band, 48.0 kHz: vowels | -1.85e-05 dB |
| Wide band, 48.0 kHz: "s" segments | -7.994 dB |
| Wide band, 48.0 kHz: vowels | -0.026 dB |
| Voice: "s" segments | -11.982 dB |
| Voice: vowels | -0.038 dB |
| Any source: vowels | -5.75 dB |
| default settings, stereo, 48 kHz: share of one core | 1.001 % |
| default settings, stereo, 192 kHz: share of one core | 3.903 % |

## Known issues

- Voice mode expects a single voice. On a full mix the share of the band is always small; use Any source there.
- Binaries are not signed or notarised.

## Development history

- 1.0.0 (December 2026): first version.

## Future tasks

- Automatic threshold that follows the voice level
- Mid/side operation
