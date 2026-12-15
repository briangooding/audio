#pragma once

// The built-in instruments and factory patches. No JUCE here, so the sound
// tests can use them directly.

#include "WindModel.h"
#include <string>
#include <vector>

namespace wm
{

enum class Region { eastern, western };

struct InstrumentDef
{
    const char* name;
    Region region;
    const char* description;   // shown as the tooltip on the instrument menus
    int lowNote, highNote;     // its usual range (MIDI notes)
    InstrumentParams params;
};

/** Every built-in instrument, eastern first. */
const std::vector<InstrumentDef>& instrumentLibrary();

/** Index of an instrument by name, or -1. */
int findInstrument (const std::string& name);

struct FactoryPatch
{
    const char* name;
    const char* category;      // "Eastern", "Western" or "Morphs"
    const char* instrumentA;
    const char* instrumentB;
    float morph;               // 0..1
    bool  mono;
    float glideMs;
    float morphWheel;          // how far the mod wheel moves the morph, -1..1
    float reverbMix;           // 0..1
    float reverbSize;          // 0..1
};

const std::vector<FactoryPatch>& factoryPatches();

/** Wind Morph 3: how a built-in Eastern instrument is traditionally played
    (its natural scale, intonation, ornaments and body), or null for western
    instruments and names it doesn't know. */
const Tradition* findTradition (const std::string& instrumentName);

/** A one-line summary of an instrument's tradition for the interface, or "". */
const char* traditionNotes (const std::string& instrumentName);

} // namespace wm
