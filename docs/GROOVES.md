# POCKET: groove presets (Phase 6.0) and humanization (Phases 6.1–6.2)

The groove is a layer applied when the schedule is built. The stored pattern never changes. These presets are original, tunable designs named after styles; they are not measurements of any artist's playing. The source of truth is `G_RULE`, `G_SWING` and `STEP_PLACE` in `pocket.cpp`; the tables below are generated from them.

## How a hit is moved

Terms:
- **Role:** the lane's role from the ROLES page (v1.1; CONTROL_REFERENCE.md, ROLES). The defaults are the lane labels: KICK, SNARE, CL HAT, OP HAT, PERC 1-2, and DRUM 7-8 (texture). Roles never depend on which sample a key plays. Each role uses one of the six tables below: tom and percussion PERC's, ride the closed hat's, crash the open hat's, texture and unassigned the neutral (generic) table.
- **Place:** the step's position in its bar (1-based steps): beat 1 (1), beat 3 (9), backbeats (5, 13), eighth offbeats in two sets, A (3, 11) and B (7, 15), "e" sixteenths (2, 6, 10, 14) and "a" sixteenths (4, 8, 12, 16). Every bar follows the same rules.
- **Intensity `I`:** 0 to 100 % in 5 % steps. Every groove amount below is scaled by `I`, rounded with an integer multiply (no division).

Rules:
1. **Bypass.** With STRAIGHT, or with `I` = 0 %, the schedule is built exactly as before Phase 6.0: manual swing, offset, microtiming and velocity, unchanged and unclamped.
2. **Swing.** Each preset has a swing in pulses at 100 %, scaled by `I`. A lane's odd steps (the "e" and "a" sixteenths) are delayed by the larger of the lane's own swing and the preset's, never by the two added. At 96 PPQN, one pulse is 1/48 of an eighth note: 2, 3, 4, 5, 6 and 1 pulses give 54.2, 56.3, 58.3, 60.4, 62.5 and 52.1 %. The 62 % target is reached as 62.5 %, the nearest step, which the page shows as 63 %.
3. **Timing.** v = swing + microtiming + (the table's pulses × `I`). v is held to −20 … +27 pulses, which keeps a lane to at most two hits on one pulse, as before. The lane offset is then added and the total held to −36 … +48 pulses, the range manual timing already had.
4. **Velocity.** stored velocity × (100 + (table % − 100) × `I`) / 100, held to 1 … 127.
5. **Hits.** Nothing is added or removed. Mute and solo filter lanes as before. They change a hit's time only through rule 8: a lane that does not sound never anchors a step.
6. **Generic lanes.** DRUM 7-8 get the preset's swing only; their tables are neutral.
7. **Choosing a preset.** Moving off STRAIGHT while the intensity is 0 % sets it to 100 %.
8. **Shared steps.** Drums that share a step move together, as a drummer's hands do.
   - **The anchor** of a step is its sounding snare, otherwise its sounding kick, by the lanes' roles (the lowest-numbered lane when several share the role). A lane that is muted, soloed out or has no key never anchors, and neither does a step with a probability below 100 %. With one snare and one kick lane, the choice never depends on the other lanes.
   - **Every other drum on the step is a follower.** Only its table offset (the role × place part of v) changes: it is held within 1 pulse of the anchor's, on the side the table puts it. A gap already within a pulse is kept exactly. Its swing, microtiming and lane offset are its own, untouched.
   - **Unchanged:** the anchor, every hit on a step with no anchor (hats between the snare and kick keep their character), every velocity, and STRAIGHT.
   - **The largest gap between drums sharing a step** (pulses at 100 %, no humanization or manual timing; before → now): BASEMENT 5 → 1, DETROIT 11 → 1, QUEENS 2 → 1, DUSTY 6 → 1, DRUNK 17 → 1, LIVE 2 → 1. At 40 %, DETROIT was 4 (28 ms at 90 BPM, heard as a flam).

Each cell below reads *pulses / velocity %* at 100 % intensity (+ is later; 1 pulse is 6.9 ms at 90 BPM).

### BASEMENT: swing 2 pulses at 100 % (54.2 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +0 / 112 | +0 / 108 | +1 / 100 | +1 / 104 | +1 / 104 | +2 / 96 | +2 / 96 |
| SNARE | +3 / 100 | +3 / 100 | +5 / 110 | +3 / 82 | +3 / 82 | +4 / 76 | +4 / 76 |
| CL HAT | +1 / 104 | +1 / 100 | +2 / 96 | +3 / 90 | +4 / 86 | +4 / 76 | +5 / 72 |
| OP HAT | +1 / 100 | +1 / 100 | +2 / 96 | +3 / 94 | +3 / 92 | +4 / 86 | +4 / 86 |
| PERC 1-2 | +1 / 100 | +1 / 100 | +2 / 100 | +2 / 96 | +2 / 96 | +3 / 90 | +3 / 90 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

### DETROIT: swing 4 pulses at 100 % (58.3 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +0 / 110 | -2 / 104 | +0 / 100 | -3 / 100 | +2 / 96 | -5 / 92 | +6 / 104 |
| SNARE | +6 / 100 | +6 / 100 | +8 / 112 | +5 / 80 | +7 / 84 | +6 / 72 | +4 / 78 |
| CL HAT | -2 / 100 | -1 / 96 | -2 / 92 | +5 / 112 | +2 / 80 | +3 / 70 | -1 / 96 |
| OP HAT | -1 / 100 | -1 / 100 | +0 / 96 | +4 / 108 | +2 / 90 | +2 / 84 | +0 / 94 |
| PERC 1-2 | +2 / 100 | +1 / 96 | +3 / 104 | -2 / 92 | +4 / 100 | +3 / 86 | -3 / 92 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

### QUEENS: swing 3 pulses at 100 % (56.3 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +0 / 116 | +0 / 112 | +0 / 104 | +0 / 108 | +1 / 104 | +1 / 98 | +1 / 100 |
| SNARE | +2 / 104 | +2 / 104 | +2 / 114 | +2 / 86 | +2 / 86 | +2 / 80 | +2 / 80 |
| CL HAT | +0 / 108 | +0 / 104 | +1 / 100 | +1 / 96 | +1 / 96 | +2 / 84 | +2 / 84 |
| OP HAT | +0 / 104 | +0 / 104 | +1 / 100 | +1 / 100 | +1 / 100 | +2 / 92 | +2 / 92 |
| PERC 1-2 | +0 / 104 | +0 / 104 | +1 / 104 | +1 / 98 | +1 / 98 | +1 / 92 | +1 / 92 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

### DUSTY: swing 5 pulses at 100 % (60.4 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +2 / 100 | +2 / 98 | +3 / 94 | +3 / 96 | +3 / 96 | +4 / 90 | +4 / 90 |
| SNARE | +5 / 94 | +5 / 94 | +6 / 100 | +5 / 80 | +5 / 80 | +5 / 74 | +5 / 74 |
| CL HAT | +3 / 92 | +3 / 90 | +4 / 88 | +5 / 86 | +6 / 82 | +6 / 76 | +7 / 72 |
| OP HAT | +3 / 92 | +3 / 92 | +4 / 90 | +4 / 90 | +5 / 88 | +5 / 84 | +5 / 84 |
| PERC 1-2 | +3 / 94 | +3 / 94 | +4 / 92 | +4 / 90 | +4 / 90 | +5 / 86 | +5 / 86 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

### DRUNK: swing 6 pulses at 100 % (62.5 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +0 / 118 | -6 / 96 | +3 / 104 | -4 / 90 | +7 / 112 | -8 / 84 | +8 / 108 |
| SNARE | +9 / 96 | +6 / 104 | +10 / 116 | -3 / 72 | +8 / 88 | +5 / 64 | -4 / 84 |
| CL HAT | -4 / 116 | +5 / 80 | -3 / 104 | +8 / 92 | -2 / 72 | +9 / 64 | -6 / 100 |
| OP HAT | -3 / 110 | +4 / 86 | -2 / 100 | +6 / 96 | -1 / 80 | +7 / 74 | -4 / 96 |
| PERC 1-2 | +4 / 100 | -5 / 88 | +6 / 110 | -3 / 84 | +5 / 104 | -6 / 76 | +7 / 96 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

### LIVE: swing 1 pulses at 100 % (52.1 %)

| Role | beat 1 | beat 3 | backbeat (5, 13) | off A (3, 11) | off B (7, 15) | e (2, 6, 10, 14) | a (4, 8, 12, 16) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| KICK | +0 / 110 | +1 / 104 | +1 / 100 | +1 / 102 | +0 / 100 | +2 / 94 | +1 / 96 |
| SNARE | +1 / 96 | +1 / 96 | +2 / 110 | +1 / 78 | +2 / 80 | +2 / 70 | +1 / 72 |
| CL HAT | +0 / 108 | +0 / 104 | +1 / 98 | +2 / 94 | +1 / 92 | +2 / 82 | +1 / 84 |
| OP HAT | +0 / 104 | +0 / 102 | +1 / 98 | +2 / 96 | +1 / 94 | +2 / 88 | +1 / 88 |
| PERC 1-2 | +0 / 102 | +1 / 100 | +1 / 100 | +1 / 96 | +1 / 96 | +2 / 90 | +1 / 90 |
| DRUM 7-8 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 | +0 / 100 |

## Humanization (Phases 6.1–6.2)

A second layer of the schedule build, over the manual timing and the groove. The stored pattern never changes and no hit is added or removed. The source of truth is `hum_make`, `hum_hash`, `hum_tri`, `hum_dt`, `hum_dv` and `hit_time` / `hit_vel` in `pocket.cpp`.

Controls (groove page): white turn sets **timing** 0–100 %, orange turn sets **velocity** 0–100 % (5 % a detent), orange click toggles **FIXED** / **LIVE**. Both amounts start at 0 % and FIXED.

### The draw

Each hit has two draws of its own, one for timing and one for velocity:

```
x    = mix32(mix32(seed ^ mix32(cycle + 0x9e3779b9)) ^ (lane << 8 | step << 1 | kind))   kind 0: timing, 1: velocity; step 0–63 (bar × 16 + step)
mix32(x): x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16
d    = (x & 0xffff) + (x >> 16) − 65535                          a triangular value, −65535 … +65535, most often near 0
draw = sign(d) × round(|d| × M / 2^24)                            M: the limit in 1/256 units
```

A draw depends only on the seed, the cycle, the lane and the step. It never depends on other hits, mute, solo, the page or the length.

### Timing

- Limit at 100 %: **±6 pulses** (a quarter of a sixteenth; 42 ms at 90 BPM). M = 6 × 256 × amount %, so the spread grows smoothly and each draw is rounded to whole pulses.
- The largest draw at each amount (shown on the page as "UP TO n PULSES"):

| Amount | 0 % | 10 % | 20 % | 30 % | 40 % | 50 % | 60 % | 70 % | 80 % | 90 % | 100 % |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pulses | 0 | 1 | 1 | 2 | 2 | 3 | 4 | 4 | 5 | 5 | 6 |

- The draw is added to the step-varying part: v = swing (the larger of the lane's and the preset's) + microtiming + groove + draw. v is held to −20 … +27 pulses, the offset is added and the total held to −36 … +48: the groove's limits (rule 3 above), so the scheduler's envelope and capacity are unchanged. Clamping can only shorten a draw.

### Velocity

- Limit at 100 %: **±15 % of the hit's velocity after the groove** (±15 at 100, ±19 at 127, ±4 at a ghost note of 30). M = velocity × 15 % × amount %.
- The result is held to 1 … 127.
- The page shows the limit as "UP TO n%" (15 % × amount, rounded half up: 2 % at 10 %, 5 % at 30 %, 8 % at 50 %, 15 % at 100 %).

### Rules

1. **Bypass.** Timing 0 % and velocity 0 % is no humanization: the schedule is Phase 6.0's exactly, with any preset, mode or seed.
2. **Independence.** Timing and velocity are separate draws. Timing alone leaves every velocity, and velocity alone leaves every time.
   - **Shared steps.** A follower (groove rule 8) takes its anchor's timing draw instead of its own, so the hits on one step move together. Its velocity draw stays its own. At 100 % in STRAIGHT, 47 % of the hits sharing a step used to land 3 or more pulses apart; now none is apart. Hits with no anchor keep their own draws.
3. **With or without a groove.** Humanization works with STRAIGHT and at 0 % intensity. It applies to all eight lanes, DRUM 7–8 included.
4. **FIXED** (default). Every pass uses the draws of cycle 0, so the variation repeats exactly each loop, after a restart, a tape switch or a power cycle (the seed is kept with the tape). The page, the length and edits of other lanes' steps never change a hit's variation. Mute and solo change it only through the shared step (rule 8): lanes recorded in separate soloed passes line up as the whole pattern does wherever they share no step with a sounding snare or kick. Elsewhere a soloed follower takes its own draw and table offset, so its hits on those steps can differ from the whole pattern by the groove's gap and the draw. A snare soloed on its own, or the snare and kick soloed together, lines up exactly.
5. **LIVE.** Pass n of a run uses the draws of cycle n. A new cycle starts only at the loop's end: the frame function builds the next cycle's schedule ahead, outside every real-time callback, and `tick` takes it with one pointer swap when the pattern wraps. Whenever POCKET is stopped, the cycle returns to 0. A run started from a stop therefore repeats the same sequence, and LIVE's first pass equals FIXED. If the next cycle is not ready at the loop's end (for example right after an edit), the current cycle plays once more and the log counts it as "repeated". An edit or a control change mid-cycle keeps the cycle being played.
6. **Loop boundary (LIVE).** In cycles after the first, a hit stays on the side of each bar line around its step where its cycle-0 (FIXED) time is, and is held at the line if a draw would cross it. Every cycle's schedule therefore agrees on which hits play early in the last bar's tail and which play late in bar 1's head, at every length. No hit is played twice or dropped at a swap. FIXED needs no such rule: its schedule never changes, so the existing early and late windows handle any crossing.
7. **Seed.** A tape has no seed until an amount is first set above 0 %. The seed is then made from the frame time and counters. It stays with the tape from then on, also at 0 %, so turning the amounts up again brings back the same variation. A copied tape keeps the original's seed. There is no control to choose a new seed.

### Storage (format 2, per tape)

| Byte | Contents |
| --- | --- |
| 18 | timing amount 0–100 |
| 19 | velocity amount 0–100 |
| 20 | 0 FIXED, 1 LIVE |
| 21 | 0 |
| 22–25 | seed (little endian; must not be 0 when an amount is above 0) |
| 26–47 | 0 |

Files from Phases 5.1–6.0 have zeros there and load with no humanization.
