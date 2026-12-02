# 02 · Modulation engine

## Lanes

There are eight independent lanes. Each lane has:

| Control | Range | Meaning |
|---|---|---|
| On | bool | Enables the lane |
| Generator | Chaos / Neuro / Reflector / S & H / Drift / Fractal | Curve family |
| Rate | 16 divisions | Musical length of one LUT cycle |
| Depth | −100…+100 % | How far the curve throws from the base |
| Base | 0…1 | Anchor value in the destination parameter |
| Phase | 0…1 | Offset around the cycle |
| Polarity | Unipolar / Invert / Bipolar | Value shaping |
| Smooth | 0…250 ms | One-pole smoothing |
| Seed | 0…9999 | Deterministic curve identity |
| Dest Slot | 0…3 | Hosted chain slot |
| Dest Param | −1…2047 | Hosted parameter index, −1 = unmapped |

## LUT bank

Each lane owns a 4096-point float LUT. Generating a curve is a few hundred
microseconds on the message thread. The audio thread never renders a curve.

Three buffers per lane are used:

- `active` is the buffer the message thread most recently published.
- `ack` is the buffer the audio thread recorded at the start of the current block.
- `renderNow` writes a buffer that is neither `active` nor `ack`.

This means the message thread can publish at any time without waiting, and the
audio thread can never read a buffer being written. At the top of `processBlock`
the engine calls `bank.acknowledge()` before taking any LUT pointers.

## Generators

All generators are pure functions of `(type, seed, lane)` and output `0…1`.

### Chaos

Four octaves of periodic smooth value noise, with amplitudes `1, 0.55, 0.30, 0.17`
and a slow sine bed (18 %). The periodic lattice wraps seamlessly, so the LUT
loops without a click.

### Neuro

The cycle is split into 10–18 chunks. Each chunk chooses one of six shapes:
ramp, hold, stutter, drop, staircase or sine fold. A hard transient is added to
the head of each chunk and a small sub-chunk grit layer sits underneath. This is
the gnarly, grid-friendly generator.

### Reflector

Chaos with a lane-parity mirror. Even lanes use the curve; odd lanes use
`1 − curve`. The stamp pairs seeds across lanes so the pair folds exactly:
lane 1 and 2 share a seed, lane 3 and 4 share the next, and so on.

### Sample & Hold

A stepped random staircase. The number of steps is `16 + (seed mod 49)`, so each
lane gets its own polyrhythm. Smoothing turns the steps into slopes when needed.

### Drift

Six octaves of low-frequency periodic noise with a pink amplitude profile
(`1, 0.70, 0.49, …`). The result is slow, evolving movement for pads, drones and
textural design.

### Fractal

Eight additive sine partials with random integer frequencies (1–7) and random
phases, weighted by `1/f`. The integer frequencies keep the cycle periodic.

## Timing

`beatsPerCycle(division)` converts the rate choice to musical beats:

| Choice | Beats | Choice | Beats |
|---|---|---|---|
| 1/4 | 1 | 1/4T | 2/3 |
| 1/8 | 0.5 | 1/8T | 1/3 |
| 1/16 | 0.25 | 1/16T | 1/6 |
| 1/32 | 0.125 | 1/2 | 2 |
| 1/4. | 1.5 | 1/1 | 4 |
| 1/8. | 0.75 | 2 Bar … 16 Bar | 8 … 64 |
| 1/16. | 0.375 | | |

The effective length is `beatsPerCycle / globalRate`.

When the host transport is valid and playing:

```text
phase = ppq / effectiveBeats + lanePhase
```

This locks the lane to the host clock. When the transport is stopped, or
**SYNC** is off, the lane free-runs from the last phase at the current BPM. The
free-run accumulator is kept in sync while the transport plays, so stopping does
not jump the curve.

## Value shaping

For lane value `v` in `0…1`:

| Polarity | Shaped value |
|---|---|
| Unipolar | `v` |
| Invert | `−v` |
| Bipolar | `2v − 1` |

The destination target is:

```text
target = clamp(base + depth * amount * shaped, 0, 1)
```

where `depth` is the lane depth in `−1…1`, `amount` is the global amount in
`0…1`, and `base` is the captured anchor. A negative depth throws downward. A
bipolar curve moves both sides of the base.

## Smoothing

Smoothing is a one-pole filter applied to the raw lane value at block rate:

```text
coeff = 1 − exp(−blockSeconds / smoothSeconds)
smoothed += coeff * (raw − smoothed)
```

The lane smooth and the global smooth are combined with `max`, so turning up
either control slows the lane. `Smooth = 0` gives the raw sample-and-hold edge;
large values give slow, pad-like movement.

## Destinations

Modulation is applied **before** the hosted chain processes the block. For each
lane with a valid destination:

1. Resolve the hosted `AudioProcessorParameter`.
2. Compute the target from base, depth and shaped value.
3. Group lanes that share a destination; their offsets sum, and the first lane's
   base wins.
4. Call `setValue(target)` only when the value changed by more than `1e-4`.

`setValue` is the non-notifying JUCE parameter path. The VST3 wrapper queues the
change into its cached parameter set and applies it at the start of the hosted
plug-in's next `processBlock`. This is real-time safe and means modulation is
block-rate, which is exactly the granularity a VST3 parameter can accept.

## Regeneration

LUTs regenerate when:

- The editor changes a lane's generator or seed (lane strip timer).
- The audio thread notices a generator or seed parameter changed (host
  automation) and posts an `AsyncUpdater` request.
- **Stamp** buttons set every lane's generator, seed, depth, phase, polarity and
  smoothing, then regenerate.
- **Randomise**, **Mutate**, **Prism** and **Scatter** modify parameters and
  regenerate.

The audio thread never allocates. The message thread's render path is a handful
of 4096-point writes per lane.

## Determinism

`seed + generator + lane` fully determine the LUT. Randomise advances the global
seed first, so a randomise pass is reproducible from the saved state. Mutate
keeps the existing curves and nudges seeds, phase, depth and smoothing.
