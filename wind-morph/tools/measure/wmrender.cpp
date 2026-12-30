// wmrender <instrument> <velocity> <seconds> <out.f32> <note>... [key=value overrides]
// Renders each note through the Wind Morph engine, dry, 48 kHz, float32 mono, playing as sound 1.3
// (Wind Morph 4). WM_MEASURED=1 adds the measured radiation of sound WM_SOUND (default: the newest).
// WM_LIVING=1 adds sound 1.6's playing. WM_TONGUED=1 adds sound 1.7's quicker attacks (WM_POISED=1 too: sound 1.8's).
// WM_OPEN=1 turns on everything up to sound 1.10 (open-pipe Eastern flutes); WM_JET="drive,offset" tries a jet, WM_TENSION=0..1 the dimo.
// WM_RAD="hp,hpQ,f1,g1,q1,f2,g2,q2,f3,g3,q3,lp,lpQ,even,breathDb" tries a radiation instead (no trim),
// for fitting one.
// notes back to back, each <seconds> long including a 0.4 s release.
#include "Instruments.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using namespace wm;
int main (int argc, char** argv)
{
    if (argc < 6) return 1;
    const auto& def = instrumentLibrary()[(size_t) findInstrument (argv[1])];
    const float vel = (float) atof (argv[2]);
    const double secs = atof (argv[3]);
    InstrumentParams p = def.params;
    std::vector<int> notes;
    for (int i = 5; i < argc; ++i)
    {
        const char* eq = strchr (argv[i], '=');
        if (! eq) { notes.push_back (atoi (argv[i])); continue; }
        std::string k (argv[i], (size_t) (eq - argv[i])); float v = (float) atof (eq + 1);
#define F(x) if (k == #x) p.x = v;
        F(breath) F(bore) F(embouchure) F(brightness) F(damping) F(noise) F(chiff) F(buzz) F(bodyFreq) F(bodyGain)
        F(vibDepth) F(vibRate) F(scoop) F(attack) F(release) F(level)
    }
    const double sr = 48000.0;
    const Radiation* rad = findRadiation (def.name, getenv ("WM_SOUND") ? atoi (getenv ("WM_SOUND")) : 1 << 20);
    Radiation trial;
    if (const char* spec = getenv ("WM_RAD"))
    {
        float v[15] {};
        int count = 0;
        for (const char* q = spec; count < 15 && *q; ++count)
        {
            v[count] = (float) atof (q);
            q = strchr (q, ',');
            if (! q) { ++count; break; }
            ++q;
        }
        trial.hpHz = v[0]; trial.hpQ = v[1];
        trial.peakHz = { v[2], v[5], v[8] }; trial.peakDb = { v[3], v[6], v[9] }; trial.peakQ = { v[4], v[7], v[10] };
        trial.lpHz = v[11]; trial.lpQ = v[12]; trial.even = v[13]; trial.breathDb = count > 14 ? v[14] : -200.0f;
        rad = &trial;
    }
    const bool open = getenv ("WM_OPEN") != nullptr;
    if (const char* jet = getenv ("WM_JET"); jet != nullptr && rad != nullptr)
    {
        if (rad != &trial) { trial = *rad; rad = &trial; }
        trial.openBore = 1.0f;
        trial.jetDrive = (float) atof (jet);
        if (const char* q = strchr (jet, ',')) trial.jetOffset = (float) atof (q + 1);
    }
    const bool measured = open || getenv ("WM_MEASURED") != nullptr || getenv ("WM_RAD") != nullptr;
    FILE* f = fopen (argv[4], "wb");
    for (int n : notes)
    {
        WindEngine e; e.prepare (sr);
        PerformanceParams perf; perf.enhanced = true; perf.eastern = true; perf.drone = 0.0f; perf.measured = measured; perf.living = getenv ("WM_LIVING") != nullptr; perf.tongued = getenv ("WM_TONGUED") != nullptr; perf.poised = getenv ("WM_POISED") != nullptr; perf.dynamics = getenv ("WM_DYNAMICS") != nullptr;
        if (open) perf.living = perf.tongued = perf.poised = perf.dynamics = perf.openPipe = true;
        if (getenv ("WM_TENSION")) perf.membraneTension = (float) atof (getenv ("WM_TENSION"));
        e.setInstruments (p, p); e.setPerformance (perf);
        e.setTraditions (findTradition (def.name), findTradition (def.name)); e.setRadiations (rad, rad);
        e.reset();
        e.noteOn (n, vel);
        const int total = (int) (secs * sr), offAt = (int) ((secs - 0.4) * sr);
        std::vector<float> out ((size_t) total, 0.0f);
        for (int s = 0; s < total; s += 64)
        {
            if (s <= offAt && offAt < s + 64) e.noteOff (n);
            e.render (out.data() + s, std::min (64, total - s));
        }
        fwrite (out.data(), sizeof (float), out.size(), f);
    }
    fclose (f);
}
