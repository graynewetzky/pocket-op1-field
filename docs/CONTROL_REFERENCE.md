# POCKET v1.0.0: control reference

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
| Orange click | not used | the STEP FX page |
| **T2** | play from bar 1 (again: restart) | arm the next tape start (or disarm) |
| **T3** | stop | |
| Drum keys 1 to 16 | toggle that step of the selected lane, silently | |
| Octave keys | locked on this page | |

A pulse is 1/96 of a quarter note; a step is 24 pulses. A step switched on starts at velocity 100 and no timing offset. A lane with no key says **NO KEY**: dark blue click, then press a key.

## Reading the grid

Header: the transport on the left (**STOPPED**, **PLAY BAR n**, **TAPE ARMED**, **ARMED BAR n**, **TAPE BAR n**), **SOLO** when a lane is solo, and on the right a short message or the save state (below). Under the grid, the legend: **T2 PLAY, T3 STOP, SHIFT+T2 ARM TAPE** (while armed it says **NOW HOLD REC AND PRESS PLAY** and how to cancel; while the tape runs the pattern it says **STOP THE TAPE TO END**), and **HOLD HELP** on the right.

Orange frame: the selected step. Light strip above the grid: the playhead (on the bar playing). Height of a step: its velocity. Orange line on the top edge of a step: a probability below 100 %. **M** and **S** on a lane: muted, solo. A dimmed lane does not sound now (muted, or another lane is solo). Boxes at the top: the bars (orange: the bar edited; white mark under: the bar playing). Under the grid on the left: the selected lane's drum key (or **NO KEY** and how to learn one); on the right, the groove while one is on. In the encoder strip, a cyan tag appears only while a Shift value is not its default: **BAR n/m** beside STEP, **SWING n%** beside TIME, **OFFSET n** beside VEL.

## GROOVE page (Shift + white click; the same click leaves it)

| Control | Action |
| --- | --- |
| Dark blue turn | preset: STRAIGHT (off), BASEMENT, DETROIT, QUEENS, DUSTY, DRUNK, LIVE |
| Tan turn | intensity 0 to 100 % in 5 % steps (choosing a preset at 0 % sets 100 %) |
| White turn | timing humanization 0 to 100 % (up to ±6 pulses) |
| Orange turn | velocity humanization 0 to 100 % (up to ±15 %) |
| Orange click | FIXED (the same variation every loop) or LIVE (new every loop) |

The pattern is never changed: the groove and the humanization are applied when the hits are scheduled. Swing is the larger of the lane's swing and the preset's. All of it is saved with the tape.

## STEP FX page (Shift + orange click; the same click leaves it)

| Control | Action |
| --- | --- |
| Dark blue turn | lane |
| Tan turn | step (Shift: bar) |
| White turn | probability of the selected step, 5 % a detent. 100 % always plays, 0 % never; each pass draws again. Only a step that is on has one |
| Orange | not used |

## EDIT page (white click; the same click leaves it)

| Control | Action |
| --- | --- |
| Dark blue turn | scope: BAR (the eight lanes of one stored bar), LANE (one lane, all four bars), PATTERN (all 512 steps) |
| Tan turn | the target bar or lane |
| White turn | action: COPY, PASTE, CLEAR, UNDO |
| Orange click | run. COPY at once; PASTE, CLEAR and UNDO ask first: click again to confirm; any turn or the white click cancels |

Whole steps are copied (on, velocity, timing, probability); keys, swing, offset, mute, solo, length, groove and humanization are not touched. PASTE needs a clipboard of the same scope. There is one clipboard and one undo (the last paste or clear); a step edit drops the undo, and both are kept in memory only, cleared when a tape loads.

## On every page

Drum keys play the drum on the GROOVE, STEP FX and EDIT pages (they toggle steps only on the grid). T2, T3 and Shift + T2 work everywhere. While **help** is held, the knobs, their clicks and T1 to T4 do nothing; turn any knob to change the sheet's page.

## Header messages

On the right of the header: a short message (**COPIED BAR 1**, **KICK MUTED**, **LENGTH 2 BARS** ...) that goes by itself, or the save state: **UNSAVED** (a change not saved yet), **SAVE ERROR** or **SAVE OFF** (nothing is being saved), **ID WAIT** (saved; the tape may not hold its id yet), **ID LOCK** (the tape's pattern is in doubt: Shift + tan click twice gives it its own copy), **LOADING**, **SAVING**, **COPYING**.

## Saving and tapes

Each tape has its own pattern, saved automatically about two seconds after the last change (no save key) and restored when the tape loads, stopped and disarmed. A new tape starts empty; a copied tape gets its own copy. To record the pattern to tape: Shift + T2 arms (the header says TAPE ARMED and the legend says NOW HOLD REC AND PRESS PLAY; Shift + T2 again, or T3, cancels). Then hold REC and press PLAY on the unit: the pattern starts at bar 1 with the tape (the header turns red: TAPE BAR n) and stops when the tape stops; T3 also stops the pattern. Arming is one-shot. POCKET follows the unit's tape clock, so it shows TAPE, not REC: it cannot tell a recording from a tape that is only playing.
