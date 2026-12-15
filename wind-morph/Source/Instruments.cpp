#include "Instruments.h"

namespace wm
{

namespace
{
    // In the order of InstrumentParams.
    InstrumentParams make (Exciter ex, float breath, float bore, float embouchure, float brightness, float damping,
                           float noise, float chiff, float buzz, float bodyFreq, float bodyGain,
                           float vibDepth, float vibRate, float scoop, float attack, float release, float level)
    {
        InstrumentParams p;
        p.exciter = (int) ex;
        p.breath = breath; p.bore = bore; p.embouchure = embouchure; p.brightness = brightness; p.damping = damping;
        p.noise = noise; p.chiff = chiff; p.buzz = buzz; p.bodyFreq = bodyFreq; p.bodyGain = bodyGain;
        p.vibDepth = vibDepth; p.vibRate = vibRate; p.scoop = scoop; p.attack = attack; p.release = release; p.level = level;
        return p;
    }

    constexpr auto jet = Exciter::jet, reed = Exciter::reed, lips = Exciter::lips;
    constexpr auto east = Region::eastern, west = Region::western;
}

const std::vector<InstrumentDef>& instrumentLibrary()
{
    //                                                                       breath bore  emb  bright damp  noise chiff buzz  bodyHz  dB   vib  rate scoop att  rel  level
    static const std::vector<InstrumentDef> lib {
        { "Dizi", east, "Chinese transverse bamboo flute. Its dimo membrane gives the bright, buzzing edge.", 67, 93,
          make (jet,  0.75f, 0.70f, 0.45f, 0.75f, 0.20f, 0.30f, 0.35f, 0.55f, 2600.0f, 3.0f, 0.22f, 5.8f, 0.15f,  35.0f, 120.0f,  0.0f) },
        { "Xiao", east, "Chinese end-blown bamboo flute: soft, dark and breathy.", 55, 86,
          make (jet,  0.60f, 0.40f, 0.60f, 0.30f, 0.35f, 0.55f, 0.20f, 0.00f,  750.0f, 3.0f, 0.12f, 4.6f, 0.20f,  90.0f, 220.0f,  1.0f) },
        { "Shakuhachi", east, "Japanese end-blown bamboo flute: airy, with strong attacks and meri pitch bends.", 62, 86,
          make (jet,  0.70f, 0.50f, 0.50f, 0.50f, 0.30f, 0.60f, 0.60f, 0.05f, 1100.0f, 2.0f, 0.28f, 4.0f, 0.45f,  60.0f, 200.0f,  0.0f) },
        { "Bansuri", east, "Indian bamboo flute: warm and breathy, with ornamental slides.", 57, 88,
          make (jet,  0.65f, 0.55f, 0.55f, 0.45f, 0.25f, 0.45f, 0.30f, 0.00f, 1200.0f, 2.0f, 0.25f, 5.5f, 0.30f,  70.0f, 200.0f,  0.0f) },
        { "Ney", east, "Middle-Eastern rim-blown reed flute: mostly breath, with a slow vibrato.", 55, 86,
          make (jet,  0.60f, 0.45f, 0.60f, 0.35f, 0.30f, 0.75f, 0.40f, 0.03f,  900.0f, 2.0f, 0.20f, 4.5f, 0.35f, 110.0f, 250.0f,  1.0f) },
        { "Duduk", east, "Armenian double-reed apricot-wood pipe: dark, soft and mournful.", 52, 77,
          make (reed, 0.62f, 0.85f, 0.70f, 0.30f, 0.35f, 0.20f, 0.12f, 0.05f,  700.0f, 5.0f, 0.25f, 4.8f, 0.35f,  80.0f, 200.0f,  0.0f) },
        { "Hulusi", east, "Chinese gourd flute with a free reed: pure and sweet.", 60, 79,
          make (reed, 0.60f, 0.95f, 0.60f, 0.25f, 0.40f, 0.08f, 0.10f, 0.00f,  900.0f, 2.0f, 0.20f, 5.2f, 0.15f,  40.0f, 120.0f,  0.0f) },
        { "Bawu", east, "Chinese free-reed pipe: like the hulusi, but breathier and more open.", 60, 81,
          make (reed, 0.62f, 0.90f, 0.55f, 0.35f, 0.35f, 0.25f, 0.15f, 0.00f, 1000.0f, 3.0f, 0.25f, 5.0f, 0.20f,  45.0f, 140.0f,  0.0f) },
        { "Sheng", east, "Chinese mouth organ of free-reed pipes: played in chords (Poly).", 55, 88,
          make (reed, 0.65f, 0.90f, 0.50f, 0.50f, 0.30f, 0.06f, 0.10f, 0.00f, 1400.0f, 2.0f, 0.04f, 5.0f, 0.00f,  30.0f, 150.0f, -4.0f) },
        { "Suona", east, "Chinese double-reed shawm with a brass bell: loud, bright and piercing.", 60, 88,
          make (reed, 0.85f, 0.05f, 0.35f, 0.72f, 0.10f, 0.15f, 0.25f, 0.35f, 1700.0f, 7.0f, 0.35f, 6.2f, 0.40f,  20.0f, 100.0f, -3.0f) },
        { "Shehnai", east, "Indian double-reed shawm: nasal and singing.", 62, 84,
          make (reed, 0.78f, 0.15f, 0.45f, 0.70f, 0.15f, 0.15f, 0.20f, 0.15f, 1250.0f, 6.0f, 0.30f, 5.8f, 0.30f,  30.0f, 120.0f, -2.0f) },
        { "Hichiriki", east, "Japanese gagaku double reed: loud and reedy, with enbai slides.", 64, 81,
          make (reed, 0.80f, 0.55f, 0.50f, 0.60f, 0.20f, 0.20f, 0.20f, 0.10f, 1300.0f, 4.0f, 0.10f, 5.0f, 0.60f,  35.0f, 150.0f, -2.0f) },

        { "Flute", west, "Western concert flute: clear and silvery.", 60, 96,
          make (jet,  0.72f, 0.60f, 0.50f, 0.60f, 0.20f, 0.25f, 0.25f, 0.00f, 1800.0f, 1.0f, 0.20f, 5.2f, 0.00f,  45.0f, 150.0f,  0.0f) },
        { "Piccolo", west, "Half-size flute: bright and penetrating.", 74, 104,
          make (jet,  0.78f, 0.65f, 0.45f, 0.70f, 0.15f, 0.20f, 0.30f, 0.00f, 3000.0f, 1.0f, 0.18f, 5.6f, 0.00f,  30.0f, 120.0f, -1.0f) },
        { "Recorder", west, "Alto recorder: plain and pure, little vibrato.", 65, 91,
          make (jet,  0.60f, 0.50f, 0.50f, 0.50f, 0.30f, 0.12f, 0.45f, 0.00f, 1500.0f, 0.0f, 0.05f, 5.0f, 0.00f,  25.0f,  80.0f,  0.0f) },
        { "Pan Flute", west, "Pipes of the pan flute: breathy, with a puff at the start.", 60, 91,
          make (jet,  0.65f, 0.30f, 0.55f, 0.40f, 0.30f, 0.50f, 0.55f, 0.00f, 1000.0f, 2.0f, 0.15f, 5.0f, 0.10f,  50.0f, 250.0f,  0.0f) },
        { "Clarinet", west, "Cylindrical bore and single reed: hollow, woody, odd harmonics.", 50, 89,
          make (reed, 0.70f, 1.00f, 0.55f, 0.50f, 0.25f, 0.10f, 0.15f, 0.00f, 1500.0f, 1.0f, 0.02f, 5.0f, 0.00f,  35.0f, 120.0f,  0.0f) },
        { "Oboe", west, "Conical bore and double reed: reedy and nasal.", 58, 91,
          make (reed, 0.75f, 0.10f, 0.55f, 0.65f, 0.20f, 0.10f, 0.20f, 0.05f, 1100.0f, 5.0f, 0.18f, 5.5f, 0.00f,  30.0f, 110.0f, -1.0f) },
        { "Bassoon", west, "The low double reed: warm, dark and woody.", 46, 75,
          make (reed, 0.74f, 0.45f, 0.65f, 0.40f, 0.30f, 0.10f, 0.15f, 0.00f,  500.0f, 4.0f, 0.12f, 5.2f, 0.00f,  40.0f, 140.0f,  0.0f) },
        { "Alto Sax", west, "Conical metal bore and single reed: full and expressive.", 49, 80,
          make (reed, 0.78f, 0.10f, 0.55f, 0.55f, 0.20f, 0.20f, 0.20f, 0.10f,  950.0f, 6.0f, 0.25f, 5.6f, 0.10f,  30.0f, 150.0f, -1.0f) },
        { "Trumpet", west, "Brass with a cup mouthpiece: bright and bold.", 54, 82,
          make (lips, 0.80f, 0.60f, 0.55f, 0.75f, 0.15f, 0.05f, 0.30f, 0.00f, 1400.0f, 3.0f, 0.05f, 5.5f, 0.00f,  25.0f, 100.0f,  0.0f) },
        { "French Horn", west, "Long conical brass: round and mellow.", 41, 77,
          make (lips, 0.65f, 0.80f, 0.50f, 0.30f, 0.30f, 0.05f, 0.20f, 0.00f,  450.0f, 3.0f, 0.03f, 5.0f, 0.00f,  50.0f, 200.0f,  1.0f) },
        { "Trombone", west, "Slide brass: broad, with natural slides between notes.", 40, 72,
          make (lips, 0.72f, 0.70f, 0.50f, 0.50f, 0.20f, 0.05f, 0.20f, 0.00f,  700.0f, 2.0f, 0.05f, 5.0f, 0.00f,  35.0f, 150.0f,  0.0f) },
    };
    return lib;
}

int findInstrument (const std::string& name)
{
    const auto& lib = instrumentLibrary();
    for (size_t i = 0; i < lib.size(); ++i)
        if (name == lib[i].name)
            return (int) i;
    return -1;
}

const std::vector<FactoryPatch>& factoryPatches()
{
    // Single instruments have a related instrument on B, so the Morph knob
    // always has somewhere to go.
    //   name                        category   A             B             morph mono  glide wheel  verb  size
    static const std::vector<FactoryPatch> patches {
        { "Dizi",                    "Eastern", "Dizi",       "Xiao",       0.0f, true,  45.0f, 0.0f, 0.22f, 0.55f },
        { "Xiao",                    "Eastern", "Xiao",       "Shakuhachi", 0.0f, true,  70.0f, 0.0f, 0.30f, 0.65f },
        { "Shakuhachi",              "Eastern", "Shakuhachi", "Ney",        0.0f, true,  90.0f, 0.0f, 0.32f, 0.70f },
        { "Bansuri",                 "Eastern", "Bansuri",    "Dizi",       0.0f, true, 110.0f, 0.0f, 0.25f, 0.60f },
        { "Ney",                     "Eastern", "Ney",        "Duduk",      0.0f, true,  90.0f, 0.0f, 0.30f, 0.70f },
        { "Duduk",                   "Eastern", "Duduk",      "Clarinet",   0.0f, true, 120.0f, 0.0f, 0.28f, 0.65f },
        { "Hulusi",                  "Eastern", "Hulusi",     "Bawu",       0.0f, true,  60.0f, 0.0f, 0.20f, 0.50f },
        { "Bawu",                    "Eastern", "Bawu",       "Hulusi",     0.0f, true,  60.0f, 0.0f, 0.22f, 0.55f },
        { "Sheng",                   "Eastern", "Sheng",      "Hulusi",     0.0f, false, 30.0f, 0.0f, 0.22f, 0.55f },
        { "Suona",                   "Eastern", "Suona",      "Shehnai",    0.0f, true,  60.0f, 0.0f, 0.18f, 0.50f },
        { "Shehnai",                 "Eastern", "Shehnai",    "Suona",      0.0f, true,  80.0f, 0.0f, 0.22f, 0.55f },
        { "Hichiriki",               "Eastern", "Hichiriki",  "Shehnai",    0.0f, true, 150.0f, 0.0f, 0.30f, 0.70f },

        { "Flute",                   "Western", "Flute",      "Piccolo",    0.0f, true,  40.0f, 0.0f, 0.22f, 0.60f },
        { "Piccolo",                 "Western", "Piccolo",    "Flute",      0.0f, true,  35.0f, 0.0f, 0.20f, 0.55f },
        { "Recorder",                "Western", "Recorder",   "Flute",      0.0f, true,  25.0f, 0.0f, 0.18f, 0.45f },
        { "Pan Flute",               "Western", "Pan Flute",  "Xiao",       0.0f, true,  60.0f, 0.0f, 0.30f, 0.65f },
        { "Clarinet",                "Western", "Clarinet",   "Duduk",      0.0f, true,  40.0f, 0.0f, 0.20f, 0.55f },
        { "Oboe",                    "Western", "Oboe",       "Shehnai",    0.0f, true,  40.0f, 0.0f, 0.20f, 0.55f },
        { "Bassoon",                 "Western", "Bassoon",    "Clarinet",   0.0f, true,  50.0f, 0.0f, 0.22f, 0.60f },
        { "Alto Sax",                "Western", "Alto Sax",   "Clarinet",   0.0f, true,  60.0f, 0.0f, 0.18f, 0.50f },
        { "Trumpet",                 "Western", "Trumpet",    "French Horn",0.0f, true,  35.0f, 0.0f, 0.20f, 0.55f },
        { "French Horn",             "Western", "French Horn","Trombone",   0.0f, true,  50.0f, 0.0f, 0.28f, 0.70f },
        { "Trombone",                "Western", "Trombone",   "French Horn",0.0f, true, 180.0f, 0.0f, 0.22f, 0.60f },

        { "Dizi to Xiao",            "Morphs",  "Dizi",       "Xiao",       0.5f, true,  60.0f, 0.5f, 0.28f, 0.60f },
        { "Duduk to Clarinet",       "Morphs",  "Duduk",      "Clarinet",   0.5f, true,  90.0f, 0.5f, 0.25f, 0.60f },
        { "Flute to Shakuhachi",     "Morphs",  "Flute",      "Shakuhachi", 0.5f, true,  70.0f, 0.5f, 0.30f, 0.65f },
        { "Suona to Trumpet",        "Morphs",  "Suona",      "Trumpet",    0.5f, true,  50.0f, 0.5f, 0.20f, 0.55f },
        { "Oboe to Shehnai",         "Morphs",  "Oboe",       "Shehnai",    0.5f, true,  60.0f, 0.5f, 0.22f, 0.55f },
        { "Ney to Duduk",            "Morphs",  "Ney",        "Duduk",      0.5f, true, 110.0f, 0.5f, 0.32f, 0.70f },
        { "Xiao to French Horn",     "Morphs",  "Xiao",       "French Horn",0.5f, true,  80.0f, 0.5f, 0.30f, 0.70f },
        { "Bansuri to Alto Sax",     "Morphs",  "Bansuri",    "Alto Sax",   0.5f, true,  80.0f, 0.5f, 0.24f, 0.60f },
        { "Hulusi to Clarinet",      "Morphs",  "Hulusi",     "Clarinet",   0.5f, true,  50.0f, 0.5f, 0.22f, 0.55f },
        { "Pan Flute to Ney",        "Morphs",  "Pan Flute",  "Ney",        0.5f, true,  70.0f, 0.5f, 0.32f, 0.70f },
    };
    return patches;
}

} // namespace wm
