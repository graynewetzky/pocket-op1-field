# POCKET: control reference (pack 29, development build)

Encoders, left to right: **dark blue**, **tan**, **white**, **orange**. "Click" is pressing the encoder. POCKET plays the **drum** engine only. Hold the unit's **help** key on any page for the same information on the unit; the sheet changes nothing, and the playback goes on.

## The grid (the main page)

| Control | Plain | With Shift |
| --- | --- | --- |
| Dark blue turn | lane 1 to 8 | length 1 to 4 bars (takes effect at a bar line) |
| Tan turn | step 1 to 16 | the bar you edit |
| White turn | timing of the selected step, ±12 pulses | the lane's swing (0 to 12 pulses on its odd sixteenths, 50 to 75 %) |
| Orange turn | velocity of the selected step | the lane's offset, ±24 pulses |
| Dark blue click | learn: press a drum key and it becomes the lane's key | mute the lane |
| Tan click | the selected step on or off | solo the lane |
| White click | the EDIT page | the GROOVE page |
| Orange click | the FILL page | the STEP FX page |
| **T2** | play from bar 1 (again: restart) | arm the next tape start (or disarm) |
| **T3** | stop | undo the last paste or clear (asks first) |
| Drum keys 1 to 16 | toggle that step of the selected lane, silently | |
| Octave keys | locked on this page | |

A pulse is 1/96 of a quarter note; a step is 24 pulses. A step switched on starts at velocity 100 and no timing offset. A lane with no key says **NO KEY**: dark blue click, then press a key.

## Reading the grid

Header: the transport on the left (**STOPPED**, **PLAY BAR n**, **TAPE ARMED**, **ARMED BAR n**, **TAPE BAR n**), **SOLO** when a lane is solo, and on the right a short message or the save state (below). Under the grid, the legend: **T2 PLAY, T3 STOP, SHIFT+T2 ARM TAPE** (while armed it says **NOW HOLD REC AND PRESS PLAY** and how to cancel; while the tape runs the pattern it says **STOP THE TAPE TO END**), and **HOLD HELP** on the right.

Orange frame: the selected step. Light strip above the grid: the playhead (on the bar playing). Height of a step: its velocity. Orange line on the top edge of a step: a probability below 100 %. **M** and **S** on a lane: muted, solo. A dimmed lane does not sound now (muted, or another lane is solo). Boxes at the top: the bars (orange: the bar edited; white mark under: the bar playing). Under the grid on the left: the selected lane's drum key (or **NO KEY** and how to learn one); on the right, the groove while one is on. In the encoder strip, a cyan tag appears only while a Shift value is not its default: **BAR n/m** beside STEP, **SWING n%** beside TIME, **OFFSET n** beside VEL.

## GROOVE page (Shift + white click; an orange click, Shift or not, goes back)

| Control | Action |
| --- | --- |
| Dark blue turn | preset: STRAIGHT (off), BASEMENT, DETROIT, QUEENS, DUSTY, DRUNK, LIVE |
| Tan turn | intensity 0 to 100 % in 5 % steps (choosing a preset at 0 % sets 100 %) |
| White turn | timing humanization 0 to 100 % (up to ±6 pulses) |
| Orange turn | velocity humanization 0 to 100 % (up to ±15 %) |
| White click | FIXED (the same variation every loop) or LIVE (new every loop) |
| Orange click | back to the grid |

The pattern is never changed: the groove and the humanization are applied when the hits are scheduled. Swing is the larger of the lane's swing and the preset's. All of it is saved with the tape.

## STEP FX page (Shift + orange click; an orange click, Shift or not, goes back)

| Control | Action |
| --- | --- |
| Dark blue turn | lane |
| Tan turn | step (Shift: bar) |
| White turn | probability of the selected step, 5 % a detent. 100 % always plays, 0 % never; each pass draws again. Only a step that is on has one |
| Orange | turn: not used; click: back to the grid |

## EDIT page (white click; an orange click, Shift or not, goes back; the white click does nothing here)

| Control | Action |
| --- | --- |
| Dark blue turn | scope: BAR (the eight lanes of one stored bar), LANE (one lane, all four bars), PATTERN (all 512 steps) |
| Tan turn | the target bar or lane |
| White turn | action: COPY, PASTE, CLEAR, UNDO |
| Dark blue click | run. COPY at once; PASTE, CLEAR and UNDO ask first (see Questions) |
| Orange click | back to the grid |

Whole steps are copied (on, velocity, timing, probability); keys, swing, offset, mute, solo, length, groove and humanization are not touched. PASTE needs a clipboard of the same scope. There is one clipboard and one undo (the last paste or clear; also Shift + T3 on the grid and here); a step edit drops the undo, and both are kept in memory only, cleared when a tape loads.

## FILL page (orange click on the grid; orange click goes back)

| Control | Plain | With Shift |
| --- | --- | --- |
| Dark blue turn | family: PICKUP, POCKET, SHIFT, FUNK, DROP | |
| Tan turn | intensity 0 to 100 % | |
| White turn | slot A to D | |
| Orange turn | length: 1/2 beat, 1 beat, 2 beats, 1 bar | |
| Dark blue click | GENERATE a new candidate (asks first if it has unsaved edits) | the ROLES page |
| Tan click | AUDITION the candidate at the end of the bar | audition the selected slot |
| White click | LOCK the candidate into the slot (a full slot asks first and says how many arrangement bars use it) | FILL EDIT |
| Orange click | back to the grid | the ARRANGE page |

Not every family has every length (NO PHRASE OF THIS LENGTH). Changing the settings marks the candidate OLD SETTINGS until you generate again; a locked slot never changes with them. No audition while the tape runs or while an arrangement with fills is on. A new fill replaces the whole beat for its length; fills locked by earlier development builds layer over the beat as they did.

## FILL EDIT (Shift + white click on FILL; orange click goes back)

| Control | Plain | With Shift |
| --- | --- | --- |
| Dark blue turn | lane 1 to 8 | |
| Tan turn | the next position or stroke on the lane (each stroke of a flam, drag or triplet is a stop of its own; empty 32nd positions in between) | |
| White turn | the stroke's timing, 1 pulse a detent (inside the fill's window) | a 32nd a detent |
| Orange turn | the stroke's velocity, 1 to 127 | 10 a detent |
| Dark blue click | audition the edited candidate | a new empty fill (CUSTOM) of the length chosen on FILL |
| Tan click | add a stroke at the empty position (where the beat's own step would sound, velocity 90), or remove the selected stroke | load the slot chosen on FILL into the candidate |
| White click | LOCK into the slot chosen on FILL (asks first when full) | nothing: says ORANGE CLICK: BACK TO FILL |
| Orange click | back to FILL | CLEAR the slot chosen on FILL (asks first; not while an arrangement uses it) |
| **Shift + T3** | | undo all edits since generate, load or lock (asks first) |

The header shows the fill, its stroke count (up to 32) and UNSAVED. Edited fills show `*` after their name. Nothing is regenerated or re-grooved after an edit. Two strokes of one drum key never share a pulse (refused, said). Editing is refused while the tape is armed or recording.

## ARRANGE page (Shift + orange click on FILL; orange click goes back)

| Control | Action |
| --- | --- |
| Dark blue turn | the bar to edit (1 to 16) |
| Tan turn | its fill: none or a locked slot A to D |
| Orange turn | arrangement length: 1, 2, 4, 8 or 16 bars (bars beyond it are kept) |
| Tan click | the bar gets no fill |
| White click | the arrangement on or off |

T2 previews the arrangement from bar 1; Shift + T2, then REC and PLAY, records exactly the preview. `~`: the bar's fill was locked under another groove, beat or lane role (it plays as locked). `!`: it cannot play (a lane's key changed, or a lane it strikes became texture or unassigned): T2 and arming are refused until it is fixed or the arrangement is off. No changes while the tape is armed or recording.

## ROLES page (Shift + dark blue click on FILL; an orange click, Shift or not, goes back; Shift + dark blue too)

| Control | Action |
| --- | --- |
| Dark blue turn | lane 1 to 8 |
| Tan turn | its role: KICK, SNARE, CL HAT, OP HAT, TOM, RIDE, CRASH, PERC, FX (texture), NONE (unassigned) |

The defaults are the lane labels. A role changes no key and no step; the groove and the fills follow it, and the grid labels a lane by its role when it is not the default. Texture and unassigned lanes get no fill strokes. Kept with the tape. No changes while the tape is armed or recording.

## Questions

PASTE, CLEAR and UNDO on EDIT, Shift + T3 undo, replacing a full slot, clearing a slot, and anything that would discard FILL EDIT's unsaved edits (GENERATE, a new empty fill, loading a slot, undoing all edits) ask first, the same way everywhere:

| Control | Action |
| --- | --- |
| Dark blue click | OK |
| Orange click (Shift or not) | cancel; the page stays |
| Any knob turn | cancel; the turn changes nothing |
| Any other knob click | nothing (the gesture that asked never answers it) |
| Wait 2 seconds | the question lapses; nothing is done |

While a question is up, the strip under the page shows only the question, **DARK BLUE CLICK  OK** and **ORANGE CLICK  CANCEL**. A question asked by a dark blue click (EDIT's RUN, FILL's GENERATE over edits) takes no OK for its first half second (OK is dim), so a quick double click cannot confirm it. T2, T3 and Shift + T2 keep working.

**The way back.** On every page off the grid the orange click goes back one level, and each footer names it first. A white click never leaves a page. With Shift held, orange goes back too, except on FILL (Shift + orange: ARRANGE) and FILL EDIT (Shift + orange: CLEAR).

## On every page

Drum keys play the drum on the GROOVE, STEP FX, EDIT, FILL, FILL EDIT, ARRANGE and ROLES pages (they toggle steps only on the grid). T2, T3 and Shift + T2 work everywhere. Shift + T3 is POCKET's undo on every page (GROOVE, STEP FX, FILL, ARRANGE and ROLES have none and say so). Hold Shift to see the page's Shift jobs in its footer. While **help** is held, the knobs, their clicks and T1 to T4 do nothing; turn any knob to change the sheet's page.

## Header messages

On the right of the header: a short message (**COPIED BAR 1**, **KICK MUTED**, **LENGTH 2 BARS** ...) that goes by itself, or the save state: **UNSAVED** (a change not saved yet), **SAVE ERROR** or **SAVE OFF** (nothing is being saved), **ID WAIT** (saved; the tape may not hold its id yet), **ID LOCK** (the tape's pattern is in doubt: Shift + tan click asks to give it its own copy; dark blue click OK, orange click or a turn cancels), **LOADING**, **SAVING**, **COPYING**.

## Saving and tapes

Each tape has its own pattern, lane roles, locked fills and arrangement, saved automatically about two seconds after the last change (no save key) and restored when the tape loads, stopped and disarmed. The candidate fill and unsaved edits are not kept. A new tape starts empty; a copied tape gets its own copy. To record the pattern to tape: Shift + T2 arms (the header says TAPE ARMED and the legend says NOW HOLD REC AND PRESS PLAY; Shift + T2 again, or T3, cancels). Then hold REC and press PLAY on the unit: the pattern starts at bar 1 with the tape (the header turns red: TAPE BAR n) and stops when the tape stops; T3 also stops the pattern. Arming is one-shot. POCKET follows the unit's tape clock, so it shows TAPE, not REC: it cannot tell a recording from a tape that is only playing.
