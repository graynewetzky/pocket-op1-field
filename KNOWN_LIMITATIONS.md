# POCKET v1.1.1: known limitations

## Not individually verified for v1.1.0
v1.1.0 and v1.1.1 were approved for release by the author after hardware rounds on one unit; in several rounds the author gave a general approval without marking every check. These are not passed and not failed:
- the fill arrangement round: 12 checks unmarked;
- the lane roles round: 17 checks untested;
- the per-tape persistence round: workflows not reported one by one (persistence approved after extended use);
- the FILL EDIT round: two of five workflows.

What each round covered is in `docs/HARDWARE_VALIDATION.md`.

## Open behaviours to know
- **Soloed stems:** when the snare or kick is muted or soloed out, the drums sharing its steps fall back to their own groove timing. A lane recorded alone can therefore differ slightly in time from the full beat on those steps.
- **LIVE humanization** depends on the display's frame timing to prepare the next loop (if a loop is not ready in time, the previous variation plays once more).
- **Pattern steps stay editable while recording** (fills, roles and the arrangement are frozen while armed or recording).

## Not tested for v1.0.0
The author decided to release v1.0.0 without running these checks on a unit, and accepts that limitation. They are neither passed nor failed; treat the behavior as unverified, and keep backups.
- Patterns saved before the older 5.1 and diagnostic builds were installed on the test unit still load intact.
- Tape duplication (a copied tape gets its own copy) and renaming a tape.
- Rapid tape switching, followed by a power cycle.
- The EDIT page's clear, undo, confirm and cancel (copy and paste were confirmed), and editing while playing.
- The Help sheet on every page.
- Power loss during a save (never tested).

What was tested, and what was not, is in the repository's `docs/HARDWARE_VALIDATION.md`. Everything has been tested on a single unit.

## Audio suppression observed during development
An intermittent loss of audio while the tape ran was observed on the test unit during development of a release candidate. It could not be reproduced afterwards with the unchanged release build, its cause is unknown, and it remains under observation. It has not been fixed. If you lose audio while the tape runs, remove only `pocket.pack`, check whether audio returns, and report it ([details](docs/audio-suppression-investigation.md)).

## Limits of the design

- **Drum engine only.** POCKET does not play the synth; the key mapping is the drum's.
- **The unit's octave change alters the drum sounds.** This happens inside the stock drum engine and cannot be fixed by a pack. POCKET locks the octave keys on its own page but cannot stop the change made on another page of the unit.
- 8 lanes, 16 steps a bar, 1 to 4 bars, 4/4. One clipboard and one undo (the last paste or clear), in memory only, cleared when a tape loads or on power-off.
- No ratchets, live drum recording, custom lane names or pattern rotation. (Flams and drags exist in fills.)
- **Fills:** five families, 13 phrases; not every family has every length (the page says NO PHRASE OF THIS LENGTH). A fill's length is fixed when it is made. FILL EDIT moves by the pulse and adds on 32nd positions; it has no copy/paste of strokes and no single-step undo (undo all edits only). At most 32 strokes a fill; two strokes of one drum key never share a pulse.
- **Fills from v1.0.x development builds** (earlier fills layered over the beat) still play as they were made; they cannot be converted to the new replacing kind.
- **Fills, roles and arrangements are lost on a downgrade** to v1.0.0 (patterns are kept); see INSTALLATION.md.
- The EDIT page copies between like scopes only (a BAR can be pasted into a BAR, a LANE into a LANE, the PATTERN into the PATTERN).
- A tape whose pattern uses a probability, a LIVE humanization or a groove is not readable by older POCKET builds (they skip it and restore the tape's older save). Newer builds read every older file.
- The tape's identity rules: if a tape's id cannot be told safely, the page locks (ID LOCK) and writes nothing until you split it (Shift + tan click, then a dark blue click). A tape that holds no id waits ("WAITING FOR THE TAPE") until a tape is loaded from the tape list.
- The header says TAPE while the tape runs the pattern; POCKET cannot tell recording from plain tape playback.
- Only the tape recording of the pattern is synchronised: POCKET follows the unit's own clock or the tape; an external MIDI clock was not tested.

## Troubleshooting

- **NO KEY** on a lane: dark blue click, then press a drum key.
- **POCKET PLAYS THE DRUM ONLY** in the header: choose the drum engine.
- **UNSAVED** stays on: wait a few seconds; if it turns to **SAVE ERROR**, leave disk mode and check the unit's storage.
- Anything else: hold **help** while powering on to start without packs; then remove `pocket.pack`.
