#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "WindModel.h"
#include "PluginConfig.h"
#include "Instruments.h"
#include <bitset>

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
    ~WindMorphProcessor() override;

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

    /** How many notes have been skipped for being outside the range, and the
        latest of them in `note`, so the window can say why a key was silent. */
    int getSkippedNotes (int& note) const noexcept
    {
        note = skippedNote.load (std::memory_order_relaxed);
        return skippedCount.load (std::memory_order_acquire);
    }

    /** The window size the user last chose, as a fraction of the full size. Kept
        with the preferences, not in projects. */
    static double getPreferredWindowScale();
    static void setPreferredWindowScale (double);

    /** The morph as heard right now (after smoothing and the mod wheel), 0..1. */
    float getHeardMorph() const noexcept                    { return heardMorph.load (std::memory_order_relaxed); }

    /** Copies the most recent output into `dest` (oldest first), for the scope. */
    void copyScope (float* dest, int numSamples) const noexcept;

    /** The sound version this project plays with (an index into
        PluginConfig::soundNames). Saved with the project, so an update never
        changes how a saved song sounds. Fixed for the older, separate plugins. */
    int getSoundVersion() const noexcept
    {
#if WM_VARIANT >= 5
        return soundVersion.load (std::memory_order_relaxed);
#else
        return WM_VARIANT;
#endif
    }

    /** Moves the project to another sound version. Message thread only. */
    void setSoundVersion (int);

#if WM_VARIANT >= 1
    //==========================================================================
    // Wind Morph 2: reference recordings and instrument on/off.

    /** True if the instrument is switched on (at least one always is). */
    bool isSlotOn (int slot) const;

    /** Switches an instrument on or off. Switching one off turns the other on if it was off. */
    void setSlotOn (int slot, bool on);

    struct ReferenceInfo
    {
        int numSamples = 0;
        bool loading = false;
        juce::String folder;       // the folder the recordings come from
        bool customFolder = false;
    };
    ReferenceInfo getReferenceInfo (int slot) const;

    /** The folder holding all recordings: Documents/Wind Morph Samples. A
        subfolder named after the instrument (Dizi, Duduk, ...) is used for it. */
    static juce::File getSamplesRoot();
    juce::File getReferenceFolder (int slot) const;

    /** Uses this folder for the slot instead of the default one (empty = default). */
    void setReferenceFolder (int slot, const juce::File&);

    /** Reads the slot's recordings again, e.g. after adding files. */
    void reloadReference (int slot, bool force = false);

    /** For tests: waits until no recordings are loading. */
    bool waitForReferences (int timeoutMs);
#endif

#if WM_VARIANT >= 2
    /** Wind Morph 3: the tradition of the instrument loaded in a slot, or null (western). */
    const wm::Tradition* getTradition (int slot) const;
#endif

#if WM_VARIANT >= 3
    /** Wind Morph 4: the traditional range of the instrument in a slot (false if it has none). */
    bool getSlotRange (int slot, wm::NoteRange&) const;

    /** The notes that sound right now: the range of what is heard, at the
        current morph (0..127 when the Range menu says Any note). */
    wm::NoteRange getPlayableRange() const;

    /** True if notes outside the traditional range are left out. */
    bool isRangeLimited() const;
#endif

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

#if WM_VARIANT >= 1
    struct ReferenceSlot
    {
        std::shared_ptr<const wm::SampleBank> current, previous;   // kept a generation back: the audio thread may still be reading
        std::atomic<const wm::SampleBank*> pointer { nullptr };
        std::atomic<int> generation { 0 };
        std::atomic<bool> loading { false };
        std::atomic<int> count { 0 };
        juce::String loadedKey;
        juce::String folderPath;
    };
    std::array<ReferenceSlot, 2> references;
    std::array<std::atomic<float>*, 2> slotOnParam {}, refOnParam {}, refMixParam {};
    juce::CriticalSection referenceLock;
    juce::ThreadPool referencePool { 1 };
    std::atomic<bool> shuttingDown { false };
    void loadReferenceNow (int slot, int generation, juce::File folder, wm::InstrumentParams params);
#endif
#if WM_VARIANT >= 2
    std::array<std::atomic<const wm::Tradition*>, 2> traditions {};
    std::atomic<float>* traditionParam = nullptr, *tuningParam = nullptr, *tonicParam = nullptr, *droneParam = nullptr;
    void updateTraditions();
#endif
#if WM_VARIANT >= 4
    std::array<std::atomic<const wm::Radiation*>, 2> radiations {};
#endif
#if WM_VARIANT >= 3
    std::array<std::atomic<int>, 2> slotRanges { { -1, -1 } };   // low * 256 + high, or -1 for no known range
    std::atomic<float>* rangeParam = nullptr;
    std::atomic<float> wantedMorph { 0.0f };
    std::bitset<128> silencedNotes;                            // notes left out, so their note-offs are too (audio thread)
    wm::NoteRange rangeAt (float morph) const noexcept;
    wm::NoteRange currentRange() const noexcept               { return rangeAt (targetMorph()); }
#endif
#if WM_VARIANT >= 5
    std::array<std::atomic<float>*, 2> refAttackParam {};
    std::atomic<float>* breathLeanParam = nullptr;
    std::atomic<float>* dimoTensionParam = nullptr;
    std::atomic<int> soundVersion { PluginConfig::latestSound };
    void loadState (juce::ValueTree state, int sound);
#endif
    float targetMorph() const noexcept                         { return juce::jlimit (0.0f, 1.0f, morphParam->load() + wheelParam->load() * modWheel); }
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
    std::atomic<int> skippedNote { -1 }, skippedCount { 0 };

    static constexpr int scopeSize = 2048;
    std::array<float, scopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WindMorphProcessor)
};
