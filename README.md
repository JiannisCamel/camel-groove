# CAMEL GROOVE by JiannisCamel

**Techno meets rebetiko. One compact groovebox.**

![CAMEL GROOVE on a blue transparent M-VAVE FM-1](https://camel-x0x.netlify.app/img/fm1-blue-hero.webp)

CAMEL GROOVE by JiannisCamel turns the M-VAVE FM-1 into a five-part groovebox: an **808 drum machine**,
a **303 A acid bassline**, a dedicated **Synth 1 bass synth** (eleven presets, including three clean basses — Clean Sub, Dub Round and Analog Punch), an independent **Synth 2 VA/FM synth**,
and a **breakbeat player**. All five parts play at once, each with its own pattern and sequencer lane.
Patterns can be chained into songs, knob moves can be recorded, and the whole mix runs in stereo
with shared reverb, delay and master processing. Over USB, the FM-1 is both a MIDI device and an
audio input, with no driver needed.

On top of that, **0.2-beta added one rebetiko capability**: a **REBETIKO** auto-generation page
(zeibekiko in 9/8 with Hijaz — it writes a song by itself, or continues from one or two notes you
play), four **synthesized string instruments** on Synth 2 (bouzouki, tzouras, baglamas, guitar —
no samples, every sound is synthesized), and a **PERFX** page of eight performance effects that
work across the whole groovebox. **0.2.1-beta** renamed the project from CAMEL-XOX to CAMEL GROOVE
and gave it its own boot logo. **0.2.5-beta** makes CYAN the default screen theme (matching
the blue transparent case; the 808 accent follows the theme), instead of the amber inherited
from X0X — all five themes remain under GLOBAL → THEME, and a saved theme is kept on upgrade.
**0.2.6-beta** fixes the screen reader (its word file now comes from this project's own site,
with pronunciations for the Camel Groove words). **0.2.7-beta** adds the **kompania**: a
synthesized guitar/baglamas accompaniment chopping the zeibekiko rhythm under the bouzouki,
following the Hijaz harmony live from the melody, with Synth 1's bass following the same
harmony in the rebetiko song. **0.2.8-beta** makes the kompania knobs clearly audible
(baglamas an octave higher and brighter, a preview chop when you turn a knob, no PLUCK
precondition). **0.2.9-beta** adds three clean Synth 1 basses (Clean Sub, Dub Round,
Analog Punch — presets 9–11, synthesized, no samples; a fresh project starts with the
strong, dry Analog Punch instead of the bell-like FM default) and a KOMPANIA on-screen
indication showing whether the accompaniment will play, and why not when it won't.
**0.2.10-beta** adds screen mirroring: the FM-1 screen itself, exactly as it is, large on
your computer while you work the physical buttons (the mirroring page beside the screen
reader on the website; nothing is sent while that page is closed). **0.2.11-beta**
fixes the mirror picture (the viewer decoded the stream in the wrong pack7 format, so
the canvas stayed black) and **0.2.12-beta** makes the mirror much faster: only the
pixels that changed are sent, so menus, knobs and PLAY follow smoothly instead of
freezing. **0.2.13-beta** adds PERFX2 (ROLL, TAPE STOP, TRANCE GATE and
RISER on FX x4, all eight PERFX effects unchanged), fixes ECHO/FREEZE/FILTER,
puts the reverb/delay returns on the main FX knobs, and makes the mirror
adaptive: on a computer that cannot keep up it sends smaller pieces less
often and skips stale picture parts instead of queueing them.

- **Website, browser emulator, installer and user guide:** <https://camel-x0x.netlify.app/>
  (the site address keeps the old `camel-x0x` name; the project itself is CAMEL GROOVE).
- **Current release:** 0.2.13-beta (11 December 2026), package identity `FM-1_9000213`,
  built from this exact source. Upgrading from an earlier beta keeps your patterns and
  settings. Do not install 0.2.2-beta (its USB product name is truncated); see
  [docs/NEW.md](docs/NEW.md).
- **Browser emulator, installer, current user guide and release downloads** are assembled together
  from the matching release package by `tools/make_pages.py`.

> **CAMEL GROOVE is a development project.** Host tests are not a substitute for a target build or
> physical FM-1 validation. Do not install a `.fwsc` as if it contained the latest source.
> Installing custom firmware is at your own risk: back up the FM-1 first.

## What's inside

| Part | What it is | Based on |
|---|---|---|
| 808 | 11 drum tracks with selectable percussion models and per-voice mixing | [8W8](https://github.com/charlesvestal/schwung-8W8) |
| 303 A | Acid voice with its own TB-3PO melodic line generator | [schwung-303](https://github.com/charlesvestal/schwung-303), [schwung-tb3po](https://github.com/charlesvestal/schwung-tb3po) |
| Synth 1 | Dedicated bass synth with eleven presets, including three clean basses (Clean Sub, Dub Round, Analog Punch) and its own sequencer lane | CAMEL GROOVE by JiannisCamel |
| Synth 2 | Independent VA/FM synth, with its own presets, note allocation, MIDI and mixer channel; ENGINE → PLUCK gives the four synthesized string instruments | CAMEL GROOVE by JiannisCamel |
| Break | A loop cut into eight slices and rearranged as it plays | [BB Gen](https://github.com/mestela/schwung-breakbeat) |
| REBETIKO | Auto-generation page: zeibekiko 9/8, Hijaz; writes a song on its own or continues from your notes | CAMEL GROOVE by JiannisCamel |
| PERFX | Eight performance effects on the white keys plus one-shot drums on the black keys, across the whole groovebox | CAMEL GROOVE by JiannisCamel |
Each part has its own step length (up to 64 steps) and rate, so parts can drift against each
other. Pattern changes wait for the end of the bar, and patterns can be chained.

CAMEL GROOVE is an independent firmware project based on the X0X codebase, itself derived from [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton
Instruments). It keeps Felucca's foundations (the hardware layer, USB, the update loader, the web
installer and the storage) and replaces the instrument on top.

## Your own breaks

CAMEL GROOVE does not ship with recorded breaks; it includes two built-in break loops. You can load
your own into the FM-1's three sample slots, which hold about nine one-bar loops in total.
The generated site includes a Web MIDI break uploader for Chrome or Edge (drop the
files and press Upload); from the command line:

```
tools/upload_breaks.py --bars amen.wav think.wav ...   # take one bar of each and upload them
tools/upload_breaks.py --dry-run OUTDIR ...            # see what fits, without the FM-1
```

Recorded breaks belong to whoever made them and aren't covered by this project's licence.

## User guide, building and testing

The current [CAMEL GROOVE user guide](docs/CAMEL-XOX_USER_GUIDE.md) documents the instrument layout. [BUILDING.md](BUILDING.md) explains the toolchain. In short:

```
tests/run_tests.sh      # the maths, the sequencer, every engine against its original, the app in a simulator
./build.sh              # build/x0x.fwsc
```

`host/x0x_host` runs the whole app on a computer from a script (`tests/scenarios/*.x0x`). Button
presses, keys, knob turns and MIDI go in; audio and screenshots come out. That's how most of
CAMEL GROOVE is tested before it reaches the FM-1.

## Generated headers committed in this tree

`build/gen/*.h` is committed: the font header, the 909 drum samples and tables, the built-in
break bank and the screen-reader words. They are deterministic, generated from this tree's
sources, and a fresh clone builds byte-identical firmware from them. `tools/build.py`
regenerates only a header that is missing; to force regeneration of all of them, delete
`build/gen/*.h` first (and provide the binary inputs below).

## Binary inputs not in this tree

A few binary inputs are deliberately not in this repository, because the GitHub upload path
used for this release carries text only. The committed headers above cover them, so nothing
is needed to build. To regenerate the headers from their inputs:

| Input | Where it belongs | Licence / source |
|---|---|---|
| `assets/909/*.wav` (hi-hat, ride, crash) | `assets/909/` | ER-99 via 9W9, GPL-3.0; see `LICENSING.md` |
| `assets/fonts/BarlowSemiCondensed-*.ttf` (the default UI face) | `assets/fonts/` | SIL OFL 1.1; `assets/fonts/Barlow-OFL.txt` |
| The JC boot-logo artwork (`assets/jc-logo.png`) | `assets/` | The user's personal monogram; the generated `firmware/src/bootlogo.h` is committed, and `tools/gen_bootlogo.py` remakes it from the artwork |
| `web/fukiai.ttf` (icon font, web pages only) | `web/` | MIT; `web/FUKIAI-LICENSE.txt` |
| Documentation screenshots (`docs/img/*.png`) | `docs/img/` | Screen captures of the device; the manuals' image links point at the published site, which has them |
| The blue FM-1 panel photo (`web/emu/fm1-blue.jpg`, 222,456 B, SHA-256 `759422b7cb91bc5e26aba16113a1a84b8ecd898d4b078f679f33671b3f2b5c93`) | `web/emu/` | The user's own photograph of his FM-1 in its blue transparent case, cropped to the device; the emulator page (`web/emu/index.html`) draws its controls over it. Obtain the exact file from the published site: <https://camel-x0x.netlify.app/emu/fm1-blue.jpg> |
| The homepage hero image (`web/img/fm1-blue-hero.webp`, 175,776 B, SHA-256 `ea9c5dff2f5608dffb2fd289b05fe0b367b2c3c33f9f95ae4e826fd4bbc1fc79`) | `web/img/` | Cut-out of the same blue FM-1 photograph with a CAMEL GROOVE screen composited into the display; made for this project. Obtain the exact file from the published site: <https://camel-x0x.netlify.app/img/fm1-blue-hero.webp> |
| The JC brand mark (`web/img/jc-logo.png`, 178,465 B, SHA-256 `432bd040daebe9b8d58989927cdadc66ce6fb8d629b8100b81032d752b261cff`) | `web/img/` | The user's personal monogram (same artwork as `assets/jc-logo.png` above). Obtain the exact file from the published site: <https://camel-x0x.netlify.app/img/jc-logo.png> |

The Terminus BDF fonts (`assets/fonts/ter-u*.bdf`, SIL OFL 1.1) are text and are in the tree;
they are used by the `terminus` font set (`X0X_FONTSET=terminus`).

## Licence and credits

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the component-by-component notices and bundled license texts.

CAMEL GROOVE is GPL-3.0-only, like its Felucca/X0X codebase, 9W9, 8W8 and schwung-tb3po. Open303 (by Robin Schmidt) is
MIT. BB Gen is ported from mestela's schwung-breakbeat with the author's permission. The fonts are Barlow
Semi Condensed and Terminus (SIL OFL 1.1).

The second core follows what keremimo's [Melodee](https://github.com/keremimo/melodee) found on the
device (how to start it, the jobs done kept in a register), with zednaked's
[Jangada](https://github.com/zednaked/jangada) measurements and mailbox layout.

The 303's render in passes and the 808's metal bank by blocks are after
[Optimist](https://github.com/w0ts/optimist) (henri), a fork of X0X: the same sound, bit for bit,
for less of the CPU.

Felucca's own assets that aren't under its GPL (the icon set, the panel photo and the Hügelton
drum pack) aren't part of this fork.

M-VAVE and FM-1 are trademarks of their owners. TR-808, TR-909 and TB-303 are Roland trademarks,
used here only to describe what the parts are modelled on. CAMEL GROOVE isn't affiliated with or endorsed
by M-VAVE, Roland or Hügelton Instruments.

## CAMEL GROOVE development work

The former 909 part has been removed from the live instrument. Synth 2 is the independent second synth part. The active part layout is now 808, 303 A, Synth 1, Synth 2 and Break. The sequencer has
three melodic lanes; Synth 1 has a dedicated eleven-preset bass bank, while Synth 2 retains
independent VA/FM engines. Both have separate voice allocation, MIDI note handling, mixer channels
and CPU profiling.

The project format was advanced for the new pattern/song layout. Earlier project images are
rejected and clean defaults are loaded; this development branch intentionally does not preserve
legacy patterns or songs.

The Host Simulator builds from the same application sources. The 0.2.1-beta target package was
built with the AC79/Jieli toolchain, passed target resource and DSP-budget checks, and was installed
on the user's physical M-VAVE FM-1. The installer verified `FM-1_9000201` after reboot; the user
then confirmed normal boot, sound checks and a short jam. This is an initial hardware smoke test,
not exhaustive long-duration, MIDI/clock or simultaneous-load validation.
