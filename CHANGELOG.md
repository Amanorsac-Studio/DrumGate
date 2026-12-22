# What changed

## 2.0.0

**Three bands.** Low, mid and high now close separately, each with its own depth and decay. A tom can hold its note while the cymbals behind it shut quickly.

**A display you can work from.** The history shows what went in, what came out and what the trigger heard, on one scale. Filled marks are hits that opened the gate. Hollow marks came close and did not. The threshold is the line itself: drag it.

**Learn.** Press it, play four seconds, and the threshold lands between your hits and the bleed.

**Listen to Removed.** Hear only what the gate is taking away.

**Curve and Velocity.** Curve sets the shape of the close. Velocity closes sooner after soft hits, so ghost notes stay short.

**Your own presets** appear in the preset menu with the factory ones. A and B each remember their own preset, and undo now steps back one whole change at a time.

**Standalone app.** Open or drop in a recording and it loops through the gate. Live input stays off until you choose it.

**New installers.** Each part shows its full path and can be left out. On Windows the plug-in now goes in the standard VST3 folder, with an optional second copy, and the 1.0.0 copy is removed for you.

**Fixed**

- With Frequency-dependent on, 1.0.0 also turned down low frequencies that should have been left alone, by about 6 dB at its default settings. The new bands separate properly.
- Long release times could stop just short of fully closed.
- Bypass and the listen modes no longer click.
- Holding Shift now gives fine control. 1.0.0 said it did, but it did not.

**Removed because something else already did the job**

- The Mix knob. Depth does the same thing. Old sessions keep their level, and existing Mix automation still works.
- The threshold knob, the second frequency strip, the large reduction number and its separate meter.

**Opening a 1.0.0 session.** Your settings are kept, along with the old release shape and trigger filter slope. If the session used Frequency-dependent, the gated band is now more accurate, so it can sound different, mostly in the low end. Latency at 48 kHz goes from 368 to 512 samples. Your DAW compensates for it.

## 1.0.0

First release.
