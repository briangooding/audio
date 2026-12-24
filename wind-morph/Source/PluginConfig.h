#pragma once

/** The same sources build every version of the plugin, each adding to the one
    before (the same scheme as Photo Freq and Infinite Bow). A new version has
    its own name, plugin code, bundle id and saved-state type, so a host lists
    them as separate plugins and projects that use an older one keep working.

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
*/
#ifndef WM_VARIANT
 #define WM_VARIANT 4
#endif

namespace PluginConfig
{
#if WM_VARIANT >= 4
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
}
