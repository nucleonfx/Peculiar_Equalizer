#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace plug;

static double readTyped (const juce::String& text)
{
    const double v = text.getDoubleValue();
    return text.containsIgnoreCase ("k") ? v * 1000.0 : v;
}

juce::AudioProcessorValueTreeState::ParameterLayout PlugProcessor::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : kParams)
    {
        const juce::ParameterID id{ d.id, d.since };
        if (d.kind == Kind::Bool)
            layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5));
        else
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, d.name, juce::NormalisableRange<float> ((float)d.lo, (float)d.hi), (float)d.def,
                juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([i = d.index] (float v, int)
                                                  { return juce::String (valueText (i, v)); })
                    .withValueFromStringFunction ([i = d.index] (const juce::String& s)
                                                  { return (float)positionFor (i, readTyped (s)); })));
    }
    return layout;
}

PlugProcessor::PlugProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "State", makeLayout())
{
    for (const auto& d : kParams)
    {
        params[(size_t)d.index] = apvts.getParameter (d.id);
        raw[(size_t)d.index] = apvts.getRawParameterValue (d.id);
    }
}

ParamValues PlugProcessor::currentParams() const
{
    ParamValues v;
    for (int i = 0; i < kNumParams; ++i)
        v.v[i] = (double)raw[(size_t)i]->load();
    return v;
}

// What comes in goes out the same way: mono to mono, or stereo to stereo
bool PlugProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in == layouts.getMainOutputChannelSet() &&
           (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void PlugProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (currentParams());
    engine.prepare (sampleRate);
}

void PlugProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    engine.setParams (currentParams());
    engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

void PlugProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PlugProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PlugProcessor::createEditor()
{
    return new PlugEditor (*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PlugProcessor();
}
