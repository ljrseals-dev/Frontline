# How Frontline follows the Secret method

Based on the chain in *The Secret of Mastering Your Voice* by Lewis Seals and L. D. Windsor. The book itself is not included here.

| Order | Stage | In Frontline |
|---|---|---|
| 1 | Gain staging | Input. Aim for peaks of -12 to -6 dBFS |
| 2 | Character first | Grit: tanh saturation, anti-aliased |
| 3 | Noise before dynamics | Gentle expander, -55 dBFS, up to 12 dB |
| 4 | Corrective EQ | Clean: low cut, 300 Hz cut. De-esser at 6.5 kHz |
| 5 | Compression | Squeeze |
| 6 | Tonal EQ | Body at 150 Hz; Bite adds presence (4 kHz) and air (11 kHz) |
| 7 | Space | Slap and Plate, in parallel with the dry voice |
| 8 | Final level | Output, then a sample-peak limiter at -1 dBFS |

## Where it differs from the book

- The book puts reverb and delay on sends. A single plugin cannot create sends, so they run in parallel inside it.
- The limiter measures sample peaks, not true peaks (dBTP).
- There is no dither. Apply it once, last, when you export at a lower bit depth.
- There is no multiband compressor or noise bed yet.
- The compressor is a plain peak design, not a model of optical, FET or variable-mu hardware.
