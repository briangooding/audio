# Perc Wheel

The rules in the repo's root `CLAUDE.md` apply.

- Status: 0.3.0, engine and demos only: all twelve on the new engine, eight measured. The user approved the
  0.2.0 marimba and timpani by ear, so keep those two unchanged. The user judges the sound by ear before the plugin is built.
- Plugin 1.0.0: VST3, Windows only, MIDI instrument. Wheel layout from `InstrumentWheel` in
  `wind-morph/Source/PluginEditor.cpp` on branch `br/wind-morph-wheel` (keep that branch until ported).
  Eastern on the left, Western on the right. Its own plugin code and bundle ID. Light/dark switch.
- From 1.0.0 on, use the sound-version scheme.
- Noise bands need separate noise each: one shared source makes neighboring bands cancel (about 5 dB low).
- The recorded marimba's file names are an octave below what sounds (F3 sounds F4).
- Never call taiko, ranat ek, t'rung or mokugyo measured: no recordings were found.
- Before measuring noise on tonal instruments, notch out what is left of the strong tones, or it turns into hiss.
- Still to do: morphing between the new instruments, then the plugin.
