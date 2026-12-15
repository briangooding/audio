// Headless checks for Wind Morph.
//
//   WindMorphRenderTest [output-dir]
//
// Checks every instrument's pitch and level across its range, smooth morphing
// (no dips, no clicks, nothing non-finite), the factory patches through the
// full processor, patch files, project state and both editor skins. Given an
// output directory it also writes demo recordings and screenshots there.

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
        if (! ok) ++failures;
    }

    double midiHz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

    /** Fundamental by a normalised difference function; the first dip close
        to the best one is the period (so a strong harmonic can't fool it). */
    double detectPitch (const std::vector<float>& x, int start, double sr, double expect)
    {
        const int maxLag = (int) (sr / (expect * 0.45)), minLag = juce::jmax (2, (int) (sr / (expect * 4.5)));
        const int window = (int) juce::jmin<double> (sr * 0.05, (double) x.size() - start - maxLag - 2);
        std::vector<double> c ((size_t) maxLag + 2, 1.0);
        double running = 0.0;
        for (int t = 1; t <= maxLag; ++t)
        {
            double s = 0.0;
            for (int i = 0; i < window; ++i)
            {
                const double v = x[(size_t) (start + i)] - x[(size_t) (start + i + t)];
                s += v * v;
            }
            running += s;
            c[(size_t) t] = s * t / (running > 0.0 ? running : 1.0);
        }
        double best = 1e9;
        for (int t = minLag; t < maxLag; ++t) best = juce::jmin (best, c[(size_t) t]);
        int lag = minLag;
        for (int t = minLag; t < maxLag; ++t)
            if (c[(size_t) t] < best + 0.05 && c[(size_t) t] <= c[(size_t) t - 1] && c[(size_t) t] <= c[(size_t) t + 1]) { lag = t; break; }
        const double a = c[(size_t) lag - 1], b = c[(size_t) lag], d = c[(size_t) lag + 1];
        const double off = (a - 2 * b + d) != 0.0 ? 0.5 * (a - d) / (a - 2 * b + d) : 0.0;
        return sr / (lag + off);
    }

    double rmsOf (const std::vector<float>& x, int start, int len)
    {
        double s = 0.0;
        for (int i = start; i < start + len; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
        return std::sqrt (s / len);
    }

    void writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sr)
    {
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        if (stream == nullptr)
            return;
        const auto options = juce::AudioFormatWriterOptions().withSampleRate (sr)
                                                              .withNumChannels (buffer.getNumChannels())
                                                              .withBitsPerSample (24);
        if (auto writer = wav.createWriterFor (stream, options))
            writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }

    //==========================================================================
    void testInstruments()
    {
        std::cout << "Instruments: pitch and level across each range (48 kHz)" << std::endl;
        const double sr = 48000.0;
        int notes = 0, bad = 0;

        for (const auto& def : wm::instrumentLibrary())
        {
            int instBad = 0;
            double worst = 0.0, quietest = 1.0, loudest = 0.0;
            juce::String detail;

            for (int n = def.lowNote; n <= def.highNote; n += 4)
            {
                auto p = def.params;
                p.vibDepth = 0.0f;   // steady pitch to measure
                p.scoop = 0.0f;
                wm::WindEngine e;
                e.prepare (sr);
                e.setInstruments (p, p);
                e.reset();
                e.noteOn (n, 0.8f);
                std::vector<float> out ((size_t) (sr * 0.9));
                for (size_t s = 0; s < out.size(); s += 256)
                    e.render (out.data() + s, (int) juce::jmin<size_t> (256, out.size() - s));

                const double rms = rmsOf (out, (int) (sr * 0.6), (int) (sr * 0.25));
                const double cents = 1200.0 * std::log2 (detectPitch (out, (int) (sr * 0.6), sr, midiHz (n)) / midiHz (n));
                ++notes;
                quietest = juce::jmin (quietest, rms);
                loudest = juce::jmax (loudest, rms);
                if (rms < 0.03 || std::abs (cents) > 12.0)
                {
                    ++instBad;
                    detail << " " << juce::MidiMessage::getMidiNoteName (n, true, true, 4) << "=" << juce::String (cents, 0) << "c";
                }
                else
                    worst = juce::jmax (worst, std::abs (cents));
            }

            bad += instBad;
            std::cout << "        " << juce::String (def.name).paddedRight (' ', 12) << " level " << juce::String (quietest, 2) << "-"
                      << juce::String (loudest, 2) << "  worst " << juce::String (worst, 1) << " cents"
                      << (instBad > 0 ? "  off:" + detail : juce::String()) << std::endl;
            check (instBad <= 1, juce::String (def.name) + " plays in tune");
        }

        check (bad * 100 <= notes * 2, "at least 98% of " + juce::String (notes) + " notes in tune (" + juce::String (bad) + " off)");
    }

    void testMorphs()
    {
        std::cout << "Morphing: a held note while the morph sweeps A to B and back" << std::endl;
        const double sr = 48000.0;

        for (const auto& fp : wm::factoryPatches())
        {
            if (juce::String (fp.category) != "Morphs")
                continue;

            const auto& lib = wm::instrumentLibrary();
            const auto& a = lib[(size_t) wm::findInstrument (fp.instrumentA)];
            const auto& b = lib[(size_t) wm::findInstrument (fp.instrumentB)];
            const int note = (juce::jmax (a.lowNote, b.lowNote) + juce::jmin (a.highNote, b.highNote)) / 2;

            wm::WindEngine e;
            e.prepare (sr);
            e.setInstruments (a.params, b.params);
            e.setMorph (0.0f);
            e.reset();
            e.noteOn (note, 0.8f);

            const int total = (int) (sr * 6.0), block = 128;
            std::vector<float> out ((size_t) total);
            for (int s = 0; s < total; s += block)
            {
                const double t = (double) s / sr;   // hold A 1 s, sweep to B over 2 s, back over 2 s
                const float m = t < 1.0 ? 0.0f : t < 3.0 ? (float) ((t - 1.0) / 2.0) : t < 5.0 ? (float) (1.0 - (t - 3.0) / 2.0) : 0.0f;
                e.setMorph (m);
                e.render (out.data() + s, juce::jmin (block, total - s));
            }

            bool finite = true;
            float peak = 0.0f;
            for (auto v : out) { finite = finite && std::isfinite (v); peak = juce::jmax (peak, std::abs (v)); }

            // Loudness in 40 ms windows through the sweep: no hole, no jump.
            const int w = (int) (sr * 0.04);
            double lo = 1e9, hi = 0.0, worstStep = 0.0, prev = -1.0;
            for (int s = (int) (sr * 0.8); s + w < (int) (sr * 5.2); s += w)
            {
                const double r = rmsOf (out, s, w);
                lo = juce::jmin (lo, r);
                hi = juce::jmax (hi, r);
                if (prev > 0.0) worstStep = juce::jmax (worstStep, std::abs (20.0 * std::log10 (r / prev)));
                prev = r;
            }

            const double swing = 20.0 * std::log10 (hi / juce::jmax (lo, 1e-9));
            std::cout << "        " << juce::String (fp.name).paddedRight (' ', 22) << " note " << juce::MidiMessage::getMidiNoteName (note, true, true, 4)
                      << "  level " << juce::String (lo, 2) << "-" << juce::String (hi, 2) << " (" << juce::String (swing, 1)
                      << " dB)  largest 40 ms step " << juce::String (worstStep, 1) << " dB" << std::endl;
            check (finite && peak < 2.0f && lo > 0.05 && swing < 9.0 && worstStep < 3.0, juce::String (fp.name) + " morphs smoothly");
        }
    }

    //==========================================================================
    juce::AudioBuffer<float> play (WindMorphProcessor& proc, double sr, const std::vector<std::array<double, 4>>& notes,
                                   double seconds, std::function<void (double, WindMorphProcessor&)> automation = {})
    {
        // notes: start, length, note, velocity
        const int block = 256, total = (int) (sr * seconds);
        juce::AudioBuffer<float> out (2, total), buf (2, block);

        for (int s = 0; s < total; s += block)
        {
            const int n = juce::jmin (block, total - s);
            buf.setSize (2, n, false, false, true);
            juce::MidiBuffer midi;
            for (const auto& nt : notes)
            {
                const int on = (int) (nt[0] * sr), off = (int) ((nt[0] + nt[1]) * sr);
                if (on >= s && on < s + n)   midi.addEvent (juce::MidiMessage::noteOn (1, (int) nt[2], (float) nt[3]), on - s);
                if (off >= s && off < s + n) midi.addEvent (juce::MidiMessage::noteOff (1, (int) nt[2]), off - s);
            }
            if (automation)
                automation ((double) s / sr, proc);
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, s, buf, ch, 0, n);
        }
        return out;
    }

    void testProcessor (const juce::File& outDir)
    {
        std::cout << "Processor: every factory patch plays" << std::endl;
        const double sr = 48000.0;
        WindMorphProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, 256);
        proc.prepareToPlay (sr, 256);

        const auto& patches = wm::factoryPatches();
        check (proc.getNumPrograms() == (int) patches.size(), juce::String (patches.size()) + " factory patches offered as programs");

        bool allPlay = true;
        float loudestPeak = 0.0f;
        for (size_t i = 0; i < patches.size(); ++i)
        {
            proc.setCurrentProgram ((int) i);
            const auto& def = wm::instrumentLibrary()[(size_t) wm::findInstrument (patches[i].instrumentA)];
            const int note = (def.lowNote + def.highNote) / 2;
            auto out = play (proc, sr, { { 0.0, 0.8, (double) note, 0.8 } }, 1.6);
            const float rms = out.getRMSLevel (0, (int) (sr * 0.3), (int) (sr * 0.4));
            const float peak = out.getMagnitude (0, out.getNumSamples());
            loudestPeak = juce::jmax (loudestPeak, peak);
            const bool ok = rms > 0.02f && peak <= 1.0f && std::isfinite (rms) && proc.getPatchName() == patches[i].name;
            std::cout << "        " << juce::String (patches[i].name).paddedRight (' ', 22) << " rms " << juce::String (rms, 3)
                      << "  peak " << juce::String (peak, 3) << std::endl;
            if (! ok)
                std::cout << "        " << patches[i].name << ": rms " << rms << " peak " << peak << std::endl;
            allPlay = allPlay && ok;
        }
        check (allPlay, "all factory patches sound, under full scale");
        check (loudestPeak < 0.9f, "headroom: loudest patch peaks at " + juce::String (loudestPeak, 2) + " (limiter starts at 0.9)");

        // Mono legato: overlapping notes slide without a new attack.
        proc.setCurrentProgram (5);   // Duduk
        auto legato = play (proc, sr, { { 0.0, 0.6, 62, 0.8 }, { 0.5, 0.6, 65, 0.8 } }, 1.4);
        const float before = legato.getRMSLevel (0, (int) (sr * 0.40), (int) (sr * 0.08));
        const float during = legato.getRMSLevel (0, (int) (sr * 0.50), (int) (sr * 0.08));
        check (during > before * 0.6f, "legato notes slur without dropping out");

        // Mod wheel moves the morph.
        proc.loadFactoryPatch (23);   // Dizi to Xiao, morph 50%, wheel 50%
        juce::MidiBuffer wheel;
        wheel.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0);
        juce::AudioBuffer<float> tmp (2, 256);
        for (int i = 0; i < 200; ++i) { proc.processBlock (tmp, wheel); wheel.clear(); }
        check (proc.getHeardMorph() > 0.95f, "mod wheel pushes the morph towards B");
        juce::MidiBuffer back;
        back.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), 0);
        for (int i = 0; i < 200; ++i) { proc.processBlock (tmp, back); back.clear(); }

        if (outDir == juce::File())
            return;

        // Demo recordings: a short phrase per patch, and morph sweeps.
        std::cout << "Writing demos to " << outDir.getFullPathName() << std::endl;
        outDir.createDirectory();

        const std::vector<std::pair<juce::String, int>> demos {
            { "Dizi", 74 }, { "Xiao", 62 }, { "Duduk", 57 }, { "Shakuhachi", 64 }, { "Suona", 69 }, { "Bansuri", 64 },
            { "Hulusi", 64 }, { "Ney", 62 }, { "Flute", 72 }, { "Clarinet", 58 }, { "Oboe", 67 }, { "Alto Sax", 60 }, { "Trumpet", 64 },
            { "French Horn", 53 }
        };
        for (const auto& [name, root] : demos)
        {
            for (size_t i = 0; i < patches.size(); ++i)
                if (name == patches[i].name)
                    proc.setCurrentProgram ((int) i);

            // A pentatonic phrase with a slur, a long note and a tongued repeat.
            const int r = root;
            const std::vector<std::array<double, 4>> phrase {
                { 0.0, 0.55, (double) r, 0.75 }, { 0.5, 0.55, (double) r + 2, 0.8 }, { 1.0, 0.45, (double) r + 4, 0.85 },
                { 1.5, 1.6, (double) r + 7, 0.9 }, { 3.3, 0.45, (double) r + 4, 0.7 }, { 3.8, 0.35, (double) r + 2, 0.7 },
                { 4.25, 1.9, (double) r, 0.8 } };
            writeWav (outDir.getChildFile ("demo-" + name.toLowerCase().replaceCharacter (' ', '-') + ".wav"),
                      play (proc, sr, phrase, 7.5), sr);
        }

        for (const auto& [patchName, note] : std::vector<std::pair<juce::String, int>> {
                 { "Dizi to Xiao", 69 }, { "Duduk to Clarinet", 62 }, { "Suona to Trumpet", 67 }, { "Flute to Shakuhachi", 69 },
                 { "Xiao to French Horn", 62 } })
        {
            for (size_t i = 0; i < patches.size(); ++i)
                if (patchName == patches[i].name)
                    proc.setCurrentProgram ((int) i);

            auto* morph = proc.apvts.getParameter ("morph");
            auto out = play (proc, sr, { { 0.0, 7.5, (double) note, 0.85 } }, 9.0,
                             [morph] (double t, WindMorphProcessor&)
                             {
                                 const double m = t < 1.0 ? 0.0 : t < 4.0 ? (t - 1.0) / 3.0 : t < 7.0 ? 1.0 - (t - 4.0) / 3.0 : 0.0;
                                 morph->setValueNotifyingHost ((float) m);
                             });
            writeWav (outDir.getChildFile ("morph-" + patchName.toLowerCase().replace (" to ", "-to-").replaceCharacter (' ', '-') + ".wav"), out, sr);
        }
    }

    //==========================================================================
    void testPatchesAndState()
    {
        std::cout << "Patches and project state" << std::endl;
        WindMorphProcessor proc;
        proc.prepareToPlay (48000.0, 256);

        proc.loadFactoryPatch (5);   // Duduk
        proc.loadInstrument (1, wm::findInstrument ("Suona"));
        proc.apvts.getParameter ("morph")->setValueNotifyingHost (0.37f);
        proc.apvts.getParameter ("a_scoop")->setValueNotifyingHost (0.81f);
        proc.apvts.getParameter ("playMode")->setValueNotifyingHost (1.0f);
        check (proc.isSlotEdited (0) && ! proc.isSlotEdited (1), "an edited slot is marked edited");

        auto snapshot = [&proc]
        {
            std::map<juce::String, float> v;
            for (auto* p : proc.getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
                    v[r->getParameterID()] = r->getValue();
            return v;
        };
        const auto saved = snapshot();

        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Wind Morph Test Patch.wmpatch");
        check (proc.savePatch (file), "patch saves");
        check (proc.getPatchName() == "Wind Morph Test Patch", "saved patch name shows");

        proc.loadFactoryPatch (0);
        check (snapshot() != saved, "loading another patch changes the settings");
        check (proc.loadPatch (file), "patch loads");

        bool same = true;
        for (const auto& [paramId, value] : snapshot())
            same = same && std::abs (saved.at (paramId) - value) < 1.0e-4f;
        check (same, "every setting comes back from the patch file");
        check (proc.getSlotName (0) == "Duduk" && proc.getSlotName (1) == "Suona", "instrument names come back from the patch file");

        const auto junk = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("not-a-patch.wmpatch");
        junk.replaceWithText ("<SomethingElse/>");
        check (! proc.loadPatch (junk), "a file that isn't a patch is refused");
        junk.deleteFile();
        file.deleteFile();

        // DAW project state.
        proc.setDarkMode (true);
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        WindMorphProcessor other;
        other.setStateInformation (state.getData(), (int) state.getSize());
        bool restored = true;
        for (auto* p : other.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
                restored = restored && std::abs (saved.at (r->getParameterID()) - r->getValue()) < 1.0e-4f;
        check (restored && other.getPatchName() == "Wind Morph Test Patch" && other.isDarkMode(), "project state restores settings, patch name and skin");
        proc.setDarkMode (false);
    }

    void testEditor (const juce::File& outDir)
    {
        std::cout << "Editor" << std::endl;
        WindMorphProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        proc.loadFactoryPatch (23);   // Dizi to Xiao

        // Some signal for the scope.
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 74, 0.8f), 0);
        for (int i = 0; i < 100; ++i) { proc.processBlock (buf, midi); midi.clear(); }

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* editor = dynamic_cast<WindMorphEditor*> (ed.get());
        check (editor != nullptr && editor->getWidth() == WindMorphEditor::baseWidth, "editor opens at its design size");

        for (bool dark : { false, true })
        {
            editor->setDarkMode (dark);
            const auto shot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            check (shot.isValid(), juce::String (dark ? "dark" : "creamsicle") + " skin draws");
            if (outDir != juce::File())
            {
                juce::PNGImageFormat png;
                juce::FileOutputStream s (outDir.getChildFile (juce::String ("editor-") + (dark ? "dark" : "creamsicle") + ".png"));
                if (s.openedOk()) { s.setPosition (0); s.truncate(); png.writeImageToStream (shot, s); }
            }
        }
        editor->setDarkMode (false);

        editor->setSize (WindMorphEditor::baseWidth * 3 / 4, WindMorphEditor::baseHeight * 3 / 4);
        check (editor->createComponentSnapshot (editor->getLocalBounds()).isValid(), "editor scales down");
        ed.reset();
    }
}

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File();

    testInstruments();
    testMorphs();
    testProcessor (outDir);
    testPatchesAndState();
    testEditor (outDir);

    std::cout << (failures == 0 ? "ALL OK" : juce::String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
