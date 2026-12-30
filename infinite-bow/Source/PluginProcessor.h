#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BowEngine.h"
#include "PluginConfig.h"

class InfiniteBowProcessor final : public juce::AudioProcessor
{
public:
    InfiniteBowProcessor();
    ~InfiniteBowProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return PluginConfig::displayName; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** For the editor's display. */
    const BowEngine& getEngine() const noexcept { return engine; }

    /** Whether the editor shows tooltips; saved with the project, not a parameter. */
    bool getTooltipsEnabled() const noexcept { return tooltipsEnabled; }
    void setTooltipsEnabled (bool on) noexcept { tooltipsEnabled = on; }

    /** Which version's sound this project plays with (an index into PluginConfig::soundNames). */
    int getSoundVersion() const noexcept { return soundVersion.load(); }
    void setSoundVersion (int v) noexcept { soundVersion.store (juce::jlimit (0, PluginConfig::latestSound, v)); }

    juce::AudioProcessorValueTreeState apvts;

private:
    BowSettings readSettings() const noexcept;

    BowEngine engine;
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float> wetGain, dryGain, outputGain;
    bool tooltipsEnabled = true;
    std::atomic<int> soundVersion { PluginConfig::latestSound };

    std::atomic<float>* placement = nullptr;
    std::atomic<float>* intensity = nullptr;
    std::atomic<float>* swell = nullptr;
    std::atomic<float>* harmonic = nullptr;
    std::atomic<float>* glide = nullptr;
    std::atomic<float>* sensitivity = nullptr;
    std::atomic<float>* release = nullptr;
    std::atomic<float>* output = nullptr;
    std::atomic<float>* mix = nullptr;
    std::atomic<float>* strings = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InfiniteBowProcessor)
};
