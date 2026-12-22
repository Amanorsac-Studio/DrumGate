# Design decisions

What was chosen, and what it was chosen over.

**Three linear-phase bands, 512 samples each way at 48 kHz.** 1.0.0 used a 257-tap filter. Measured with its default band of 120 Hz to 8 kHz, it still removed half of everything at 20 Hz, because a filter that short cannot separate anything below roughly 500 Hz. The new filter is four times longer. Minimum-phase crossovers would cost no latency, but they shift phase even when the gate is open, which matters when a close mic is mixed with overheads. This design returns the input sample for sample when the gate is open.

**Lookahead lives inside the filter delay.** The filter needs 10.7 ms anyway, so up to 5 ms of lookahead adds nothing to latency.

**The filter stops growing above 96 kHz.** At 192 kHz the crossovers are half as sharp. Keeping them equally sharp would double an already high cost.

**One detector for all bands.** Separate thresholds per band make a multiband gate, which is harder to set and lets a cymbal open the highs by itself.

**The threshold is only on the display.** A knob as well would be a second control for the same value.

**Mix is hidden, not deleted.** Parameter identifiers are permanent, so old automation has to keep working. When a 1.0.0 session loads, Mix is folded into the Depth that gives the same closed level.

**Learn uses the detector level, not machine learning.** It splits the peaks into two groups and sits in the gap. It is predictable, runs offline, and says so when it has too little to go on.

**No drum recognition, levelling or MIDI output.** Oxford Drum Gate 2 does these well. They are different products inside a gate.

**Colour has one meaning each.** Amber is what the trigger hears. Ice blue is what comes out.

**The installers follow the studio's packaging standard, with three exceptions.** Apple's Installer has no field for a second plug-in folder, so the macOS read-me explains how to copy it. Its window follows the Mac's own light or dark appearance and button colour. And its last page lists every path rather than only the parts chosen, because that page is fixed text.

**The Windows installer needs an administrator.** 1.0.0 installed for one user without one, but into a folder that some DAWs do not scan.

## Research

- [FabFilter Pro-G help](https://www.fabfilter.com/help/pro-g/using/overview): one shared level display, hysteresis kept out of the main controls.
- [Sound On Sound on Oxford Drum Gate](https://www.soundonsound.com/reviews/sonnox-oxford-drum-gate) and [Drum Gate 2](https://www.soundonsound.com/reviews/sonnox-oxford-drum-gate-2): decay per frequency, marks on each hit, shorter decay for softer hits.
- [Tape Op on Black Salt Audio Silencer](https://tapeop.com/reviews/gear/165/silencer-drum-gate-plug-in): a threshold dragged on the waveform, and bleed control aimed at the top end.
- [Sound On Sound on Denise Poltergate](https://www.soundonsound.com/reviews/denise-audio-poltergate): listening to what is removed, and an adjustable curve.
