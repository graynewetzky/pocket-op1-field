# Third-party components

POCKET's own code is under [LICENSE](LICENSE). It is built against, and runs on top of, the following. Nothing from them is copied into this repository except where stated.

| Component | Use | License | In this repository? |
| --- | --- | --- | --- |
| **open-field** (https://github.com/LaP0573/open-field), "open-field contributors" | The pack format, the base API header `module/build_r6e_card.h` (compiled against; its declarations are part of the compiled pack), the build tool `tools/pack_build.py`, the linker script and the patch profile; also `base.pack`, the shared pack POCKET needs on the unit | MIT (text below) | **No.** Fetched at a pinned commit by the build (BUILDING.md). `base.pack` is installed by the open-field install page, not shipped here |
| **open-xy** (https://github.com/etcetc000/open-xy), "Open-XY contributors" | The Blackfin GCC/binutils toolchain and `formats.py` used by the build tool | MIT for open-xy; the toolchain is GPL-3.0-or-later (GCC and binutils; libgcc under the GCC Runtime Library Exception) | **No.** Fetched by the user (`open-xy/sdk.py toolchain fetch`) |

The compiled pack contains only POCKET's code and the open-field card layout; it links no libgcc or libc code (freestanding, no `memcpy`, no variable division). It contains no GPL code.

## open-field license (MIT)

Copyright (c) 2026 open-field contributors

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
