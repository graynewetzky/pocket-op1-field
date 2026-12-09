# What has been tested on a unit, and what has not

All hardware testing was done by the author on one OP-1 Field running OS 1.7.3 with other open-field packs installed. A computer build or host test is never counted as hardware proof.

## Passed on the unit (author-reported)
- Phases 1 to 7.1, each against its own checklist: learned keys, octave-key lock, eight lanes, mute and solo, one to four bars, one-shot tape recording (Phase 4), a pattern for every tape (new tape empty, independent restore, unsaved-edit switch, power cycle), encoder step entry, groove presets, humanization, probability, a two-minute stress test.
- Phase 7.4: copy and paste work.
- Release candidate 2 (pack 17, the distributed file): the simplified display, first-use legend and page consistency; native drum recording with Endless, rewind scrubbing, playback of the new take, and POCKET tape recording on the tape that had shown the audio problem ([audio-suppression-investigation.md](audio-suppression-investigation.md)).

## v1.1.0 rounds (author-reported)
- Fill engine and dynamics (two rounds), generate / audition / lock (31 of 31 passed), arrangement and recording (25 of 35, then the remaining warning and Help checks), the groove-correction listen, context-aware groove (23 passed, 12 unmarked), lane roles (22 passed, 17 untested), per-tape persistence (approved after extended use; workflows not reported one by one), replacement fills and the 70–80 BPM library (all 5 workflows passed), FILL EDIT (approved; two of five workflows not individually verified).
- A brief tape-audio check (playback and scrubbing) was part of every round.

## Not tested for v1.0.0
On the author's decision (2026-12-06) v1.0.0 is released without these checks; they are not passed and not failed. [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) remains for anyone who wants to run them.
- Patterns saved before the older 5.1 and diagnostic builds still loading intact.
- Tape duplication and renaming.
- Rapid tape switching, followed by a power cycle.
- The EDIT page's clear, undo, confirm and cancel.
- The Help sheets on every page.
- Power loss during a save.

## Host tests
22,304,740 checks pass on a computer for v1.1.1 (22,303,531 for v1.1.0, 21,215,316 for v1.0.0; `tests/run.sh`). They cover the logic only.

## v1.1.1 round (author-reported)

Pack 29 (control consistency) was tested on one unit by the author in two rounds (pack 28, then pack 29): orange-click back on every page, white never leaving a page, the dark blue OK / orange cancel questions, Shift + T3 undo, the Shift footers and Help. The author approved pack 29 for release.
