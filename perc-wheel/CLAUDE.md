# Perc Wheel

The rules in the repo's root `CLAUDE.md` apply.

- Status: 0.2.0, engine and demos only: marimba, timpani and snare measured, nine still on the 0.1.0 engine. The user judges the sound by ear before the plugin is built.
- Plugin 1.0.0: VST3, Windows only, MIDI instrument. Wheel layout from `InstrumentWheel` in
  `wind-morph/Source/PluginEditor.cpp` on branch `br/wind-morph-wheel` (keep that branch until ported).
  Eastern on the left, Western on the right. Its own plugin code and bundle ID. Light/dark switch.
- From 1.0.0 on, use the sound-version scheme.
- Noise bands need separate noise each: one shared source makes neighboring bands cancel (about 5 dB low).
- The recorded marimba's file names are an octave below what sounds (F3 sounds F4).
- Never call taiko, ranat ek, t'rung or mokugyo measured: no recordings were found.
- Still to do: the other nine instruments, morphing between measured instruments, then the plugin.
