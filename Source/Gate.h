#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Linear-phase drum gate core. No allocation, locking or I/O after prepare().
struct Gate
{
    static constexpr int taps = 257;         // complementary band-split FIR length
    static constexpr int firDelay = 128;     // its group delay, in samples
    static constexpr double maxLookahead = 0.005; // seconds of additional detection headroom

    struct Settings
    {
        float threshold = -30, depth = 48, attack = 0.15f, hold = 35, release = 140;
        float hysteresis = 6, retrigger = 25, lookahead = 1.5f;
        float detectorLow = 60, detectorHigh = 8000, bandLow = 120, bandHigh = 8000;
        float mix = 100, output = 0;
        bool band = false, listen = false, bypass = false;
    };

    struct Ring
    {
        std::vector<float> data; int mask = 0, pos = 0;
        void resize (int wanted) { int n = 1; while (n <= wanted) n <<= 1; data.assign ((size_t) n, 0.0f); mask = n - 1; pos = 0; }
        void clear() { std::fill (data.begin(), data.end(), 0.0f); pos = 0; }
        inline void push (float v) { data[(size_t) pos] = v; pos = (pos + 1) & mask; }
        inline float at (int age) const { return data[(size_t) ((pos - 1 - age) & mask)]; }
    };

    static float amp (float db) { return std::pow (10.0f, db * 0.05f); }

    double sr = 48000;
    int lookMax = 240, latency = 368;

    // detector state
    float hp1[2] {}, hp2[2] {}, lp1[2] {}, lp2[2] {};
    float env = 0, gainDb = 0, gain = 1;
    int held = 0, lockout = 0;
    bool opened = false;

    // band split
    std::array<float, taps> kernel {};
    std::array<std::array<float, taps>, 2> history {};
    int position = 0;
    float builtLow = -1, builtHigh = -1;

    Ring dryLine[2], bandLine[2], sideLine[2];

    // cached coefficients
    float hpC = 0, lpC = 0, attackC = 0, releaseC = 0, envC = 0;
    float openLevel = 0, closeLevel = 0, depthDb = 48, outLevel = 1, wet = 1;
    int holdSamples = 0, retriggerSamples = 0, detectorDelay = 0;
    bool band = false, listen = false, bypass = false;

    int latencySamples() const { return latency; }

    void reset (double rate)
    {
        sr = std::max (8000.0, rate);
        lookMax = (int) std::lround (maxLookahead * sr);
        latency = firDelay + lookMax;
        for (int c = 0; c < 2; ++c)
        {
            dryLine[c].resize (latency + 4); bandLine[c].resize (latency + 4); sideLine[c].resize (latency + 4);
            hp1[c] = hp2[c] = lp1[c] = lp2[c] = 0;
            history[(size_t) c].fill (0.0f);
        }
        env = 0; gain = 1; gainDb = 0; held = 0; lockout = 0; opened = false;
        position = 0; builtLow = builtHigh = -1;
    }

    // Call once per block, never per sample.
    void update (const Settings& p)
    {
        const float nyquistGuard = float (sr * 0.45);
        auto onePole = [this] (float hz) { return float (std::exp (-6.283185307179586 * hz / sr)); };
        auto timeConst = [this] (float ms) { return float (std::exp (-1.0 / (std::max (0.005f, ms) * 0.001 * sr))); };

        hpC = onePole (std::min (p.detectorLow, nyquistGuard));
        lpC = onePole (std::min (std::max (p.detectorLow, p.detectorHigh), nyquistGuard));
        attackC = timeConst (p.attack);
        releaseC = timeConst (p.release);
        envC = timeConst (2.0f);
        openLevel = amp (p.threshold);
        closeLevel = amp (p.threshold - p.hysteresis);
        depthDb = p.depth;
        outLevel = amp (p.output);
        wet = p.mix * 0.01f;
        holdSamples = (int) (p.hold * 0.001 * sr);
        retriggerSamples = (int) (p.retrigger * 0.001 * sr);
        const int lookSamples = std::clamp ((int) std::lround (p.lookahead * 0.001 * sr), 0, latency);
        detectorDelay = latency - lookSamples;
        band = p.band; listen = p.listen; bypass = p.bypass;

        const float lo = std::min (p.bandLow, nyquistGuard);
        const float hi = std::min (std::max (p.bandLow, p.bandHigh), nyquistGuard);
        if (lo != builtLow || hi != builtHigh)
        {
            builtLow = lo; builtHigh = hi;
            const double fl = lo / sr, fh = hi / sr;
            for (int k = 0; k < taps; ++k)
            {
                const int n = k - firDelay;
                const double ideal = n == 0 ? 2.0 * (fh - fl)
                                            : (std::sin (6.283185307179586 * fh * n) - std::sin (6.283185307179586 * fl * n)) / (3.141592653589793 * n);
                const double w = 0.42 - 0.5 * std::cos (6.283185307179586 * k / (taps - 1)) + 0.08 * std::cos (12.566370614359172 * k / (taps - 1));
                kernel[(size_t) k] = float (ideal * w);
            }
        }
    }

    void tick (float* audio, const float* side, int channels)
    {
        float detected[2] {}, selected[2] {};
        float peak = 0;

        for (int c = 0; c < channels; ++c)
        {
            // two-pole detector band-pass, 12 dB/oct each side
            const float s = side[c];
            hp1[c] = (1 - hpC) * s + hpC * hp1[c];
            const float h1 = s - hp1[c];
            hp2[c] = (1 - hpC) * h1 + hpC * hp2[c];
            const float h2 = h1 - hp2[c];
            lp1[c] = (1 - lpC) * h2 + lpC * lp1[c];
            lp2[c] = (1 - lpC) * lp1[c] + lpC * lp2[c];
            detected[c] = lp2[c];
            sideLine[c].push (detected[c]);

            history[(size_t) c][(size_t) position] = audio[c];
            if (band)
            {
                float acc = 0; int index = position;
                for (int k = 0; k < taps; ++k) { acc += kernel[(size_t) k] * history[(size_t) c][(size_t) index]; if (--index < 0) index = taps - 1; }
                selected[c] = acc;
            }
            dryLine[c].push (history[(size_t) c][(size_t) ((position - firDelay + taps) % taps)]);
            bandLine[c].push (selected[c]);
        }
        position = (position + 1) % taps;

        for (int c = 0; c < channels; ++c)
            peak = std::max (peak, std::abs (sideLine[c].at (detectorDelay)));

        env = std::max (peak, env * envC);

        if (lockout > 0) --lockout;
        if (env >= openLevel && (opened || lockout == 0)) { opened = true; held = holdSamples; }
        else if (held > 0) --held;
        else if (env < closeLevel && opened) { opened = false; lockout = retriggerSamples; }

        const float targetDb = opened ? 0.0f : -depthDb;
        const float c0 = targetDb > gainDb ? attackC : releaseC;
        gainDb = targetDb + (gainDb - targetDb) * c0;
        gain = gainDb >= -0.0001f ? 1.0f : amp (gainDb);

        const int lookOffset = latency - firDelay;
        for (int c = 0; c < channels; ++c)
        {
            const float dry = dryLine[c].at (lookOffset);
            const float sel = bandLine[c].at (lookOffset);
            const float gated = band ? (dry - sel) + sel * gain : dry * gain;
            const float mixed = dry * (1 - wet) + gated * wet;
            audio[c] = bypass ? dry : (listen ? sideLine[c].at (latency) : mixed) * outLevel;
        }
        if (channels == 1) audio[1] = audio[0];
    }
};
