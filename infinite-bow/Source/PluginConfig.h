#pragma once

/** Infinite Bow is one plugin, numbered 1.x.x, that updates in place. Each release
    that changes the sound adds a sound version; every project saves the one it was
    made with and keeps playing it. Older sounds stay identical, sample for sample.

    1.0  the original (also shipped as 0.1.0; projects from then have no version saved)
    1.1  names only notes that are really played on chords, follows each pick's
         loudness, and Glide is the whole time a slide takes
*/
namespace PluginConfig
{
    constexpr const char* displayName = "Infinite Bow";

    /** Root tag of the saved state. Never change it. */
    constexpr const char* stateType = "InfiniteBow";

    /** The sound versions (index = BowSettings::sound), and the newest. */
    constexpr const char* soundNames[] { "1.0", "1.1" };
    constexpr const char* soundNotes[] { "the original", "chords, dynamics, glide" };
    constexpr int latestSound = 1;
}
