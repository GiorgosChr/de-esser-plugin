# De-Esser: DSP reference

Shared building blocks (filters, detector, oversampler, crossovers, linear-phase convolution) live in [plugin-core](https://github.com/GiorgosChr/plugin-core/blob/main/docs/dsp.md); this page covers how the De-Esser uses them. Measurements are in [test-results.md](test-results.md).

## Detector

A 24 dB/oct band pass (low cut plus high cut) isolates the sibilant range. Two peak envelopes run in parallel: the band (4 ms fall) and the whole signal (15 ms fall). In Voice mode the band level is multiplied by the square of its share of the whole signal. A sibilant is almost all band and keeps its level; a bright vowel is mostly body and falls far below the threshold.

The result feeds the shared soft-knee curve (ratio 6:1, knee 6 dB) with the reduction limited by **Range**.

## Split band

The reduction drives a second-order high shelf that starts at 0.8 times the band's lower edge, redesigned every 16 samples and interpolated per sample. At rest the shelf has exactly 0 dB and the signal passes unchanged. No crossover is involved, so the plugin does not colour the phase while idle.

## Shared conventions

- Processing is 64 bit, in blocks of at most 64 samples cut on a grid that starts with the stream. Results therefore do not depend on the host's buffer size.
- Parameter changes are smoothed; nothing allocates, locks or waits on the audio thread.
- Bypass crossfades to a dry signal with the same latency.
- Input that is not a finite number is replaced by silence.
