#include "PluginProcessor.h"
#include "PluginEditor.h"

DelGobboAnalogProcessor::DelGobboAnalogProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DelGobboAnalog", createLayout())
{
    drive  = apvts.getRawParameterValue ("drive");
    mix    = apvts.getRawParameterValue ("mix");
    output = apvts.getRawParameterValue ("output");
    mode   = apvts.getRawParameterValue ("mode");
    speed  = apvts.getRawParameterValue ("speed");
}

juce::AudioProcessorValueTreeState::ParameterLayout DelGobboAnalogProcessor::createLayout()
{
    using Float  = juce::AudioParameterFloat;
    using Choice = juce::AudioParameterChoice;
    using Range  = juce::NormalisableRange<float>;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Choice> (juce::ParameterID { "mode", 1 }, "Mode",
                                          juce::StringArray { "TAPE", "TUBE", "CONSOLE" }, 0));
    layout.add (std::make_unique<Float> (juce::ParameterID { "drive", 1 }, "Drive",
                                         Range (0.0f, 10.0f, 0.01f), 3.0f));
    layout.add (std::make_unique<Float> (juce::ParameterID { "mix", 1 }, "Mix",
                                         Range (0.0f, 100.0f, 0.1f), 100.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<Float> (juce::ParameterID { "output", 1 }, "Output",
                                         Range (-24.0f, 24.0f, 0.1f), 0.0f,
                                         juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<Choice> (juce::ParameterID { "speed", 1 }, "Tape Speed",
                                          juce::StringArray { "7.5 ips", "15 ips", "30 ips" }, 1));
    return layout;
}

void DelGobboAnalogProcessor::updateSaturator()
{
    saturator.setParameters (static_cast<dga::Mode> (juce::roundToInt (mode->load())),
                             static_cast<dga::Speed> (juce::roundToInt (speed->load())),
                             drive->load(), mix->load() / 100.0f);
}

void DelGobboAnalogProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto channels = (size_t) juce::jmax (1, getTotalNumOutputChannels());
    maxBlock = juce::jmax (1, samplesPerBlock);

    // 2 etapas = sobremuestreo 4x, FIR de fase lineal y latencia entera
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        channels, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampling->initProcessing ((size_t) maxBlock);
    setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));

    updateSaturator();
    saturator.prepare (sampleRate * 4.0, (int) channels);

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (output->load()));

    for (auto& v : vu)
        v.prepare (sampleRate);
}

void DelGobboAnalogProcessor::reset()
{
    if (oversampling != nullptr)
    {
        oversampling->reset();
        updateSaturator();
        saturator.reset();
    }
}

bool DelGobboAnalogProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == layouts.getMainInputChannelSet();
}

void DelGobboAnalogProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels(), getTotalNumOutputChannels());

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (oversampling == nullptr || numChannels == 0 || numSamples == 0)
        return;

    updateSaturator();
    juce::dsp::AudioBlock<float> full (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);

    // Algunos hosts mandan bloques mayores que lo anunciado: se procesa en trozos
    for (int offset = 0; offset < numSamples; offset += maxBlock)
    {
        auto block = full.getSubBlock ((size_t) offset, (size_t) juce::jmin (maxBlock, numSamples - offset));
        auto up = oversampling->processSamplesUp (block);

        float* pointers[2] = {};
        for (int ch = 0; ch < numChannels; ++ch)
            pointers[ch] = up.getChannelPointer ((size_t) ch);

        // El mix seco/humedo ocurre aqui dentro, asi ambos quedan alineados en fase
        saturator.process (pointers, numChannels, (int) up.getNumSamples());
        oversampling->processSamplesDown (block);
    }

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (output->load()));

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = outputGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            data[i] *= gain;
            vu[ch].push (data[i]);
        }
    }

    double level = vu[0].vu();
    if (numChannels > 1)
        level = juce::jmax (level, vu[1].vu());

    vuLevel.store ((float) level);
    blockCounter.fetch_add (1);
}

juce::AudioProcessorEditor* DelGobboAnalogProcessor::createEditor()
{
    return new DelGobboAnalogEditor (*this);
}

void DelGobboAnalogProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DelGobboAnalogProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DelGobboAnalogProcessor();
}
