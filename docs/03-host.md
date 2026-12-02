# 03 · VST3 host

## What is hosted

`PluginHost` owns four serial slots. A slot may contain any VST3 with a mono or
stereo main bus: an instrument, an effect, or a hybrid. Hosted plug-ins are
third-party products; AUTOMOD does not bundle or license them.

VST3 only. The build enables `JUCE_PLUGINHOST_VST3` and disables VST2, LADSPA
and AU on Windows.

## Scanning

- `PluginHost::scanAsync()` starts a background `juce::Thread`.
- The thread creates a `KnownPluginList` and a `PluginDirectoryScanner` over the
  VST3 format's default search paths (on Windows,
  `C:\Program Files\Common Files\VST3`).
- Discovered types are merged into the shared `KnownPluginList` under a
  `CriticalSection`.
- Progress and the current file name are published for the browser overlay.
- On completion the list is written to
  `<Documents>/ACNA Audio/AUTOMOD/Plugins.xml`.
- JUCE's dead-man's-pedal file
  `<Documents>/ACNA Audio/AUTOMOD/RecentlyCrashedPluginsList` is used to recover
  from a plug-in that crashed the scanner.

Scanning is **in-process**. A badly behaved plug-in can crash the DAW. Prefer a
dedicated host when auditioning unknown plug-ins.

## Loading

`loadPlugin(slot, description, optionalState, error)`:

1. `AudioPluginFormatManager::createPluginInstance` on the message thread.
2. `enableAllBuses()`.
3. `configureMainBuses()` disables every input and output bus except the main
   one and clamps the main output to mono/stereo. If the layout is rejected, the
   plug-in's current layout is left in place and channel counts are clamped.
4. `setPlayConfigDetails(inputChannels, outputChannels, sampleRate, blockSize)`.
5. `prepareToPlay`.
6. Optional state restore (`setStateInformation`).
7. Size the audio-thread parameter cache to the plug-in's parameter count.
8. Swap the instance into the slot under the chain spin lock.

`loadPluginFromFile(slot, file, error)` scans a single `.vst3` bundle and loads
its first description. This is used by the integration test and is suitable for
future drag-and-drop.

## Audio processing

For each enabled slot in order:

- **Effect (has inputs):** copy the running stereo buffer into the scratch
  buffer, call `processBlock`, copy the result back.
- **Instrument (no inputs):** clear the scratch buffer, call `processBlock` with
  a copy of the incoming MIDI, then add the result to the running buffer. This
  lets an instrument layer with upstream effects instead of replacing them.
- **Mono output:** the mono result is copied to both output channels.
- **MIDI:** each slot receives its own copy of the block's MIDI, so a wrapper
  clearing its buffer does not starve later slots.
- **Slot gain:** applied after the slot, in dB.
- **Disabled slot:** skipped entirely (true bypass for that stage).

The outer processor accepts stereo or mono input and output. An input bus may be
disabled, which is useful when the chain begins with an instrument.

## Modulation

The lanes do not care which plug-in is loaded. A lane stores `(slot, parameter
index, base, depth, phase, polarity, smoothing)`. Before the chain runs:

1. Group lanes by destination.
2. Sum their offsets; use the first lane's base.
3. Clamp to `0…1`.
4. Call `AudioProcessorParameter::setValue` on the hosted parameter.

This is deliberately **block-rate** modulation. JUCE's VST3 wrapper turns the
call into a parameter change at sample offset 0 of the hosted plug-in's next
`processBlock`. Per-sample modulation would not reach the plug-in any sooner.

The base is an anchor. Moving the hosted plug-in's own knob does not update the
base; press **CAP** to capture the current value. This keeps modulation
predictable and avoids a feedback loop between the host and the lane.

Destination selection is exposed as two integer parameters per lane
(`Dest Slot`, `Dest Param`) and is therefore automatable. The UI speaks in
plug-in parameter names; the parameters carry the index.

## Safe instance swapping

`PluginHost` uses one `juce::SpinLock` around the chain.

- Audio thread: `tryEnter()`. On failure the block passes through.
- Message thread: blocking lock while installing a new instance.
- Replaced instances move to a retired list; they are destroyed only after the
  editor's timer has had time to close any hosted editor window.

This avoids deleting a plug-in while its editor is open and avoids blocking the
audio thread while a plug-in is created or prepared.

## Latency

`getChainLatencySamples()` sums the hosted plug-ins' reported latency. The
processor publishes it with `setLatencySamples` whenever the chain changes. An
empty chain reports zero. Bypassing a slot skips it but does not remove its
latency from the report.

## Hosted editors

`EDIT` opens a `HostWindow` containing `createEditorIfNeeded()`. The window owns
the editor, so closing the window (or unloading the slot) deletes the editor
before its instance. If the plug-in does not provide an editor, the window shows
a short message instead.

The editor's 30 Hz timer compares each window's instance pointer with the host's
current instance. If they differ, the window is closed, then
`purgeRetired()` is allowed to destroy the old instance.

## State

`saveChainTo` writes, for each loaded slot:

- the slot index,
- the plug-in name,
- a single-line `PluginDescription` XML,
- the plug-in's own state as base64.

`restoreChainFrom` unloads the current chain and rebuilds it in slot order. A
missing plug-in leaves the slot empty and records the error in the chain row.

## Threading summary

| Operation | Thread |
|---|---|
| Scan directories | scanner thread |
| Create / prepare / load / unload | message thread |
| Swap instance | message thread, under spin lock |
| Process audio | audio thread, try-lock |
| Read parameter values | audio thread |
| Write hosted parameter values | audio thread (`setValue`) |
| Get / set hosted state | message thread |
| Open / close editors | message thread |
