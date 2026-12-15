#pragma once

/** The same sources can build several versions of the plugin, each adding to
    the one before (the same scheme as Photo Freq):

    0  Infinite Bow   string sustainer: pitch-tracked bowed string with
                      Placement, Intensity, Swell, Harmonic, Glide,
                      Sensitivity, Release, Output and Wet/Dry.
*/
#ifndef IB_VARIANT
 #define IB_VARIANT 0
#endif

namespace PluginConfig
{
    constexpr const char* displayName = "Infinite Bow";

    /** Root tag of the saved state; a new version gets its own. */
    constexpr const char* stateType = "InfiniteBow";
}
