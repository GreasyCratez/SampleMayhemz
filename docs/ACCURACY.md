# Accuracy against the reference idea (a hardware touch-pad sampler) and the member's wish

Probe = `tests/probe.cpp` (`python tools/run_probe.py`). "left out" rows are honest gaps.

| Control / behaviour | Original | Ours | Measured | Verdict |
|---|---|---|---|---|
| Sample pads in banks | up to 16 pads | 8 slots on pads 1-8, cues on 9-16 | probe play | differs |
| One-shot, loop, gate | yes | yes; Loop pad hit again stops | probe play | match |
| Song mode | yes | none | - | left out |
| Hot cues | 12 | 8 per slot (eighths or hits) | probe play | differs |
| Reverse, start/end, tune | yes | yes, per slot | probe play | match |
| Normalise | yes | loudness evened at load | probe programs | near |
| Sampling from input | yes | none (instrument loads WAV) | - | left out |
| Touch pad X/Y effects | many programs, groups with faders | two effects at once, 21 kinds | probe clicks | differs |
| Touch hold | yes | HOLD | probe idle | near |
| Pad motion, backwards | up to 12 s | up to 8 bars, forward, back, swing | probe state | near |
| Release echo | tempo echo | TAIL | probe idle | near |
| Loopers, slicers, grain shifter, stutter, vinyl break, decimator | yes | Stutter, Slice Repeat, Grain Shift, Tape Stop, Crush and more | probe clicks | near |
| Tempo sync | yes | follows MPC tempo and song position | probe time: loop within 0.1 %, drift 0.02 ms in 5 min | near |
| Blend / morph between samples | none | six modes (member's wish) | probe blend: corner = sample, Fade within 1.5 dB | differs (added) |
| Scratch | none | position scratch from the finger | probe scratch | differs (added) |
| Ageing | none | AGE knob, Vinyl and Cassette Age | probe idle, clicks | differs (added) |
| Vocode level across the pad | - | halfway between A and B it is about 8 dB quieter than the corners | probe blend: -27.2 dB against -19.3 | differs (nature of vocoding) |
