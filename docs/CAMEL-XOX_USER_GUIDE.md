# CAMEL GROOVE by JiannisCamel

## A groovebox for the M-VAVE FM-1

**Version:** 0.2.13-beta

CAMEL GROOVE is a five-part firmware project. Its current instrument layout is:

| Part | Role | Notes |
|---|---|---|
| 808 | Drum machine | Eleven percussion voices, selected from the drum grid |
| 303 A | Acid bassline | The original TB-303-style voice and TB-3PO melodic generator |
| Synth 1 | Dedicated bass synthesizer | Eleven bass-focused factory patches and its own sequencer lane |
| Synth 2 | Independent synthesizer | Selectable Virtual Analog (VA), FM or PLUCK (synthesized strings) engine, separate preset and voice state |
| BREAK | Breakbeat player | Built-in loops and user loop slots, sliced and sequenced |

The 909 is not an active instrument in CAMEL GROOVE. Legacy 909 DSP code remains only in the offline process that renders the factory break loops; it is not the live drum machine. The 808 is the active drum machine and the bar/swing clock source.

Camel Groove includes REBETIKO zeibekiko generation with the KOMPANIA accompaniment, the PLUCK string engine on Synth 2, and PERFX performance effects — see the sections below.

## Synth 1 — dedicated bass bank

Synth 1 is deliberately different from Synth 2. It is a dedicated bass instrument, not another selectable VA/FM general-purpose synth. Presets 1–8 are the original FM basses; presets 9–11 are clean synthesized basses with no samples.

Its eleven factory patches are:

1. **Deep Round** — rounded low-register bass.
2. **Pure Sub** — restrained fundamental/sub emphasis.
3. **Acid Bite** — brighter, more aggressive harmonic edge.
4. **Rubber FM** — elastic FM character.
5. **Reese Drive** — denser, driven bass tone.
6. **Pluck Bass** — shorter plucked envelope.
7. **Dark Growl** — stronger growl and harmonic content.
8. **Long Sub** — sustained low-frequency tone.
9. **Clean Sub** — deep, round sine bass with gentle harmonics.
10. **Dub Round** — warm, long and soft.
11. **Analog Punch** — firm saw-plus-sub bass with clear attack and presence; the fresh-project default.

The Synth 1 sound pages expose Harmonics, Bite, Growl, Attack, Decay, Sustain, Release and Volume. The bass preset selector loads a complete patch into the parameter mirror; selecting a preset and saving the project retains that choice. A fresh project starts on Analog Punch at a strong mixer level with Synth 1 reverb and delay sends at 0, so the bass is clean and dry beside the drums. A saved project keeps its own Synth 1 preset, level and sends.

## Synth 2 — independent VA/FM/PLUCK synthesizer

Synth 2 remains the general-purpose synthesizer. Its engine selector switches between Virtual Analog, FM and PLUCK (synthesized string instruments; see the PLUCK section below). It has its own preset bank, parameters, note allocation, MIDI channel and mixer path; it does not share Synth 1's bass-preset state.

The VA factory palette includes Hard Saw, Acid Pulse, Resonant Stab, Rave PWM, Industrial Bite, Sub Square, Detuned Lead and Short Pluck. The FM palette includes FM Rumble Bass, Metallic Stab, Acid FM, Digital Rave, Industrial Clang, Sub FM, FM Lead and Hard Digital.

## Sequencing and patterns

The project stores 32 patterns. Drum and melodic parts can use lengths up to 64 steps. The three melodic lanes are 303 A, Synth 1 and Synth 2; they have independent note data and playback settings. TB-3PO generates and mutates melodic patterns using its root, scale, density, accent, slide, octave and seed settings. A seventh scale, Hijaz (`HIJ`), is included, and the REBETIKO page (from the 808, ARP twice; ARP once more for the KOMPANIA page) generates complete zeibekiko songs — see the REBETIKO section below.

Patterns can be arranged into a song. The BREAK part has its own step pattern and slice choices. Each part has its own mixer channel; the shared effects and master processing act on the combined output.

## REBETIKO generation

REBETIKO writes a complete zeibekiko song by itself, or continues from notes you play. From the 808, press ARP to open TB-3PO, then press ARP again to reach the REBETIKO page, and ARP once more for the KOMPANIA page.

The rhythm is zeibekiko 9/8 (2+2+2+3), 18 steps: kick on the group starts (steps 1, 5, 9, 13), snare on steps 11 and 17, closed hi-hat on the even steps, open hi-hat on step 18 and a tom run at the end (steps 15–17). The mode is Hijaz (`HIJ`, the seventh scale, also available in TB-3PO). The melody plays on Synth 2 (bouzouki) with the kompania accompaniment underneath; the Synth 1 bass follows the harmony, playing the root of each group and the fifth at the tail/push (step 17).

OCT+ writes a new song; OCT− continues/mutates it — it never asks and never touches the 303A line. The first two steps stay as the phrase's anchor; some melody notes move within the scale (the rhythm stays), the drums change a little, and the Synth 1 bass is retuned to the new harmony, keeping its rhythm. If the 303A line has notes, OCT+ asks first — `NEW REBETIKO SONG? / CLEARS THE 303A LINE` (`SEL`: yes, `HOME`: no). The question stays until you answer; there is no timeout. `SEL` writes the new song and clears the 303A line; `HOME` cancels and changes nothing, and your seed notes stay. With an empty 303A line, OCT+ writes a new song immediately. Play 1–2 notes on the keys first to seed it: the first note sets the key (for example D gives a song in D) and becomes the new root; the phrase starts from those notes, and each generation still varies. With no notes played, it creates on its own. The four knobs on the REBETIKO page are DENS (melody density), ROOT (key), SCALE (scale) and MUTATE (OFF, or auto-mutate the melody every 1–16 bars). The first song in an empty melody uses Hijaz and leaves HIJ selected. The scale on screen is the scale that plays (MIN is natural minor, MAJ is major; HARM plays as natural minor in REBETIKO).

Pressing OCT+ automatically switches Synth 2 to PLUCK / Bouzouki so the song sounds as intended; you can change instrument afterwards from Synth 2. The 303A line is cleared when a new rebetiko song is generated (after confirmation, see above). If you change your mind after generating, HOME + REC (Undo) brings the old line back. Generation changes the open pattern — press SAVE to keep it.

### KOMPANIA accompaniment and the following bass

New in 0.2.7-beta, a rebetiko song gets a kompania: a second synthesized voice — no samples — playing short chord chops under the bouzouki in the zeibekiko 9/8 rhythm, following the song's Hijaz harmony and melody live. Its page, KOMPANIA, sits next to REBETIKO: from the 808, press ARP for TB-3PO, ARP again for REBETIKO, and ARP once more for KOMPANIA. The keys (1–2 seed notes) and OCT+/OCT− work there exactly as on the REBETIKO page.

Its four knobs are Komp Lev (the accompaniment's level; 0 switches it off), Instrument (Kithara, warm and deep and the default, or Baglamas, one octave higher, much brighter, with a very short chop — the screen shows which is selected), Chop Dens (how busy the chops are) and Komp Damp (how much each chord is damped and cut short). Turning Komp Lev, Instrument or Komp Damp plays one preview chop at once with the new setting, even while the sequencer is stopped. The kompania plays only on a rebetiko song, whatever engine the Synth 2 lead is using; outside a rebetiko song it stays silent. The kompania lives on the Synth 2 channel together with the bouzouki, in the background; Synth 1 plays only the following bass, so isolating/soloing Synth 1 leaves just the bass and muting Synth 2 silences bouzouki and kompania together. The bottom line of the KOMPANIA page says whether it will speak in playback — `KOMPANIA ON`, `KOMPANIA READY: PLAY`, or `KOMPANIA OFF` with the reason (`LEVEL 0`, `SYN2 MUTED`, `NOT REBETIKO`, `OTHER PATTERN`) — because the preview chop sounds even when playback accompaniment cannot. Generating or continuing a rebetiko song brings the 808, 303A, Synth 1 and Synth 2 to the song’s pattern, so the melody, bass and kompania cannot be left behind on another pattern. Rebetiko songs saved with older versions are recognised when the project loads and gain the kompania without regenerating, and the kompania settings are saved with the project.

The Synth 1 bass follows the harmony too: the root of each group's harmony, with the fifth at the tail/push of the bar. Continuing the song with OCT− retunes the bass to the new harmony while keeping its rhythm; outside a rebetiko song, Synth 1 is unchanged.

## PLUCK string instruments

Synth 2 has a third engine, PLUCK: four synthesized string instruments, with no samples (Karplus-Strong plucked string with body resonance, double courses, pick noise and tremolo). Go to Synth 2 and turn the first knob (Engine) to PLUCK; the page becomes PLUCK and the second knob (Instrument) picks the instrument: Bouzouki (the default — medium body, long decay), Tzouras (one octave up, sharper), Baglamas (one octave up, tighter and shorter), or Kithara (one octave down, deep and long). Body and Pick are on the PLUCK page; Damp, Sustain and Volume are on the STRING page. Your PLUCK tweaks are saved with the project and restored when it loads.

## PERFX performance effects

Press FX three times — REVERB, DELAY, PERFX. On the PERFX page the eight white keys are effects (their names are shown on screen) and the black keys play one-shot drums. PERFX works everywhere, on everything playing at the time (rebetiko, techno, 303, break, all together), in all parts and on all pages.

The effects are: 1 ECHO (the delay swells while held), 2 FREEZE (the delay holds while held), 3 FILTER (low-pass DJ filter while held), 4 BREAK (drums only while held), 5 HALF (every second step while held), 6 GATE (short staccato notes while held), 7 FILL (a one-bar drum fill, once — it plays to the end of the bar), 8 REPEAT (drums repeat/stutter while held). All of them are momentary — hold the key and it happens, release and it goes back — except FILL, which plays one bar. ECHO is a dub throw into a loud decaying delay, FREEZE cuts the delay input and sustains the loop, and FILTER is a resonant DJ drop to about 900 Hz.

Press FX once more for PERFX2 (new in 0.2.13-beta): white keys 1–4, momentary, over the whole system, black keys still one-shot drums, and nothing from PERFX removed: 1 ROLL (the last 16th loops while held), 2 TAPE (tape stop — winds down while held, spins back up on release), 3 TRANCE (trance gate chopping on the 16th grid), 4 RISER (a rising sweep that grows while held). The reverb/delay returns (RvLvl, DlLvl) are now on the main FX knobs, and a new project's 303A delay send starts at 48 instead of 80.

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

## Screen reader announcements

CAMEL GROOVE has no voice of its own. It sends short text messages over USB-MIDI to the external [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) page, which speaks them aloud through the computer — useful if the screen is hard to read, or to hear changes while playing.

Connect the FM-1 to a computer with a USB data cable (not a charge-only cable), open the page in Chrome, Edge or Opera, and press **Connect**. Allow the browser's MIDI permission if asked, and choose `Camel Groove FM-1` if it asks which device. Choose a voice on the page, or use your own screen reader if the page offers that option, and keep the page open while you play; the voice comes from the computer, not the FM-1. This does not work on a phone or in Safari, which do not support Web MIDI for this use.

Announcements cover the page name when you move to another page, the parameter name and value when you turn a knob, and other on-screen changes — for example, the REBETIKO, KOMPANIA and PLUCK pages are announced by name. They are in English, using the same words as the screen. In the browser emulator, choose **Your own screen reader** if you already use one; **This page's voice** is not included, so the emulator does not speak by itself. If you hear nothing from the real FM-1, check the cable and that the FM-1 is on, reload the page and press **Connect** again, confirm the MIDI permission and device selection, and check the computer's volume.

## Screen mirroring: your FM-1 screen on your computer

CAMEL GROOVE can also show the FM-1 screen itself, exactly as it is, large on your computer, while you work the physical buttons and knobs. The screen reader above lets you *hear* the screen; mirroring lets you *see* it big. Both are side by side on the home page, under "Your FM-1 screen on your computer".

Connect the FM-1 to a computer with a USB data cable (not a charge-only cable), open the mirroring page in Chrome, Edge or Opera — [camel-x0x.netlify.app/mirror](https://camel-x0x.netlify.app/mirror/) — and press **Connect**. Allow the browser's MIDI permission if asked, and choose `Camel Groove FM-1` if it asks which device. Keep the page open while you play; the picture follows the FM-1 screen. This does not work on a phone or in Safari, which do not support Web MIDI for this use.

Fixed in 0.2.11-beta: in 0.2.10-beta the mirroring page connected but showed a black picture, because it decoded the screen data wrongly. The page now decodes it correctly, so the picture appears; that page fix alone works with 0.2.10-beta already installed, and the 0.2.11-beta firmware also cleans up a rare boundary that could reset the picture's colours.

In 0.2.13-beta the mirror also adapts to your computer: if it falls behind, the FM-1 sends smaller pieces less often and skips stale picture parts instead of queueing them, so there is no seconds-long lag, and it speeds back up by itself when the computer keeps up. Since 0.2.12-beta the mirror is much faster, in playback and in the menus: a button press or knob turn shows almost at once, even while the sequencer is playing; changing page fills in quickly, over about half a second at most; the playhead and meters follow smoothly without the picture freezing, though still not as fluidly as video. The FM-1 sends only the parts of the screen that actually changed and the page redraws only those parts; install 0.2.12-beta (with a backup first) for the full speed-up. The boot logo is not mirrored, because USB is not up yet while it shows. Nothing is sent while the page is closed, so a DAW on the same port sees nothing extra. If you see nothing, check the cable and that the FM-1 is on, reload the page and press **Connect** again, confirm the MIDI permission and device selection, and close other MIDI apps that may be holding the port.

## Screen colour (THEME)

A new project, a factory reset and a first visit to the emulator start in `CYAN` (the boot logo is cyan too). If a theme is already saved on your FM-1 — or in the emulator's saved browser project — it is kept after upgrading; switch it once under `GLO → KEYS AND SCREEN → THEME → CYAN` and it will be remembered. The five themes are `GREEN`, `AMBER`, `CYAN`, `RED` and `MONO`. The 808 accent follows the theme: in `CYAN` the whole 808 page (and the 808 on HOME, SONG, FX and MIX) is cyan, with red kept only for indicators such as REC and warnings; `AMBER` keeps the original look (amber text, red grid).

## Project compatibility

Flash compatibility: CAMEL GROOVE supports FM-1 units with Puya P25Q80 (JEDEC ID 0x856014) or UCUN UC25HQ80 (JEDEC ID 0xB36014). Other flash IDs are not confirmed as compatible.

If the saved settings are damaged, Camel Groove falls back to its default settings (including the `CYAN` theme) and your 32 patterns stay exactly as saved. Only a project that itself cannot be read resets everything.

Sound revision 9 changes Synth 1 from its former selectable VA/FM parameter layout to the dedicated bass layout. When an older supported sound block is loaded, migration resets only Synth 1's incompatible sound parameters to the new bass defaults; the other parts' sound settings are retained. This sound-block migration is covered by a dedicated host scenario.

## Emulator and installer

The browser emulator shows the blue transparent FM-1 with a large screen that fills its square, running the same firmware. A first visit starts in `CYAN`; a saved browser project keeps its saved theme. For the screen reader options see the screen reader section above: use your own screen reader — this page's voice is not included.

Use the web installer, or the command-line installer below, only with the matching release package. Back up your project before installing firmware.

## Recovery

If the FM-1 no longer starts but still enters its USB update mode (USB device ID `4C4A:8057`), the project recovery script `tools/fm1_rescue.sh` can restore stock firmware from a Mac, using the stock V15 or V16 package that matches the unit's bootloader. If the device cannot enter update mode, recovery requires the separate [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter) hardware workflow. Do not attempt a firmware install with an unverified package.

## Installing a verified release

Only install the matching CAMEL GROOVE release package. The command-line installer is:

```sh
python3 tools/fm1_install.py camel-groove-0.2.13-beta.fwsc
python3 tools/fm1_install.py --info
```

The command-line installer needs `mido` and `python-rtmidi`. The Web MIDI installer is served from the CAMEL GROOVE site and requires Chrome or Edge, a secure page context (HTTPS or localhost), and the FM-1 connected over a USB data cable. Over USB, the FM-1 shows up on the computer as a MIDI device called `Camel Groove FM-1`.

## Project backup and break loops

Use the publication site's **Back up your project** page to save the FM-1 project to a file and restore it later. The backup does not include uploaded break-loop audio; keep the original WAV files separately. The **Your own breaks** page transfers supported audio loops to the FM-1's user sample slots over Web MIDI. The command-line alternatives are `tools/x0x_backup.py` and `tools/upload_breaks.py`.


## Credits and licence

CAMEL GROOVE by JiannisCamel is free software under the GNU General Public License, version 3 only (GPL-3.0-only). It is derived from X0X (Charles Vestal) and Felucca (Hügelton Instruments). The full credits and licence texts are on the [licences page](../../licenses/).
