#include "Instruments.h"
#include <cmath>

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

//==============================================================================
namespace
{
    constexpr uint16_t scaleOf (std::initializer_list<int> degrees)
    {
        uint16_t m = 0;
        for (int d : degrees)
            m = (uint16_t) (m | (1u << d));
        return m;
    }

    // Natural (open-fingered) scales, as degrees above the tonic.
    constexpr uint16_t majorScale      = scaleOf ({ 0, 2, 4, 5, 7, 9, 11 });
    constexpr uint16_t shakuhachiScale = scaleOf ({ 0, 3, 5, 7, 10 });          // ro tsu re chi ri
    constexpr uint16_t neyScale        = scaleOf ({ 0, 2, 4, 5, 7, 9, 10, 11 });
    constexpr uint16_t minorScale      = scaleOf ({ 0, 2, 3, 5, 7, 8, 10 });
    constexpr uint16_t dorianScale     = scaleOf ({ 0, 2, 3, 5, 7, 9, 10 });
    constexpr uint16_t everyNote       = 0xFFF;

    // Traditional intonation: cents from equal temperament for each degree
    // above the tonic. Approximations of each tradition, not one exact system.
    using Cents = std::array<float, 12>;
    //                                     0     1     2     3     4     5     6     7     8     9    10    11
    // Pentatonic degrees by pure fifths (san fen sun yi), fa a little sharp and ti a little flat.
    const Cents chinese    {   0.0f,  0.0f,  4.0f,  0.0f,  8.0f, 15.0f,  0.0f,  2.0f,  0.0f,  6.0f,  0.0f, -15.0f };
    // Hindustani just intonation (shruti ratios).
    const Cents hindustani {   0.0f, 12.0f,  4.0f, 16.0f,-14.0f, -2.0f,-10.0f,  2.0f, 14.0f,-16.0f, 18.0f, -12.0f };
    // Makam Rast: the third and seventh between major and minor.
    const Cents makam      {   0.0f,  0.0f,  4.0f,  0.0f,-30.0f, -2.0f,  0.0f,  2.0f,  0.0f,  6.0f,  0.0f, -30.0f };
    // Armenian folk modes: softly neutral third and seventh.
    const Cents armenian   {   0.0f,  0.0f,  4.0f,  0.0f,-20.0f, -2.0f,  0.0f,  2.0f,  0.0f,  6.0f,  0.0f, -20.0f };
    // Japanese: pure-fifth open notes; meri (shaded) notes sit low.
    const Cents japanese   {   0.0f,-10.0f,  4.0f, -6.0f, -8.0f, -2.0f,-10.0f,  2.0f,-10.0f,  6.0f, -4.0f,   0.0f };
    // Gagaku: Pythagorean.
    const Cents gagaku     {   0.0f,-10.0f,  4.0f, -6.0f,  8.0f, -2.0f,-10.0f,  2.0f, -8.0f,  6.0f, -4.0f,  10.0f };

    struct Entry { const char* name; Tradition t; };

    Tradition make (int tonic, uint16_t open, const Cents& cents, float halfHole,
                    float f1Hz, float f1Db, float f1Q, float f2Hz, float f2Db, float f2Q,
                    float grace, float graceMs, float slurDip, float meend, float yuri, float breathVib,
                    float pulsedAir, float freeReed, float dimo, float drone = 0.0f, int droneNote = 60)
    {
        Tradition t;
        t.tonic = tonic; t.openNotes = open; t.cents = cents; t.halfHole = halfHole;
        t.f1Hz = f1Hz; t.f1Db = f1Db; t.f1Q = f1Q; t.f2Hz = f2Hz; t.f2Db = f2Db; t.f2Q = f2Q;
        t.grace = grace; t.graceMs = graceMs; t.slurDip = slurDip; t.meend = meend; t.yuri = yuri; t.breathVib = breathVib;
        t.pulsedAir = pulsedAir; t.freeReed = freeReed; t.dimo = dimo; t.drone = drone; t.droneNote = droneNote;
        return t;
    }

    constexpr int C = 0, D = 2, E = 4, F = 5, G = 7, A = 9;
}

const Tradition* findTradition (const std::string& name)
{
    //                                tonic open             tuning      half   body 1             body 2              grace  ms   slur  meend yuri  bvib  air   free  dimo  drone
    static const std::vector<Entry> table {
        { "Dizi",       make (C, majorScale,      chinese,    0.35f,  2700, 2.5f, 1.4f,  4800,  2.0f, 2.0f,  0.45f, 55, 0.0f, 0.0f, 0.0f, 0.2f, 0.3f, 0.0f, 1.0f) },
        { "Xiao",       make (C, majorScale,      chinese,    0.45f,   650, 2.0f, 1.2f,  2600, -3.0f, 1.0f,  0.20f, 80, 0.0f, 0.2f, 0.3f, 0.4f, 0.7f, 0.0f, 0.0f) },
        { "Shakuhachi", make (D, shakuhachiScale, japanese,   0.80f,  1000, 2.0f, 1.3f,  3300,  2.5f, 1.8f,  0.00f, 60, 0.2f, 0.2f, 1.0f, 0.3f, 1.0f, 0.0f, 0.0f) },
        { "Bansuri",    make (D, majorScale,      hindustani, 0.40f,   900, 2.0f, 1.3f,  2400,  1.5f, 1.6f,  0.45f, 70, 0.0f, 0.7f, 0.1f, 0.3f, 0.5f, 0.0f, 0.0f) },
        { "Ney",        make (G, neyScale,        makam,      0.40f,   700, 1.5f, 1.2f,  2200, -2.0f, 1.2f,  0.30f, 60, 0.0f, 0.3f, 0.2f, 0.6f, 1.0f, 0.0f, 0.0f) },
        { "Duduk",      make (A, minorScale,      armenian,   0.30f,   520, 4.0f, 1.0f,  2400, -4.0f, 1.0f,  0.50f, 70, 0.0f, 0.3f, 0.0f, 0.25f,0.0f, 0.0f, 0.0f) },
        { "Hulusi",     make (F, majorScale,      chinese,    0.15f,  1000, 2.0f, 1.5f,  3000, -2.0f, 1.2f,  0.35f, 50, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f, 1.0f, 0.0f, 1.0f, 65) },
        { "Bawu",       make (F, majorScale,      chinese,    0.20f,  1100, 2.5f, 1.5f,  2800,  1.0f, 1.8f,  0.45f, 45, 0.0f, 0.1f, 0.0f, 0.3f, 0.0f, 1.0f, 0.0f) },
        { "Sheng",      make (D, everyNote,       chinese,    0.00f,  1400, 2.0f, 1.6f,  3500,  2.0f, 2.0f,  0.00f, 60, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f) },
        { "Suona",      make (F, majorScale,      chinese,    0.25f,  1600, 4.0f, 1.3f,  3300,  4.0f, 1.6f,  0.50f, 45, 0.35f,0.2f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f) },
        { "Shehnai",    make (G, majorScale,      hindustani, 0.30f,  1200, 4.5f, 2.8f,  2700,  3.0f, 2.4f,  0.45f, 60, 0.0f, 0.7f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f) },
        { "Hichiriki",  make (E, dorianScale,     gagaku,     0.30f,  1300, 3.5f, 2.2f,  2900,  3.5f, 2.4f,  0.00f, 60, 1.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f) },
    };
    for (const auto& e : table)
        if (name == e.name)
            return &e.t;
    return nullptr;
}

const char* traditionNotes (const std::string& name)
{
    static const std::vector<std::pair<const char*, const char*>> notes {
        { "Dizi",       "key of C; dimo buzz grows when pushed; die yin grace notes; Chinese intonation" },
        { "Xiao",       "key of C; soft half-holed notes; air pulses with the tone; slow, gentle vibrato" },
        { "Shakuhachi", "ro D: D F G A C open, other notes meri (shaded, dark); yuri vibrato quickens; Japanese intonation" },
        { "Bansuri",    "Sa D; kan grace notes; meend (slow slides) between notes; just intonation" },
        { "Ney",        "rast on G; breath vibrato; air pulses with the tone; makam intonation (neutral 3rd and 7th)" },
        { "Duduk",      "A minor; grace notes from above; soft half-holed notes; dark, wide reed; Armenian intonation" },
        { "Hulusi",     "key of F; free reed (steady pitch); drone pipe on F; grace notes" },
        { "Bawu",       "key of F; free reed (steady pitch); quick grace notes" },
        { "Sheng",      "free reeds (steady pitch), every note open; bright pipes" },
        { "Suona",      "key of F; blaring bell; grace notes and swooping slurs" },
        { "Shehnai",    "Sa G; nasal double reed; kan grace notes; meend; just intonation" },
        { "Hichiriki",  "E; enbai: slurs swing below the note and rise into it; loud reed; gagaku intonation" },
    };
    for (const auto& [n, text] : notes)
        if (name == n)
            return text;
    return "";
}

//==============================================================================
bool traditionalRange (const std::string& name, NoteRange& out)
{
    // Sounding pitch, C4 = 60 (middle C). Western instruments: the standard
    // professional range in orchestration references (Adler, Piston), not the
    // freak extremes. Eastern instruments: the size whose key matches its
    // tradition above (the lowest note is the one with every hole closed).
    struct Entry { const char* name; int low, high; const char* basis; };
    static const std::vector<Entry> table {
        { "Dizi",        67,  93, "C-key qudi: G4 (all holes closed) to A6" },
        { "Xiao",        55,  81, "xiao in C: G3 (all holes closed) to A5, about two octaves" },
        { "Shakuhachi",  62,  86, "1.8 shaku: ro D4 to D6 (kan and daikan)" },
        { "Bansuri",     57,  86, "bansuri with Sa on D: low Pa A3 to D6, two and a half octaves" },
        { "Ney",         55,  86, "ney with rast on G: G3 to D6 (three registers)" },
        { "Duduk",       54,  71, "duduk in A: F#3 to B4, an octave and a fourth" },
        { "Hulusi",      60,  74, "hulusi in F: C4 to D5, an octave and a second" },
        { "Bawu",        60,  74, "bawu in F: C4 to D5, the traditional ninth" },
        { "Sheng",       55,  90, "36-reed soprano sheng: G3 to F#6" },
        { "Suona",       65,  82, "traditional suona: F4 to Bb5, an octave and a fourth plus" },
        { "Shehnai",     57,  81, "A3 to A5, two octaves" },
        { "Hichiriki",   65,  81, "F4 to A5 (gagaku)" },

        { "Flute",       60,  96, "C4 to C7" },
        { "Piccolo",     74, 108, "D5 to C8 (sounds an octave above written)" },
        { "Recorder",    65,  91, "alto recorder in F: F4 to G6" },
        { "Pan Flute",   67, 100, "20-pipe Romanian nai: G4 to E7" },
        { "Clarinet",    50,  94, "Bb clarinet: D3 to Bb6 (written E3 to C7)" },
        { "Oboe",        58,  93, "Bb3 to A6" },
        { "Bassoon",     34,  76, "Bb1 to E5" },
        { "Alto Sax",    49,  80, "Db3 to Ab5 (written Bb3 to F6)" },
        { "Trumpet",     52,  82, "Bb trumpet: E3 to Bb5 (written F#3 to C6)" },
        { "French Horn", 35,  77, "horn in F: B1 to F5 (written F#2 to C6)" },
        { "Trombone",    40,  77, "tenor trombone: E2 to F5 (pedal notes left out)" },
    };
    for (const auto& e : table)
        if (name == e.name)
        {
            out.low = e.low; out.high = e.high; out.basis = e.basis;
            return true;
        }
    return false;
}

NoteRange heardRange (const NoteRange* a, const NoteRange* b, float morph) noexcept
{
    if (a == nullptr && b == nullptr)
        return {};
    if (b == nullptr)
        return *a;
    if (a == nullptr)
        return *b;

    const float t = morph < 0.0f ? 0.0f : morph > 1.0f ? 1.0f : morph;
    NoteRange r;
    r.low  = (int) std::lround ((float) a->low  + t * (float) (b->low  - a->low));
    r.high = (int) std::lround ((float) a->high + t * (float) (b->high - a->high));
    r.basis = t < 0.5f ? a->basis : b->basis;
    return r;
}

NoteRange heardRange (const std::string& nameA, bool onA, const std::string& nameB, bool onB, float morph)
{
    if (! onA && ! onB)
        onA = onB = true;   // the plugin keeps at least one on

    NoteRange a, b;
    const bool useA = onA && traditionalRange (nameA, a);
    const bool useB = onB && traditionalRange (nameB, b);
    return heardRange (useA ? &a : nullptr, useB ? &b : nullptr, morph);
}

//==============================================================================
const Radiation* findRadiation (const std::string& name, int soundVersion)
{
    // Fitted to the University of Iowa Electronic Music Studios' recordings of
    // each instrument (ff, close-miked, 7 or 8 notes spanning the range): the
    // filter that best turns the model's harmonics into the real ones. The
    // comment is the mean timbre distance before and after (lower is closer).
    // Flute, Clarinet, Piccolo and Recorder: the filter didn't help or there
    // were no recordings. Xiao, Hulusi, Bawu, Sheng, Suona, Shehnai and
    // Hichiriki: no clean recordings of held notes could be found (from 1.6 they
    // have a voiced one, marked so).
    const auto make = [] (float hpHz, float hpQ, float f1, float g1, float q1, float f2, float g2, float q2,
                          float f3, float g3, float q3, float lpHz, float lpQ)
    {
        Radiation r;
        r.hpHz = hpHz; r.hpQ = hpQ;
        r.peakHz = { f1, f2, f3 }; r.peakDb = { g1, g2, g3 }; r.peakQ = { q1, q2, q3 };
        r.lpHz = lpHz; r.lpQ = lpQ;
        return r;
    };
    struct Entry { const char* name; Radiation r; float trimLow; std::array<float, 8> trimDb; int since = 4; float even = 0.0f, breathDb = -200.0f; bool voiced = false; float evenHigh = 0.0f;
                   float darkHz = 0.0f, darkTrack = 0.0f, darkBreath = 0.0f, loudScale = 1.0f, vibBreath = 0.15f;
                   float openBore = 0.0f, jetDrive = 3.0f, jetOffset = 0.3f; };
    // Then the loudness trim: the first note it was measured at and the dB every 6 semitones up.
    //                                  high-pass    peak 1                 peak 2                 peak 3                 low-pass
    static const std::vector<Entry> table {
        // Sound 1.11: open pipes (last three numbers: open, how hard the jet is driven, how far off centre), refitted
        // to recordings. Dizi: two players, the buzz from the one whose dimo is heard. Bansuri, Xiao and Shakuhachi
        // need no filter: the pipe alone was as close on notes the filter wasn't fitted to. Comment: harmonic error (dB), 1.10 -> 1.11.
        { "Dizi",        make (  20, 1.00f,  360,   -5.8f, 0.59f, 1240,    6.1f, 1.50f, 2200,  -11.5f, 1.50f,  3500, 0.90f), 67, { 1.7f, 1.7f, 0.6f, 0.8f, -2.4f, -1.5f, -1.5f, -1.5f }, 11, 0.0f, -200.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.15f, 1.0f, 1.12f, 0.6f },   // 10.3 -> 9.1, second player 15.4 -> 8.2
        { "Bansuri",     make (  20, 0.50f,  500,    0.0f, 1.00f, 1500,    0.0f, 1.00f, 4000,    0.0f, 1.00f, 18000, 0.70f), 57, { 2.4f, 2.1f, 0.9f, 0.6f, 0.3f, 0.4f, 0.4f, 0.4f }, 11, 0.0f, -200.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.15f, 1.0f, 1.12f, 0.3f },   // 5.9 -> 3.6
        { "Ney",         make (  60, 0.50f,  202,   -7.1f, 1.28f, 1374,   -6.8f, 0.50f, 8000,    9.0f, 0.77f, 13812, 0.90f), 55, { -0.4f, 0.0f, -0.5f, -0.1f, -0.2f, 0.5f, 0.5f, 0.5f }, 11, 0.0f, -200.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.15f, 1.0f, 1.12f, 0.6f },   // 4.9 -> 3.3
        { "Shakuhachi",  make (  20, 0.50f,  500,    0.0f, 1.00f, 1500,    0.0f, 1.00f, 4000,    0.0f, 1.00f, 18000, 0.70f), 62, { 4.9f, 3.0f, 1.0f, 1.0f, 0.8f, 0.8f, 0.8f, 0.8f }, 11, 0.0f, -200.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.15f, 1.0f, 1.12f, 0.3f },   // 7.1 -> 4.4
        { "Xiao",        make (  20, 0.50f,  500,    0.0f, 1.00f, 1500,    0.0f, 1.00f, 4000,    0.0f, 1.00f, 18000, 0.70f), 55, { 1.4f, 0.6f, -0.8f, -0.7f, -0.7f, -0.8f, -0.8f, -0.8f }, 11, 0.0f, -200.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.15f, 1.0f, 1.90f, 0.9f },   // 5.6 -> 3.6
        // Sound 1.11: the horn of 1.10, its high notes as much louder from soft to loud as recorded (tools/measure/dynamics/span.py).
        { "French Horn", make (250, 0.50f, 150, -11.7f, 0.50f, 655, 6.1f, 2.91f, 6982, 17.1f, 1.12f, 8823, 1.20f), 35, { 6.2f, 2.3f, -0.2f, -1.2f, 0.3f, 2.0f, 0.7f, 0.2f }, 11, 0.0f, -200.0f, false, 0.70f,
          1120, -0.20f, 4.00f, 0.80f, 0.15f },
        // Sound 1.10, western: fitted to the University of Iowa's soft, medium and loud scales. The second line is how
        // the tone darkens when soft (Radiation::darkHz and on), how the loudness follows the breath, and the vibrato's pulse.
        { "Flute", make (250, 0.50f, 705, 5.4f, 1.01f, 1392, 3.9f, 3.00f, 3232, -7.2f, 3.00f, 7860, 0.50f), 60, { -0.5f, 0.4f, 0.3f, 0.8f, 0.6f, 0.2f, 0.1f, 0.1f }, 10, 0.94f, -200.0f, false, 1.15f,
          1515, 0.53f, 1.62f, 1.10f, 0.58f },
        { "Oboe", make (250, 0.50f, 305, -5.8f, 1.12f, 1288, 9.4f, 3.00f, 4291, 6.2f, 1.38f, 6770, 1.20f), 58, { -10.6f, -11.3f, -5.0f, -8.2f, -1.4f, 0.2f, -0.0f, -0.0f }, 10, 1.45f, -200.0f, false, 1.23f,
          2829, -0.20f, 1.70f, 0.58f, 0.15f },
        { "Clarinet", make (189, 0.50f, 222, 13.8f, 0.85f, 814, 6.9f, 1.52f, 3454, 7.9f, 2.97f, 11461, 1.20f), 50, { -1.3f, 0.0f, 0.0f, 0.9f, 0.4f, 0.1f, 0.0f, 0.5f }, 10, 0.53f, -200.0f, false, 0.18f,
          4071, -0.01f, 3.95f, 1.20f, 0.15f },
        { "Bassoon", make (156, 0.50f, 525, 18.0f, 1.67f, 1239, 11.7f, 3.00f, 4100, 18.0f, 0.48f, 5067, 1.20f), 34, { -17.0f, -11.8f, -11.7f, -7.1f, -9.1f, -5.7f, 0.5f, -0.3f }, 10, 1.49f, -200.0f, false, 0.0f,
          1194, -0.20f, 1.55f, 0.52f, 0.15f },
        { "Alto Sax", make (250, 0.50f, 610, -6.2f, 3.00f, 1042, -12.5f, 1.56f, 8000, 18.0f, 0.49f, 11072, 1.20f), 49, { -1.8f, -0.4f, -0.7f, 0.4f, 1.0f, 2.7f, 2.7f, 2.7f }, 10, 0.0f, -200.0f, false, 0.12f,
          2400, -0.20f, 2.25f, 1.25f, -0.36f },
        { "Trumpet", make (250, 0.50f, 247, -11.6f, 1.38f, 1473, 18.0f, 0.47f, 1949, -2.6f, 1.98f, 6842, 0.99f), 52, { -10.9f, -13.0f, -13.9f, -11.1f, -7.6f, -3.5f, -0.3f, -0.3f }, 10, 1.81f, -200.0f, false, 2.50f,
          10086, -0.20f, 3.59f, 0.05f, 0.00f },
        { "French Horn", make (250, 0.50f, 150, -11.7f, 0.50f, 655, 6.1f, 2.91f, 6982, 17.1f, 1.12f, 8823, 1.20f), 35, { 6.2f, 2.3f, -0.2f, -1.2f, 0.3f, 2.0f, 0.7f, 0.2f }, 10, 0.0f, -200.0f, false, 0.70f,
          1120, -0.20f, 4.00f, 0.00f, 0.15f },
        { "Trombone", make (250, 0.50f, 150, -8.9f, 0.40f, 956, 9.1f, 0.48f, 5311, 18.0f, 0.40f, 7853, 1.20f), 40, { 3.7f, 0.3f, -2.1f, -3.0f, -2.1f, -0.3f, 1.8f, 1.8f }, 10, 0.0f, -200.0f, false, 0.32f,
          2895, -0.20f, 3.79f, 0.75f, 0.15f },
        // Sound 1.9: the same filters, trimmed again now that the cones' even harmonics sound
        // (a newer sound's entry comes before an older one's).
        { "Oboe",        make (  69, 0.50f,  287, -18.0f, 0.40f, 1269,  13.4f, 0.63f, 4564,  17.7f, 0.40f, 12337, 1.20f), 58, { -6.2f, -4.9f, -4.8f, -2.1f, 0.3f, -0.0f, 0.1f, 0.1f }, 9 },
        { "Bassoon",     make (  69, 0.50f,  437,  17.2f, 0.82f,  906,  18.0f, 0.48f, 3990,  17.8f, 0.40f, 12129, 1.20f), 34, { -9.7f, -4.8f, -3.4f, -4.1f, 1.3f, 0.6f, -0.1f, -0.2f }, 9 },
        { "Alto Sax",    make ( 110, 0.50f,  195, -18.0f, 0.63f, 1520,   5.6f, 1.22f, 2411,   5.7f, 2.55f, 12115, 1.20f), 49, { -3.3f, -3.8f, -3.4f, -2.3f, -1.0f, 0.0f, 0.1f, 0.1f }, 9 },
        { "Suona",       make (  90, 0.50f,  420,  -13.0f, 0.45f, 1900,   12.0f, 0.75f, 3600,   10.0f, 0.90f, 11000, 0.70f), 65, { -10.6f, -10.1f, -7.8f, -6.8f, -7.1f, -7.1f, -7.1f, -7.1f }, 9, 0.35f, -200.0f, true },
        { "Shehnai",     make (  80, 0.50f,  380,  -10.0f, 0.50f, 1350,   11.0f, 1.10f, 2900,    9.0f, 1.30f,  8500, 0.70f), 57, { -3.1f, -4.4f, -4.9f, -2.3f, -2.7f, -1.8f, -1.8f, -1.8f }, 9, 0.40f, -200.0f, true },
        { "Oboe",        make (  69, 0.50f,  287, -18.0f, 0.40f, 1269,  13.4f, 0.63f, 4564,  17.7f, 0.40f, 12337, 1.20f), 58, { 2.2f, -2.2f, -6.3f, -1.5f, 0.3f, 0.2f, 0.2f, 0.2f } },   // 34.1 -> 22.5
        { "Bassoon",     make (  69, 0.50f,  437,  17.2f, 0.82f,  906,  18.0f, 0.48f, 3990,  17.8f, 0.40f, 12129, 1.20f), 34, { 7.1f, 9.7f, 5.2f, -0.0f, 2.4f, 0.6f, 0.0f, -0.1f } },   // 33.1 -> 21.3
        { "Alto Sax",    make ( 110, 0.50f,  195, -18.0f, 0.63f, 1520,   5.6f, 1.22f, 2411,   5.7f, 2.55f, 12115, 1.20f), 49, { 2.8f, 3.3f, 0.1f, -2.1f, -0.9f, 0.4f, 0.5f, 0.5f } },   // 32.4 -> 18.4
        { "French Horn", make ( 156, 0.50f,  203, -18.0f, 0.71f, 1658,  -3.0f, 1.53f, 3323,  -4.2f, 1.42f, 11652, 1.20f), 35, { 2.3f, 0.4f, -1.1f, -1.9f, -1.1f, 0.1f, 0.2f, 0.0f } },   // 27.4 -> 11.5
        { "Trumpet",     make (  62, 0.50f,  300, -18.0f, 0.42f, 1200,  14.1f, 0.43f, 4356,  18.0f, 0.40f, 11797, 1.20f), 52, { -2.2f, -5.0f, -6.1f, -5.9f, -2.9f, -0.3f, -0.3f, -0.3f } },   // 27.3 -> 8.8
        { "Trombone",    make (  75, 0.50f,  236, -18.0f, 0.50f, 1903,  13.9f, 0.40f, 6719,  10.2f, 0.40f, 13136, 1.20f), 40, { 0.1f, 0.4f, -1.1f, -3.5f, -4.2f, -3.4f, -1.4f, -1.2f } },   // 46.2 -> 14.6
        // Sound 1.5: the Eastern instruments, fitted to the held notes of Freesound recordings (CC0 / CC BY,
        // see tools/measure/README.md), with even harmonics and breath (last two numbers) fitted first.
        { "Dizi",        make (  64, 0.50f,  150,   -4.3f, 0.57f, 1300,   11.4f, 0.61f, 2988,   -8.8f, 0.79f, 14888, 0.50f), 67, { 0.8f, 1.8f, 2.9f, 4.5f, 0.0f, 0.0f, 0.0f, 0.0f }, 5, 0.10f, -28.0f },   // 19.0 -> 13.7
        { "Bansuri",     make (  40, 1.03f,  386,   -3.2f, 0.89f, 2467,   -8.7f, 0.85f, 5441,  -11.5f, 0.45f,  8822, 0.50f), 57, { 0.3f, 0.3f, 0.4f, 0.2f, 0.0f, -0.1f, -0.1f, -0.1f }, 5, 0.20f, -200.0f },   // 17.8 -> 12.9
        { "Duduk",       make (  20, 0.50f,  500,    0.0f, 1.00f, 1500,    0.0f, 1.00f, 4000,    0.0f, 1.00f, 20000, 0.70f), 54, { -1.1f, -1.2f, -0.8f, -0.6f, -0.6f, -0.6f, -0.6f, -0.6f }, 5, 0.80f, -28.0f },   // 26.7 -> 11.1
        { "Ney",         make (  44, 0.50f,  150,   -6.7f, 0.44f,  877,   -3.2f, 0.89f, 2311,  -17.2f, 0.44f,  8619, 0.55f), 55, { 0.1f, 0.3f, 0.1f, -0.1f, -0.2f, -0.3f, -0.4f, -0.4f }, 5, 0.60f, -28.0f },   // 13.3 -> 7.3
        { "Shakuhachi",  make (  40, 0.59f,  514,    4.9f, 0.40f, 1362,   10.8f, 0.65f, 5650,  -18.0f, 0.63f,  4675, 0.50f), 62, { -0.8f, -0.2f, 0.4f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f }, 5, 0.20f, -200.0f },   // 20.3 -> 11.8
        // Sound 1.6: voiced, NOT measured. There are no clean, freely licensed recordings of held notes of these, so
        // the same filter is set from how each is built (tools/measure/voicing.py checks where it lands). Replace an
        // entry with a fitted one (a new sound version) once there are recordings.
        // Conical shawms: a small bore end and a bell pass little of the fundamental and radiate the formants.
        { "Suona",       make (  90, 0.50f,  420,  -13.0f, 0.45f, 1900,   12.0f, 0.75f, 3600,   10.0f, 0.90f, 11000, 0.70f), 65, { -7.2f, -11.8f, -11.0f, -7.3f, -7.3f, -7.3f, -7.3f, -7.3f }, 6, 0.35f, -200.0f, true },
        { "Shehnai",     make (  80, 0.50f,  380,  -10.0f, 0.50f, 1350,   11.0f, 1.10f, 2900,    9.0f, 1.30f,  8500, 0.70f), 57, { 0.2f, -1.8f, -8.1f, -3.5f, -2.4f, -2.4f, -2.4f, -2.4f }, 6, 0.40f, -200.0f, true },
        // A very wide reed on a short cylinder: every harmonic, far up.
        { "Hichiriki",   make (  80, 0.50f,  400,  -10.0f, 0.50f, 1500,   10.0f, 0.80f, 3300,   10.0f, 0.90f,  9000, 0.70f), 65, { -7.9f, -8.6f, -4.6f, -4.0f, -4.0f, -4.0f, -4.0f, -4.0f }, 6, 0.70f, -46.0f, true },
        // Narrow, long end-blown bore: full low body, soft upper rolloff.
        { "Xiao",        make (  45, 0.50f,  420,    2.5f, 0.70f, 1300,    4.0f, 0.80f, 3200,   -6.0f, 0.70f,  6000, 0.55f), 55, { -0.5f, -0.1f, 0.0f, 0.1f, -0.1f, -0.1f, -0.1f, -0.1f }, 6, 0.25f, -32.0f, true },
        // Free reeds chop the air into pulses, so every harmonic is there; the closed pipe and gourd soften them.
        { "Hulusi",      make (  45, 0.50f,  450,   -2.0f, 0.70f, 1400,    6.0f, 0.80f, 3400,   -2.0f, 0.90f,  6500, 0.60f), 60, { -0.4f, -0.3f, 0.0f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f }, 6, 0.45f, -44.0f, true },
        { "Bawu",        make (  45, 0.50f,  450,   -3.0f, 0.70f, 1600,    7.0f, 0.80f, 3400,    2.0f, 0.90f,  7500, 0.60f), 60, { -0.8f, -1.3f, -0.6f, -0.2f, -0.2f, -0.2f, -0.2f, -0.2f }, 6, 0.45f, -36.0f, true },
        { "Sheng",       make (  50, 0.50f,  450,   -6.0f, 0.60f, 2100,    9.0f, 0.70f, 4600,    7.0f, 0.90f, 11000, 0.70f), 55, { -1.1f, -2.2f, -3.4f, -3.4f, -1.4f, -0.3f, 0.0f, 0.0f }, 6, 0.60f, -200.0f, true },
        // Sound 1.9: voiced, NOT measured. No filter, only the even harmonics a clarinet's open tone holes let through.
        { "Clarinet",    make (  20, 0.50f,  500,    0.0f, 1.00f, 1500,    0.0f, 1.00f, 4000,    0.0f, 1.00f, 20000, 0.70f), 50, {}, 9, 0.12f, -200.0f, true, 1.2f },
    };
    static const std::vector<Radiation> radiations = []
    {
        std::vector<Radiation> v;
        for (const auto& e : table)
        {
            auto r = e.r;
            r.trimLow = e.trimLow;
            r.trimDb = e.trimDb;
            r.even = e.even;
            r.breathDb = e.breathDb;
            r.voiced = e.voiced;
            r.evenHigh = e.evenHigh;
            r.openBore = e.openBore;
            r.jetDrive = e.jetDrive;
            r.jetOffset = e.jetOffset;
            r.darkHz = e.darkHz; r.darkTrack = e.darkTrack; r.darkBreath = e.darkBreath;
            r.loudScale = e.loudScale; r.vibBreath = e.vibBreath;
            v.push_back (r);
        }
        return v;
    }();
    for (size_t i = 0; i < table.size(); ++i)
        if (name == table[i].name && soundVersion >= table[i].since)
            return &radiations[i];
    return nullptr;
}

} // namespace wm
