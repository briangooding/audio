#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String percentText (float value, int)
    {
        return juce::String (juce::roundToInt (value)) + "%";
    }

    juce::String msText (float value, int)
    {
        if (value >= 1000.0f)
            return juce::String (value / 1000.0f, 2) + " s";

        return juce::String (juce::roundToInt (value)) + " ms";
    }

    juce::String dbText (float value, int)
    {
        return juce::String (value, 1) + " dB";
    }

    float parseNumber (const juce::String& text)
    {
        return text.retainCharacters ("0123456789.-").getFloatValue();
    }

    float parseMs (const juce::String& text)
    {
        const auto number = parseNumber (text);
        const auto t = text.trim().toLowerCase();
        return (t.endsWith (" s") || (t.endsWith ("s") && ! t.endsWith ("ms"))) ? number * 1000.0f : number;
    }

    juce::NormalisableRange<float> skewedRange (float start, float end, float centre)
    {
        juce::NormalisableRange<float> range (start, end);
        range.setSkewForCentre (centre);
        return range;
    }
}

InfiniteBowProcessor::InfiniteBowProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, PluginConfig::stateType, createLayout())
{
    placement   = apvts.getRawParameterValue ("placement");
    intensity   = apvts.getRawParameterValue ("intensity");
    swell       = apvts.getRawParameterValue ("swell");
    harmonic    = apvts.getRawParameterValue ("harmonic");
    glide       = apvts.getRawParameterValue ("glide");
    sensitivity = apvts.getRawParameterValue ("sensitivity");
    release     = apvts.getRawParameterValue ("release");
    output      = apvts.getRawParameterValue ("output");
    mix         = apvts.getRawParameterValue ("mix");
    strings     = apvts.getRawParameterValue ("strings");
}

juce::AudioProcessorValueTreeState::ParameterLayout InfiniteBowProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    using Attributes = juce::AudioParameterFloatAttributes;

    const auto percent = Attributes().withStringFromValueFunction (percentText).withValueFromStringFunction (parseNumber);
    const auto ms = Attributes().withStringFromValueFunction (msText).withValueFromStringFunction (parseMs);
    const auto db = Attributes().withStringFromValueFunction (dbText).withValueFromStringFunction (parseNumber);

    // Placement reads as a position on the string rather than a bare number.
    const auto placementText = Attributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            const int p = juce::roundToInt (v);
            if (p <= 0)   return juce::String ("Bridge");
            if (p >= 100) return juce::String ("Neck");
            return juce::String (p) + "%";
        })
        .withValueFromStringFunction ([] (const juce::String& t)
        {
            if (t.containsIgnoreCase ("bridge")) return 0.0f;
            if (t.containsIgnoreCase ("neck"))   return 100.0f;
            return parseNumber (t);
        });

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Float> (juce::ParameterID { "placement", 1 }, "Placement",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 65.0f, placementText));
    layout.add (std::make_unique<Float> (juce::ParameterID { "intensity", 1 }, "Intensity",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f, percent));
    layout.add (std::make_unique<Float> (juce::ParameterID { "swell", 1 }, "Swell",
                                         skewedRange (10.0f, 3000.0f, 300.0f), 300.0f, ms));
    layout.add (std::make_unique<Float> (juce::ParameterID { "harmonic", 1 }, "Harmonic",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, percent));
    layout.add (std::make_unique<Float> (juce::ParameterID { "glide", 1 }, "Glide",
                                         skewedRange (0.0f, 500.0f, 60.0f), 30.0f, ms));
    layout.add (std::make_unique<Float> (juce::ParameterID { "sensitivity", 1 }, "Sensitivity",
                                         juce::NormalisableRange<float> (-70.0f, -20.0f, 0.1f), -50.0f, db));
    layout.add (std::make_unique<Float> (juce::ParameterID { "release", 1 }, "Release",
                                         skewedRange (20.0f, 5000.0f, 600.0f), 600.0f, ms));
    layout.add (std::make_unique<Float> (juce::ParameterID { "output", 1 }, "Output",
                                         juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<Float> (juce::ParameterID { "mix", 1 }, "Wet/Dry",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 85.0f, percent));

    // Steel strings take a magnetic bow; nylon strings need an acoustic driver instead.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "strings", 1 }, "Strings",
                                                              juce::StringArray { "Steel", "Nylon" }, 0));
    return layout;
}

bool InfiniteBowProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    // Mono in to stereo out is allowed: a guitar track into a stereo effect slot.
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

BowSettings InfiniteBowProcessor::readSettings() const noexcept
{
    BowSettings s;
    s.placement = placement->load() * 0.01f;
    s.intensity = intensity->load() * 0.01f;
    s.swellMs = swell->load();
    s.harmonic = harmonic->load() * 0.01f;
    s.glideMs = glide->load();
    s.sensitivityDb = sensitivity->load();
    s.releaseMs = release->load();
    s.nylon = strings->load() > 0.5f;
    s.sound = soundVersion.load();
    return s;
}

void InfiniteBowProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, samplesPerBlock);
    wetBuffer.setSize (1, samplesPerBlock, false, false, true);

    const float m = mix->load() * 0.01f;
    for (auto* v : { &wetGain, &dryGain, &outputGain })
        v->reset (sampleRate, 0.03);

    wetGain.setCurrentAndTargetValue (m);
    dryGain.setCurrentAndTargetValue (1.0f - m);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (output->load()));
}

void InfiniteBowProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int inputs = getTotalNumInputChannels();
    const int outputs = getTotalNumOutputChannels();

    if (numSamples == 0)
        return;

    // Mono input into a stereo output: copy it across so the dry signal is on both sides.
    for (int c = inputs; c < outputs; ++c)
        buffer.copyFrom (c, 0, buffer, 0, 0, numSamples);

    if (wetBuffer.getNumSamples() < numSamples)
        wetBuffer.setSize (1, numSamples, false, false, true);

    // The device bows one string, so the engine hears the channels summed to mono.
    auto* wet = wetBuffer.getWritePointer (0);
    const int channels = juce::jmax (1, juce::jmin (inputs, buffer.getNumChannels()));

    for (int n = 0; n < numSamples; ++n)
    {
        float sum = 0.0f;
        for (int c = 0; c < channels; ++c)
            sum += buffer.getSample (c, n);
        wet[n] = sum / (float) channels;
    }

    engine.setSettings (readSettings());
    engine.process (wet, wet, numSamples);

    const float m = mix->load() * 0.01f;
    wetGain.setTargetValue (m);
    dryGain.setTargetValue (1.0f - m);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (output->load()));

    const int outChannels = buffer.getNumChannels();

    for (int n = 0; n < numSamples; ++n)
    {
        const float w = wetGain.getNextValue();
        const float d = dryGain.getNextValue();
        const float g = outputGain.getNextValue();

        for (int c = 0; c < outChannels; ++c)
        {
            auto* data = buffer.getWritePointer (c);
            data[n] = (data[n] * d + wet[n] * w) * g;
        }
    }
}

juce::AudioProcessorEditor* InfiniteBowProcessor::createEditor()
{
    return new InfiniteBowEditor (*this);
}

void InfiniteBowProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    state.setProperty ("tooltips", tooltipsEnabled, nullptr);
    state.setProperty ("soundVersion", soundVersion.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void InfiniteBowProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            tooltipsEnabled = (bool) state.getProperty ("tooltips", true);
            setSoundVersion ((int) state.getProperty ("soundVersion", 0));   // a project from before 1.1.0 has none
            apvts.replaceState (state);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InfiniteBowProcessor();
}
