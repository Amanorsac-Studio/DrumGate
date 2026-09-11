# AFD Gate — marketing kit

Amanorsac Frequency Dependent Gate. Version 1.3.0. Everything here is copy you can lift directly. Image files are in `docs/marketing/`.

![Hero](marketing/hero.png)

---

## Positioning

Most gates decide with the whole signal and act on the whole signal. On a close-miked kit that is the wrong shape of tool: the snare mic hears the hats, the tom mics hear everything, and a gate that ducks the whole channel takes the room with it.

AFD Gate splits the two decisions apart. One band decides **when** the gate opens. A different band decides **what** gets turned down. A snare can open a gate that only cuts cymbal wash, and the snare body never moves.

**One line:** the gate that listens to one band and turns down another.

## Naming

| Use | Form |
|---|---|
| Plugin list, installer, file names | **AFD Gate** |
| First mention in prose, About panel, store listing title | **Amanorsac Frequency Dependent Gate (AFD Gate)** |
| Thereafter | AFD Gate |

The short form leads because that is what a buyer scans in a DAW plugin list, and it matches the rest of the suite, which carries no company prefix. Expand it once, high up, so the acronym is never unexplained. Do not write "the AFD Gate" or "AFDGate".

This replaces the working name Drum Gate as of 1.3.0. Any existing store listing, artwork or URL under the old name needs updating, or a buyer sees two names for one product.

## Taglines

- Filter the trigger. Shape the tail.
- Two bands. One decides. One moves.
- Gate the spill, keep the drum.
- Built for what the mic picked up by accident.

## Descriptions

**Short, 30 words.** AFD Gate is a linear-phase gate that separates detection from action. Pick the band that opens the gate, pick the band that gets turned down, and clean up spill without touching the drum.

**Medium, 70 words.** AFD Gate, the Amanorsac Frequency Dependent Gate, is a linear-phase gate for close-miked drums. Drag one band to choose what the detector listens to, and another to choose what actually gets attenuated, so a snare hit can open a gate that only cuts cymbal wash. A decibel-domain envelope keeps tails even, lookahead preserves transients, and a retrigger lockout stops buzz and wash from flapping the gate. VST3, AUv3 and standalone.

**Long.** A gate is only as good as its decision. AFD Gate shows you that decision and lets you aim it.

The detector runs on its own filtered copy of the signal, with a band you set by dragging it on a logarithmic scale from 20 Hz to 20 kHz. Audition it on its own to hear exactly what the gate hears. Separately, frequency mode attenuates only a second band you choose, splitting the audio with a 257-tap linear-phase complementary filter pair that reconstructs the input exactly when the gate is open.

The envelope is smoothed in the decibel domain, so a release travels the same number of decibels per unit time from the start of the tail to the end instead of collapsing at the front. Lookahead delays the detector less than the audio, so the gate is already open when a transient lands, and reported latency does not change with the setting. Hysteresis sets a lower closing threshold, and a retrigger lockout blocks re-opening for a fixed time after the gate closes.

Above the controls sits a working session toolbar: two independent setups for A/B comparison, undo and redo across every control, factory presets with step arrows, and setup files you can save and reload.

---

## Features

![Choose what opens the gate](marketing/feature-trigger.png)

**Choose what opens the gate.** The trigger band is the only part of the signal the detector hears. Drag an edge to move one end, drag the middle to slide the whole band, double-click to reset. The gated band below it is what actually gets turned down, so a snare can open a gate that only cuts cymbal spill.

![See the decision](marketing/feature-detector.png)

**See the decision, not just the result.** The display draws the filtered detector against the opening threshold, with the hysteresis line beneath it and gain reduction filled in behind. If the gate misses a ghost note you can see why before you touch a control.

![Compare, undo, recall](marketing/feature-toolbar.png)

**Compare, undo, recall.** Two independent setups, undo and redo across every control, factory presets with step arrows, and setup files on disk. The preset name is marked the moment you change anything.

**Envelope that behaves.** Attack and release are time constants smoothed in decibels. Hold bridges gaps between hits, hysteresis stops the gate chattering at the threshold, and retrigger locks out a re-open after a close.

**Trigger from anywhere.** An external sidechain bus takes the decision from another track, and falls back to the track signal when the bus is absent.

![Presets](marketing/presets.png)

---

## Specifications

| | |
|---|---|
| Formats | VST3 and standalone on Windows x64. AUv3 and container app on iOS, compiling in CI but not yet released |
| Channels | Mono or linked stereo, with an optional stereo sidechain bus |
| Latency | 128 samples of band-split group delay plus 5 ms, reported to the host |
| Detector | Two-pole band-pass, 12 dB per octave each side, 20 Hz to 20 kHz |
| Band split | 257-tap Blackman-windowed linear-phase complementary pair |
| Sample rates | Tested from 44.1 to 192 kHz |
| Threshold | -72 to 0 dBFS, depth 0 to 80 dB |
| Envelope | Attack 0.01 to 30 ms, hold 0 to 250 ms, release 5 to 1500 ms |
| Lookahead | 0 to 5 ms, with no change to reported latency |
| Interface | Resizable, size stored with the session |
| Network | None. Runs offline, no telemetry, no activation |

---

## Image inventory

| File | Size | Use |
|---|---|---|
| `marketing/hero.png` | 2400 × 1260 | Page header, store banner |
| `marketing/social-card.png` | 1200 × 630 | Open Graph, link previews |
| `marketing/feature-trigger.png` | 2200 × 742 | Band selector feature |
| `marketing/feature-detector.png` | 2200 × 791 | Metering feature |
| `marketing/feature-toolbar.png` | 2200 × 532 | Session tools feature |
| `marketing/presets.png` | 1800 × 1120 | Preset list |
| `marketing/ui-default.png` | 2360 × 1540 | Full interface, neutral |
| `marketing/ui-kick.png` | 2360 × 1540 | Full interface, kick preset |
| `marketing/ui-snare.png` | 2360 × 1540 | Full interface, snare preset |
| `marketing/ui-cymbal-spill.png` | 2360 × 1540 | Full interface, frequency mode |
| `marketing/ui-about.png` | 1160 × 880 | About panel |

Every image is rendered from the built plugin by `GateValidation --shots` and `GateValidation --boards`, using the product's own palette and typefaces. Re-run both after any interface change so the images cannot drift from the software.

---

## Claims

Say these. They are all verified in `VALIDATION.md`:

- Linear-phase band split that reconstructs the input exactly at unity gate gain
- Reported latency is independent of the lookahead setting
- Passes pluginval at strictness level 10 with no warnings
- Runs at 44.1, 48, 96 and 192 kHz
- Runs offline with no telemetry or activation
- The iOS target compiles in CI and produces both the container app and the AUv3 extension

Do not say these yet. Nothing supports them:

- Any claim of compatibility with a named DAW. No third-party host has been tested.
- That iOS is ready, shipping, or available. It compiles for the simulator and nothing more: never signed, never built for a device, never launched, never loaded by a host.
- Any comparison to a competing product. No null test or listening test has been done.
- Anything about App Store availability, pricing, or a release date.
- "Studio tested", "used on records", or any endorsement.

The build is unsigned on Windows, so first-run SmartScreen warnings are expected. Say so rather than letting a buyer discover it.
