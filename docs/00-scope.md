# 00 · Scope and principles

## What AUTOMOD is

A generative automation engine that **hosts VST3 instruments and effects**.
It maps their parameters to eight tempo-locked motion lanes, then writes fresh
curves across those lanes with deterministic generators.

The product exists because the interesting part of a sound is often the motion,
and the tedious part is programming that motion by hand. AUTOMOD makes the
motion cheap to generate, keep and edit.

## Principles

1. **The host chain is the instrument.** AUTOMOD does not ship a synth or an
   effects rack. It uses what the producer already owns.
2. **Generator first.** There is no curve editor in v0.1. The identity is the
   one-click stamp: Chaos, Neuro, Reflector, Sample & Hold.
3. **Deterministic.** Every curve is a pure function of generator type, seed and
   lane. A saved seed reproduces the performance.
4. **Everything is a parameter.** If the user can reach it, it is an APVTS
   parameter and therefore automatable, saveable and part of a preset. There are
   111 of them.
5. **Never fight the audio thread.** LUTs are pre-rendered, parameters update at
   block rate, and the audio thread never allocates, locks or formats strings.
6. **Keep what works.** Randomise is an audition; Mutate nudges; Prism grows
   siblings; Scatter re-routes. The user is never forced to throw away a good
   take.

## In scope for 0.1

- VST3 hosting on Windows x64 (VST3 + Standalone).
- Four serial chain slots with enable, gain and separate editors.
- Eight lanes, six generators, sixteen rate divisions.
- Base/depth, polarity, phase, per-lane and global smoothing.
- Randomise / Mutate / Prism / Scatter, plus host-trigger parameters.
- Full state and preset save/load, including hosted plug-in state.
- 111 automatable parameters.
- Factory motions and user `.automod` presets.
- Unit/integration tests and pluginval strictness 10.

## Out of scope for 0.1

- VST2, AU and AAX.
- Surround, sidechain or auxiliary buses.
- Hosting plug-ins out of process; scanning is in-process.
- A drawn curve editor, MSEG, or freehand automation.
- Writing automation back into a DAW clip (Stride's INJECT).
- Per-lane probability, ratchets or a step sequencer.
- Rewriting the hosted plug-in's own parameter values permanently; AUTOMOD
  modulates at block rate and the lane base is an anchor.

## Compatibility notes

- Hosted plug-ins are expected to support mono or stereo main buses. Plug-ins
  that require a sidechain bus to remain enabled may load but process only their
  main bus.
- In-process scanning can crash the host on a hostile plug-in. The scanner uses
  JUCE's dead-man's-pedal file so a repeated scan can recover.
- The destination menu lists the first 512 parameters per slot; Scatter can
  address the full list.

## Definition of done for 0.1

- `cmake --build` produces VST3 and Standalone.
- `AUTOMOD_TESTS.exe` returns zero failures.
- pluginval strictness 10 with GUI tests skipped returns SUCCESS.
- A real installed VST3 loads, is modulated, processes finite audio and survives
  a state round-trip.
- The UI snapshot renders without errors.
- The ACNA standards audit passes for AUTOMOD.
