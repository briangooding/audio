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
    int tableSound = 9;   // which sound's filters setUp uses

    /** The engine as a version plays it: plain, with Wind Morph 2's realism, or with Wind Morph 3's Eastern playing. */
    wm::PerformanceParams perfFor (int version)
    {
        wm::PerformanceParams perf;
        perf.enhanced = version >= 2;
        perf.eastern = version >= 3;
        perf.measured = perf.living = version >= 7;   // 7: sound 1.6, 8: sound 1.7, 9: sound 1.8, 10: sound 1.9
        perf.tongued = version >= 8;
        perf.poised = version >= 9;
        perf.dynamics = version >= 10;
        tableSound = version >= 12 ? 11 : version >= 11 ? 10 : 9;   // 11: sound 1.10, 12: sound 1.11
        perf.openPipe = version >= 12;
        perf.drone = 0.0f;   // a drone would confuse the pitch measurements
        return perf;
    }

    void setUp (wm::WindEngine& e, const wm::InstrumentDef& a, const wm::InstrumentDef& b, const wm::PerformanceParams& perf,
                const wm::InstrumentParams* pa = nullptr, const wm::InstrumentParams* pb = nullptr)
    {
        e.setInstruments (pa != nullptr ? *pa : a.params, pb != nullptr ? *pb : b.params);
        e.setPerformance (perf);
        e.setTraditions (wm::findTradition (a.name), wm::findTradition (b.name));
        if (perf.living)
            e.setRadiations (wm::findRadiation (a.name, perf.dynamics ? tableSound : 6), wm::findRadiation (b.name, perf.dynamics ? tableSound : 6));
    }

    void testInstruments (int version = 1)
    {
        std::cout << "Instruments: pitch and level across each range (48 kHz)"
                  << (version >= 12 ? ", on sound 1.11" : version >= 11 ? ", on sound 1.10" : version >= 10 ? ", on sound 1.9" : version >= 9 ? ", on sound 1.8" : version >= 8 ? ", on sound 1.7" : version >= 7 ? ", on sound 1.6" : version >= 3 ? ", with Eastern playing" : "") << std::endl;
        const auto perf = perfFor (version);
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
                if (version > 1)
                    setUp (e, def, def, perf, &p, &p);
                else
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

    void testMorphs (int version = 1)
    {
        std::cout << "Morphing: a held note while the morph sweeps A to B and back"
                  << (version >= 12 ? ", on sound 1.11" : version >= 11 ? ", on sound 1.10" : version >= 10 ? ", on sound 1.9" : version >= 9 ? ", on sound 1.8" : version >= 8 ? ", on sound 1.7" : version >= 7 ? ", on sound 1.6" : version >= 3 ? ", with Eastern playing" : "") << std::endl;
        const auto perf = perfFor (version);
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
            if (version > 1)
                setUp (e, a, b, perf);
            else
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


#if WM_VARIANT >= 1
    //==========================================================================
    /** A made-up "recording": a steady note with a breathy attack, written as a WAV. */
    void writeTestRecording (const juce::File& file, double hz, double sr)
    {
        juce::AudioBuffer<float> b (1, (int) (sr * 1.8));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const double env = juce::jmin (1.0, t / 0.06) * (t > 1.6 ? (1.8 - t) / 0.2 : 1.0);
            double v = 0.0;
            for (int h = 1; h <= 7; ++h)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * hz * h * t) / h;
            b.setSample (0, i, (float) (0.3 * env * v * (1.0 + 0.02 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t))));
        }
        writeWav (file, b, sr);
    }

    void testVersion2()
    {
        std::cout << "Wind Morph 2: instruments on and off, reference recordings" << std::endl;
        const double sr = 48000.0;

        // Switching an instrument off plays the other one alone, whatever the morph is.
        {
            WindMorphProcessor proc;
            proc.setRateAndBufferSizeDetails (sr, 256);
            proc.prepareToPlay (sr, 256);
            proc.loadFactoryPatch (23);   // Dizi to Xiao
            proc.apvts.getParameter ("morph")->setValueNotifyingHost (0.8f);
            proc.apvts.getParameter ("morphWheel")->setValueNotifyingHost (0.5f);   // 0.0 in -1..1

            auto settle = [&proc] { juce::AudioBuffer<float> t (2, 256); juce::MidiBuffer m; for (int i = 0; i < 120; ++i) proc.processBlock (t, m); };
            proc.setSlotOn (1, false);
            settle();
            check (proc.getHeardMorph() < 0.01f && ! proc.isSlotOn (1) && proc.isSlotOn (0), "with B off the sound is A alone, whatever the morph says");
            proc.setSlotOn (0, false);   // A is the only one on, so switching it off turns B on
            settle();
            check (proc.isSlotOn (1) && ! proc.isSlotOn (0) && proc.getHeardMorph() > 0.99f, "switching off the only instrument that is on turns the other on; the sound is B alone");
            auto out = play (proc, sr, { { 0.0, 0.8, 74, 0.8 } }, 1.2);
            check (out.getRMSLevel (0, (int) (sr * 0.3), (int) (sr * 0.4)) > 0.02f, "B on its own sounds");

            // A patch from Wind Morph 1 knows nothing of the switches, so it turns both on.
            const auto old = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("v1-patch.wmpatch");
            old.replaceWithText ("<WindMorphPatch version=\"1\" instrumentA=\"Dizi\" instrumentB=\"Xiao\"/>");
            check (proc.loadPatch (old) && proc.isSlotOn (0) && proc.isSlotOn (1), "a Wind Morph 1 patch loads and turns both instruments on");
            old.deleteFile();
        }

        // Reference recordings.
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("wm-test-recordings");
            folder.deleteRecursively();
            folder.createDirectory();
            writeTestRecording (folder.getChildFile ("Test_C4.wav"), midiHz (60), sr);
            writeTestRecording (folder.getChildFile ("Test_G4.wav"), midiHz (67), 44100.0);
            folder.getChildFile ("notes.txt").replaceWithText ("not audio");

            WindMorphProcessor proc;
            proc.setRateAndBufferSizeDetails (sr, 256);
            proc.prepareToPlay (sr, 256);
            proc.loadFactoryPatch (0);   // Dizi
#if WM_VARIANT >= 3
            proc.apvts.getParameter ("range")->setValueNotifyingHost (1.0f);   // D4 is below a real dizi; play it anyway
#endif
            proc.setReferenceFolder (0, folder);
            check (proc.waitForReferences (20000), "recordings finish loading");
            const auto info = proc.getReferenceInfo (0);
            check (info.numSamples == 2 && info.customFolder, "two recordings found; the text file is ignored");

            auto level = [&] (float on, float mix, int note)
            {
                proc.apvts.getParameter ("a_refOn")->setValueNotifyingHost (on);
                proc.apvts.getParameter ("a_refMix")->setValueNotifyingHost (mix);
                auto out = play (proc, sr, { { 0.0, 1.6, (double) note, 0.8 } }, 2.2);
                std::vector<float> x ((size_t) out.getNumSamples());
                for (int i = 0; i < out.getNumSamples(); ++i) x[(size_t) i] = out.getSample (0, i);
                return std::make_pair (rmsOf (x, (int) (sr * 0.9), (int) (sr * 0.5)), x);
            };

            level (0.0f, 1.0f, 62);   // the model learns each note's tuning on first play; start from there
            const auto model = level (0.0f, 1.0f, 62);
            const auto ref = level (1.0f, 1.0f, 62);
            const auto half = level (1.0f, 0.5f, 62);
            // Vibrato, drift and breath make single takes of the model differ by up to 8%, so compare averages.
            double before = model.first, after = 0.0;
            const auto off = level (0.0f, 1.0f, 62);
            after = off.first;
            for (int take = 1; take < 5; ++take) after += level (0.0f, 1.0f, 62).first;
            {
                WindMorphProcessor alone;   // never had a recording switched on
                alone.setRateAndBufferSizeDetails (sr, 256);
                alone.prepareToPlay (sr, 256);
                alone.loadFactoryPatch (0);
#if WM_VARIANT >= 3
                alone.apvts.getParameter ("range")->setValueNotifyingHost (1.0f);
#endif
                before = 0.0;
                for (int take = 0; take < 6; ++take)
                {
                    const auto out = play (alone, sr, { { 0.0, 1.6, 62.0, 0.8 } }, 2.2);
                    if (take == 0) continue;   // it learns the note's tuning first
                    std::vector<float> x (out.getReadPointer (0), out.getReadPointer (0) + out.getNumSamples());
                    before += rmsOf (x, (int) (sr * 0.9), (int) (sr * 0.5));
                }
            }
            before /= 5.0;
            after /= 5.0;
            std::cout << "        model " << juce::String (model.first, 3) << "  recordings only " << juce::String (ref.first, 3)
                      << "  half and half " << juce::String (half.first, 3) << std::endl;
            check (ref.first > 0.02 && ref.first > model.first * 0.4 && ref.first < model.first * 2.5, "recordings alone sound, at about the model's loudness");
            check (half.first > model.first * 0.6 && half.first < model.first * 1.8, "blending both doesn't dip or jump in level");
            std::cout << "        Reference off again " << juce::String (after, 3) << ", never on " << juce::String (before, 3) << " (averages of 5)" << std::endl;
            check (std::abs (after - before) < 0.05 * before, "Reference off is the model alone");
            const double hz = detectPitch (ref.second, (int) (sr * 1.0), sr, midiHz (62));
            check (std::abs (1200.0 * std::log2 (hz / midiHz (62))) < 10.0, "a recording plays in tune on a note it wasn't recorded at");

            // Changing the instrument looks in that instrument's own folder.
            proc.setReferenceFolder (0, juce::File());
            proc.loadInstrument (0, wm::findInstrument ("Duduk"));
            check (proc.waitForReferences (20000) && proc.getReferenceInfo (0).numSamples == 0 && ! proc.getReferenceInfo (0).customFolder,
                   "back on the default folder, an instrument with no recordings stays on the model");
            folder.deleteRecursively();
        }
    }
#endif


#if WM_VARIANT >= 2
    //==========================================================================
    /** Renders one instrument through the engine; `script` is called before each 32-sample block. */
    std::vector<float> renderEngine (const wm::InstrumentDef& def, const wm::PerformanceParams& perf, double seconds,
                                     const std::function<void (double, wm::WindEngine&)>& script, wm::InstrumentParams* override = nullptr)
    {
        const double sr = 48000.0;
        wm::WindEngine e;
        e.prepare (sr);
        setUp (e, def, def, perf, override, override);
        e.reset();
        std::vector<float> out ((size_t) (sr * seconds));
        for (size_t s = 0; s < out.size(); s += 32)
        {
            script ((double) s / sr, e);
            e.render (out.data() + s, (int) juce::jmin<size_t> (32, out.size() - s));
        }
        return out;
    }

    const wm::InstrumentDef& instrument (const char* name) { return wm::instrumentLibrary()[(size_t) wm::findInstrument (name)]; }

    /** Average harmonic number of the tone (spectral centroid in units of the fundamental). */
    double harmonicCentroid (const std::vector<float>& x, int start, int len, double sr, double f0)
    {
        double e = 0.0, d = 0.0;
        for (int i = start; i < start + len; ++i)
        {
            e += (double) x[(size_t) i] * x[(size_t) i];
            const double v = x[(size_t) i] - x[(size_t) i - 1];
            d += v * v;
        }
        const double w = 2.0 * std::asin (0.5 * std::sqrt (d / juce::jmax (e, 1e-12)));   // rms frequency, radians per sample
        return w * sr / (2.0 * juce::MathConstants<double>::pi * f0);
    }

    /** Magnitude of one frequency (Goertzel), normalised to the length. */
    double toneAt (const std::vector<float>& x, int start, int len, double sr, double hz)
    {
        const double k = 2.0 * std::cos (2.0 * juce::MathConstants<double>::pi * hz / sr);
        double s1 = 0.0, s2 = 0.0;
        for (int i = start; i < start + len; ++i)
        {
            const double s0 = x[(size_t) i] + k * s1 - s2;
            s2 = s1; s1 = s0;
        }
        return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - k * s1 * s2)) * 2.0 / len;
    }

    void testVersion3()
    {
        std::cout << "Wind Morph 3: Eastern playing" << std::endl;
        const double sr = 48000.0;
        auto east = perfFor (3);
        auto plain = perfFor (2);

        // Western instruments sound exactly as in Wind Morph 2.
        {
            bool same = true;
            for (const char* name : { "Flute", "Clarinet", "Trumpet", "Alto Sax" })
            {
                const auto& def = instrument (name);
                const int n = (def.lowNote + def.highNote) / 2;
                auto phrase = [n] (double t, wm::WindEngine& e)
                {
                    if (t == 0.0) e.noteOn (n, 0.8f);
                    if (std::abs (t - 0.5) < 0.0003) e.noteOn (n + 2, 0.8f);
                    if (std::abs (t - 1.0) < 0.0003) e.noteOff (n + 2);
                };
                const auto a = renderEngine (def, plain, 1.4, phrase), b = renderEngine (def, east, 1.4, phrase);
                same = same && a == b;
            }
            check (same, "western instruments are bit-identical to Wind Morph 2 with Eastern playing on");
        }

        // Half-holed notes: the shakuhachi's meri notes are darker and softer than its open ones.
        {
            const auto& shaku = instrument ("Shakuhachi");
            auto p = shaku.params;
            p.vibDepth = 0.0f; p.scoop = 0.0f;
            auto hold = [] (int note) { return [note] (double t, wm::WindEngine& e) { if (t == 0.0) e.noteOn (note, 0.8f); }; };
            auto veiled = east, open = east;
            veiled.tradition = 1.0f; open.tradition = 0.0f;
            const int meri = 63;   // D#4: a meri note on a D shakuhachi
            const auto a = renderEngine (shaku, open, 1.0, hold (meri), &p), b = renderEngine (shaku, veiled, 1.0, hold (meri), &p);
            const double ca = harmonicCentroid (a, (int) (sr * 0.5), (int) (sr * 0.4), sr, midiHz (meri));
            const double cb = harmonicCentroid (b, (int) (sr * 0.5), (int) (sr * 0.4), sr, midiHz (meri));
            const double la = rmsOf (a, (int) (sr * 0.5), (int) (sr * 0.4)), lb = rmsOf (b, (int) (sr * 0.5), (int) (sr * 0.4));
            const auto c = renderEngine (shaku, open, 1.0, hold (62), &p), d = renderEngine (shaku, veiled, 1.0, hold (62), &p);
            const double same = std::abs (rmsOf (c, (int) (sr * 0.5), (int) (sr * 0.4)) / rmsOf (d, (int) (sr * 0.5), (int) (sr * 0.4)) - 1.0);
            std::cout << "        shakuhachi D#4 brightness " << juce::String (ca, 2) << " -> " << juce::String (cb, 2)
                      << " harmonics, level " << juce::String (20.0 * std::log10 (lb / la), 1) << " dB; open D4 level change "
                      << juce::String (same * 100.0, 1) << "%" << std::endl;
            check (cb < ca * 0.95 && lb < la, "a half-holed (meri) note is darker and softer");
            check (same < 0.02, "an open note is not veiled");
            const double cents = 1200.0 * std::log2 (detectPitch (b, (int) (sr * 0.6), sr, midiHz (meri)) / midiHz (meri));
            check (std::abs (cents) < 12.0, "a half-holed note stays in tune (" + juce::String (cents, 1) + " cents)");
        }

        // Traditional intonation: the ney's B over a G tonic is a neutral third, about 30 cents low.
        {
            const auto& ney = instrument ("Ney");
            auto p = ney.params;
            p.vibDepth = 0.0f; p.scoop = 0.0f;
            auto trad = east;
            trad.traditionalTuning = true;
            auto hold = [] (double t, wm::WindEngine& e) { if (t == 0.0) e.noteOn (71, 0.8f); };
            const auto a = renderEngine (ney, east, 1.0, hold, &p), b = renderEngine (ney, trad, 1.0, hold, &p);
            const double ce = 1200.0 * std::log2 (detectPitch (a, (int) (sr * 0.6), sr, midiHz (71)) / midiHz (71));
            const double ct = 1200.0 * std::log2 (detectPitch (b, (int) (sr * 0.6), sr, midiHz (71)) / midiHz (71));
            std::cout << "        ney B4: equal " << juce::String (ce, 1) << " cents, traditional " << juce::String (ct, 1) << " cents" << std::endl;
            check (std::abs (ce) < 10.0 && std::abs (ct + 30.0) < 10.0, "traditional tuning plays the ney's neutral third, equal tuning doesn't");

            auto onC = trad;
            onC.tonic = 7;   // the same tonic chosen explicitly: no change
            const auto c = renderEngine (ney, onC, 1.0, hold, &p);
            check (c == b, "choosing the instrument's own key as the tonic changes nothing");
        }

        // Grace notes: the duduk flicks up to the next note before landing.
        {
            const auto& duduk = instrument ("Duduk");
            auto full = east;
            full.tradition = 1.0f;
            int graced = 0, landed = 0;
            const int tries = 12;
            for (int k = 0; k < tries; ++k)
            {
                wm::WindEngine e;
                e.prepare (sr);
                setUp (e, duduk, duduk, full);
                std::vector<float> buf (32);
                for (int skip = 0; skip < k; ++skip)   // a different draw each time
                {
                    e.noteOn (60, 0.8f);
                    e.render (buf.data(), 32);
                    e.noteOff (60);
                    for (int i = 0; i < 300; ++i) e.render (buf.data(), 32);
                }
                e.noteOn (64, 0.8f);
                float highest = 0.0f;
                for (int i = 0; i < (int) (sr * 0.5 / 32); ++i)
                {
                    e.render (buf.data(), 32);
                    if (i < (int) (sr * 0.03 / 32)) highest = juce::jmax (highest, e.getVoice (0).getCurrentFrequency());
                }
                graced += highest > (float) midiHz (64) * 1.025f ? 1 : 0;   // at least most of a semitone up
                landed += std::abs (12.0 * std::log2 (e.getVoice (0).getCurrentFrequency() / midiHz (64))) < 0.5 ? 1 : 0;
            }
            std::cout << "        duduk: " << graced << " of " << tries << " notes had a grace note" << std::endl;
            check (graced >= 2 && graced <= tries - 2, "some, not all, duduk notes start with a grace note");
            check (landed == tries, "every graced note lands on its own pitch");

            auto none = east;
            none.tradition = 0.0f;
            wm::WindEngine e;
            e.prepare (sr);
            setUp (e, duduk, duduk, none);
            std::vector<float> buf (32);
            bool clean = true;
            for (int k = 0; k < 8; ++k)
            {
                e.noteOn (64, 0.8f);
                for (int i = 0; i < 40; ++i) { e.render (buf.data(), 32); clean = clean && e.getVoice (0).getCurrentFrequency() < midiHz (64) * 1.025; }
                e.noteOff (64);
                for (int i = 0; i < 300; ++i) e.render (buf.data(), 32);
            }
            check (clean, "Tradition 0% plays no grace notes");
        }

        // Enbai: a hichiriki slur swings below the note it goes to.
        {
            const auto& hichi = instrument ("Hichiriki");
            auto lowest = [&] (float tradition)
            {
                auto perf = east;
                perf.tradition = tradition;
                wm::WindEngine e;
                e.prepare (sr);
                setUp (e, hichi, hichi, perf);
                std::vector<float> buf (32);
                e.noteOn (71, 0.8f);
                for (int i = 0; i < 400; ++i) e.render (buf.data(), 32);
                e.noteOn (69, 0.8f);   // legato, down a tone
                float low = 1e9f;
                for (int i = 0; i < 2400; ++i) { e.render (buf.data(), 32); low = juce::jmin (low, e.getVoice (0).getCurrentFrequency()); }
                const float end = e.getVoice (0).getCurrentFrequency();
                return std::make_pair (12.0 * std::log2 (low / midiHz (69)), 12.0 * std::log2 (end / midiHz (69)));
            };
            const auto with = lowest (1.0f), without = lowest (0.0f);
            std::cout << "        hichiriki slur B4 to A4 dips to " << juce::String (with.first, 2) << " semitones (plain "
                      << juce::String (without.first, 2) << ")" << std::endl;
            check (with.first < -0.4 && without.first > -0.15 && std::abs (with.second) < 0.1, "a hichiriki slur swings in from below and settles (enbai)");
        }

        // Free reeds hold their pitch when blown harder.
        {
            const auto& hulusi = instrument ("Hulusi");
            auto bend = [&] (const wm::PerformanceParams& perf)
            {
                std::array<float, 2> hz {};
                for (int k = 0; k < 2; ++k)
                {
                    wm::WindEngine e;
                    e.prepare (sr);
                    setUp (e, hulusi, hulusi, perf);
                    std::vector<float> buf (32);
                    e.noteOn (67, k == 0 ? 0.2f : 1.0f);
                    for (int i = 0; i < 900; ++i) e.render (buf.data(), 32);
                    hz[(size_t) k] = e.getVoice (0).getCurrentFrequency();
                }
                return 1200.0 * std::log2 (hz[1] / hz[0]);
            };
            const double reed = bend (plain), free = bend (east);
            std::cout << "        hulusi soft to loud: " << juce::String (reed, 1) << " cents as a beating reed, "
                      << juce::String (free, 1) << " as a free reed" << std::endl;
            check (std::abs (free) < 0.3 * std::abs (reed), "a free reed's pitch barely moves with the breath");
        }

        // The hulusi's drone pipe sounds its key note under the melody.
        {
            const auto& hulusi = instrument ("Hulusi");
            auto withDrone = east;
            withDrone.drone = 1.0f;
            auto hold = [] (double t, wm::WindEngine& e) { if (t == 0.0) e.noteOn (72, 0.8f); };
            const auto a = renderEngine (hulusi, east, 1.2, hold), b = renderEngine (hulusi, withDrone, 1.2, hold);
            const int at = (int) (sr * 0.7), len = (int) (sr * 0.4);
            const double fa = toneAt (a, at, len, sr, midiHz (65)), fb = toneAt (b, at, len, sr, midiHz (65));
            const double la = rmsOf (a, at, len), lb = rmsOf (b, at, len);
            std::cout << "        hulusi C5: F4 drone " << juce::String (fa, 4) << " -> " << juce::String (fb, 4) << ", level "
                      << juce::String (20.0 * std::log10 (lb / la), 1) << " dB" << std::endl;
            check (fb > 5.0 * fa + 0.005 && lb < la * 1.6, "the drone sounds the key note, below the melody's level");

            auto tonicD = withDrone;
            tonicD.tonic = 2;
            const auto c = renderEngine (hulusi, tonicD, 1.2, hold);
            check (toneAt (c, at, len, sr, midiHz (62)) > 5.0 * toneAt (a, at, len, sr, midiHz (62)) + 0.005, "the drone follows the chosen tonic");
        }

        // Through the plugin: the new controls exist and a Wind Morph 2 patch loads.
        {
            WindMorphProcessor proc;
            proc.setRateAndBufferSizeDetails (sr, 256);
            proc.prepareToPlay (sr, 256);
            check (proc.apvts.getParameter ("tradition") != nullptr && proc.apvts.getParameter ("tuning") != nullptr
                   && proc.apvts.getParameter ("tonic") != nullptr && proc.apvts.getParameter ("drone") != nullptr,
                   "Tradition, Tuning, Tonic and Drone are parameters");
            proc.loadFactoryPatch (6);   // Hulusi
            check (proc.getTradition (0) == wm::findTradition ("Hulusi") && proc.getTradition (1) == wm::findTradition ("Bawu"),
                   "loading a patch picks up both instruments' traditions");
            proc.loadInstrument (1, wm::findInstrument ("Clarinet"));
            check (proc.getTradition (1) == nullptr, "a western instrument has no tradition");

            const auto old = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("v2-patch.wmpatch");
            old.replaceWithText ("<WindMorphPatch version=\"1\" instrumentA=\"Duduk\" instrumentB=\"Clarinet\"><PARAM id=\"a_on\" value=\"1\"/></WindMorphPatch>");
            check (proc.loadPatch (old) && proc.getTradition (0) == wm::findTradition ("Duduk"), "a Wind Morph 2 patch loads, with the duduk's tradition");
            old.deleteFile();

            proc.apvts.getParameter ("tuning")->setValueNotifyingHost (1.0f);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            WindMorphProcessor other;
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (other.apvts.getRawParameterValue ("tuning")->load() > 0.5f && other.getTradition (0) == wm::findTradition ("Duduk"),
                   "project state restores the tuning and the traditions");
        }
    }
#endif

#if WM_VARIANT >= 3
    void testVersion4()
    {
        std::cout << "Wind Morph 4: traditional ranges" << std::endl;
        const double sr = 48000.0;

        // The model must sound, in tune, over each instrument's whole traditional range.
        {
            const auto perf = perfFor (3);
            int notes = 0, bad = 0;
            juce::String detail;
            for (const auto& def : wm::instrumentLibrary())
            {
                wm::NoteRange r;
                check (wm::traditionalRange (def.name, r) && r.low < r.high, juce::String (def.name) + " has a traditional range");
                std::vector<int> test;
                for (int n = r.low; n < r.high; n += 3) test.push_back (n);
                test.push_back (r.high);
                for (int n : test)
                {
                    auto p = def.params;
                    p.vibDepth = 0.0f;
                    p.scoop = 0.0f;
                    wm::WindEngine e;
                    e.prepare (sr);
                    setUp (e, def, def, perf, &p, &p);
                    e.reset();
                    e.noteOn (n, 0.8f);
                    // Measured once settled: the lowest reed notes take about a second to lock in.
                    std::vector<float> out ((size_t) (sr * 1.8));
                    for (size_t s = 0; s < out.size(); s += 256)
                        e.render (out.data() + s, (int) juce::jmin<size_t> (256, out.size() - s));
                    const double rms = rmsOf (out, (int) (sr * 1.5), (int) (sr * 0.25));
                    const double cents = 1200.0 * std::log2 (detectPitch (out, (int) (sr * 1.5), sr, midiHz (n)) / midiHz (n));
                    ++notes;
                    if (rms < 0.03 || std::abs (cents) > 12.0)
                    {
                        ++bad;
                        detail << " " << def.name << " " << juce::MidiMessage::getMidiNoteName (n, true, true, 4) << "="
                               << juce::String (cents, 0) << "c/" << juce::String (rms, 3);
                    }
                }
            }
            if (bad > 0)
                std::cout << "        off:" << detail << std::endl;
            check (bad * 100 <= notes * 2, "at least 98% of " + juce::String (notes) + " notes across the traditional ranges sound in tune ("
                                               + juce::String (bad) + " off)");
        }

        WindMorphProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, 256);
        proc.prepareToPlay (sr, 256);
        check (proc.apvts.getParameter ("range") != nullptr, "Range is a parameter");

        const auto level = [&] (std::vector<std::array<double, 4>> notes, double from = 0.3)
        {
            proc.apvts.getParameter ("reverbMix")->setValueNotifyingHost (0.0f);   // no room tail from the last note
            auto out = play (proc, sr, notes, 1.6);
            const float l = out.getRMSLevel (0, (int) (sr * from), (int) (sr * 0.15));
            std::cout << "        level " << juce::String (l, 5) << std::endl;
            return l;
        };
        const auto solo = [&] (const char* name)
        {
            proc.loadInstrument (0, wm::findInstrument (name));
            proc.setSlotOn (1, false);
            play (proc, sr, {}, 0.5);   // settle
        };

        solo ("Bassoon");
        check (level ({ { 0.0, 0.8, 84, 0.8 } }) < 1.0e-4f, "a bassoon doesn't play C6");
        check (level ({ { 0.0, 0.8, 77, 0.8 } }) < 1.0e-4f, "nor F5, one above its top note");
        check (level ({ { 0.0, 0.8, 76, 0.8 } }) > 0.01f, "but plays E5, its top note");
        check (level ({ { 0.0, 1.5, 34, 0.8 } }, 1.2) > 0.01f, "and Bb1, its lowest");
        check (level ({ { 0.0, 1.5, 33, 0.8 } }, 1.2) < 1.0e-4f, "and not A1 below it");

        // A silenced key's note-off doesn't end the note that is sounding (Mono).
        check (level ({ { 0.0, 0.9, 50, 0.8 }, { 0.1, 0.1, 84, 0.8 } }, 0.5) > 0.01f, "letting go of a silent key leaves the sounding note alone");

        solo ("Xiao");
        check (level ({ { 0.0, 0.8, 24, 0.8 } }) < 1.0e-4f, "a xiao doesn't play C1");
        check (level ({ { 0.0, 0.8, 55, 0.8 } }) > 0.01f, "but plays G3, its lowest note");

        proc.apvts.getParameter ("range")->setValueNotifyingHost (1.0f);   // Any note
        check (! proc.isRangeLimited() && level ({ { 0.0, 0.8, 84, 0.8 } }) > 0.01f, "Range: Any note plays outside the range");
        const auto any = proc.getPlayableRange();
        check (any.low == 0 && any.high == 127, "Any note reports the whole keyboard");
        proc.apvts.getParameter ("range")->setValueNotifyingHost (0.0f);

        // Morphing moves the range from A's to B's.
        proc.loadFactoryPatch (24);   // Duduk to Clarinet, morph 50%
        check (proc.getSlotName (0) == "Duduk" && proc.getSlotName (1) == "Clarinet", "Duduk to Clarinet loaded");
        play (proc, sr, {}, 0.3);
        auto r = proc.getPlayableRange();
        check (r.low == 52 && r.high == 83, "halfway between duduk (F#3-B4) and clarinet (D3-Bb6) plays E3 to B5 (got "
                                                + juce::String (r.low) + "-" + juce::String (r.high) + ")");
        proc.setSlotOn (1, false);
        play (proc, sr, {}, 0.1);
        r = proc.getPlayableRange();
        check (r.low == 54 && r.high == 71, "with the clarinet off, the duduk's own range");

        // The range comes back with the project.
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        WindMorphProcessor other;
        other.setStateInformation (state.getData(), (int) state.getSize());
        wm::NoteRange a;
        check (other.getSlotRange (0, a) && a.low == 54 && a.high == 71, "project state restores the instruments' ranges");
    }
#endif

#if WM_VARIANT >= 4
    /** Energy of harmonics 1..K of `hz` in a steady stretch (Goertzel), as a centroid in harmonics. */
    double goertzelCentroid (const std::vector<float>& x, int start, int len, double sr, double hz, int K = 16)
    {
        double num = 0.0, den = 0.0;
        for (int k = 1; k <= K && k * hz < sr * 0.45; ++k)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * k * hz / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < len; ++i)
            {
                const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (len - 1));
                const double s0 = x[(size_t) (start + i)] * win + c * s1 - s2;
                s2 = s1; s1 = s0;
            }
            const double e = s1 * s1 + s2 * s2 - c * s1 * s2;
            num += k * e; den += e;
        }
        return den > 0.0 ? num / den : 0.0;
    }

    std::vector<float> renderNote (const char* name, int note, bool measured, double seconds, float vel = 1.0f)
    {
        const auto& def = wm::instrumentLibrary()[(size_t) wm::findInstrument (name)];
        auto perf = perfFor (3);
        perf.measured = measured;
        wm::WindEngine e;
        e.prepare (48000.0);
        setUp (e, def, def, perf);
        e.setRadiations (wm::findRadiation (name, 4), wm::findRadiation (name, 4));
        e.reset();
        e.noteOn (note, vel);
        std::vector<float> out ((size_t) (48000.0 * seconds));
        for (size_t i = 0; i < out.size(); i += 256)
            e.render (out.data() + i, (int) juce::jmin<size_t> (256, out.size() - i));
        return out;
    }

    void testVersion5()
    {
        std::cout << "Wind Morph 5: measured radiation" << std::endl;
        const double sr = 48000.0;
        const char* fitted[] { "Oboe", "Bassoon", "Alto Sax", "French Horn", "Trumpet", "Trombone" };

        bool all = true;
        for (auto* n : fitted) all = all && wm::findRadiation (n, 4) != nullptr;
        check (all, "the six measured instruments have a radiation");
        check (wm::findRadiation ("Flute", 4) == nullptr && wm::findRadiation ("Clarinet", 4) == nullptr && wm::findRadiation ("Dizi", 4) == nullptr,
               "flute, clarinet and the Eastern instruments have none");

        // Off, or on an instrument with none, nothing changes.
        check (renderNote ("Trumpet", 67, false, 0.8) == renderNote ("Trumpet", 67, false, 0.8), "rendering is repeatable");
        {
            const auto& def = wm::instrumentLibrary()[(size_t) wm::findInstrument ("Trumpet")];
            wm::WindEngine e;
            e.prepare (sr);
            setUp (e, def, def, perfFor (3));   // no radiation given at all: Wind Morph 4
            e.reset();
            e.noteOn (67, 1.0f);
            std::vector<float> plain ((size_t) (sr * 0.8));
            for (size_t i = 0; i < plain.size(); i += 256)
                e.render (plain.data() + i, (int) juce::jmin<size_t> (256, plain.size() - i));
            check (plain == renderNote ("Trumpet", 67, false, 0.8), "with it off, a measured instrument is bit-identical to Wind Morph 4");
        }
        check (renderNote ("Flute", 72, true, 0.8) == renderNote ("Flute", 72, false, 0.8), "with it on, an instrument with none is bit-identical");

        // On: richer in harmonics (the real instruments' centroids were 2.6 to 9 harmonics on these notes; the old model's 1.0 to 1.2).
        for (auto [name, note] : std::vector<std::pair<const char*, int>> { { "Trumpet", 62 }, { "Trombone", 52 }, { "Bassoon", 49 }, { "French Horn", 52 } })
        {
            const auto a = renderNote (name, note, false, 1.8), b = renderNote (name, note, true, 1.8);
            const double ca = goertzelCentroid (a, (int) (sr * 1.3), (int) (sr * 0.3), sr, midiHz (note));
            const double cb = goertzelCentroid (b, (int) (sr * 1.3), (int) (sr * 0.3), sr, midiHz (note));
            check (cb > ca * 1.6 && cb > 2.0, juce::String (name) + " " + juce::MidiMessage::getMidiNoteName (note, true, true, 4)
                                                + " is brighter, like the real one (centroid " + juce::String (ca, 1) + " -> " + juce::String (cb, 1) + " harmonics)");
        }

        // Still in tune across each traditional range, and every note as loud as in Wind Morph 4.
        int notes = 0, bad = 0;
        juce::String detail;
        double quietest = 1.0, loudest = 0.0;
        for (auto* name : fitted)
        {
            wm::NoteRange r;
            wm::traditionalRange (name, r);
            for (int n = r.low + 2; n <= r.high; n += 4)
            {
                const auto x = renderNote (name, n, true, 1.8, 0.8f);
                const double rms = rmsOf (x, (int) (sr * 1.5), (int) (sr * 0.25));
                const double before = rmsOf (renderNote (name, n, false, 1.8, 0.8f), (int) (sr * 1.5), (int) (sr * 0.25));
                const double change = 20.0 * std::log10 ((rms + 1e-9) / (before + 1e-9));
                const double cents = 1200.0 * std::log2 (detectPitch (x, (int) (sr * 1.5), sr, midiHz (n)) / midiHz (n));
                ++notes;
                quietest = juce::jmin (quietest, rms); loudest = juce::jmax (loudest, rms);
                if (rms < 0.03 || std::abs (change) > 3.5 || std::abs (cents) > 12.0)
                {
                    ++bad;
                    detail << " " << name << " " << juce::MidiMessage::getMidiNoteName (n, true, true, 4) << "=" << juce::String (cents, 0)
                           << "c/" << juce::String (change, 1) << "dB";
                }
            }
        }
        if (bad > 0) std::cout << "        off:" << detail << std::endl;
        std::cout << "        levels " << juce::String (quietest, 2) << " to " << juce::String (loudest, 2) << std::endl;
        check (bad * 100 <= notes * 2, "at least 98% of " + juce::String (notes) + " measured notes in tune and within 3.5 dB of Wind Morph 4's loudness ("
                                           + juce::String (bad) + " off)");

        // Morphing between two measured instruments stays smooth.
        {
            const auto& a = wm::instrumentLibrary()[(size_t) wm::findInstrument ("Trumpet")];
            const auto& b = wm::instrumentLibrary()[(size_t) wm::findInstrument ("French Horn")];
            auto perf = perfFor (3);
            perf.measured = true;
            wm::WindEngine e;
            e.prepare (sr);
            setUp (e, a, b, perf);
            e.setRadiations (wm::findRadiation ("Trumpet", 4), wm::findRadiation ("French Horn", 4));
            e.reset();
            e.setMorph (0.0f);
            e.noteOn (62, 0.85f);
            std::vector<float> out ((size_t) (sr * 5.0));
            for (size_t i = 0; i < out.size(); i += 256)
            {
                const double t = (double) i / sr;
                e.setMorph ((float) juce::jlimit (0.0, 1.0, (t - 1.0) / 3.0));
                e.render (out.data() + i, (int) juce::jmin<size_t> (256, out.size() - i));
            }
            double worst = 0.0, lo = 1.0;
            const int step = (int) (sr * 0.04);
            for (int i = (int) (sr * 0.8); i + 2 * step < (int) out.size(); i += step)
            {
                const double r1 = rmsOf (out, i, step), r2 = rmsOf (out, i + step, step);
                lo = juce::jmin (lo, r2);
                worst = juce::jmax (worst, std::abs (20.0 * std::log10 ((r2 + 1e-9) / (r1 + 1e-9))));
            }
            check (worst < 3.0 && lo > 0.03, "Trumpet to French Horn morphs smoothly with both measured (worst step "
                                                 + juce::String (worst, 2) + " dB)");
        }
    }
#endif

#if WM_VARIANT >= 5
    /** Odd harmonics' energy over even harmonics', dB (Goertzel on harmonics 1..12). */
    double oddOverEven (const std::vector<float>& x, int start, int len, double sr, double hz)
    {
        double odd = 0.0, even = 1.0e-20;
        for (int k = 1; k <= 12 && k * hz < sr * 0.45; ++k)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * k * hz / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < len; ++i)
            {
                const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (len - 1));
                const double s0 = x[(size_t) (start + i)] * win + c * s1 - s2;
                s2 = s1; s1 = s0;
            }
            (k % 2 == 1 ? odd : even) += s1 * s1 + s2 * s2 - c * s1 * s2;
        }
        return 10.0 * std::log10 (odd / even);
    }

    std::vector<float> renderSound (const char* name, int note, int sound, double seconds, float vel = 0.9f)
    {
        const auto& def = wm::instrumentLibrary()[(size_t) wm::findInstrument (name)];
        auto perf = perfFor (3);
        perf.measured = sound >= 4;
        auto p = def.params;
        p.vibDepth = 0.0f;
        p.scoop = 0.0f;
        wm::WindEngine e;
        e.prepare (48000.0);
        setUp (e, def, def, perf, &p, &p);
        e.setRadiations (wm::findRadiation (name, sound), wm::findRadiation (name, sound));
        e.reset();
        e.noteOn (note, vel);
        std::vector<float> out ((size_t) (48000.0 * seconds));
        for (size_t i = 0; i < out.size(); i += 256)
            e.render (out.data() + i, (int) juce::jmin<size_t> (256, out.size() - i));
        return out;
    }

    void testVersion15()
    {
        std::cout << "Wind Morph 1.5: one plugin, every project keeps its sound" << std::endl;
        const double sr = 48000.0;

        // Sound versions: new instances get the newest; a project keeps its own.
        {
            WindMorphProcessor fresh;
            check (fresh.getSoundVersion() == PluginConfig::latestSound, "a new instance plays the newest sound ("
                                                                           + juce::String (PluginConfig::soundNames[PluginConfig::latestSound]) + ")");
            fresh.setSoundVersion (2);
            juce::MemoryBlock state;
            fresh.getStateInformation (state);
            WindMorphProcessor reopened;
            reopened.setStateInformation (state.getData(), (int) state.getSize());
            check (reopened.getSoundVersion() == 2, "a project saved on sound 1.2 reopens on 1.2");

            // States from before 1.5.0 carry no sound version: their type says which plugin made them.
            const auto oldState = [&] (const char* type)
            {
                juce::MemoryBlock mb;
                fresh.getStateInformation (mb);
                auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
                auto tree = juce::ValueTree::fromXml (*xml);
                juce::ValueTree typed (type);
                typed.copyPropertiesAndChildrenFrom (tree, nullptr);
                typed.removeProperty ("soundVersion", nullptr);
                for (const char* id : { "range", "tradition", "a_on" })   // settings the old ones didn't have
                    typed.removeChild (typed.getChildWithProperty ("id", id), nullptr);
                juce::MemoryBlock out;
                juce::AudioProcessor::copyXmlToBinary (*typed.createXml(), out);
                WindMorphProcessor p;
                p.setStateInformation (out.getData(), (int) out.getSize());
                return p.getSoundVersion();
            };
            check (oldState ("WindMorph") == 0, "a project from the original Wind Morph opens on sound 1.0");
            check (oldState ("WindMorph2") == 1 && oldState ("WindMorph3") == 2 && oldState ("WindMorph4") == 3 && oldState ("WindMorph5") == 4,
                   "states from Wind Morph 2 to 5 open on sound 1.1 to 1.4");
            check (oldState ("SomethingElse") == PluginConfig::latestSound, "another plugin's state is ignored");
        }

        // Sound 1.0 to 1.2 have no ranges: an old project's out-of-range notes keep playing.
        {
            WindMorphProcessor proc;
            proc.setRateAndBufferSizeDetails (sr, 256);
            proc.prepareToPlay (sr, 256);
            proc.apvts.getParameter ("reverbMix")->setValueNotifyingHost (0.0f);
            proc.loadInstrument (0, wm::findInstrument ("Bassoon"));
            proc.loadInstrument (1, wm::findInstrument ("Bassoon"));
            const auto level = [&]
            {
                play (proc, sr, {}, 0.5);
                return play (proc, sr, { { 0.0, 0.8, 84, 0.8 } }, 1.0).getRMSLevel (0, (int) (sr * 0.3), (int) (sr * 0.15));
            };
            check (level() < 1.0e-4f, "on the newest sound a bassoon doesn't play C6");
            proc.setSoundVersion (2);
            check (level() > 0.01f && ! proc.isRangeLimited(), "on sound 1.2 it does, as it did in Wind Morph 3");
            proc.setSoundVersion (0);
            check (proc.isSlotOn (0) && proc.isSlotOn (1), "on sound 1.0 both instruments always play (no on/off yet)");
        }

        // Sound 1.5: the Eastern instruments measured from recordings.
        const char* measured[] { "Dizi", "Bansuri", "Duduk", "Ney", "Shakuhachi" };
        bool all = true;
        for (auto* n : measured)
            all = all && wm::findRadiation (n, 5) != nullptr && wm::findRadiation (n, 4) == nullptr;
        check (all, "dizi, bansuri, duduk, ney and shakuhachi are measured from sound 1.5, not before");
        check (wm::findRadiation ("Xiao", 5) == nullptr && wm::findRadiation ("Sheng", 5) == nullptr && wm::findRadiation ("Flute", 5) == nullptr,
               "instruments without recordings are left as they were");
        check (renderSound ("Xiao", 67, 5, 0.8) == renderSound ("Xiao", 67, 4, 0.8), "and sound bit-identical to 1.4");
        check (renderSound ("Trumpet", 62, 5, 0.8) == renderSound ("Trumpet", 62, 4, 0.8), "the western measured instruments are unchanged in 1.5");

        // Even harmonics, as the recordings have them (the model's were 30 to 50 dB down).
        for (auto [name, note] : std::vector<std::pair<const char*, int>> { { "Duduk", 62 }, { "Ney", 69 }, { "Bansuri", 69 } })
        {
            const auto a = renderSound (name, note, 4, 1.8), b = renderSound (name, note, 5, 1.8);
            const double oa = oddOverEven (a, (int) (sr * 1.3), (int) (sr * 0.3), sr, midiHz (note));
            const double ob = oddOverEven (b, (int) (sr * 1.3), (int) (sr * 0.3), sr, midiHz (note));
            check (ob < oa - 6.0, juce::String (name) + " " + juce::MidiMessage::getMidiNoteName (note, true, true, 4)
                                      + " has real even harmonics (odd over even " + juce::String (juce::roundToInt (oa)) + " -> " + juce::String (juce::roundToInt (ob)) + " dB)");
        }

        // In tune, and every note as loud as before, across each traditional range.
        int notes = 0, bad = 0;
        juce::String detail;
        for (auto* name : measured)
        {
            wm::NoteRange r;
            wm::traditionalRange (name, r);
            for (int n = r.low + 1; n <= r.high; n += 3)
            {
                const auto x = renderSound (name, n, 5, 1.8, 0.8f), before = renderSound (name, n, 4, 1.8, 0.8f);
                const double rms = rmsOf (x, (int) (sr * 1.5), (int) (sr * 0.25));
                const double change = 20.0 * std::log10 ((rms + 1e-9) / (rmsOf (before, (int) (sr * 1.5), (int) (sr * 0.25)) + 1e-9));
                const double cents = 1200.0 * std::log2 (detectPitch (x, (int) (sr * 1.5), sr, midiHz (n)) / midiHz (n));
                ++notes;
                if (rms < 0.03 || std::abs (change) > 3.5 || std::abs (cents) > 12.0)
                {
                    ++bad;
                    detail << " " << name << " " << juce::MidiMessage::getMidiNoteName (n, true, true, 4) << "="
                           << juce::String (cents, 0) << "c/" << juce::String (change, 1) << "dB";
                }
            }
        }
        if (bad > 0)
            std::cout << "        off:" << detail << std::endl;
        check (bad * 100 <= notes * 2, "at least 98% of " + juce::String (notes) + " measured Eastern notes in tune and within 3.5 dB of before ("
                                           + juce::String (bad) + " off)");

        // Morphing from one measured instrument to another stays smooth.
        {
            const auto& a = wm::instrumentLibrary()[(size_t) wm::findInstrument ("Duduk")];
            const auto& b = wm::instrumentLibrary()[(size_t) wm::findInstrument ("Ney")];
            auto perf = perfFor (3);
            perf.measured = true;
            wm::WindEngine e;
            e.prepare (sr);
            setUp (e, a, b, perf);
            e.setRadiations (wm::findRadiation ("Duduk", 5), wm::findRadiation ("Ney", 5));
            e.reset();
            e.setMorph (0.0f);
            e.noteOn (62, 0.85f);
            std::vector<float> out ((size_t) (sr * 5.0));
            for (size_t i = 0; i < out.size(); i += 256)
            {
                e.setMorph ((float) juce::jlimit (0.0, 1.0, ((double) i / sr - 1.0) / 3.0));
                e.render (out.data() + i, (int) juce::jmin<size_t> (256, out.size() - i));
            }
            double worst = 0.0, lo = 1.0;
            const int step = (int) (sr * 0.04);
            for (int i = (int) (sr * 0.8); i + 2 * step < (int) out.size(); i += step)
            {
                const double r1 = rmsOf (out, i, step), r2 = rmsOf (out, i + step, step);
                lo = juce::jmin (lo, r2);
                worst = juce::jmax (worst, std::abs (20.0 * std::log10 ((r2 + 1e-9) / (r1 + 1e-9))));
            }
            check (worst < 3.0 && lo > 0.03, "Duduk to Ney morphs smoothly with both measured (worst step " + juce::String (worst, 2) + " dB)");
        }
    }
#endif

#if WM_VARIANT >= 5
    //==========================================================================
    /** Plays a script through a sound version; `each` runs before every 32-sample block and `after` once it is rendered. */
    std::vector<float> playSound (const char* a, const char* b, int sound, double seconds,
                                  const std::function<void (double, wm::WindEngine&)>& each,
                                  const std::function<void (double, wm::WindEngine&)>& after = {},
                                  const std::function<void (wm::InstrumentParams&, wm::PerformanceParams&)>& tweak = {}, double sr = 48000.0)
    {
        const auto& da = instrument (a);
        const auto& db = instrument (b);
        auto perf = perfFor (3);
        perf.measured = sound >= 4;
        perf.living = sound >= 6;
        perf.tongued = sound >= 7;
        perf.poised = sound >= 8;
        perf.dynamics = sound >= 9;
        perf.openPipe = sound >= 11;
        auto pa = da.params, pb = db.params;
        if (tweak) { tweak (pa, perf); tweak (pb, perf); }
        wm::WindEngine e;
        e.prepare (sr);
        setUp (e, da, db, perf, &pa, &pb);
        e.setRadiations (wm::findRadiation (a, sound), wm::findRadiation (b, sound));
        e.reset();
        std::vector<float> out ((size_t) (sr * seconds));
        for (size_t s = 0; s < out.size(); s += 32)
        {
            each ((double) s / sr, e);
            e.render (out.data() + s, (int) juce::jmin<size_t> (32, out.size() - s));
            if (after) after ((double) s / sr, e);
        }
        return out;
    }

    /** True in the one 32-sample block that holds time `at`. */
    bool now (double t, double at) { return t <= at + 1.0e-9 && at < t + 32.0 / 48000.0 - 1.0e-9; }

    void steady (wm::InstrumentParams& p, wm::PerformanceParams&) { p.vibDepth = 0.0f; p.scoop = 0.0f; }

    /** RMS above about 7 kHz: breath and rattle rather than the tone. */
    double hissOf (const std::vector<float>& x, double from, double seconds)
    {
        wm::dsp::Biquad a, b;
        a.setHighPass (48000.0, 7000.0, 0.54);
        b.setHighPass (48000.0, 7000.0, 1.31);
        const int start = (int) (from * 48000.0), end = start + (int) (seconds * 48000.0);
        double sum = 0.0;
        for (int i = juce::jmax (0, start - 960); i < end; ++i)
        {
            const double v = b.process (a.process (x[(size_t) i]));
            if (i >= start) sum += v * v;
        }
        return std::sqrt (sum / (end - start));
    }

    double centsOff (const std::vector<float>& x, double at, int note)
    {
        return 1200.0 * std::log2 (detectPitch (x, (int) (at * 48000.0), 48000.0, midiHz (note)) / midiHz (note));
    }

    void testVersion16()
    {
        std::cout << "Wind Morph 1.6: Eastern playing that answers to the phrase and the breath" << std::endl;
        const double sr = 48000.0;
        const char* voiced[] { "Suona", "Shehnai", "Hichiriki", "Xiao", "Hulusi", "Bawu", "Sheng" };
        const char* measured[] { "Dizi", "Bansuri", "Duduk", "Ney", "Shakuhachi" };

        // 1. Every Eastern instrument has a radiation, and which ones were measured is never blurred.
        {
            bool ok = true;
            for (auto* n : voiced)
                ok = ok && wm::findRadiation (n, 5) == nullptr && wm::findRadiation (n, 6) != nullptr && wm::findRadiation (n, 6)->voiced;
            for (auto* n : measured)
                ok = ok && wm::findRadiation (n, 6) == wm::findRadiation (n, 5) && ! wm::findRadiation (n, 6)->voiced;
            for (auto* n : { "Flute", "Clarinet", "No Such Instrument" })
                ok = ok && wm::findRadiation (n, 6) == nullptr;
            check (ok, "seven voiced radiations from 1.6, the five measured ones unchanged, none where there is no profile");
        }

        // 2. Western instruments: bit-identical to 1.5, alone and morphing, slurred, bent and with key pressure.
        {
            bool same = true;
            const auto phrase = [] (double t, wm::WindEngine& e)
            {
                if (now (t, 0.0)) e.noteOn (67, 0.8f);
                if (now (t, 0.4)) { e.noteOn (72, 0.5f); e.setAftertouch (0.9f); }
                if (now (t, 0.7)) e.setPitchBend (-0.7f);
                if (now (t, 0.9)) { e.setPitchBend (0.0f); e.allNotesOff(); }
                e.setMorph ((float) t);
            };
            const auto& lib = wm::instrumentLibrary();
            for (size_t i = 0; i < lib.size(); ++i)
                if (lib[i].region == wm::Region::western)
                    for (const char* other : { lib[i].name, "Trumpet" })
                        same = same && playSound (lib[i].name, other, 5, 1.1, phrase) == playSound (lib[i].name, other, 6, 1.1, phrase);
            check (same, "every western instrument, alone and morphing to the trumpet, is bit-identical to 1.5");
        }

        // 3. In tune and as loud as 1.5, open and veiled notes alike.
        {
            int open = 0, half = 0, badOpen = 0, badHalf = 0;
            double worstOpen = 0.0, worstHalf = 0.0;
            juce::String detail;
            for (const auto& def : wm::instrumentLibrary())
            {
                wm::NoteRange r;
                const auto* t = wm::findTradition (def.name);
                if (t == nullptr || ! wm::traditionalRange (def.name, r))
                    continue;
                for (int n = r.low; n <= r.high; ++n)
                {
                    const auto hold = [n] (double time, wm::WindEngine& e) { if (now (time, 0.0)) e.noteOn (n, 0.8f); };
                    const auto x = playSound (def.name, def.name, 6, 1.6, hold, {}, steady), y = playSound (def.name, def.name, 5, 1.6, hold, {}, steady);
                    const double cents = centsOff (x, 1.3, n);
                    const double level = 20.0 * std::log10 (rmsOf (x, (int) (sr * 1.3), 9600) / rmsOf (y, (int) (sr * 1.3), 9600));
                    const bool isOpen = ((t->openNotes >> ((n - t->tonic + 120) % 12)) & 1) != 0;
                    const bool good = std::abs (cents) < 12.0 && std::abs (level) < 3.5;   // every note: one odd note is easily missed
                    (isOpen ? open : half) += 1;
                    if (good) { auto& w = isOpen ? worstOpen : worstHalf; w = juce::jmax (w, std::abs (cents)); }
                    else
                    {
                        (isOpen ? badOpen : badHalf) += 1;
                        detail << " " << def.name << " " << n << "=" << juce::String (cents, 0) << "c/" << juce::String (level, 1) << "dB";
                    }
                }
            }
            if (detail.isNotEmpty()) std::cout << "        off:" << detail << std::endl;
            std::cout << "        worst in tune: open " << juce::String (worstOpen, 1) << ", veiled " << juce::String (worstHalf, 1) << " cents" << std::endl;
            check (badOpen * 50 <= open, juce::String (open) + " open notes in tune and within 3.5 dB of 1.5 (" + juce::String (badOpen) + " off)");
            check (badHalf * 50 <= half, juce::String (half) + " veiled notes likewise (" + juce::String (badHalf) + " off)");
        }

        // 4. Breath bends beating reeds and jets a little, free reeds hardly at all.
        {
            const auto bend = [&] (const char* name, int note)
            {
                double hz[2] {};
                for (int k = 0; k < 2; ++k)
                    playSound (name, name, 6, 1.0, [&] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (note, k == 0 ? 0.2f : 1.0f); },
                               [&] (double t, wm::WindEngine& e) { if (t > 0.8) hz[k] = e.getVoice (0).getCurrentFrequency(); }, steady);
                return 1200.0 * std::log2 (hz[1] / hz[0]);
            };
            for (auto [name, note] : std::vector<std::pair<const char*, int>> { { "Hulusi", 67 }, { "Bawu", 67 }, { "Sheng", 74 }, { "Hulusi", 66 } })
            {
                const double c = bend (name, note);
                check (std::abs (c) < 0.45, juce::String (name) + " " + juce::MidiMessage::getMidiNoteName (note, true, true, 4) + ", a free reed, moves "
                                                + juce::String (c, 2) + " cents from soft to loud");
            }
            const double jet = bend ("Dizi", 79), reed = bend ("Suona", 72);
            check (jet > 2.0 && jet < 18.0 && reed > 1.0 && reed < 18.0, "the dizi goes " + juce::String (jet, 1) + " and the suona "
                                                                             + juce::String (reed, 1) + " cents sharp, within bounds");
        }

        // 5. A slur across an open/half-holed boundary hisses on the way; one between open notes doesn't.
        {
            const auto slur = [&] (int from, int to, int sound)
            {
                const auto x = playSound ("Shakuhachi", "Shakuhachi", sound, 1.6, [&] (double t, wm::WindEngine& e)
                                          { if (now (t, 0.0)) e.noteOn (from, 0.8f); if (now (t, 0.8)) e.noteOn (to, 0.8f); }, {},
                                          [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.tradition = 1.0f; });
                const double before = hissOf (x, 0.5, 0.25), after = hissOf (x, 1.3, 0.25), during = hissOf (x, 0.81, 0.1);
                float step = 0.0f, usual = 0.0f;
                for (int i = (int) (sr * 0.5); i < (int) (sr * 1.5); ++i)
                    (i > sr * 0.79 && i < sr * 1.1 ? step : usual) = juce::jmax (i > sr * 0.79 && i < sr * 1.1 ? step : usual, std::abs (x[(size_t) i] - x[(size_t) i - 1]));
                return std::array<double, 2> { 20.0 * std::log10 (during / juce::jmax (before, after)), step / usual };
            };
            const auto crossing = slur (67, 68, 6), plain = slur (67, 69, 6), old = slur (67, 68, 5);
            std::cout << "        shakuhachi hiss during a slur: open to meri " << juce::String (crossing[0], 1) << " dB (1.5: "
                      << juce::String (old[0], 1) << "), open to open " << juce::String (plain[0], 1) << " dB" << std::endl;
            check (crossing[0] > plain[0] + 2.0 && crossing[0] > old[0] + 1.5, "crossing to a half-holed note swells with breath");
            check (crossing[1] < 2.0, "without a click (largest step " + juce::String (crossing[1], 2) + " of the usual)");
        }

        // 6. Meend: longer for wider slides and gentler slurs, slow to leave, and it lands.
        {
            const auto slide = [&] (int to, float vel)
            {
                std::vector<double> path;
                playSound ("Bansuri", "Bansuri", 6, 2.4, [&] (double t, wm::WindEngine& e)
                           { if (now (t, 0.0)) e.noteOn (62, 0.8f); if (now (t, 0.6)) e.noteOn (to, vel); },
                           [&] (double t, wm::WindEngine& e) { if (t >= 0.6) path.push_back (12.0 * std::log2 (e.getVoice (0).getCurrentFrequency() / midiHz (62)) / (to - 62)); },
                           [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.glideMs = 110.0f; });
                const auto reach = [&] (double part) { for (size_t i = 0; i < path.size(); ++i) if (path[i] >= part) return (double) i * 32.0 / 48.0; return 1.0e9; };
                return std::array<double, 4> { reach (0.1), reach (0.5), reach (0.9), path.back() };
            };
            const auto tone = slide (64, 0.8f), fifth = slide (69, 0.8f), soft = slide (69, 0.35f);
            std::cout << "        bansuri meend to 90%: a tone " << juce::String (tone[2], 0) << " ms, a fifth " << juce::String (fifth[2], 0)
                      << " ms, a soft fifth " << juce::String (soft[2], 0) << " ms" << std::endl;
            check (fifth[2] > tone[2] * 1.05 && fifth[2] < tone[2] * 2.0, "a wider slide takes a little longer");
            check (soft[2] > fifth[2] * 1.1, "a gentler slur slides slower");
            check (fifth[2] - fifth[1] > 1.15 * (fifth[1] - fifth[0]), "the curve is asymmetric: it eases onto the note");
            check (std::abs (tone[3] - 1.0) < 0.05 && std::abs (fifth[3] - 1.0) < 0.02, "every slide lands");
        }

        // 7. Yuri blooms sooner, deeper and faster when blown harder or with key pressure.
        {
            const auto yuri = [&] (float vel, float pressure)
            {
                std::vector<double> c;
                playSound ("Shakuhachi", "Shakuhachi", 6, 3.0, [&] (double t, wm::WindEngine& e)
                           { if (now (t, 0.0)) { e.noteOn (69, vel); e.setAftertouch (pressure); } },
                           [&] (double, wm::WindEngine& e) { c.push_back (1200.0 * std::log2 (e.getVoice (0).getCurrentFrequency() / midiHz (69))); },
                           [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { p.scoop = 0.0f; q.tradition = 1.0f; });
                const auto swing = [&] (double a, double b)
                {
                    double lo = 1e9, hi = -1e9;
                    for (size_t i = (size_t) (a * 1500.0); i < (size_t) (b * 1500.0); ++i) { lo = juce::jmin (lo, c[i]); hi = juce::jmax (hi, c[i]); }
                    return hi - lo;
                };
                return std::array<double, 2> { swing (0.5, 1.2), swing (2.0, 3.0) };
            };
            const auto soft = yuri (0.3f, 0.0f), hard = yuri (1.0f, 0.0f), pressed = yuri (0.3f, 1.0f);
            std::cout << "        yuri swing early/late: soft " << juce::String (soft[0], 1) << "/" << juce::String (soft[1], 1) << ", hard "
                      << juce::String (hard[0], 1) << "/" << juce::String (hard[1], 1) << ", soft with key pressure " << juce::String (pressed[0], 1)
                      << "/" << juce::String (pressed[1], 1) << " cents" << std::endl;
            check (hard[0] > soft[0] * 1.3 && hard[1] > soft[1] * 1.15, "blown harder, yuri starts sooner and swings wider");
            check (pressed[1] > soft[1] * 1.15, "key pressure deepens it");
            check (soft[1] > soft[0], "a held note blooms");
        }

        // 8. Repeated notes vary a little, but the same performance always renders the same.
        {
            const auto repeat = [&]
            {
                std::vector<double> starts;
                const auto x = playSound ("Shakuhachi", "Shakuhachi", 6, 3.2, [&] (double t, wm::WindEngine& e)
                {
                    for (int k = 0; k < 4; ++k)
                    {
                        if (now (t, 0.8 * k)) e.noteOn (69, 0.8f);
                        if (now (t, 0.8 * k + 0.3)) e.noteOff (69);
                    }
                },
                [&] (double t, wm::WindEngine& e) { for (int k = 0; k < 4; ++k) if (now (t, 0.8 * k + 0.02)) starts.push_back (1200.0 * std::log2 (e.getVoice (0).getCurrentFrequency() / midiHz (69))); });
                return std::make_pair (x, starts);
            };
            const auto a = repeat(), b = repeat();
            const auto [lo, hi] = std::minmax_element (a.second.begin(), a.second.end());
            check (a.first == b.first, "the same performance renders the same, sample for sample");
            check (*hi - *lo > 1.0 && *hi - *lo < 25.0, "repeated scoops differ by a few cents (" + juce::String (*hi - *lo, 1) + ")");
        }

        // 9. The dimo: quiet on soft low notes, blooming mid-register, irregular on a struck note.
        {
            const auto rattle = [&] (int note, float vel, double from, double len)
            {
                const auto script = [&] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (note, vel); };
                const auto with = playSound ("Dizi", "Dizi", 6, 1.2, script, {}, steady);
                const auto without = playSound ("Dizi", "Dizi", 6, 1.2, script, {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); p.buzz = 0.0f; });
                std::vector<float> only (with.size());
                for (size_t i = 0; i < only.size(); ++i) only[i] = with[i] - without[i];
                // The membrane alone against the tone, and how uneven its swings are from one to the next.
                const int start = (int) (from * sr), n = (int) (len * sr), period = (int) std::lround (sr / midiHz (note));
                std::vector<double> peaks;
                for (int i = start; i + period <= start + n; i += period)
                {
                    double p = 0.0;
                    for (int k = 0; k < period; ++k) p = juce::jmax (p, (double) std::abs (only[(size_t) (i + k)]));
                    peaks.push_back (p);
                }
                double jump = 0.0, mean = 0.0;
                for (size_t i = 1; i < peaks.size(); ++i) { jump += std::abs (peaks[i] - peaks[i - 1]); mean += peaks[i]; }
                return std::array<double, 2> { 20.0 * std::log10 (rmsOf (only, start, n) / rmsOf (without, start, n)), jump / mean };
            };
            const auto softLow = rattle (67, 0.2f, 0.7, 0.4), mid = rattle (79, 0.75f, 0.7, 0.4), high = rattle (91, 0.75f, 0.7, 0.4);
            const auto struck = rattle (79, 1.0f, 0.03, 0.1), held = rattle (79, 1.0f, 0.8, 0.3);
            std::cout << "        dimo against the tone: soft low " << juce::String (softLow[0], 1) << ", mid mf " << juce::String (mid[0], 1)
                      << ", high mf " << juce::String (high[0], 1) << " dB; unevenness struck " << juce::String (struck[1], 3)
                      << ", held " << juce::String (held[1], 3) << std::endl;
            check (mid[0] > softLow[0] + 8.0, "barely stirs on a soft low note, blooms in the middle register");
            check (struck[1] > held[1] * 1.3, "and rattles unevenly when struck, evenly when held");
        }

        // 10. End-blown air: a fast attack bursts, a slow one doesn't, and both settle to the same air.
        {
            for (const char* name : { "Shakuhachi", "Ney", "Xiao" })
            {
                const auto air = [&] (float attackMs, int sound)
                {
                    const auto x = playSound (name, name, sound, 1.6, [] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (67, 0.9f); }, {},
                                              [&] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); p.chiff = 0.0f; p.attack = attackMs; });
                    double peak = 0.0;
                    for (double t = 0.0; t < 0.5; t += 0.02) peak = juce::jmax (peak, hissOf (x, t, 0.04));
                    return std::array<double, 2> { peak, hissOf (x, 1.1, 0.4) };
                };
                const auto fast = air (15.0f, 6), slow = air (300.0f, 6);
                const double f = 20.0 * std::log10 (fast[0] / fast[1]), s = 20.0 * std::log10 (slow[0] / slow[1]);
                check (f > s + 2.0 && std::abs (20.0 * std::log10 (fast[1] / slow[1])) < 1.0,
                       juce::String (name) + ": air at a fast attack " + juce::String (f, 1) + " dB over the held note, slow " + juce::String (s, 1) + " dB, same once held");
            }
        }

        // 11. Tuning: the intonation keeps a traditional interval and doesn't fight a slide.
        {
            const auto trad = [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.traditionalTuning = true; };
            const auto x = playSound ("Ney", "Ney", 6, 4.0, [] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (71, 0.8f); }, {}, trad);
            const double early = centsOff (x, 1.2, 71), late = centsOff (x, 3.8, 71);
            check (std::abs (early + 30.0) < 8.0 && std::abs (late + 30.0) < 8.0, "the ney's neutral third holds: " + juce::String (early, 1) + " cents at 1.2 s, "
                                                                                       + juce::String (late, 1) + " at 3.8 s");

            // How far the sound strays from what is asked as a slide lands.
            const auto landing = [&] (const char* name, int from, int to, int sound)
            {
                double worst = 0.0;
                std::vector<double> asked;
                const auto y = playSound (name, name, sound, 2.6, [&] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (from, 0.8f); if (now (t, 0.8)) e.noteOn (to, 0.8f); },
                                          [&] (double, wm::WindEngine& e) { asked.push_back (e.getVoice (0).getCurrentFrequency()); }, steady);
                for (double t = 1.3; t < 2.3; t += 0.05)
                {
                    const double hz = detectPitch (y, (int) (t * sr), sr, midiHz (to));
                    worst = juce::jmax (worst, std::abs (1200.0 * std::log2 (hz / asked[(size_t) ((t + 0.03) * 1500.0)])));
                }
                return worst;
            };
            for (auto [name, from, to] : std::vector<std::tuple<const char*, int, int>> { { "Bansuri", 62, 74 }, { "Shehnai", 67, 74 }, { "Hichiriki", 76, 69 } })
            {
                const double was = landing (name, from, to, 5), is = landing (name, from, to, 6);
                check (is < 15.0, juce::String (name) + " slide lands true: at most " + juce::String (is, 1) + " cents from what was asked (1.5: " + juce::String (was, 1) + ")");
            }

            // Enbai is heard, not trimmed away.
            const auto z = playSound ("Hichiriki", "Hichiriki", 6, 2.2, [] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (71, 0.8f); if (now (t, 0.8)) e.noteOn (69, 0.8f); }, {},
                                      [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.tradition = 1.0f; q.glideMs = 60.0f; });
            double low = 0.0;
            for (double t = 0.9; t < 1.6; t += 0.02) low = juce::jmin (low, centsOff (z, t, 69));
            check (low < -35.0 && std::abs (centsOff (z, 2.1, 69)) < 12.0, "the hichiriki's enbai sounds " + juce::String (-low, 0) + " cents below, then settles in tune");
        }

        // 12. Model attacks: recordings stay out of attacks and slurs, and fill held notes.
        {
            // A "recording" with a marker the model hasn't got: a strong 9th harmonic.
            const float root = 69.0f;
            std::vector<float> tone (96000);
            for (size_t i = 0; i < tone.size(); ++i)
            {
                const double w = 2.0 * juce::MathConstants<double>::pi * midiHz (69) * (double) i / sr;
                tone[i] = (float) (0.2 * std::sin (w) + 0.2 * std::sin (9.0 * w));
            }
            wm::SampleBank bank;
            bank.samples.push_back (wm::makeSample (tone, sr, root));
            const auto render = [&] (bool transient)
            {
                return playSound ("Bansuri", "Bansuri", 6, 2.6, [&] (double t, wm::WindEngine& e)
                {
                    e.setReference (0, &bank, 0.6f, transient);
                    if (now (t, 0.0)) e.noteOn (69, 0.8f);
                    if (now (t, 1.2)) e.noteOn (73, 0.8f);
                }, {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.glideMs = 110.0f; });
            };
            const auto on = render (true), off = render (false);
            const auto band = [&] (bool transient, double from, double len)   // the marker sits near 4 kHz
            {
                const auto& x = transient ? on : off;
                wm::dsp::Biquad f;
                f.setBandPass (sr, 9.0 * midiHz (71), 2.0);
                double sum = 0.0;
                const int a = (int) (from * sr), b = a + (int) (len * sr);
                for (int i = a - 960; i < b; ++i) { const double v = f.process (x[(size_t) i]); if (i >= a) sum += v * v; }
                return std::sqrt (sum / (b - a));
            };
            const double heldOn = band (true, 0.8, 0.3), slurOn = band (true, 1.26, 0.1), heldOff = band (false, 0.8, 0.3), slurOff = band (false, 1.26, 0.1);
            std::cout << "        recording during a slur, against the held note: " << juce::String (20.0 * std::log10 (slurOn / heldOn), 1)
                      << " dB with Model attacks, " << juce::String (20.0 * std::log10 (slurOff / heldOff), 1) << " dB without" << std::endl;
            check (slurOn < 0.4 * heldOn && slurOff > 0.6 * heldOff, "with it on, the recording steps back during the slur; off, it doesn't");
            check (heldOn > heldOff, "and there is more of it on the held note");
            double worst = 0.0;
            for (int i = (int) (sr * 0.3); i + 3840 < (int) on.size(); i += 1920)
                worst = juce::jmax (worst, std::abs (20.0 * std::log10 (rmsOf (on, i + 1920, 1920) / rmsOf (on, i, 1920))));
            check (worst < 4.0, "with no jump in level (largest 40 ms step " + juce::String (worst, 1) + " dB)");
        }

        // 13. Bends, a breath controller, wild morphs and extreme settings: always finite and bounded.
        {
            bool ok = true;
            float peak = 0.0f;
            const char* pairs[][2] { { "Dizi", "Suona" }, { "Shakuhachi", "Trumpet" }, { "Hichiriki", "Ney" }, { "Sheng", "Flute" }, { "Shehnai", "Bansuri" } };
            for (auto& pr : pairs)
            {
                juce::Random rng (99);
                const auto x = playSound (pr[0], pr[1], 6, 4.0, [&] (double t, wm::WindEngine& e)
                {
                    if (now (std::fmod (t, 0.1), 0.0)) { if (rng.nextFloat() < 0.8f) e.noteOn (60 + rng.nextInt (24), rng.nextFloat()); else e.allNotesOff(); }
                    if (rng.nextFloat() < 0.05f) { e.setMorph (rng.nextFloat()); e.setPitchBend (rng.nextFloat() * 2.0f - 1.0f); e.setController (rng.nextFloat()); e.setAftertouch (rng.nextFloat()); }
                }, {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { p.buzz = 1.0f; p.noise = 1.0f; p.breath = 1.0f; q.tradition = 1.0f; q.breathSource = wm::BreathSource::breathCC; });
                for (auto v : x) { ok = ok && std::isfinite (v); peak = juce::jmax (peak, std::abs (v)); }
            }
            check (ok && peak < 4.0f, "random notes, bends, breath and morphs at full settings stay finite (peak " + juce::String (peak, 2) + ")");
        }

        // 14. Projects and patches from before 1.6.
        {
            WindMorphProcessor proc;
            proc.prepareToPlay (sr, 256);
            proc.apvts.getParameter ("a_refAttack")->setValueNotifyingHost (1.0f);
            const auto old = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("v15-patch.wmpatch");
            old.replaceWithText ("<WindMorphPatch version=\"1\" instrumentA=\"Suona\" instrumentB=\"Dizi\"><PARAM id=\"a_refOn\" value=\"1\"/></WindMorphPatch>");
            check (proc.loadPatch (old) && proc.apvts.getRawParameterValue ("a_refAttack")->load() < 0.5f, "an older patch loads with Model attacks off");
            old.deleteFile();

            proc.setSoundVersion (5);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            WindMorphProcessor other;
            other.apvts.getParameter ("b_refAttack")->setValueNotifyingHost (1.0f);
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (other.getSoundVersion() == 5 && other.apvts.getRawParameterValue ("b_refAttack")->load() < 0.5f, "a project on sound 1.5 stays on 1.5");
        }
    }

    //==========================================================================
    /** Level over one period (at least 5 ms), every millisecond. */
    std::vector<double> envelopeOf (const std::vector<float>& x, double sr, int note)
    {
        const int w = (int) juce::jmax (0.005 * sr, sr / midiHz (note));
        std::vector<double> sum (x.size() + 1, 0.0), env;
        for (size_t i = 0; i < x.size(); ++i)
            sum[i + 1] = sum[i] + (double) x[i] * x[i];
        for (int ms = 0; (int) (ms * sr / 1000.0) < (int) x.size(); ++ms)
        {
            const int mid = (int) (ms * sr / 1000.0), a = juce::jmax (0, mid - w / 2), b = juce::jmin ((int) x.size(), mid + w / 2);
            env.push_back (std::sqrt ((sum[(size_t) b] - sum[(size_t) a]) / juce::jmax (1, b - a)));
        }
        return env;
    }

    struct Attack
    {
        double speak = 1.0e4;     // ms from the key to 90% of the settled level
        double steady = 0.0;      // settled level (the last 0.5 s)
        double loudest = 0.0;     // dB over it at any time before
    };

    Attack attackOf (const std::vector<float>& x, double sr, int note)
    {
        const auto env = envelopeOf (x, sr, note);
        Attack a;
        const size_t from = env.size() - 500;
        for (size_t i = from; i < env.size(); ++i) a.steady += env[i] * env[i] / 500.0;
        a.steady = std::sqrt (a.steady);
        for (size_t i = 0; i < env.size(); ++i)
            if (env[i] >= 0.9 * a.steady) { a.speak = (double) i; break; }
        for (size_t i = 0; i < from; ++i)
            a.loudest = juce::jmax (a.loudest, 20.0 * std::log10 (env[i] / a.steady + 1.0e-9));
        return a;
    }

    struct Rough { bool finite = true, silent = true; double louder = 0.0; };

    /** Random notes, bends, breath, morphs and extreme knobs: is it finite, does it die away,
        and how much higher does it peak than the same playing on sound 1.6 (dB, on average)? */
    Rough playRoughly (int newer)
    {
        Rough result;
        const int runs = 60;
        const auto& lib = wm::instrumentLibrary();
        for (int run = 0; run < runs; ++run)
        {
            const double sr = run % 3 == 0 ? 44100.0 : run % 3 == 1 ? 48000.0 : 96000.0;
            double peaks[2] {};
            for (int sound : { 6, newer })
            {
                juce::Random rng (77 + run);   // the same script for both sounds
                const auto& a = lib[(size_t) rng.nextInt ((int) lib.size())];
                const auto& b = lib[(size_t) rng.nextInt ((int) lib.size())];
                const auto x = playSound (a.name, b.name, sound, 5.0, [&] (double t, wm::WindEngine& e)
                {
                    if (t > 2.0) { e.allNotesOff(); return; }
                    if (rng.nextFloat() < 0.02f) e.noteOn (24 + rng.nextInt (84), rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.allNotesOff();
                    if (rng.nextFloat() < 0.01f) e.setPitchBend (rng.nextFloat() * 2.0f - 1.0f);
                    if (rng.nextFloat() < 0.01f) e.setController (rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.setMorph (rng.nextFloat());
                }, {}, [&] (wm::InstrumentParams& p, wm::PerformanceParams& q)
                {
                    for (float* v : { &p.breath, &p.bore, &p.embouchure, &p.brightness, &p.damping, &p.noise, &p.chiff, &p.buzz })
                        *v = rng.nextBool() ? (rng.nextBool() ? 1.0f : 0.0f) : rng.nextFloat();
                    p.attack = rng.nextBool() ? 2.0f : 800.0f;
                    q.mono = rng.nextBool();
                    q.breathSource = rng.nextBool() ? wm::BreathSource::breathCC : wm::BreathSource::velocity;
                }, sr);
                for (float v : x) { result.finite = result.finite && std::isfinite (v); peaks[sound == newer] = juce::jmax (peaks[sound == newer], (double) std::abs (v)); }
                if (sound == newer)
                    result.silent = result.silent && rmsOf (x, (int) (4.8 * sr), (int) (0.2 * sr)) < 1.0e-3;
            }
            result.louder += 20.0 * std::log10 ((peaks[1] + 1.0e-3) / (peaks[0] + 1.0e-3)) / runs;
        }
        return result;
    }

    void testVersion17()
    {
        std::cout << "Wind Morph 1.7: quicker attacks" << std::endl;
        const auto hold = [] (int n, float vel) { return [n, vel] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (n, vel); }; };

        // 1. Low notes speak sooner on every instrument, soft and loud, at every sample rate, without
        // a blare at the start, and settle on the same level and pitch as on sound 1.6.
        for (const double sr : { 44100.0, 48000.0, 96000.0 })
        {
            juce::String slow, blaring, offLevel, offPitch;
            int levels = 0;
            double worst = 0.0;
            for (const auto& def : wm::instrumentLibrary())
            {
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                double before = 0.0, after = 0.0;
                for (int n : { r.low, r.low + 3, r.low + 7 })
                    for (float vel : { 0.35f, 0.9f })
                    {
                        const auto x = playSound (def.name, def.name, 6, 3.0, hold (n, vel), {}, steady, sr),
                                   y = playSound (def.name, def.name, 7, 3.0, hold (n, vel), {}, steady, sr);
                        const auto a = attackOf (x, sr, n), b = attackOf (y, sr, n);
                        const juce::String where = " " + juce::String (def.name) + " " + juce::String (n);
                        before += a.speak / 6.0;
                        after += b.speak / 6.0;
                        worst = juce::jmax (worst, b.speak);
                        if (b.loudest > 7.0) blaring << where << "=" << juce::String (b.loudest, 1) << "dB";
                        if (std::abs (20.0 * std::log10 (b.steady / a.steady)) > 1.0) { offLevel << where; ++levels; }
                        // The breath wavers the pitch, so average it over the last second (a 50 ms
                        // window can also read an octave low on the lowest notes: fold that away).
                        double cents = 0.0;
                        for (double at : { 1.9, 2.1, 2.3, 2.5, 2.7 })
                            cents += std::remainder (1200.0 * std::log2 (detectPitch (y, (int) (at * sr), sr, midiHz (n)) / midiHz (n)), 1200.0) / 5.0;
                        if (std::abs (cents) > 12.0) offPitch << where << "=" << juce::String (cents, 0) << "c";
                    }
                if (after > 0.9 * before || after > 230.0)
                    slow << " " << def.name << " " << juce::String (before, 0) << "->" << juce::String (after, 0) << "ms";
            }
            const juce::String at = juce::String (sr / 1000.0, 1) + " kHz: ";
            check (slow.isEmpty(), at + "low notes speak sooner on every instrument (slowest note " + juce::String (worst, 0) + " ms)" + slow);
            check (blaring.isEmpty(), at + "no note starts more than 7 dB above its settled level" + blaring);
            // A few jet and reed notes can settle in one of two tones, and noise used to pick which.
            check (levels <= 5, at + "held notes are as loud as on 1.6, but for " + juce::String (levels) + " of 138" + offLevel);
            check (offPitch.isEmpty(), at + "and in tune" + offPitch);
        }

        // 2. The Attack knob still sets the pace.
        {
            bool ok = true;
            for (const char* name : { "Dizi", "Bassoon", "Clarinet", "French Horn" })
            {
                double last = 0.0;
                for (const float ms : { 20.0f, 150.0f, 500.0f })
                {
                    const auto x = playSound (name, name, 7, 3.0, hold (60, 0.8f), {}, [ms] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); p.attack = ms; });
                    const double t = attackOf (x, 48000.0, 60).speak;
                    ok = ok && t > last && t > 0.5 * ms;
                    last = t;
                }
                ok = ok && last > 350.0;
            }
            check (ok, "a longer Attack setting still makes a slower note");
        }

        // 3. Rough treatment: random notes, bends, breath, morphs and knobs stay finite, no louder than the
        // same playing on 1.6 (extreme knobs can be very loud on any sound; the plugin limits its output), and die away.
        {
            const auto rough = playRoughly (7);
            check (rough.finite && rough.silent, "random playing at extreme settings stays finite and falls silent when the keys are released");
            check (rough.louder < 2.5, "and peaks about as high as the same playing on 1.6 (" + juce::String (rough.louder, 1) + " dB on average)");
        }

        // 4. A project keeps its sound: 1.6 in, 1.6 out.
        {
            WindMorphProcessor proc, other;
            proc.setSoundVersion (6);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (other.getSoundVersion() == 6, "a project on sound 1.6 stays on 1.6");
        }
    }
    /** Peak of a note tongued on a new pitch soon after another, in dB over its settled peak. */
    double retongued (const char* name, int sound, int first, int second, double gap, float vel)
    {
        const auto x = playSound (name, name, sound, 1.6 + gap, [=] (double t, wm::WindEngine& e)
        {
            if (now (t, 0.0)) e.noteOn (first, vel);
            if (now (t, 0.6)) e.noteOff (first);
            if (now (t, 0.6 + gap)) e.noteOn (second, vel);
        }, {}, steady);
        const size_t from = (size_t) ((0.6 + gap) * 48000.0), settled = from + 33600;
        double peak = 0.0, level = 1.0e-9;
        for (size_t i = from; i < x.size(); ++i)
            (i < settled ? peak : level) = juce::jmax (i < settled ? peak : level, (double) std::abs (x[i]));
        return 20.0 * std::log10 (peak / level);
    }

    void testVersion18()
    {
        std::cout << "Wind Morph 1.8: steadier starts" << std::endl;
        const auto hold = [] (int n, float vel) { return [n, vel] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (n, vel); }; };
        const auto& lib = wm::instrumentLibrary();

        // 1. As quick as 1.7 or quicker, with nothing blaring at the start, in tune.
        for (const double sr : { 44100.0, 48000.0, 96000.0 })
        {
            juce::String slow, blaring, offPitch;
            double all17 = 0.0, all18 = 0.0, loudest = 0.0;
            for (const auto& def : lib)
            {
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                double before = 0.0, after = 0.0;
                for (int n : { r.low, r.low + 3, r.low + 7 })
                    for (float vel : { 0.35f, 0.9f })
                    {
                        const auto y = playSound (def.name, def.name, 8, 3.0, hold (n, vel), {}, steady, sr);
                        const auto a = attackOf (playSound (def.name, def.name, 7, 3.0, hold (n, vel), {}, steady, sr), sr, n), b = attackOf (y, sr, n);
                        const juce::String where = " " + juce::String (def.name) + " " + juce::String (n);
                        before += a.speak / 6.0;
                        after += b.speak / 6.0;
                        loudest = juce::jmax (loudest, b.loudest);
                        if (b.loudest > 6.0) blaring << where << "=" << juce::String (b.loudest, 1) << "dB";
                        double cents = 0.0;
                        for (double at : { 1.9, 2.1, 2.3, 2.5, 2.7 })
                            cents += std::remainder (1200.0 * std::log2 (detectPitch (y, (int) (at * sr), sr, midiHz (n)) / midiHz (n)), 1200.0) / 5.0;
                        if (std::abs (cents) > 12.0) offPitch << where << "=" << juce::String (cents, 0) << "c";
                    }
                all17 += before / (double) lib.size();
                all18 += after / (double) lib.size();
                if (after > 1.05 * before || after > 170.0)
                    slow << " " << def.name << " " << juce::String (before, 0) << "->" << juce::String (after, 0) << "ms";
            }
            const juce::String at = juce::String (sr / 1000.0, 1) + " kHz: ";
            check (slow.isEmpty() && all18 < 0.9 * all17, at + "low notes speak at least as soon as on 1.7 (" + juce::String (all17, 0) + " -> " + juce::String (all18, 0) + " ms on average)" + slow);
            check (blaring.isEmpty(), at + "no note starts more than 6 dB above its settled level (at most " + juce::String (loudest, 1) + ")" + blaring);
            check (offPitch.isEmpty(), at + "and in tune" + offPitch);
        }

        // 2. Held notes keep 1.6's level. Some notes can settle in one of two tones and the breath noise
        // picks which, on 1.6 too, so compare the middle of five takes with different noise.
        {
            juce::String off;
            int count = 0, notes = 0;
            for (const auto& def : lib)
            {
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                for (int n : { r.low, r.low + 3, r.low + 7 })
                    for (float vel : { 0.35f, 0.9f })
                    {
                        double middle[2] {};
                        for (int sound : { 6, 8 })
                        {
                            std::array<double, 5> takes {};
                            for (size_t k = 0; k < takes.size(); ++k)
                            {
                                const double start = 0.02 * (double) k;   // a note cut off by a reset leaves the noise somewhere else
                                const auto x = playSound (def.name, def.name, sound, 2.6, [&] (double t, wm::WindEngine& e)
                                {
                                    if (k > 0 && now (t, 0.0)) e.noteOn (n, vel);
                                    if (now (t, start)) { if (k > 0) e.reset(); e.noteOn (n, vel); }
                                }, {}, steady);
                                takes[k] = rmsOf (x, (int) (2.0 * 48000.0), (int) (0.6 * 48000.0));
                            }
                            std::sort (takes.begin(), takes.end());
                            middle[sound == 8] = takes[2];
                        }
                        ++notes;
                        const double dB = 20.0 * std::log10 (middle[1] / middle[0]);
                        if (std::abs (dB) > 1.0) { ++count; off << " " << def.name << " " << n << "=" << juce::String (dB, 1) << "dB"; }
                    }
            }
            check (count <= 1, "held notes are as loud as on 1.6, but for " + juce::String (count) + " of " + juce::String (notes) + off);
        }

        // 3. Tonguing a new pitch while the last note still sounds doesn't click.
        for (const auto family : { wm::Exciter::jet, wm::Exciter::reed, wm::Exciter::lips })
        {
            double mean[2] {}, worst[2] {};
            int count = 0;
            for (const auto& def : lib)
            {
                if (def.params.exciter != (int) family) continue;
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                for (double gap : { 0.04, 0.06, 0.09 })
                    for (int step : { -5, 2, 5 })
                        for (int from : { r.low + 5, r.low + 9 })
                        {
                            for (int sound : { 6, 8 })
                            {
                                const double over = retongued (def.name, sound, from, from + step, gap, 0.8f);
                                mean[sound == 8] += over;
                                worst[sound == 8] = juce::jmax (worst[sound == 8], over);
                            }
                            ++count;
                        }
            }
            const char* names[] { "jets", "reeds", "brass" };
            const juce::String text = juce::String (names[(int) family]) + " tongued again within 90 ms peak " + juce::String (mean[1] / count, 1) + " dB over the held note (1.6: "
                                    + juce::String (mean[0] / count, 1) + "), at worst " + juce::String (worst[1], 1) + " (1.6: " + juce::String (worst[0], 1) + ")";
            if (family == wm::Exciter::jet)       check (mean[1] / count < 0.5 && worst[1] < 3.0, text);
            else if (family == wm::Exciter::reed) check (mean[1] / count < 0.5 && worst[1] < 6.0, text);
            else                                  check (mean[1] < 0.75 * mean[0], text);
        }

        // 4. A repeated low bassoon note starts in tune (the remembered tuning comes in as it fills).
        {
            double off[2] {};
            for (int sound : { 7, 8 })
                for (int n : { 34, 36, 38 })
                {
                    const auto x = playSound ("Bassoon", "Bassoon", sound, 3.0, [n] (double t, wm::WindEngine& e)
                    {
                        if (now (t, 0.0)) e.noteOn (n, 0.8f);
                        if (now (t, 1.2)) e.noteOff (n);
                        if (now (t, 2.4)) e.noteOn (n, 0.8f);
                    }, {}, steady);
                    for (double at : { 2.48, 2.50, 2.52, 2.54, 2.56 })
                        off[sound == 8] += std::abs (std::remainder (1200.0 * std::log2 (detectPitch (x, (int) (at * 48000.0), 48000.0, midiHz (n)) / midiHz (n)), 1200.0)) / 15.0;
                }
            check (off[1] < 25.0 && off[1] < 0.5 * off[0], "a repeated low bassoon note starts " + juce::String (off[1], 0) + " cents off on average (1.7: " + juce::String (off[0], 0) + ")");
        }

        // 5. The Attack knob still sets the pace, and a slow attack rises without dropping back.
        {
            juce::String dipping;
            bool paced = true;
            double deepest = 0.0;
            for (const auto& def : lib)
            {
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                const int n = r.low + 4;
                double last = 0.0;
                for (const float ms : { 20.0f, 150.0f, 500.0f, 1000.0f })
                {
                    const auto x = playSound (def.name, def.name, 8, ms > 900.0f ? 6.0 : 3.0, hold (n, 0.8f), {}, [ms] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); p.attack = ms; });
                    const double speak = attackOf (x, 48000.0, n).speak;
                    paced = paced && speak > last && speak > 0.5 * ms;
                    last = speak;
                    if (ms < 900.0f) continue;

                    const auto env = envelopeOf (x, 48000.0, n);
                    double highest = 0.0, dip = 0.0;
                    for (size_t i = 300; i < 4000; i += 5)
                    {
                        double level = 0.0;
                        for (size_t k = i - 15; k <= i + 15; ++k) level += env[k] / 31.0;
                        highest = juce::jmax (highest, level);
                        if (level > 0.1 * env[4800]) dip = juce::jmax (dip, 20.0 * std::log10 (highest / level));
                    }
                    deepest = juce::jmax (deepest, dip);
                    if (dip > 4.0) dipping << " " << def.name << "=" << juce::String (dip, 1) << "dB";
                }
            }
            check (paced, "a longer Attack setting makes a slower note on every instrument");
            check (dipping.isEmpty(), "a one-second attack never drops back by more than 4 dB (at most " + juce::String (deepest, 1) + ")" + dipping);
        }

        // 6. Rough treatment is no louder than on 1.6.
        {
            const auto rough = playRoughly (8);
            check (rough.finite && rough.silent, "random playing at extreme settings stays finite and falls silent when the keys are released");
            check (rough.louder < 0.0, "and peaks no higher than the same playing on 1.6 (" + juce::String (rough.louder, 1) + " dB on average)");
        }

        // 7. A project keeps its sound: 1.7 in, 1.7 out.
        {
            WindMorphProcessor proc, other;
            proc.setSoundVersion (7);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (other.getSoundVersion() == 7, "a project on sound 1.7 stays on 1.7");
        }
    }

    /** Harmonic h's level in dB over the fundamental, over half a second from `at`. */
    double harmonicDb (const std::vector<float>& x, double at, int note, int h)
    {
        const auto level = [&] (double hz)
        {
            const int from = (int) (at * 48000.0), n = 24000;
            double re = 0.0, im = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
                const double ph = juce::MathConstants<double>::twoPi * hz * i / 48000.0;
                re += w * x[(size_t) (from + i)] * std::cos (ph);
                im += w * x[(size_t) (from + i)] * std::sin (ph);
            }
            return std::sqrt (re * re + im * im);
        };
        // The breath wavers the pitch by a few cents, so take the strongest nearby.
        double fund = 1.0e-9, harm = 1.0e-9;
        for (double c = -14.0; c <= 14.0; c += 2.0)
        {
            const double f = midiHz (note) * std::exp2 (c / 1200.0);
            fund = juce::jmax (fund, level (f));
            harm = juce::jmax (harm, level (f * h));
        }
        return 20.0 * std::log10 (harm / fund);
    }

    /** How far off pitch, in cents, by the best-matching lag within a fifth of the note. detectPitch searches
        four octaves, and on the lowest brass notes it can pick a lag between two harmonics instead. */
    double centsNear (const std::vector<float>& x, double at, double sr, int note)
    {
        const double period = sr / midiHz (note);
        const int start = (int) (at * sr), window = (int) (juce::jmax (0.05, 3.0 / midiHz (note)) * sr);
        const auto match = [&] (int lag)
        {
            double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
            for (int i = 0; i < window; ++i)
            {
                const double a = x[(size_t) (start + i)], b = x[(size_t) (start + i + lag)];
                xy += a * b; xx += a * a; yy += b * b;
            }
            return xy / std::sqrt (xx * yy);
        };
        int best = (int) period;
        double top = -2.0;
        for (int lag = (int) (period / 1.5); lag <= (int) (period * 1.5) + 1; ++lag)
            if (const double m = match (lag); m > top) { top = m; best = lag; }
        const double a = match (best - 1), c = match (best + 1), curve = a - 2.0 * top + c;
        const double lag = best + (curve < 0.0 ? 0.5 * (a - c) / curve : 0.0);
        return 1200.0 * std::log2 (period / lag);
    }

    void testVersion19()
    {
        std::cout << "Wind Morph 1.9: breath you can hear, fuller reeds" << std::endl;
        const auto hold = [] (int n, float vel) { return [n, vel] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (n, vel); }; };
        const auto level = [] (const std::vector<float>& x, double sr) { return 20.0 * std::log10 (rmsOf (x, (int) (1.2 * sr), (int) (0.8 * sr))); };

        // 1. Soft notes are really softer, on every instrument, in tune, at every sample rate; a
        // velocity of 0.8 is as loud as on 1.8, so a project moved to 1.9 keeps its balance.
        for (const double sr : { 44100.0, 48000.0, 96000.0 })
        {
            juce::String flat, moved, offPitch;
            double least = 100.0;
            for (const auto& def : wm::instrumentLibrary())
            {
                wm::NoteRange r;
                wm::traditionalRange (def.name, r);
                const bool freeReed = std::string (def.name) == "Hulusi" || std::string (def.name) == "Bawu" || std::string (def.name) == "Sheng";
                for (int n : { r.low, r.low + 5, (r.low + r.high) / 2, r.high - 2 })
                {
                    const juce::String where = " " + juce::String (def.name) + " " + juce::String (n);
                    const auto soft = playSound (def.name, def.name, 9, 2.1, hold (n, 0.1f), {}, steady, sr),
                               usual = playSound (def.name, def.name, 9, 2.1, hold (n, 0.8f), {}, steady, sr),
                               loud = playSound (def.name, def.name, 9, 2.1, hold (n, 1.0f), {}, steady, sr),
                               before = playSound (def.name, def.name, 8, 2.1, hold (n, 0.8f), {}, steady, sr);
                    const double span = level (loud, sr) - level (soft, sr);
                    if (! freeReed) least = juce::jmin (least, span);
                    if (span < (freeReed ? 4.0 : 7.0) || span > 18.0) flat << where << "=" << juce::String (span, 1) << "dB";
                    if (std::abs (level (usual, sr) - level (before, sr)) > 1.5) moved << where;
                    for (const auto* x : { &soft, &loud })
                    {
                        double cents = 0.0;
                        for (double at : { 1.2, 1.35, 1.5, 1.65, 1.8 })
                            cents += centsNear (*x, at, sr, n) / 5.0;
                        if (std::abs (cents) > 12.0) offPitch << where << "=" << juce::String (cents, 0) << "c";
                    }
                }
            }
            const juce::String at = juce::String (sr / 1000.0, 1) + " kHz: ";
            check (flat.isEmpty(), at + "a hard note is at least 7 dB louder than a soft one (free reeds 4; least " + juce::String (least, 1) + ")" + flat);
            check (moved.isEmpty(), at + "a note at velocity 0.8 is as loud as on 1.8" + moved);
            check (offPitch.isEmpty(), at + "soft and loud notes are in tune" + offPitch);
        }

        // 2. A swell on the breath controller is heard, without steps.
        {
            bool ok = true;
            for (const char* name : { "Flute", "Oboe", "Trumpet" })
            {
                const auto x = playSound (name, name, 9, 3.0, [] (double t, wm::WindEngine& e)
                {
                    e.setController (juce::jlimit (0.2f, 1.0f, (float) (0.2 + 0.4 * (t - 0.8))));
                    if (now (t, 0.0)) e.noteOn (72, 0.8f);
                }, {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.breathSource = wm::BreathSource::breathCC; });
                double worst = 0.0;
                for (int i = 38400; i + 4800 < (int) x.size(); i += 2400)
                    worst = juce::jmax (worst, std::abs (20.0 * std::log10 (rmsOf (x, i + 2400, 2400) / rmsOf (x, i, 2400))));
                const double rise = 20.0 * std::log10 (rmsOf (x, 134400, 4800) / rmsOf (x, 33600, 4800));
                ok = ok && rise > 10.0 && worst < 3.0;
            }
            check (ok, "a swell on the breath controller rises more than 10 dB, smoothly");
        }

        // 3. Conical reeds sound their even harmonics; the clarinet keeps its hollow tone but isn't sterile.
        {
            bool cones = true, clarinet = true;
            for (const auto& [name, n] : { std::pair<const char*, int> { "Alto Sax", 61 }, { "Oboe", 64 }, { "Bassoon", 48 } })
            {
                const double was = harmonicDb (playSound (name, name, 8, 2.1, hold (n, 0.8f), {}, steady), 1.4, n, 2),
                             is = harmonicDb (playSound (name, name, 9, 2.1, hold (n, 0.8f), {}, steady), 1.4, n, 2);
                std::cout << "        " << name << " second harmonic " << juce::String (was, 0) << " -> " << juce::String (is, 0) << " dB" << std::endl;
                cones = cones && is > was + 8.0 && is < 6.0;
            }
            for (int n : { 52, 60, 67 })
            {
                const auto x = playSound ("Clarinet", "Clarinet", 9, 2.1, hold (n, 0.8f), {}, steady);
                const double h2 = harmonicDb (x, 1.4, n, 2), h3 = harmonicDb (x, 1.4, n, 3);
                clarinet = clarinet && h2 > -40.0 && h2 < h3 - 4.0;
            }
            check (cones, "sax, oboe and bassoon gain at least 8 dB of second harmonic, without jumping to the octave");
            check (clarinet, "the clarinet's low notes have some even harmonics, still well under the odd ones");
        }

        // 4. Rough treatment stays finite and dies away.
        {
            bool finite = true, silent = true;
            const auto& lib = wm::instrumentLibrary();
            for (int run = 0; run < 60; ++run)
            {
                const double sr = run % 3 == 0 ? 44100.0 : run % 3 == 1 ? 48000.0 : 96000.0;
                juce::Random rng (500 + run);
                const auto& a = lib[(size_t) rng.nextInt ((int) lib.size())];
                const auto& b = lib[(size_t) rng.nextInt ((int) lib.size())];
                const auto x = playSound (a.name, b.name, 9, 5.0, [&] (double t, wm::WindEngine& e)
                {
                    if (t > 2.0) { e.allNotesOff(); return; }
                    if (rng.nextFloat() < 0.02f) e.noteOn (24 + rng.nextInt (84), rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.allNotesOff();
                    if (rng.nextFloat() < 0.01f) e.setPitchBend (rng.nextFloat() * 2.0f - 1.0f);
                    if (rng.nextFloat() < 0.01f) e.setController (rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.setMorph (rng.nextFloat());
                }, {}, [&] (wm::InstrumentParams& p, wm::PerformanceParams& q)
                {
                    for (float* v : { &p.breath, &p.bore, &p.embouchure, &p.brightness, &p.damping, &p.noise, &p.chiff, &p.buzz })
                        *v = rng.nextBool() ? (rng.nextBool() ? 1.0f : 0.0f) : rng.nextFloat();
                    p.attack = rng.nextBool() ? 2.0f : 800.0f;
                    q.mono = rng.nextBool();
                    q.velocitySens = rng.nextFloat();
                    q.breathSource = rng.nextBool() ? wm::BreathSource::breathCC : wm::BreathSource::velocity;
                }, sr);
                for (float v : x) finite = finite && std::isfinite (v);
                silent = silent && rmsOf (x, (int) (4.8 * sr), (int) (0.2 * sr)) < 1.0e-3;
            }
            check (finite && silent, "random playing at extreme settings stays finite and falls silent when the keys are released");
        }

        // 5. A project keeps its sound: 1.8 in, 1.8 out.
        {
            WindMorphProcessor proc, other;
            proc.setSoundVersion (8);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (WindMorphProcessor().getSoundVersion() == PluginConfig::latestSound && other.getSoundVersion() == 8, "new instances play the newest sound; a project on sound 1.8 stays on 1.8");
        }
    }

    void testVersion110()
    {
        std::cout << "Wind Morph 1.10: eight instruments fitted from soft to loud, and the breath pad" << std::endl;
        const auto hold = [] (int n, float vel) { return [n, vel] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (n, vel); }; };
        const auto level = [] (const std::vector<float>& x, double sr) { return 20.0 * std::log10 (rmsOf (x, (int) (1.2 * sr), (int) (0.8 * sr)) + 1.0e-9); };
        const auto lean = [] (float v) { return [v] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.breathLean = v; }; };
        const std::vector<std::pair<const char*, int>> fitted { { "Flute", 67 }, { "Oboe", 67 }, { "Clarinet", 60 }, { "Bassoon", 48 },
                                                                { "Alto Sax", 61 }, { "Trumpet", 62 }, { "French Horn", 53 }, { "Trombone", 50 } };

        // 1. Same loudness as 1.9 at the usual velocity, softer when soft, in tune, at every sample rate.
        for (const double sr : { 44100.0, 48000.0, 96000.0 })
        {
            juce::String moved, flat, offPitch;
            for (const auto& def : fitted)
            {
                const char* name = def.first;
                wm::NoteRange r;
                wm::traditionalRange (name, r);
                for (int n : { r.low + 2, r.low + 8, (r.low + r.high) / 2, r.high - 3 })
                {
                    const juce::String where = " " + juce::String (name) + " " + juce::String (n);
                    const auto soft = playSound (name, name, 10, 2.1, hold (n, 0.1f), {}, steady, sr), usual = playSound (name, name, 10, 2.1, hold (n, 0.8f), {}, steady, sr),
                               loud = playSound (name, name, 10, 2.1, hold (n, 1.0f), {}, steady, sr), before = playSound (name, name, 9, 2.1, hold (n, 0.8f), {}, steady, sr);
                    const double d = level (usual, sr) - level (before, sr), span = level (loud, sr) - level (soft, sr);
                    if (std::abs (d) > 2.0) moved << where << "=" << juce::String (d, 1) << "dB";
                    if (span < 4.0 || span > 25.0) flat << where << "=" << juce::String (span, 1) << "dB";
                    for (const auto* x : { &soft, &loud })
                    {
                        double cents = 0.0;
                        for (double at : { 1.2, 1.35, 1.5, 1.65, 1.8 })
                            cents += centsNear (*x, at, sr, n) / 5.0;
                        if (std::abs (cents) > 12.0) offPitch << where << "=" << juce::String (cents, 0) << "c";
                    }
                }
            }
            const juce::String at = juce::String (sr / 1000.0, 1) + " kHz: ";
            check (moved.isEmpty(), at + "a note at velocity 0.8 is within 2 dB of 1.9" + moved);
            check (flat.isEmpty(), at + "hard notes are 4 to 25 dB louder than soft ones" + flat);
            check (offPitch.isEmpty(), at + "soft and loud notes are in tune" + offPitch);
        }

        // 2. Soft notes are darker than loud ones, and the flute has its second harmonic back.
        {
            juce::String bright;
            for (const auto& [name, n] : fitted)
            {
                const auto soft = playSound (name, name, 10, 2.1, hold (n, 0.1f), {}, steady), loud = playSound (name, name, 10, 2.1, hold (n, 1.0f), {}, steady);
                const double d = harmonicDb (loud, 1.4, n, 5) - harmonicDb (soft, 1.4, n, 5);
                if (d < 4.0) bright << " " << name << "=" << juce::String (d, 1) << "dB";
            }
            check (bright.isEmpty(), "a soft note's fifth harmonic falls at least 4 dB further than its fundamental" + bright);
            const double was = harmonicDb (playSound ("Flute", "Flute", 9, 2.1, hold (67, 0.8f), {}, steady), 1.4, 67, 2),
                         is = harmonicDb (playSound ("Flute", "Flute", 10, 2.1, hold (67, 0.8f), {}, steady), 1.4, 67, 2);
            check (is > was + 12.0, "the flute's second harmonic is back (" + juce::String (was, 0) + " -> " + juce::String (is, 0) + " dB)");
        }

        // 3. The instruments without new recordings sound exactly as on 1.9.
        {
            juce::String changed;
            for (const auto& def : wm::instrumentLibrary())
            {
                if (std::any_of (fitted.begin(), fitted.end(), [&] (const auto& f) { return std::string (f.first) == def.name; }))
                    continue;
                if (playSound (def.name, def.name, 9, 0.8, hold (72, 0.7f)) != playSound (def.name, def.name, 10, 0.8, hold (72, 0.7f)))
                    changed << " " << def.name;
            }
            check (changed.isEmpty(), "every other instrument is identical to 1.9" + changed);
        }

        // 4. The breath pad: up is louder, down is softer, on every sound and instrument, in tune, and it moves without steps.
        for (int sound : { 5, 8, 9, 10, 11 })
        {
            juce::String dead, offPitch;
            for (const auto& def : wm::instrumentLibrary())
            {
                const int n = (def.lowNote + def.highNote) / 2;
                const auto down = playSound (def.name, def.name, sound, 2.1, hold (n, 0.8f), {}, lean (-1.0f)), mid = playSound (def.name, def.name, sound, 2.1, hold (n, 0.8f), {}, lean (0.0f)),
                           up = playSound (def.name, def.name, sound, 2.1, hold (n, 0.8f), {}, lean (1.0f));
                const double d = level (mid, 48000.0) - level (down, 48000.0), u = level (up, 48000.0) - level (mid, 48000.0);
                if (d < 3.0 || u < 0.5) dead << " " << def.name << "=-" << juce::String (d, 1) << "/+" << juce::String (u, 1);
                if (sound >= 9)
                    for (const auto* x : { &down, &up })
                    {
                        double cents = 0.0;
                        for (double at : { 1.2, 1.35, 1.5, 1.65, 1.8 })
                            cents += centsNear (*x, at, 48000.0, n) / 5.0;
                        if (std::abs (cents) > 15.0) offPitch << " " << def.name << "=" << juce::String (cents, 0) << "c";
                    }
            }
            check (dead.isEmpty(), "sound 1." + juce::String (sound) + ": the pad's down is at least 3 dB softer, up at least 0.5 dB louder" + dead);
            check (offPitch.isEmpty(), "sound 1." + juce::String (sound) + ": and in tune" + offPitch);
        }

        // 5. Rough treatment stays finite, no louder than 1.9 lets it, and dies away.
        {
            bool finite = true, silent = true;
            float loudest = 0.0f;
            for (int run = 0; run < 60; ++run)
            {
                const double sr = run % 3 == 0 ? 44100.0 : run % 3 == 1 ? 48000.0 : 96000.0;
                juce::Random rng (900 + run);
                const auto x = playSound (fitted[(size_t) rng.nextInt (8)].first, fitted[(size_t) rng.nextInt (8)].first, 10, 4.0, [&] (double t, wm::WindEngine& e)
                {
                    if (t > 2.0) { e.allNotesOff(); return; }
                    if (rng.nextFloat() < 0.02f) e.noteOn (24 + rng.nextInt (84), rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.allNotesOff();
                    if (rng.nextFloat() < 0.01f) e.setPitchBend (rng.nextFloat() * 2.0f - 1.0f);
                    if (rng.nextFloat() < 0.01f) e.setMorph (rng.nextFloat());
                }, {}, [&] (wm::InstrumentParams& p, wm::PerformanceParams& q)
                {
                    for (float* v : { &p.breath, &p.bore, &p.embouchure, &p.brightness, &p.damping, &p.noise, &p.chiff, &p.vibDepth })
                        *v = rng.nextBool() ? (rng.nextBool() ? 1.0f : 0.0f) : rng.nextFloat();
                    q.mono = rng.nextBool();
                    q.breathLean = rng.nextFloat() * 2.0f - 1.0f;
                }, sr);
                for (float v : x) { finite = finite && std::isfinite (v); loudest = juce::jmax (loudest, std::abs (v)); }
                silent = silent && rmsOf (x, (int) (3.8 * sr), (int) (0.2 * sr)) < 1.0e-3;
            }
            check (finite && silent && loudest < 16.0f, "random playing at extreme settings stays finite and falls silent (peak " + juce::String (loudest, 1) + ")");
        }

        // 6. Projects and patches: the pad is saved, and an older project opens on its own sound with the pad in the middle.
        {
            WindMorphProcessor proc, same, old, moved;
            proc.apvts.getParameter ("breathLean")->setValueNotifyingHost (0.25f);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            same.setStateInformation (state.getData(), (int) state.getSize());
            check (same.getSoundVersion() == PluginConfig::latestSound && std::abs (same.apvts.getRawParameterValue ("breathLean")->load() + 0.5f) < 1.0e-3f, "a project keeps the pad's breath");
            old.setSoundVersion (9);
            old.getStateInformation (state);
            moved.setStateInformation (state.getData(), (int) state.getSize());
            check (moved.getSoundVersion() == 9 && std::abs (moved.apvts.getRawParameterValue ("breathLean")->load()) < 1.0e-6f, "a project on sound 1.9 stays on 1.9, pad in the middle");
        }
    }

    void testVersion111()
    {
        std::cout << "Wind Morph 1.11: open-pipe Eastern flutes and a living dimo" << std::endl;
        const auto hold = [] (int n, float vel) { return [n, vel] (double t, wm::WindEngine& e) { if (now (t, 0.0)) e.noteOn (n, vel); }; };
        const auto level = [] (const std::vector<float>& x, double sr) { return 20.0 * std::log10 (rmsOf (x, (int) (1.2 * sr), (int) (0.8 * sr))); };
        const char* const western[] { "Flute", "Oboe", "Clarinet", "Bassoon", "Alto Sax", "Trumpet", "French Horn", "Trombone" };
        const std::pair<const char*, int> flutes[] { { "Dizi", 72 }, { "Bansuri", 64 }, { "Ney", 62 }, { "Shakuhachi", 69 }, { "Xiao", 64 } };

        // 1. An open pipe has its second harmonic; the old model's third stood far above it.
        {
            bool open = true;
            for (const auto& [name, n] : flutes)
            {
                const auto was = playSound (name, name, 10, 2.1, hold (n, 0.8f), {}, steady), is = playSound (name, name, 11, 2.1, hold (n, 0.8f), {}, steady);
                const double before = harmonicDb (was, 1.4, n, 2) - harmonicDb (was, 1.4, n, 3), after = harmonicDb (is, 1.4, n, 2) - harmonicDb (is, 1.4, n, 3);
                std::cout << "        " << name << " second harmonic over the third " << juce::String (before, 0) << " -> " << juce::String (after, 0) << " dB" << std::endl;
                open = open && after > before + 2.0 && after > -8.0;
            }
            check (open, "the five flutes gain second harmonic against the third");
        }

        // 2. In tune and as loud as on 1.10, soft to hard, at every sample rate.
        for (const double sr : { 44100.0, 48000.0, 96000.0 })
        {
            juce::String moved, offPitch, flat;
            for (const auto& [name, unused] : flutes)
            {
                juce::ignoreUnused (unused);
                wm::NoteRange r;
                wm::traditionalRange (name, r);
                for (int n : { r.low, r.low + 5, (r.low + r.high) / 2, r.high - 2 })
                {
                    const juce::String where = " " + juce::String (name) + " " + juce::String (n);
                    const auto soft = playSound (name, name, 11, 2.1, hold (n, 0.1f), {}, steady, sr), usual = playSound (name, name, 11, 2.1, hold (n, 0.8f), {}, steady, sr),
                               loud = playSound (name, name, 11, 2.1, hold (n, 1.0f), {}, steady, sr), before = playSound (name, name, 10, 2.1, hold (n, 0.8f), {}, steady, sr);
                    const double step = level (usual, sr) - level (before, sr), span = level (loud, sr) - level (soft, sr);
                    if (std::abs (step) > 5.0) moved << where << "=" << juce::String (step, 1) << "dB";   // matched by ear weighting, not by level
                    if (span < 7.0 || span > 20.0) flat << where << "=" << juce::String (span, 1) << "dB";
                    for (const auto* x : { &soft, &usual, &loud })
                    {
                        double cents = 0.0;
                        for (double at : { 1.2, 1.35, 1.5, 1.65, 1.8 })
                            cents += centsNear (*x, at, sr, n) / 5.0;
                        if (std::abs (cents) > 12.0) offPitch << where << "=" << juce::String (cents, 0) << "c";
                    }
                }
            }
            const juce::String at = juce::String (sr / 1000.0, 1) + " kHz: ";
            check (moved.isEmpty(), at + "the flutes keep about their 1.10 level" + moved);
            check (flat.isEmpty(), at + "hard notes are at least 7 dB louder than soft ones" + flat);
            check (offPitch.isEmpty(), at + "the flutes are in tune, soft to hard" + offPitch);
        }


        // 3. Everything else plays exactly as on 1.10, but for the horn, whose high notes now get as much louder as recorded ones.
        {
            juce::String changed;
            for (const auto& def : wm::instrumentLibrary())
            {
                bool refitted = std::string (def.name) == "French Horn";
                for (const auto& f : flutes) refitted = refitted || std::string (f.first) == def.name;
                if (refitted) continue;
                const int n = (def.lowNote + def.highNote) / 2;
                if (playSound (def.name, def.name, 10, 0.6, hold (n, 0.8f)) != playSound (def.name, def.name, 11, 0.6, hold (n, 0.8f)))
                    changed << " " << def.name;
            }
            check (changed.isEmpty(), "every other instrument is bit-identical to 1.10" + changed);
            if (playSound ("Duduk", "Suona", 10, 1.0, hold (67, 0.8f)) != playSound ("Duduk", "Suona", 11, 1.0, hold (67, 0.8f)))
                changed << " Duduk>Suona";
            check (changed.isEmpty(), "and so is a morph between two of them");

            juce::String off;
            for (int n : { 36, 41, 48, 55, 62, 69, 75 })
            {
                const auto at = [&] (int sound, float vel) { return level (playSound ("French Horn", "French Horn", sound, 2.1, hold (n, vel), {}, steady), 48000.0); };
                const double span = at (11, 1.0f) - at (11, 0.1f), step = at (11, 0.8f) - at (10, 0.8f);
                if (span < 7.0 || span > 30.0 || std::abs (step) > 1.5) off << " " << n << "=" << juce::String (span, 1) << "/" << juce::String (step, 1);
            }
            check (off.isEmpty(), "a hard horn note is 7 to 30 dB louder than a soft one, and velocity 0.8 is as loud as on 1.10" + off);
        }

        // 4. The dimo: heard, driven by the air in the tube, and tuned by its tension.
        {
            const auto dizi = [&] (float tension, float buzz, float vel)
            {
                return playSound ("Dizi", "Dizi", 11, 2.1, hold (74, vel), {}, [=] (wm::InstrumentParams& p, wm::PerformanceParams& q)
                {
                    steady (p, q);
                    q.membraneTension = tension;
                    p.buzz = buzz * p.buzz;
                });
            };
            const auto edge = [&] (const std::vector<float>& x) { double e = 0.0; for (int h = 7; h <= 12; ++h) e += std::pow (10.0, harmonicDb (x, 1.4, 74, h) / 10.0); return 10.0 * std::log10 (e); };
            const double off = edge (dizi (0.5f, 0.0f, 0.8f)), on = edge (dizi (0.5f, 1.0f, 0.8f)), slack = edge (dizi (0.0f, 1.0f, 0.8f)), tight = edge (dizi (1.0f, 1.0f, 0.8f));
            std::cout << "        dimo, harmonics 7 to 12: off " << juce::String (off, 1) << ", loose " << juce::String (slack, 1) << ", middle " << juce::String (on, 1)
                      << ", tight " << juce::String (tight, 1) << " dB" << std::endl;
            check (on > off + 4.0, "the dimo adds its edge to the dizi");
            check (std::abs (slack - tight) > 1.0, "its tension changes the sound");
        }

        // 5. Blown far too hard the flute jumps to its octave, nowhere else; slurs and random playing stay sane.
        {
            bool octave = true;
            for (const auto& [name, n] : flutes)
            {
                const auto x = playSound (name, name, 11, 2.1, hold (n, 1.0f), {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); p.breath = 1.0f; });
                float peak = 0.0f;
                for (float v : x) { octave = octave && std::isfinite (v); peak = juce::jmax (peak, std::abs (v)); }
                octave = octave && peak < 4.0f && rmsOf (x, 67200, 28800) > 0.005;
            }
            check (octave, "full breath stays finite and sounding");

            bool finite = true, silent = true;
            for (int run = 0; run < 40; ++run)
            {
                const double sr = run % 3 == 0 ? 44100.0 : run % 3 == 1 ? 48000.0 : 96000.0;
                juce::Random rng (900 + run);
                const auto& b = wm::instrumentLibrary()[(size_t) rng.nextInt ((int) wm::instrumentLibrary().size())];
                const auto x = playSound (run % 2 == 0 ? flutes[run / 2 % 5].first : western[run / 2 % 8], b.name, 11, 5.0, [&] (double t, wm::WindEngine& e)
                {
                    if (t > 2.0) { e.allNotesOff(); return; }
                    if (rng.nextFloat() < 0.02f) e.noteOn (24 + rng.nextInt (84), rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.allNotesOff();
                    if (rng.nextFloat() < 0.01f) e.setPitchBend (rng.nextFloat() * 2.0f - 1.0f);
                    if (rng.nextFloat() < 0.01f) e.setController (rng.nextFloat());
                    if (rng.nextFloat() < 0.01f) e.setMorph (rng.nextFloat());
                }, {}, [&] (wm::InstrumentParams& p, wm::PerformanceParams& q)
                {
                    for (float* v : { &p.breath, &p.bore, &p.embouchure, &p.brightness, &p.damping, &p.noise, &p.chiff, &p.buzz })
                        *v = rng.nextBool() ? (rng.nextBool() ? 1.0f : 0.0f) : rng.nextFloat();
                    p.attack = rng.nextBool() ? 2.0f : 800.0f;
                    q.membraneTension = rng.nextFloat();
                    q.mono = rng.nextBool();
                    q.breathLean = rng.nextFloat() * 2.0f - 1.0f;
                    q.breathSource = rng.nextBool() ? wm::BreathSource::breathCC : wm::BreathSource::velocity;
                }, sr);
                for (float v : x) finite = finite && std::isfinite (v) && std::abs (v) < 50.0f;
                silent = silent && rmsOf (x, (int) (4.8 * sr), (int) (0.2 * sr)) < 1.0e-3;
            }
            check (finite && silent, "random playing at extreme settings stays finite and falls silent when the keys are released");
        }

        // 6. A pipe speaks without being tongued: when a held note morphs into it, slowly or at once, or the breath rises from nothing.
        {
            juce::String silent, jumps;
            for (const auto& [name, n] : flutes)
                for (const char* from : { "Flute", "Trumpet", "Duduk" })
                    for (const double span : { 0.05, 2.0 })
                    {
                        const auto x = playSound (from, name, 11, 4.0, [n = n, span] (double t, wm::WindEngine& e)
                        {
                            e.setMorph ((float) juce::jlimit (0.0, 1.0, (t - 1.0) / span));
                            if (now (t, 0.0)) e.noteOn (n, 0.8f);
                        });
                        const auto own = playSound (name, name, 11, 2.1, hold (n, 0.8f));
                        if (std::abs (20.0 * std::log10 (rmsOf (x, 163200, 24000) / rmsOf (own, 67200, 24000))) > 3.0)
                            silent << " " << from << ">" << name;
                        for (int i = 38400; span > 1.0 && i + 3840 < (int) x.size(); i += 1920)
                            if (std::abs (20.0 * std::log10 (rmsOf (x, i + 1920, 1920) / rmsOf (x, i, 1920))) > 3.0)
                                { jumps << " " << from << ">" << name; break; }
                    }
            check (silent.isEmpty(), "a held note that morphs into a flute ends up as loud as the flute" + silent);
            check (jumps.isEmpty(), "and gets there without a jump" + jumps);

            juce::String mute;
            for (const auto& [name, n] : flutes)
            {
                const auto x = playSound (name, name, 11, 5.0, [n = n] (double t, wm::WindEngine& e)
                {
                    e.setController (juce::jlimit (0.0f, 0.8f, (float) (0.3 * (t - 0.5))));
                    if (now (t, 0.0)) e.noteOn (n, 0.8f);
                }, {}, [] (wm::InstrumentParams& p, wm::PerformanceParams& q) { steady (p, q); q.breathSource = wm::BreathSource::breathCC; });
                if (rmsOf (x, 192000, 24000) < 0.1) mute << " " << name;
            }
            check (mute.isEmpty(), "a breath controller rising from nothing makes them speak" + mute);
        }

        // 7. A project keeps its sound, and one saved before the dimo's tension existed gets the middle.
        {
            WindMorphProcessor proc, other;
            proc.setSoundVersion (10);
            juce::MemoryBlock state;
            proc.getStateInformation (state);
            other.setStateInformation (state.getData(), (int) state.getSize());
            check (WindMorphProcessor().getSoundVersion() == 11 && other.getSoundVersion() == 10, "new instances play 1.11; a project on sound 1.10 stays on 1.10");
            check (proc.apvts.getRawParameterValue ("dimoTension")->load() == 0.5f, "the dimo's tension starts in the middle");
        }
    }
#endif

    void testEditor (const juce::File& outDir)
    {
        std::cout << "Editor" << std::endl;
        WindMorphProcessor proc;
        proc.prepareToPlay (48000.0, 256);
        proc.loadFactoryPatch (23);   // Dizi to Xiao
        const double previousScale = WindMorphProcessor::getPreferredWindowScale();
        WindMorphProcessor::setPreferredWindowScale (1.0);

        // Some signal for the scope.
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 74, 0.8f), 0);
        for (int i = 0; i < 100; ++i) { proc.processBlock (buf, midi); midi.clear(); }

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* editor = dynamic_cast<WindMorphEditor*> (ed.get());
        check (editor != nullptr
                 && editor->getWidth() == juce::roundToInt (WindMorphEditor::baseWidth * WindMorphEditor::openingScale()),
               "editor opens at the chosen size, fitted to the screen");
        check (WindMorphEditor::scaleToFit (1.0, { 0, 0, 2560, 1440 }) == 1.0, "a big screen gets the full size");
        check (WindMorphEditor::scaleToFit (1.0, { 0, 0, 1280, 640 }) < 0.75, "a short screen gets a smaller window");
        check (WindMorphEditor::scaleToFit (1.0, { 0, 0, 640, 480 }) == 0.6, "never below the smallest size");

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
#if WM_VARIANT >= 5
        editor->showPage (1);
        if (outDir != juce::File())
        {
            juce::PNGImageFormat png;
            juce::FileOutputStream s (outDir.getChildFile ("editor-shape.png"));
            if (s.openedOk()) { s.setPosition (0); s.truncate(); png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f), s); }
        }
        editor->showPage (0);
#endif

        editor->setSize (WindMorphEditor::baseWidth * 3 / 4, WindMorphEditor::baseHeight * 3 / 4);
        check (editor->createComponentSnapshot (editor->getLocalBounds()).isValid(), "editor scales down");
        ed.reset();
        check (std::abs (WindMorphProcessor::getPreferredWindowScale() - 0.75) < 0.01, "the chosen size is remembered");
        WindMorphProcessor::setPreferredWindowScale (previousScale);

#if WM_VARIANT >= 5
        // A note outside the range is counted, so the window can say so.
        proc.loadFactoryPatch (0);
        int note = -1;
        const int before = proc.getSkippedNotes (note);
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        proc.processBlock (buf, midi);
        check (proc.getSkippedNotes (note) == before + 1 && note == 60, "middle C on a dizi is reported as skipped");
        if (outDir != juce::File())
        {
            std::unique_ptr<juce::AudioProcessorEditor> warned (proc.createEditor());
            midi.clear();
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
            proc.processBlock (buf, midi);
            dynamic_cast<WindMorphEditor*> (warned.get())->setDarkMode (false);   // redraws at once
            juce::PNGImageFormat png;
            juce::FileOutputStream s (outDir.getChildFile ("editor-skipped-note.png"));
            if (s.openedOk())
            {
                s.setPosition (0);
                s.truncate();
                png.writeImageToStream (warned->createComponentSnapshot (warned->getLocalBounds()), s);
            }
        }
#endif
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
#if WM_VARIANT >= 1
    testVersion2();
#endif
#if WM_VARIANT >= 2
    testInstruments (3);
    testMorphs (3);
    testVersion3();
#endif
#if WM_VARIANT >= 3
    testVersion4();
#endif
#if WM_VARIANT >= 4
    testVersion5();
#endif
#if WM_VARIANT >= 5
    testVersion15();
    testInstruments (7);
    testMorphs (7);
    testVersion16();
    testInstruments (8);
    testMorphs (8);
    testVersion17();
    testInstruments (9);
    testMorphs (9);
    testVersion18();
    testInstruments (10);
    testMorphs (10);
    testVersion19();
    testInstruments (11);
    testMorphs (11);
    testVersion110();
    testInstruments (12);
    testMorphs (12);
    testVersion111();
#endif
    testEditor (outDir);

    std::cout << (failures == 0 ? "ALL OK" : juce::String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
