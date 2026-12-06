# Provenance of the release files

| Item | Identity |
| --- | --- |
| Development checkpoint | local commit `3b0b40a7b87035ac6b6cd2575fa0565be7c105b0`, tag `pocket-v8.1-rc2-checkpoint` (private development repository, not pushed; this public repository starts a fresh history) |
| Source in `src/` | byte-identical to `examples/pocket/{pocket.cpp,pocket_card.s,recipe.json}` at that commit |
| Compiled pack | `dist/pocket.pack`, pack version 17, 65,420 bytes, SHA-256 `e8a93572e03fb917fa2f73813b7c36512c3ea42ded2537d59029e03948039262`; rebuilt byte-identical from `src/` (`scripts/build.sh`) |
| open-field | commit `afed89716566089e00dffc61f24755373676d364` (base source version 49) |
| open-xy | commit `9a6b1b8a7fb5d1b06f00ab2bf2955ffb48f3e765` (0.0.7) |
| Runtime dependencies | the compiled objects import only open-field base functions (`op1f_log`, `op1f_mask`, `op1f_unmask`, `op1f_note_on`, `op1f_note_off`, `op1f_page_stand_in`, `op1f_paint_box`, `op1f_paint_text`, `op1f_read`, `op1f_write`, `op1f_value_get`, `op1f_value_set`) and the card symbol; no libgcc or libc routine |

**Release decision (2026-12-06):** the author released v1.0.0 on the existing hardware testing, host tests (21,215,316 checks) and the reproducible build, explicitly accepting that five checks were not tested (docs/HARDWARE_VALIDATION.md). The pack and production source are unchanged since the checkpoint.
