#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <regex>

namespace
{
    const juce::Identifier slotANameProperty ("slotAName");
    const juce::Identifier slotBNameProperty ("slotBName");
    const juce::Identifier patchNameProperty ("patchName");
    const juce::Identifier darkModeProperty ("darkMode");
    const juce::Identifier tooltipsProperty ("tooltips");
    const juce::Identifier refFolderAProperty ("refFolderA"), refFolderBProperty ("refFolderB");
    const juce::Identifier soundVersionProperty ("soundVersion");

    const juce::Identifier slotNameProperty (int slot) { return slot == 0 ? slotANameProperty : slotBNameProperty; }

    // Performance parameters (not part of an instrument).
    namespace id
    {
        const juce::String morph = "morph", wheel = "morphWheel", mode = "playMode", glide = "glide",
                           source = "breathSource", velocity = "velocitySens", bend = "bendRange",
                           verbMix = "reverbMix", verbSize = "reverbSize", gain = "gain",
                           tradition = "tradition", tuning = "tuning", tonic = "tonic", drone = "drone", range = "range",
                           dimoTension = "dimoTension";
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

    juce::StringArray tonicChoices()
    {
        return { "Instrument's key", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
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
#if WM_VARIANT >= 1
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (prefix + "on", version), slotName + "On", true));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (prefix + "refOn", version), slotName + "Reference On", false));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (prefix + "refMix", version), slotName + "Reference Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
#endif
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
#if WM_VARIANT >= 2
    // Wind Morph 3: Eastern playing.
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::tradition, 3), "Tradition",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, percent));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id::tuning, 3), "Tuning",
                                                              juce::StringArray { "Equal", "Traditional" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id::tonic, 3), "Tonic",
                                                              tonicChoices(), 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::drone, 3), "Drone",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, percent));
#endif
#if WM_VARIANT >= 3
    // Wind Morph 4: notes outside the instrument's traditional range are silent.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID (id::range, 4), "Range",
                                                              juce::StringArray { "Traditional", "Any note" }, 0));
#endif
#if WM_VARIANT >= 5
    // Sound 1.6: recordings step back while the model attacks, slurs and slides.
    // Off by default, and last, so nothing before it moves.
    for (int slot = 0; slot < 2; ++slot)
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID (slotPrefix (slot) + "refAttack", 6),
                                                                juce::String (slot == 0 ? "A " : "B ") + "Model Attacks", false));
    // 1.10.0: the Play page's up and down. In the middle it changes nothing, on any sound.
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID ("breathLean", 7), "Breath (Play page)",
                                                             juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    // Sound 1.11: how tightly the dizi's membrane is stretched. 50% is the tension fitted to the recordings.
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID (id::dimoTension, 10), "Dimo Tension",
                                                             juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, percent));
#endif
    return layout;
}

//==============================================================================
WindMorphProcessor::WindMorphProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, PluginConfig::stateType, createParameterLayout())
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

#if WM_VARIANT >= 1
    for (int slot = 0; slot < 2; ++slot)
    {
        slotOnParam[(size_t) slot] = apvts.getRawParameterValue (slotPrefix (slot) + "on");
        refOnParam[(size_t) slot]  = apvts.getRawParameterValue (slotPrefix (slot) + "refOn");
        refMixParam[(size_t) slot] = apvts.getRawParameterValue (slotPrefix (slot) + "refMix");
    }
#endif
#if WM_VARIANT >= 2
    traditionParam = apvts.getRawParameterValue (id::tradition);
    tuningParam    = apvts.getRawParameterValue (id::tuning);
    tonicParam     = apvts.getRawParameterValue (id::tonic);
    droneParam     = apvts.getRawParameterValue (id::drone);
#endif
#if WM_VARIANT >= 3
    rangeParam     = apvts.getRawParameterValue (id::range);
#endif
#if WM_VARIANT >= 5
    for (int slot = 0; slot < 2; ++slot)
        refAttackParam[(size_t) slot] = apvts.getRawParameterValue (slotPrefix (slot) + "refAttack");
    breathLeanParam = apvts.getRawParameterValue ("breathLean");
    dimoTensionParam = apvts.getRawParameterValue (id::dimoTension);
#endif

    // A new instance opens on the first factory patch, in the skin last chosen.
    loadFactoryPatch (0);
    if (auto prefs = openPreferences())
        apvts.state.setProperty (darkModeProperty, prefs->getBoolValue ("darkMode", false), nullptr);
    apvts.state.setProperty (tooltipsProperty, true, nullptr);
}

WindMorphProcessor::~WindMorphProcessor()
{
#if WM_VARIANT >= 1
    shuttingDown = true;
    referencePool.removeAllJobs (true, 10000);
#endif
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
#if WM_VARIANT >= 1
    reloadReference (slot);
#endif
#if WM_VARIANT >= 2
    updateTraditions();
#endif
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
#if WM_VARIANT >= 1
    setParam ("a_on", 1.0f);
    setParam ("b_on", 1.0f);
#endif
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
#if WM_VARIANT >= 1
    // A patch from Wind Morph 1 knows nothing of these.
    setParam ("a_on", 1.0f);
    setParam ("b_on", 1.0f);
#endif
#if WM_VARIANT >= 5
    // Nor one from before 1.6.0 of this.
    setParam ("a_refAttack", 0.0f);
    setParam ("b_refAttack", 0.0f);
    setParam ("breathLean", 0.0f);
    setParam (id::dimoTension, 0.5f);   // nor one from before 1.11.0 of this
#endif
    for (const auto& v : patch)
        if (v.hasType ("PARAM"))
            setParam (v["id"].toString(), (float) v["value"]);

    apvts.state.setProperty (slotANameProperty, patch["instrumentA"].toString(), nullptr);
    apvts.state.setProperty (slotBNameProperty, patch["instrumentB"].toString(), nullptr);
#if WM_VARIANT >= 1
    reloadReference (0);
    reloadReference (1);
#endif
#if WM_VARIANT >= 2
    updateTraditions();
#endif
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

double WindMorphProcessor::getPreferredWindowScale()
{
    if (auto prefs = openPreferences())
        return prefs->getDoubleValue ("windowScale", 1.0);
    return 1.0;
}

void WindMorphProcessor::setPreferredWindowScale (double scale)
{
    if (auto prefs = openPreferences())
    {
        prefs->setValue ("windowScale", scale);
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
    auto state = apvts.copyState();
#if WM_VARIANT >= 5
    state.setProperty (soundVersionProperty, getSoundVersion(), nullptr);
#endif
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void WindMorphProcessor::setSoundVersion (int v)
{
#if WM_VARIANT >= 5
    soundVersion.store (juce::jlimit (0, PluginConfig::latestSound, v), std::memory_order_relaxed);
    updateTraditions();
    sendChangeMessage();
#else
    juce::ignoreUnused (v);
#endif
}

#if WM_VARIANT >= 5
void WindMorphProcessor::loadState (juce::ValueTree state, int sound)
{
    // Wind Morph 1.0 to 1.4 projects know nothing of the settings added since:
    // those start at their defaults, not at whatever this instance had.
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! state.getChildWithProperty ("id", withId->getParameterID()).isValid())
            {
                juce::ValueTree child ("PARAM");
                child.setProperty ("id", withId->getParameterID(), nullptr);
                child.setProperty ("value", withId->convertFrom0to1 (withId->getDefaultValue()), nullptr);
                state.appendChild (child, nullptr);
            }

    state.removeProperty (soundVersionProperty, nullptr);
    soundVersion.store (juce::jlimit (0, PluginConfig::latestSound, sound), std::memory_order_relaxed);
    apvts.replaceState (state);
    reloadReference (0);
    reloadReference (1);
    updateTraditions();
    sendChangeMessage();
}
#endif

void WindMorphProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
#if WM_VARIANT >= 5
        // A project from any earlier Wind Morph keeps the sound it was made with:
        // its own sound version if it saved one, else the version its state came from.
        int sound = -1;
        const auto type = state.getType().toString();
        if (type == "WindMorph")
            sound = 0;
        else if (type.startsWith ("WindMorph") && type.substring (9).containsOnly ("0123456789"))
            sound = type.substring (9).getIntValue() - 1;   // WindMorph2 = 1.1, ... WindMorph5 = 1.4
        if (sound >= 0)
        {
            if (state.hasProperty (soundVersionProperty))
                sound = (int) state.getProperty (soundVersionProperty);
            juce::ValueTree ours (apvts.state.getType());
            ours.copyPropertiesAndChildrenFrom (state, nullptr);
            loadState (ours, sound);
        }
        return;
#endif
        if (state.hasType (apvts.state.getType()))
        {
            apvts.replaceState (state);
#if WM_VARIANT >= 1
            reloadReference (0);
            reloadReference (1);
#endif
#if WM_VARIANT >= 2
            updateTraditions();
#endif
            sendChangeMessage();
        }
    }
}

//==============================================================================
void WindMorphProcessor::handleMidi (const juce::MidiMessage& m)
{
#if WM_VARIANT >= 3
    // A note the instrument can't play is left out, and so is its note-off.
    // (Sound 1.0 to 1.2 had no ranges.)
    if (getSoundVersion() >= 3 && (m.isNoteOn() || m.isNoteOff()))
    {
        const auto n = (size_t) juce::jlimit (0, 127, m.getNoteNumber());
        if (m.isNoteOn())
        {
            const bool playable = juce::roundToInt (rangeParam->load()) == 1 || currentRange().contains ((int) n);
            silencedNotes.set (n, ! playable);
            if (! playable)
            {
                skippedNote.store ((int) n, std::memory_order_relaxed);
                skippedCount.fetch_add (1, std::memory_order_release);
                return;
            }
        }
        else if (silencedNotes.test (n))
        {
            silencedNotes.reset (n);
            return;
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        silencedNotes.reset();
#endif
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

    // Key pressure always reaches the voices too: from sound 1.6 it deepens the
    // yuri, whatever the breath source.
    if (m.isChannelPressure())   engine.setAftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())   engine.setAftertouch ((float) m.getAfterTouchValue() / 127.0f);

    if (m.isChannelPressure() && juce::roundToInt (sourceParam->load()) == 3)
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
    // Each feature plays only from the sound version that added it, so a saved
    // project sounds exactly as it did in the version it was made with.
    const int sound = getSoundVersion();
#if WM_VARIANT >= 1
    if (sound >= 1)
    {
        perf.enhanced = true;
        engine.setSlotsEnabled (slotOnParam[0]->load() > 0.5f, slotOnParam[1]->load() > 0.5f);
        for (int slot = 0; slot < 2; ++slot)
            engine.setReference (slot, references[(size_t) slot].pointer.load (std::memory_order_acquire),
                                 refOnParam[(size_t) slot]->load() > 0.5f ? refMixParam[(size_t) slot]->load() : 0.0f
#if WM_VARIANT >= 5
                                 , sound >= 6 && refAttackParam[(size_t) slot]->load() > 0.5f
#endif
                                 );
    }
    else
    {
        engine.setSlotsEnabled (true, true);
        for (int slot = 0; slot < 2; ++slot)
            engine.setReference (slot, nullptr, 0.0f);
    }
#endif
#if WM_VARIANT >= 2
    if (sound >= 2)
    {
        perf.eastern = true;
        perf.tradition = traditionParam->load();
        perf.traditionalTuning = juce::roundToInt (tuningParam->load()) == 1;
        perf.tonic = juce::roundToInt (tonicParam->load()) - 1;
        perf.drone = droneParam->load();
        perf.living = sound >= 6;
        engine.setTraditions (traditions[0].load (std::memory_order_acquire), traditions[1].load (std::memory_order_acquire));
    }
    else
        engine.setTraditions (nullptr, nullptr);
#endif
#if WM_VARIANT >= 4
    if (sound >= 4)
    {
        perf.measured = true;
        engine.setRadiations (radiations[0].load (std::memory_order_acquire), radiations[1].load (std::memory_order_acquire));
    }
    else
        engine.setRadiations (nullptr, nullptr);
#endif
    perf.tongued = sound >= 7;
    perf.poised = sound >= 8;
    perf.dynamics = sound >= 9;
#if WM_VARIANT >= 5
    perf.breathLean = breathLeanParam->load();
    perf.openPipe = sound >= 11;
    perf.membraneTension = dimoTensionParam->load();
#endif
    engine.setPerformance (perf);
    engine.setInstruments (readSlot (0), readSlot (1));

    // MIDI is handled at its exact sample position.
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            engine.setMorph (targetMorph());
            engine.render (mono.get() + pos, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
    {
        engine.setMorph (targetMorph());
        engine.render (mono.get() + pos, numSamples - pos);
    }
    midi.clear();
    heardMorph.store (engine.getSmoothedMorph(), std::memory_order_relaxed);
#if WM_VARIANT >= 3
    wantedMorph.store (targetMorph(), std::memory_order_relaxed);
#endif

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

#if WM_VARIANT >= 2
void WindMorphProcessor::updateTraditions()
{
    for (int slot = 0; slot < 2; ++slot)
        traditions[(size_t) slot].store (wm::findTradition (getSlotName (slot).toStdString()), std::memory_order_release);
#if WM_VARIANT >= 4
    for (int slot = 0; slot < 2; ++slot)
        radiations[(size_t) slot].store (wm::findRadiation (getSlotName (slot).toStdString(), getSoundVersion()), std::memory_order_release);
#endif
#if WM_VARIANT >= 3
    for (int slot = 0; slot < 2; ++slot)
    {
        wm::NoteRange r;
        const bool known = wm::traditionalRange (getSlotName (slot).toStdString(), r);
        slotRanges[(size_t) slot].store (known ? r.low * 256 + r.high : -1, std::memory_order_release);
    }
#endif
}
#endif

#if WM_VARIANT >= 3
bool WindMorphProcessor::getSlotRange (int slot, wm::NoteRange& out) const
{
    const int packed = slotRanges[(size_t) slot].load (std::memory_order_acquire);
    if (packed < 0)
        return false;
    out.low = packed / 256;
    out.high = packed % 256;
    out.basis = "";
    wm::traditionalRange (getSlotName (slot).toStdString(), out);   // the basis text, if the name is known
    return true;
}

wm::NoteRange WindMorphProcessor::rangeAt (float morph) const noexcept
{
    wm::NoteRange r[2];
    const wm::NoteRange* use[2] {};
    for (int slot = 0; slot < 2; ++slot)
    {
        const int packed = slotRanges[(size_t) slot].load (std::memory_order_acquire);
        if (packed >= 0 && isSlotOn (slot))
        {
            r[slot].low = packed / 256;
            r[slot].high = packed % 256;
            use[slot] = &r[slot];
        }
    }
    return wm::heardRange (use[0], use[1], morph);
}

wm::NoteRange WindMorphProcessor::getPlayableRange() const
{
    if (! isRangeLimited())
        return {};
    return rangeAt (wantedMorph.load (std::memory_order_relaxed));
}

bool WindMorphProcessor::isRangeLimited() const
{
    return getSoundVersion() >= 3 && juce::roundToInt (rangeParam->load()) == 0;
}
#endif

#if WM_VARIANT >= 2

const wm::Tradition* WindMorphProcessor::getTradition (int slot) const
{
    return traditions[(size_t) slot].load (std::memory_order_acquire);
}
#endif

juce::AudioProcessorEditor* WindMorphProcessor::createEditor()
{
    return new WindMorphEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WindMorphProcessor();
}

//==============================================================================
#if WM_VARIANT >= 1

bool WindMorphProcessor::isSlotOn (int slot) const
{
    if (getSoundVersion() < 1)
        return true;   // sound 1.0 had no on/off: both always play
    const bool a = slotOnParam[0]->load() > 0.5f, b = slotOnParam[1]->load() > 0.5f;
    return slot == 0 ? (a || ! b) : (b || ! a);   // at least one stays on
}

void WindMorphProcessor::setSlotOn (int slot, bool on)
{
    setParam (slotPrefix (slot) + "on", on ? 1.0f : 0.0f);
    if (! on)
        setParam (slotPrefix (1 - slot) + "on", 1.0f);
}

juce::File WindMorphProcessor::getSamplesRoot()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Wind Morph Samples");
}

juce::File WindMorphProcessor::getReferenceFolder (int slot) const
{
    const auto custom = apvts.state.getProperty (slot == 0 ? refFolderAProperty : refFolderBProperty).toString();
    if (custom.isNotEmpty())
        return juce::File (custom);

    const auto name = getSlotName (slot);
    return getSamplesRoot().getChildFile (name.isNotEmpty() ? name : juce::String ("Unnamed"));
}

void WindMorphProcessor::setReferenceFolder (int slot, const juce::File& folder)
{
    apvts.state.setProperty (slot == 0 ? refFolderAProperty : refFolderBProperty,
                             folder == juce::File() ? juce::String() : folder.getFullPathName(), nullptr);
    reloadReference (slot);
    sendChangeMessage();
}

WindMorphProcessor::ReferenceInfo WindMorphProcessor::getReferenceInfo (int slot) const
{
    const auto& r = references[(size_t) slot];
    ReferenceInfo info;
    info.numSamples = r.count.load();
    info.loading = r.loading.load();
    const auto folder = getReferenceFolder (slot);
    info.folder = folder.getFileName();
    info.customFolder = apvts.state.getProperty (slot == 0 ? refFolderAProperty : refFolderBProperty).toString().isNotEmpty();
    return info;
}

void WindMorphProcessor::reloadReference (int slot, bool force)
{
    auto& r = references[(size_t) slot];
    const auto folder = getReferenceFolder (slot);
    const auto key = folder.getFullPathName();
    if (! force && key == r.loadedKey)
        return;

    r.loadedKey = key;
    const int generation = ++r.generation;
    r.loading = true;
    const auto params = readSlot (slot);
    referencePool.addJob ([this, slot, generation, folder, params] { loadReferenceNow (slot, generation, folder, params); });
}

bool WindMorphProcessor::waitForReferences (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (references[0].loading || references[1].loading)
    {
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        juce::Thread::sleep (10);
    }
    return true;
}

namespace
{
    /** A note name at the end of a file name ("Dizi_C5", "duduk-A#3 soft") as a MIDI note, or -1.
        C4 is middle C (60), the same names the instrument ranges use. */
    float noteFromFileName (const juce::String& name)
    {
        static const std::regex pattern ("(?:^|[^A-Za-z])([A-Ga-g])([#bs]?)(-?[0-9])(?![0-9])");
        const std::string text = name.toStdString();
        float found = -1.0f;
        for (auto it = std::sregex_iterator (text.begin(), text.end(), pattern); it != std::sregex_iterator(); ++it)
        {
            static const int semis[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
            const int letter = std::toupper ((*it)[1].str()[0]) - 'A';
            int note = semis[letter];
            const auto acc = (*it)[2].str();
            if (acc == "#" || acc == "s") ++note;
            else if (acc == "b")          --note;
            const int octave = std::stoi ((*it)[3].str());
            found = (float) (12 * (octave + 1) + note);
        }
        return found;
    }

    void writeSamplesReadme (const juce::File& root)
    {
        const auto readme = root.getChildFile ("READ ME.txt");
        juce::String old;
        old << "Wind Morph 2 reference recordings\n\n"
             << "Put recordings of the real instrument in the folder named after it, for example\n"
             << "  Dizi/Dizi_C5.wav   Dizi/Dizi_G5.wav   Duduk/Duduk_A3.wav\n\n"
             << "- One steady, sustained note per file, mono or stereo, WAV, AIFF, FLAC or OGG.\n"
             << "- Put the note at the end of the file name (C5, A#3, Db4; C4 is middle C). A file\n"
             << "  with no note in its name has its pitch measured instead.\n"
             << "- Several notes across the range sound best: each note plays the nearest recording.\n"
             << "- Only use recordings you have the right to use.\n"
             << "- In the plugin, press Reference On for that instrument, then blend it with Ref Mix.\n"
             << "  Use the Samples button to pick a different folder or reload after adding files.\n";
        // An untouched copy of the earlier text is brought up to date; a file the
        // user has edited is left alone.
        if (readme.existsAsFile()
             && readme.loadFileAsString().removeCharacters ("\r") != old.removeCharacters ("\r"))
            return;

        juce::String text;
        text << "Wind Morph reference recordings\n\n"
             << "Put recordings of the real instrument in the folder named after it, for example\n"
             << "  Dizi/Dizi_C5.wav   Dizi/Dizi_G5.wav   Duduk/Duduk_A3.wav\n\n"
             << "- One steady, sustained note per file, mono or stereo, WAV, AIFF, FLAC or OGG.\n"
             << "- Put the note at the end of the file name (C5, A#3, Db4; C4 is middle C). A file\n"
             << "  with no note in its name has its pitch measured instead.\n"
             << "- Several notes across the range sound best: each note plays the nearest recording.\n"
             << "- Only use recordings you have the right to use.\n"
             << "- In the plugin, press Samples... and reload, then turn on Reference for that\n"
             << "  instrument and blend it with Ref Mix.\n"
             << "- The samples that come with Wind Morph have their attacks trimmed off, so turn on\n"
             << "  Model attacks as well: the model then plays each attack.\n";
        readme.replaceWithText (text);
    }
}

void WindMorphProcessor::loadReferenceNow (int slot, int generation, juce::File folder, wm::InstrumentParams params)
{
    auto& r = references[(size_t) slot];

    // Make the folders on first use so there is somewhere obvious to put recordings.
    if (folder.getParentDirectory() == getSamplesRoot())
    {
        getSamplesRoot().createDirectory();
        writeSamplesReadme (getSamplesRoot());
        for (const auto& inst : wm::instrumentLibrary())
            getSamplesRoot().getChildFile (inst.name).createDirectory();
    }

    auto bank = std::make_shared<wm::SampleBank>();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    auto files = folder.findChildFiles (juce::File::findFiles, false);
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    for (const auto& file : files)
    {
        if (shuttingDown || r.generation.load() != generation)
            return;
        if ((int) bank->samples.size() >= 64 || file.getFileName().startsWithChar ('.'))
            continue;

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples < 2048 || reader->sampleRate < 8000.0)
            continue;

        const int length = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 12.0));
        juce::AudioBuffer<float> buffer ((int) std::min<unsigned> (reader->numChannels, 2u), length);
        reader->read (&buffer, 0, length, 0, true, true);

        std::vector<float> mixdown ((size_t) length, 0.0f);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < length; ++i)
                mixdown[(size_t) i] += buffer.getSample (ch, i) / (float) buffer.getNumChannels();

        // Skip leading silence so every note starts at its attack.
        size_t first = 0;
        while (first < mixdown.size() && std::abs (mixdown[first]) < 0.003f)
            ++first;
        if (first > 0 && first < mixdown.size() - 2048)
            mixdown.erase (mixdown.begin(), mixdown.begin() + (long) first);

        bank->samples.push_back (wm::makeSample (std::move (mixdown), reader->sampleRate, noteFromFileName (file.getFileNameWithoutExtension())));
    }

    // Match the recordings' loudness to the model, so blending never jumps in level.
    if (! bank->empty())
    {
        float rootSum = 0.0f;
        for (const auto& s : bank->samples)
            rootSum += s.rootNote;
        const int note = juce::jlimit (24, 100, juce::roundToInt (rootSum / (float) bank->samples.size()));
        const float modelRms = wm::measureModelRms (params, note, 48000.0, true);
        const float sampleRms = wm::steadyRms (*bank);
        bank->gain = sampleRms > 1.0e-6f ? juce::jlimit (0.05f, 20.0f, modelRms / sampleRms) : 1.0f;
    }

    if (shuttingDown || r.generation.load() != generation)
        return;

    {
        const juce::ScopedLock lock (referenceLock);
        r.previous = std::move (r.current);   // the audio thread may still be using it for one more block
        r.current = bank;
        r.count = (int) bank->samples.size();
        r.pointer.store (bank.get(), std::memory_order_release);
    }
    r.loading = false;
    sendChangeMessage();
}

#endif
