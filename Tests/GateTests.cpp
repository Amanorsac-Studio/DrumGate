#include "../Source/Gate.h"
#include <cstdlib>
#include <iostream>

static void check (bool ok, const char* name)
{
    if (! ok) { std::cerr << "FAIL: " << name << '\n'; std::exit (1); }
    std::cout << "PASS: " << name << '\n';
}

static void run (Gate& g, const Gate::Settings& s, int samples, float level, float hz, double sr)
{
    g.update (s);
    for (int i = 0; i < samples; ++i)
    {
        float frame[2];
        frame[0] = frame[1] = hz > 0 ? level * std::sin (float (i * 6.283185307179586 * hz / sr)) : level;
        g.tick (frame, frame, 2);
    }
}

// Mean square of the output over the final third of a steady tone.
static double toneEnergy (double sr, float hz, bool band)
{
    Gate g; g.reset (sr);
    Gate::Settings s;
    s.threshold = 0; s.depth = 60; s.release = 5; s.hold = 0; s.retrigger = 0; s.lookahead = 0;
    s.band = band; s.bandLow = 1000; s.bandHigh = 10000;
    g.update (s);

    double energy = 0;
    const int total = int (sr * 0.3), from = int (sr * 0.2);
    for (int i = 0; i < total; ++i)
    {
        float frame[2];
        frame[0] = frame[1] = 0.1f * std::sin (float (i * 6.283185307179586 * hz / sr));
        g.tick (frame, frame, 2);
        if (! std::isfinite (frame[0])) check (false, "finite output");
        if (i > from) energy += double (frame[0]) * frame[0];
    }
    return energy / (sr * 0.1);
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Gate g; g.reset (sr);
        const int latency = g.latencySamples();

        Gate::Settings s;
        s.release = 5; s.hold = 0; s.depth = 60; s.retrigger = 0; s.lookahead = 0;

        run (g, s, int (sr * 0.2), 0.0f, 0, sr);
        check (g.gain < 0.0011f, "silence closes the gate to the depth floor");

        run (g, s, int (sr * 0.1), 0.8f, 1000, sr);
        check (g.gain > 0.99f, "signal above threshold opens the gate");

        // Bypass must be sample-accurate against the reported latency.
        g.reset (sr); s.bypass = true; g.update (s);
        for (int i = 0; i < latency + 200; ++i)
        {
            float frame[2] { i == 0 ? 1.0f : 0.0f, i == 0 ? -1.0f : 0.0f };
            const float expected = i == latency ? 1.0f : 0.0f;
            g.tick (frame, frame, 2);
            if (frame[0] != expected || frame[1] != -expected) check (false, "latency-aligned bypass");
        }

        // A fully dry mix must also reconstruct the input exactly.
        g.reset (sr); s.bypass = false; s.mix = 0; g.update (s);
        for (int i = 0; i < latency + 200; ++i)
        {
            float frame[2] { i == 0 ? 0.2f : 0.0f, i == 0 ? 0.2f : 0.0f };
            g.tick (frame, frame, 2);
            if (i == latency) check (std::abs (frame[0] - 0.2f) < 1e-6f, "dry mix is unity gain");
        }

        // With zero depth the complementary band split must sum back to the input.
        g.reset (sr); s.mix = 100; s.depth = 0; s.band = true; g.update (s);
        for (int i = 0; i < latency + 200; ++i)
        {
            float frame[2] { i == 0 ? 0.4f : 0.0f, i == 0 ? 0.4f : 0.0f };
            g.tick (frame, frame, 2);
            if (std::abs (frame[0] - (i == latency ? 0.4f : 0.0f)) >= 1e-6f)
                check (false, "band split reconstructs the input");
        }

        check (toneEnergy (sr, 40, true)    > 0.003,     "frequency gate keeps content below the band");
        check (toneEnergy (sr, 5000, true)  < 0.00001,   "frequency gate cuts inside the band by over 27 dB");
        check (toneEnergy (sr, 5000, false) < 0.000001,  "full band gate cuts the whole signal");
    }

    // Hysteresis, hold and retrigger behaviour at a single rate.
    const double sr = 48000;
    Gate g; g.reset (sr);
    Gate::Settings s;
    s.detectorLow = 0; s.detectorHigh = 20000; s.threshold = -30; s.hysteresis = 6;
    s.hold = 30; s.release = 5; s.retrigger = 0; s.lookahead = 0;

    run (g, s, 5000, 0.1f, 0, sr);
    check (g.opened, "trigger above threshold opens the gate");

    run (g, s, 5000, 0.0224f, 0, sr);
    check (g.opened, "hysteresis keeps the gate open below the opening threshold");

    run (g, s, 5000, 0.0f, 0, sr);
    check (! g.opened, "gate closes below the hysteresis threshold");

    run (g, s, 5000, 0.1f, 0, sr);
    run (g, s, 500, 0.0f, 0, sr);
    check (g.opened, "hold bridges short gaps");

    // Retrigger lockout must suppress a re-open inside its window.
    s.retrigger = 100; s.hold = 0;
    g.reset (sr);
    run (g, s, 5000, 0.1f, 0, sr);
    check (g.opened, "gate opens before the lockout test");
    run (g, s, 2000, 0.0f, 0, sr);
    check (! g.opened, "gate closes and arms the lockout");
    run (g, s, 1000, 0.1f, 0, sr);
    check (! g.opened, "retrigger lockout blocks an early re-open");
    run (g, s, 4000, 0.1f, 0, sr);
    check (g.opened, "gate re-opens once the lockout expires");

    // Lookahead changes detection alignment but never the reported latency.
    Gate l; l.reset (sr);
    const int latency = l.latencySamples();
    Gate::Settings ls; ls.lookahead = 5; ls.bypass = true;
    l.update (ls);
    for (int i = 0; i < latency + 100; ++i)
    {
        float frame[2] { i == 0 ? 1.0f : 0.0f, 0.0f };
        l.tick (frame, frame, 2);
        if (frame[0] != (i == latency ? 1.0f : 0.0f)) check (false, "latency is independent of lookahead");
    }
    check (true, "latency is independent of lookahead");

    // A fast transient must not be clipped when lookahead is engaged.
    Gate a; a.reset (sr);
    Gate::Settings as;
    as.threshold = -30; as.depth = 60; as.attack = 1.0f; as.hold = 50; as.release = 200;
    as.retrigger = 0; as.detectorLow = 0; as.detectorHigh = 20000;
    auto transientPeak = [&] (float lookahead)
    {
        Gate t; t.reset (sr);
        Gate::Settings ts = as; ts.lookahead = lookahead;
        t.update (ts);
        float highest = 0;
        for (int i = 0; i < 8000; ++i)
        {
            const bool hit = i >= 2000 && i < 2400;
            float frame[2];
            frame[0] = frame[1] = hit ? 0.9f * std::sin (float ((i - 2000) * 0.4)) : 0.0f;
            t.tick (frame, frame, 2);
            highest = std::max (highest, std::abs (frame[0]));
        }
        return highest;
    };
    check (transientPeak (5.0f) > transientPeak (0.0f), "lookahead preserves more of the transient");

    std::cout << "All DSP tests passed\n";
    return 0;
}
