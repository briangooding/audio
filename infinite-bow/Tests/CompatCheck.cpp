// Checks that Infinite Bow, updated in place, keeps old projects sounding exactly as they
// did: it loads an earlier build's VST3 the way a DAW would, saves its state, hands that
// state to the new build and plays the same guitar part through both, sample for sample.
//
//   InfiniteBowCompatCheck "old/Infinite Bow.vst3" "new/Infinite Bow.vst3"
//
// Build the old one from the commit it shipped at (the original: f85d3b1).

#include <juce_audio_utils/juce_audio_utils.h>

namespace
{
    constexpr int blockSize = 512;

    std::unique_ptr<juce::AudioPluginInstance> load (const juce::String& path, double sampleRate)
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

    /** Loud and soft picks, a run, a chord, a rest and some noise. */
    juce::AudioBuffer<float> guitar (double sampleRate)
    {
        juce::AudioBuffer<float> b (2, (int) (7.0 * sampleRate));
        b.clear();
        const auto pick = [&] (double at, double hz, double length, float amplitude)
        {
            const int start = (int) (at * sampleRate), n = (int) (length * sampleRate);
            for (int i = 0; i < n && start + i < b.getNumSamples(); ++i)
            {
                const double t = i / sampleRate;
                double v = 0.0;
                for (int k = 1; k <= 12; ++k)
                    v += std::sin (juce::MathConstants<double>::twoPi * k * hz * t + 0.3 * k) / k * std::exp (-t * (1.1 + 0.35 * k));
                for (int c = 0; c < 2; ++c)
                    b.addSample (c, start + i, (float) (v * 0.6 * amplitude * std::min (1.0, (length - t) / 0.01)));
            }
        };
        pick (0.05, 110.0, 1.2, 0.5f);
        pick (1.3, 146.83, 0.9, 0.05f);
        for (int k = 0; k < 8; ++k)
            pick (2.3 + 0.12 * k, 220.0 * std::exp2 (k / 6.0), 0.12, 0.4f);
        pick (3.4, 130.81, 1.4, 0.3f);
        pick (3.4, 164.81, 1.4, 0.3f);
        pick (5.4, 82.41, 1.4, 0.5f);
        juce::Random random (3);
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.addSample (0, i, (random.nextFloat() - 0.5f) * 0.002f);
        return b;
    }

    juce::AudioBuffer<float> play (juce::AudioPluginInstance& p, juce::AudioBuffer<float> b)
    {
        juce::MidiBuffer midi;
        for (int pos = 0; pos < b.getNumSamples(); pos += blockSize)
        {
            juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), 2, pos, juce::jmin (blockSize, b.getNumSamples() - pos));
            p.processBlock (view, midi);
        }
        return b;
    }
}

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3)
    {
        std::cout << "usage: InfiniteBowCompatCheck <old.vst3> <new.vst3>" << std::endl;
        return 2;
    }

    juce::Random rng (1234);
    int runs = 0, same = 0;
    for (int run = 0; run < 45; ++run)
    {
        const double sampleRate = run % 3 == 0 ? 48000.0 : run % 3 == 1 ? 44100.0 : 96000.0;
        auto a = load (argv[1], sampleRate), b = load (argv[2], sampleRate), c = load (argv[2], sampleRate);
        if (a == nullptr || b == nullptr || c == nullptr)
        {
            std::cout << "FAIL  couldn't load both plugins" << std::endl;
            return 1;
        }
        if (run >= 3)
            for (auto* param : a->getParameters())
                if (! param->getName (32).containsIgnoreCase ("bypass"))
                    param->setValueNotifyingHost (param->getName (32) == "Wet/Dry" ? 1.0f : rng.nextFloat());

        juce::MemoryBlock state, resaved;
        a->getStateInformation (state);
        // The host's copy of the settings only reaches the old plugin with its next block, so start it from its own state too.
        a = load (argv[1], sampleRate);
        a->setStateInformation (state.getData(), (int) state.getSize());
        b->setStateInformation (state.getData(), (int) state.getSize());
        b->getStateInformation (resaved);
        c->setStateInformation (resaved.getData(), (int) resaved.getSize());

        const auto part = guitar (sampleRate);
        const auto x = play (*a, part), y = play (*b, part), z = play (*c, part);
        float worst = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < x.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (x.getSample (ch, i) - y.getSample (ch, i)), std::abs (x.getSample (ch, i) - z.getSample (ch, i)));
        const bool ok = worst == 0.0f && x.getMagnitude (0, x.getNumSamples()) > 1.0e-4f;
        ++runs;
        same += ok ? 1 : 0;
        if (! ok || run < 3)
            std::cout << (ok ? "  ok    " : "  FAIL  ") << (run < 3 ? "defaults" : "random settings") << " at " << sampleRate
                      << " Hz: largest difference " << worst << std::endl;
    }
    std::cout << same << " of " << runs << " identical" << std::endl << (same == runs ? "OK" : "FAILED") << std::endl;
    return same == runs ? 0 : 1;
}
