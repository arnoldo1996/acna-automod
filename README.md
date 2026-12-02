# ACNA AUTOMOD

**Your plug-ins, in motion.**

A VST3 host and generative automation engine. Load the instruments and effects
you already own into four chain slots, map the parameters you want moving to
eight motion lanes, then stamp a fresh curve across every lane with one click.

`v0.1.0` · VST3 + Standalone · Windows x64 · built with JUCE 8 / C++20

![ACNA AUTOMOD Signal Console](docs/images/ui.png)

---

## What it is

AUTOMOD is a **sound-design engine**, not a preset player. It hosts VST3
instruments and effects inside itself, then rides their parameters with
generated motion:

| | |
|---|---|
| **HOST** | Four serial VST3 slots. Any combination of instruments and effects. Editors open in their own windows. |
| **GENERATE** | Six deterministic curve engines: Chaos, Neuro, Reflector, Sample & Hold, Drift and Fractal. |
| **STAMP** | One click writes fresh motion to every lane: Chaos, Neuro, Reflector or S&H. |
| **VARY** | Randomise, Mutate, Prism and Scatter keep what works and regenerate the rest. |
| **MAP** | Eight lanes, each with its own base, depth, rate, phase, polarity, smoothing and destination. |

Every value is exposed as an automatable host parameter (111 in total), so the
engine can be driven from a DAW, a controller or a clip.

---

## Quick start

1. Install the VST3, or run `ACNA AUTOMOD.exe` standalone.
2. Press **LOAD** in chain slot 01 and choose a VST3 from the browser.
   Press **RESCAN** the first time; the browser scans the standard VST3 folder.
3. Click a lane's destination button and choose *Slot 1 / a parameter*.
4. Press **CAP** to take the plug-in's current value as the lane's base.
5. Set **DEPTH**, pick a **RATE** division, then press **CHAOS**, **NEURO**,
   **REFLECT** or **S & H** to stamp a motion across every lane.
6. Press **RANDOMISE**, **MUTATE** or **PRISM** until something lands.
7. **SAVE** writes the motion and the complete hosted chain to
   `<Documents>/ACNA Audio/AUTOMOD/Presets`.

Hosted plug-in editors open with **EDIT** and live in their own windows. The
**X** button unloads a slot. The slot **ON** toggle bypasses it without losing
its state.

---

## Features

**Hosting**
- Four serial VST3 slots, instruments or effects, stereo or mono.
- Main bus only: sidechain/auxiliary buses are disabled so every plug-in gets a
  predictable stereo path.
- Full state save/load, including each hosted plug-in's own state.
- Separate hosted editor windows, safely retired before their instance is freed.
- Chain latency summed and reported to the host.

**Modulation**
- 8 lanes × 6 generators.
- 16 tempo divisions from 1/4 note to 16 bars, plus a global rate multiplier.
- Host-PPQ locked when the transport is running; free-runs when it is not.
- Unipolar, inverted and bipolar polarity; per-lane and global smoothing.
- Base/depth model: the captured value is the anchor, depth decides the throw.
- One lane per destination is recommended; duplicate destinations sum their
  offsets and use the first lane's base.

**Generation**
- **Chaos** — multi-octave value noise with a slow musical bed.
- **Neuro** — chunked ramps, holds, stutters, drops and staircase shapes.
- **Reflector** — paired lanes; odd lanes mirror their partner.
- **Sample & Hold** — polyrhythmic stepped random.
- **Drift** — pink value-noise drift for slow, evolving motion.
- **Fractal** — additive sine partials with random frequencies and phases.

**Workflow**
- Eight factory motions, including Init Motion, Chaos Bloom, Neuro Grid,
  Mirror Fold, Staircase, Slow Drift, Fractal Choir and Hybrid Engine.
- User presets in `.automod` files.
- The Signal Console palette is fixed in 0.1; each lane carries its own colour.
- Randomise, Mutate, Prism and Scatter are also available as host trigger
  parameters, so they can be automated.

---

## CPU

The modulation engine is deliberately cheap:

- Generators are rendered once on the message thread into 4096-point LUTs.
- The audio thread reads one LUT sample per lane per block and runs a one-pole
  smoother. Eight lanes cost eight reads and eight updates per block.
- Hosted parameters are updated at block rate — the natural rate at which a
  VST3 accepts parameter changes — not per sample.
- No allocation, file access, locking or string formatting in `processBlock`.
- **BYPASS** is a clean pass-through and skips the hosted chain.
- Triple-buffered LUTs mean the UI can publish curves without ever waiting for
  the audio thread.

What AUTOMOD cannot make free is the hosted plug-in itself. An empty chain is
near-zero cost; a heavy synth costs what that synth costs.

---

## Build

Requires Visual Studio 2022 (C++ workload) and CMake. JUCE 8 is vendored in
`JUCE/`, including the VST3 SDK.

```powershell
.\build.ps1              # VST3 + standalone into dist\
.\build.ps1 -Tests       # also build and run the test suite
.\scripts\package.ps1    # build, test, stage, ZIP, NSIS installer, checksums
```

Outputs:

| Artefact | Path |
|---|---|
| VST3 | `dist\ACNA AUTOMOD.vst3` |
| Standalone | `dist\ACNA AUTOMOD.exe` |
| Portable ZIP | `dist\ACNA_AUTOMOD_0.1.0_Windows_x64.zip` |
| Installer (when NSIS is installed) | `dist\ACNA_AUTOMOD_0.1.0_Setup.exe` |
| Checksums | `dist\SHA256SUMS.txt` |

The first configure compiles JUCE and takes a few minutes.

---

## Tests

```powershell
.\build\AUTOMOD_TESTS_artefacts\Release\AUTOMOD_TESTS.exe
```

The suite covers the parameter surface (111 parameters, unique names, every
parameter automatable), generator determinism and normalisation, the lane
engine, the empty-chain pass-through, bypass, randomise/mutate, full state
round-trip, and a real VST3 integration test that loads an installed
`ACNA SHIFTR.vst3`, modulates one of its parameters, processes audio, and
round-trips the hosted chain state.

`AUTOMOD_TESTS --render-ui [path]` writes the documentation snapshot.

Validation:

```text
pluginval --strictness-level 10 --skip-gui-tests "ACNA AUTOMOD.vst3"  -> SUCCESS
```

---

## Repository

| Path | Contents |
|---|---|
| `Source/Core` | parameters, constants, user paths, presets |
| `Source/Mod` | generators, LUT bank, lane engine |
| `Source/Host` | VST3 scanner, chain, safe instance swapping |
| `Source/Plugin` | processor and editor |
| `Source/UI` | theme, widgets, lane strips, scope, browser, host windows |
| `Tests` | headless suite and UI snapshot |
| `docs` | scope, architecture, engine, host, parameters, UI, RT, testing, manual |
| `design` | machine-readable parameter manifest |
| `scripts` | packaging |
| `installer` | NSIS script |

---

## Limitations and notes

- **VST3 only.** No VST2, AU or AAX. On Windows the hosted format is VST3.
- **Stereo/mono main bus only.** Surround and auxiliary/sidechain buses are
  disabled.
- **In-process scanning.** Scanning happens inside the plug-in process, with a
  JUCE dead-man's-pedal file. A badly behaved plug-in can still crash the host
  during a scan. This is the main reason to prefer scanning from a dedicated
  host when auditioning unknown plug-ins.
- **Destination menu limit.** The browser menu lists the first 512 parameters of
  a slot. **SCATTER** can address the full parameter list.
- **Base is an anchor, not a mirror.** Moving a hosted plug-in's own knob does
  not update a lane's base; press **CAP** to re-anchor. This keeps modulation
  predictable and avoids feedback.
- The hosted chain is saved inside the AUTOMOD state. If a plug-in is missing on
  another machine, that slot loads empty and reports the error in the chain row.
- The installer is unsigned; Windows SmartScreen may warn.

---

## ACNA conventions

- Company: `ACNA Audio`; bundle `audio.acna.automod`; manufacturer `Acna`;
  code `AcAm`; product `ACNA AUTOMOD`; category `Fx;Instrument`.
- User files: `<Documents>/ACNA Audio/AUTOMOD/` — `Presets`, `Exports`,
  `Renders`, `Recordings`, plus `Plugins.xml` and the scanner's dead-man's-pedal
  file.
- `processBlock` starts with `juce::ScopedNoDenormals`; unused channels are
  cleared; output is checked for NaN/Inf; latency is reported; no allocation on
  the audio thread.

---

## Documentation

| # | Document |
|---|---|
| 00 | [Scope and principles](docs/00-scope.md) |
| 01 | [Architecture](docs/01-architecture.md) |
| 02 | [Modulation engine](docs/02-modulation-engine.md) |
| 03 | [VST3 host](docs/03-host.md) |
| 04 | [Parameters](docs/04-parameters.md) |
| 05 | [UI specification](docs/05-ui.md) |
| 06 | [Real-time and quality](docs/06-realtime-quality.md) |
| 07 | [Testing and validation](docs/07-testing.md) |

User manual: [docs/MANUAL.md](docs/MANUAL.md).

---

## Design statement

AUTOMOD treats motion as a material. The generators are not LFO presets; they
are ways of writing a fresh performance into every lane at once. The hosted
chain is the instrument, the lanes are the performance, and Randomise is the
audition button. Its identity is the generator-first workflow, not a particular
effect or a particular skin.
