#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace og
{
inline juce::Font makeFont (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

namespace col
{
    const juce::Colour ledAmber { 0xffffb020 }, ledRed { 0xffff2a1e }, ledGreen { 0xff35e05a };
    const juce::Colour white    { 0xfff2f2f2 }, orange { 0xffff9a1a }, red { 0xffe8282a };
    const juce::Colour darkBtn  { 0xff2a2a2d }, metal { 0xffbdbdc2 };
}

//==============================================================================
class OGLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OGLookAndFeel()
    {
        setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe6e6e6));
        setColour (juce::TextButton::textColourOnId,  juce::Colours::white);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1c1f));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe6e6e6));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffb02024));
    }

    // Perilla estriada de carbón con escala de 11 marcas alrededor
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const auto c = b.getCentre();
        const float half = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float R = half * 0.58f;
        const float angle = a0 + pos * (a1 - a0);

        auto pt = [&] (float a, float r) { return juce::Point<float> (c.x + std::sin (a) * r, c.y - std::cos (a) * r); };

        // escala
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        for (int i = 0; i < 11; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 10.0f;
            g.drawLine ({ pt (a, R * 1.20f), pt (a, R * (i % 5 == 0 ? 1.42f : 1.34f)) }, i % 5 == 0 ? 1.4f : 1.0f);
        }

        // sombra
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - R, c.y - R + R * 0.10f, R * 2, R * 2);

        // cuerpo estriado
        juce::Path body;
        const int teeth = 28;
        for (int i = 0; i < teeth * 2; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) (teeth * 2);
            const auto p = pt (a, (i % 2 == 0) ? R : R * 0.935f);
            if (i == 0) body.startNewSubPath (p); else body.lineTo (p);
        }
        body.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4b4b4e), c.x - R, c.y - R,
                                                 juce::Colour (0xff0d0d0f), c.x + R, c.y + R, false));
        g.fillPath (body);
        g.setColour (juce::Colours::black);
        g.strokePath (body, juce::PathStrokeType (0.8f));

        // tapa superior
        const float r2 = R * 0.74f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3d), c.x - r2, c.y - r2,
                                                 juce::Colour (0xff141416), c.x + r2, c.y + r2, false));
        g.fillEllipse (c.x - r2, c.y - r2, r2 * 2, r2 * 2);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - r2, c.y - r2, r2 * 2, r2 * 2, 0.8f);

        // indicador
        g.setColour (s.findColour (juce::Slider::thumbColourId));
        g.drawLine ({ pt (angle, R * 0.30f), pt (angle, R * 0.86f) }, juce::jmax (1.6f, R * 0.12f));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return makeFont (7.0f); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool lit = b.getToggleState() && b.getComponentID() != "track";
        auto top = lit ? juce::Colour (0xffd8262a) : juce::Colour (0xff3c3c40);
        auto bot = lit ? juce::Colour (0xff7a1012) : juce::Colour (0xff1c1c1f);
        if (down) std::swap (top, bot);
        if (over) { top = top.brighter (0.12f); }
        g.setGradientFill (juce::ColourGradient (top, 0, r.getY(), bot, 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.5f);
        g.setColour (lit ? juce::Colour (0xffff7a70) : juce::Colour (0xff6a6a70));
        g.drawRoundedRectangle (r, 3.5f, 1.0f);
    }
};

//==============================================================================
/** Perilla: arrastre vertical, rueda, doble clic = reset, Shift = ajuste fino. */
class Knob : public juce::Slider
{
public:
    explicit Knob (juce::Colour indicator)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setColour (juce::Slider::thumbColourId, indicator);
        setScrollWheelEnabled (true);
        setMouseDragSensitivity (250);
        setPopupDisplayEnabled (true, true, nullptr);
    }
    void mouseDown (const juce::MouseEvent& e) override { setMouseDragSensitivity (e.mods.isShiftDown() ? 1600 : 250); juce::Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setMouseDragSensitivity (e.mods.isShiftDown() ? 1600 : 250); juce::Slider::mouseDrag (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        auto d = w;
        if (e.mods.isShiftDown()) d.deltaY *= 0.2f;
        juce::Slider::mouseWheelMove (e, d);
    }
};

//==============================================================================
/** LED redondo con halo. */
class Led : public juce::Component
{
public:
    explicit Led (juce::Colour c) : colour (c) { setInterceptsMouseClicks (false, false); }
    void setOn (bool b) { if (b != on) { on = b; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const auto c = r.getCentre();
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.55f), c.x, c.y, colour.withAlpha (0.0f), c.x, c.y - (float) getHeight() * 0.5f, true));
            g.fillEllipse (getLocalBounds().toFloat());
        }
        g.setColour (juce::Colours::black);
        g.fillEllipse (r.expanded (0.8f));
        g.setGradientFill (juce::ColourGradient (on ? colour.brighter (0.6f) : colour.darker (2.4f), c.x - 1, c.y - 1,
                                                 on ? colour.darker (0.3f)   : colour.darker (3.4f), c.x + r.getWidth() * 0.5f, c.y + r.getWidth() * 0.5f, true));
        g.fillEllipse (r);
    }
private:
    juce::Colour colour; bool on = false;
};

//==============================================================================
/** Medidor de 10 LEDs (verdes / ámbar / rojos). */
class LevelMeter : public juce::Component
{
public:
    void setLevel (float lin) { const float v = lin; if (std::abs (v - level) > 1.0e-4f) { level = v; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        static const float thr[10] = { -50, -40, -30, -24, -18, -12, -8, -4, -1.5f, 0 };
        const float db = juce::Decibels::gainToDecibels (level, -100.0f);
        const float w = (float) getWidth() / 10.0f;
        g.setColour (juce::Colour (0xff050505));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 1.5f);
        for (int i = 0; i < 10; ++i)
        {
            const auto base = i < 6 ? col::ledGreen : (i < 8 ? col::ledAmber : col::ledRed);
            g.setColour (db >= thr[i] ? base : base.darker (3.2f));
            g.fillRect (juce::Rectangle<float> (1.0f + (float) i * w, 1.5f, w - 1.6f, (float) getHeight() - 3.0f));
        }
    }
private:
    float level = 0.0f;
};

//==============================================================================
/** Interruptor vertical metálico con N posiciones y etiquetas, ligado a un parámetro. */
class ChoiceSwitch : public juce::Component
{
public:
    struct Item { juce::String label; float value; };

    ChoiceSwitch (juce::RangedAudioParameter& p, std::vector<Item> its, float pitchPx, float labelWidthPx)
        : items (std::move (its)), pitch (pitchPx), labelW (labelWidthPx),
          attachment (p, [this] (float v) { setFromValue (v); })
    {
        attachment.sendInitialUpdate();
    }

    juce::Rectangle<int> getIdealBounds (float centreX, float firstItemY) const
    {
        return { juce::roundToInt (centreX - 9.0f), juce::roundToInt (firstItemY - 9.0f),
                 juce::roundToInt (22.0f + labelW), juce::roundToInt (18.0f + (float) (items.size() - 1) * pitch) };
    }

    void paint (juce::Graphics& g) override
    {
        const float n = (float) items.size();
        const float slotH = (n - 1) * pitch + 13.0f;
        auto slot = juce::Rectangle<float> (9.0f - 5.5f, 9.0f - 6.5f, 11.0f, slotH);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050505), slot.getX(), 0, juce::Colour (0xff2e2e32), slot.getRight(), 0, false));
        g.fillRoundedRectangle (slot, 5.5f);
        g.setColour (juce::Colour (0xff77777c));
        g.drawRoundedRectangle (slot, 5.5f, 0.7f);

        const float ly = 9.0f + (float) current * pitch;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (9.0f - 4.6f, ly - 3.6f, 9.2f, 9.2f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 9.0f - 2, ly - 3, juce::Colour (0xff7c7c82), 9.0f + 4, ly + 4, true));
        g.fillEllipse (9.0f - 4.2f, ly - 4.2f, 8.4f, 8.4f);

        g.setFont (makeFont (7.0f, false));
        for (int i = 0; i < (int) items.size(); ++i)
        {
            g.setColour (i == current ? juce::Colours::white : juce::Colours::white.withAlpha (0.72f));
            g.drawText (items[(size_t) i].label, juce::Rectangle<float> (16.0f, 9.0f + (float) i * pitch - 6.0f, labelW + 4.0f, 12.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { pick (e); }
    void mouseDrag (const juce::MouseEvent& e) override { pick (e); }

private:
    void pick (const juce::MouseEvent& e)
    {
        const int idx = juce::jlimit (0, (int) items.size() - 1, juce::roundToInt ((e.position.y - 9.0f) / pitch));
        if (idx != current) attachment.setValueAsCompleteGesture (items[(size_t) idx].value);
    }
    void setFromValue (float v)
    {
        for (size_t i = 0; i < items.size(); ++i)
            if (std::abs (items[i].value - v) < 0.5f) { current = (int) i; break; }
        repaint();
    }

    std::vector<Item> items; float pitch, labelW; int current = 0;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** Interruptor horizontal (píldora) con LED en la palanca y etiqueta, ligado a un parámetro booleano. */
class MiniToggle : public juce::Component
{
public:
    MiniToggle (juce::RangedAudioParameter& p, juce::String text, juce::Colour led = col::ledRed)
        : label (std::move (text)), ledColour (led), attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
    {
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto pill = juce::Rectangle<float> (1.0f, (float) getHeight() * 0.5f - 5.0f, 22.0f, 10.0f);
        g.setColour (juce::Colour (0xff0a0a0a));
        g.fillRoundedRectangle (pill, 5.0f);
        g.setColour (juce::Colour (0xff808086));
        g.drawRoundedRectangle (pill, 5.0f, 0.8f);
        const float kx = on ? pill.getRight() - 5.5f : pill.getX() + 5.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, kx - 2, pill.getY(), juce::Colour (0xff808086), kx + 3, pill.getBottom(), true));
        g.fillEllipse (kx - 4.0f, pill.getCentreY() - 4.0f, 8.0f, 8.0f);
        if (on) { g.setColour (ledColour); g.fillEllipse (kx - 1.4f, pill.getCentreY() - 1.4f, 2.8f, 2.8f); }

        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (makeFont (7.4f));
        g.drawText (label, getLocalBounds().withTrimmedLeft (28), juce::Justification::centredLeft, false);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked()) attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    }
private:
    juce::String label; juce::Colour ledColour; bool on = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** Pantalla del selector de presets; al hacer clic abre el menú desplegable. */
class PresetDisplay : public juce::Component
{
public:
    std::function<void()> onClick;
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0b0c), 0, 0, juce::Colour (0xff202023), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff4a4a4f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (juce::Colour (0xffd8d8dc));
        g.setFont (makeFont (10.5f, false));
        g.drawText ("PRESET: " + text.toUpperCase(), getLocalBounds().withTrimmedLeft (9).withTrimmedRight (20), juce::Justification::centredLeft, true);
        // flecha desplegable
        juce::Path tri; const float cx = (float) getWidth() - 12.0f, cy = (float) getHeight() * 0.5f;
        tri.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 2.5f);
        g.setColour (juce::Colour (0xff9a9aa0)); g.fillPath (tri);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    juce::MouseCursor getMouseCursor() override { return juce::MouseCursor::PointingHandCursor; }
private:
    juce::String text;
};
} // namespace og
