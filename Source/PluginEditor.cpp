#include "PluginEditor.h"

namespace
{
constexpr int editorWidth = 720, editorHeight = 500, woodWidth = 34;

// Tabla de madera generada por codigo (vetas horizontales)
void drawWood (juce::Graphics& g, juce::Rectangle<int> area, bool vertical, juce::Random& random)
{
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);
    g.setColour (juce::Colour (0xff5a2f14));
    g.fillRect (area);

    const int across = vertical ? area.getWidth() : area.getHeight();
    const int along  = vertical ? area.getHeight() : area.getWidth();

    for (int i = 0; i < 70; ++i)
    {
        const float offset = random.nextFloat() * (float) across;
        const float wobble = 1.0f + random.nextFloat() * 3.0f;
        const float phase = random.nextFloat() * 6.28f;
        juce::Path grain;

        for (int t = 0; t <= along + 12; t += 12)
        {
            const float o = offset + wobble * std::sin ((float) t * 0.018f + phase);
            const float x = (float) area.getX() + (vertical ? o : (float) t);
            const float y = (float) area.getY() + (vertical ? (float) t : o);
            if (t == 0) grain.startNewSubPath (x, y);
            else        grain.lineTo (x, y);
        }

        g.setColour (juce::Colour (random.nextBool() ? 0xff2a1206 : 0xff8f5526)
                         .withAlpha (0.2f + random.nextFloat() * 0.45f));
        g.strokePath (grain, juce::PathStrokeType (0.5f + random.nextFloat() * 1.8f));
    }
}
} // namespace

DelGobboAnalogEditor::DelGobboAnalogEditor (DelGobboAnalogProcessor& p)
    : AudioProcessorEditor (p), dgProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (meter);

    setupKnob (driveKnob, "drive", driveAttachment);
    setupKnob (mixKnob, "mix", mixAttachment);
    setupKnob (outputKnob, "output", outputAttachment);

    driveKnob.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
    mixKnob.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " % wet"; };
    outputKnob.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };
    for (auto* knob : { &driveKnob, &mixKnob, &outputKnob })
        knob->updateText();

    setupChoice (modeButtons, modeAttachment, "mode", { "TAPE", "TUBE", "CONSOLE" }, 1001);
    setupChoice (speedButtons, speedAttachment, "speed", { "7.5", "15", "30" }, 1002);

    setSize (editorWidth, editorHeight);
    updateSpeedEnabled();
    startTimerHz (30);
}

DelGobboAnalogEditor::~DelGobboAnalogEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DelGobboAnalogEditor::setupKnob (juce::Slider& knob, const juce::String& id,
                                      std::unique_ptr<SliderAttachment>& attachment)
{
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 96, 22);
    addAndMakeVisible (knob);
    attachment = std::make_unique<SliderAttachment> (dgProcessor.apvts, id, knob);

    if (auto* parameter = dgProcessor.apvts.getParameter (id))
        knob.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
}

void DelGobboAnalogEditor::setupChoice (juce::OwnedArray<juce::TextButton>& buttons,
                                        std::unique_ptr<juce::ParameterAttachment>& attachment,
                                        const juce::String& id, const juce::StringArray& names, int radioGroup)
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i]));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (radioGroup);
        addAndMakeVisible (b);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (
        *dgProcessor.apvts.getParameter (id),
        [this, &buttons] (float value)
        {
            const int index = juce::roundToInt (value);
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setToggleState (i == index, juce::dontSendNotification);
            updateSpeedEnabled();
        });

    for (int i = 0; i < buttons.size(); ++i)
    {
        auto* b = buttons[i];
        auto* a = attachment.get();
        b->onClick = [b, a, i]
        {
            if (b->getToggleState())
                a->setValueAsCompleteGesture ((float) i);
        };
    }

    attachment->sendInitialUpdate();
}

void DelGobboAnalogEditor::updateSpeedEnabled()
{
    const bool tape = ! modeButtons.isEmpty() && modeButtons[0]->getToggleState();
    for (auto* b : speedButtons)
        b->setEnabled (tape);
    repaint();
}

void DelGobboAnalogEditor::timerCallback()
{
    // Si el host deja de procesar audio, la aguja vuelve al reposo
    const auto block = dgProcessor.blockCounter.load();
    idleTicks = block == lastBlock ? idleTicks + 1 : 0;
    lastBlock = block;
    meter.setLevel (idleTicks > 6 ? -60.0f : dgProcessor.vuLevel.load());
}

void DelGobboAnalogEditor::renderBackground()
{
    constexpr int scale = 2;
    background = juce::Image (juce::Image::RGB, editorWidth * scale, editorHeight * scale, true);
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale ((float) scale));
    juce::Random random (1234);

    // Panel negro texturado
    g.fillAll (juce::Colour (0xff111111));
    for (int i = 0; i < 26000; ++i)
    {
        g.setColour (random.nextBool() ? juce::Colour (0x14ffffff) : juce::Colour (0x66000000));
        g.fillEllipse (random.nextFloat() * editorWidth, random.nextFloat() * editorHeight, 1.6f, 1.6f);
    }

    // Marco de madera
    auto area = juce::Rectangle<int> (editorWidth, editorHeight);
    drawWood (g, area.removeFromTop (woodWidth), false, random);
    drawWood (g, area.removeFromBottom (woodWidth), false, random);
    drawWood (g, area.removeFromLeft (woodWidth), true, random);
    drawWood (g, area.removeFromRight (woodWidth), true, random);

    g.setColour (juce::Colour (0xcc000000));
    g.drawRect (area, 3);
    g.setColour (dga::goldDim);
    g.drawRect (area.reduced (4), 1);
}

void DelGobboAnalogEditor::paint (juce::Graphics& g)
{
    if (background.isNull())
        renderBackground();

    g.drawImage (background, getLocalBounds().toFloat());

    g.setColour (dga::gold);
    g.setFont (dga::serif (34.0f));
    g.drawText ("DEL GOBBO ANALOG", 0, 46, getWidth(), 38, juce::Justification::centred);
    g.setColour (dga::goldDim);
    g.setFont (dga::serif (12.0f, false));
    g.drawText ("ANALOG SATURATOR  v1.0", 0, 82, getWidth(), 16, juce::Justification::centred);

    g.setColour (dga::gold);
    g.setFont (dga::serif (17.0f));
    g.drawText ("DRIVE",  90,  272, 160, 20, juce::Justification::centred);
    g.drawText ("MIX",    280, 272, 160, 20, juce::Justification::centred);
    g.drawText ("OUTPUT", 470, 272, 160, 20, juce::Justification::centred);

    g.setFont (dga::serif (12.0f));
    g.drawText ("MODE", 68, 416, 270, 16, juce::Justification::centred);
    const bool tape = ! speedButtons.isEmpty() && speedButtons[0]->isEnabled();
    g.setColour (dga::gold.withAlpha (tape ? 1.0f : 0.35f));
    g.drawText ("TAPE SPEED (ips)", 422, 416, 230, 16, juce::Justification::centred);
}

void DelGobboAnalogEditor::resized()
{
    meter.setBounds (220, 102, 280, 160);

    driveKnob.setBounds  (90,  292, 160, 116);
    mixKnob.setBounds    (280, 292, 160, 116);
    outputKnob.setBounds (470, 292, 160, 116);

    for (int i = 0; i < modeButtons.size(); ++i)
        modeButtons[i]->setBounds (68 + i * 92, 434, 86, 26);

    for (int i = 0; i < speedButtons.size(); ++i)
        speedButtons[i]->setBounds (422 + i * 78, 434, 74, 26);
}
