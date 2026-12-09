# Installing POCKET v1.1.1

> **Important — Use at Your Own Risk**
>
> POCKET is an unofficial, independently developed community project for the Teenage Engineering OP-1 Field. It is not affiliated with, endorsed by, or supported by Teenage Engineering.
>
> Although POCKET has undergone extensive software and hardware testing, not all hardware configurations, firmware versions, workflows, and edge cases have been tested. Unexpected behavior, software instability, data loss, or other unintended consequences may occur.
>
> **Back up your tapes and important data before installing or using POCKET.**
>
> POCKET is provided free of charge, "as is," without warranty of any kind. By downloading, installing, or using POCKET, you acknowledge these limitations and assume the risks associated with its use, to the extent permitted by applicable law.


Check the file before you copy it:

```bash
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

## What you need

An OP-1 Field running the open-field firmware (OS 1.7.3) with `base.pack` installed (base release 49 is the one POCKET was built and tested against; a newer one should be fine, an older one is not tested). See [the open-field guide](https://lap0573.github.io/open-field/) for the firmware. POCKET is one file, `pocket.pack`, and changes no firmware.

## Install

1. Take a backup first (below).
2. Copy `pocket.pack` into the unit's `packs/` folder (it lives as `user/pk/pocket.pack`): either with the install page (connect over USB, click **add** or **+**, pick the file, confirm with **T1**), or in disk mode (copy it into `packs/`, leave disk mode, reboot).
3. Reboot. POCKET appears at the end of the drum's list of sequencers.
4. Choose the **drum** engine, open the sequencer screen, choose **pocket** and switch it on. Its page opens. Hold **help** for the controls.

## Update from an earlier POCKET build

Replace the old `pocket.pack` with the new file and reboot. Your tapes' patterns live in a separate folder and are never deleted or changed by the update: v1.1.1 reads every pattern saved by v1.0.0 or v1.1.0 unchanged, with the same keys and groove. Each tape starts v1.1.1 with the default lane roles, empty fill slots and no arrangement.

**Going back to v1.0.0** (downgrade): v1.0.0 reads every pattern v1.1.0 saved (the pattern files did not change). It does not know fills, roles or arrangements, which v1.1.0 keeps in a second pair of files per tape (`t<id>xa.bin`, `t<id>xb.bin`). Those files stay in the folder untouched, and v1.1.0 finds them again if you reinstall it.

## Backup

Keep two things outside the unit:
- the pack file you installed (keep every build that worked for you);
- the `pocket` folder (the unit keeps it under `user/pf/pocket`; in disk mode it appears beside `packs/`). It holds a pair of small files per tape for its pattern (`t<id>a.bin`, `t<id>b.bin`), and since v1.1.0 a second pair for its roles, locked fills and arrangement (`t<id>xa.bin`, `t<id>xb.bin`), and the tape list (`tapes-a.bin`, `tapes-b.bin`). Keep every file: a pattern that no tape claims any more is still your work.

## Remove

Delete `pocket.pack` from `packs/` in disk mode and reboot. The `pocket` folder stays until you delete it. Holding **help** while powering on starts the unit without any packs.
