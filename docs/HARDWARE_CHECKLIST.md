# Hardware checks not tested for v1.0.0

These are **not release gates**: v1.0.0 was released without them (status: "Not tested for v1.0.0"). They are here for anyone who wants to verify them.

Five checks, nothing else. Use **disposable test tapes** for everything except check 1, which needs an existing tape (read-only: do not edit it). Back up first: copy the unit's `pocket` folder (`user/pf/pocket`, beside `packs/` in disk mode) and `pocket.pack` to your computer. Install `dist/pocket.pack` (SHA-256 `e8a93572…9262`). Mark a check **BLOCKED**, not passed, if its setup cannot be met. Controls: encoders dark blue, tan, white, orange (left to right); "click" presses the encoder.

Header text and the save state (UNSAVED, SAVING, ID WAIT, ID LOCK, SAVE ERROR) are at the top right of POCKET's page.

## 1. Patterns saved before the older 5.1 and diagnostic builds
- **Setup:** two existing tapes that held a POCKET pattern before the 5.1 and diagnostic builds were installed (ideally one with a groove, humanization or probability). Open POCKET's page on the drum engine. If you have no such tape, or do not remember its pattern, the check is **BLOCKED**.
- **Actions:** load the first tape from the tape list, wait until the header shows no LOADING/SAVING, and look at the grid; press T2 and listen; press T3. Repeat with the second tape. Make no edits.
- **Expected:** each tape shows its own pattern as you left it (steps, bar count, groove page values), and plays as before; the header never shows ID LOCK or SAVE ERROR.
- **Pass:** both patterns match what you remember. **Fail:** a pattern is empty, different, or an ID LOCK / SAVE ERROR appears (report the tape and the message). If you kept a backup of the `pocket` folder from before the diagnostic builds, you may compare against it.

## 2. Tape duplication and renaming
- **Setup:** a disposable tape A. Give it a recognisable pattern (for example steps 1, 5, 9, 13 of lane 1). Wait for UNSAVED to clear.
- **Actions:** (a) Duplicate tape A with the unit's tape-copy function; load the copy B. (b) Without editing B, check the grid, then add step 3 on lane 1 and wait for the save. (c) Load A again. (d) Rename A with the unit's rename function, then load another tape and load A back.
- **Expected:** (a) B shows A's pattern; ID WAIT or a brief COPYING may appear, never ID LOCK. (b) Only B has step 3. (c) A is unchanged, without step 3. (d) The renamed A still shows its pattern.
- **Pass:** all four hold. **Fail:** B starts empty, A changes when B is edited, an ID LOCK appears that Shift + tan click twice does not clear, or A loses its pattern after renaming.

## 3. Rapid tape switching, then a power cycle
- **Setup:** two disposable tapes X and Y, each with a different pattern (X: step 1 on lane 1; Y: step 2 on lane 2), each saved.
- **Actions:** switch X, Y, X, Y, X, Y quickly from the tape list, about one second apart; end on X. Add step 4 to lane 1 on X, wait about three seconds until UNSAVED clears. Switch to Y, then power the unit off and on. Load X, then Y.
- **Expected:** after the switching each tape shows only its own pattern; after the power cycle X holds step 1 and step 4 on lane 1 only, and Y holds step 2 on lane 2 only.
- **Pass:** no pattern leaks into the other tape and nothing is lost. **Fail:** any mix-up, an empty tape, ID LOCK or SAVE ERROR.

## 4. EDIT page: clear, undo, confirm and cancel
- **Setup:** a disposable tape with notes on several lanes in bars 1 and 2 (length 2). Open the EDIT page: white click on the grid.
- **Actions:** dark blue turn sets the scope, tan turn the target, white turn the action, orange click runs it. Test in this order: (a) scope BAR, target bar 1, action COPY, orange click, then target bar 2, action PASTE, orange click, orange click again to confirm. (b) Scope LANE, target a lane, action CLEAR, orange click (a question appears), orange click again. (c) Action UNDO, orange click, confirm. (d) Scope PATTERN, action CLEAR, orange click, then turn any encoder instead of confirming. (e) Same, then press the white click instead of confirming. (f) Press T2 and repeat (a) or (b) while the pattern plays.
- **Expected:** (a) bar 2 becomes a copy of bar 1 after confirming. (b) the lane is emptied only after the second click. (c) the lane comes back. (d)(e) a cancel leaves the pattern unchanged and the question disappears (white click also leaves the page). (f) the edits apply while playing without stopping the playback.
- **Pass:** all six behave as described. **Fail:** anything changes without confirmation, a cancel changes the pattern, or UNDO does not restore.

## 5. Help sheets on every page
- **Setup:** any tape; the pattern may play.
- **Actions:** on each of the four pages (grid, GROOVE with Shift + white click, STEP FX with Shift + orange click, EDIT with white click), hold the **help** key; turn any encoder to change the sheet's page; check each sheet against [docs/CONTROL_REFERENCE.md](CONTROL_REFERENCE.md); release help. Also hold help while the pattern plays.
- **Expected:** a sheet appears over the page (grid: five pages; GROOVE, STEP FX and EDIT: two each); the text matches the controls; nothing changes while it is held (clicks and T1 to T4 do nothing); releasing it returns the page unchanged; playback continues.
- **Pass:** all four pages, sheets accurate and readable, no change to the pattern. **Fail:** a sheet missing, clipped or wrong, or the page or pattern changes.

Send logs only for a failure (disk mode, `logs` folder, newest files).
