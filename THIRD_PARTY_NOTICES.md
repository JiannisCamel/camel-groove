# CAMEL GROOVE — Third-party notices

CAMEL GROOVE is distributed under **GNU GPL version 3.0 only**. The full license is in [`LICENSE`](LICENSE).

CAMEL GROOVE contains or derives from the following components and assets. Their original notices are retained where supplied; license texts are referenced at their actual repository paths below.

| Component | Use in CAMEL GROOVE | License / notice |
|---|---|---|
| Felucca / X0X platform and inherited firmware components | Hardware abstraction, USB, update loader, storage and related platform code | GPL-3.0-only; see [`LICENSE`](LICENSE) and source-file notices |
| 9W9 and 8W8 | Drum-engine lineage and reference material | GPL-3.0-only; see [`LICENSE`](LICENSE) and source-file notices |
| schwung-303 and schwung-tb3po | 303 engine lineage and melodic generator | GPL-3.0-only; see [`LICENSE`](LICENSE) and source-file notices |
| Open303, by Robin Schmidt | Original TB-303 synthesis lineage used by the 303 port | MIT; see [`Open303-MIT.txt`](LICENSES/Open303-MIT.txt) |
| Barlow / Barlow Semi Condensed | Publication-site typography | SIL Open Font License 1.1; see [`Barlow-OFL.txt`](assets/fonts/Barlow-OFL.txt) |
| Terminus | FM-1 display and related typography assets | SIL Open Font License 1.1; see [`Terminus-LICENSE.txt`](assets/fonts/Terminus-LICENSE.txt) |
| Fukiai icon font | Inherited web-editor icon font | MIT; see [`FUKIAI-LICENSE.txt`](web/FUKIAI-LICENSE.txt) |
| BB Gen, by mestela | Break-loop generation lineage | The upstream X0X `LICENSING.md` states that it is used with the author's permission and identifies GPL-3.0-only here, by permission. CAMEL GROOVE carries forward that published upstream statement; no separate independent written grant is asserted here. |
| fm1-reader (words file) | The emulator's screen-reader words file (`emu/words.js`, a copy of fm1-reader's `web/words.js`) | GPL-3.0-only; see [`LICENSING.md`](LICENSING.md) |
| FM-1 screen-reader, flash compatibility and update-handshake components (`firmware/src/announce.c`, `tools/gen_words.py`, `firmware/hal/fm1_flash_ok.h`, `tests/host/flash_ok_test.c`, `tests/ota_hs_test.c`, `tests/host/installer_hs_test.mjs`) | Firmware announcements, word generation, flash identification and installer/update handshake | MPL-2.0; copyright notices identify Charles Vestal and Laurens (@profikid); see [`MPL-2.0.txt`](LICENSES/MPL-2.0.txt) and [`LICENSING.md`](LICENSING.md) |
| JieLi AC79 SDK components (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`), Copyright (c) Zhuhai Jieli Technology Co., Ltd. (珠海市杰理科技股份有限公司), SDK version AC79NN_SDK_V1.2.1_2023-12-13 | Binary components included in the firmware package from the SDK checkout | Apache-2.0; see [`Apache-2.0.txt`](LICENSES/Apache-2.0.txt) and [`LICENSING.md`](LICENSING.md) |


M-VAVE, FM-1, TR-808, TR-909 and TB-303 are names or trademarks of their respective owners. CAMEL GROOVE is an independent project and is not affiliated with or endorsed by those owners.
