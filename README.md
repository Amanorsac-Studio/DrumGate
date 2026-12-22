# AFD Gate

Amanorsac Frequency Dependent Gate. A drum gate that closes low, mid and high at different speeds, so the drum keeps its note while the cymbal bleed goes.

Version 2.0.0. VST3 and standalone for Windows. VST3, Audio Unit and standalone for macOS.

![AFD Gate](docs/marketing/ui-snare.png)

## Set it up in a minute

1. Put AFD Gate on a drum track and pick a preset for that drum.
2. Press **Learn** and play a busy part. The threshold lands between your hits and the bleed.
3. Switch **Listen to** to **Removed**. If you hear drum in there, raise **Release** or lower **Depth**.
4. If cymbals still hang on, lower the **High** decay. If the drum sounds short, raise the **Low** decay.

## Reading the display

| You see | It means |
|---|---|
| Grey | What came in |
| Ice blue | What came out |
| Amber line that moves | What the trigger hears |
| Amber line with a tag | The threshold. Drag it. |
| Dashed line | Where the gate starts to close |
| Filled mark | A hit that opened the gate |
| Hollow mark | A hit that came close and did not |

The spectrum below shows how far each frequency is closed right now, as a shutter that comes down from the top. Amber tags limit what the trigger hears. The plain tags set where the bands meet.

## Controls

Drag to change. Hold Shift for fine moves, double-click to reset, or use the arrow keys. Press Enter to type a value.

| Control | Range | What it does |
|---|---|---|
| Threshold | -72 to 0 dB | Level that opens the gate |
| Attack | 0.01 to 30 ms | How fast it opens |
| Hold | 0 to 250 ms | How long it stays open after the last loud moment |
| Release | 5 to 1500 ms | How long it takes to close |
| Curve | 0 to 100 % | 0 drops quickly then trails off. 100 falls evenly |
| Velocity | 0 to 100 % | Closes sooner after soft hits |
| Depth | 0 to 80 dB | How far it turns down |
| Hysteresis | 0 to 18 dB | How far the level must fall below the threshold before closing |
| Retrigger | 0 to 200 ms | How long it ignores new hits after closing |
| Lookahead | 0 to 5 ms | How early it opens, with no change to latency |
| Output | -24 to 12 dB | Output level |
| Low, Mid and High depth | 0 to 100 % | Share of Depth each band gets |
| Low and High decay | 0.1 to 4 times | Decay compared with Release. Mid follows Release |

## Good to know

- Latency is 512 samples at 48 kHz, or 10.7 ms. Your DAW compensates for it, but it is too long for monitoring while you record.
- Crossovers below about 100 Hz overlap widely. Above 96 kHz they are half as sharp. The spectrum always draws the real shape.
- When the gate is open the sound is untouched, sample for sample.
- It cannot separate two drums hit at the same moment.

## Build

Needs CMake 3.22, JUCE 9.0.0 and a C++17 compiler.

```bash
cmake -S . -B build -DJUCE_PATH=C:/JUCE
```
```bash
cmake --build build --config Release --parallel 4
```
```bash
ctest --test-dir build -C Release --parallel 4 --output-on-failure
```

`GateValidation --pictures docs/marketing` redraws every picture from the real interface. Pushing a `release/` branch builds both installers and tests them on clean machines. Pushing a tag such as `v2.0.0` also publishes them.

See the [changelog](CHANGELOG.md), [design decisions](docs/decisions.md) and [test record](docs/VALIDATION.md).
