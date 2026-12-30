# De-Esser: manual

De-esser that tells sibilants from bright vowels. See [parameters.md](parameters.md) for all ranges and defaults.

![De-Esser](screenshot.png)

## Display

The scrolling display shows the input in grey, the output in colour and the gain reduction in red, hanging from the top. Drag the dashed line to set the threshold.

In the lower display, drag the two edges to set the range the detector listens to. **Listen to detector** plays exactly that range.

## Detection

- **Voice** reacts to sounds that are *mostly* high frequency. An "s" passes, a bright vowel does not, even at the same level in the band.
- **Any source** reacts to the level in the band alone. Use it on cymbals, guitars and mixes.

## Processing

- **Split band** turns down only what lies above the lower edge. The body of the voice is untouched.
- **Wide band** turns the whole signal down for the length of the sibilant, which can sound more natural on a solo voice.

## Setting it up

1. Turn on **Listen to detector** and move the edges until the sibilants stand out. Female voices usually need 6 to 9 kHz, male voices 4 to 7 kHz.
2. Turn listening off and lower the threshold until the red trace moves on every "s" and stays still in between.
3. Limit the **Range** to 5 to 8 dB. More than that begins to lisp.

**Lookahead** is on by default and adds 12 ms of latency. Turn it off for live use.

## The window

| Control | Effect |
|---|---|
| Preset menu, `<` `>` | Factory presets, your own presets, save, show the preset folder |
| Undo, Redo | Parameter changes |
| A / B, Copy | Two complete settings to compare; Copy sends the current one to the other slot |
| Bypass | Click-free, with the delay kept, so the timing never jumps |
| Knobs | Drag, or type into the value; double-click resets |
| Level meters | Left input, right output, with peak hold; click to reset |
| Bottom right corner | Resizes the window; the size is saved with the project |

Hover over a control for an explanation.
