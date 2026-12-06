# The audio suppression seen in release-candidate testing

**Status: intermittent, not reproducible with the unchanged release candidate, root cause not established, under observation. It has not been fixed or resolved; no code change was made.**

## What was observed
With the release candidate (pack 17) installed, no drum audio was heard while the unit's tape ran: native recording, synchronized playback, drum keys during recording, and rewind scrubbing; playback of older tape material still worked. Endless was audible until native recording began. Removing only `pocket.pack` (all other packs left in place) restored audio, and takes recorded while it was silent turned out to have been captured.

## What was done
Over a series of hardware tests (one change at a time, other packs unchanged) the same behaviour was found with POCKET's frame function doing nothing, and with an earlier build (5.1, per-tape persistence); Phase 4 (no persistence) was fine. Then every ingredient was added to Phase 4 separately and passed: level-7 registration, the tape-keeps ask, the folder registration, a matching memory footprint, the four extra base imports, and the Phase 5.1 callbacks switched on one group at a time, and finally the frame and all callbacks together. Device logs from sessions with and without POCKET showed no errors, no warnings that differed, and the same audio-thread load and memory figures; they do not record the drum or mixer path.

Then the original, unmodified release candidate was retested on the same tape and passed every previously failing test: native Endless recording, scrubbing, playback of the new take, and POCKET tape recording.

## What is and is not known
- It happened repeatedly for a period of testing and then stopped, without any change to POCKET's code. Because the cause is unknown, it may return.
- **Unconfirmed hypotheses:** state left on the unit (tape metadata or POCKET's files) by earlier test builds; pack size and placement among the other installed packs; a first-run state effect. None was demonstrated.
- No defect in POCKET's code was found by review; its tape and note paths match the Phase 4 build that recorded correctly.
- The diagnostic builds were not published.

## If you meet it
Remove only `pocket.pack`, check whether audio returns, then reinstall. Please report your installed packs, the base version, and the unit's log folder (disk mode `logs`).
