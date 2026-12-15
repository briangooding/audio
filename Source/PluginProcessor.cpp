#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier slotANameProperty ("slotAName");
    const juce::Identifier slotBNameProperty ("slotBName");
    const juce::Identifier patchNameProperty ("patchName");
    const juce::Identifier darkModeProperty ("darkMode");
    const juce::Identifier tooltipsProperty ("tooltips");

    const juce::Identifier slotNameProperty (int slot) { return slot == 0 ? slotANameProperty : slotBNameProperty; }

    // Performance parameters (not part of an instrument).
    namespace id
    {
        const juce::String morph = "morph", wheel = "morphWheel", mode = "playMode", glide = "glide",
                           source = "breathSource", velocity = "velocitySens", bend = "bendRange",
                           verbMix = "reverbMix", verbSize = "reverbSize", gain = "gain";
    }

    /** Interface preferences that new instances start with: the last choice made in any instance. */
    std::unique_ptr<juce::PropertiesFile> openPreferences()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Wind Morph";
        o.filenameSuffix = ".settings";
        o.folderName = "Wind Morph";
        o.osxLibrarySubFolder = "Application Support";
        return std::make_unique<juce::PropertiesFile> (o);
    }

    juce::NormalisableRange<float> rangeFor (const SlotParam& p)
    {
        juce::NormalisableRange<float> r (p.minValue, p.maxValue);
        if (p.logarithmic)
            r.setSkewForCentre (std::sqrt (p.minValue * p.maxValue));
        return r;
    }

    juce::String formatValue (float v, const char* unit)
    {
        const juce::String u (unit);
        if (u == "%")   return juce::String (juce::roundToInt (v * 100.0f)) + "%";
        if (u == "Hz")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        if (u == "rate") return juce::String (v, 1) + " Hz";
        if (u == "ms")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
        if (u == "dB")  return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
        return juce::String (v, 2);
    }
}

//==============================================================================
const std::vector<SlotParam>& WindMorphProcessor::slotParams()
{
    // Index 0 is the exciter (a choice); the rest follow InstrumentParams.
    static const std::vector<SlotParam> params {
        { "exciter",    "Exciter",    0.0f, 2.0f, 0.0f, false, "",
          "Exciter: what sets the air vibrating. Jet is air blown across an edge (dizi, xiao, flute). Reed is a vibrating reed (duduk, suona, clarinet, oboe). Lips is the player's lips buzzing (trumpet, horn)." },
        { "breath",     "Breath",     0.0f, 1.0f, 0.7f, false, "%",
          "Breath: how hard the instrument is blown. More breath is louder and brighter; a jet blown very hard jumps up to the octave, like a real flute." },
        { "bore",       "Bore",       0.0f, 1.0f, 0.5f, false, "%",
          "Bore: the shape of the tube. For reeds, 0% is conical (oboe, sax, suona: every harmonic) and 100% cylindrical (clarinet, duduk: hollow, odd harmonics). For jets it balances the edge and the open end; for lips, the bell." },
        { "embouchure", "Embouchure", 0.0f, 1.0f, 0.5f, false, "%",
          "Embouchure: the player's mouth. For jets the length of the air jet (longer is darker and more stable); for reeds how firmly the reed is held; for lips their tension." },
        { "brightness", "Brightness", 0.0f, 1.0f, 0.5f, false, "%",
          "Brightness: how little the bore damps the high harmonics. Low is soft and round, high is bright and edgy." },
        { "damping",    "Damping",    0.0f, 1.0f, 0.3f, false, "%",
          "Damping: overall losses in the tube. More damping is a softer, less ringing tone." },
        { "noise",      "Noise",      0.0f, 1.0f, 0.2f, false, "%",
          "Noise: breath noise, both in the tone and heard as air. The xiao and ney are mostly breath." },
        { "chiff",      "Chiff",      0.0f, 1.0f, 0.2f, false, "%",
          "Chiff: the burst of air at the start of each note, like a tongued or spat attack." },
        { "buzz",       "Buzz",       0.0f, 1.0f, 0.0f, false, "%",
          "Buzz: a vibrating membrane over a hole in the tube. This is the dizi's dimo, which gives it a bright, buzzing edge. On reeds it adds rasp." },
        { "bodyFreq",   "Body Freq",  200.0f, 5000.0f, 1000.0f, true, "Hz",
          "Body Freq: where the instrument's body resonates. Low is dark (duduk, horn); high is nasal or bright (oboe, suona, dizi)." },
        { "bodyGain",   "Body",      -12.0f, 12.0f, 0.0f, false, "dB",
          "Body: how strong the body resonance is. Negative values scoop that region out instead." },
        { "vibDepth",   "Vibrato",    0.0f, 1.0f, 0.2f, false, "%",
          "Vibrato: depth of the vibrato (100% is 45 cents). It fades in after each note starts, as players do, and also pulses the breath." },
        { "vibRate",    "Vib Rate",   2.0f, 9.0f, 5.0f, true, "rate",
          "Vib Rate: speed of the vibrato." },
        { "scoop",      "Scoop",      0.0f, 1.0f, 0.0f, false, "%",
          "Scoop: notes start flat and bend up into pitch, the ornament heard on the duduk, shakuhachi and bansuri. Higher values bend further and slower." },
        { "attack",     "Attack",     5.0f, 800.0f, 60.0f, true, "ms",
          "Attack: how quickly the breath builds at the start of a note." },
        { "release",    "Release",    20.0f, 2000.0f, 150.0f, true, "ms",
          "Release: how quickly the breath stops when a note ends." },
        { "level",      "Level",     -12.0f, 12.0f, 0.0f, false, "dB",
          "Level: this instrument's volume, to balance it against the other one." },
    };
    return params;
}

juce::AudioProcessorValueTreeState::ParameterLayout WindMorphProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    int version = 1;

    for (int slot = 0; slot < 2; ++slot)
    {
        const auto prefix = slotPrefix (slot);
        const juce::String slotName = slot == 0 ? "A " : "B ";

        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("slot" + juce::String (slot), "Instrument " + slotName, " | ");
        for (const auto& p : slotParams())
        {
            const juce::ParameterID pid (prefix + p.suffix, version);
            if (juce::String (p.suffix) == "exciter")
            {
                group->addChild (std::make_unique<juce::AudioParameterChoice> (pid, slotName + p.name,
                                                                               juce::StringArray { "Jet", "Reed", "Lips" }, 0));
                continue;
            }

            const auto unit = p.unit;
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                pid, slotName + p.name, rangeFor (p), p.defaultValue,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                    [unit] (float v, int) { return formatValue (v, unit); })));
        }
        layout.add (std::move (group));
    }

    auto percent = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::morph, version), "Morph",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::wheel, version), "Mod Wheel to Morph",
                                                             juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id::mode, version), "Play Mode",
                                                              juce::StringArray { "Mono (legato)", "Poly" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::glide, version), "Glide",
                                                             juce::NormalisableRange<float> (0.0f, 600.0f, 0.0f, 0.5f), 60.0f,
                                                             juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                                                 [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id::source, version), "Breath Source",
                                                              juce::StringArray { "Velocity", "Breath (CC2)", "Expression (CC11)", "Aftertouch" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::velocity, version), "Velocity Sens",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::bend, version), "Bend Range",
                                                             juce::NormalisableRange<float> (0.0f, 12.0f, 1.0f), 2.0f,
                                                             juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                                                 [] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::verbMix, version), "Reverb",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.22f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::verbSize, version), "Room Size",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::gain, version), "Gain",
                                                             juce::NormalisableRange<float> (-24.0f, 6.0f), 0.0f,
                                                             juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                                                 [] (float v, int) { return formatValue (v, "dB"); })));
    return layout;
}

//==============================================================================
WindMorphProcessor::WindMorphProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WindMorph", createParameterLayout())
{
    for (int slot = 0; slot < 2; ++slot)
        for (const auto& p : slotParams())
            slotPtrs[(size_t) slot].values.push_back (apvts.getRawParameterValue (slotPrefix (slot) + p.suffix));

    morphParam    = apvts.getRawParameterValue (id::morph);
    wheelParam    = apvts.getRawParameterValue (id::wheel);
    modeParam     = apvts.getRawParameterValue (id::mode);
    glideParam    = apvts.getRawParameterValue (id::glide);
    sourceParam   = apvts.getRawParameterValue (id::source);
    velParam      = apvts.getRawParameterValue (id::velocity);
    bendParam     = apvts.getRawParameterValue (id::bend);
    verbMixParam  = apvts.getRawParameterValue (id::verbMix);
    verbSizeParam = apvts.getRawParameterValue (id::verbSize);
    gainParam     = apvts.getRawParameterValue (id::gain);

    // A new instance opens on the first factory patch, in the skin last chosen.
    loadFactoryPatch (0);
    if (auto prefs = openPreferences())
        apvts.state.setProperty (darkModeProperty, prefs->getBoolValue ("darkMode", false), nullptr);
    apvts.state.setProperty (tooltipsProperty, true, nullptr);
}

bool WindMorphProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void WindMorphProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    engine.setMorph (morphParam->load());
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    monoSize = juce::jmax (samplesPerBlock, 512);
    mono.allocate ((size_t) monoSize, true);
    keyboardState.reset();
}

//==============================================================================
wm::InstrumentParams WindMorphProcessor::readSlot (int slot) const
{
    const auto& v = slotPtrs[(size_t) slot].values;
    auto get = [&v] (size_t i) { return v[i]->load (std::memory_order_relaxed); };

    wm::InstrumentParams p;
    p.exciter    = juce::jlimit (0, 2, juce::roundToInt (get (0)));
    p.breath     = get (1);
    p.bore       = get (2);
    p.embouchure = get (3);
    p.brightness = get (4);
    p.damping    = get (5);
    p.noise      = get (6);
    p.chiff      = get (7);
    p.buzz       = get (8);
    p.bodyFreq   = get (9);
    p.bodyGain   = get (10);
    p.vibDepth   = get (11);
    p.vibRate    = get (12);
    p.scoop      = get (13);
    p.attack     = get (14);
    p.release    = get (15);
    p.level      = get (16);
    return p;
}

wm::InstrumentParams WindMorphProcessor::getSlot (int slot) const
{
    return readSlot (slot);
}

void WindMorphProcessor::setParam (const juce::String& paramId, float value)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (paramId)))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void WindMorphProcessor::setSlot (int slot, const wm::InstrumentParams& p)
{
    const auto prefix = slotPrefix (slot);
    const float values[] = { (float) p.exciter, p.breath, p.bore, p.embouchure, p.brightness, p.damping, p.noise,
                             p.chiff, p.buzz, p.bodyFreq, p.bodyGain, p.vibDepth, p.vibRate, p.scoop,
                             p.attack, p.release, p.level };
    const auto& specs = slotParams();
    for (size_t i = 0; i < specs.size(); ++i)
        setParam (prefix + specs[i].suffix, values[i]);
}

void WindMorphProcessor::loadInstrument (int slot, int libraryIndex)
{
    const auto& lib = wm::instrumentLibrary();
    if (! juce::isPositiveAndBelow (libraryIndex, (int) lib.size()))
        return;

    setSlot (slot, lib[(size_t) libraryIndex].params);
    apvts.state.setProperty (slotNameProperty (slot), lib[(size_t) libraryIndex].name, nullptr);
    sendChangeMessage();
}

juce::String WindMorphProcessor::getSlotName (int slot) const
{
    return apvts.state.getProperty (slotNameProperty (slot)).toString();
}

bool WindMorphProcessor::isSlotEdited (int slot) const
{
    const int index = wm::findInstrument (getSlotName (slot).toStdString());
    if (index < 0)
        return false;

    // Compare in each parameter's own 0..1 range, so tiny rounding never counts.
    const auto& ref = wm::instrumentLibrary()[(size_t) index].params;
    const float refValues[] = { (float) ref.exciter, ref.breath, ref.bore, ref.embouchure, ref.brightness, ref.damping, ref.noise,
                                ref.chiff, ref.buzz, ref.bodyFreq, ref.bodyGain, ref.vibDepth, ref.vibRate, ref.scoop,
                                ref.attack, ref.release, ref.level };
    const auto& specs = slotParams();
    for (size_t i = 0; i < specs.size(); ++i)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (slotPrefix (slot) + specs[i].suffix)))
            if (std::abs (p->getValue() - p->convertTo0to1 (refValues[i])) > 0.002f)
                return true;
    return false;
}

//==============================================================================
int WindMorphProcessor::getNumPrograms()
{
    return (int) wm::factoryPatches().size();
}

void WindMorphProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, getNumPrograms()))
        loadFactoryPatch (index);
}

const juce::String WindMorphProcessor::getProgramName (int index)
{
    const auto& patches = wm::factoryPatches();
    return juce::isPositiveAndBelow (index, (int) patches.size()) ? juce::String (patches[(size_t) index].name) : juce::String();
}

void WindMorphProcessor::loadFactoryPatch (int index)
{
    const auto& patches = wm::factoryPatches();
    if (! juce::isPositiveAndBelow (index, (int) patches.size()))
        return;

    const auto& fp = patches[(size_t) index];
    currentProgram = index;
    loadInstrument (0, wm::findInstrument (fp.instrumentA));
    loadInstrument (1, wm::findInstrument (fp.instrumentB));
    setParam (id::morph, fp.morph);
    setParam (id::wheel, fp.morphWheel);
    setParam (id::mode, fp.mono ? 0.0f : 1.0f);
    setParam (id::glide, fp.glideMs);
    setParam (id::verbMix, fp.reverbMix);
    setParam (id::verbSize, fp.reverbSize);
    apvts.state.setProperty (patchNameProperty, fp.name, nullptr);
    sendChangeMessage();
}

//==============================================================================
bool WindMorphProcessor::savePatch (const juce::File& file)
{
    juce::ValueTree patch (patchRootType);
    patch.setProperty ("version", 1, nullptr);
    patch.setProperty ("name", file.getFileNameWithoutExtension(), nullptr);
    patch.setProperty ("instrumentA", getSlotName (0), nullptr);
    patch.setProperty ("instrumentB", getSlotName (1), nullptr);

    // Values in their real units, so a patch file is readable.
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            juce::ValueTree v ("PARAM");
            v.setProperty ("id", p->getParameterID(), nullptr);
            v.setProperty ("value", p->convertFrom0to1 (p->getValue()), nullptr);
            patch.appendChild (v, nullptr);
        }

    const auto xml = patch.createXml();
    if (xml == nullptr)
        return false;

    // Written to a temporary file first, so a failed save never damages an existing patch.
    file.getParentDirectory().createDirectory();
    juce::TemporaryFile temp (file);
    if (! xml->writeTo (temp.getFile()) || ! temp.overwriteTargetFileWithTemporary())
        return false;

    apvts.state.setProperty (patchNameProperty, file.getFileNameWithoutExtension(), nullptr);
    sendChangeMessage();
    return true;
}

void WindMorphProcessor::applyPatchTree (const juce::ValueTree& patch)
{
    for (const auto& v : patch)
        if (v.hasType ("PARAM"))
            setParam (v["id"].toString(), (float) v["value"]);

    apvts.state.setProperty (slotANameProperty, patch["instrumentA"].toString(), nullptr);
    apvts.state.setProperty (slotBNameProperty, patch["instrumentB"].toString(), nullptr);
}

bool WindMorphProcessor::loadPatch (const juce::File& file)
{
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return false;

    const auto patch = juce::ValueTree::fromXml (*xml);
    if (! patch.hasType (patchRootType))
        return false;

    applyPatchTree (patch);
    apvts.state.setProperty (patchNameProperty, file.getFileNameWithoutExtension(), nullptr);
    sendChangeMessage();
    return true;
}

juce::String WindMorphProcessor::getPatchName() const
{
    return apvts.state.getProperty (patchNameProperty).toString();
}

bool WindMorphProcessor::isDarkMode() const          { return (bool) apvts.state.getProperty (darkModeProperty, false); }
bool WindMorphProcessor::areTooltipsEnabled() const  { return (bool) apvts.state.getProperty (tooltipsProperty, true); }

void WindMorphProcessor::setDarkMode (bool dark)
{
    apvts.state.setProperty (darkModeProperty, dark, nullptr);
    if (auto prefs = openPreferences())
    {
        prefs->setValue ("darkMode", dark);
        prefs->saveIfNeeded();
    }
}

void WindMorphProcessor::setTooltipsEnabled (bool enabled)
{
    apvts.state.setProperty (tooltipsProperty, enabled, nullptr);
}

//==============================================================================
void WindMorphProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const auto state = apvts.copyState();
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void WindMorphProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.hasType (apvts.state.getType()))
        {
            apvts.replaceState (state);
            sendChangeMessage();
        }
    }
}

//==============================================================================
void WindMorphProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allNotesOff();
    else if (m.isSustainPedalOn())
        engine.setSustain (true);
    else if (m.isSustainPedalOff())
        engine.setSustain (false);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float v = (float) m.getControllerValue() / 127.0f;
        const int source = juce::roundToInt (sourceParam->load());
        if (cc == 1)                        modWheel = v;
        else if (cc == 2 && source == 1)    engine.setController (v);
        else if (cc == 11 && source == 2)   engine.setController (v);
    }
    else if (m.isChannelPressure() && juce::roundToInt (sourceParam->load()) == 3)
        engine.setController ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch() && juce::roundToInt (sourceParam->load()) == 3)
        engine.setController ((float) m.getAfterTouchValue() / 127.0f);
}

void WindMorphProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // The on-screen keyboard plays too.
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    if (numSamples > monoSize)
    {
        monoSize = numSamples;
        mono.allocate ((size_t) monoSize, true);   // only if the host breaks its promised block size
    }

    wm::PerformanceParams perf;
    perf.mono = juce::roundToInt (modeParam->load()) == 0;
    perf.glideMs = glideParam->load();
    perf.breathSource = (wm::BreathSource) juce::jlimit (0, 3, juce::roundToInt (sourceParam->load()));
    perf.velocitySens = velParam->load();
    perf.bendRange = bendParam->load();
    engine.setPerformance (perf);
    engine.setInstruments (readSlot (0), readSlot (1));

    // MIDI is handled at its exact sample position.
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            engine.setMorph (juce::jlimit (0.0f, 1.0f, morphParam->load() + wheelParam->load() * modWheel));
            engine.render (mono.get() + pos, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
    {
        engine.setMorph (juce::jlimit (0.0f, 1.0f, morphParam->load() + wheelParam->load() * modWheel));
        engine.render (mono.get() + pos, numSamples - pos);
    }
    midi.clear();
    heardMorph.store (engine.getSmoothedMorph(), std::memory_order_relaxed);

    // Stereo: the dry instrument in the centre, the room around it.
    const int channels = buffer.getNumChannels();
    for (int ch = 0; ch < channels; ++ch)
        buffer.copyFrom (ch, 0, mono.get(), numSamples);

    juce::Reverb::Parameters rp;
    const float mix = verbMixParam->load();
    rp.roomSize = 0.35f + 0.6f * verbSizeParam->load();
    rp.damping = 0.45f;
    // juce::Reverb scales dry by 2 and wet by 3 internally; these leave the
    // dry instrument at about -6 dB with headroom for the room.
    rp.wetLevel = mix * 0.2f;
    rp.dryLevel = 0.25f * (1.0f - 0.4f * mix);
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (channels >= 2)
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
    else
        reverb.processMono (buffer.getWritePointer (0), numSamples);

    // Gain, smoothed, then a gentle safety limit.
    const float target = juce::Decibels::decibelsToGain (gainParam->load());
    for (int ch = 0; ch < channels; ++ch)
    {
        float g = smoothedGain;
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            g += (target - g) * 0.002f;
            const float x = d[i] * g;
            d[i] = std::abs (x) < 0.9f ? x : std::copysign (0.9f + 0.1f * std::tanh ((std::abs (x) - 0.9f) * 10.0f), x);
        }
        if (ch == channels - 1)
            smoothedGain = g;
    }

    // Scope: the dry instrument.
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = mono[i];
        w = (w + 1) % scopeSize;
    }
    scopeWrite.store (w, std::memory_order_release);
}

void WindMorphProcessor::copyScope (float* dest, int numSamples) const noexcept
{
    numSamples = juce::jmin (numSamples, scopeSize);
    const int w = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < numSamples; ++i)
        dest[i] = scope[(size_t) ((w - numSamples + i + scopeSize) % scopeSize)];
}

juce::AudioProcessorEditor* WindMorphProcessor::createEditor()
{
    return new WindMorphEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WindMorphProcessor();
}
