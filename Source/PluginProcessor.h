#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "WindModel.h"
#include "Instruments.h"

/** One instrument slot's parameter IDs are this prefix plus the suffixes below. */
struct SlotParam
{
    const char* suffix;
    const char* name;
    float minValue, maxValue, defaultValue;
    bool logarithmic;
    const char* unit;
    const char* tooltip;
};

class WindMorphProcessor final : public juce::AudioProcessor,
                                 public juce::ChangeBroadcaster
{
public:
    WindMorphProcessor();
    ~WindMorphProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }

    const juce::String getName() const override             { return JucePlugin_Name; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    bool isMidiEffect() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 4.0; }

    // Hosts see the factory patches as programs.
    int getNumPrograms() override;
    int getCurrentProgram() override                        { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    static const std::vector<SlotParam>& slotParams();
    static juce::String slotPrefix (int slot)               { return slot == 0 ? "a_" : "b_"; }

    /** Copies a built-in instrument into slot 0 (A) or 1 (B). Message thread only. */
    void loadInstrument (int slot, int libraryIndex);

    /** The slot's current settings, as the engine uses them. */
    wm::InstrumentParams getSlot (int slot) const;
    void setSlot (int slot, const wm::InstrumentParams&);

    /** Name of the instrument last loaded into a slot. */
    juce::String getSlotName (int slot) const;

    /** True if the slot's knobs have been moved away from the instrument it was loaded from. */
    bool isSlotEdited (int slot) const;

    /** Loads a factory patch by index. Message thread only. */
    void loadFactoryPatch (int index);

    /** Saves every setting (both instruments, the morph and the performance
        settings) to a .wmpatch file. Returns false if it can't be written. */
    bool savePatch (const juce::File&);

    /** Loads a .wmpatch. Returns false if the file isn't a Wind Morph patch. */
    bool loadPatch (const juce::File&);

    juce::String getPatchName() const;

    /** Interface settings, saved with the project (not with patches). */
    bool isDarkMode() const;
    void setDarkMode (bool);
    bool areTooltipsEnabled() const;
    void setTooltipsEnabled (bool);

    /** The morph as heard right now (after smoothing and the mod wheel), 0..1. */
    float getHeardMorph() const noexcept                    { return heardMorph.load (std::memory_order_relaxed); }

    /** Copies the most recent output into `dest` (oldest first), for the scope. */
    void copyScope (float* dest, int numSamples) const noexcept;

    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState apvts;

    static constexpr const char* patchExtension = ".wmpatch";
    static constexpr const char* patchRootType  = "WindMorphPatch";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void handleMidi (const juce::MidiMessage&);
    wm::InstrumentParams readSlot (int slot) const;
    void setParam (const juce::String& id, float value);
    void applyPatchTree (const juce::ValueTree& patch);

    wm::WindEngine engine;
    juce::Reverb reverb;
    juce::HeapBlock<float> mono;
    int monoSize = 0;
    float modWheel = 0.0f, smoothedGain = 1.0f;
    int currentProgram = 0;

    // Cached raw parameter pointers (audio thread reads).
    struct SlotPointers { std::vector<std::atomic<float>*> values; };
    std::array<SlotPointers, 2> slotPtrs;
    std::atomic<float>* morphParam = nullptr, *wheelParam = nullptr, *modeParam = nullptr, *glideParam = nullptr,
                      * sourceParam = nullptr, *velParam = nullptr, *bendParam = nullptr,
                      * verbMixParam = nullptr, *verbSizeParam = nullptr, *gainParam = nullptr;

    std::atomic<float> heardMorph { 0.0f };

    static constexpr int scopeSize = 2048;
    std::array<float, scopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WindMorphProcessor)
};
