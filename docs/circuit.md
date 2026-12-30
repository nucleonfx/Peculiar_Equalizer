# The circuit behind Peculiar Equalizer
Source: a schematic of a parametric equalizer pedal, which is not in this repository.

Input buffer (Q1) > Level (IC1) > inverting stage (IC5) > inverting stage (IC5) > output buffer (Q9). The four bands take their signal between the two stages. A cut feeds it back into the first stage, a boost adds it to the second. Middle (IC3, IC4) and High (IC1, IC2) are state variable filters, Low (Q5) and Presence (Q6) are a resistor, a capacitor and a transistor.

| Printed on the pedal | Printed | Model |
|---|---|---|
| Level | -18 to +18 dB | -17.7 to +17.7 dB |
| Low | -18 to +18 dB | -18.3 to +18.3 dB at 50 Hz |
| Middle frequency | 100 Hz to 1.6 kHz | 94 Hz to 1.8 kHz |
| High frequency | 500 Hz to 8 kHz | 445 Hz to 8.7 kHz |

The width of Middle and High is fixed: Q about 1.1 at full boost or cut.

## Estimates (not on the schematic)
| Value | Chosen | Why | What would replace it |
|---|---|---|---|
| Curve of the level pots (type W) | straight, with a grounded centre | the end points don't depend on it | a measurement |
| Curve of the frequency pots (type C) | 15 % left at half a turn | usual for a reverse logarithmic pot | a measurement |
| 0 dBFS | 2 V peak | a hot guitar | - |
| Swing of the op amps | 7.9 V to each side | an 18 V supply, less 1 V at each end | - |
The pedal runs on 9 V, where the op amps give out at about 3.4 V. Below that both sound exactly the same.

## No latency
The circuit is solved at 176 kHz or more, with recursive filters around it. A sample that goes in counts in the same sample that comes out. The filters delay the sound by about 0.06 ms at 48 kHz, which a DAW can't and needn't correct.

## Simplified
Bypass is a short crossfade to the untouched input, not the pedal's FET switching. The transistors are taken as ideal buffers, and there is no noise.
