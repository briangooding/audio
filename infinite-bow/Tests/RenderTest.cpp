// Headless check of the whole plugin: plays synthetic guitar notes through it,
// verifies that it sustains them in tune, that Placement, Harmonic, Release
// and Wet/Dry do what they say, round-trips the saved state and (optionally)
// writes WAV files and a screenshot of the editor.
//
//   InfiniteBowRenderTest                         run the checks
//   InfiniteBowRenderTest <output-dir>            ...and write demo WAVs and editor.png there
//   InfiniteBowRenderTest <guitar.wav> <out-dir>  ...and also process your own recording

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& what)
    {
        std::cout << (condition ? "  ok    " : "  FAIL  ") << what << std::endl;

        if (! condition)
            ++failures;
    }

    juce::String db (double gain) { return juce::String (juce::Decibels::gainToDecibels (gain, -200.0), 1) + " dB"; }

    /** A plucked string: harmonics that die away faster the higher they are, and a short pick noise. */
    void addPluck (juce::AudioBuffer<float>& b, double sampleRate, double frequency, double start,
                   double length, float amplitude, double decayPerSecond = 1.1)
    {
        juce::Random random (42);
        const int first = (int) (start * sampleRate);
        const int count = juce::jmin (b.getNumSamples() - first, (int) (length * sampleRate));

        for (int n = 0; n < count; ++n)
        {
            const double t = n / sampleRate;
            double v = 0.0;

            for (int k = 1; k <= 14 && k * frequency < sampleRate * 0.45; ++k)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * k * frequency * t + 0.3 * k) / k
                     * std::exp (-t * (decayPerSecond + 0.35 * k));

            v += (random.nextFloat() * 2.0f - 1.0f) * 0.4 * std::exp (-t * 300.0);

            // Muted at the end of its length, quickly, like a palm on the strings.
            const double fade = juce::jlimit (0.0, 1.0, (length - t) / 0.01);
            const float s = (float) (v * 0.6 * amplitude * fade);

            for (int c = 0; c < b.getNumChannels(); ++c)
                b.addSample (c, first + n, s);
        }
    }

    juce::AudioBuffer<float> process (InfiniteBowProcessor& plugin, const juce::AudioBuffer<float>& input,
                                      double sampleRate, int blockSize = 441)
    {
        plugin.setRateAndBufferSizeDetails (sampleRate, blockSize);
        plugin.prepareToPlay (sampleRate, blockSize);

        juce::AudioBuffer<float> out (input);
        juce::MidiBuffer midi;

        for (int pos = 0; pos < out.getNumSamples(); pos += blockSize)
        {
            const int n = juce::jmin (blockSize, out.getNumSamples() - pos);
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
            plugin.processBlock (view, midi);
        }

        return out;
    }

    double rms (const juce::AudioBuffer<float>& b, double sampleRate, double from, double to, int channel = 0)
    {
        const int start = (int) (from * sampleRate);
        const int end = juce::jmin (b.getNumSamples(), (int) (to * sampleRate));
        return b.getRMSLevel (channel, start, end - start);
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            for (int n = 0; n < b.getNumSamples(); ++n)
                if (! std::isfinite (b.getSample (c, n)))
                    return false;
        return true;
    }

    /** Pitch by autocorrelation: the first lag that comes close to the best match. */
    double measurePitch (const juce::AudioBuffer<float>& b, double sampleRate, double from, double to)
    {
        const int start = (int) (from * sampleRate);
        const int length = juce::jmin (b.getNumSamples() - start, (int) ((to - from) * sampleRate));
        const int minLag = (int) (sampleRate / 1500.0), maxLag = (int) (sampleRate / 50.0);
        const int window = length - maxLag - 2;
        const float* x = b.getReadPointer (0, start);

        std::vector<double> r ((size_t) maxLag + 2, 0.0);
        double best = 0.0;

        for (int lag = minLag; lag <= maxLag + 1; ++lag)
        {
            double sum = 0.0, e1 = 0.0, e2 = 0.0;
            for (int i = 0; i < window; ++i)
            {
                sum += (double) x[i] * x[i + lag];
                e1 += (double) x[i] * x[i];
                e2 += (double) x[i + lag] * x[i + lag];
            }
            r[(size_t) lag] = sum / std::sqrt (e1 * e2 + 1.0e-20);
            best = std::max (best, r[(size_t) lag]);
        }

        for (int lag = minLag + 1; lag <= maxLag; ++lag)
        {
            const double c = r[(size_t) lag];
            if (c > 0.9 * best && c >= r[(size_t) (lag - 1)] && c >= r[(size_t) (lag + 1)])
            {
                const double l = r[(size_t) (lag - 1)], rr = r[(size_t) (lag + 1)];
                const double d = l - 2.0 * c + rr;
                const double refined = lag + (std::abs (d) > 1.0e-12 ? 0.5 * (l - rr) / d : 0.0);
                return sampleRate / refined;
            }
        }
        return 0.0;
    }

    /** Amplitude of one frequency (Goertzel, Hann window). */
    double amplitudeAt (const juce::AudioBuffer<float>& b, double sampleRate, double from, double to, double frequency)
    {
        const int start = (int) (from * sampleRate);
        const int length = juce::jmin (b.getNumSamples() - start, (int) ((to - from) * sampleRate));
        const double w = 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;
        const double coefficient = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;

        for (int n = 0; n < length; ++n)
        {
            const double hann = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (length - 1));
            const double s0 = b.getSample (0, start + n) * hann + coefficient * s1 - s2;
            s2 = s1;
            s1 = s0;
        }

        const double power = s1 * s1 + s2 * s2 - coefficient * s1 * s2;
        return 4.0 * std::sqrt (std::max (0.0, power)) / length;
    }

    /** Average harmonic number weighted by amplitude: higher = brighter. */
    double harmonicCentroid (const juce::AudioBuffer<float>& b, double sampleRate, double from, double to, double f0)
    {
        double weighted = 0.0, total = 0.0;
        for (int k = 1; k <= 12; ++k)
        {
            const double a = amplitudeAt (b, sampleRate, from, to, f0 * k);
            weighted += k * a;
            total += a;
        }
        return total > 0.0 ? weighted / total : 0.0;
    }

    void setParam (InfiniteBowProcessor& p, const char* id, float realValue)
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
    }

    float getParam (InfiniteBowProcessor& p, const char* id)
    {
        auto* param = p.apvts.getParameter (id);
        return param->convertFrom0to1 (param->getValue());
    }

    juce::AudioBuffer<float> singleNote (double sampleRate, double frequency, double seconds, double heldFor, float amplitude = 0.5f)
    {
        juce::AudioBuffer<float> b (2, (int) (seconds * sampleRate));
        b.clear();
        addPluck (b, sampleRate, frequency, 0.05, heldFor, amplitude);
        return b;
    }

    void writeWav (const juce::File& file, const juce::AudioBuffer<float>& b, double sampleRate)
    {
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
        const auto options = juce::AudioFormatWriterOptions().withSampleRate (sampleRate)
                                 .withNumChannels (b.getNumChannels()).withBitsPerSample (24);

        if (auto writer = wav.createWriterFor (stream, options))
            check (writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()), "wrote " + file.getFullPathName());
        else
            check (false, "couldn't write " + file.getFullPathName());
    }
}

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    constexpr double sr = 48000.0;

    juce::File inputWav, outDir;
    if (argc >= 3)
    {
        inputWav = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    }
    else if (argc == 2)
    {
        outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    }

    std::cout << "Basics" << std::endl;
    {
        InfiniteBowProcessor p;
        check (p.getParameters().size() == 10, "10 parameters");
        check (! p.acceptsMidi() && p.getTotalNumInputChannels() == 2, "audio effect, no MIDI");

        juce::AudioProcessor::BusesLayout stereo, mono, monoToStereo, quad;
        stereo.inputBuses.add (juce::AudioChannelSet::stereo());        stereo.outputBuses.add (juce::AudioChannelSet::stereo());
        mono.inputBuses.add (juce::AudioChannelSet::mono());            mono.outputBuses.add (juce::AudioChannelSet::mono());
        monoToStereo.inputBuses.add (juce::AudioChannelSet::mono());    monoToStereo.outputBuses.add (juce::AudioChannelSet::stereo());
        quad.inputBuses.add (juce::AudioChannelSet::quadraphonic());    quad.outputBuses.add (juce::AudioChannelSet::quadraphonic());
        check (p.checkBusesLayoutSupported (stereo) && p.checkBusesLayoutSupported (mono)
                 && p.checkBusesLayoutSupported (monoToStereo) && ! p.checkBusesLayoutSupported (quad),
               "stereo, mono and mono-to-stereo layouts");

        juce::AudioBuffer<float> silence (2, (int) (2.0 * sr));
        silence.clear();
        const auto out = process (p, silence, sr);
        check (out.getMagnitude (0, out.getNumSamples()) < 1.0e-6f, "silence in, silence out");
    }

    std::cout << "Wet/Dry" << std::endl;
    {
        InfiniteBowProcessor p;
        setParam (p, "mix", 0.0f);
        const auto in = singleNote (sr, 110.0, 2.0, 1.5);
        const auto out = process (p, in, sr);
        double maxDiff = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < in.getNumSamples(); ++n)
                maxDiff = std::max (maxDiff, (double) std::abs (in.getSample (c, n) - out.getSample (c, n)));
        check (maxDiff < 1.0e-6, "Wet/Dry 0% passes the guitar through untouched (max difference " + juce::String (maxDiff) + ")");
    }

    std::cout << "Sustain and pitch" << std::endl;
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        for (double note : { 82.41, 110.0, 329.63, 659.26 })
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            setParam (p, "sensitivity", -70.0f);
            const auto in = singleNote (rate, note, 5.0, 4.9);
            const auto out = process (p, in, rate, rate > 50000.0 ? 1024 : 441);

            const double inEarly = rms (in, rate, 0.6, 1.0), inLate = rms (in, rate, 4.0, 4.5);
            const double outEarly = rms (out, rate, 0.6, 1.0), outLate = rms (out, rate, 4.0, 4.5);
            const double pitch = measurePitch (out, rate, 3.0, 3.4);
            const double cents = 1200.0 * std::log2 (pitch / note);
            const auto label = juce::String (note, 2) + " Hz at " + juce::String (rate / 1000.0, 1) + " kHz: ";

            check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) < 1.0f, label + "finite, peak "
                   + db (out.getMagnitude (0, out.getNumSamples())));
            check (std::abs (cents) < 8.0, label + "in tune, measured " + juce::String (pitch, 2) + " Hz ("
                   + juce::String (cents, 1) + " cents)");
            check (outLate > outEarly * 0.5 && outEarly > 0.01, label + "sustains: guitar fell "
                   + db (inLate / inEarly) + ", output changed " + db (outLate / outEarly));
        }
    }

    std::cout << "Swell" << std::endl;
    {
        InfiniteBowProcessor p;
        p.setSoundVersion (1);      // from sound 1.2 the pick is heard, see below
        setParam (p, "mix", 100.0f);
        setParam (p, "swell", 1000.0f);
        const auto out = process (p, singleNote (sr, 110.0, 3.0, 2.9), sr);
        const double early = rms (out, sr, 0.10, 0.25), late = rms (out, sr, 1.6, 2.0);
        check (early < late * 0.25, "notes fade in instead of starting with the pick: first 0.25 s "
               + db (early) + ", after the swell " + db (late));
    }

    std::cout << "Placement" << std::endl;
    {
        double centroid[2] = {};
        for (int i = 0; i < 2; ++i)
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            setParam (p, "placement", i == 0 ? 0.0f : 100.0f);
            const auto out = process (p, singleNote (sr, 110.0, 3.0, 2.9), sr);
            centroid[i] = harmonicCentroid (out, sr, 2.0, 2.8, 110.0);
        }
        check (centroid[0] > centroid[1] * 1.3, "bridge is brighter than neck: average harmonic "
               + juce::String (centroid[0], 2) + " vs " + juce::String (centroid[1], 2));
    }

    std::cout << "Intensity" << std::endl;
    {
        double level[2] = {}, centroid[2] = {};
        for (int i = 0; i < 2; ++i)
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            setParam (p, "intensity", i == 0 ? 0.0f : 100.0f);
            const auto out = process (p, singleNote (sr, 110.0, 3.0, 2.9), sr);
            level[i] = rms (out, sr, 2.0, 2.8);
            centroid[i] = harmonicCentroid (out, sr, 2.0, 2.8, 110.0);
        }
        check (level[1] > level[0] * 1.5 && centroid[1] > centroid[0],
               "more intensity is louder and richer: " + db (level[1] / level[0]) + ", average harmonic "
               + juce::String (centroid[0], 2) + " -> " + juce::String (centroid[1], 2));
    }

    std::cout << "Harmonic" << std::endl;
    {
        InfiniteBowProcessor p;
        setParam (p, "mix", 100.0f);
        setParam (p, "harmonic", 100.0f);
        const auto out = process (p, singleNote (sr, 110.0, 3.0, 2.9), sr);
        const double fundamental = amplitudeAt (out, sr, 2.0, 2.8, 110.0);
        const double octave = amplitudeAt (out, sr, 2.0, 2.8, 220.0);
        check (octave > fundamental * 4.0, "Harmonic 100% sounds the octave: 220 Hz is "
               + db (octave / juce::jmax (1.0e-9, fundamental)) + " over 110 Hz");
    }

    std::cout << "Nylon strings" << std::endl;
    {
        double centroid[2] = {};
        for (int i = 0; i < 2; ++i)
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            setParam (p, "strings", (float) i);
            setParam (p, "sensitivity", -70.0f);
            const auto out = process (p, singleNote (sr, 110.0, 5.0, 4.9), sr);
            centroid[i] = harmonicCentroid (out, sr, 2.0, 2.8, 110.0);

            if (i == 1)
            {
                const double early = rms (out, sr, 0.6, 1.0), late = rms (out, sr, 4.0, 4.5);
                const double pitch = measurePitch (out, sr, 3.0, 3.4);
                check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) < 1.0f,
                       "nylon: finite, peak " + db (out.getMagnitude (0, out.getNumSamples())));
                check (std::abs (1200.0 * std::log2 (pitch / 110.0)) < 8.0, "nylon: in tune, " + juce::String (pitch, 2) + " Hz");
                check (late > early * 0.5 && early > 0.01, "nylon: sustains, output changed " + db (late / early));
            }
        }
        check (centroid[1] < centroid[0] * 0.85, "nylon is darker than steel: average harmonic "
               + juce::String (centroid[1], 2) + " vs " + juce::String (centroid[0], 2));

        // Switching in the middle of a note must not click.
        InfiniteBowProcessor p;
        setParam (p, "mix", 100.0f);
        const auto in = singleNote (sr, 110.0, 3.0, 2.9);
        p.setRateAndBufferSizeDetails (sr, 441);
        p.prepareToPlay (sr, 441);
        juce::AudioBuffer<float> out (in);
        juce::MidiBuffer midi;
        float biggestStep = 0.0f, usualStep = 0.0f, previous = 0.0f;
        for (int pos = 0; pos < out.getNumSamples(); pos += 441)
        {
            if (pos >= (int) (1.5 * sr) && pos < (int) (1.5 * sr) + 441)
                setParam (p, "strings", 1.0f);
            const int n = juce::jmin (441, out.getNumSamples() - pos);
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
            p.processBlock (view, midi);
            for (int k = 0; k < n; ++k)
            {
                if (pos + k > (int) (1.0 * sr) && pos + k < (int) (1.5 * sr))
                    usualStep = std::max (usualStep, std::abs (view.getSample (0, k) - previous));
                if (pos + k >= (int) (1.5 * sr))
                    biggestStep = std::max (biggestStep, std::abs (view.getSample (0, k) - previous));
                previous = view.getSample (0, k);
            }
        }
        check (biggestStep < 1.2f * usualStep, "switching to nylon mid-note is smooth, biggest step " + juce::String (biggestStep, 4) + " (steel alone " + juce::String (usualStep, 4) + ")");
    }

    std::cout << "Release" << std::endl;
    {
        InfiniteBowProcessor p;
        setParam (p, "mix", 100.0f);
        setParam (p, "release", 400.0f);
        const auto out = process (p, singleNote (sr, 110.0, 3.5, 2.0), sr);   // muted at 2.05 s
        const double sustained = rms (out, sr, 1.5, 2.0);
        const double after = rms (out, sr, 2.9, 3.5);
        check (sustained > 0.01 && after < 1.0e-5, "muting the strings ends the note: "
               + db (sustained) + " before, " + db (after) + " 0.85 s after");
    }

    std::cout << "Note changes" << std::endl;
    {
        InfiniteBowProcessor p;
        setParam (p, "mix", 100.0f);
        setParam (p, "glide", 0.0f);
        juce::AudioBuffer<float> in (2, (int) (4.0 * sr));
        in.clear();
        addPluck (in, sr, 110.0, 0.05, 1.95, 0.5f);
        addPluck (in, sr, 146.83, 2.0, 1.95, 0.5f);       // fretted D3 straight after
        const auto out = process (p, in, sr);

        const double first = measurePitch (out, sr, 1.4, 1.8), second = measurePitch (out, sr, 3.2, 3.6);
        check (std::abs (1200.0 * std::log2 (first / 110.0)) < 8.0 && std::abs (1200.0 * std::log2 (second / 146.83)) < 8.0,
               "follows the guitar from A2 to D3: " + juce::String (first, 1) + " Hz then " + juce::String (second, 1) + " Hz");
    }

    std::cout << "Sound 1.1: chords, dynamics and glide" << std::endl;
    {
        const auto note = [] (int midi) { return 440.0 * std::exp2 ((midi - 69) / 12.0); };

        // Two notes at once: it bows one of them, never a pitch nobody played.
        int chords = 0, right = 0;
        juce::String wrong;
        for (int root = 40; root <= 64; root += 4)
            for (int interval : { 3, 4, 5, 7, 9 })
            {
                InfiniteBowProcessor p;
                setParam (p, "mix", 100.0f);
                setParam (p, "swell", 100.0f);
                juce::AudioBuffer<float> in (2, (int) (2.6 * sr));
                in.clear();
                addPluck (in, sr, note (root), 0.05, 2.5, 0.35f);
                addPluck (in, sr, note (root + interval), 0.06, 2.5, 0.35f);
                const double hz = measurePitch (process (p, in, sr), sr, 1.2, 1.6);
                const auto off = [&] (int midi) { return hz > 0.0 ? std::abs (1200.0 * std::log2 (hz / note (midi))) : 1.0e6; };
                ++chords;
                if (off (root) < 30.0 || off (root + interval) < 30.0) ++right;
                else wrong << " " << root << "+" << interval << "=" << juce::String (hz, 1);
            }
        check (right == chords, juce::String (right) + " of " + juce::String (chords) + " two-note chords sound one of their notes" + wrong);

        // A soft pick after a loud one stays soft.
        for (int sound : { 0, 1, 2 })
        {
            InfiniteBowProcessor p;
            p.setSoundVersion (sound);
            setParam (p, "mix", 100.0f);
            juce::AudioBuffer<float> in (2, (int) (3.2 * sr));
            in.clear();
            addPluck (in, sr, 110.0, 0.05, 1.45, 0.5f);
            addPluck (in, sr, 146.83, 1.55, 1.5, 0.05f);
            const auto out = process (p, in, sr);
            const double drop = 20.0 * std::log10 (rms (out, sr, 1.0, 1.4) / rms (out, sr, 2.2, 2.6));
            check (sound == 0 ? drop < 2.0 : drop > 10.0 && drop < 26.0,
                   juce::String ("sound ") + PluginConfig::soundNames[sound] + ": a pick 20 dB softer comes out " + juce::String (drop, 1) + " dB softer");
        }

        // Quick picking lands on every note.
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            const int run[] { 57, 60, 62, 64, 67, 69, 67, 64, 62, 60, 57 };
            juce::AudioBuffer<float> in (2, (int) (3.0 * sr));
            in.clear();
            for (int k = 0; k < 11; ++k)
                addPluck (in, sr, note (run[k]), 0.5 + 0.125 * k, 0.125, 0.4f);
            const auto out = process (p, in, sr);
            int landed = 0;
            for (int k = 1; k < 11; ++k)
            {
                const double end = 0.5 + 0.125 * (k + 1);
                landed += std::abs (1200.0 * std::log2 (juce::jmax (1.0, measurePitch (out, sr, end - 0.04, end)) / note (run[k]))) < 40.0 ? 1 : 0;
            }
            check (landed >= 9, juce::String (landed) + " of 10 notes in tune by their end at eight notes a second");
        }

        // Two strings beating slowly must not pump the level.
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            juce::AudioBuffer<float> in (2, (int) (3.6 * sr));
            in.clear();
            addPluck (in, sr, 110.0, 0.05, 3.5, 0.3f);
            addPluck (in, sr, 110.0 * 1.012, 0.05, 3.5, 0.2f);
            const auto out = process (p, in, sr);
            double low = 1.0, high = 0.0;
            for (double t = 1.0; t < 2.5; t += 0.1) { const double r = rms (out, sr, t, t + 0.1); low = std::min (low, r); high = std::max (high, r); }
            check (high < 2.0 * low, "beating strings sustain steadily (" + db (high / low) + ")");
        }
    }

    std::cout << "Sound 1.2: the guitar's own tone, and bloom" << std::endl;
    {
        // The pick is heard, then the held note grows and gets brighter while the guitar fades.
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            const auto in = singleNote (sr, 110.0, 5.0, 4.9);
            const auto out = process (p, in, sr);
            const double pick = rms (out, sr, 0.06, 0.10) / rms (in, sr, 0.06, 0.10);
            const double early = rms (out, sr, 0.5, 0.6), grown = rms (out, sr, 2.0, 2.4), end = rms (out, sr, 4.0, 4.5);
            check (pick > 0.6 && pick < 1.6, "the pick is the guitar's own (" + db (pick) + ")");
            check (grown > 1.6 * early && std::abs (20.0 * std::log10 (end / grown)) < 2.0, "the note blooms by " + db (grown / early) + ", then holds (" + db (end / grown) + ")");
            check (harmonicCentroid (out, sr, 2.0, 2.4, 110.0) > harmonicCentroid (in, sr, 2.0, 2.4, 110.0), "and is brighter than the fading string");
        }

        // It keeps the tone it is given: a dull string stays duller than a bright one.
        {
            double centroid[2] = {};
            for (int i = 0; i < 2; ++i)
            {
                InfiniteBowProcessor p;
                setParam (p, "mix", 100.0f);
                juce::AudioBuffer<float> in (2, (int) (3.0 * sr));
                in.clear();
                for (int n = (int) (0.05 * sr); n < in.getNumSamples(); ++n)
                {
                    const double t = n / sr - 0.05;
                    double v = 0.0;
                    for (int k = 1; k <= 12; ++k)
                        v += 0.2 * std::sin (juce::MathConstants<double>::twoPi * 110.0 * k * t) * std::pow ((double) k, i == 0 ? -2.0 : -0.6) * std::exp (-t);
                    in.setSample (0, n, (float) v);
                    in.setSample (1, n, (float) v);
                }
                centroid[i] = harmonicCentroid (process (p, in, sr), sr, 1.5, 2.5, 110.0);
            }
            check (centroid[1] > 1.4 * centroid[0], "a bright string stays brighter than a dull one: " + juce::String (centroid[1], 2) + " vs " + juce::String (centroid[0], 2));
        }

        // The held note is as steady as the string: no wobble in level.
        {
            InfiniteBowProcessor p;
            setParam (p, "mix", 100.0f);
            const auto out = process (p, singleNote (sr, 196.0, 5.0, 4.9), sr);
            double low = 1.0, high = 0.0;
            for (double t = 2.5; t < 4.4; t += 0.05) { const double r = rms (out, sr, t, t + 0.05); low = std::min (low, r); high = std::max (high, r); }
            check (high < 1.08 * low, "a held note is steady within " + db (high / low));
        }

        // The old note is let go at the pick, so two notes never sound at once.
        for (int sound : { 1, 2 })
        {
            InfiniteBowProcessor p;
            p.setSoundVersion (sound);
            setParam (p, "mix", 100.0f);
            juce::AudioBuffer<float> in (2, (int) (3.0 * sr));
            in.clear();
            addPluck (in, sr, 220.0, 0.05, 1.45, 0.5f);
            addPluck (in, sr, 329.63, 1.5, 1.4, 0.5f);
            const auto out = process (p, in, sr);
            const auto level = [&] (double hz) { double re = 0.0, im = 0.0; const int a = (int) (1.515 * sr), n = (int) (0.05 * sr);
                for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n), x = w * out.getSample (0, a + i), ph = juce::MathConstants<double>::twoPi * hz * i / sr; re += x * std::cos (ph); im += x * std::sin (ph); }
                return std::sqrt (re * re + im * im); };
            const double left = 20.0 * std::log10 (level (220.0) / level (329.63));
            check (sound == 1 ? left > 0.0 : left < -20.0, juce::String ("sound ") + PluginConfig::soundNames[sound] + ": just after a new pick the old note is " + juce::String (left, 0) + " dB against the new one");
        }

        // A string that fades keeps singing; one that is muted stops.
        {
            InfiniteBowProcessor p, q;
            for (auto* it : { &p, &q }) { setParam (*it, "mix", 100.0f); setParam (*it, "sensitivity", -30.0f); }
            juce::AudioBuffer<float> in (2, (int) (6.0 * sr));
            in.clear();
            addPluck (in, sr, 220.0, 0.05, 5.9, 0.4f, 3.0);
            const auto out = process (p, in, sr);
            check (rms (out, sr, 4.5, 5.0) > 0.5 * rms (out, sr, 2.0, 2.4), "a string that fades by itself keeps singing");
            const auto muted = process (q, singleNote (sr, 220.0, 5.0, 2.0), sr);
            check (rms (muted, sr, 4.0, 4.5) < 0.01 * rms (muted, sr, 1.5, 1.9), "a muted string stops");
        }
    }

    std::cout << "Rough input" << std::endl;
    {
        InfiniteBowProcessor p;
        setParam (p, "mix", 100.0f);
        juce::AudioBuffer<float> in (2, (int) (3.0 * sr));
        juce::Random random (7);
        for (int n = 0; n < in.getNumSamples(); ++n)
        {
            const float s = (random.nextFloat() * 2.0f - 1.0f) * 0.5f;
            in.setSample (0, n, s);
            in.setSample (1, n, s);
        }
        addPluck (in, sr, 110.0, 1.0, 1.0, 0.8f);
        addPluck (in, sr, 138.59, 1.0, 1.0, 0.8f);         // a chord on top of noise
        addPluck (in, sr, 164.81, 1.0, 1.0, 0.8f);
        const auto out = process (p, in, sr, 64);
        check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) < 4.0f,
               "noise and chords stay finite and bounded, peak " + db (out.getMagnitude (0, out.getNumSamples())));
    }

    std::cout << "State" << std::endl;
    {
        InfiniteBowProcessor a;
        setParam (a, "placement", 12.0f);
        setParam (a, "intensity", 77.0f);
        setParam (a, "swell", 1500.0f);
        setParam (a, "harmonic", 40.0f);
        setParam (a, "glide", 120.0f);
        setParam (a, "sensitivity", -38.0f);
        setParam (a, "release", 2000.0f);
        setParam (a, "output", -6.0f);
        setParam (a, "mix", 55.0f);
        setParam (a, "strings", 1.0f);
        a.setTooltipsEnabled (false);

        juce::MemoryBlock state;
        a.getStateInformation (state);

        InfiniteBowProcessor b;
        b.setStateInformation (state.getData(), (int) state.getSize());

        bool same = true;
        for (const char* id : { "placement", "intensity", "swell", "harmonic", "glide", "sensitivity", "release", "output", "mix", "strings" })
            same = same && std::abs (getParam (a, id) - getParam (b, id)) < 0.05f;

        check (same && ! b.getTooltipsEnabled(), "all settings and the Tooltips switch survive save and load ("
               + juce::String ((int) state.getSize()) + " bytes)");

        check (b.getSoundVersion() == PluginConfig::latestSound, "a new project plays the newest sound");
        a.setSoundVersion (1);
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (b.getSoundVersion() == 1, "a project on sound 1.1 stays on 1.1");
        a.setSoundVersion (0);
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (b.getSoundVersion() == 0, "a project on sound 1.0 stays on 1.0");
        {
            // A project saved before sound versions existed.
            auto old = a.apvts.copyState();
            old.removeProperty ("soundVersion", nullptr);
            juce::MemoryBlock before;
            juce::AudioProcessor::copyXmlToBinary (*old.createXml(), before);
            InfiniteBowProcessor d;
            d.setStateInformation (before.getData(), (int) before.getSize());
            check (d.getSoundVersion() == 0, "a project from before 1.1.0 plays sound 1.0");
        }

        auto* placement = b.apvts.getParameter ("placement");
        check (placement->getText (0.0f, 20) == "Bridge" && placement->getText (1.0f, 20) == "Neck",
               "Placement reads Bridge / Neck at its ends");
    }

    // Files to listen to and look at.
    if (outDir != juce::File())
    {
        outDir.createDirectory();
        std::cout << "Files" << std::endl;

        // A short phrase: A minor arpeggio, then a slide.
        juce::AudioBuffer<float> phrase (2, (int) (12.0 * sr));
        phrase.clear();
        const double notes[] = { 110.0, 130.81, 164.81, 220.0, 196.0, 164.81 };
        for (int i = 0; i < 6; ++i)
            addPluck (phrase, sr, notes[i], 0.1 + i * 1.6, 1.55, 0.5f);

        writeWav (outDir.getChildFile ("dry.wav"), phrase, sr);

        for (auto [name, placement, strings] : { std::tuple<const char*, float, float> { "neck", 90.0f, 0.0f },
                                                 { "bridge", 5.0f, 0.0f }, { "nylon", 70.0f, 1.0f } })
        {
            InfiniteBowProcessor p;
            setParam (p, "placement", placement);
            setParam (p, "strings", strings);
            setParam (p, "glide", 60.0f);
            writeWav (outDir.getChildFile (juce::String ("bowed-") + name + ".wav"), process (p, phrase, sr), sr);
        }

        if (inputWav.existsAsFile())
        {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();

            if (auto reader = std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (inputWav)))
            {
                juce::AudioBuffer<float> recording (2, (int) reader->lengthInSamples);
                reader->read (&recording, 0, recording.getNumSamples(), 0, true, true);
                InfiniteBowProcessor p;
                writeWav (outDir.getChildFile ("processed.wav"), process (p, recording, reader->sampleRate), reader->sampleRate);
            }
            else
            {
                check (false, "couldn't read " + inputWav.getFullPathName());
            }
        }

        // Screenshots while a note is sustaining.
        for (auto [fileName, strings] : { std::pair<const char*, float> { "editor.png", 0.0f }, { "editor-nylon.png", 1.0f } })
        {
            InfiniteBowProcessor p;
            setParam (p, "placement", 70.0f);
            setParam (p, "strings", strings);
            process (p, singleNote (sr, 110.0, 1.2, 1.15), sr);
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());

            for (auto* child : editor->getChildren())
                if (auto* view = dynamic_cast<StringView*> (child))
                    view->refresh();

            const auto snapshot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            const auto pngFile = outDir.getChildFile (fileName);
            pngFile.deleteFile();
            juce::FileOutputStream pngStream (pngFile);
            juce::PNGImageFormat png;
            check (pngStream.openedOk() && png.writeImageToStream (snapshot, pngStream), "wrote " + pngFile.getFullPathName());
        }
    }

    std::cout << (failures == 0 ? "All checks passed" : juce::String (failures) + " check(s) failed") << std::endl;
    return failures == 0 ? 0 : 1;
}
