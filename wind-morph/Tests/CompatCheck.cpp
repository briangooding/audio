// Checks that Wind Morph, updated in place, keeps old projects sounding exactly
// as they did: it loads an earlier build's VST3 the way a DAW would, saves its
// state, hands that state to the new build and plays the same notes through
// both, sample for sample.
//
//   WindMorphCompatCheck "old/Wind Morph 4.vst3" "new/Wind Morph.vst3"
//
// Build the old one from the git tag or commit it shipped at. Every factory
// patch is played, plus settings jumbled at random, with the morph, mod wheel
// and pitch bend moving. A state from any earlier Wind Morph (the original or
// the separate Wind Morph 2 to 5) must play bit-identically.

#include <juce_audio_utils/juce_audio_utils.h>

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    std::unique_ptr<juce::AudioPluginInstance> load (const juce::String& path)
    {
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> found;
        format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (path).getFullPathName());
        if (found.isEmpty())
            return nullptr;
        juce::String error;
        auto p = format.createInstanceFromDescription (*found.getFirst(), sampleRate, blockSize, error);
        if (p != nullptr)
        {
            p->setRateAndBufferSizeDetails (sampleRate, blockSize);
            p->prepareToPlay (sampleRate, blockSize);
        }
        return p;
    }

    /** Plays a phrase across the registers, with the wheel, bend and some overlap. */
    std::vector<float> play (juce::AudioPluginInstance& p, int seconds = 6)
    {
        const int blocks = (int) (seconds * sampleRate / blockSize);
        const int notes[] { 43, 50, 57, 62, 67, 69, 74, 79, 86, 60 };
        juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumOutputChannels()), blockSize);
        std::vector<float> out;
        out.reserve ((size_t) (blocks * blockSize * 2));
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            juce::MidiBuffer midi;
            const int step = b / 50, within = b % 50;   // a note every ~0.53 s
            if (within == 0 && step < 10)
                midi.addEvent (juce::MidiMessage::noteOn (1, notes[step], (juce::uint8) (60 + 6 * step)), 7);
            if (within == 40 && step < 10 && step != 4)
                midi.addEvent (juce::MidiMessage::noteOff (1, notes[step]), 100);
            if (within == 20 && step == 5)
                midi.addEvent (juce::MidiMessage::noteOff (1, notes[4]), 3);   // a held note under the next one
            if (within % 5 == 0)
                midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, (b * 3) % 128), 50);
            if (within == 25)
                midi.addEvent (juce::MidiMessage::pitchWheel (1, 8192 + ((step % 3) - 1) * 2500), 200);
            p.processBlock (buffer, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                out.push_back (buffer.getSample (0, i));
                out.push_back (buffer.getSample (1, i));
            }
        }
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        buffer.clear();
        p.processBlock (buffer, off);
        return out;
    }

    /** Sets every parameter the old plugin has to a random value (patches and instruments included). */
    void jumble (juce::AudioPluginInstance& p, juce::Random& rng)
    {
        for (auto* param : p.getParameters())
        {
            const auto name = param->getName (64).toLowerCase();
            if (name.startsWith ("midi cc") || name.contains ("gain") || name.contains ("program")
                || name.contains ("breath source") || name.contains ("bypass"))
                continue;   // only the plugin's own settings (the MIDI CC stand-ins aren't saved), audible, on the patch, breath from velocity
            param->setValueNotifyingHost (rng.nextFloat());
        }
    }
}

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3)
    {
        std::cout << "usage: WindMorphCompatCheck <old.vst3> <new.vst3> [random settings, default 6]" << std::endl;
        return 2;
    }
    const int randomRuns = argc > 3 ? juce::String (argv[3]).getIntValue() : 6;

    auto probe = load (argv[1]);
    if (probe == nullptr || load (argv[2]) == nullptr)
    {
        std::cout << "FAIL  couldn't load both plugins" << std::endl;
        return 1;
    }
    std::cout << "old: " << probe->getName() << " " << probe->getPluginDescription().version
              << "   new: " << load (argv[2])->getName() << " " << load (argv[2])->getPluginDescription().version << std::endl;

    int failures = 0, runs = 0;
    juce::Random rng (1234);
    const int programs = probe->getNumPrograms();
    probe.reset();

    for (int run = 0; run < programs + randomRuns; ++run)
    {
        auto oldOne = load (argv[1]);
        juce::String what;
        if (run < programs)
        {
            oldOne->setCurrentProgram (run);
            what = "patch " + oldOne->getProgramName (run);
        }
        else
        {
            oldOne->setCurrentProgram (run % juce::jmax (1, programs));
            jumble (*oldOne, rng);
            what = "random settings " + juce::String (run - programs + 1);
        }
        juce::MemoryBlock state;
        oldOne->getStateInformation (state);

        auto newOne = load (argv[2]);
        newOne->setStateInformation (state.getData(), (int) state.getSize());

        // ... and the new plugin's own save of it, reopened, must still sound the same.
        juce::MemoryBlock resaved;
        newOne->getStateInformation (resaved);
        auto reopened = load (argv[2]);
        reopened->setStateInformation (resaved.getData(), (int) resaved.getSize());

        if (std::getenv ("WM_COMPAT_DEBUG") != nullptr)
            for (auto* po : oldOne->getParameters())
                for (auto* pn : newOne->getParameters())
                    if (! po->getName (64).startsWith ("MIDI CC") && po->getName (64) == pn->getName (64) && std::abs (po->getValue() - pn->getValue()) > 1.0e-6f)
                        std::cout << "        differs: " << po->getName (64) << " old " << po->getValue() << " new " << pn->getValue() << std::endl;
        const auto a = play (*oldOne), b = play (*newOne), c = play (*reopened);
        double peak = 0.0, worst = 0.0, worstSaved = 0.0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            peak = std::max (peak, (double) std::abs (a[i]));
            worst = std::max (worst, (double) std::abs (a[i] - b[i]));
            worstSaved = std::max (worstSaved, (double) std::abs (a[i] - c[i]));
        }
        const bool same = worst == 0.0 && worstSaved == 0.0 && peak > 1.0e-4;
        ++runs;
        if (! same)
            ++failures;
        if (! same || run < 3 || run >= programs)
            std::cout << (same ? "  ok    " : "  FAIL  ") << what << ": peak " << juce::String (peak, 3)
                      << ", largest difference " << worst << " (after resaving " << worstSaved << ")" << std::endl;
    }

    std::cout << runs - failures << " of " << runs << " identical" << std::endl;
    std::cout << (failures == 0 ? "OK" : "FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
