#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dga
{
const juce::Colour gold      { 0xffd4af37 };
const juce::Colour goldLight { 0xfff3dc8a };
const juce::Colour goldDim   { 0xff8c7430 };

inline juce::Font serif (float height, bool bold = true)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

class GoldLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GoldLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, goldLight);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0x99000000));
        setColour (juce::TextEditor::textColourId, goldLight);
        setColour (juce::Label::textWhenEditingColourId, goldLight);
    }

    juce::Font getLabelFont (juce::Label&) override { return serif (15.0f); }

    // Perilla metalica
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
        const auto c = area.getCentre();
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 10.0f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        auto circle = [c] (float radius) { return juce::Rectangle<float> (radius * 2, radius * 2).withCentre (c); };

        // Marcas de escala
        g.setColour (goldDim);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            g.drawLine ({ c.getPointOnCircumference (r + 3.0f, a), c.getPointOnCircumference (r + 8.0f, a) }, 1.3f);
        }

        // Sombra
        g.setColour (juce::Colour (0xaa000000));
        g.fillEllipse (circle (r).translated (0.0f, 5.0f));

        // Borde exterior
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d9d9), c.x - r, c.y - r,
                                                 juce::Colour (0xff2b2b2b), c.x + r, c.y + r, false));
        g.fillEllipse (circle (r));

        // Estriado del borde (gira con la perilla)
        g.setColour (juce::Colour (0x70000000));
        for (int i = 0; i < 48; ++i)
        {
            const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 48.0f;
            g.drawLine ({ c.getPointOnCircumference (r * 0.86f, a), c.getPointOnCircumference (r, a) }, 1.5f);
        }

        // Tapa de aluminio cepillado
        const float cap = r * 0.80f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeeeeee), c.x - cap * 0.5f, c.y - cap,
                                                 juce::Colour (0xff6a6a6a), c.x + cap * 0.5f, c.y + cap, false));
        g.fillEllipse (circle (cap));

        for (float rr = 3.0f; rr < cap - 1.0f; rr += 2.5f)
        {
            g.setColour (juce::Colour ((int) (rr / 2.5f) % 2 == 0 ? 0x22ffffff : 0x18000000));
            g.drawEllipse (circle (rr), 0.8f);
        }

        // Indicador
        g.setColour (juce::Colour (0xff141414));
        g.drawLine ({ c.getPointOnCircumference (cap * 0.35f, angle),
                      c.getPointOnCircumference (cap * 0.94f, angle) }, 3.5f);
    }

    // Botones de modo y velocidad
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const float alpha = b.isEnabled() ? 1.0f : 0.3f;

        auto top = juce::Colour (on ? 0xffe8cc6a : 0xff333333);
        auto bottom = juce::Colour (on ? 0xff9a7b22 : 0xff161616);
        if (highlighted || down)
        {
            top = top.brighter (0.12f);
            bottom = bottom.brighter (0.12f);
        }

        g.setGradientFill (juce::ColourGradient (top.withMultipliedAlpha (alpha), 0.0f, area.getY(),
                                                 bottom.withMultipliedAlpha (alpha), 0.0f, area.getBottom(), false));
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (goldDim.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (area, 4.0f, 1.2f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (serif (15.0f));
        g.setColour ((b.getToggleState() ? juce::Colour (0xff1a1204) : gold)
                         .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.35f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};
} // namespace dga
