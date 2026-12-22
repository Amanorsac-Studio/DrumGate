#include "../Source/Gate.h"
#include "../Source/Learn.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

static int count = 0;
static void check (bool ok, const std::string& name)
{
    ++count;
    if (! ok) { std::cerr << "FAIL: " << name << '\n'; std::exit (1); }
}

static void run (Gate& g, const Gate::Settings& s, int samples, float level, double hz = 0)
{
    g.update (s);
    for (int i = 0; i < samples; ++i)
    {
        float f[2]; f[0] = f[1] = hz > 0 ? level * (float) std::sin (2 * Gate::pi * hz * i / g.sr) : level;
        const float side[2] { f[0], f[1] };
        g.tick (f, side);
    }
}

static Gate::Settings plain()
{
    Gate::Settings s; s.hold = 0; s.release = 5; s.retrigger = 0; s.lookahead = 0; s.depth = 60;
    s.detectorLow = 20; s.detectorHigh = 20000; return s;
}

// Level of a steady tone through a closed gate, in dB relative to the input.
static double closedLevel (double sr, double hz, const Gate::Settings& base)
{
    Gate g; g.reset (sr); auto s = base; s.threshold = 0; g.update (s);
    double in = 0, out = 0; const int settle = (int) (sr * 0.4), total = settle + (int) (sr * 0.2);
    for (int i = 0; i < total; ++i)
    {
        const float x = 0.1f * (float) std::sin (2 * Gate::pi * hz * i / sr);
        float f[2] { x, x }; const float side[2] { x, x };
        g.tick (f, side);
        if (! std::isfinite (f[0])) check (false, "finite output");
        if (i >= settle) { in += (double) x * x; out += (double) f[0] * f[0]; }
    }
    return 10 * std::log10 (out / in);
}

static void rate (double sr)
{
    {
        const auto at = " at " + std::to_string ((int) sr);
        Gate g; g.reset (sr);
        const int latency = g.latencySamples();
        auto s = plain();
        run (g, s, (int) (sr * 0.2), 0);
        check (g.gain[Gate::full] < 0.0011f, "silence closes the gate" + at);
        run (g, s, (int) (sr * 0.1), 0.8f, 1000);
        check (g.gain[Gate::full] == 1.0f, "a loud signal opens the gate" + at);

        // Bypass, dry mix and an open split gate must each return the input.
        for (int mode = 0; mode < 3; ++mode)
        {
            auto t = plain();
            t.bypass = mode == 0; t.split = true;
            if (mode == 1) t.mix = 0;
            if (mode == 2) t.depth = 0;
            g.reset (sr); g.update (t);
            for (int i = 0; i < latency + 3000; ++i)
            {
                float f[2] { i == 0 ? 0.4f : 0, i == 0 ? -0.4f : 0 }; const float side[2] { f[0], f[1] };
                g.tick (f, side);
                const float want = i == latency ? 0.4f : 0;
                if (f[0] != want || f[1] != -want) check (false, "transparent path " + std::to_string (mode) + at);
            }
            check (true, "");
        }

        // The point of the product: bands are independent.
        auto z = plain(); z.split = true; z.bandLow = 400; z.bandHigh = 3000; z.lowAmount = 0; z.highAmount = 100;
        const bool wide = sr > 100000;          // the filter is half as sharp at 192 kHz
        check (std::abs (closedLevel (sr, wide ? 60 : 200, z)) < 0.1, "low band left alone" + at);
        check (closedLevel (sr, 1100, z) < -55, "mid band closed" + at);
        check (closedLevel (sr, 8000, z) < -55, "high band closed" + at);
        z.lowAmount = 100; z.midAmount = 0;
        check (std::abs (closedLevel (sr, 1100, z)) < 0.1, "mid band left alone" + at);
        check (closedLevel (sr, wide ? 40 : 100, z) < -50, "low band closed" + at);
        check (closedLevel (sr, 5000, plain()) < -59, "full band closed" + at);
    }

}

static void behaviour()
{
    const double sr = 48000;
    Gate g; g.reset (sr); auto s = plain(); s.hold = 30; s.slope = 0; s.detectorLow = 0;
    run (g, s, 5000, 0.1f);    check (g.opened, "opens above the threshold");
    run (g, s, 5000, 0.0224f); check (g.opened, "hysteresis holds it open");
    run (g, s, 5000, 0);       check (! g.opened, "closes below the hysteresis level");
    run (g, s, 5000, 0.1f); run (g, s, 500, 0); check (g.opened, "hold bridges a short gap");

    s.hold = 0; s.retrigger = 100; g.reset (sr);
    run (g, s, 5000, 0.1f); run (g, s, 2000, 0); check (! g.opened, "closes before the lockout");
    run (g, s, 1000, 0.1f); check (! g.opened, "lockout blocks an early opening");
    run (g, s, 4000, 0.1f); check (g.opened, "opens after the lockout");

    // Each band follows its own decay.
    {
        Gate d; d.reset (sr); auto t = plain(); t.slope = 0; t.detectorLow = 0; t.split = true; t.release = 100; t.lowDecay = 3; t.highDecay = 0.25f;
        run (d, t, 9600, 0.5f); run (d, t, 4800, 0);
        check (d.gain[Gate::low] > d.gain[Gate::mid] * 2 && d.gain[Gate::mid] > d.gain[Gate::high] * 2, "low outlasts mid outlasts high");
    }
    // The slowest release still settles, rather than stalling short of closed.
    {
        Gate d; d.reset (192000); auto t = plain(); t.release = 1500; run (d, t, 192000 * 20, 0);
        const float settled = d.gain[Gate::full]; check (std::abs (20 * std::log10 (settled) + 60) < 0.002f, "slow release reaches the full depth");
    }
    // A straight curve falls by equal amounts in equal times.
    {
        Gate d; d.reset (sr); auto t = plain(); t.slope = 0; t.detectorLow = 0; t.release = 200; t.curve = 100;
        run (d, t, 9600, 0.5f); while (d.opened) run (d, t, 1, 0);
        auto db = [&] { return 20 * std::log10 (d.gain[Gate::full]); };
        const float a = db(); run (d, t, 2400, 0); const float b = db(); run (d, t, 2400, 0); const float c = db();
        check (std::abs ((a - b) - (b - c)) < 0.05f && a - b > 5, "straight curve is linear in decibels");
    }
    // Softer hits close sooner when velocity is up.
    {
        auto after = [&] (float level, float velocity)
        {
            Gate d; d.reset (sr); auto t = plain(); t.slope = 0; t.detectorLow = 0; t.release = 150; t.velocity = velocity;
            run (d, t, 4800, level); while (d.opened) run (d, t, 1, 0);
            run (d, t, 4800, 0); return d.gain[Gate::full];
        };
        check (after (0.04f, 100) < after (0.9f, 100) * 0.7f, "soft hit decays faster");
        check (std::abs (after (0.04f, 0) - after (0.9f, 0)) < 1e-4f, "velocity off treats hits alike");
    }
    // Near misses are counted once each, and a ringing drum is not one.
    {
        Gate d; d.reset (sr); auto t = plain(); t.threshold = -20; t.hold = 40; d.update (t);
        for (int i = 0; i < 48000 * 4; ++i)
        {
            const int hit = i / 24000, at = i % 24000; const float level = hit % 2 ? 0.05f : 0.6f;
            const float x = level * (float) (std::sin (2 * Gate::pi * 90 * at / sr) * std::exp (-at / 5000.0)); float f[2] { x, x }; const float side[2] { x, x }; d.tick (f, side);
        }
        check (d.openCount == 4 && d.missCount == 4, "four hits and four near misses, got " + std::to_string (d.openCount) + " and " + std::to_string (d.missCount));
    }
    // Removed plus output equals the input.
    {
        Gate a, b; a.reset (sr); b.reset (sr); auto t = plain(); t.split = true; t.release = 40; auto u = t; u.removed = true;
        a.update (t); b.update (u); bool ok = true; float delayed[513] {}; int w = 0;
        for (int i = 0; i < 48000; ++i)
        {
            const float x = 0.5f * (float) std::sin (i * 0.05) * std::exp (-(float) (i % 12000) / 1500.0f);
            float p[2] { x, x }, q[2] { x, x }; const float side[2] { x, x };
            a.tick (p, side); b.tick (q, side);
            delayed[w] = x; w = (w + 1) % 513;
            if (std::abs (p[0] + q[0] - delayed[w]) > 1e-6f) ok = false;
        }
        check (ok, "removed plus output is the input");
    }
    // Switching bypass during a tone must not click.
    {
        Gate d; d.reset (sr); auto t = plain(); t.threshold = 0; run (d, t, 24000, 0.1f, 200);
        auto u = t; float previous = d.outFrame[0], worst = 0;
        for (int i = 0; i < 9600; ++i)
        {
            u.bypass = i >= 4800; d.update (u);
            const float x = 0.1f * (float) std::sin (2 * Gate::pi * 200 * (24000 + i) / sr); float f[2] { x, x }; const float side[2] { x, x };
            d.tick (f, side); worst = std::max (worst, std::abs (f[0] - previous)); previous = f[0];
        }
        check (worst < 0.004f, "bypass does not click");
    }
    // Lookahead keeps the front of the hit and leaves latency alone.
    {
        auto front = [&] (float look)
        {
            Gate d; d.reset (sr); auto t = plain(); t.attack = 1; t.lookahead = look; t.hold = 50; d.update (t); float e = 0;
            for (int i = 0; i < 20000; ++i)
            {
                const float x = i >= 15000 && i < 15100 ? 0.9f * (float) std::sin ((i - 15000) * 0.4) : 0; float f[2] { x, x }; const float side[2] { x, x };
                d.tick (f, side); e += f[0] * f[0];
            }
            return e;
        };
        check (front (5) > front (0) * 1.2f, "lookahead keeps the transient");
    }
    // Drawn detector curve matches the running filter.
    for (int slope = 0; slope < 3; ++slope)
        for (double hz : { 50.0, 200.0, 1000.0, 6000.0 })
        {
            Gate d; d.reset (sr); auto t = plain(); t.slope = slope; t.detectorLow = 150; t.detectorHigh = 4000; t.listen = true; d.update (t); double sum = 0;
            for (int i = 0; i < 24000; ++i)
            {
                const float x = (float) std::sin (2 * Gate::pi * hz * i / sr); float f[2] { x, x }; const float side[2] { x, x };
                d.tick (f, side); if (i >= 12000) sum += (double) f[0] * f[0];
            }
            const float top = (float) std::sqrt (sum / 6000); const float drawn = Gate::detectorResponse (hz, 150, 4000, slope, sr);
            check (std::abs (top - drawn) < 0.02f, "drawn detector curve, slope " + std::to_string (slope) + ", " + std::to_string (hz) + " got " + std::to_string (top) + " drew " + std::to_string (drawn));
        }

    // Learn
    {
        std::vector<float> levels (30, -90.0f);
        for (int hit = 0; hit < 10; ++hit)
            for (int i = 0; i < 60; ++i) levels.push_back ((hit % 2 ? -32.0f : -8.0f) - (float) i * 0.9f);
        const auto r = Learn::threshold (levels, 150);
        check (r.ok && r.hits == 5 && r.threshold > -31 && r.threshold < -9, "learn lands between hits and bleed");
        check (! Learn::threshold (std::vector<float> (600, -90.0f), 150).ok, "learn refuses silence");
        check (! Learn::threshold ({}, 150).ok, "learn refuses nothing");
    }

}

// Cost of one stereo instance with the bands running.
static void cost()
{
    auto measure = [] (double sr, bool split, float level, const char* what)
    {
        Gate d; d.reset (sr); auto t = plain(); t.split = split; t.lowDecay = 2; if (level < 0) { t.lowAmount = 50; t.threshold = 0; } const int n = (int) sr * 2; float sink = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i)
        {
            if (i % 128 == 0) d.update (t);
            const float x = level * ((float) ((i * 7919) % 1000) * 0.001f - 0.5f); float f[2] { x, -x }; const float side[2] { x, -x };
            d.tick (f, side); sink += f[0];
        }
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::cout << "cpu " << sr << " Hz, " << what << ": " << seconds / 2 * 100 << " % of one core" << (sink == 12345 ? "!" : "") << '\n';
    };
    for (double sr : { 48000.0, 96000.0, 192000.0 })
    {
        measure (sr, false, 1.0f, "full band"); measure (sr, true, 1.0f, "three bands, open"); measure (sr, true, 0.01f, "three bands, closed"); measure (sr, true, -1.0f, "three bands, unequal");
    }
}

// Arguments pick a part, so parts can run side by side. No argument runs all.
int main (int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "rate") rate (std::stod (argv[2]));
    else if (part == "behaviour") behaviour();
    else if (part == "cost") cost();
    else { for (double r : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) rate (r); behaviour(); cost(); }
    std::cout << count << " DSP checks passed\n";
}
