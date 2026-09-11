# AFD Gate

Amanorsac Frequency Dependent Gate. A gate for Windows and macOS. Version 1.3.0.

VST3 and standalone on Windows x64. Universal AU, VST3 and standalone on macOS, built and signed in CI on a macOS runner.

Linear-phase frequency gating, an independent detector chain, variable lookahead, a retrigger lockout and an external sidechain input. Built on JUCE 9.

Copy and images for a listing or release post are in the [marketing kit](docs/MARKETING.md).

![Interface](docs/interface.png)

## Install

Close your DAW and run `AFD Gate 1.3.0 Setup.exe`. It installs per user, so it needs no administrator rights, and it registers an uninstall entry under Apps. The VST3 goes to `%LOCALAPPDATA%\Programs\Common\VST3\Amanorsac Studio` and the standalone to `%LOCALAPPDATA%\Programs\Amanorsac Studio\AFD Gate`. Rescan VST3 plugins in your DAW and insert **AFD Gate** on a mono or stereo audio track.

To install without the wizard, run it with `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`.

If you would rather not use the installer, run `Install.ps1` from the release folder in PowerShell, or copy the whole `AFD Gate.vst3` folder into `%LOCALAPPDATA%\Programs\Common\VST3\Amanorsac Studio`, beside the rest of the suite. Rescan VST3 plugins in your DAW. If your DAW does not scan the per-user location, copy the bundle into `C:\Program Files\Common Files\VST3` with administrator permission. Insert **AFD Gate** on a mono or stereo audio track.

## Standalone

A standalone executable is included for auditioning with your audio interface. Its window is the plugin and a title bar, nothing else: JUCE's stock Options button and muted-input banner are replaced by a custom host window. Pick your device from the **Audio** button in the toolbar, which appears only in the standalone build. The chosen device and your current settings are remembered between runs.

Audio input is live. Use headphones if your input is a microphone on the same machine as your speakers.

## Layout

**Toolbar.** Undo and Redo step through your control changes. **A** and **B** are two independent setups for comparing settings: switching keeps the current values in the setup you leave, and **Copy A>B** puts the current settings into the other one so both start level. The preset field in the middle names the loaded factory preset, with arrows either side to step through them and a menu when you click it. An asterisk means the settings have been changed since it was loaded. **Load** and **Save** read and write `.afdset` files, which default to a folder in your Documents.

**Frequency panel.** Two draggable band selectors sit under the meters. Drag an edge to move one end, drag the middle to slide the whole band, double-click to reset. The upper strip is the **trigger band**: the only frequencies that decide when the gate opens. The lower strip is the **gated band**: the only frequencies turned down, and it is active only with Frequency-dependent on.

**Switches.** Frequency-dependent, External sidechain, Audition detector and Bypass.

**Knobs.** Grouped as Trigger, Envelope and Output. Drag, hold Shift for fine control, use the wheel or arrow keys, double-click to reset, or click the value to type one.

The window is resizable and its size is stored with the session. The DAW saves and restores every parameter, both setups, and the loaded preset name.

## Controls

| Control | Range | Default | Purpose |
|---|---|---|---|
| Trigger band | 20 Hz to 20 kHz | 60 Hz to 8 kHz | The only frequencies that open the gate, 12 dB per octave each side |
| Gated band | 20 Hz to 20 kHz | 120 Hz to 8 kHz | The only frequencies turned down, in frequency mode |
| Threshold | -72 to 0 dBFS | -30 dB | Level at which the filtered detector opens the gate |
| Hysteresis | 0 to 18 dB | 6 dB | How far below the threshold the gate closes |
| Retrigger | 0 to 200 ms | 25 ms | Lockout after closing, before the gate may open again |
| Lookahead | 0 to 5 ms | 1.5 ms | How far the detector runs ahead of the audio |
| Attack | 0.01 to 30 ms | 0.15 ms | Opening time constant |
| Hold | 0 to 250 ms | 35 ms | Minimum time held open after the last detection |
| Release | 5 to 1500 ms | 140 ms | Closing time constant |
| Depth | 0 to 80 dB | 48 dB | Maximum gain reduction while closed |
| Mix | 0 to 100 % | 100 % | Parallel dry and processed blend |
| Output | -24 to +12 dB | 0 dB | Output trim, applied to the audition path too |

## How it behaves

**Attack and release are time constants**, not time-to-completion. Smoothing runs in the decibel domain, so a 140 ms release travels the same number of decibels per unit time throughout the tail rather than collapsing at the start.

**Hysteresis** sets a second, lower threshold for closing. **Retrigger** then blocks re-opening for a fixed time after the gate has closed, which stops snare buzz or cymbal wash from flapping the gate open again.

**Lookahead** delays the detector less than the audio, so the gate is already open when a transient arrives. Total latency does not change with the setting. Reported latency is 128 samples of band-split group delay plus 5 ms, which is 368 samples at 48 kHz. Bypass is a latency-aligned dry path.

**The trigger band** filters the signal that decides when the gate opens. It does not EQ the output. **Audition detector** routes that filtered signal to the output, aligned with the normal output latency. Turn it off after tuning.

**External sidechain** triggers from the sidechain bus instead of the track. Enable and route that bus in your DAW first. With the bus absent or disabled the plugin falls back to the track signal.

**Frequency-dependent** turns down only the gated band and passes the rest through. The split is a 257-tap Blackman-windowed linear-phase complementary filter pair, not a brick-wall spectral mask. Transitions overlap smoothly, so attenuation near the band edges is less than the Depth setting, and very narrow bands may not reach it at all. At unity gate gain the two halves reconstruct the input exactly. Transitions broaden at higher sample rates because the tap count is fixed. No FFT is used. This does not classify drum types or separate simultaneous instruments.

Stereo detection uses the stronger channel and applies identical gain to both. Frequencies are capped below Nyquist, and each Low value is treated as no higher than its matching High value. The display reports gate control gain, not total broadband output reduction in frequency mode. Switching bypass or audition during playback can produce a discontinuity; stop playback for routing changes.

## Presets

| Preset | Intent |
|---|---|
| Default / full band | Neutral starting point |
| Kick / tight low end | Narrow low detector, deep cut, long lockout |
| Snare / natural body | Mid detector, moderate depth, keeps ghost notes |
| Toms / long resonance | Low detector, long hold and release |
| Hi-hat / tighten | High detector, very fast envelope |
| Cymbal spill / frequency gate | Detects the snare, reduces high spill only |
| Room / ambience control | Slow, shallow, with extra lookahead |

## Build

Requires Visual Studio C++ build tools, CMake 3.22 or newer, and JUCE 9. The SDK path defaults to `C:/JUCE` and can be overridden.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DJUCE_PATH=C:/JUCE
cmake --build build --config Release --parallel 6
ctest --test-dir build -C Release --output-on-failure
```

`GateDSP` runs the headless DSP suite. `GateIntegration` renders audio through the full processor, drives the editor, checks state recall across all presets and writes `docs/interface.png`.

The same tool regenerates every marketing image from the built plugin. Re-run both after an interface change.

```powershell
build\GateValidation_artefacts\Release\GateValidation.exe --shots docs\marketing
build\GateValidation_artefacts\Release\GateValidation.exe --boards docs\marketing
```

Workflow files are checked before pushing, because GitHub degrades an unparseable one silently: the run appears under the file path rather than the workflow name, and a tag push can produce no run at all.

```powershell
npm install js-yaml
node Tools\validate-workflows.js
```

The installer is an Inno Setup 6 script. Populate `release/` first, then compile it. The setup executable lands in `dist/`.

```powershell
ISCC.exe Installer\DrumGate.iss
```

## Research and design basis

[FabFilter Pro-G time controls](https://www.fabfilter.com/help/pro-g/using/timecontrols) cover fast drum attack, hold, release and hysteresis. [FabFilter expert mode](https://www.fabfilter.com/help/pro-g/using/expertmode) distinguishes sidechain filtering and audition from output processing. [The Sonnox Oxford Drum Gate guide](https://dload.sonnoxplugins.com/pub/plugins/UserGuides/Oxford_Drum_Gate_User_Guide.html) is a reference for separating detection from decay shaping. These informed the control set. The implementation is an independently written conventional gate and uses none of their proprietary algorithms.

## Release scope

Windows x64 only, unsigned local build. See `docs/VALIDATION.md` for the checks that were run, and note that they are not a substitute for third-party DAW compatibility testing. No signing certificate, commercial JUCE entitlement or distribution license is asserted by this build. Read `THIRD_PARTY.md` before distributing.
