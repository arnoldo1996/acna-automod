# 07 · Testing and validation

## Headless suite

```powershell
.\build\AUTOMOD_TESTS_artefacts\Release\AUTOMOD_TESTS.exe
```

`main` creates a `ScopedJuceInitialiser_GUI`, then runs:

| Test | What it proves |
|---|---|
| Parameter surface | 111 parameters, unique names, every parameter has a name and is automatable |
| Identity | product name is `ACNA AUTOMOD` |
| Empty latency | an empty chain reports zero |
| Generator determinism | Chaos is identical for the same seed and different for another seed |
| Generator normalisation | all six generators stay finite in `0…1` |
| Lane engine | enabled lanes produce normalised values; disabled lanes stay finite |
| Processor contract | finite output, empty-chain pass-through, clean bypass, repeated blocks |
| Randomise | the global seed advances and lane generators/seeds change |
| Mutate | parameters stay finite |
| State round-trip | global, lane depth and lane seed restore |
| VST3 integration | loads `ACNA SHIFTR.vst3`, exposes parameters, processes finite audio, reports latency, and restores the hosted chain |
| Chain state | the restored processor has the same hosted parameter count |

The integration test is skipped with a `SKIP` line if
`C:/Program Files/Common Files/VST3/ACNA SHIFTR.vst3` is not installed. On a
machine with any other VST3, change the path or use the standalone browser.

## UI snapshot

```powershell
.\build\AUTOMOD_TESTS_artefacts\Release\AUTOMOD_TESTS.exe --render-ui docs\images\ui.png
```

Creates the processor and editor, runs one UI refresh pass, renders
`paintEntireComponent` into an image and writes a PNG. This is the screenshot in
the README and a quick way to catch layout regressions in a headless session.

## pluginval

```text
pluginval --strictness-level 10 --skip-gui-tests "ACNA AUTOMOD.vst3"
```

Current result: **SUCCESS**. The run covers:

- plugin information and bus enumeration,
- basic bus and layout changes,
- parameter enumeration, accessors, thread safety and fuzzing,
- state save/restore,
- processing at 44.1, 48 and 96 kHz across the default block sizes.

GUI tests are skipped because the validation machine is headless. The editor is
exercised by the snapshot tool instead.

## ACNA standards audit

```powershell
python _tools\audit_acna_standards.py
```

AUTOMOD is registered in the audit with:

| Key | Value |
|---|---|
| Target | `ACNA_AUTOMOD` |
| Bundle | `audio.acna.automod` |
| Code | `AcAm` |
| Category | `Fx;Instrument` |

The audit also checks for the shared `AcnaUserPaths.h` header, absence of legacy
`userApplicationDataDirectory` writes, and the presence of
`juce::ScopedNoDenormals`.

## Manual QA checklist

- [ ] Load a VST3 into each of the four slots and confirm audio flows in order.
- [ ] Open and close each hosted editor; unload the slot while the editor is open.
- [ ] Map a lane, press CAP, and confirm the base matches the plug-in value.
- [ ] Set depth to 0 and confirm the parameter stops moving.
- [ ] Switch polarity and confirm the direction flips.
- [ ] Change rate from 1/16 to 4 Bar and confirm the playhead slows.
- [ ] Turn transport sync off and confirm free-running motion.
- [ ] Run Randomise, Mutate, Prism and Scatter in sequence.
- [ ] Save a user preset, change the state, reload it; confirm the chain returns.
- [ ] Remove the hosted plug-in from the machine and reload the preset; confirm
      the empty slot reports the load error and the rest of the state survives.
- [ ] Pull the DAW's buffer size down and confirm no dropouts beyond the hosted
      plug-in's own cost.

## Known failure modes

| Symptom | Likely cause |
|---|---|
| Browser is empty | No scan has run, or the VST3 folder is empty |
| Scan crashes the host | A bad in-process plug-in; remove it and rescan |
| A hosted plug-in loads but is silent | It requires a sidechain/auxiliary bus that AUTOMOD disables |
| A hosted editor is blank | The plug-in's editor requires a specific window size or host; try resizing |
| A lane does nothing | No destination, depth is zero, the lane is off, or the slot is disabled |
| Parameter jumps on load | The preset's base/destination no longer match the plug-in version |
