# POCKET

**A groove-focused drum step sequencer for the Teenage Engineering OP-1 Field.**

POCKET adds a step sequencer to the drum engine: program a pattern on a 16-step grid, give it a feel with groove presets, add drum fills you generate, audition, edit and arrange, and record it all to tape in time. Every tape remembers its own pattern, fills and arrangement. It is a community-built pack for [open-field](https://github.com/LaP0573/open-field), free and open source.

> **Important — Use at Your Own Risk**
>
> POCKET is an unofficial, independently developed community project for the Teenage Engineering OP-1 Field. It is not affiliated with, endorsed by, or supported by Teenage Engineering.
>
> Although POCKET has undergone extensive software and hardware testing, not all hardware configurations, firmware versions, workflows, and edge cases have been tested. Unexpected behavior, software instability, data loss, or other unintended consequences may occur.
>
> **Back up your tapes and important data before installing or using POCKET.**
>
> POCKET is provided free of charge, "as is," without warranty of any kind. By downloading, installing, or using POCKET, you acknowledge these limitations and assume the risks associated with its use, to the extent permitted by applicable law.

<!-- download -->
## Download POCKET

**[Download POCKET v1.1.1 (pocket-v1.1.1.zip) from the latest release](https://github.com/graynewetzky/pocket-op1-field/releases/latest)**

Download the file named **`pocket-v1.1.1.zip`** under "Assets" on that page, and follow [INSTALLATION.md](INSTALLATION.md). The "Source code (zip)" and "Source code (tar.gz)" links GitHub adds to every release are for programmers and are **not** the installation package. You do not need any programming tools to install POCKET.
<!-- /download -->

## Features

- **Eight lanes of 16 steps**, one to four bars (4/4), played on the drum engine with your own drum keys (each lane learns a key).
- **Groove:** seven presets (Straight, Basement, Detroit, Queens, Dusty, Drunk, Live) with adjustable intensity, plus per-lane swing and offset.
- **Humanization:** timing and velocity, fixed (same every loop) or live (new every loop).
- **Per-step control:** velocity, micro-timing, and a probability for every step.
- **Mute and solo** for each lane.
- **Editing:** copy, paste, clear and one undo over a bar, a lane or the whole pattern.
- **Everything per tape:** each tape's pattern, roles, locked fills and arrangement are saved automatically and restored when the tape loads.
- **One-shot tape recording:** arm POCKET, start the tape with REC and PLAY, and the pattern starts in sync at bar 1.
- **Drum fills (v1.1):** generate a fill from five families tuned for 70–80 BPM boom bap (PICKUP, POCKET, SHIFT, FUNK, DROP), audition it at the end of the bar, and lock it into one of four slots. While a new fill plays, it replaces the whole beat for its length; the beat resumes cleanly on the next downbeat.
- **Fill editing (v1.1):** change any single stroke of a fill (its velocity, its timing to the pulse), add or remove strokes, or build a fill from scratch. A slot changes only when you lock.
- **Arrangement (v1.1):** place locked fills in bars 1 to 16; T2 previews it and the tape records exactly what you previewed.
- **Lane roles (v1.1):** tell POCKET which drum each lane is (kick, snare, hats, tom, ride, crash, percussion, texture or unassigned); the groove and the fills follow.
- **Tighter groove (v1.1):** drums that share a step (a hat on the snare, say) now move together instead of flamming.
- **Help on the unit:** hold the help key on any page.

## Requirements

- OP-1 Field running **OS 1.7.3** with [open-field](https://github.com/LaP0573/open-field) installed, including its `base.pack` (POCKET was built against base release 49).
- Updating from v1.0.0: your patterns are kept. Going back to v1.0.0 keeps your patterns but not fills, roles or arrangements (see [INSTALLATION.md](INSTALLATION.md)).
- POCKET plays the **drum engine** only.

## Download and install

1. Download `pocket-v1.1.1.zip` from the Releases page and check it against the published checksum.
2. Back up your `packs` folder and your `pocket` folder (if you have one) from the unit.
3. Copy `pocket.pack` into the unit's `packs` folder (disk mode, or the open-field install page), then restart.
4. Choose the **drum** engine, open the sequencer screen, pick **pocket** at the end of the list and switch it on.

Details, updating and removal: [INSTALLATION.md](INSTALLATION.md).

## Quick start

The four encoders are **dark blue**, **tan**, **white** and **orange**, left to right. On the grid page:

1. **Learn a key:** click dark blue, then press a drum key. That is the lane's key. Turn dark blue to choose another lane.
2. **Enter steps:** press drum keys 1 to 16 to toggle steps silently, or turn tan to pick a step and click tan to switch it on or off.
3. **Shape a step:** turn white for timing and orange for velocity.
4. **Play:** press **T2**. Press **T3** to stop.
5. **Add feel:** Shift + click white opens the groove page. Turn dark blue to choose a preset and tan for its intensity.
6. **Record to tape:** press **Shift + T2** to arm, then hold **REC** and press **PLAY**. Stop the tape to end.
7. **Add a fill:** click orange to open FILL. Choose a family (dark blue) and length (orange), click dark blue to generate, click tan to audition at the end of the bar, click white to lock it into a slot. Shift + white click opens FILL EDIT to change single strokes; Shift + orange click opens ARRANGE to place fills in bars.

Hold **help** at any time for the controls of the page you are on. Full list: [docs/CONTROL_REFERENCE.md](docs/CONTROL_REFERENCE.md).

## Known limitations

Some hardware checks were not individually verified, for v1.0.0, v1.1.0 and v1.1.1 (see [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md)). A soloed lane can sound slightly different in time from the full beat on steps it shares with the snare or kick; pattern steps stay editable while recording. Drum engine only; 4/4; no ratchets or live recording of hits; the unit's octave keys alter drum sounds and POCKET can only lock them on its own page. An intermittent loss of audio while the tape ran was observed during development and could not be reproduced afterwards with the unchanged release; it remains under observation ([details](docs/audio-suppression-investigation.md)). Full list: [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## Support and bug reports

Open an issue on this repository. Please include your OS and open-field versions, the POCKET version, what you did, and, if audio is affected, whether it returns when only `pocket.pack` is removed. Logs are in the `logs` folder in disk mode.

## More documentation

[Control reference](docs/CONTROL_REFERENCE.md) · [Grooves](docs/GROOVES.md) · [Architecture](docs/ARCHITECTURE.md) · [Hardware validation](docs/HARDWARE_VALIDATION.md) · [Building and verifying](BUILDING.md) · [Release notes](RELEASE_NOTES.md)

## License and acknowledgments

MIT, see [LICENSE](LICENSE). POCKET is built on [open-field](https://github.com/LaP0573/open-field) and uses the toolchain from [open-xy](https://github.com/etcetc000/open-xy); see [THIRD-PARTY.md](THIRD-PARTY.md). Thanks to their authors.
