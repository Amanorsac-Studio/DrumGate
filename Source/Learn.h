#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Finds a threshold from a few seconds of detector level. Hits and bleed form
// two groups of peaks, and the threshold belongs in the gap between them.
struct Learn
{
    struct Result { bool ok = false; float threshold = 0; int hits = 0; };

    // levels: detector level in dB at a steady rate, columnsPerSecond.
    static std::vector<float> peaks (const std::vector<float>& levels, float columnsPerSecond)
    {
        std::vector<float> found;
        const int gap = std::max (1, (int) (columnsPerSecond * 0.05f));
        float valley = 0, top = -200; int since = 0; bool rising = false;
        if (! levels.empty()) valley = levels.front();
        for (float level : levels)
        {
            ++since;
            if (! rising)
            {
                valley = std::min (valley, level);
                if (level > valley + 6.0f && level > -70.0f) { rising = true; top = level; since = 0; }
            }
            else if (level > top) { top = level; since = 0; }
            else if (level < top - 6.0f && since >= gap / 2) { found.push_back (top); rising = false; valley = level; }
        }
        if (rising) found.push_back (top);
        return found;
    }

    static Result threshold (const std::vector<float>& levels, float columnsPerSecond)
    {
        auto p = peaks (levels, columnsPerSecond);
        if (p.size() < 3) return {};
        std::sort (p.begin(), p.end());

        // Two-class split with the greatest variance between the classes.
        double total = 0; for (float v : p) total += v;
        double below = 0, best = -1; size_t cut = 0;
        for (size_t i = 1; i < p.size(); ++i)
        {
            below += p[i - 1];
            const double m0 = below / (double) i, m1 = (total - below) / (double) (p.size() - i);
            const double score = (double) i * (double) (p.size() - i) * (m1 - m0) * (m1 - m0);
            if (score > best) { best = score; cut = i; }
        }
        const float quietTop = p[cut - 1], loudBottom = p[cut];

        Result r; r.ok = true;
        // Without a clear gap every peak is a hit, so sit just under the softest.
        if (loudBottom - quietTop < 6.0f) { r.threshold = p.front() - 4.0f; r.hits = (int) p.size(); }
        else { r.threshold = quietTop + (loudBottom - quietTop) * 0.55f; r.hits = (int) (p.size() - cut); }
        r.threshold = std::clamp (r.threshold, -72.0f, 0.0f);
        return r;
    }
};
