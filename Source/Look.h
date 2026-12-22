#pragma once
#include "Processor.h"
#include <BinaryData.h>

//==============================================================================
// Amber is always the trigger: what the gate listens to. Ice is always the audio
// that comes out. Nothing else is coloured.
namespace Ink
{
    const Colour back   { 0xff131416 }, panel { 0xff1b1c1f }, well { 0xff0d0e0f }, raised { 0xff26282c };
    const Colour rule   { 0xff2c2e32 }, edge  { 0xff3a3d43 }, grey { 0xff50545b };
    const Colour text   { 0xffecebe7 }, quiet { 0xffa6a7a3 };
    const Colour amber  { 0xfff2a93b }, ice   { 0xff8ecbf0 }, red { 0xffff7a66 };
}

namespace Type
{
    // Both faces are variable fonts whose default is their thinnest weight. JUCE
    // ignores a weight asked for on a font loaded from memory, so each weight is
    // cloned from the master once and kept. Message thread only.
    inline Typeface::Ptr face (bool mono, float weight)
    {
        static const Typeface::Ptr masters[] { Typeface::createSystemTypefaceFor (BinaryData::Inter_ttf, BinaryData::Inter_ttfSize),
                                               Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMono_ttf, BinaryData::JetBrainsMono_ttfSize) };
        static std::map<std::pair<bool, int>, Typeface::Ptr> cache;
        auto& t = cache[{ mono, roundToInt (weight) }];
        if (t == nullptr)
        {
            const FontVariableSetting settings[] { { "wght", weight } };
            t = masters[mono ? 1 : 0]->cloneWithVariableSettings (settings);
            if (t == nullptr) t = masters[mono ? 1 : 0];
        }
        return t;
    }
    inline Font ui (float height, float weight = 500)  { return Font (FontOptions (face (false, weight)).withHeight (height)); }
    inline Font num (float height, float weight = 500) { return Font (FontOptions (face (true, weight)).withHeight (height)); }
}

inline void drawFocus (Graphics& g, Rectangle<float> r, float corner)
{
    g.setColour (Ink::text); g.drawRoundedRectangle (r.reduced (0.75f), corner, 1.5f);
}

//==============================================================================
class Look : public LookAndFeel_V4
{
public:
    Look()
    {
        setDefaultSansSerifTypeface (Type::face (false, 500));
        setColour (PopupMenu::backgroundColourId, Ink::raised);
        setColour (TextEditor::backgroundColourId, Ink::well);       setColour (TextEditor::textColourId, Ink::text);
        setColour (TextEditor::outlineColourId, Ink::edge);          setColour (TextEditor::focusedOutlineColourId, Ink::text);
        setColour (TextEditor::highlightColourId, Ink::grey);        setColour (TextEditor::highlightedTextColourId, Ink::text);
        setColour (CaretComponent::caretColourId, Ink::text);
        setColour (ComboBox::textColourId, Ink::text);               setColour (ComboBox::arrowColourId, Ink::quiet);
        setColour (ResizableWindow::backgroundColourId, Ink::back);
    }

    int getSliderThumbRadius (Slider&) override { return 0; }

    //-- buttons
    Font getTextButtonFont (TextButton&, int) override { return Type::ui (12.5f, 550); }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const float corner = 4;
        g.setColour (! b.isEnabled() ? Ink::panel : on ? Ink::text : down ? Ink::edge : over ? Ink::rule : Ink::raised);
        g.fillRoundedRectangle (r, corner);
        if (! on) { g.setColour (Ink::edge.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f)); g.drawRoundedRectangle (r, corner, 1); }
        if (b.hasKeyboardFocus (true)) drawFocus (g, b.getLocalBounds().toFloat(), corner);
    }

    void drawButtonText (Graphics& g, TextButton& b, bool, bool) override
    {
        g.setColour (! b.isEnabled() ? Ink::grey : b.getToggleState() ? Ink::back : Ink::text);
        g.setFont (getTextButtonFont (b, 0));
        g.drawText (b.getButtonText(), b.getLocalBounds().reduced (10, 0).withTrimmedRight (b.getComponentID() == "menu" ? 14 : 0), b.getComponentID().isNotEmpty() ? Justification::centredLeft : Justification::centred, true);
        if (b.getComponentID() == "menu")
        {
            Path arrow; const float x = (float) b.getWidth() - 14, y = (float) b.getHeight() * 0.5f;
            arrow.startNewSubPath (x - 4, y - 2); arrow.lineTo (x, y + 2); arrow.lineTo (x + 4, y - 2);
            g.setColour (Ink::quiet); g.strokePath (arrow, PathStrokeType (1.5f));
        }
    }

    //-- menus
    Font getPopupMenuFont() override { return Type::ui (14); }
    int getPopupMenuBorderSize() override { return 6; }

    void drawPopupMenuBackground (Graphics& g, int w, int h) override
    {
        g.fillAll (Ink::raised); g.setColour (Ink::edge); g.drawRect (0, 0, w, h);
    }

    void getIdealPopupMenuItemSize (const String& text, bool separator, int, int& w, int& h) override
    {
        h = separator ? 9 : 28;
        w = separator ? 50 : (int) GlyphArrangement::getStringWidth (Type::ui (14), text) + 56;
    }

    void drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool separator, bool enabled, bool over, bool ticked, bool sub,
                            const String& text, const String&, const Drawable*, const Colour*) override
    {
        if (separator) { g.setColour (Ink::edge); g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1)); return; }
        auto r = area.reduced (4, 1);
        if (over && enabled) { g.setColour (Ink::edge); g.fillRoundedRectangle (r.toFloat(), 3); }
        g.setColour (enabled ? Ink::text : Ink::quiet);
        if (ticked)
        {
            Path tick; const float cx = (float) r.getX() + 13, cy = (float) r.getCentreY();
            tick.startNewSubPath (cx - 4, cy); tick.lineTo (cx - 1, cy + 3.5f); tick.lineTo (cx + 4.5f, cy - 3.5f);
            g.strokePath (tick, PathStrokeType (1.8f));
        }
        g.setFont (Type::ui (14, ticked ? 600.0f : 480.0f));
        g.drawText (text, r.withTrimmedLeft (26).withTrimmedRight (sub ? 18 : 6), Justification::centredLeft, true);
        if (sub)
        {
            Path arrow; const float x = (float) r.getRight() - 12, y = (float) r.getCentreY();
            arrow.startNewSubPath (x - 2, y - 4); arrow.lineTo (x + 2, y); arrow.lineTo (x - 2, y + 4);
            g.strokePath (arrow, PathStrokeType (1.5f));
        }
    }

    void drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name) override
    {
        g.setColour (Ink::quiet); g.setFont (Type::ui (12, 600)); g.drawText (name, area.reduced (12, 0), Justification::centredLeft, true);
    }

    //-- drop-downs in the settings window
    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box) override
    {
        auto r = Rectangle<float> ((float) w, (float) h).reduced (0.5f);
        g.setColour (box.isMouseOver (true) ? Ink::rule : Ink::raised); g.fillRoundedRectangle (r, 4);
        g.setColour (Ink::edge); g.drawRoundedRectangle (r, 4, 1);
        Path arrow; const float x = (float) w - 14, y = (float) h * 0.5f;
        arrow.startNewSubPath (x - 4, y - 2); arrow.lineTo (x, y + 2); arrow.lineTo (x + 4, y - 2);
        g.setColour (Ink::quiet); g.strokePath (arrow, PathStrokeType (1.5f));
        if (box.hasKeyboardFocus (true)) drawFocus (g, { (float) w, (float) h }, 4);
    }
    Font getComboBoxFont (ComboBox&) override { return Type::ui (13.5f); }
    void positionComboBoxText (ComboBox& box, Label& l) override { l.setBounds (4, 1, box.getWidth() - 28, box.getHeight() - 2); l.setFont (getComboBoxFont (box)); }

    //-- tooltips
    static TextLayout tipLayout (const String& text)
    {
        AttributedString s; s.setJustification (Justification::topLeft); s.append (text, Type::ui (13, 450), Ink::text);
        TextLayout l; l.createLayoutWithBalancedLineLengths (s, 300); return l;
    }
    Rectangle<int> getTooltipBounds (const String& text, Point<int> at, Rectangle<int> parent) override
    {
        const auto l = tipLayout (text); const int w = (int) std::ceil (l.getWidth()) + 22, h = (int) std::ceil (l.getHeight()) + 16;
        return Rectangle<int> (at.x > parent.getCentreX() ? at.x - w - 12 : at.x + 18, at.y > parent.getCentreY() ? at.y - h - 6 : at.y + 14, w, h).constrainedWithin (parent);
    }
    void drawTooltip (Graphics& g, const String& text, int w, int h) override
    {
        g.fillAll (Ink::raised); g.setColour (Ink::edge); g.drawRect (0, 0, w, h);
        tipLayout (text).draw (g, Rectangle<float> (11, 8, (float) w - 20, (float) h - 12));
    }

    void drawCornerResizer (Graphics& g, int w, int h, bool over, bool) override
    {
        g.setColour (over ? Ink::text : Ink::grey);
        for (int i = 1; i < 4; ++i) g.drawLine ((float) (w - 4 * i), (float) h - 2, (float) w - 2, (float) (h - 4 * i), 1);
    }
};

//==============================================================================
// Every adjustable thing in the editor is one of these, so they all behave the
// same: drag, Shift for fine, wheel, arrow keys, double-click to reset, Enter to
// type.
class Control : public Slider
{
public:
    Control (Processor& p, const char* id, const String& tip) : param (*p.state.getParameter (id))
    {
        setTitle (param.getName (64));
        setTooltip (tip);
        setTextBoxStyle (NoTextBox, false, 0, 0);
        setWantsKeyboardFocus (true); setMouseClickGrabsKeyboardFocus (false);
        setSliderSnapsToMousePosition (false);
        attachment = std::make_unique<SliderParameterAttachment> (param, *this);
        setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    }

    String valueText() { return getTextFromValue (getValue()); }

    void mouseDown (const MouseEvent& e) override { if (editor != nullptr) return; travelled = e.position; last = e.position; Slider::mouseDown (e); }
    void mouseDrag (const MouseEvent& e) override
    {
        if (editor != nullptr) return;
        travelled += (e.position - last) * (e.mods.isShiftDown() ? 0.12f : 1.0f); last = e.position;
        Slider::mouseDrag (e.withNewPosition (travelled));
    }
    void mouseEnter (const MouseEvent& e) override { Slider::mouseEnter (e); repaint(); }
    void mouseExit (const MouseEvent& e) override  { Slider::mouseExit (e); repaint(); }
    void focusGained (FocusChangeType t) override  { Slider::focusGained (t); repaint(); }
    void focusLost (FocusChangeType t) override    { Slider::focusLost (t); repaint(); }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::returnKey) { type(); return true; }
        return Slider::keyPressed (k);
    }

protected:
    // For the long lines, where the usual wheel step would leap across the display.
    static MouseWheelDetails gentle (const MouseEvent& e, MouseWheelDetails w) { const float k = e.mods.isShiftDown() ? 0.05f : 0.25f; w.deltaX *= k; w.deltaY *= k; return w; }
    virtual Rectangle<int> valueArea() { return getLocalBounds(); }
    RangedAudioParameter& param;

private:
    void type()
    {
        editor = std::make_unique<TextEditor>();
        editor->setFont (Type::num (12.5f)); editor->setJustification (Justification::centred); editor->setInputRestrictions (16, "0123456789.,-+ kKhHzZmMsSdDbBxX%");
        editor->setBounds (valueArea()); editor->setText (valueText(), false); editor->setTitle ("Type a value for " + getTitle());
        auto finish = [safe = SafePointer<Control> (this)] (bool keep)
        {
            // Deferred, because this runs inside the text box's own callback.
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->editor == nullptr) return;
                const auto text = safe->editor->getText(); safe->editor = nullptr;
                if (keep && text.containsAnyOf ("0123456789"))
                {
                    safe->param.beginChangeGesture();
                    safe->setValue (jlimit (safe->getMinimum(), safe->getMaximum(), (double) safe->param.convertFrom0to1 (safe->param.getValueForText (text))), sendNotificationSync);
                    safe->param.endChangeGesture();
                }
                safe->grabKeyboardFocus();
            });
        };
        editor->onReturnKey = [finish] { finish (true); }; editor->onEscapeKey = [finish] { finish (false); }; editor->onFocusLost = [finish] { finish (true); };
        addAndMakeVisible (*editor); editor->grabKeyboardFocus(); editor->selectAll();
    }

    std::unique_ptr<SliderParameterAttachment> attachment;
    std::unique_ptr<TextEditor> editor;
    Point<float> travelled, last;
};

//==============================================================================
class Knob final : public Control
{
public:
    Knob (Processor& p, const char* id, const String& tip, bool centred = false) : Control (p, id, tip), bipolar (centred)
    {
        setSliderStyle (RotaryHorizontalVerticalDrag);
        setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const bool hot = isMouseOverOrDragging(), focus = hasKeyboardFocus (false);
        g.setFont (Type::ui (12.5f, 550)); g.setColour (hot || focus ? Ink::text : Ink::quiet);
        g.drawText (getTitle(), r.removeFromTop (16), Justification::centred, false);
        auto value = r.removeFromBottom (18);
        g.setFont (Type::num (12.5f, 500)); g.setColour (Ink::text); g.drawText (valueText(), value, Justification::centred, false);

        const float d = jmin (r.getWidth(), r.getHeight()) - 4; const auto c = r.getCentre(); const float radius = d * 0.5f;
        const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
        const float pos = (float) valueToProportionOfLength (getValue()), angle = a0 + pos * (a1 - a0);

        // scale marks
        g.setColour (Ink::grey);
        for (int i = 0; i <= 10; ++i)
        {
            const auto a = a0 + (float) i * 0.1f * (a1 - a0);
            g.drawLine ({ c.getPointOnCircumference (radius - (i % 5 == 0 ? 4.0f : 2.5f), a), c.getPointOnCircumference (radius, a) }, 1);
        }
        // travelled part, from zero for a two-sided control
        const float from = bipolar ? a0 + (float) valueToProportionOfLength (0) * (a1 - a0) : a0;
        Path arc; arc.addCentredArc (c.x, c.y, radius - 7, radius - 7, 0, jmin (from, angle), jmax (from, angle), true);
        g.setColour (hot ? Ink::text : Ink::quiet); g.strokePath (arc, PathStrokeType (2));

        // cap: lit from above, with a machined rim
        const float cap = radius - 11; auto body = Rectangle<float> (cap * 2, cap * 2).withCentre (c);
        g.setColour (Ink::well.withAlpha (0.8f)); g.fillEllipse (body.expanded (1.5f).translated (0, 2.5f));
        g.setGradientFill ({ Colour (0xff4b4f56), c.x, body.getY(), Colour (0xff1e2023), c.x, body.getBottom(), false }); g.fillEllipse (body);
        g.setGradientFill ({ Colour (0xff33363b), c.x, body.getY(), Colour (0xff282a2e), c.x, body.getBottom(), false }); g.fillEllipse (body.reduced (1.5f));
        g.setColour (Ink::text); g.drawLine ({ c.getPointOnCircumference (cap * 0.42f, angle), c.getPointOnCircumference (cap - 2.5f, angle) }, 2.4f);
        if (focus) { g.setColour (Ink::text); g.drawEllipse (body.expanded (3), 1.5f); }
    }

private:
    Rectangle<int> valueArea() override { return getLocalBounds().removeFromBottom (20).withSizeKeepingCentre (jmin (getWidth(), 84), 20); }
    bool bipolar;
};

//==============================================================================
// A compact value: caption, number, and a bar for where it sits in its range.
class Cell final : public Control
{
public:
    Cell (Processor& p, const char* id, String captionIn, const String& tip) : Control (p, id, tip), caption (std::move (captionIn)) { setSliderStyle (LinearHorizontal); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float alpha = isEnabled() ? 1.0f : 0.45f; const bool hot = isEnabled() && isMouseOverOrDragging();
        g.setColour (hot ? Ink::rule : Ink::raised); g.fillRoundedRectangle (r, 4);
        g.setColour (Ink::ice.withAlpha (alpha));
        g.fillRect (r.reduced (4, 0).removeFromBottom (2).withWidth (jmax (1.0f, (r.getWidth() - 8) * (float) valueToProportionOfLength (getValue()))));
        g.setFont (Type::ui (12, 500)); g.setColour (Ink::quiet.withAlpha (isEnabled() ? 1.0f : 0.6f)); g.drawText (caption, r.reduced (8, 0), Justification::centredLeft, false);
        g.setFont (Type::num (12, 500)); g.setColour (Ink::text.withAlpha (isEnabled() ? 1.0f : 0.6f)); g.drawText (valueText(), r.reduced (8, 0), Justification::centredRight, false);
        if (hasKeyboardFocus (false)) drawFocus (g, getLocalBounds().toFloat(), 4);
    }

private:
    String caption;
};

//==============================================================================
// Two or three joined choices.
class Segments final : public Component
{
public:
    std::function<void (int)> onPick;

    Segments (const StringArray& names, const String& title, const StringArray& tips)
    {
        setTitle (title); setFocusContainerType (FocusContainerType::focusContainer);
        for (int i = 0; i < names.size(); ++i)
        {
            auto* b = buttons.add (new TextButton (names[i]));
            b->setTooltip (tips[i]); b->setMouseClickGrabsKeyboardFocus (false); b->setTitle (title + ": " + names[i]);
            b->onClick = [this, i] { if (onPick) onPick (i); };
            addAndMakeVisible (b);
        }
    }
    void show (int index) { for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == index, dontSendNotification); }
    void resized() override { auto r = getLocalBounds(); for (int i = 0; i < buttons.size(); ++i) buttons[i]->setBounds (r.removeFromLeft (r.getWidth() / (buttons.size() - i)).reduced (1, 0)); }

private:
    OwnedArray<TextButton> buttons;
};

//==============================================================================
// Small line icons, drawn rather than typed so they never depend on a font.
class IconButton final : public Button
{
public:
    enum Icon { undo, redo, copy, power, menu, previous, next, play, stop };
    IconButton (Icon i, const String& name, const String& tip) : Button (name), icon (i) { setTitle (name); setTooltip (tip); setMouseClickGrabsKeyboardFocus (false); }
    void setIcon (Icon i) { if (icon != i) { icon = i; repaint(); } }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat(); const bool on = getToggleState();
        if (on || ((over || down) && isEnabled())) { g.setColour (on ? Ink::amber : down ? Ink::edge : Ink::raised); g.fillRoundedRectangle (r.reduced (0.5f), 4); }
        g.setColour (on ? Ink::back : isEnabled() ? Ink::text : Ink::grey);
        const float x = r.getCentreX(), y = r.getCentreY(); Path p; const PathStrokeType line (1.6f, PathStrokeType::curved, PathStrokeType::rounded);
        switch (icon)
        {
            case undo: case redo:
            {
                const float s = icon == undo ? 1.0f : -1.0f;
                p.startNewSubPath (x - 6 * s, y - 2); p.lineTo (x + 2 * s, y - 2); p.quadraticTo (x + 7 * s, y - 2, x + 7 * s, y + 2); p.quadraticTo (x + 7 * s, y + 6, x + 2 * s, y + 6); p.lineTo (x - 2 * s, y + 6);
                p.startNewSubPath (x - 2.5f * s, y - 6); p.lineTo (x - 6.5f * s, y - 2); p.lineTo (x - 2.5f * s, y + 2); g.strokePath (p, line); break;
            }
            case copy:
                p.startNewSubPath (x - 7, y); p.lineTo (x + 6, y); p.startNewSubPath (x + 2, y - 4); p.lineTo (x + 6.5f, y); p.lineTo (x + 2, y + 4); g.strokePath (p, line); break;
            case power:
                p.addCentredArc (x, y + 0.5f, 6, 6, 0, 0.7f, MathConstants<float>::twoPi - 0.7f, true); p.startNewSubPath (x, y - 7); p.lineTo (x, y - 0.5f); g.strokePath (p, line); break;
            case menu: for (int i = -1; i <= 1; ++i) g.fillRoundedRectangle (x - 7, y + (float) i * 5 - 0.8f, 14, 1.6f, 0.8f); break;
            case previous: p.startNewSubPath (x + 2, y - 5); p.lineTo (x - 3, y); p.lineTo (x + 2, y + 5); g.strokePath (p, line); break;
            case next:     p.startNewSubPath (x - 2, y - 5); p.lineTo (x + 3, y); p.lineTo (x - 2, y + 5); g.strokePath (p, line); break;
            case play:     p.addTriangle (x - 4, y - 6, x - 4, y + 6, x + 7, y); g.fillPath (p); break;
            case stop:     g.fillRect (x - 5, y - 5, 10.0f, 10.0f); break;
        }
        if (hasKeyboardFocus (true)) drawFocus (g, r, 4);
    }

private:
    Icon icon;
};
