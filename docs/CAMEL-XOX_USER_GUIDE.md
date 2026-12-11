# CAMEL GROOVE by JiannisCamel

## A groovebox for the M-VAVE FM-1

CAMEL GROOVE is a five-part firmware project. Its current instrument layout is:

| Part | Role | Notes |
|---|---|---|
| 808 | Drum machine | Eleven percussion voices, selected from the drum grid |
| 303 A | Acid bassline | The original TB-303-style voice and TB-3PO melodic generator |
| Synth 1 | Dedicated FM bass synthesizer | Eight bass-focused factory patches and its own sequencer lane |
| Synth 2 | Independent synthesizer | Selectable Virtual Analog (VA), FM or PLUCK (synthesized strings) engine, separate preset and voice state |
| BREAK | Breakbeat player | Built-in loops and user loop slots, sliced and sequenced |

The 909 is not an active instrument in CAMEL GROOVE. Legacy 909 DSP code remains only in the offline process that renders the factory break loops; it is not the live drum machine. The 808 is the active drum machine and the bar/swing clock source.

Version 0.2-beta adds REBETIKO zeibekiko generation, the PLUCK string engine on Synth 2, and PERFX performance effects — see the sections below.

## Synth 1 — dedicated bass bank

Synth 1 is deliberately different from Synth 2. It is a dedicated compact-FM bass instrument, not another selectable VA/FM general-purpose synth.

Its eight factory patches are:

1. **Deep Round** — rounded low-register bass.
2. **Pure Sub** — restrained fundamental/sub emphasis.
3. **Acid Bite** — brighter, more aggressive harmonic edge.
4. **Rubber FM** — elastic FM character.
5. **Reese Drive** — denser, driven bass tone.
6. **Pluck Bass** — shorter plucked envelope.
7. **Dark Growl** — stronger growl and harmonic content.
8. **Long Sub** — sustained low-frequency tone.

The Synth 1 sound pages expose Harmonics, Bite, Growl, Attack, Decay, Sustain, Release and Volume. The bass preset selector loads a complete patch into the parameter mirror; selecting a preset and saving the project retains that choice.

## Synth 2 — independent VA/FM/PLUCK synthesizer

Synth 2 remains the general-purpose synthesizer. Its engine selector switches between Virtual Analog, FM and PLUCK (synthesized string instruments; see the PLUCK section below). It has its own preset bank, parameters, note allocation, MIDI channel and mixer path; it does not share Synth 1's bass-preset state.

The VA factory palette includes Hard Saw, Acid Pulse, Resonant Stab, Rave PWM, Industrial Bite, Sub Square, Detuned Lead and Short Pluck. The FM palette includes FM Rumble Bass, Metallic Stab, Acid FM, Digital Rave, Industrial Clang, Sub FM, FM Lead and Hard Digital.

## Sequencing and patterns

The project stores 32 patterns. Drum and melodic parts can use lengths up to 64 steps. The three melodic lanes are 303 A, Synth 1 and Synth 2; they have independent note data and playback settings. TB-3PO generates and mutates melodic patterns using its root, scale, density, accent, slide, octave and seed settings. A seventh scale, Hijaz, was added in 0.2-beta, and the REBETIKO page (from the 808, ARP twice) generates complete zeibekiko songs — see the REBETIKO section below.

Patterns can be arranged into a song. The BREAK part has its own step pattern and slice choices. Each part has its own mixer channel; the shared effects and master processing act on the combined output.

## REBETIKO generation (0.2-beta)

REBETIKO writes a complete zeibekiko song by itself, or continues from notes you play. From the 808, press ARP to open TB-3PO, then press ARP again to reach the REBETIKO page.

The rhythm is zeibekiko 9/8 (2+2+2+3), 18 steps: kick on the group starts (steps 1, 3, 5, 7), snare on the push, closed hi-hat in between, tom at the end. The mode is Hijaz (a new seventh scale, also available in TB-3PO). The melody plays on Synth 2 (bouzouki); root bass on the group starts plays on Synth 1.

OCT+ writes a new song; OCT− continues/mutates it, changing some notes and drums while keeping the start of the phrase. If the 303A line has notes, OCT+ asks first — `NEW REBETIKO SONG? / CLEARS THE 303A LINE` (`SEL`: yes, `HOME`: no). The question stays until you answer; there is no timeout. `SEL` writes the new song and clears the 303A line; `HOME` cancels and changes nothing, and your seed notes stay. With an empty 303A line, OCT+ writes a new song immediately. Play 1–2 notes on the keys first to seed it: the first note sets the key (for example D gives a song in D) and the phrase starts from those notes — the same input always gives the same song. With no notes played, it creates on its own. The four knobs on the REBETIKO page are DENS (density), ROOT (key), SCALE (scale) and MUT (how much it changes); the first song in an empty melody uses Hijaz.

Pressing OCT+ automatically switches Synth 2 to PLUCK / Bouzouki so the song sounds as intended; you can change instrument afterwards from Synth 2. The 303A line is cleared when a new rebetiko song is generated (after confirmation, see above). If you change your mind after generating, HOME + REC (Undo) brings the old line back. Generation changes the open pattern — press SAVE to keep it.

## PLUCK string instruments (0.2-beta)

Synth 2 has a third engine, PLUCK: four synthesized string instruments, with no samples (Karplus-Strong plucked string with body resonance, double courses, pick noise and tremolo). Go to Synth 2, open the ENGINE page, turn the first knob to PLUCK, and the second knob picks the instrument: Bouzouki (the default — medium body, long decay), Tzouras (one octave up, sharper), Baglamas (one octave up, tighter and shorter), or Kithara (one octave down, deep and long). The PLUCK and STRING pages hold the five settings: Body, Pick, Damp, Sustain and Volume.

## PERFX performance effects (0.2-beta)

Press FX three times — REVERB, DELAY, PERFX. On the PERFX page the eight white keys are effects (their names are shown on screen) and the black keys play one-shot drums. PERFX works everywhere, on everything playing at the time (rebetiko, techno, 303, break, all together), in all parts and on all pages.

The effects are: 1 ECHO (the delay swells while held), 2 FREEZE (the delay holds while held), 3 FILTER (low-pass DJ filter while held), 4 BREAK (drums only while held), 5 HALF (every second step while held), 6 GATE (short staccato notes while held), 7 FILL (a one-bar drum fill, once — it plays to the end of the bar), 8 REPEAT (drums repeat/stutter while held). All of them are momentary — hold the key and it happens, release and it goes back — except FILL, which plays one bar.

## MIDI defaults

The default part MIDI channels are:

| Part | Default channel |
|---|---:|
| 808 | 10 |
| 303 A | 1 |
| Synth 1 | 2 |
| Synth 2 | 3 |
| BREAK | 4 |

The channels can be changed in the firmware's global MIDI settings. A channel can be set to OFF to disable MIDI notes and control changes for that part. The mixer has its own configurable MIDI channel.

## Project compatibility

Flash compatibility: CAMEL GROOVE supports FM-1 units with Puya P25Q80 (JEDEC ID 0x856014) or UCUN UC25HQ80 (JEDEC ID 0xB36014). Other flash IDs are not confirmed as compatible.

Sound revision 9 changes Synth 1 from its former selectable VA/FM parameter layout to the dedicated bass layout. When an older supported sound block is loaded, migration resets only Synth 1's incompatible sound parameters to the new bass defaults; the other parts' sound settings are retained. This sound-block migration is covered by a dedicated host scenario.

## Emulator, installer and publication status

The browser emulator is built from the same application, sequencer and DSP sources as the host simulator, compiled to WebAssembly with Emscripten. The Web MIDI installer, break-loop uploader, project backup page, user guide and release package are assembled by `tools/make_pages.py` after a release `.fwsc` and `build/emu/x0x.wasm` exist.

A successful host simulator test is not a device build. Do not install an old `build/x0x.fwsc` as if it contained the Synth 1 bass change. A release candidate must first pass the target build, target resource checks, package validation and physical FM-1 playback/install tests.

## Recovery

If the FM-1 no longer starts but still enters its USB update mode (USB device ID `4C4A:8057`), the project recovery script `tools/fm1_rescue.sh` can restore stock firmware from a Mac, using the stock V15 or V16 package that matches the unit's bootloader. If the device cannot enter update mode, recovery requires the separate [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter) hardware workflow. Do not attempt a firmware install with an unverified package.

## Installing a verified release

Only install a release `.fwsc` that was built from the matching CAMEL GROOVE source and passed target resource checks. From the project directory, the command-line installer is:

```sh
python3 tools/fm1_install.py build/x0x.fwsc
python3 tools/fm1_install.py --info
```

The installer needs `mido` and `python-rtmidi`. The generated Web MIDI installer is served from the CAMEL GROOVE publication site and requires Chrome or Edge, a secure page context (HTTPS or localhost), and the FM-1 connected over a USB data cable. Over USB, the FM-1 shows up on the computer as a MIDI device called `Camel Groove FM-1`. Do not install the historical `build/x0x.fwsc` included in an old development backup as if it contained the current Synth 1 bass source.

## Project backup and break loops

Use the publication site's **Back up your project** page to save the FM-1 project to a file and restore it later. The backup does not include uploaded break-loop audio; keep the original WAV files separately. The **Your own breaks** page transfers supported audio loops to the FM-1's user sample slots over Web MIDI. The command-line alternatives are `tools/x0x_backup.py` and `tools/upload_breaks.py`.


## Credits and licence

CAMEL GROOVE by JiannisCamel is free software under the GNU General Public License, version 3 only (GPL-3.0-only). It is derived from X0X (Charles Vestal) and Felucca (Hügelton Instruments). The full credits and licence texts are on the [licences page](../../licenses/).
