# CAMEL GROOVE licensing

CAMEL GROOVE by JiannisCamel is a derivative of X0X and is distributed under
the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). X0X is a fork of Felucca and retains Felucca's licence. CAMEL GROOVE
carries forward that licence. If you distribute CAMEL GROOVE, or firmware derived
from it, you must give recipients its complete corresponding source under the
same licence.

This document preserves the upstream X0X provenance and licensing information.
CAMEL GROOVE-specific clarifications are identified in the relevant entries below.

## Where the code comes from

| What | Origin | Licence |
| --- | --- | --- |
| Platform: `firmware/hal/`, `firmware/loader/`, `firmware/src/{libc,lcd,gfx,usb,storage,ota}.c`, `tools/` (build, package, install, upload), `web/` (installer) | [Felucca](https://github.com/hugelton/Felucca), Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments; `usb.c` and `storage.c` changed for X0X | GPL-3.0-only |
| `firmware/src/app/{slots,editor,panel,main_fm1}.c` | adapted from Felucca's `eng_sample.c`, `editor.c`, `panel.c`, `main.c` / `audio.c` | GPL-3.0-only |
| 909 (`dsp/drum909*`, `dsp/fxbus*`) | ported from [9W9](https://github.com/athousanddetails/schwung-9W9) (athousanddetails), itself after [ER-99](https://github.com/matthewcieplak/er-99) (Matthew Cieplak) | GPL-3.0 |
| 909 hi-hat, ride and crash samples (`assets/909/`) | ER-99 via 9W9 | GPL-3.0 |
| 808 (`dsp/drum808*`) | ported from [8W8](https://github.com/athousanddetails/schwung-8W8) (athousanddetails); circuit models after the TR-808 service notes and Werner / Abel / Smith; rim shot after sc808 (Yoshinosuke Horiuchi / Sam Aaron) | GPL-3.0 |
| 303 (`dsp/bass303*`) | ported from [schwung-303](https://github.com/charlesvestal/schwung-303): Open303 by Robin Schmidt (MIT), Devilfish extensions after jc303 (midilab), RAT drive after dm-Rat (Dave Mollen) | GPL-3.0 (Open303 parts MIT) |
| TB-3PO (`seq/tb3po*`) | ported from [schwung-tb3po](https://github.com/charlesvestal/schwung-tb3po), itself a port of the Phazerville Hemisphere Suite `TB_3PO` applet (djphazer and contributors) | GPL-3.0 |
| Break generator (`dsp/breaks*`) | ported from [schwung-breakbeat](https://github.com/mestela/schwung-breakbeat) (BB Gen) by mestela. The upstream X0X `LICENSING.md` states that it is **used with the author's permission** (the original repository carries no licence file). CAMEL GROOVE carries forward that published upstream provenance and licensing statement; this document does not assert a separate independent written grant. | GPL-3.0-only here, by permission, as stated by upstream X0X |
| The second core's start-up and job hand-off (`firmware/hal/fm1_cpu1.*`) | X0X, after what [Melodee](https://github.com/keremimo/melodee) (keremimo)'s dual-core audio found, with [Jangada](https://github.com/zednaked/jangada) (zednaked)'s measurements and mailbox layout | GPL-3.0-only |
| Speed-ups of the 303's render (passes over sub-blocks, the shared coefficients), the 909's sample voices and the 808's metal bank (`dsp/bass303*`, `dsp/drum909.c`, `dsp/drum808*`), the same samples bit for bit | after [Optimist](https://github.com/w0ts/optimist) (henri / hdavid), a fork of X0X | GPL-3.0-only |
| The idea of a browser emulator for FM-1 firmware (`web/emu/`) | [Groove OS](https://www.groove-os.com/) by Peter Gombos, whose site runs its firmware in the browser; no code from it | credit only |
| The screen reader's firmware side: `firmware/src/announce.c`, `tools/gen_words.py` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/announce.c`, `tools/gen_words.py`), Copyright (C) 2026 Charles Vestal, copied by [fm1-reader](https://github.com/charlesvestal/fm1-reader)'s `tools/sync_announce.sh` | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The emulator's screen-reader words file: `web/emu/words.js` | [fm1-reader](https://github.com/charlesvestal/fm1-reader) (`web/words.js`), Copyright (C) 2026 Charles Vestal | GPL-3.0-only |
| The flash parts the storage may use: `firmware/hal/fm1_flash_ok.h`, `tests/host/flash_ok_test.c` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/fm1_flash_ok.h`, `tests/flash_ok_test.c`, fm1-base#35), Copyright (C) 2026 Laurens (@profikid) | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The update handshake's tests: `tests/ota_hs_test.c`, `tests/host/installer_hs_test.mjs` | [felucca-bsp](https://github.com/hugelton/felucca-bsp)'s `tests/ota_test.c` and [fm1-base](https://github.com/charlesvestal/fm1-base)'s `tests/installer_hs_test.mjs`, Copyright (C) 2026 Charles Vestal | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| Everything else in `firmware/src/{app,dsp,seq}`, `host/`, `tests/` | X0X and CAMEL GROOVE modifications | GPL-3.0-only |

No recorded breaks are in this tree or in the default firmware: the built-in break loops are
generated at build time by X0X's own 909 code. `tools/import_breaks.py`,
`tools/gen_break_bank.py` (`X0X_BREAK_BANK`) and `tools/upload_breaks.py` can put recordings
of your choosing into a build or onto a device; those recordings keep their own copyright.

## Generated headers committed in this tree

`build/gen/*.h` is committed: the font header (`felucca_font.h`), the 909 drum samples and
tables (`x0x_drum_samples.h`, `x0x_drum_tables.h`), the built-in break bank
(`x0x_break_bank.h`) and the screen-reader words (`ann_words.h`). They are deterministic,
generated from this tree's sources, and a fresh clone builds byte-identical firmware from
them. The binary inputs they are made from are not in this repository:

- the 909 hi-hat, ride and crash samples (`assets/909/*.wav`, ER-99 via 9W9, GPL-3.0 — see
  the table above);
- the Barlow Semi Condensed TTFs (`assets/fonts/BarlowSemiCondensed-*.ttf`, SIL OFL 1.1 —
  see the table below);
- the JC boot-logo artwork (`assets/jc-logo.png`): the user's personal monogram. The generated
  `firmware/src/bootlogo.h` is committed, and `tools/gen_bootlogo.py` remakes it from the
  artwork;
- the Fukiai icon font (`web/fukiai.ttf`, MIT) and the documentation screenshots
  (`docs/img/*.png`);
- the blue FM-1 panel photo (`web/emu/fm1-blue.jpg`), the homepage hero image
  (`web/img/fm1-blue-hero.webp`, a cut-out of the same photograph with a CAMEL GROOVE screen
  composited in) and the JC brand mark (`web/img/jc-logo.png`): the user's own photograph and
  monogram, made for this project. The exact files (with sizes and SHA-256) are listed in
  README.md, "Binary inputs not in this tree", and can be obtained from the published site
  (https://camel-x0x.netlify.app/emu/fm1-blue.jpg, /img/fm1-blue-hero.webp, /img/jc-logo.png).
  They are website artwork only; the firmware does not contain them.

To regenerate the headers, delete `build/gen/*.h` and provide the inputs above; see
README.md. The Terminus BDF fonts are text and are in the tree.

## Felucca Assets

Felucca's non-GPL assets — the icon atlas, the panel photo and the Hügelton drum pack —
are **not** part of this fork and are not used by it. Felucca's section 7 additional
permission concerns those assets only, so it is not needed here.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Barlow Semi Condensed (The Barlow Project Authors), the default UI face | SIL OFL 1.1 | `assets/fonts/BarlowSemiCondensed-*.ttf`, `assets/fonts/Barlow-OFL.txt` |
| Terminus (Dimitar Toshkov Zhekov), the `terminus` font set | SIL OFL 1.1 | `assets/fonts/ter-u*.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| Fukiai icon font (Hügelton Instruments), web pages only | MIT | `web/fukiai.ttf`, `web/FUKIAI-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree. Copyright (c) Zhuhai Jieli Technology Co., Ltd. (珠海市杰理科技股份有限公司); SDK version AC79NN_SDK_V1.2.1_2023-12-13 (pinned by SHA-256 in `tools/build.py`) | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. "M-VAVE" and
"FM-1" are trademarks of their respective owners. TR-808, TR-909 and TB-303 are
trademarks of Roland Corporation, used only to describe what the parts emulate.
CAMEL GROOVE is independent firmware derived from X0X; it is not affiliated with,
endorsed by or supported by any of those trademark owners.

## Radio

X0X never enables the Bluetooth / Wi-Fi radio of the hardware.
