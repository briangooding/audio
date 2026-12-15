// Loads the built VST3 the way a DAW would, plays a guitar-like note through
// it and checks that the note is still sustaining after the guitar has died away.
//
//   InfiniteBowHostCheck "path/to/Infinite Bow.vst3"

#include <juce_audio_utils/juce_audio_utils.h>

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
    {
        std::cout << "usage: InfiniteBowHostCheck <plugin.vst3>" << std::endl;
        return 2;
    }

    const auto path = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, path);

    if (found.isEmpty())
    {
        std::cout << "FAIL  no VST3 plugin found in " << path << std::endl;
        return 1;
    }

    const auto& description = *found.getFirst();
    std::cout << "found  \"" << description.name << "\" by \"" << description.manufacturerName
              << "\"  category " << description.category
              << "  instrument " << (description.isInstrument ? "yes" : "no")
              << "  inputs " << description.numInputChannels
              << "  outputs " << description.numOutputChannels << std::endl;

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    juce::String error;
    auto instance = format.createInstanceFromDescription (description, sampleRate, blockSize, error);

    if (instance == nullptr)
    {
        std::cout << "FAIL  couldn't create an instance: " << error << std::endl;
        return 1;
    }

    std::cout << "       " << instance->getParameters().size() << " parameters, editor "
              << (instance->hasEditor() ? "yes" : "no") << std::endl;

    // Fully wet, so what comes out is the bowed string alone, and the most
    // sensitive setting, so the note keeps going while the test pluck fades.
    for (auto* parameter : instance->getParameters())
    {
        if (parameter->getName (32) == "Wet/Dry")
            parameter->setValue (1.0f);
        if (parameter->getName (32) == "Sensitivity")
            parameter->setValue (0.0f);
    }

    instance->setRateAndBufferSizeDetails (sampleRate, blockSize);
    instance->prepareToPlay (sampleRate, blockSize);

    const int channels = juce::jmax (2, instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
    juce::AudioBuffer<float> buffer (channels, blockSize);
    juce::MidiBuffer midi;

    constexpr int blocks = 375;   // 4 s
    double inputEarly = 0, inputLate = 0, outputEarly = 0, outputLate = 0;
    float peak = 0.0f;
    bool finite = true;

    for (int block = 0; block < blocks; ++block)
    {
        // An A2 plucked at the start that dies away by about 25 dB over the 4 s.
        for (int n = 0; n < blockSize; ++n)
        {
            const double t = (block * blockSize + n) / sampleRate;
            double v = 0.0;
            for (int k = 1; k <= 8; ++k)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * k * t) / k * std::exp (-t * (1.2 + 0.4 * k));

            for (int c = 0; c < channels; ++c)
                buffer.setSample (c, n, (float) (0.3 * v));
        }

        const bool early = block >= 50 && block < 90;     // about 0.5 - 0.95 s
        const bool late = block >= 320;                   // about 3.4 - 4 s

        for (int n = 0; n < blockSize; ++n)
        {
            const double s = buffer.getSample (0, n);
            if (early) inputEarly += s * s;
            if (late)  inputLate += s * s;
        }

        instance->processBlock (buffer, midi);

        for (int n = 0; n < blockSize; ++n)
        {
            const float s = buffer.getSample (0, n);
            finite = finite && std::isfinite (s);
            peak = juce::jmax (peak, std::abs (s));
            if (early) outputEarly += (double) s * s;
            if (late)  outputLate += (double) s * s;
        }
    }

    // Mean power: 40 early blocks against 55 late ones.
    const auto ratioDb = [] (double late, double early) { return 10.0 * std::log10 ((late / 55.0 + 1.0e-20) / (early / 40.0 + 1.0e-20)); };
    const double guitarDb = ratioDb (inputLate, inputEarly);
    const double sustainDb = ratioDb (outputLate, outputEarly);
    std::cout << "       guitar fell " << guitarDb << " dB, bowed output changed " << sustainDb
              << " dB, peak " << peak << std::endl;

    // State must survive a save/restore through the host interface.
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    instance->setStateInformation (state.getData(), (int) state.getSize());
    std::cout << "       state round trip: " << state.getSize() << " bytes" << std::endl;

    instance->releaseResources();
    instance.reset();

    const bool ok = finite && peak <= 1.0f && outputEarly > 0.0 && sustainDb > -6.0 && state.getSize() > 0;
    std::cout << (ok ? "OK" : "FAIL") << std::endl;
    return ok ? 0 : 1;
}
