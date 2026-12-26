#include "PluginProcessor.h"
#include "PluginEditor.h"

TangerineDSProcessor::TangerineDSProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    distParam  = apvts.getRawParameterValue ("dist");
    toneParam  = apvts.getRawParameterValue ("tone");
    levelParam = apvts.getRawParameterValue ("level");
    onParam    = apvts.getRawParameterValue ("on");
}

juce::AudioProcessorValueTreeState::ParameterLayout TangerineDSProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return String (v, 1); }));
    };

    layout.add (knob ("level", "Level", 5.0f));
    layout.add (knob ("tone",  "Tone",  5.0f));
    layout.add (knob ("dist",  "Dist",  5.0f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "on", 1 }, "On", true));
    return layout;
}

bool TangerineDSProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void TangerineDSProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto numCh = (size_t) juce::jmax (1, getTotalNumOutputChannels());

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        numCh, kOversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing ((size_t) samplesPerBlock);
    setLatencySamples ((int) std::round (oversampling->getLatencyInSamples()));

    const double osRate = sampleRate * (double) oversampling->getOversamplingFactor();
    for (auto& m : models)
    {
        m.setDist (distParam->load() / 10.0);
        m.setTone (toneParam->load() / 10.0);
        m.setLevel (levelParam->load() / 10.0);
        m.prepare (osRate);
    }

    dryBuffer.setSize ((int) numCh, samplesPerBlock);
    wetMix.reset (sampleRate, 0.02);
    wetMix.setCurrentAndTargetValue (onParam->load() > 0.5f ? 1.0f : 0.0f);
}

void TangerineDSProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), (int) models.size());
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    wetMix.setTargetValue (onParam->load() > 0.5f ? 1.0f : 0.0f);

    // Fully bypassed and settled: pass the signal straight through.
    if (! wetMix.isSmoothing() && wetMix.getTargetValue() == 0.0f)
        return;

    if (dryBuffer.getNumSamples() < numSamples)
        dryBuffer.setSize (dryBuffer.getNumChannels(), numSamples, false, false, true);
    for (int ch = 0; ch < numCh; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    for (auto& m : models)
    {
        m.setDist (distParam->load() / 10.0);
        m.setTone (toneParam->load() / 10.0);
        m.setLevel (levelParam->load() / 10.0);
    }

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh,
                                        (size_t) numSamples);
    auto osBlock = oversampling->processSamplesUp (block);
    for (int ch = 0; ch < numCh; ++ch)
        models[(size_t) ch].process (osBlock.getChannelPointer ((size_t) ch),
                                     (int) osBlock.getNumSamples());
    oversampling->processSamplesDown (block);

    // Footswitch crossfade between processed and dry signal.
    if (wetMix.isSmoothing() || wetMix.getCurrentValue() < 1.0f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float w = wetMix.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
            {
                auto* d = buffer.getWritePointer (ch);
                d[i] = w * d[i] + (1.0f - w) * dryBuffer.getSample (ch, i);
            }
        }
    }
}

juce::AudioProcessorEditor* TangerineDSProcessor::createEditor()
{
    return new TangerineDSEditor (*this);
}

void TangerineDSProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TangerineDSProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TangerineDSProcessor();
}
