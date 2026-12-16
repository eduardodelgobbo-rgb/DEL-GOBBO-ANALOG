#pragma once
#include "LookAndFeel.h"
#include "SaturationDSP.h"

// VU analogico de -20 a +3
class VuMeter : public juce::Component
{
public:
    void setLevel (float vu)
    {
        const float target = (float) dga::vuToPosition (vu);
        if (std::abs (target - position) > 0.0005f)
        {
            position = target;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // Marco metalico y cara color crema retroiluminada
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffbdbdbd), 0.0f, 0.0f,
                                                 juce::Colour (0xff303030), 0.0f, bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, 8.0f);

        const auto face = bounds.reduced (7.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff3cf), face.getCentreX(), face.getBottom(),
                                                 juce::Colour (0xffd9c48f), face.getX(), face.getY(), true));
        g.fillRoundedRectangle (face, 4.0f);

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (face.toNearestInt());

        const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.15f);
        const float radius = face.getHeight() * 0.86f;
        auto angleFor = [] (float pos) { return juce::degreesToRadians (-47.0f + 94.0f * pos); };

        const float zero = angleFor ((float) dga::vuToPosition (0.0));
        juce::Path black, red;
        black.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (0.0f), zero, true);
        red.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, zero, angleFor (1.0f), true);
        g.setColour (juce::Colour (0xff1c1712));
        g.strokePath (black, juce::PathStrokeType (2.0f));
        g.setColour (juce::Colour (0xffb3261e));
        g.strokePath (red, juce::PathStrokeType (6.0f));

        g.setFont (dga::serif (12.0f));
        for (int mark : { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 })
        {
            const float a = angleFor ((float) dga::vuToPosition (mark));
            g.setColour (juce::Colour (mark > 0 ? 0xffb3261e : 0xff1c1712));
            g.drawLine ({ pivot.getPointOnCircumference (radius, a),
                          pivot.getPointOnCircumference (radius + 9.0f, a) }, 1.5f);

            const auto p = pivot.getPointOnCircumference (radius + 19.0f, a);
            const auto text = mark > 0 ? "+" + juce::String (mark) : juce::String (mark);
            g.drawText (text, juce::Rectangle<float> (28.0f, 14.0f).withCentre (p),
                        juce::Justification::centred, false);
        }

        g.setColour (juce::Colour (0xff1c1712));
        g.setFont (dga::serif (24.0f));
        g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.48f).withHeight (28.0f),
                    juce::Justification::centred);

        g.setColour (juce::Colour (0xff101010));
        g.drawLine ({ pivot, pivot.getPointOnCircumference (radius + 7.0f, angleFor (position)) }, 2.0f);
        g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (pivot));
    }

private:
    float position = 0.0f;
};
