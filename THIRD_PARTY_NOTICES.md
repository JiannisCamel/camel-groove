# CAMEL GROOVE — Third-party notices

CAMEL GROOVE is distributed under **GNU GPL version 3.0 only**. The full license is in [`LICENSE`](LICENSE).

CAMEL GROOVE contains or derives from the following components and assets. Their original notices are retained where supplied; license texts are referenced at their actual repository paths below.

| Component | Use in CAMEL GROOVE | License / notice |
|---|---|---|
| Felucca / X0X platform and inherited firmware components | Hardware abstraction, USB, update loader, storage and related platform code | GPL-3.0-only; see [`LICENSE`](LICENSE) and source-file notices |
| 9W9 (athousanddetails), after ER-99 (Matthew Cieplak) | 909 drum-engine lineage (`dsp/drum909.c`/`.h`) and the hi-hat/ride/crash samples in `assets/909/` — **reference/test material only** (no 909 part; the engine and samples are not in the firmware package); **but** the shared `d9_*` helpers in `dsp/drum909_dsp.h` (`d9_shape`, biquads, envelopes) are active code linked into the firmware through the effects bus (`dsp/fxbus*`: reverb/delay returns, master drive) | GPL-3.0; see [`LICENSE`](LICENSE) and [`LICENSING.md`](LICENSING.md) |
| 8W8 (athousanddetails) | 808 drum-engine lineage (`dsp/drum808*`); circuit models after the TR-808 service notes and Werner / Abel / Smith; rim shot after sc808 (Yoshinosuke Horiuchi / Sam Aaron) | GPL-3.0; see [`LICENSE`](LICENSE) and [`LICENSING.md`](LICENSING.md) |
| Melodee (keremimo) and Jangada (zednaked) | Dual-core audio findings, measurements and mailbox layout behind the second core's start-up and job hand-off (`firmware/hal/fm1_cpu1.*`) | GPL-3.0-only; see [`LICENSING.md`](LICENSING.md) |
| Optimist (henri / hdavid) | Render speed-ups of the 303, the 909 sample voices and the 808 metal bank, bit for bit | GPL-3.0-only; see [`LICENSING.md`](LICENSING.md) |
| Groove OS (Peter Gombos) | The idea of a browser emulator for FM-1 firmware (`web/emu/`); no code from it | Credit only |
| RhinoTiger (hacha) | Inspiration for the one-shot loops' short-gesture rules (brief hits, hard gate ends, seated levels, hold evolution, grid quantization) in `firmware/src/dsp/oneshot.c`; no code copied, voicings are our own | GPL-3.0; credit and licence noted here, see [`LICENSE`](LICENSE) |
| schwung-303 and schwung-tb3po | 303 engine lineage and melodic generator | GPL-3.0-only; see [`LICENSE`](LICENSE) and source-file notices |
| Open303, by Robin Schmidt | Original TB-303 synthesis lineage used by the 303 port | MIT; see [`Open303-MIT.txt`](LICENSES/Open303-MIT.txt) |
| Barlow / Barlow Semi Condensed | Publication-site typography | SIL Open Font License 1.1; see [`Barlow-OFL.txt`](assets/fonts/Barlow-OFL.txt) |
| Terminus | FM-1 display and related typography assets | SIL Open Font License 1.1; see [`Terminus-LICENSE.txt`](assets/fonts/Terminus-LICENSE.txt) |
| Fukiai icon font | Inherited web-editor icon font | MIT; see [`FUKIAI-LICENSE.txt`](web/FUKIAI-LICENSE.txt) |
| FM-1 screen-reader, flash compatibility and update-handshake components (`firmware/src/announce.c`, `tools/gen_words.py`, `firmware/hal/fm1_flash_ok.h`, `tests/host/flash_ok_test.c`, `tests/ota_hs_test.c`, `tests/host/installer_hs_test.mjs`) | Firmware announcements, word generation, flash identification and installer/update handshake | MPL-2.0; copyright notices identify Charles Vestal and Laurens (@profikid); see [`MPL-2.0.txt`](LICENSES/MPL-2.0.txt) and [`LICENSING.md`](LICENSING.md) |
| JieLi AC79 SDK components (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`) | Binary components included in the firmware package from the SDK checkout | Apache-2.0; see [`Apache-2.0.txt`](LICENSES/Apache-2.0.txt) and [`LICENSING.md`](LICENSING.md) |

| eSpeak NG (via fm1-reader, Charles Vestal) | Speech synthesis voice of the screen-reader page, copied in at site-build time; not part of the firmware package | GPL-3.0; see [`LICENSE`](LICENSE) and [`LICENSING.md`](LICENSING.md) |

M-VAVE, FM-1, TR-808, TR-909 and TB-303 are names or trademarks of their respective owners. CAMEL GROOVE is an independent project and is not affiliated with or endorsed by those owners.
