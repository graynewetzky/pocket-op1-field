# What has been tested on a unit, and what has not

All hardware testing was done by the author on one OP-1 Field running OS 1.7.3 with other open-field packs installed. A computer build or host test is never counted as hardware proof.

## Passed on the unit (author-reported)
- Phases 1 to 7.1, each against its own checklist: learned keys, octave-key lock, eight lanes, mute and solo, one to four bars, one-shot tape recording (Phase 4), a pattern for every tape (new tape empty, independent restore, unsaved-edit switch, power cycle), encoder step entry, groove presets, humanization, probability, a two-minute stress test.
- Phase 7.4: copy and paste work.
- Release candidate 2 (pack 17, the distributed file): the simplified display, first-use legend and page consistency; native drum recording with Endless, rewind scrubbing, playback of the new take, and POCKET tape recording on the tape that had shown the audio problem ([audio-suppression-investigation.md](audio-suppression-investigation.md)).

## Not tested for v1.0.0
On the author's decision (2026-12-06) v1.0.0 is released without these checks; they are not passed and not failed. [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) remains for anyone who wants to run them.
- Patterns saved before the older 5.1 and diagnostic builds still loading intact.
- Tape duplication and renaming.
- Rapid tape switching, followed by a power cycle.
- The EDIT page's clear, undo, confirm and cancel.
- The Help sheets on every page.
- Power loss during a save.

## Host tests
21,215,316 checks pass on a computer (`tests/run.sh`). They cover the logic only.
