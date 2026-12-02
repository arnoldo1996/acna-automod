# ACNA AUTOMOD — user manual

## Requirements

- Windows 10 or 11, x64.
- A VST3 host (Ableton Live, FL Studio, Cubase, Studio One, Bitwig, Reaper,
  and any other VST3 host) or the standalone application.
- The VST3 instruments and effects you want to move are **not** included.

## Install

Run `ACNA_AUTOMOD_0.1.0_Setup.exe`, or copy
`ACNA AUTOMOD.vst3` into `C:\Program Files\Common Files\VST3\` and rescan your
DAW. The standalone `ACNA AUTOMOD.exe` needs no installation.

## First run

AUTOMOD scans the standard VST3 folders the first time you open the browser.
Press **RESCAN** in the browser if the list is empty. The scan writes
`<Documents>/ACNA Audio/AUTOMOD/Plugins.xml` so the next session starts with the
list already populated.

## The console at a glance

| Area | What it does |
|---|---|
| Top bar | presets, save, randomise/mutate/prism/scatter, stamp buttons |
| Motion scope | the selected lane, large, with a live playhead |
| Lane inspector | the selected lane's full controls |
| Lane deck | eight compact rows |
| GLOBAL | amount, rate, smoothing, input/output, BPM, seed, bypass, sync |
| VST3 CHAIN | four hosted slots |
| Status line | scan state, hosted count, latency, seed |

## 1. Build a chain

1. Press **LOAD** on chain slot 01.
2. In the browser, search for a plug-in, double-click it (or select and press
   **LOAD**).
3. Repeat for slots 02–04. The slots are serial: slot 01 feeds slot 02, and so
   on.
4. Use the slot **ON** toggle to bypass a stage without unloading it.
5. Use the slot **GAIN** knob to trim a hot plug-in.
6. Press **EDIT** to open the plug-in's own window. **X** unloads it.

Instruments can sit in any slot. An instrument with no audio input adds its
output to the running chain, so it can layer with upstream effects.

## 2. Map a lane

1. Click a lane row to select it. The inspector and the motion scope follow.
2. Click the lane's **destination** button.
3. Choose a slot, then a parameter.
4. Press **CAP**. This stores the parameter's current value as the lane's base.
5. Set **DEPTH**. A positive depth moves upward from the base; a negative depth
   moves downward.
6. Set **RATE** to the musical length of one curve cycle.
7. Optionally adjust **PHASE**, **POLARITY** and **SMOOTH**.

One lane per parameter is recommended. If two lanes share a destination, their
offsets sum and the first lane's base is used.

The base is an anchor. If you turn the hosted plug-in's own knob later, press
**CAP** again to re-anchor. This is deliberate: reading the knob back while it is
being modulated would create a feedback loop.

## 3. Generate motion

### Stamp buttons

- **CHAOS** — smooth, organic, multi-octave noise.
- **NEURO** — ramps, holds, stutters, drops, staircase chunks.
- **REFLECT** — paired lanes; odd lanes mirror their partner.
- **S & H** — polyrhythmic stepped random.

A stamp enables every lane, sets the generator, gives each lane a seed and a
rate from a musical set, and writes depth/phase/polarity/smoothing. Destinations
are untouched.

### Randomise

**RANDOMISE** advances the global seed, then writes a fresh generator, seed,
rate, depth, phase, polarity and smoothing to every lane. It is the fastest way
to audition a new direction.

### Mutate

**MUTATE** keeps the current generators and nudges seeds, phase, depth and
smoothing. Use it when a take is close but not quite there.

### Prism

**PRISM** copies lane 1 across the deck with alternating polarity, mirrored
depth and a small phase stagger. It creates a coherent family of curves from one
good starting point.

### Scatter

**SCATTER** assigns random parameters from the loaded slots to the lanes and
captures their current values as bases. It is the fastest way to discover a
combination you would not have mapped by hand.

## 4. Shape the feel

| Control | Effect |
|---|---|
| **AMOUNT** | global depth multiplier for every lane |
| **RATE** | global speed multiplier, 0.25×…4× |
| **SMOOTH** | global smoothing floor in ms |
| **SYNC** | lock to host transport; off = free-run at BPM |
| **BPM** | free-run tempo when SYNC is off |
| **SEED** | the seed used by stamps and randomise |
| **INPUT / OUTPUT** | chain trim in dB |
| **BYPASS** | clean pass-through; skips the hosted chain |

Per-lane **SMOOTH** and global **SMOOTH** combine with `max`.

## 5. Save

- **SAVE** writes an `.automod` file under
  `<Documents>/ACNA Audio/AUTOMOD/Presets`.
- A preset contains every parameter **and** the hosted chain, including each
  plug-in's own state.
- The preset combo lists factory motions (`F`) and user presets (`U`).
- Factory motions change the motion only; they leave the chain alone.
- Loading a user preset restores the chain too.

## Factory motions

| Motion | Character |
|---|---|
| Init Motion | two lanes, Chaos + Drift |
| Chaos Bloom | all Chaos, offset phases |
| Neuro Grid | tight Neuro chunks |
| Mirror Fold | Reflector pairs |
| Staircase | Sample & Hold polyrhythm |
| Slow Drift | long divisions, heavy smoothing |
| Fractal Choir | additive Fractal partials |
| Hybrid Engine | a different generator per lane |

## CPU tips

- Empty slots cost nothing. Remove chain slots you are not using.
- The modulation engine is cheap; the hosted plug-ins are the cost. If a session
  struggles, freeze or replace the expensive hosted plug-in first.
- `BYPASS` skips the chain entirely.
- Large buffer sizes reduce the per-block overhead and are usually fine for
  slow motion.
- The UI runs at 30 Hz and throttles plug-in parameter formatting; lowering the
  window size does not change the audio path.

## Troubleshooting

**The browser is empty.**
Press **RESCAN**. Confirm your VST3s are in
`C:\Program Files\Common Files\VST3`.

**The scan crashed my DAW.**
A hostile in-process plug-in. Remove it from the VST3 folder and rescan. The
scanner uses JUCE's dead-man's-pedal file to avoid retrying the same crash
forever.

**A hosted plug-in is silent.**
It may require a sidechain or auxiliary bus. AUTOMOD deliberately keeps only the
main mono/stereo bus.

**A lane does nothing.**
Check: lane **ON**, depth not zero, a destination is mapped, the destination
slot is loaded and enabled, and the parameter actually changes the sound.

**The parameter jumps when I load a preset.**
The preset's base or destination index no longer matches the current version of
the hosted plug-in. Re-map and press **CAP**.

**The hosted editor is blank or the wrong size.**
Try resizing the window. Some plug-in editors assume a particular host.

**The DAW does not send MIDI to AUTOMOD.**
It is a hybrid `Fx;Instrument` plug-in. In some DAWs you may need to place it in
an instrument slot or enable MIDI input on the track.

## Mouse and keyboard

| Action | Result |
|---|---|
| Click a lane row | select the lane |
| Click a destination button | choose a hosted parameter |
| Click CAP | capture the base |
| Double-click a browser item | load into the chosen slot |
| Click outside the browser | close the browser |
| Click X on a chain slot | unload the slot |
| Drag a knob | change the value |
| Double-click a knob | reset to default (JUCE slider behaviour) |
