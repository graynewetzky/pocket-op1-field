# POCKET: architecture (as built in Phase 7.4)

POCKET is a card-based pack in `examples/pocket/`: `pocket.cpp`, `recipe.json` and the generated `pocket_card.s`. It patches no firmware and changes nothing in the base, the loader, FUNERAL or VELOCITY. Every API it calls is documented in `docs/level-5.md`, `docs/base.md` (files) and `docs/level-7.md` (keeps), and declared in `module/build_r6e_card.h`: the note, mask, page, paint and log calls, `op1f_read`, `op1f_write`, `op1f_value_get` and `op1f_value_set`. Evidence for each API: FEASIBILITY.md.

## Card

Level 7. One `sequencer` ask named `pocket` (`synth_only: false`, `all_midi: false`) with `pocket_tick`, `pocket_key`, `pocket_run` and `pocket_shown`; a frame function `pocket_frame` and an input function `pocket_input`. The page is the base's blank stand-in page (`op1f_page_stand_in(card, 0, 0)`), painted by the frame function. One folder, `pocket`, and one `keeps` ask, `pocket`, with the member `pocket_bank` in tapes and the `changed` callback `pocket_kept` (Phase 5.1; persistence below).

On the synth (`host == 0`) POCKET returns every key to the instrument, ignores ticks and its page only says it plays the drum.

## Data (all static, about 30 KB zeroed RAM)

| Item | Contents |
| --- | --- |
| `Lane` × 8 | learned note + 1 and key + 1 (0: none), swing 0–12 pulses, offset −24…+24, mute, solo, 64 × `Step` (bar × 16 + step) |
| `Step` | on, velocity 1–127, microtiming −12…+12 pulses, `cut` 0–20 (Phase 7.1: the probability is 100 − 5 × `cut` %; 0 = always) |
| `Sched` × 2 | hit count, the LIVE cycle it holds, `first[1609]` (index of each slot, t + 36), up to 512 hits `{note, velocity, bar, lane, step, prob}` (6 bytes); `live_sched` is the one `tick` reads, `next_sched` (LIVE) the next cycle's, taken by `tick` at the loop's end |
| length, edited bar | `bars` 1–4 and the edited bar, the frame function's; published as `bars_want` and `sel_bar_pub` |
| owner[128], 16 voices | who sounds each note (none, live, pattern); each pattern note's end pulse |
| clipboard, undo copy | 512 `Step` each (4 bytes a step, 2 KB each), in memory only (Phase 7.4); `ed`: scope, target, action, confirmation, where each came from |
| request queue (32) | step toggles and learned keys from `key` to the frame function |

## Who does what

| Function | Thread | Does | Never |
| --- | --- | --- | --- |
| `pocket_key` | key, audio or MIDI | On the POCKET page (drum, keyboard): keys 0–15 queue a toggle of the selected lane; while learning the first key queues an assignment and sounds as a preview, and every other key is silent until it is released; keys 16–23 are taken and do nothing. Off the page or from MIDI: plays the key itself (owner rule). Every key 0–23 is consumed, so the instrument never plays one directly | Touch the pattern, log, loop beyond a few words |
| `pocket_input` | key | Knob detents into counters; dark blue click starts or leaves learning; T2 play (restart); T3 stop and end every pattern note now. A plain tan click is counted (`click_step`; Phase 5.2); white and orange clicks are taken and do nothing. On the groove page: its turns and the orange click into counters (Phase 6.2) | Edit the pattern |
| `pocket_tick` | sequencer | Plays the published schedule from the base's `count`; at the loop's end takes `next_sched` if there is one (LIVE) | Build schedules, log |
| `pocket_run` | key, MIDI, startup | Stops, forgets every held key, note and learn; the base ends the notes left | Call helpers |
| `pocket_frame` | display | Applies the queue and the knob counters to the pattern, rebuilds and publishes the schedule, publishes the selected lane, paints, logs | Run long |

Only the frame function writes the pattern, so the pattern needs no lock. Shared words change inside `op1f_mask` sections that copy a few words and call nothing.

## Schedule

Built by the frame function whenever the pattern changes:

1. For every active step of a lane with a key: `t = step × 24 + (odd step ? swing : 0) + lane offset + micro`. If `t < 0`, add 384 and mark the hit **EARLY**; if `t ≥ 384`, subtract 384 and mark it **LATE**.
2. Two hits of one note on one pulse become one: the higher velocity; on a tie the lower lane.
3. A stable counting sort by pulse. Within a pulse the order is lane order.
4. Written into the buffer `tick` is not using, then published by one pointer write inside `op1f_mask`. `tick` copies a pulse's hits (at most 16, plus the EARLY list at a start) inside its own mask, so it never sees a half-built schedule.

## Playback (`tick`)

- **Position.** From the base's `count`, never the firmware `pulse`. A count that moved by 2 to 24 plays the skipped pulses late, in order (counted as late pulses). A count that moved further, or went back, starts the bar again (counted as restarts). A tape start's `jumped` is ignored in Phase 1; there is no tape sync.
- **Each pulse.** First the pattern notes whose end is this pulse get their note-off; then, at a start, the EARLY hits (start compensation); then the pulse's hits.
- **A hit.** Skipped and counted if the note is held by hand. If the pattern already struck the note on this pulse, merged and counted. If it still sounds from an earlier pulse, its note-off is sent first, then the new note-on (a retrigger). Otherwise a note-on, ending `GATE` (23) pulses later.
- **Loop boundary.** EARLY hits (pulled before the bar's start) play in the bar's tail for the next bar, and once more on pulse 0 when playback starts, so the first downbeat is not lost. LATE hits (pushed past the bar's end) play early in the next bar and are skipped in the first bar after a start. In every later bar each hit plays exactly once.
- **Stop.** T3 ends every pattern note from the input function at once; the next tick finds nothing. T2 while playing ends the pattern's notes and starts the bar again. `run(STOP)` (sequencer off, another sequencer, instrument switch) forgets everything; the base ends what is left.
- **Edits while playing.** The new schedule is used from the next pulse. A hit moved across the playhead may be missed, or heard twice, in the bar being played; the next bar is exact. Notes already sounding keep their end pulse.

## Controls

| Control | Action |
| --- | --- |
| Dark blue turn | Lane 1 to 8 (KICK, SNARE, CL HAT, OP HAT, PERC 1, PERC 2, DRUM 7, DRUM 8); the shown bank follows |
| Tan turn | Step 1–16 |
| Tan click | Toggle the selected step of the selected lane in the edited bar, silently, exactly as its step key does (on: velocity 100, microtiming 0). The frame function applies it after the frame's turns, so a turn then a click hits the step the turn reached (Phase 5.2) |
| White turn | Selected step's microtiming, 1 pulse a detent, −12…+12 |
| Orange turn | Selected step's velocity, 1 a detent, 1–127 |
| Shift + white turn | Selected lane's swing, 1 pulse a detent, 0–12 (50–75 %) |
| Shift + orange turn | Selected lane's offset, 1 pulse a detent, −24…+24 |
| Keys 1–16 (leftmost, black keys included) | Toggle that step of the selected lane, silently; the toggled step becomes the selected one. A step turned on starts at velocity 100, microtiming 0 |
| Keys 17–24 | Nothing (while the page is up) |
| Dark blue click | Learn: the next key becomes the selected lane's drum key. While waiting, the dark blue knob still changes which lane. Click again to leave |
| T2 / T3 | Play from bar 1's start / stop (T3 also disarms; in a tape session T2 is ignored and T3 ends POCKET's part) |
| Shift + T2 | Arm or disarm the next tape start (Phase 4; nothing during a session) |
| Shift + dark blue turn | Pattern length, 1 to 4 bars (Phase 3) |
| Shift + tan turn | The bar the step keys and knobs edit, within the length (Phase 3) |
| Shift + dark blue click | Toggle the selected lane's mute (Phase 2.1) |
| Shift + tan click | Toggle the selected lane's solo (Phase 2.1) |
| White click | Open or close the EDIT page (Phase 7.4; it was unused). There: dark blue turn the scope, tan turn the target (bar or lane), white turn the action, orange click run or confirm; every other click and the orange and shifted turns are taken and ignored; keys play the drum; T2, T3, Shift + T2 unchanged. The groove, STEP FX and EDIT pages are opened from the grid only: none opens over another |
| Shift + orange click | Open or close the STEP FX page (Phase 7.1). There: dark blue turn the lane, tan turn the step, Shift + tan turn the bar (the grid's own selection), white turn the selected step's probability (5 % a detent; an off step has none), orange unused (ratchets are deferred); every click and other turn is taken and ignored; keys play the drum; T2, T3, Shift + T2 unchanged. The groove page and this page cannot be open together |
| Shift + white click | Open or close the groove page (Phase 6.0). There: dark blue turn the preset, tan turn the intensity, white turn the timing humanization, orange turn the velocity humanization (5 % a detent each; Phase 6.2), orange click FIXED / LIVE; other knob gestures taken and ignored; keys play the drum live; T2, T3, Shift + T2 unchanged |
| Octave keys (keys 36, 37; plain or Shift) | Nothing on the POCKET page (taken, with their ups); untouched on every other page |

Microtiming and velocity turns on a step that is off change nothing and show "STEP n IS OFF". A pulse is 1/96 of a beat: 6.9 ms at 90 BPM.

## The octave (Phase 1.3)

The stock drum engine applies the unit's octave to every note, POCKET's too, and no documented API sets or reads it (FEASIBILITY.md, "Phase 1.1"). POCKET therefore only locks: on the POCKET page, on the drum, the input function takes the octave keys (36 and 37, plain or with Shift, with their ups) so the octave cannot move there; on every other page and instrument it returns 0 and the unit's keys work as usual. POCKET keeps no octave state beyond which of the two keys it took, shows nothing about the octave and never changes a learned note. An octave change made elsewhere changes the sounds and is neither warned of nor compensated.

## Eight lanes and banks (Phase 2)

The schedule, the queue and the knob handling treat the lane as an index, so eight lanes are the same code with larger constants (FEASIBILITY.md is unchanged; STATUS.md holds the capacity and cost review). The page shows four lanes: bank 1 (lanes 1 to 4) when the selected lane is below 4, else bank 2 (5 to 8). There is no separate bank state: the bank is the selected lane's. All eight lanes are scheduled and played regardless of the bank shown. The header carries LANES 1-4 or LANES 5-8; the footer carries "LANE n OF 8".

## Mute and solo (Phase 2.1)

Each `Lane` has `mute` and `solo` flags. The input function counts shifted dark blue and tan clicks (`click_mute`, `click_solo`); the frame function toggles the selected lane's flag by the parity of the new clicks. The schedule build skips a lane unless `lane_plays` holds: not muted, and no solo anywhere or this lane soloed. Because filtering happens before hits are merged, a silent lane never absorbs a same-key hit of a playing lane. The new schedule is published like any edit, so the transport is untouched; notes already sounding end at their own end pulse. The flags are not part of the pattern and are cleared by nothing but toggling. The page shows M and S boxes, dims silent lanes and shows SOLO in the header.

## Bars (Phase 3)

The schedule holds every active step of all four bars, at t = global step × 24 + swing (odd) + offset + micro (−36 ≤ t < 1572), sorted by t with a stable counting sort in two passes and tagged with its bar. It never depends on the length; hits are not merged when it is built.

Tick keeps the bar b and the pulse q in it. At each pulse it takes, from the slot of t = b × 384 + q, the hits of bar b, of bar b − 1 (pushed across the bar line) and of bar b + 1 (pulled early) unless b is the last bar. At q = 348 (no hit can be pulled earlier than 36 pulses) it reads the length the frame function asks for and decides whether b is the last bar. If so, it also plays bar 1's EARLY hits (t < 0) in b's tail, then goes to bar 1 and plays bar b's LATE hits in bar 1's head (not after a start). The pulse's hits are sorted by lane and merged by drum key (the louder wins; equal: the lower lane), which keeps Phase 2's ordering and merging rules. Note ends are counted in pulses played, so a note crossing a length change still ends after 23 pulses.

So a length change takes effect at the next bar line, or one later if made after pulse 348. Bars past the length are never played and never cleared.

## Tape sessions (Phase 4)

VELOCITY's hardware-proven rule, reused. `tick` keeps the last clock source. A change to `OP1F_CLOCK_TAPE` is a tape start and a change away from it is a tape stop; the first tick after `run` is neither. A tape start while armed spends the arming, sets the session and plays from bar 1, pulse 0, with the start compensation, through the existing restart path. A tape stop in a session stops POCKET (the stopped path ends every note). A `jumped` in a session restarts at bar 1; outside a session `jumped` is still ignored. The input function owns arming (Shift + T2) and T3's disarm and session end. Neither path allocates, logs or calls the base inside a mask. The frame function shows the state and logs `pocket: tape ...` when it changes.

## Persistence (Phase 5.1): a pattern for every tape

VELOCITY 10.1's per-tape design, one pattern a bank. Code: the persistence section of `pocket.cpp`; reasons and limits: STATUS.md "Phase 5.1".

**Identity.** A tape keeps `pocket_bank` = `{"id":"<8 hex>","v":1}` (level 7). The id is unconfirmed (ID WAIT) until the base says SAVED while no tape change waits, or until the id is read back from a loaded tape. A successful `op1f_value_set` confirms nothing.

**Files** in `user/pf/pocket/`, all A/B pairs written alternately and atomically, the newest valid revision winning:
- `t<id>a.bin`, `t<id>b.bin`: the tape's pattern, format 2, 1,652 bytes, little endian:

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | 4 | magic `PKP2` |
| 4 | 2 | format (2) |
| 6 | 1 | length, 1–4 bars |
| 7 | 1 | selected lane, 0–7 |
| 8 | 1 | edited bar, below the length |
| 9 | 3 | 0 |
| 12 | 4 | save revision (≥ 1) |
| 16 | 1 | groove preset 0–6 (Phase 6.0) |
| 17 | 1 | groove intensity 0–100 (0 when the preset is 0) |
| 18 | 1 | timing humanization 0–100 (Phase 6.2) |
| 19 | 1 | velocity humanization 0–100 |
| 20 | 1 | 0 FIXED, 1 LIVE |
| 21 | 1 | 0 |
| 22 | 4 | humanization seed (not 0 when byte 18 or 19 is) |
| 26 | 22 | 0 (builds before 6.0 require bytes 16–47 to be 0; 6.0 requires bytes 18–47 to be 0) |
| 48 | 8 × 8 | per lane: note + 1, key + 1 (both 0 or both set), swing 0–12, offset s8 −24…24, mute, solo, 0, 0 |
| 112 | 8 × 64 × 3 | per lane, steps bar × 16 + step: `on` byte (bit 0 on; bits 1–5 `cut` 0–20, Phase 7.1; earlier builds wrote 0 or 1 here, so a pattern without probabilities is byte for byte what they wrote), velocity 0–127 (≥ 1 when on), microtiming s8 −12…12 |
| 1648 | 4 | CRC-32 (zlib) of bytes 0–1647 |

- `tapes-a.bin`, `tapes-b.bin`: the ledger. Magic `PKL1`, format 1, count, revision, the next id; then up to 128 entries `{id, flags, aux}` (flags: confirmed, unconfirmed copy of `aux`, orphan); then a CRC-32. An id is written into the ledger before it is used anywhere.

**States** (frame function, `tape_step`; 0 means not started): NONE (no tape reported; a read-only check every 500 ms after 3 s), FLUSH (the outgoing pattern saved under its id), READ (the tape's value; NOT_NOW means try next frame), JOB (a copy: mint, write, read back, set the id), REST (the bank's files read), READY, LOCK. `pocket_kept` only appends to a 16-entry ring. More than 16 unread notices count as missed changes.

**Switch.** On LOADED or MADE:
1. Edits already queued are applied to the outgoing pattern.
2. The quiesce step: `persist_ready` off, transport stopped, restart, arming, session and learning cleared.
3. The outgoing pattern is flushed: a tape with no id but with a change gets an orphan bank.
4. Memory is emptied and the new tape's id is read.
5. A tape with no id is bound empty, with no files; an id is bound and restored; MADE with an id starts a copy job; doubt locks.
6. Entering READY drops any requests and turns that arrived meanwhile, then sets `persist_ready`.

**Saving** (READY, bound): unchanged from 5.0. The pattern is written after it has been still for 2 s (at most 10 s after the first unsaved change). Never in disk mode or a tape session; the files are re-read after disk mode. A bank unreadable for 10 s is left empty with saving off (SAVE OFF). Nothing is ever deleted.

## Groove (Phase 6.0)

A layer in `build_schedule`, never in the pattern: `hit_time` and `hit_vel` move each hit by role (lane label) and place in the bar (`STEP_PLACE`), from `G_RULE` and `G_SWING`, scaled by the intensity with an integer multiply (`g_scale`, no division). STRAIGHT or 0 % calls the old `raw_time` and stored velocity, so the bypass is exact. The lane swing and the preset swing combine by maximum. The step-varying part is held to −20…+27 pulses and the total to −36…+48, so EDGE, DECIDE, SLOTS and the list sizes are unchanged, and a lane still puts at most 2 hits on a pulse. The frame function owns `gpreset`, `gint` and the page flag (published as `groove_view` for `key` and the input function). A change rebuilds and publishes the schedule like an edit. Rules and tables: GROOVES.md. Stored in format 2's bytes 16 (preset) and 17 (intensity; 0 with STRAIGHT).

## Humanization (Phases 6.1–6.2)

The same build adds a per-hit timing draw (into the step-varying part, before the groove's clamps) and a velocity draw (± a share of the grooved velocity). Draws are a hash of the tape's seed, the cycle, the lane, the step (0–63) and the kind (`hum_hash`), shaped triangular (`hum_tri`), with integer multiplies and shifts only. Both amounts at 0 % call `groove_time` and `groove_vel`: Phase 6.0 exactly. FIXED always draws cycle 0. LIVE draws the schedule's cycle:

- `publish` drops `next_sched` first (inside a mask), then builds into the buffer `tick` is not reading and publishes it. While playing in LIVE it keeps the cycle being played; stopped or FIXED, it builds cycle 0.
- `prepare_next` (the frame function, when nothing was published that frame) builds cycle + 1 into the other buffer and hands it over as `next_sched` if `live_sched` has not changed meanwhile.
- `tick`, at the bar line where the pattern wraps, swaps `next_sched` in. Without one, it counts `cycles_same` and keeps the cycle (counted, logged as "repeated").
- Stopped in LIVE, the frame function rebuilds cycle 0 if the published one is not cycle 0.
- In cycles after 0 a hit is held on its cycle-0 side of each bar line around its step, so every cycle's schedule agrees on the early and late windows: a swap never doubles or drops a hit. Capacity is unchanged (GROOVES.md; STATUS.md "Phases 6.1–6.2").

Rules, ranges and storage: GROOVES.md, "Humanization".

## Probability (Phase 7.1)

Per step, `Step.cut` (0–20, 5 % each, 0 = 100 % = the default). Zero-initialised memory therefore means "always plays". Toggling a step on or off resets its `cut` to 0, like its velocity and microtiming. The pattern is never touched by a draw.

**Where it is decided.** In `tick`, as a hit comes due, not in the schedule: the schedule keeps every programmed step with its `{step, prob}`, so its size, capacity and early and late windows are as before, and no schedule is rebuilt per pass. `play_pulse` filters the pulse's hits before the lane sort and the drum-key merge: a step drawn out is absent, exactly like a muted lane's hit, so it never absorbs another lane's hit on a shared key. Hits with `prob` 100 skip the draw (the exact old path); `prob` 0 never sounds.

**The draw** (`prob_draw`): `x = mix32(mix32(seed ^ 0x2545f491) ^ mix32(cycle + 0x1b873593)); x = mix32(x ^ (lane << 12 | bar << 8 | step)); draw = ((x >> 16) × 100) >> 16` (0–99; `mix32` is the humanization's). The step sounds when `draw < probability`, so raising a probability only adds passes. Nothing else enters: not mute, solo, other steps, humanization or the page.

**The cycle** is `tk.cycle`: 0 at every start, restart, resync or stop (T2 again, a tape session start or a jump, a lost clock, T3), plus one at each loop end. The same sequence of decisions therefore repeats after every restart. A hit is decided in the pass its *step* belongs to: bar 1's hits pulled before the loop's start and heard in the last bar's tail use the next pass's cycle; the last bar's hits pushed past the loop's end and heard in bar 1's head use the previous pass's; at a start, the compensated early hits use cycle 0. So groove, humanization and offsets move a hit without changing its decision.

**The seed** is the tape's one seed (humanization's, byte 22–25): made the first time either is used (`ensure_seed`), kept with the tape, published to `tick` as `prob_seed` before the schedule it belongs to. FIXED or LIVE humanization does not matter to probability.

**Cost.** Per hit due with a probability below 100 %: three `mix32` (two multiplies each) and a few shifts, no division, at most 48 hits a pulse (the list size), in practice a handful. Real-time lists grow from 4 to 6 bytes a hit (stack of `play_pulse` about 400 bytes); the two schedules from 5,276 to 6,300 bytes each; zeroed RAM from 23,192 to 25,788 bytes.

**Storage.** Bits 1–5 of each step's `on` byte in format 2 (above): no new file, no new length. A pattern with no probability is identical to Phase 6.2's file; one with a probability is skipped by builds before 7.1 (their file check wants 0 or 1 there), which then use the tape's older file. `file_ok` here also requires `cut` ≤ 20, only on an on step, and a non-zero seed when any `cut` is set.

**STEP FX page** (`paint_fx`): the lane, bar and step, the step's probability (large, with a bar), the lane's 16 steps of the edited bar as columns as high as their probability, the encoders (LANE, STEP, PROBABILITY, RATCHET reserved) and a line for ratchets and flams (later). The grid marks a step whose probability is below 100 % with an orange bar on its top edge scaled to the probability, and shows "ON 75%" under the step knob. The grid footer hints "SHIFT+ORANGE: FX" where there is room.

## Pattern editing tools (Phase 7.4)

COPY, PASTE, CLEAR and one UNDO, over three scopes of the *stored* pattern, whatever the length: BAR (the eight lanes of one stored bar, 128 steps; targets 1–4, hidden bars included), LANE (one lane's 64 steps in all four bars; targets 1–8) and PATTERN (all 512 steps). The unit of data is the whole `Step` (on, velocity, microtiming, `cut`), copied field by field (`step_copy`: a plain struct copy may become a call to `memcpy`, which the base does not offer). PASTE replaces every destination step, empty ones too; CLEAR sets each step to the default empty one (off, velocity 100, no microtiming, 100 %). Nothing else is touched: the lanes' keys, swing, offset, mute and solo, the length, the groove, the humanization, the seed, the selection and the tape's identity.

**Where.** All in the frame function (`take_edit`, `ed_run`), after the knob and click handling of the frame and before the schedule is built: the edit is a run of plain stores to the pattern followed by `st.dirty`, so the next `publish` builds the schedule from the whole edit and swaps one pointer; `tick` sees the old pattern or the new one, never half. No allocation, no division, no I/O; at most 512 steps are copied (twice for a paste: the undo copy, then the paste). Autosave is the existing one: the edit changes the serialized pattern, so the per-tape save of Phase 5.1 follows after the usual quiet time, in the same file format and length (no format change; hidden bars outside the target are byte for byte as they were).

**Page and controls.** The page (`paint_edit`) opens with a plain white click on the grid (it was taken and unused; the groove and STEP FX pages' clicks are Shift + white and Shift + orange, and on those pages the white click is ignored, so no two pages open together). On it: dark blue turn the scope, tan the target (the scope's own default when the scope changes: the grid's edited bar or selected lane), white the action (clamped, no wrap), orange click runs. The input function only counts turns and clicks (`turn_escope`, `turn_etarget`, `turn_eact`, `click_eexec`, `click_edit`) and publishes nothing new but `edit_view`, which `key` reads so keys play the drum. The page shows the pattern as a map (eight lanes by four bars, hidden bars dim, runs of steps drawn as one box), the target framed (orange while a confirmation waits), the clipboard (scope, source, steps on of the total), the undo (what it would put back), a one-line description of the orange click, and the fields at the foot (SCOPE, TARGET, ACTION, RUN). Messages (COPIED BAR 1, PASTED INTO LANE 4, CLEARED PATTERN, UNDONE: BAR 2, CLIPBOARD IS EMPTY, SCOPE DOES NOT MATCH THE CLIPBOARD, NOTHING TO UNDO) use the header's message place.

**Rules.** COPY runs at once and replaces the clipboard (one slot). PASTE needs a clipboard of the same scope as the selected one (any target of that scope); otherwise it says so and arms nothing. PASTE, CLEAR and UNDO are destructive: the first orange click arms ("CONFIRM", the target frame turns orange), the second runs it; any turn on the page, the white click (which also leaves the page) or a tape load cancels it. Two clicks in one frame are two clicks. PASTE and CLEAR first copy the destination into the undo buffer and record its scope and target; UNDO puts that copy back and empties the undo (no redo). The undo is dropped by any later *step* edit (a step toggle by key or tan click, a microtiming, velocity or probability change); it survives a change of page or selection and edits that touch no step (swing, offset, mute, solo, length, groove, humanization). The clipboard and the undo are cleared whenever a tape's pattern is loaded or started (`ed_reset` in `apply_file` and `pattern_start`): a tape switch, a power cycle, the disk-mode reload. They are never saved.

**Cost.** 4 KB more zeroed RAM (the two buffers); pack 58,848 → 72,140 bytes, the same 13 imported names; the page paints at most 32 background boxes and one box per run of steps on (at most 256), a few frames and texts.

## The HELP sheet (Phase 8.0)

The input function sees the HELP key (key 0): the up always ends the sheet (before any other check); the down, on the pack's own page, starts it (`help_open`, `help_page`, set inside `op1f_mask`). While it is up the input function takes and drops knob clicks (plain and Shift) and T1 to T4, moves `help_page` with knob turns (clamped to the sheet's length, read from the page's shared words) and returns 0 for everything else, so nothing under the sheet is counted for the frame function; `pocket_key` treats the sheet like the other pages (keys play, no step toggles). The frame function paints `paint_help` instead of the page (the page is not painted, so nothing it keeps changes; messages expire by time) and ends the sheet if the page is not the pack's; `pocket_run` clears it. The tables `HELP_GRID` (5 pages), `HELP_GROOVE`, `HELP_FX`, `HELP_EDIT` (2 each) are chosen by `st.view`, `st.fxv`, `st.edv`. Rule: every control change updates the tables and the coverage test.

## Page layout (Phase 8.1)

Every page shares one skeleton: a header (transport at scale 2, a message or the save state at the right), the page body, a context line (`CTX_Y`), the encoder strip (`enc_label`, `enc_value`, `enc_tag`: swatch, label, scale-2 value, a cyan tag only for a non-default Shift value) and a foot line (the grid's transport legend, or how to leave the page, and HOLD HELP). Nothing is painted that has no value to show (no empty clipboard or undo line, no FIXED or LIVE without humanization).

## Page (480 × 224)

Header: POCKET, transport (PLAY BAR n while playing; TAPE ARMED or ARMED BAR n in orange; TAPE BAR n in red in a tape session), the bank, SOLO when any, then a message or the learn prompt (orange). Above the lane names, a bar map: four boxes (the edited bar orange, bars past the length dark) with a white mark under the bar playing. The playhead strip and lit cells show only when the edited bar is the bar playing. A strip above the grid lights the playing step; the playing step's empty cells are lit too. Lanes: name and learned key at the left (selected lane on a blue band; the learning lane orange, "PRESS KEY"); 16 cells per lane, grouped in beats. An active cell's light part grows with its velocity (ghost notes are visibly shorter). The selected step has an orange frame. Footer: the four encoders in physical order with their colour, function and value; the length under dark blue, the edited bar and the hint "CLICK: TOGGLE" under tan, the lane's swing and offset under white and orange.

## Reused from VELOCITY (copied; VELOCITY untouched)

The owner table and live-key rule, matching ups by key place, note-offs before note-ons, `count`-based position, the stand-in page and palette, the number-formatting helper, and the host-test approach (real source, stubbed base, recorded paint calls rasterized for previews).

## Host tests

`sh examples/pocket/tests/run.sh` compiles the real `pocket.cpp` against a stub that enforces the base's note rules (duplicate note-on and unmatched note-off are refused) and records every note with its pulse. A simulated tape with keeps (`changed` at the next frame, values reaching the tape only when the unit saves it, copies carrying the original's value) runs the per-tape code as shipped. Covered: per-tape persistence (switching, copies, power cycles, ids, locks, splits, storage failures), step toggling, learn mapping, ordering, simultaneous and merged hits, retrigger, velocity, microtiming, lane offset, swing, EARLY and LATE hits, transport, gaps and restarts, edits while playing, live-key collisions, 300 random patterns against an independent reference, and page geometry. `POCKET_PREVIEW_DIR=<folder outside the repository>` writes the page previews.

## v1.1 additions

- **Fills:** `fill_generate` builds a fill from the phrase templates (`src/fills/templates.txt`, compiled into `src/pocket_fills.h`) with the pattern's groove, once. The result is a resolved record: up to 32 strokes in pulses from the bar's start, each with its lane, key, velocity and kind. Auditions, slots, the arrangement and the tape all play records through `tick`. Nothing is generated during playback. A replacement record (v1.1.0's) silences every pattern hit whose step lies in its window, or that the timing pulls into it; an overlay record (earlier builds) masks the steps it lists.
- **FILL EDIT** edits the candidate record's strokes directly. LOCK copies it into a slot.
- **Roles:** one byte a lane. The groove's tables, the step anchors (a sounding snare, else kick, leads a shared step) and the fill engine all read the roles.
- **Storage:** a second A/B file pair per tape (`t<id>xa.bin`, `t<id>xb.bin`, CRC-checked) holds the roles, the arrangement and the four slots. It is written by the same rules as the pattern pair, which is unchanged.
