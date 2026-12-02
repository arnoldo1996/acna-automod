# 01 · Architecture

## Module map

| Path | Responsibility |
|---|---|
| `Source/Core/Constants.h` | lane/slot counts, LUT size, suite DSP constants, generator and division tables |
| `Source/Core/ParamIDs.h` | stable parameter IDs |
| `Source/Core/Params.*` | APVTS layout, cached atomic parameter handles, UI shared state |
| `Source/Core/PresetManager.*` | user `.automod` presets under `<Documents>/ACNA Audio/AUTOMOD/Presets` |
| `Source/Mod/Generator.*` | deterministic generator algorithms and the triple-buffered LUT bank |
| `Source/Mod/LaneEngine.*` | per-block phase, LUT sampling and one-pole smoothing |
| `Source/Host/PluginHost.*` | VST3 scanning, chain slots, bus configuration, safe instance swapping, chain state |
| `Source/Plugin/PluginProcessor.*` | transport, triggers, modulation application, chain processing, state |
| `Source/Plugin/PluginEditor.*` | console layout, inspector, chain rows, host windows |
| `Source/UI/Theme.*` | Signal Console palette, LookAndFeel, plate/panel drawing |
| `Source/UI/Widgets.*` | knobs, combos, value boxes, lane curve, motion scope, meter |
| `Source/UI/LaneStrip.*` | one lane row |
| `Source/UI/BrowserPanel.*` | VST3 browser overlay |
| `Source/UI/HostWindow.*` | a top-level window owning a hosted plug-in editor |
| `Tests/TestMain.cpp` | headless suite and UI snapshot tool |

## Data flow

```text
                 message thread                         audio thread
 ┌──────────────────────────────────────┐     ┌──────────────────────────────────────┐
 │ APVTS / parameters                   │     │ processBlock                         │
 │ generator + seed changes             │     │   bank.acknowledge()                 │
 │   -> LutBank.renderNow()             │     │   fillSnapshots()  (8 LUT pointers)  │
 │                                      │     │   LaneEngine.renderBlock()           │
 │ host.scanAsync()                     │     │   bank values -> applyModulation()   │
 │ host.loadPlugin() / unloadPlugin()   │     │   processChain()                     │
 │   -> prepares new instance           │     │     slot 1 -> slot 2 -> slot 3 -> 4  │
 │   -> swaps under a SpinLock          │     │   output gain, sanitise, meters      │
 └──────────────────────────────────────┘     └──────────────────────────────────────┘
                 │                                              │
                 ▼                                              ▼
        UI timers / editor                            Shared atomics (peaks,
        chain state save/load                        playheads, lane values)
```

## Threading model

### Message thread

- Owns APVTS, the editor, `KnownPluginList`, the scanner thread handle and all
  hosted instances.
- Creates, prepares, swaps and retires hosted instances.
- Renders generator LUTs into the LUT bank.
- Performs randomise, mutate, prism, scatter, base capture and preset I/O.
- Updates the UI from a 30 Hz timer; expensive destination formatting is
  throttled to a slower cadence.

### Audio thread

- Takes the chain spin lock with `tryEnter()`. If the message thread is swapping
  an instance, the block passes through instead of blocking.
- Reads eight LUT values, applies smoothing, computes destination offsets and
  calls `AudioProcessorParameter::setValue` on the hosted parameters.
- Processes the four chain slots in series, applying per-slot enable and gain.
- Performs no allocation, locking (other than the try-lock), file access or
  string formatting.

### Scanner thread

- A `juce::Thread` running `PluginDirectoryScanner` over the VST3 default search
  paths.
- Merges discovered `PluginDescription`s into `KnownPluginList` under a
  `CriticalSection`.
- Saves `Plugins.xml` on completion and broadcasts a change to the UI.

### UI timer

- 30 Hz. Repaints the scope, lane curves and meter.
- Refreshes destination text and chain rows at a slower cadence.
- Closes host windows whose instance pointer has changed, then calls
  `PluginHost::purgeRetired()`.

## Chain safety

Hosted instances are never deleted on the audio thread. When a slot is replaced:

1. The new instance is created and prepared on the message thread.
2. The message thread takes the chain spin lock.
3. The old instance is moved to a retired list; the new one is installed.
4. The lock is released.
5. The old instance stays alive for at least five seconds and is only destroyed
   after any hosted editor window has been closed.

This keeps `HostWindow`'s editor alive long enough for the UI to notice the swap
and close it, and guarantees the audio thread never sees a destroyed instance.

## State model

`getStateInformation` writes a `ValueTree`:

```xml
<AUTOMOD version="1">
  <PARAMETERS .../>          <!-- APVTS state: all 111 parameters -->
  <CHAIN>
    <SLOT index="0" name="Serum" desc="<PluginDescription XML>" state="<base64>"/>
    ...
  </CHAIN>
</AUTOMOD>
```

`setStateInformation` replaces the APVTS state, unloads the current chain,
recreates every saved slot from its `PluginDescription`, restores its state, and
re-renders the LUTs.

## Identity

| Key | Value |
|---|---|
| Company | `ACNA Audio` |
| Bundle | `audio.acna.automod` |
| Manufacturer | `Acna` |
| Code | `AcAm` |
| Product | `ACNA AUTOMOD` |
| Category | `Fx;Instrument` |

Hosted plug-ins are third-party products and are not bundled or licensed by
ACNA Audio.
