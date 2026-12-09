# Building and testing

Nothing here is needed to use POCKET: install `dist/pocket.pack` (INSTALLATION.md). To rebuild it and check that it is byte-identical:

1. Clone open-field at the commit this pack was built with, and fetch its toolchain (open-field's `docs/build.md`):
   ```bash
   git clone https://github.com/LaP0573/open-field.git
   git -C open-field checkout afed89716566089e00dffc61f24755373676d364
   git clone https://github.com/etcetc000/open-xy.git open-field/open-xy
   git -C open-field/open-xy checkout 9a6b1b8a7fb5d1b06f00ab2bf2955ffb48f3e765
   python3 open-field/open-xy/sdk.py toolchain fetch
   ```
   (open-xy 0.0.7, the toolchain this pack was built with on macOS arm64; open-field's `docs/build.md` records an older open-xy for its own packs.) A newer open-field may change the headers; the pinned commit is the one this pack was built and tested against.
2. From the root of this repository:
   ```bash
   OPEN_FIELD=/path/to/open-field sh scripts/build.sh     # builds and compares with dist/pocket.pack
   OPEN_FIELD=/path/to/open-field sh tests/run.sh         # host tests (clang++, python3)
   ```
`src/pocket_card.s` is generated from `src/recipe.json` by `pack_build.py card`; `scripts/build.sh` regenerates it. `src/pocket_fills.h` is generated from `src/fills/templates.txt` by `python3 -I src/fills/make_fills.py`. The host tests compile the real source on a computer with the base's calls stubbed. They prove logic, not behaviour on a unit.

Expected: `pocket.pack` 135,272 bytes, SHA-256 `590910e6a09a1e5b134eb532f411c3e2c2028fe93c41e0d1c0b307f3155d4aeb`; 22,304,740 host checks, all passed.
