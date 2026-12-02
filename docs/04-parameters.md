# 04 · Parameters

Every user-reachable value is an `AudioProcessorValueTreeState` parameter with a
version-1 `ParameterID`. All 111 are automatable. There are no hidden
message-thread-only controls; structural state (which plug-in is in which slot,
and its own state) lives in the chain `ValueTree`, because it is not a scalar.

## Counts

| Family | Count |
|---|---|
| Global | 15 |
| Chain slots | 4 × 2 = 8 |
| Lanes | 8 × 11 = 88 |
| **Total** | **111** |

## Global

| ID | Name | Type | Range | Default | Unit |
|---|---|---|---|---|---|
| `g_amount` | Amount | float | 0…100 | 50 | % |
| `g_rate` | Global Rate | float, skewed at 1.0 | 0.25…4.0 | 1.0 | x |
| `g_smooth` | Global Smooth | float | 0…250 | 20 | ms |
| `g_seed` | Seed | int | 0…9999 | 1 | — |
| `g_input` | Input | float | −24…+24 | 0 | dB |
| `g_output` | Output | float | −24…+24 | 0 | dB |
| `g_bypass` | Bypass | bool | 0/1 | 0 | — |
| `g_tempo_sync` | Tempo Sync | bool | 0/1 | 1 | — |
| `g_bpm` | BPM | float | 20…300 | 120 | BPM |
| `g_gen_preset` | Generator | choice | Chaos, Neuro, Reflector, S & H | Chaos | — |
| `g_trig_generate` | Generate | bool trigger | 0/1 | 0 | — |
| `g_trig_randomise` | Randomise | bool trigger | 0/1 | 0 | — |
| `g_trig_mutate` | Mutate | bool trigger | 0/1 | 0 | — |
| `g_trig_prism` | Prism | bool trigger | 0/1 | 0 | — |
| `g_trig_route` | Scatter | bool trigger | 0/1 | 0 | — |

Trigger parameters fire on a rising edge from the audio thread. The request is
posted to the message thread with `AsyncUpdater`, so host automation can drive
the same actions as the UI buttons.

## Chain slots

For `n = 1…4`:

| ID template | Name | Type | Range | Default | Unit |
|---|---|---|---|---|---|
| `s{n}_enabled` | Slot n On | bool | 0/1 | 1 | — |
| `s{n}_gain` | Slot n Gain | float | −24…+24 | 0 | dB |

## Lanes

For `n = 1…8`:

| ID template | Name | Type | Range | Default | Unit |
|---|---|---|---|---|---|
| `l{n}_enabled` | Lane On n | bool | 0/1 | lanes 1–2 on | — |
| `l{n}_gen` | Generator n | choice | Chaos, Neuro, Reflector, S & H, Drift, Fractal | Chaos | — |
| `l{n}_rate` | Rate n | choice | 16 tempo divisions | 1/16 | — |
| `l{n}_depth` | Depth n | float | −100…+100 | 40 | % |
| `l{n}_base` | Base n | float | 0…1 | 0.5 | — |
| `l{n}_phase` | Phase n | float | 0…1 | 0 | — |
| `l{n}_polarity` | Polarity n | choice | Unipolar, Invert, Bipolar | Unipolar | — |
| `l{n}_smooth` | Smooth n | float | 0…250 | 20 | ms |
| `l{n}_seed` | Seed n | int | 0…9999 | 137·(n−1)+11 | — |
| `l{n}_slot` | Dest Slot n | int | 0…3 | 0 | — |
| `l{n}_param` | Dest Param n | int | −1…2047 | −1 (unmapped) | — |

### Rate divisions

`1/4`, `1/8`, `1/16`, `1/32`, `1/4.`, `1/8.`, `1/16.`, `1/4T`, `1/8T`, `1/16T`,
`1/2`, `1/1`, `2 Bar`, `4 Bar`, `8 Bar`, `16 Bar`.

## Display conventions

- The UI draws base as a two-decimal value, depth as an integer percentage, and
  smoothing as milliseconds.
- Destination text is resolved through the hosted plug-in's own
  `getText(value, …)`, so the lane shows the plug-in's units rather than a
  generic 0–1 number.
- Input and output gains are in dB; the audio path converts them to linear
  amplitude.

## Automation notes

- Automating `l{n}_gen` or `l{n}_seed` regenerates that lane's LUT. The audio
  thread detects the change and posts the render to the message thread.
- Automating `l{n}_slot` or `l{n}_param` re-routes the lane. Capture the base
  manually if the parameter's current value is not the desired anchor.
- Automating the trigger booleans gives a repeatable way to ask for a fresh
  motion from the DAW.
- The machine-readable manifest lives in `design/parameters.yaml`. Lane and slot
  entries in that file are templates for `n = 1…8` and `n = 1…4`.
