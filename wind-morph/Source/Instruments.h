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

/** The measured radiation of a built-in instrument (fitted to recordings of
    the real one) in a sound version, or null where none was measured by then:
    the western ones from sound 1.4 (Wind Morph 5), Eastern ones from 1.5. */
const Radiation* findRadiation (const std::string& instrumentName, int soundVersion = 1 << 20);

/** Wind Morph 4: the notes a real instrument can play, sounding pitch, as
    MIDI notes (C4 = 60). Notes outside are silent. */
struct NoteRange
{
    int low = 0, high = 127;
    const char* basis = "";    // which size or key the range is for
    bool contains (int note) const noexcept   { return note >= low && note <= high; }
};

/** The traditional range of a built-in instrument, or false for a name it doesn't know. */
bool traditionalRange (const std::string& instrumentName, NoteRange& out);

/** The range heard at a morph position: A's at 0, B's at 1, in between
    the low and high ends move from one to the other. An instrument that is
    off doesn't count; one with no known range takes the other's. */
NoteRange heardRange (const NoteRange* a, const NoteRange* b, float morph) noexcept;   // null = off or unknown
NoteRange heardRange (const std::string& nameA, bool onA, const std::string& nameB, bool onB, float morph);

} // namespace wm
