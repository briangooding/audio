// wmrender <instrument> <velocity> <seconds> <out.f32> <note>... [key=value overrides]
// Renders each note through the Wind Morph engine (Wind Morph 4 playing; WM_MEASURED=1 adds Wind Morph 5's
// measured radiation), dry, 48 kHz, float32 mono,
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
    FILE* f = fopen (argv[4], "wb");
    for (int n : notes)
    {
        WindEngine e; e.prepare (sr);
        PerformanceParams perf; perf.enhanced = true; perf.eastern = true; perf.drone = 0.0f; perf.measured = getenv ("WM_MEASURED") != nullptr;
        e.setInstruments (p, p); e.setPerformance (perf);
        e.setTraditions (findTradition (def.name), findTradition (def.name)); e.setRadiations (findRadiation (def.name), findRadiation (def.name));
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
