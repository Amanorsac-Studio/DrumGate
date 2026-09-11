# Validation record

Version 1.0.0, released as AFD Gate (Amanorsac Frequency Dependent Gate). Windows 11 x64, Visual Studio 18 toolset, JUCE 9.0.0, Release configuration.

## What was run

**GateDSP** (`Tests/GateTests.cpp`, headless, no JUCE). Repeated at 44100, 48000, 96000 and 192000 Hz:

- silence closes the gate down to the depth floor
- signal above the threshold opens the gate
- bypass output is sample-accurate against the reported latency
- a fully dry mix is unity gain
- with zero depth the complementary band split reconstructs the input to within 1e-6
- the frequency gate keeps content below the selected band
- the frequency gate cuts inside the band by more than 27 dB
- the full-band gate cuts the whole signal
- output is finite for every sample of every case

At 48 kHz only:

- a trigger above the threshold opens the gate
- hysteresis keeps it open below the opening threshold
- it closes below the hysteresis threshold
- hold bridges short gaps
- the retrigger lockout blocks an early re-open and releases once it expires
- reported latency does not change with the lookahead setting
- lookahead preserves more of a fast transient than no lookahead

**GateIntegration** (`Tests/Host.cpp`, in-process, full processor and editor):

- 200 blocks of 512 samples render finite output
- an anti-phase stereo pair stays anti-phase, confirming linked stereo gain
- all seven factory presets render finite output
- parameter state survives a save and reload into a second processor instance
- the editor constructs, its meter timer runs, and it snapshots to `docs/interface.png`
- the About panel constructs and snapshots to `docs/about.png`

Both are registered with CTest and pass.

**pluginval** 1.x, strictness level 10, in-process, against the built VST3 bundle: SUCCESS with no warnings or errors. It covers cold and warm open, plugin info, editor open and close, audio processing at 44100, 48000 and 96000 Hz across block sizes 64 to 1024, non-blocking and denormal checks, automation, editor automation, automatable parameters, background-thread state restore, parameter thread safety, bus enumeration and reconfiguration, and parameter fuzzing. Full log in `pluginval-report.txt`. The Steinberg VST3 validator itself was not supplied to pluginval and was skipped.

**macOS signing**, GitHub Actions run 34628688331 on a macOS 15 runner, from tag v1.0.0. Both Developer ID identities imported and were verified present before the build. The universal build signed at build time, and every bundle passed a local check for a valid signature, the hardened runtime, a secure timestamp and the absence of get-task-allow. The installer was built with pkgbuild, signed with productsign, accepted by Apple notarisation, stapled, validated, and passed spctl assessment, which is the verdict a customer's Mac reaches. The stapled .pkg is uploaded as a 67 MB artifact and carries the VST3, the Audio Unit and the standalone app.

**Packaging.** The VST3 bundle is loaded and enumerated by Steinberg's module helper during the build, which writes `Contents/Resources/moduleinfo.json`. It reports the processor and controller classes, category Fx, and version 1.0.0.

## What was not run

- No third-party DAW was launched. Compatibility with Reaper, Cubase, Ableton Live, FL Studio, Studio One or any other host is untested.
- The standalone executable was launched and its window captured, but it was not driven through a real audio interface with signal.
- No Linux, AAX or 32-bit build exists. iOS support was dropped before release.
- The notarised installer has not been run on a Mac. It is signed and Gatekeeper accepts it, but no one has installed it or loaded the plugins in a macOS host.
- The bundle is unsigned. Windows SmartScreen may warn on first use.
- No listening test, null test against another gate, or measured impulse response is included in this record.
- Marketing images in `marketing/` are rendered from the built plugin, not mocked up, but no claim in `MARKETING.md` beyond the verified list has been tested.
