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
*/
#ifndef WM_VARIANT
 #define WM_VARIANT 1
#endif

namespace PluginConfig
{
#if WM_VARIANT >= 1
    constexpr const char* displayName = "Wind Morph 2";
    constexpr const char* stateType = "WindMorph2";
#else
    constexpr const char* displayName = "Wind Morph";
    constexpr const char* stateType = "WindMorph";
#endif
}
