#pragma once

/** The same sources build every version of the plugin, each adding to the one
    before.

    From 1.5.0 there is one plugin, "Wind Morph", that updates in place: its
    version is MAJOR.MINOR.PATCH (CMakeLists.txt), it keeps the original's
    plugin code, bundle id and saved-state type, and every project remembers
    the *sound version* it was made with and keeps playing with it. Sound
    version N plays exactly as variant N below did (tested bit for bit against
    the old builds), so an update never changes a saved song; a new instance
    starts on the newest sound.

    Variants 1 to 4 were shipped as separate plugins (Wind Morph 2 to 5) before
    that. They are still built from these sources, frozen, so projects that use
    them keep working; nothing new goes into them.

    Variant, the plugin it shipped as, and what it added:

    0  Wind Morph    the original: two instruments, morph, factory patches.
    1  Wind Morph 2  adds: switch either instrument off to hear the other on
                     its own; reference recordings of real instruments played
                     alongside or instead of the model, with an on/off and a
                     blend for each; more realistic breath, pitch and body.
    2  Wind Morph 3  adds Eastern playing: each Eastern instrument's natural
                     scale (half-holed notes veiled), its ornaments (grace
                     notes, enbai, meend, yuri), its own body resonances,
                     free-reed pitch, the dizi's breath-driven dimo, the
                     hulusi's drone, and optional traditional intonation.
    3  Wind Morph 4  adds traditional ranges: each instrument only plays the
                     notes the real one can (no bassoon C6, no xiao C1); the
                     keyboard greys out the keys outside the range and marks
                     where it cuts off.
    4  Wind Morph 5  adds measured radiation: oboe, bassoon, alto sax, horn,
                     trumpet and trombone pass through a filter fitted to
                     recordings of the real instruments, so their harmonics
                     (the bell's and reed's resonances) match the real ones.
    5  Wind Morph 1.5.0, the one plugin that updates in place, playing any
                     sound version 1.0 to 1.5. Sound 1.5 adds measured
                     radiation for the Eastern instruments with recordings.

    Sound versions: 1.0 = variant 0 (Wind Morph), 1.1 = variant 1 (Wind Morph 2),
    1.2 = variant 2 (Wind Morph 3), 1.3 = variant 3 (Wind Morph 4),
    1.4 = variant 4 (Wind Morph 5), 1.5 = new in 1.5.0, 1.6 = new in 1.6.0
    (Eastern playing that answers to the phrase and the breath; no new variant,
    it is all chosen at run time), 1.7 = new in 1.7.0 (quicker attacks, also at
    run time), 1.8 = new in 1.8.0 (steadier starts, likewise),
    1.9 = new in 1.9.0 (breath you can hear, fuller reeds, likewise),
    1.10 = new in 1.10.0 (eight instruments fitted soft to loud, likewise),
    1.11 = new in 1.11.0 (open-pipe Eastern flutes and a dimo that answers the
    air in the tube, likewise). Add one per MINOR release
    that changes the sound; a PATCH release never changes it.
*/
#ifndef WM_VARIANT
 #define WM_VARIANT 5
#endif

namespace PluginConfig
{
    /** The sound versions a build can play (index = sound version), and the newest. */
    constexpr const char* soundNames[] { "1.0", "1.1", "1.2", "1.3", "1.4", "1.5", "1.6", "1.7", "1.8", "1.9", "1.10", "1.11" };
    constexpr int latestSound = WM_VARIANT >= 5 ? 11 : WM_VARIANT;

#if WM_VARIANT >= 5
    constexpr const char* displayName = "Wind Morph";
    constexpr const char* stateType = "WindMorph";
    constexpr bool updatesInPlace = true;
#elif WM_VARIANT >= 4
    constexpr const char* displayName = "Wind Morph 5";
    constexpr const char* stateType = "WindMorph5";
#elif WM_VARIANT >= 3
    constexpr const char* displayName = "Wind Morph 4";
    constexpr const char* stateType = "WindMorph4";
#elif WM_VARIANT >= 2
    constexpr const char* displayName = "Wind Morph 3";
    constexpr const char* stateType = "WindMorph3";
#elif WM_VARIANT >= 1
    constexpr const char* displayName = "Wind Morph 2";
    constexpr const char* stateType = "WindMorph2";
#else
    constexpr const char* displayName = "Wind Morph";
    constexpr const char* stateType = "WindMorph";
#endif
#if WM_VARIANT < 5
    constexpr bool updatesInPlace = false;
#endif
}
