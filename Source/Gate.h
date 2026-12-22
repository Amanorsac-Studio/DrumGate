#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#if defined (__SSE2__) || defined (_M_X64)
 #include <emmintrin.h>
 #define AFD_SSE 1
#elif defined (__ARM_NEON) || defined (__ARM_NEON__)
 #include <arm_neon.h>
 #define AFD_NEON 1
#endif

// Frequency-dependent gate core. One detector drives three linear-phase bands,
// each with its own depth and decay. No allocation, locking or I/O after reset().
struct Gate
{
    static constexpr double pi = 3.14159265358979323846;
    static constexpr int maxDelay = 1024;       // longest FIR half-length, in samples
    static constexpr int controlInterval = 64;  // samples between crossover updates
    enum Zone { low, mid, high, full, numZones };

    struct Settings
    {
        float threshold = -30, depth = 48, attack = 0.15f, hold = 35, release = 140;
        float hysteresis = 6, retrigger = 25, lookahead = 1.5f, curve = 0, velocity = 0;
        float detectorLow = 60, detectorHigh = 8000, bandLow = 250, bandHigh = 4000;
        float lowAmount = 100, midAmount = 100, highAmount = 100, lowDecay = 1, highDecay = 1;
        float mix = 100, output = 0;
        int slope = 1;                          // 0: 12, 1: 24, 2: 48 dB per octave
        bool split = false, listen = false, removed = false, bypass = false;

        bool operator== (const Settings& o) const
        {
            return threshold == o.threshold && depth == o.depth && attack == o.attack && hold == o.hold
                && release == o.release && hysteresis == o.hysteresis && retrigger == o.retrigger
                && lookahead == o.lookahead && curve == o.curve && velocity == o.velocity
                && detectorLow == o.detectorLow && detectorHigh == o.detectorHigh
                && bandLow == o.bandLow && bandHigh == o.bandHigh && lowAmount == o.lowAmount
                && midAmount == o.midAmount && highAmount == o.highAmount && lowDecay == o.lowDecay
                && highDecay == o.highDecay && mix == o.mix && output == o.output && slope == o.slope
                && split == o.split && listen == o.listen && removed == o.removed && bypass == o.bypass;
        }
    };

    static float amp (float db) { return std::pow (10.0f, db * 0.05f); }
    static int delayFor (double rate) { return std::min (maxDelay, (int) std::lround (rate * 512.0 / 48000.0)); }

    //==========================================================================
    // Detector filters

    struct Svf
    {
        float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0;
        void set (double hz, double q, double rate)
        {
            g = (float) std::tan (pi * hz / rate); k = (float) (1.0 / q);
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        float tick (float x, bool highPass)
        {
            const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
            return highPass ? x - k * v1 - v2 : v2;
        }
        void clear() { s1 = s2 = 0; }
    };

    static int stagesFor (int slope) { return slope == 2 ? 4 : 2; }
    static double butterworthQ (int stage, int stages) { return 1.0 / (2.0 * std::cos (pi * (2 * stage + 1) / (4.0 * stages))); }

    // Magnitude of the detector filter, for drawing. Matches the running filter.
    static float detectorResponse (double hz, double lowHz, double highHz, int slope, double rate)
    {
        const double guard = rate * 0.45;
        lowHz = std::min (lowHz, guard); highHz = std::min (std::max (lowHz, highHz), guard);
        if (slope == 0)
        {
            auto onePole = [&] (double fc)
            {
                const double a = std::exp (-2 * pi * fc / rate), w = 2 * pi * hz / rate;
                return std::array<double, 2> { (1 - a) / std::sqrt (1 - 2 * a * std::cos (w) + a * a),
                                               a * std::sqrt (2 - 2 * std::cos (w)) / std::sqrt (1 - 2 * a * std::cos (w) + a * a) };
            };
            const double h = onePole (lowHz)[1], l = onePole (highHz)[0];
            return (float) (h * h * l * l);
        }
        const double order = 2.0 * stagesFor (slope), t = std::tan (pi * std::min (hz, rate * 0.499) / rate);
        const double h = std::pow (std::tan (pi * lowHz / rate) / t, 2 * order), l = std::pow (t / std::tan (pi * highHz / rate), 2 * order);
        return (float) (1.0 / std::sqrt ((1 + h) * (1 + l)));
    }

    //==========================================================================
    // Crossover kernels. Only one side is stored, because they are symmetric.

    static double bessel (double x)
    {
        double sum = 1, term = 1;
        for (int n = 1; n < 30; ++n) { term *= (x / (2 * n)) * (x / (2 * n)); sum += term; }
        return sum;
    }

    static void buildWindow (std::vector<float>& window, int half)
    {
        constexpr double beta = 5.65;           // about 60 dB of stop-band rejection
        window.assign ((size_t) half + 1, 0.0f);
        for (int n = 0; n <= half; ++n)
            window[(size_t) n] = (float) (bessel (beta * std::sqrt (std::max (0.0, 1.0 - (double) n * n / ((double) half * half)))) / bessel (beta));
    }

    static void buildLowPass (float* kernel, const std::vector<float>& window, int half, double hz, double rate)
    {
        // At the ends of the range the band disappears instead of leaking.
        if (hz <= 21.0 || hz >= std::min (19990.0, rate * 0.45))
        {
            std::fill (kernel, kernel + half + 1, 0.0f);
            kernel[0] = hz <= 21.0 ? 0.0f : 1.0f;
            return;
        }
        const double w = 2 * pi * hz / rate;
        kernel[0] = (float) (w / pi);
        double sum = kernel[0];
        for (int n = 1; n <= half; ++n)
        {
            kernel[n] = (float) (std::sin (w * n) / (pi * n) * window[(size_t) n]);
            sum += 2.0 * kernel[n];
        }
        const float scale = (float) (1.0 / sum);
        for (int n = 0; n <= half; ++n) kernel[n] *= scale;
    }

    static float lowPassResponse (const float* kernel, int half, double hz, double rate)
    {
        // Chebyshev recurrence instead of one cosine per tap.
        const double c = std::cos (2 * pi * hz / rate);
        double previous = 1, current = c, sum = kernel[0];
        for (int n = 1; n <= half; ++n)
        {
            sum += 2.0 * kernel[n] * current;
            const double following = 2 * c * current - previous;
            previous = current; current = following;
        }
        return (float) sum;
    }

    //==========================================================================
    double sr = 48000;
    int latency = 512;
    float env = 0, gain[numZones] { 1, 1, 1, 1 }, dryFrame[2] {}, outFrame[2] {};
    bool opened = false;
    unsigned openCount = 0, missCount = 0;      // for the display

    int latencySamples() const { return latency; }

    void reset (double rate)
    {
        sr = std::max (8000.0, rate);
        latency = delayFor (sr);
        length = 2 * latency + 1;
        buildWindow (window, latency);
        int size = 1; while (size < latency + 4) size <<= 1;
        for (int c = 0; c < 2; ++c)
        {
            history[c].assign ((size_t) length * 2, 0.0f);
            side[c].assign ((size_t) size, 0.0f);
            for (auto& f : hp[c]) f.clear();
            for (auto& f : lp[c]) f.clear();
            std::fill (std::begin (pole[c]), std::end (pole[c]), 0.0f);
            dryFrame[c] = outFrame[c] = 0;
        }
        sideMask = size - 1; sidePos = 0; position = 0; control = 0;
        kernelLow.assign ((size_t) latency + 1, 0.0f);
        kernelHigh.assign ((size_t) latency + 1, 0.0f);
        env = 0; opened = false; held = lockout = 0; hitPeak = 0; releaseScale = 1;
        candidate = 0; valley = 0; slowEnv = 0; openCount = missCount = 0;
        for (int z = 0; z < numZones; ++z) { gain[z] = 1; gainDb[z] = 0; }
        fresh = true;
    }

    // Call once per block.
    void update (const Settings& p)
    {
        if (! fresh && p == current) return;
        const bool filtersMoved = fresh || p.detectorLow != current.detectorLow || p.detectorHigh != current.detectorHigh || p.slope != current.slope;
        if (! fresh && p.slope != current.slope)
            for (int c = 0; c < 2; ++c)
            {
                for (auto& f : hp[c]) f.clear();
                for (auto& f : lp[c]) f.clear();
                std::fill (std::begin (pole[c]), std::end (pole[c]), 0.0f);
            }
        current = p;

        const double guard = sr * 0.45;
        if (filtersMoved)
        {
            const double lo = std::min ((double) p.detectorLow, guard), hi = std::min ((double) std::max (p.detectorLow, p.detectorHigh), guard);
            hpC = (float) std::exp (-2 * pi * lo / sr); lpC = (float) std::exp (-2 * pi * hi / sr);
            stages = stagesFor (p.slope);
            for (int c = 0; c < 2; ++c)
                for (int s = 0; s < stages; ++s)
                {
                    hp[c][s].set (std::max (1.0, lo), butterworthQ (s, stages), sr);
                    lp[c][s].set (hi, butterworthQ (s, stages), sr);
                }
        }
        attackC = 1.0f - timeConstant (p.attack);
        envC = timeConstant (2.0f); slowC = timeConstant (25.0f);
        glide = 1.0f - timeConstant (4.0f);
        openLevel = amp (p.threshold); closeLevel = amp (p.threshold - p.hysteresis);
        holdSamples = (int) (p.hold * 0.001 * sr); retriggerSamples = (int) (p.retrigger * 0.001 * sr);
        detectorDelay = latency - std::clamp ((int) std::lround (p.lookahead * 0.001 * sr), 0, latency);
        depth[low]  = p.depth * p.lowAmount * 0.01f;  depth[mid]  = p.depth * p.midAmount * 0.01f;
        depth[high] = p.depth * p.highAmount * 0.01f; depth[full] = p.depth;
        updateRelease();

        target[wOutput] = amp (p.output); target[wMix] = p.mix * 0.01f;
        target[wSplit] = p.split ? 1.0f : 0.0f;   target[wBypass] = p.bypass ? 1.0f : 0.0f;
        target[wListen] = p.listen ? 1.0f : 0.0f; target[wRemoved] = p.removed ? 1.0f : 0.0f;
        const double x1 = std::min (p.bandLow, p.bandHigh), x2 = std::max (p.bandLow, p.bandHigh);
        crossTarget[0] = std::log (std::max (20.0, x1)); crossTarget[1] = std::log (std::max (20.0, x2));

        if (fresh)
        {
            std::copy (std::begin (target), std::end (target), std::begin (weight));
            for (int i = 0; i < 2; ++i) crossNow[i] = crossTarget[i];
            rebuildKernels();
            fresh = false;
        }
    }

    // audio and sideIn both point at two samples.
    void tick (float* audio, const float* sideIn)
    {
        float peak = 0;
        for (int c = 0; c < 2; ++c)
        {
            side[c][(size_t) sidePos] = detect (c, sideIn[c]);
            peak = std::max (peak, std::abs (side[c][(size_t) ((sidePos - detectorDelay) & sideMask)]));
        }
        env = std::max (peak, env * envC);
        slowEnv = std::max (peak, slowEnv * slowC);
        runDetector();
        for (int z = 0; z < numZones; ++z) runEnvelope (z);

        for (int i = 0; i < numWeights; ++i)
        {
            const float gap = target[i] - weight[i];
            weight[i] = std::abs (gap) < 1.0e-5f ? target[i] : weight[i] + gap * glide;
        }
        if (++control >= controlInterval) { control = 0; glideCrossovers(); }

        for (int c = 0; c < 2; ++c)
        {
            history[c][(size_t) position] = history[c][(size_t) (position + length)] = audio[c];
            // The window runs oldest to newest; the dry sample is its centre.
            const float* centre = history[c].data() + position + 1 + latency;
            const float dry = *centre;

            float gated = dry * gain[full];
            const float split = weight[wSplit];
            // Equal gains need no filtering, which covers a fully open gate.
            if (split > 0 && gain[low] == gain[mid] && gain[mid] == gain[high]) gated += (dry * gain[mid] - gated) * split;
            else if (split > 0)
            {
                float a, b;
                convolve (centre, a, b);
                // Written as the dry signal minus what each band removes, so an
                // open gate returns the input exactly.
                const float banded = dry - (a * (1 - gain[low]) + (b - a) * (1 - gain[mid]) + (dry - b) * (1 - gain[high]));
                gated = split >= 1 ? banded : gated + (banded - gated) * split;
            }
            const float mixed = dry + (gated - dry) * weight[wMix];
            float out = mixed + (dry - mixed - mixed) * weight[wRemoved];
            out += (side[c][(size_t) ((sidePos - latency) & sideMask)] - out) * weight[wListen];
            out *= weight[wOutput];
            out += (dry - out) * weight[wBypass];
            dryFrame[c] = dry;
            audio[c] = outFrame[c] = out;
        }
        sidePos = (sidePos + 1) & sideMask;
        if (++position >= length) position = 0;
    }

private:
    enum Weight { wOutput, wMix, wSplit, wBypass, wListen, wRemoved, numWeights };

    Settings current;
    bool fresh = true;
    std::vector<float> window, kernelLow, kernelHigh, history[2], side[2];
    Svf hp[2][4], lp[2][4];
    float pole[2][4] {};
    int length = 1025, position = 0, sidePos = 0, sideMask = 0, control = 0, stages = 2;
    int held = 0, lockout = 0, holdSamples = 0, retriggerSamples = 0, detectorDelay = 0;
    float hpC = 0, lpC = 0, attackC = 1, envC = 0, glide = 1, openLevel = 0, closeLevel = 0;
    float depth[numZones] {};
    // Double, because a long release at a high rate moves by less than a float can hold.
    double gainDb[numZones] {}, releaseC[numZones] {}, releaseStep[numZones] {};
    float hitPeak = 0, releaseScale = 1, candidate = 0, valley = 0, slowEnv = 0, slowC = 0;
    float target[numWeights] {}, weight[numWeights] {};
    double crossTarget[2] {}, crossNow[2] {};

    float timeConstant (float ms) const { return (float) std::exp (-1.0 / (std::max (0.005f, ms) * 0.001 * sr)); }

    float detect (int c, float x)
    {
        if (current.slope == 0)
        {
            auto& s = pole[c];
            s[0] = (1 - hpC) * x + hpC * s[0];          const float h1 = x - s[0];
            s[1] = (1 - hpC) * h1 + hpC * s[1];         const float h2 = h1 - s[1];
            s[2] = (1 - lpC) * h2 + lpC * s[2];
            s[3] = (1 - lpC) * s[2] + lpC * s[3];
            return s[3];
        }
        for (int s = 0; s < stages; ++s) x = hp[c][s].tick (x, true);
        for (int s = 0; s < stages; ++s) x = lp[c][s].tick (x, false);
        return x;
    }

    void runDetector()
    {
        if (lockout > 0) --lockout;
        if (env >= openLevel && (opened || lockout == 0))
        {
            if (! opened) { opened = true; ++openCount; hitPeak = env; }
            hitPeak = std::max (hitPeak, env);
            held = holdSamples;
        }
        else if (held > 0) --held;
        else if (env < closeLevel && opened)
        {
            opened = false; lockout = retriggerSamples;
            // A hit 18 dB over the threshold gets the whole release.
            const float over = std::clamp (20.0f * std::log10 (std::max (1.0f, hitPeak / std::max (1.0e-6f, openLevel))) / 18.0f, 0.0f, 1.0f);
            releaseScale = 1.0f - current.velocity * 0.01f * 0.8f * (1.0f - over);
            updateRelease();
            candidate = 0; valley = slowEnv;
        }

        // A near miss: a rise of 6 dB that peaks within 12 dB of the threshold. Read
        // from a slower follower, because the fast one ripples on low notes.
        if (! opened)
        {
            valley = std::min (valley, slowEnv);
            if (slowEnv > candidate && slowEnv > valley * 2.0f) candidate = slowEnv;
            else if (candidate > 0 && slowEnv < candidate * 0.5f)
            {
                if (candidate > openLevel * 0.25f) ++missCount;
                candidate = 0; valley = slowEnv;
            }
        }
    }

    void updateRelease()
    {
        const float decay[numZones] { current.lowDecay, 1.0f, current.highDecay, 1.0f };
        for (int z = 0; z < numZones; ++z)
        {
            const float ms = std::max (1.0f, current.release * decay[z] * releaseScale);
            releaseC[z] = 1.0 - std::exp (-1.0 / (ms * 0.001 * sr));
            releaseStep[z] = depth[z] / (2.0 * ms * 0.001 * sr);
        }
    }

    void runEnvelope (int z)
    {
        const double goal = opened ? 0.0 : -depth[z];
        double& now = gainDb[z];
        if (now == goal) return;
        if (goal > now) now += (goal - now) * attackC;
        else
        {
            const double curve = current.curve * 0.01;
            now -= (now - goal) * releaseC[z] * (1 - curve) + releaseStep[z] * curve;
            now = std::max (now, goal);
        }
        if (std::abs (now - goal) < 1.0e-3) now = goal;
        gain[z] = now == 0 ? 1.0f : amp ((float) now);
    }

    void glideCrossovers()
    {
        bool moved = false;
        for (int i = 0; i < 2; ++i)
        {
            const double gap = crossTarget[i] - crossNow[i];
            if (gap == 0) continue;
            crossNow[i] = std::abs (gap) < 5.0e-4 ? crossTarget[i] : crossNow[i] + gap * 0.3;
            moved = true;
        }
        if (moved) rebuildKernels();
    }

    void rebuildKernels()
    {
        buildLowPass (kernelLow.data(),  window, latency, std::exp (crossNow[0]), sr);
        buildLowPass (kernelHigh.data(), window, latency, std::exp (crossNow[1]), sr);
    }

    // Both low-pass outputs at once, folding the symmetric halves together.
    void convolve (const float* centre, float& a, float& b) const
    {
        const float *ka = kernelLow.data(), *kb = kernelHigh.data();
        a = ka[0] * centre[0]; b = kb[0] * centre[0];
        int n = 1;
       #if AFD_SSE
        __m128 a0 = _mm_setzero_ps(), a1 = a0, b0 = a0, b1 = a0;
        for (; n + 7 <= latency; n += 8)
        {
            __m128 r0 = _mm_loadu_ps (centre - n - 3), r1 = _mm_loadu_ps (centre - n - 7);
            r0 = _mm_shuffle_ps (r0, r0, _MM_SHUFFLE (0, 1, 2, 3)); r1 = _mm_shuffle_ps (r1, r1, _MM_SHUFFLE (0, 1, 2, 3));
            r0 = _mm_add_ps (r0, _mm_loadu_ps (centre + n)); r1 = _mm_add_ps (r1, _mm_loadu_ps (centre + n + 4));
            a0 = _mm_add_ps (a0, _mm_mul_ps (r0, _mm_loadu_ps (ka + n))); a1 = _mm_add_ps (a1, _mm_mul_ps (r1, _mm_loadu_ps (ka + n + 4)));
            b0 = _mm_add_ps (b0, _mm_mul_ps (r0, _mm_loadu_ps (kb + n))); b1 = _mm_add_ps (b1, _mm_mul_ps (r1, _mm_loadu_ps (kb + n + 4)));
        }
        alignas (16) float ta[4], tb[4];
        _mm_store_ps (ta, _mm_add_ps (a0, a1)); _mm_store_ps (tb, _mm_add_ps (b0, b1));
        a += ta[0] + ta[1] + ta[2] + ta[3]; b += tb[0] + tb[1] + tb[2] + tb[3];
       #elif AFD_NEON
        float32x4_t a0 = vdupq_n_f32 (0), a1 = a0, b0 = a0, b1 = a0;
        auto reversed = [] (const float* p) { const float32x4_t v = vrev64q_f32 (vld1q_f32 (p)); return vcombine_f32 (vget_high_f32 (v), vget_low_f32 (v)); };
        for (; n + 7 <= latency; n += 8)
        {
            const float32x4_t r0 = vaddq_f32 (reversed (centre - n - 3), vld1q_f32 (centre + n));
            const float32x4_t r1 = vaddq_f32 (reversed (centre - n - 7), vld1q_f32 (centre + n + 4));
            a0 = vmlaq_f32 (a0, r0, vld1q_f32 (ka + n)); a1 = vmlaq_f32 (a1, r1, vld1q_f32 (ka + n + 4));
            b0 = vmlaq_f32 (b0, r0, vld1q_f32 (kb + n)); b1 = vmlaq_f32 (b1, r1, vld1q_f32 (kb + n + 4));
        }
        float ta[4], tb[4];
        vst1q_f32 (ta, vaddq_f32 (a0, a1)); vst1q_f32 (tb, vaddq_f32 (b0, b1));
        a += ta[0] + ta[1] + ta[2] + ta[3]; b += tb[0] + tb[1] + tb[2] + tb[3];
       #endif
        for (; n <= latency; ++n)
        {
            const float s = centre[-n] + centre[n];
            a += ka[n] * s; b += kb[n] * s;
        }
    }
};
