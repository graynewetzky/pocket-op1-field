# POCKET release notes

## v1.1.1 (pack 29)

A controls release. Sound, timing, groove, fills, tape sync and saved data are unchanged (v1.1.0 patterns and files load as they were).

- **One way back:** an orange click leaves every secondary page (GROOVE, STEP FX, EDIT and FILL to the grid; FILL EDIT, ARRANGE and ROLES to FILL), and every footer names it first. The conflicting white-click exits are gone: white never leaves a page. GROOVE's FIXED/LIVE is now the white click and EDIT's RUN the dark blue click.
- **One way to answer:** every question (PASTE, CLEAR and UNDO, replacing or clearing a slot, discarding edits, the ID LOCK split) is answered the same way: dark blue click is OK, orange click or any knob turn cancels (the turn changes nothing), and it lapses after 2 seconds. Repeating the gesture that asked never confirms, and a question asked by a dark blue click ignores dark blue for its first half second. Safer destructive operations.
- **Undo:** Shift + T3 undoes everywhere POCKET has an undo (the last paste or clear; in FILL EDIT every edit), asking first. In FILL EDIT, CLEAR the slot moved to Shift + orange; Shift + white there only shows how to go back.
- **On screen:** holding Shift shows the page's Shift jobs in the footer, a question replaces the page's labels, and Help and labels were corrected (for example FILL lists ROLES and ARRANGE; FILL EDIT says DARK BLUE CLICK AUDITIONS).
- **Compatibility:** no file format changed. Downgrading to v1.1.0 or v1.0.0 follows INSTALLATION.md.

## v1.1.0 (pack 27)

**Risk disclosure:** some hardware checks were not individually verified (see KNOWN_LIMITATIONS.md). Back up your tapes and your `pocket` folder before installing. See the warning in README.md.

- **Drum fills:** generate, audition (at the end of the bar), and lock into four slots. Five families tuned for 70–80 BPM boom bap: PICKUP, POCKET, SHIFT, FUNK, DROP (13 phrases).
- **Complete replacement:** while a new fill plays, the whole beat is silent for its length (nothing leaks in), and it resumes cleanly on the next downbeat. Auditions, the arrangement and the tape behave the same.
- **FILL EDIT:** edit any single stroke (velocity, timing to the pulse), add or remove strokes, build a fill from scratch, load a slot to edit it, undo all edits; a slot changes only by LOCK.
- **ARRANGE:** fills placed over 1 to 16 bars; T2 previews; the tape records exactly the preview. Locked fills show `~` when the beat or groove changed since (they still play) and `!` when they cannot play (a key or lane role changed in an incompatible way).
- **ROLES:** a role for each lane (kick, snare, closed hat, open hat, tom, ride, crash, percussion, texture, unassigned); the groove and fills follow it.
- **Groove timing:** drums sharing a step stay within a pulse of the snare (or kick), removing accidental flams.
- **Per-tape storage:** roles, locked fills and the arrangement are kept per tape in a second file pair; patterns stay in the v1.0.0 format.
- **Compatibility:** v1.0.0 patterns load unchanged. Downgrading to v1.0.0 keeps patterns but not fills, roles or arrangements.

## v1.0.0 (pack 17)

**Risk disclosure:** released by the author without five hardware checks (see "Not tested for v1.0.0" in KNOWN_LIMITATIONS.md) and with an unexplained, intermittent audio suppression seen during development that could not be reproduced with this build and remains under observation. Back up your tapes and your `pocket` folder before installing. See the warning in README.md.

First public release. Eight-lane, 16-step, one-to-four-bar drum step sequencer; per-lane swing and offset; mute and solo; seven groove presets with timing and velocity humanization (fixed or live); per-step probability; EDIT page (copy, paste, clear, one undo over a bar, a lane or the pattern); a pattern kept for every tape; one-shot tape arming and recording sync; an on-device Help sheet (hold help); a transport legend for first use.

## Development stages (not separate releases)

- 7.4 pack 15: the EDIT page (copy, paste, clear, one undo over a bar, a lane or the pattern).
- 7.1 pack 14: probability per step (STEP FX page).
- 6.1-6.2 pack 13: humanization (timing and velocity; FIXED or LIVE).
- 6.0 pack 12: groove presets and intensity.
- 5.2 pack 11: tan click toggles the selected step. 5.1 pack 10: a pattern for every tape.
- 4 pack 8: one-shot tape recording. 3 pack 7: one to four bars. 2.1 pack 6: mute and solo. 2 pack 5: eight lanes. 1 pack 1-4: the 16-step drum sequencer with learned keys.
