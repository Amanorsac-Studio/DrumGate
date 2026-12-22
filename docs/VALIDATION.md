# Test record

AFD Gate 2.0.0, Release build, Windows 11, JUCE 9.0.0, Intel Core i5-1235U.

## Passed

**Engine**, 86 checks. At 44.1, 48, 88.2, 96 and 192 kHz: bypass, zero depth and an open gate return the input sample for sample, and each band can be closed by more than 50 dB while its neighbours change by less than 0.1 dB. Also: hold, hysteresis, retrigger, lookahead, per-band decay, curve, velocity, near-miss marks, the slowest release, click-free bypass, Removed plus Output equals the input, and the drawn trigger curve matches the running filter.

**Whole plug-in**, 426 checks. Every line on the displays follows the mouse pixel for pixel. All 12 presets, block sizes from 1 to 4096, mono, undo, A and B, saving and loading, sessions in the 1.0.0 format, damaged and oversized preset files, recordings, no display work while the editor is closed, and text contrast of at least 4.5 to 1.

**pluginval**, strictness 10: passed. The log is in `pluginval-report.txt`.

**Standalone**: opened with a WAV through a real audio device, played it, drew it and closed cleanly.

## Measured

| | Share of one core |
|---|---|
| 48 kHz, all bands equal or open | 0.7 % or less |
| 48 kHz, bands at different levels | 3.4 % |
| 96 kHz, bands at different levels | about 10 % |
| 192 kHz, bands at different levels | about 20 % |
| Standalone with its window open | 15 %, on a computer already at full load |

Latency is 512 samples at 48 kHz.

## Not done

- Never loaded in a DAW, on either platform. The studio's build standard asks for two (B15).
- The 2.0.0 code has not been compiled on macOS yet, and `auval` has not been run.
- Not judged by ear on real multitracks. The test drums are generated.
- 1.0.0 sessions were rebuilt in its format, not saved by a DAW.
- The Windows installer is unsigned (B37).
- No hour-long memory test (B20) and no screen reader test.
