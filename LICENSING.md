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
| `firmware/src/app/{editor,panel,main_fm1}.c` | adapted from Felucca's `eng_sample.c`, `editor.c`, `panel.c`, `main.c` / `audio.c` | GPL-3.0-only |
| 909 engine (`dsp/drum909.c`, `dsp/drum909.h`) | ported from [9W9](https://github.com/athousanddetails/schwung-9W9) (athousanddetails), itself after [ER-99](https://github.com/matthewcieplak/er-99) (Matthew Cieplak). **Reference/test material only**: CAMEL GROOVE has no 909 part and the active firmware does not link the 909 engine; these files serve the host fidelity tests | GPL-3.0 |
| Shared DSP helpers (`dsp/drum909_dsp.h`: `d9_shape`, `d9_biquad`, envelopes) and the effects bus (`dsp/fxbus*`) | The `d9_*` helpers come with the 9W9 port above; `fxbus` is CAMEL GROOVE/X0X code built on them. **Active code, linked into the firmware**: the reverb/delay returns and the master drive shaping (`d9_shape` in `fxbus.c`) run on the device — this is not test-only material, unlike the 909 engine | GPL-3.0 |
| 909 hi-hat, ride and crash samples (`assets/909/`) | ER-99 via 9W9. **Test reference only** — used by the host drum tests to compare against; they are not in the firmware package and no CAMEL GROOVE sound is a sample | GPL-3.0 |
| 808 (`dsp/drum808*`) | ported from [8W8](https://github.com/athousanddetails/schwung-8W8) (athousanddetails); circuit models after the TR-808 service notes and Werner / Abel / Smith; rim shot after sc808 (Yoshinosuke Horiuchi / Sam Aaron) | GPL-3.0 |
| 303 (`dsp/bass303*`) | ported from [schwung-303](https://github.com/charlesvestal/schwung-303): Open303 by Robin Schmidt (MIT), Devilfish extensions after jc303 (midilab), RAT drive after dm-Rat (Dave Mollen) | GPL-3.0 (Open303 parts MIT) |
| TB-3PO (`seq/tb3po*`) | ported from [schwung-tb3po](https://github.com/charlesvestal/schwung-tb3po), itself a port of the Phazerville Hemisphere Suite `TB_3PO` applet (djphazer and contributors) | GPL-3.0 |
| The second core's start-up and job hand-off (`firmware/hal/fm1_cpu1.*`) | X0X, after what [Melodee](https://github.com/keremimo/melodee) (keremimo)'s dual-core audio found, with [Jangada](https://github.com/zednaked/jangada) (zednaked)'s measurements and mailbox layout | GPL-3.0-only |
| Speed-ups of the 303's render (passes over sub-blocks, the shared coefficients), the 909's sample voices and the 808's metal bank (`dsp/bass303*`, `dsp/drum909.c`, `dsp/drum808*`), the same samples bit for bit | after [Optimist](https://github.com/w0ts/optimist) (henri / hdavid), a fork of X0X | GPL-3.0-only |
| The idea of a browser emulator for FM-1 firmware (`web/emu/`) | [Groove OS](https://www.groove-os.com/) by Peter Gombos, whose site runs its firmware in the browser; no code from it | credit only |
| The screen reader's firmware side: `firmware/src/announce.c`, `tools/gen_words.py` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/announce.c`, `tools/gen_words.py`), Copyright (C) 2026 Charles Vestal, copied by [fm1-reader](https://github.com/charlesvestal/fm1-reader)'s `tools/sync_announce.sh` | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The flash parts the storage may use: `firmware/hal/fm1_flash_ok.h`, `tests/host/flash_ok_test.c` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/fm1_flash_ok.h`, `tests/flash_ok_test.c`, fm1-base#35), Copyright (C) 2026 Laurens (@profikid) | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The update handshake's tests: `tests/ota_hs_test.c`, `tests/host/installer_hs_test.mjs` | [felucca-bsp](https://github.com/hugelton/felucca-bsp)'s `tests/ota_test.c` and [fm1-base](https://github.com/charlesvestal/fm1-base)'s `tests/installer_hs_test.mjs`, Copyright (C) 2026 Charles Vestal | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| Everything else in `firmware/src/{app,dsp,seq}`, `host/`, `tests/` | X0X and CAMEL GROOVE modifications | GPL-3.0-only |

No recorded breaks or loops are in this tree or in the firmware: since
0.2.19 there is no BREAK part, no loop/sample player and no break
uploader; SYNTH 3 and the rebetiko instruments are fully synthesized.
(Old sample-slot uploads stay in a device's flash unused.)

## Felucca Assets

Felucca's non-GPL assets — the icon atlas, the panel photo and the Hügelton drum pack —
are **not** part of this fork and are not used by it. Felucca's section 7 additional
permission concerns those assets only, so it is not needed here.

## Third-party material

Active components are distinguished below from optional/external ones
(not included in the firmware, emulator or site package) and
historical/inherited ones (retained for provenance); notices are kept
in all three cases.

| What | Licence | Where |
| --- | --- | --- |
| Barlow Semi Condensed (The Barlow Project Authors), the default UI face — **active in derived form**: display glyphs generated into `build/gen/felucca_font.h` (committed, in the source package) and site typography requested from Google Fonts; the TTFs are in the full working tree only, not in the pruned source package, and no Barlow font file is bundled in the firmware or site package | SIL OFL 1.1 | `build/gen/felucca_font.h`, `assets/fonts/BarlowSemiCondensed-*.ttf` (full working tree), `assets/fonts/Barlow-OFL.txt` |
| Terminus (Dimitar Toshkov Zhekov), the `terminus` font set | SIL OFL 1.1 | `assets/fonts/ter-u*.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| Fukiai icon font (Hügelton Instruments) — **historical/inherited only**: former upstream web-editor icon font; no `editor.html` in the current tree and no current page loads it. The licence text is retained and the full working tree still carries the font file, omitted from the pruned source package and the site | MIT | `web/fukiai.ttf` (full working tree only), `web/FUKIAI-LICENSE.txt` |
| eSpeak NG, via [fm1-reader](https://github.com/charlesvestal/fm1-reader) (Charles Vestal) — **optional/external only, not included**: no eSpeak NG code or voice in the firmware, browser emulator ("This page's voice" is not included) or site package; the site's `reader/` page only redirects/links to the external fm1-reader project, which may offer that voice under its own distribution. Notice retained to credit the optional companion | GPL-3.0 | external project only; see `THIRD_PARTY_NOTICES.md` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. "M-VAVE" and
"FM-1" are trademarks of their respective owners. TR-808, TR-909 and TB-303 are
trademarks of Roland Corporation, used only to describe what the parts emulate.
CAMEL GROOVE is independent firmware derived from X0X; it is not affiliated with,
endorsed by or supported by any of those trademark owners.

## Radio

X0X never enables the Bluetooth / Wi-Fi radio of the hardware.
