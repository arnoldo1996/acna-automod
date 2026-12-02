# 06 · Real-time and quality

## Audio-thread contract

`AutomodProcessor::processBlock`:

1. `juce::ScopedNoDenormals noDenormals;`
2. Clears output channels that have no input channel.
3. Early-returns on zero samples or zero outputs.
4. Reads the transport and detects trigger rising edges.
5. Acknowledges the LUT bank and reads eight LUT pointers.
6. Runs the lane engine (eight LUT reads and eight one-pole updates).
7. Tries the chain spin lock.
8. Applies modulation with a fixed-size accumulator array.
9. Processes up to four hosted plug-ins.
10. Applies output gain, sanitises non-finite values and updates meters.

Allowed on the audio thread:

- Atomic loads/stores.
- `AudioProcessorParameter::setValue` on hosted parameters (the non-notifying
  JUCE path).
- Hosted `processBlock`.
- Preallocated `AudioBuffer` and `MidiBuffer`.

Forbidden on the audio thread:

- `new`/`delete`, `std::vector` growth, `juce::String` formatting.
- File or network access.
- Blocking locks. The chain lock is `tryEnter()` only.
- Editor or message-manager calls.

## No allocation in `processBlock`

- `chainBuffer` is sized in `prepareToPlay` to `max(blockSize, 2048)` and is reused.
- Each slot's `MidiBuffer` is sized with `ensureSize(8192)` in `prepareToPlay` and
  reused.
- The modulation grouping uses a fixed `std::array<Accum, 8>`.
- LUT rendering is message-thread only.

## Triple-buffered LUTs

Each lane has three 4096-point LUTs. At the start of the block the audio thread
calls `bank.acknowledge()`, which records the buffer it is about to read. The
message thread writes a buffer that is neither the active nor the acknowledged
buffer. This gives:

- no locks,
- no waiting for the audio thread,
- no chance of reading a half-written curve.

## Block-rate modulation

A VST3 parameter change is delivered to the hosted plug-in at the start of its
next `processBlock`. AUTOMOD therefore computes one lane value per block and
updates parameters at block rate. This is both correct for the format and
dramatically cheaper than per-sample modulation.

The lane's one-pole filter is applied at block rate to the lane value, not to the
hosted parameter stream. This is intentional: it avoids stepped edges without
multiplying the parameter traffic.

## Bypass

- `g_bypass` skips input gain, modulation and the whole hosted chain.
- The buffer already contains the input, so the output is a clean pass-through.
- The lane engine still runs so the scope stays alive, but its cost is negligible.

## Denormals and finite output

- `ScopedNoDenormals` is active for the whole block.
- `sanitiseBuffer` replaces NaN/Inf with zero and flushes values below
  `1e-20` to zero before metering.
- The modulation target is clamped to `0…1`.
- The lane smoother is clamped to `0…1`.
- The host chain's output is sanitised after the final gain.

## Latency

- An empty chain reports zero.
- Loaded plug-ins report their own latency; AUTOMOD sums it and calls
  `setLatencySamples`.
- Bypassing a slot does not remove its latency from the report.
- This is the standard host trade-off: the DAW compensates the whole chain.

## Performance budget

The engine's own cost per block:

| Work | Cost |
|---|---|
| 8 LUT reads | 8 loads + interpolation |
| 8 one-pole updates | 8 multiply-adds |
| 8 destination evaluations | a few dozen flops |
| Up to 8 parameter writes | a few atomic stores |
| 4 hosted `processBlock` calls | the actual plug-in cost |
| Sanitise pass | 2 × N samples |

The hosted plug-ins dominate. An empty chain is effectively free; a heavy synth
costs what it costs. The modulation path is designed not to add measurable
overhead on top.

## Editor cost

- 30 Hz timer.
- Scope sampling capped at 192 points per lane.
- Lane previews capped at 96 points.
- Destination text and chain metadata are refreshed at ~4 Hz because they call
  into the hosted plug-in's parameter formatting.
- Host windows are only created on demand.

## Quality gates

- Unit/integration tests pass.
- pluginval strictness 10, GUI tests skipped: SUCCESS.
- ACNA standards audit: zero failures.
- UI snapshot renders without a crash.
