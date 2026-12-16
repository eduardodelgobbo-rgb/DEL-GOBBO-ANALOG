#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"
#include "VuMeter.h"

class DelGobboAnalogEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit DelGobboAnalogEditor (DelGobboAnalogProcessor&);
    ~DelGobboAnalogEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void setupKnob (juce::Slider&, const juce::String& parameterId, std::unique_ptr<SliderAttachment>&);
    void setupChoice (juce::OwnedArray<juce::TextButton>&, std::unique_ptr<juce::ParameterAttachment>&,
                      const juce::String& parameterId, const juce::StringArray& names, int radioGroup);
    void updateSpeedEnabled();
    void renderBackground();

    DelGobboAnalogProcessor& dgProcessor;
    dga::GoldLookAndFeel lookAndFeel;   // debe declararse antes que los controles

    VuMeter meter;
    juce::Slider driveKnob, mixKnob, outputKnob;
    std::unique_ptr<SliderAttachment> driveAttachment, mixAttachment, outputAttachment;
    juce::OwnedArray<juce::TextButton> modeButtons, speedButtons;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment, speedAttachment;

    juce::Image background;
    unsigned int lastBlock = 0;
    int idleTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DelGobboAnalogEditor)
};
