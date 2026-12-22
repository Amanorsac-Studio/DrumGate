#pragma once
#include "Look.h"

// Both displays share the threshold's own range, so a level on the history, the
// threshold line and the meters all sit at the same height.
static constexpr float floorDb = -72.0f;
inline float dbToY (float db, Rectangle<float> r) { return r.getY() + jlimit (0.0f, 1.0f, db / floorDb) * r.getHeight(); }
inline float toDb (float level) { return Decibels::gainToDecibels (level, -120.0f); }

//==============================================================================
// The threshold is a slider the full width of the history. Its line is the
// setting, so there is no second threshold control anywhere.
class ThresholdLine final : public Control
{
public:
    static constexpr int gutter = 60;
    explicit ThresholdLine (Processor& p) : Control (p, "threshold", "Hits above this line open the gate. Drag the line, or press Learn to set it from the audio.") { setSliderStyle (LinearVertical); }

    float lineY() { return (float) ((1.0 - valueToProportionOfLength (getValue())) * getHeight()); }
    bool hitTest (int x, int y) override { return std::abs ((float) y - lineY()) < (x < gutter ? 13.0f : 7.0f); }
    void valueChanged() override { repaint(); }
    // The line stays under the pointer: one pixel of mouse is one pixel of line.
    void resized() override { Control::resized(); setMouseDragSensitivity (jmax (1, getHeight())); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { Control::mouseWheelMove (e, gentle (e, w)); }
    MouseCursor getMouseCursor() override { return MouseCursor::UpDownResizeCursor; }

    void paint (Graphics& g) override
    {
        const float y = lineY(); const bool hot = isMouseOverOrDragging();
        g.setColour (Ink::amber); g.fillRect ((float) gutter - 4, y - (hot ? 1.0f : 0.6f), (float) (getWidth() - gutter + 4), hot ? 2.0f : 1.2f);
        auto tag = Rectangle<float> (0, jlimit (0.0f, (float) getHeight() - 20, y - 10), (float) gutter - 4, 20);
        g.fillRoundedRectangle (tag, 3);
        g.setColour (Ink::back); g.setFont (Type::num (12, 650)); g.drawText (String (getValue(), 1), tag, Justification::centred, false);
        if (hasKeyboardFocus (false)) drawFocus (g, tag, 3);
    }
private:
    Rectangle<int> valueArea() override { return { 0, (int) jlimit (0.0f, (float) getHeight() - 22, lineY() - 11), gutter - 2, 22 }; }
};

//==============================================================================
// Scrolling record of what went in, what came out, and what the trigger heard.
class History final : public Component
{
public:
    static constexpr int length = 2048;     // power of two
    String message, emptyText;

    History() { setInterceptsMouseClicks (false, false); setTitle ("Hit history"); }

    void push (const Processor::Column& c)
    {
        if (frozen) return;
        ring[(size_t) (written++ & (length - 1))] = c;
        if (c.in > 1.0e-4f) quietFor = 0; else if (quietFor < 1000000) ++quietFor;
    }
    void setFrozen (bool f) { frozen = f; }
    bool isFrozen() const { return frozen; }
    void setCloseLevel (float db) { closeDb = db; }
    bool isSilent() const { return written == 0 || quietFor >= jmin (written, length); }
    std::vector<float> detectorLevels (int count) const
    {
        std::vector<float> v; count = jmin (count, written, length - 1);
        for (int i = written - count; i < written; ++i) v.push_back (toDb (at (i).detector));
        return v;
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); const int w = getWidth();
        g.setColour (Ink::well); g.fillRect (r);
        for (int db = -12; db > -72; db -= 12) { g.setColour (Ink::rule.withAlpha (0.6f)); g.fillRect (0.0f, std::round (dbToY ((float) db, r)), r.getWidth(), 1.0f); }

        const int count = jmin (w, written, length); const int first = written - count; const float x0 = (float) (w - count);
        if (count > 1)
        {
            // One rectangle per pixel column: the true peak in that slice of time,
            // touching its neighbours, with nothing smoothed between them.
            const float base = r.getBottom(); trace.clear(); inside.clear(); body.clear(); outline.clear(); before.clear();
            float lastOut = 0, lastTrigger = 0;
            for (int i = 0; i < count; ++i)
            {
                const auto& c = at (first + i); const float x = x0 + (float) i;
                const float in = dbToY (toDb (c.in), r), out = dbToY (toDb (c.out), r), rms = dbToY (toDb (c.outRms), r), trig = dbToY (toDb (c.detector), r);
                if (i == 0) { lastOut = out; lastTrigger = trig; }
                before.addWithoutMerging ({ x, in, 1, jmax (0.0f, out - in) });
                inside.addWithoutMerging ({ x, out, 1, jmax (0.0f, rms - out) }); body.addWithoutMerging ({ x, rms, 1, base - rms });
                // Each step joins the last, so the lines never break on a fast hit.
                auto join = [x] (RectangleList<float>& list, float from, float to, float weight) { list.addWithoutMerging ({ x, jmin (from, to) - weight * 0.5f, 1, std::abs (to - from) + weight }); };
                if (out < base - 1 || lastOut < base - 1) join (outline, lastOut, out, 1.2f);
                if (trig < base - 1 || lastTrigger < base - 1) join (trace, lastTrigger, trig, 1.3f);
                lastOut = out; lastTrigger = trig;
            }
            auto fade = [&] (float top, float bottom) { g.setGradientFill ({ Ink::ice.withAlpha (top), 0, r.getY(), Ink::ice.withAlpha (bottom), 0, base, false }); };
            g.setColour (Ink::grey.withAlpha (0.55f)); g.fillRectList (before);
            fade (0.50f, 0.12f); g.fillRectList (inside); fade (0.85f, 0.26f); g.fillRectList (body);
            g.setColour (Ink::ice); g.fillRectList (outline); g.setColour (Ink::amber); g.fillRectList (trace);

            // Filled marker: opened the gate. Hollow marker: came close and did not.
            for (int i = 0; i < count; ++i)
            {
                const auto& c = at (first + i); if (! c.opened && ! c.missed) continue;
                const float x = x0 + (float) i + 0.5f; Path m; m.addTriangle (x - 5, 3, x + 5, 3, x, 11);
                g.setColour (c.opened ? Ink::amber : Ink::quiet);
                if (c.opened) { g.fillPath (m); g.setColour (Ink::amber.withAlpha (0.28f)); g.fillRect (x - 0.5f, 11.0f, 1.0f, r.getHeight()); }
                else g.strokePath (m, PathStrokeType (1.3f));
            }
        }

        const float closeY = std::round (dbToY (closeDb, r)); const float dash[] { 3, 5 };
        g.setColour (Ink::amber.withAlpha (0.55f)); g.drawDashedLine ({ 0, closeY, r.getRight(), closeY }, dash, 2, 1);

        const auto text = message.isNotEmpty() ? message : isSilent() ? emptyText : String();
        if (text.isNotEmpty())
        {
            const auto font = Type::ui (14, 500); const float tw = GlyphArrangement::getStringWidth (font, text) + 28;
            auto box = Rectangle<float> (tw, 32).withCentre ({ r.getCentreX(), r.getBottom() - 30 });
            g.setColour (Ink::raised); g.fillRoundedRectangle (box, 4); g.setColour (Ink::text); g.setFont (font); g.drawText (text, box, Justification::centred, false);
        }
    }

private:
    const Processor::Column& at (int i) const { return ring[(size_t) (i & (length - 1))]; }
    std::array<Processor::Column, length> ring {};
    RectangleList<float> before, inside, body, outline, trace;     // kept, so drawing does not allocate
    int written = 0, quietFor = 0; bool frozen = false; float closeDb = -36;
};

//==============================================================================
class Meters final : public Component, public SettableTooltipClient
{
public:
    Meters() { setTitle ("Input and output level"); setTooltip ("Input and output peaks. A red cap means the level passed 0 dBFS. Click to clear it."); }
    void push (float in, float out)
    {
        const float now[2] { toDb (in), toDb (out) };
        for (int i = 0; i < 2; ++i) { level[i] = jmax (now[i], level[i] - 0.7f); clipped[i] = clipped[i] || now[i] > 0; }
    }
    void mouseDown (const MouseEvent&) override { clipped[0] = clipped[1] = false; repaint(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        for (int i = 0; i < 2; ++i)
        {
            auto bar = Rectangle<float> (r.getX() + (float) i * 18, r.getY(), 14, r.getHeight());
            g.setColour (Ink::well); g.fillRect (bar);
            g.setColour (i == 0 ? Ink::grey : Ink::ice); g.fillRect (bar.withTop (dbToY (level[i], r)));
            if (clipped[i]) { g.setColour (Ink::red); g.fillRect (bar.withHeight (5)); }
        }
    }
private:
    float level[2] { -120, -120 }; bool clipped[2] {};
};

//==============================================================================
namespace FreqScale
{
    inline double toUnit (double hz) { return std::log (jlimit (20.0, 20000.0, hz) / 20.0) / std::log (1000.0); }
    inline double toHz (double unit) { return 20.0 * std::pow (1000.0, jlimit (0.0, 1.0, unit)); }
}

// One draggable frequency. Trigger limits own the upper half of the spectrum and
// crossovers the lower half, so they never fight for the same click.
class FreqLine final : public Control
{
public:
    FreqLine (Processor& p, const char* id, bool isTrigger, bool isLower, const String& tip) : Control (p, id, tip), trigger (isTrigger), lower (isLower) { setSliderStyle (LinearHorizontal); }
    FreqLine* partner = nullptr;

    double valueToProportionOfLength (double hz) override { return FreqScale::toUnit (hz); }
    double proportionOfLengthToValue (double unit) override { return FreqScale::toHz (unit); }
    double snapValue (double hz, DragMode) override { return partner == nullptr ? hz : lower ? jmin (hz, partner->getValue()) : jmax (hz, partner->getValue()); }
    void valueChanged() override { repaint(); }
    void resized() override { Control::resized(); setMouseDragSensitivity (jmax (1, getWidth())); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { Control::mouseWheelMove (e, gentle (e, w)); }
    MouseCursor getMouseCursor() override { return MouseCursor::LeftRightResizeCursor; }

    float lineX() { return (float) valueToProportionOfLength (getValue()) * (float) getWidth(); }
    bool hitTest (int x, int y) override { return isEnabled() && ((y < getHeight() / 2) == trigger) && (std::abs ((float) x - lineX()) < 8 || tag().expanded (3).contains ((float) x, (float) y)); }

    void paint (Graphics& g) override
    {
        const float x = lineX(), h = (float) getHeight(); const auto c = trigger ? Ink::amber : Ink::text; const bool hot = isMouseOverOrDragging();
        g.setColour (c.withAlpha (hot ? 1.0f : trigger ? 0.8f : 0.6f)); g.fillRect (x - (hot ? 1.0f : 0.5f), 0.0f, hot ? 2.0f : 1.0f, trigger ? h * 0.8f : h);
        auto t = tag(); g.setColour (trigger ? Ink::amber : hot ? Ink::text : Ink::raised); g.fillRoundedRectangle (t, 3);
        if (! trigger && ! hot) { g.setColour (Ink::grey); g.drawRoundedRectangle (t.reduced (0.5f), 3, 1); }
        g.setColour (trigger || hot ? Ink::back : Ink::text); g.setFont (Type::num (11.5f, 600)); g.drawText (valueText(), t, Justification::centred, false);
        if (hasKeyboardFocus (false)) drawFocus (g, t.expanded (2), 4);
    }

private:
    // Tags sit outside the range they mark, and flip inside near an edge.
    Rectangle<float> tag()
    {
        const float w = 66, x = lineX(); float left = lower ? x - w - 3 : x + 3;
        if (left < 0) left = x + 3;
        if (left + w > (float) getWidth()) left = x - w - 3;
        return { left, trigger ? 5.0f : (float) getHeight() - 24, w, 19 };
    }
    Rectangle<int> valueArea() override { return tag().toNearestInt().expanded (0, 2); }
    bool trigger, lower;
};

//==============================================================================
// Live spectrum with the trigger filter over it, and a shutter that shows how
// far each frequency is gated at this moment.
class Spectrum final : public Component
{
public:
    explicit Spectrum (Processor& proc) : p (proc) { setInterceptsMouseClicks (false, false); setTitle ("Spectrum and bands"); }

    void update()
    {
        int s1, n1, s2, n2; const int ready = p.scopeFifo.getNumReady();
        p.scopeFifo.prepareToRead (ready, s1, n1, s2, n2);
        auto take = [&] (int s, int n) { for (int i = 0; i < n; ++i) { bufferIn[(size_t) fill] = p.scopeIn[(size_t) (s + i)]; bufferOut[(size_t) fill] = p.scopeOut[(size_t) (s + i)]; fill = (fill + 1) & (size - 1); } };
        take (s1, n1); take (s2, n2); p.scopeFifo.finishedRead (n1 + n2);
        // Measured every other frame, and eased towards on every frame, so the
        // picture glides instead of stepping.
        if (ready > 0 && (measure = ! measure)) { analyse (bufferIn, goalIn); analyse (bufferOut, goalOut); }
        else if (ready == 0) for (auto* v : { &goalIn, &goalOut }) std::fill (v->begin(), v->end(), floor);
        ease (in, goalIn); ease (out, goalOut);

        const float now[] { p.get ("bandLow"), p.get ("bandHigh"), p.get ("detLow"), p.get ("detHigh"), p.get ("detSlope"), (float) p.rate(), (float) getWidth() };
        if (! std::equal (std::begin (now), std::end (now), std::begin (drawn))) { std::copy (std::begin (now), std::end (now), std::begin (drawn)); curves(); }
        split = p.get ("band") > 0.5f;
        for (int z = 0; z < Gate::numZones; ++z) { const float to = p.zoneGain[z].load (std::memory_order_relaxed); gain[z] = std::abs (to - gain[z]) < 0.0005f ? to : gain[z] + (to - gain[z]) * 0.5f; }
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); auto plot = r.withTrimmedBottom (18);
        g.setColour (Ink::well); g.fillRect (plot);
        g.setFont (Type::num (11, 450));
        for (auto hz : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 })
        {
            const float x = (float) FreqScale::toUnit (hz) * r.getWidth();
            g.setColour (Ink::rule.withAlpha (0.7f)); g.fillRect (std::round (x), plot.getY(), 1.0f, plot.getHeight());
            g.setColour (Ink::quiet);
            g.drawText (hz >= 1000 ? String (hz / 1000) + "k" : String (hz), Rectangle<float> (40, 16).withCentre ({ jlimit (10.0f, r.getWidth() - 12, x), r.getBottom() - 7 }), Justification::centred, false);
        }
        auto shape = [&] (const std::vector<float>& v)
        {
            Path s; if (v.empty()) return s; s.startNewSubPath (0, plot.getBottom());
            for (size_t i = 0; i < v.size(); ++i) s.lineTo ((float) i * (float) step, jmap (jlimit (floor, 0.0f, v[i]), 0.0f, floor, plot.getY() + 4, plot.getBottom()));
            s.lineTo (plot.getRight(), plot.getBottom()); s.closeSubPath(); return s;
        };
        g.setColour (Ink::grey.withAlpha (0.6f)); g.fillPath (shape (in));
        const auto after = shape (out);
        g.setGradientFill ({ Ink::ice.withAlpha (0.6f), 0, plot.getY(), Ink::ice.withAlpha (0.08f), 0, plot.getBottom(), false }); g.fillPath (after);
        { Graphics::ScopedSaveState s (g); g.reduceClipRegion (1, 0, getWidth() - 2, (int) plot.getBottom() - 1); g.setColour (Ink::ice); g.strokePath (after, PathStrokeType (1.3f)); }

        // Shutter: 0 dB is the top edge, so an open gate leaves the view clear.
        Path edge, cover; cover.startNewSubPath (0, plot.getY());
        for (size_t i = 0; i < lowPart.size(); ++i)
        {
            const float left = split ? 1 - lowPart[i] * (1 - gain[Gate::low]) - (highPart[i] - lowPart[i]) * (1 - gain[Gate::mid]) - (1 - highPart[i]) * (1 - gain[Gate::high]) : gain[Gate::full];
            const float x = (float) i * (float) step, y = dbToY (toDb (std::abs (left)), plot);
            if (i == 0) edge.startNewSubPath (x, y); else edge.lineTo (x, y);
            cover.lineTo (x, y);
        }
        cover.lineTo (plot.getRight(), plot.getY()); cover.closeSubPath();
        g.setColour (Ink::back.withAlpha (0.72f)); g.fillPath (cover);
        g.setColour (Ink::text.withAlpha (0.9f)); g.strokePath (edge, PathStrokeType (1.6f));

        Path filter;
        for (size_t i = 0; i < detector.size(); ++i)
        {
            const float y = dbToY (toDb (detector[i]), plot.withTrimmedTop (plot.getHeight() * 0.34f));
            if (i == 0) filter.startNewSubPath (0, y); else filter.lineTo ((float) i * (float) step, y);
        }
        g.setColour (Ink::amber); { Graphics::ScopedSaveState s (g); g.reduceClipRegion (plot.withTrimmedBottom (1).toNearestInt()); g.strokePath (filter, PathStrokeType (1.6f)); }

        if (split)
        {
            const float x1 = (float) FreqScale::toUnit (drawn[0]) * r.getWidth(), x2 = (float) FreqScale::toUnit (drawn[1]) * r.getWidth();
            const float edges[] { 0, x1, x2, r.getWidth() }; const char* names[] { "Low", "Mid", "High" };
            g.setFont (Type::ui (12.5f, 600));
            for (int z = 0; z < 3; ++z)
                if (edges[z + 1] - edges[z] > 54)
                {
                    const auto chip = Rectangle<float> (44, 19).withCentre ({ (edges[z] + edges[z + 1]) * 0.5f, plot.getBottom() - 14.5f });
                    g.setColour (Ink::back.withAlpha (0.85f)); g.fillRoundedRectangle (chip, 3); g.setColour (Ink::text); g.drawText (names[z], chip, Justification::centred, false);
                }
        }
    }

private:
    static constexpr int order = 12, size = 1 << order, step = 3;
    static constexpr float floor = -84.0f;
    Processor& p;
    dsp::FFT fft { order };
    dsp::WindowingFunction<float> window { (size_t) size, dsp::WindowingFunction<float>::hann };
    std::vector<float> bufferIn { std::vector<float> ((size_t) size) }, bufferOut { std::vector<float> ((size_t) size) }, work { std::vector<float> ((size_t) size * 2) };
    std::vector<float> in, out, goalIn, goalOut, lowPart, highPart, detector; bool measure = false;
    float drawn[7] {}, gain[Gate::numZones] { 1, 1, 1, 1 }; int fill = 0; bool split = true;

    static void ease (std::vector<float>& now, const std::vector<float>& goal)
    {
        if (now.size() != goal.size()) now.assign (goal.size(), floor);
        for (size_t i = 0; i < now.size(); ++i) now[i] = goal[i] > now[i] ? now[i] + (goal[i] - now[i]) * 0.45f : jmax (goal[i], now[i] - 1.0f);
    }

    void analyse (const std::vector<float>& source, std::vector<float>& target)
    {
        const size_t points = (size_t) (getWidth() / step + 1);
        if (target.size() != points) target.assign (points, floor);
        for (int i = 0; i < size; ++i) work[(size_t) i] = source[(size_t) ((fill + i) & (size - 1))];
        std::fill (work.begin() + size, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) size); fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const double perBin = p.rate() / size;
        for (size_t i = 0; i < points; ++i)
        {
            const double hz = FreqScale::toHz ((double) i * step / getWidth()), next = FreqScale::toHz ((double) (i + 1) * step / getWidth());
            const double a = hz / perBin, b = next / perBin; float m = 0;
            if (a >= size / 2 - 1) m = 0;
            else if (b - a < 1) { const int k = (int) a; const float f = (float) (a - k); m = work[(size_t) k] * (1 - f) + work[(size_t) k + 1] * f; }
            else for (int k = (int) a; k <= jmin (size / 2, (int) b); ++k) m = jmax (m, work[(size_t) k]);
            // A 3 dB per octave tilt around 1 kHz, so a balanced drum reads level.
            const float db = toDb (m * 4.0f / size) + 3.0f * (float) std::log2 (jmax (20.0, hz) / 1000.0);
            target[i] = jmax (floor, db);
        }
    }

    // The real responses of the running filters, not an idealised picture.
    void curves()
    {
        const double sr = p.rate(); const int half = Gate::delayFor (sr);
        std::vector<float> w, a ((size_t) half + 1), b ((size_t) half + 1); Gate::buildWindow (w, half);
        Gate::buildLowPass (a.data(), w, half, jmin (drawn[0], drawn[1]), sr); Gate::buildLowPass (b.data(), w, half, jmax (drawn[0], drawn[1]), sr);
        const size_t points = (size_t) (getWidth() / step + 1); lowPart.resize (points); highPart.resize (points); detector.resize (points);
        for (size_t i = 0; i < points; ++i)
        {
            const double hz = jmin (sr * 0.499, FreqScale::toHz ((double) i * step / getWidth()));
            lowPart[i] = Gate::lowPassResponse (a.data(), half, hz, sr); highPart[i] = Gate::lowPassResponse (b.data(), half, hz, sr);
            detector[i] = Gate::detectorResponse (hz, drawn[2], drawn[3], roundToInt (drawn[4]), sr);
        }
    }
};
