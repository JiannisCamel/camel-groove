# CAMEL GROOVE by JiannisCamel
## User Guide — English Beta Edition

**Edition:** Beta
**Version:** 0.2.13-beta
**Device:** M-VAVE FM-1

---

## Contents

1. Instrument layout
2. Panel controls
3. Sequencer and patterns
4. TB-3PO melodic generation
5. REBETIKO generation and KOMPANIA accompaniment
6. PLUCK string instruments
7. BREAK loops and groove
8. MIDI
9. MIX, FX and GLOBAL
10. PERFX performance effects
11. SONG and PERF
12. Saving, compatibility and notes
13. Screen reader announcements
14. Screen mirroring: your FM-1 screen on your computer
15. Reference and attribution

---

## 1. Instrument layout

CAMEL GROOVE is organized into five independent parts:

| Part | Role |
|---|---|
| **808** | Drum machine with 11 percussion tracks |
| **303A** | Acid bass synthesizer |
| **SYNTH 1** | Dedicated FM bass synthesizer |
| **SYNTH 2** | Independent synthesizer with selectable VA, FM or PLUCK engine |
| **BREAK** | Break sample player with loops and slices |

The 909 is not an active instrument in CAMEL GROOVE. Legacy 909 code remains only as offline DSP for rendering the factory break loops.

### 1.1 808

The 808 has 11 tracks:

| Label | Instrument |
|---|---|
| BD | Bass Drum |
| SD | Snare Drum |
| LT | Low Tom |
| MT | Mid Tom |
| HT | High Tom |
| RS | Rim / Claves |
| CP | Clap / Maracas |
| CB | Cowbell |
| CY | Cymbal |
| OH | Open Hi-Hat |
| CH | Closed Hi-Hat |

LT, MT and HT can switch between Tom and Conga. RS switches between Rim and Claves, and CP between Clap and Maracas. Alternate sounds retain their own settings. CH chokes OH.

### 1.2 303A

303A is the acid bass voice. Its sound pages are:

- **TONE:** `Cutoff`, `Reso`, `EnvMod`, `Decay`
- **VOICE:** `Accent`, `Wave`, `Drive`, `Slide`
- **MORE:** `Tune`, `Volume`, `DrvTyp`, `AccDec`

`Wave` options are `Saw` and `Sqr`. `Drive Type` options are `Off`, `Soft` and `RAT`.

**Recorded parameter ranges:**

| Parameter | Range |
|---|---:|
| `Cutoff` | 314–2394 Hz |
| `Reso` | 0–100% |
| `EnvMod` | 0–100% |
| `Decay` | 200–2000 ms |
| `Slide` | 2–360 ms |
| `AccDec` | 30–3000 ms |
| `Tune` | 400–479.4 Hz (A4 reference: 440 Hz) |
| `Volume` | −60 to 0 dB |
| `Drive` | 0 = bypass |

The interface abbreviations `DrvTyp` and `AccDec` are retained exactly as displayed.

### 1.3 SYNTH 1 — Bass

SYNTH 1 is a dedicated bass instrument. It is not a second general-purpose VA/FM synthesizer. Presets 1–8 are the original FM basses; presets 9–11 are clean synthesized basses with no samples.

Its eleven factory presets are:

1. `Deep Round`
2. `Pure Sub`
3. `Acid Bite`
4. `Rubber FM`
5. `Reese Drive`
6. `Pluck Bass`
7. `Dark Growl`
8. `Long Sub`
9. `Clean Sub` — deep, round sine bass with gentle harmonics.
10. `Dub Round` — warm, long and soft.
11. `Analog Punch` — firm saw-plus-sub bass with a clear attack and presence; this is the fresh-project default.

The actual controls shown by the SYNTH 1 interface are:

- **BASS:** `Bass` (preset selector), `Harmonics`, `Bite`, `Growl`
- **ENVELOPE:** `Attack`, `Decay`, `Sustain`, `Release`
- **OUTPUT:** `Volume`

**Important:** A fresh project starts on **Analog Punch**, at a strong mixer level and with Synth 1 reverb and delay sends at 0, so the bass is clean and dry beside the drums. A saved project keeps its own Synth 1 preset, level and sends; choose Analog Punch once if you want the new bass there. The underlying DSP also uses parameters such as Ratio, Index and Feedback. These are not the macro controls shown by the dedicated SYNTH 1 bass interface. For device operation, use the labels listed above.

### 1.4 SYNTH 2 — VA / FM / PLUCK

SYNTH 2 is an independent synthesizer with an `Engine` selector and its own `Preset`. The VA and FM engines have separate preset banks and parameter sets. A third engine, `PLUCK`, adds four synthesized string instruments — see section 6.

**VA presets:**

1. `Hard Saw`
2. `Acid Pulse`
3. `Resonant Stab`
4. `Rave PWM`
5. `Industrial Bite`
6. `Sub Square`
7. `Detuned Lead`
8. `Short Pluck`

**VA pages and parameters:**

- **SYNTH:** `Engine`, `Preset`, `Cutoff`, `Reso`
- **ENVELOPE:** `Attack`, `Decay`, `Sustain`, `Release`
- **VOICE:** `OscMix`, `Detune`, `Volume`, `Pulse`

**FM presets:**

1. `FM Rumble Bass`
2. `Metallic Stab`
3. `Acid FM`
4. `Digital Rave`
5. `Industrial Clang`
6. `Sub FM`
7. `FM Lead`
8. `Hard Digital`

**FM pages and parameters:**

- **FM:** `Engine`, `Preset`, `Ratio`, `Index`
- **FM TONE:** `Feedback`, `Attack`, `Decay`, `Sustain`
- **ENVELOPE:** `Release`, `Volume`

SYNTH 2 has its own VA/FM/PLUCK engine selector and separate preset banks for VA and FM; the PLUCK instruments are described in section 6.

### 1.5 BREAK

BREAK is a break-loop sample player with eight slices and two loop choices: `LOOP A` and `LOOP B`.

Its pages and parameters are:

- **EDIT → LOOPS:** `LOOP A`, `LOOP B`, `B CHANCE`, `PITCH`
- **EDIT → SOUND:** `FILTER`, `LEVEL`
- **SEQ → GROOVE:** `COMPLEXITY`, `ANCHOR`, `ROLL`, `FILL`
- **SEQ → RETRIG:** `2X`, `3X`, `4X`, `8X`
- **SEQ → MORE:** `PHRASE`, `A LEN`, `B LEN`

`PHRASE` options are `Off`, `2`, `4`, `8` and `16`. `A LEN` and `B LEN` offer `1/4`, `1/2`, `1`, `2`, `4` and `8`.

Recorded defaults are `COMPLEXITY` 50, `ANCHOR` 0, `ROLL` 0, `FILL` 0, `B CHANCE` 0, `A LEN`/`B LEN` 1, `FILTER` 64, `PITCH` 0 and `LEVEL` 100. `COMPLEXITY` at 0 bypasses the groove generator.

- `COMPLEXITY` controls the chance of using alternate slices.
- `ANCHOR` affects slice weighting.
- `ROLL` controls repeats and movement to neighbouring slices.
- `FILL` increases complexity and reduces the influence of `ANCHOR`/`ROLL` on the final bar of the fill.
- With `PHRASE` set to `Off`, `B CHANCE` is evaluated every bar. With a phrase enabled, B is chosen before the fill bar and switches at the start of that fill bar; A is restored at the start of the next phrase.

**Documentation limit:** Exact live slice assignment to each step and some A/B combination details have not been fully verified through live operation. They are not presented here as confirmed step-by-step instructions.

---

## 2. Panel controls

### 2.1 Panel buttons

The panel labels are:

`FX`, `SEL`, `ENV`, `LFO`, `EDIT`, `GLO`, `HOME`, `SAVE`, `ARP`, `SEQ`, `PLAY`, `REC`, `OCT-`, `OCT+`.

- **HOME:** returns to the HOME screen. From HOME it opens SONG. In a list or question, it acts as Back/Cancel.
- **SEL:** opens the current screen as a list. In a list, it executes the selected action; in a question, it selects Yes.
- **EDIT:** on PART, advances to the next sound page. From other screens, it selects the PART view; from MIX, it first selects the current mix part.
- **ARP:** opens TB-3PO. If already there, it advances to the next page — from the 808, pressing ARP again from TB-3PO opens the REBETIKO page, and pressing ARP once more opens the KOMPANIA page (section 5). It is available on the 808 and melodic parts.
- **FX:** opens the FX pages, including `REVERB`, `DELAY` and `PERFX` (press FX three times for PERFX, section 10).
- **GLO:** opens or closes GLOBAL.
- **SEQ:** opens SEQ settings or advances to the next page.
- **PLAY:** starts or stops playback.
- **REC:** toggles recording.
- **SAVE:** also acts as a modifier for pattern-copy and editing commands. `GLOBAL → PROJECT` includes `SAVE PROJECT`.
- **OCT+ / OCT-:** their function depends on the current screen. They can change octave, move through step pages, or trigger Generate/Mutate in TB-3PO.

### 2.2 Encoders

The panel has `MASTER`, `SELECT`, `PRESETS`, `ALGORITHM` and `KNOB 1–4` encoders. Their function depends on the current screen and selected part.

### 2.3 Button combinations

- `HOME + PLAY`: Redo.
- `HOME + REC`: Undo.
- `SAVE + REC`: opens a confirmation to clear the selected part in the current pattern.
- `HOME + SEQ`: Tap Tempo. Starting with the third tap, BPM is calculated from recent intervals. It is unavailable when external MIDI clock is in use.
- `HOME + SELECT` encoder: changes Tempo.
- `SAVE + OCT-` / `SAVE + OCT+`: selects the pattern-copy bank, `P1–16` or `P17–32`.
- Hold `SAVE` for about 250 ms: copies the current pattern. Then press a white key to paste it to the selected pattern.
- `ENV + key`: Accent.
- `LFO + key`: Slide.
- `LFO + OCT`: Tie.
- `ENV + OCT`: Rest.
- `HOME + white key`: selects a pattern.
- `HOME + black key` in MIX: mutes a channel.
- In the `808` PART view, `HOME + black key`: mutes a drum track.
- Holding a button for about 900 ms displays its help. For `SAVE`, the hold is about 400 ms.

---

## 3. Sequencer and patterns

The project stores 32 patterns. The control surface displays 16-step pages.

### 3.1 SEQ pages

For the 808:

- `LENGTH`
- `RATE`

For melodic parts:

- `LENGTH`
- `RATE`
- `DIR`
- `TRANSP`

The second melodic page is `KEYS` and includes `FREE PLAY`. The recorded keyboard octave range is −2 to +3.

Available `RATE` values are:

- `1/16`
- `1/16T`
- `1/32`
- `1/8T`

Available directions are:

- `FWD`
- `REV`
- `PING`
- `RND`

**Length note:** `LENGTH` ranges from 1 to 64 steps, shown in 16-step pages.

### 3.2 Editing melodic steps

On melodic parts, hold a step on the `SEQ` page to edit:

- `KNOB 1`: Note
- `KNOB 2`: Gate
- `KNOB 3`: Accent
- `KNOB 4`: Slide

While a step is held, the `SELECT` encoder can be used to change `Chance`. Its other functions depend on the current screen.

For Parameter Lock (P-lock), hold the step and use `EDIT` together with the relevant encoder/knob. `SAVE + KNOB` clears motion automation for the corresponding parameter. `ENV + KNOB` resets the parameter to its default value.

### 3.3 Recording and keys

`REC` toggles recording. Melodic parts have a `KEYS` page with `FREE PLAY`. On `GENERATE`, `OCT+` and `OCT-` run Generate and Mutate respectively: on the 808 they create or mutate a groove, while on melodic parts they create or mutate a melodic line. `HOME + white key` selects a pattern.

---

## 4. TB-3PO melodic generation

TB-3PO creates and mutates melodic lines for `303A`, `SYNTH 1` and `SYNTH 2`.

### 4.1 GENERATE

The `GENERATE` page includes:

- `DENS`: note density, 0–100.
- `ACCENT`: Accent probability, 0–100.
- `SLIDE`: Slide probability, 0–100.
- `OCTS`: octave range, 1–3.

Generation follows the selected density and scale. Root notes are favoured on some strong beats.

### 4.2 SCALE

The `SCALE` page includes:

- `ROOT`: root note, C through B.
- `SCALE`: scale selection.
- `OCTAVE`: base octave, 1–5.
- `MUTATE`: auto-mutate every 1–16 bars, or `OFF`.

The recorded starting values are `DENS` 70, `ACCENT` 40, `SLIDE` 25, `ROOT` A and `SCALE` Minor.

Available scales are:

| Label | Scale |
|---|---|
| `MIN` | Minor |
| `PHRY` | Phrygian |
| `HARM` | Harmonic Minor |
| `MPEN` | Minor Pentatonic |
| `DOR` | Dorian |
| `MAJ` | Major |
| `HIJ` | Hijaz |

The seventh scale, **Hijaz** (`HIJ`), is also used by the REBETIKO generator (section 5).

### 4.3 Generate and Mutate

`Generate` creates a new line using the current settings. `Mutate` re-evaluates about 25% of the steps, potentially changing whether a step plays or changing its note. The operation preserves the selected `ROOT` and `SCALE`. If generation produces no active note, the first step is forced to be a note.

The approximately 25% figure describes internal algorithm behaviour; it is not a selectable UI value. `MUTATE` sets how often TB-3PO mutates the line by itself: every 1–16 bars, or `OFF`.

---

## 5. REBETIKO generation and KOMPANIA accompaniment

REBETIKO writes a complete zeibekiko song by itself, or continues from notes you play. It lives on the generator pages (`V_GEN`): from the 808, press `ARP` to open TB-3PO, then press `ARP` again to reach the REBETIKO page, and `ARP` once more for the KOMPANIA page (section 5.1).

- **Rhythm:** zeibekiko 9/8 (2+2+2+3), 18 steps. Kick on the group starts (steps 1, 5, 9, 13), snare on steps 11 and 17, closed hi-hat on the even steps, open hi-hat on step 18 and a tom run at the end (steps 15–17).
- **Mode:** Hijaz (`HIJ`, the seventh scale; also available in TB-3PO, section 4.2). The first song in an empty melody uses Hijaz and leaves `HIJ` selected.
- **Melody:** plays on Synth 2 (bouzouki), with the kompania accompaniment underneath (section 5.1); **bass:** on Synth 1, following the harmony — the root of each group and the fifth at the tail/push (step 17).
- **OCT+:** new song. If the 303A line has notes, `OCT+` asks first — `NEW REBETIKO SONG? / CLEARS THE 303A LINE` (`SEL`: yes, `HOME`: no). The question stays until you answer; there is no timeout. `SEL` writes the new song and clears the 303A line; `HOME` cancels and changes nothing, and your seed notes stay. With an empty 303A line, `OCT+` writes a new song immediately.
- **OCT-:** continue/mutate — never asks and never touches the 303A line. The first two steps stay as the phrase's anchor; some melody notes move within the scale (the rhythm stays), the drums change a little, and the Synth 1 bass is retuned to the new harmony, keeping its rhythm.
- **Seed:** play 1–2 notes on the keys before generating. The first note sets the key (for example D gives a song in D) and becomes the new root; the phrase starts from those notes, and each generation still varies. With no notes played, it creates on its own.
- **Knobs on the REBETIKO page:** `DENS` (melody density), `ROOT` (key), `SCALE` (scale), `MUTATE` (`OFF`, or auto-mutate the melody every 1–16 bars).
- **Scale:** the scale on screen is the scale that plays (`MIN` is natural minor, `MAJ` is major; `HARM` plays as natural minor in REBETIKO).

**Notes:**

- Pressing `OCT+` automatically switches Synth 2 to `PLUCK` / Bouzouki, so the song sounds as intended. You can change instrument afterwards from Synth 2 (section 6).
- The **303A line is cleared** when a new rebetiko song is generated (after confirmation, see above) — the rebetiko is its own song, not a layer over an acid line. If you change your mind after generating, `HOME + REC` (Undo) brings the old line back.
- Generation changes the open pattern. Press `SAVE` to keep it.

### 5.1 KOMPANIA accompaniment and the following bass

New in 0.2.7-beta, a rebetiko song gets a **kompania**: a second synthesized voice — no samples — that plays short chord chops under the bouzouki, in the zeibekiko 9/8 rhythm. The chords follow the song's Hijaz harmony and melody live, so if you edit the melody, the accompaniment follows it.

The kompania has its own page, **KOMPANIA**, next to REBETIKO: from the 808, press `ARP` to open TB-3PO, `ARP` again for the REBETIKO page, and `ARP` once more for KOMPANIA. The keys and `OCT+`/`OCT-` work there exactly as on the REBETIKO page: play 1–2 notes to seed, `OCT+` for a new song, `OCT-` to continue it.

The four knobs on the KOMPANIA page:

- **Komp Lev:** the accompaniment's level. `0` switches the kompania off.
- **Instrument:** the instrument — `Kithara` (warm and deep, the default) or `Baglamas` (one octave higher, much brighter, with a very short chop). The screen shows which one is selected.
- **Chop Dens:** how busy the chops are — higher values add more chops between the group starts.
- **Komp Damp:** how much each chord is damped — higher values cut the chord shorter, like a palm coming down on the strings.

Turning **Komp Lev**, **Instrument** or **Komp Damp** plays one preview chop at once with the new setting, even while the sequencer is stopped, so you can hear the change immediately. The kompania plays only on a rebetiko song, whatever engine the Synth 2 lead is using; outside a rebetiko song it stays silent. The kompania lives on the Synth 2 channel together with the bouzouki, in the background; Synth 1 plays only the following bass, so isolating/soloing Synth 1 leaves just the bass and muting Synth 2 silences bouzouki and kompania together. The bottom line of the KOMPANIA page says whether it will speak in playback — `KOMPANIA ON`, `KOMPANIA READY: PLAY`, or `KOMPANIA OFF` with the reason (`LEVEL 0`, `SYN2 MUTED`, `NOT REBETIKO`, `OTHER PATTERN`) — because the preview chop sounds even when playback accompaniment cannot. Generating or continuing a rebetiko song brings the 808, 303A, Synth 1 and Synth 2 to the song’s pattern, so the melody, bass and kompania cannot be left behind on another pattern. Rebetiko songs saved with older versions are recognised when the project loads and gain the kompania right away, with no need to regenerate them. The kompania settings are saved with the project.

The **Synth 1 bass follows the harmony** too: it plays the root of each group's harmony, with the fifth at the tail/push of the bar. When you continue the song with `OCT-`, the bass is retuned to the new harmony while keeping its rhythm. Outside a rebetiko song, Synth 1 is unchanged.

---

## 6. PLUCK string instruments

Synth 2 has a third engine, `PLUCK`: four synthesized string instruments — no samples. The sound is a Karplus-Strong plucked string with body resonance, double courses, pick noise and tremolo.

To select an instrument, go to Synth 2 and turn the first knob (`Engine`) to `PLUCK`; the page becomes `PLUCK` and the second knob (`Instrument`) picks the instrument:

| Instrument | Sound |
|---|---|
| Bouzouki | the default — medium body, long decay |
| Tzouras | one octave up, sharper |
| Baglamas | one octave up, tighter and shorter |
| Kithara | one octave down, deep and long |

Five settings: `Body` and `Pick` on the `PLUCK` page, `Damp`, `Sustain` and `Volume` on the `STRING` page. Your PLUCK tweaks are saved with the project and restored when it loads.

---

## 7. BREAK loops and groove

BREAK provides two loop choices (`LOOP A`, `LOOP B`), eight slices and the `LOOPS`, `SOUND`, `GROOVE`, `RETRIG` and `MORE` pages described in section 1.5.

Groove settings affect slice selection and repetition. Retrigger choices are `2X`, `3X`, `4X` and `8X`.

No step-by-step live slice-assignment instructions are included because that behaviour has not been fully verified in the checkpoint.

---

## 8. MIDI

Default MIDI channels are:

| Part | MIDI Channel |
|---|---:|
| 808 | 10 |
| 303A | 1 |
| SYNTH 1 | 2 |
| SYNTH 2 | 3 |
| BREAK | 4 |

Each part can be assigned a different channel or set to `OFF` in `GLOBAL` MIDI settings.

The recorded `GLOBAL → MIDI` options are:

- `CLOCK OUT`
- `NOTES OUT`
- MIDI channel per part
- `CC OUT`: `OFF`, `KNOBS` or `ALL`
- `MIX MIDI CH`: channel 1–16 or `OFF`

---

## 9. MIX, FX and GLOBAL

### 9.1 MIX

The `MIX PARTS` page provides, per part:

- `Level`
- `Pan`
- `Rev`
- `Dly`

There is also a separate `808 MIX` page for drum tracks and a `MASTER` page.

In MIX, `HOME + black key` mutes the corresponding channel. Full details of every MIX subpage are not included in this guide version.

### 9.2 FX

FX pages include `REVERB` and `DELAY`, with additional settings in their respective lists. Numeric ranges and a complete parameter list are not included because they are not part of the verified information set for this checkpoint. Pressing FX a third time opens the `PERFX` performance-effects page, and a fourth time `PERFX2`; see section 10. The reverb and delay returns (`RvLvl`, `DlLvl`) are on the main knobs of the `REVERB` page, and `DlLvl` is also on the `DELAY` page (0.2.13-beta).

### 9.3 GLOBAL

The `GLOBAL` groups are:

- `MIDI`
- `AUDIO`
- `KEYS AND SCREEN`
- `PROJECT`
- `SYSTEM`

Recorded options:

- **AUDIO:** `OUTPUT` (`NORMAL`/`LOUD`), `USB AUDIO` (`FOLLOWS KNOB`/`FULL`)
- **SYSTEM:** `PERFORMANCE` (section 11.2), `2ND CORE` (`ON`/`OFF`, takes effect on next power-on), `ABOUT CAMEL GROOVE` (version, memory and CPU), `BATTERY`
- **KEYS AND SCREEN:** `LIGHTS` (`OFF`/`ON`/`KEYS`), `KEY SOUND` (`STOPPED`/`ALWAYS`), `THEME` (`GREEN`/`AMBER`/`CYAN`/`RED`/`MONO`, default `CYAN`)
- **PROJECT:** `SAVE PROJECT`, `AUTOSAVE` (`ON`/`OFF`), `CLEAR PATTERN`, `FACTORY RESET`

**Screen colour:** A new project, a factory reset and a first visit to the emulator start in `CYAN` (the boot logo is cyan too). If a theme is already saved on your FM-1 — or in the emulator's saved browser project — it is kept after upgrading; switch it once under `GLO → KEYS AND SCREEN → THEME → CYAN` and it will be remembered. The 808 accent follows the theme: in `CYAN` the whole 808 page (and the 808 on HOME, SONG, FX and MIX) is cyan, with red kept only for indicators such as REC and warnings; `AMBER` keeps the original look (amber text, red grid).

Use destructive clear or reset actions only when you are certain you intend to change project data.

---

## 10. PERFX performance effects

Press `FX` three times: `REVERB` → `DELAY` → `PERFX`. The eight white keys are effects (their names are shown on screen); the black keys play one-shot drums. PERFX works everywhere — on everything playing at the time (rebetiko, techno, 303, break, all together), in all parts and on all pages.

| Key | Effect | What it does |
|---|---:|---|
| 1 | ECHO | delay swells (feedback + level) while held |
| 2 | FREEZE | delay holds (sustains) while held |
| 3 | FILTER | low-pass DJ filter while held |
| 4 | BREAK | drums only while held |
| 5 | HALF | every second step (half time) while held |
| 6 | GATE | short notes (staccato) while held |
| 7 | FILL | one-bar drum fill, once — plays to the end of the bar |
| 8 | REPEAT | drums repeat (stutter) while held |

All effects are momentary (hold the key → it happens, release → it goes back), except `FILL`, which plays one bar. `ECHO` is a dub throw: the melodic parts are thrown into a loud, decaying delay. `FREEZE` cuts the delay input and sustains what the loop already holds. `FILTER` is a DJ drop to about 900 Hz with resonance, swept, not a muffle.

Press `FX` once more for `PERFX2` (new in 0.2.13-beta): white keys 1–4, momentary, over the whole system; the black keys still play one-shot drums. Nothing from `PERFX` was removed.

| Key | Effect | What it does |
|---:|---|---|
| 1 | ROLL | the last 16th note loops (beat-repeat) while held |
| 2 | TAPE | tape stop: the sound winds down while held, spins back up on release |
| 3 | TRANCE | trance gate: the sound chops on the 16th-note grid while held |
| 4 | RISER | a rising sweep (tone + noise) grows while held, decays on release |

---

## 11. SONG and PERF

### 11.1 SONG

SONG organizes five independent pattern slots:

- 808
- 303A
- SYNTH (Synth 1)
- SYNTH2
- BREAK

Available actions include `Insert`, `Delete` and `Clear Song`, with repeat settings from `x1` to `x8`. Each new bar repeats the previous one; the first bar is populated with the current sequence patterns.

**Known item requiring confirmation:** The checkpoint records a display discrepancy in the BAR pages: the first page repeats `PART_808`, while the second displays `Synth2` and `Break` and does not show `Synth1`. Therefore, this guide does not claim a definitive BAR-page layout.

### 11.2 PERF

The `PERF` section includes:

- `STALLS` (`ON`/`OFF`)
- `Performance Test`

The Performance Test runs for 15 seconds and displays `LOAD`, `PEAK` and `DROPOUTS`. When `STALLS` is enabled, `FETCH`, `READ` and `WRITE` are also displayed.

---

## 12. Saving, compatibility and notes

`SAVE` saves the project. `GLOBAL → PROJECT` also contains `SAVE PROJECT` and `AUTOSAVE` (`ON`/`OFF`).

Flash compatibility: CAMEL GROOVE supports FM-1 units with Puya P25Q80 (JEDEC ID 0x856014) or UCUN UC25HQ80 (JEDEC ID 0xB36014). Other flash IDs are not confirmed as compatible.

Over USB, the FM-1 shows up on the computer as a MIDI device called `Camel Groove FM-1`.

If the saved settings are damaged, Camel Groove falls back to its default settings (including the `CYAN` theme) and your 32 patterns stay exactly as saved. Only a project that itself cannot be read resets everything.

**Emulator:** The browser emulator shows the blue transparent FM-1 with a large screen that fills its square, running the same firmware. A first visit starts in `CYAN`; a saved browser project keeps its saved theme. For the screen reader options see section 13: use your own screen reader — this page's voice is not included.

This is the English beta working manual. It does not include firmware installation instructions and does not claim to document every function. BREAK live slicing, the complete SONG BAR-page layout and detailed FX/MIX parameters remain candidates for later additions after confirmation. Sections 5, 6 and 10 cover REBETIKO generation with the KOMPANIA accompaniment, PLUCK string instruments and PERFX performance effects; sections 13 and 14 cover the screen reader and screen mirroring.

---

---

## 13. Screen reader announcements

CAMEL GROOVE has no voice of its own. Instead, it sends short text messages over USB-MIDI to the external **FM-1 Screen Reader** page, which speaks them aloud through your computer. This helps if the screen is hard to read, or if you want to hear what changes while you play.

You need a computer, a USB data cable, and Chrome, Edge or Opera. This does not work on a phone or in Safari, because they do not support Web MIDI for this use.

1. Connect the FM-1 to the computer with a USB data cable (not a charge-only cable) and switch it on.
2. Open the FM-1 Screen Reader page in Chrome, Edge or Opera: <https://charlesvestal.github.io/fm1-reader/>
3. Press **Connect** on the page.
4. If the browser asks for permission to use MIDI devices, allow it. If it asks which device, choose `Camel Groove FM-1`.
5. Choose a voice on the page, if it offers one, or use your own screen reader if the page offers that option.
6. Keep the page open while you play. The voice comes from the computer's speakers or headphones, not from the FM-1.

What you hear: the name of the page when you move to another page, the parameter name and value when you turn a knob, and other changes shown on the screen — for example, the REBETIKO, KOMPANIA and PLUCK pages are announced by name. The announcements are in English, using the same words as the screen.

In the browser emulator, choose **Your own screen reader** if you already use one. **This page's voice** is not included, so the emulator does not speak by itself.

If you hear nothing: check that the cable is a data cable and the FM-1 is switched on; reload the page and press **Connect** again; make sure the MIDI permission is allowed and `Camel Groove FM-1` is the selected device; and check the computer's volume.

---

## 14. Screen mirroring: your FM-1 screen on your computer

CAMEL GROOVE can show the FM-1 screen itself, exactly as it is, large on your computer screen, while you work the physical buttons and knobs on the FM-1. This is different from the screen reader in section 13: there you *hear* the screen spoken; here you *see* it, big. Both live side by side on the home page, under "Your FM-1 screen on your computer".

You need a computer, a USB data cable, and Chrome, Edge or Opera. This does not work on a phone or in Safari, because they do not support Web MIDI for this use.

1. Connect the FM-1 to the computer with a USB data cable (not a charge-only cable) and switch it on.
2. Open the mirroring page in Chrome, Edge or Opera: [camel-x0x.netlify.app/mirror](https://camel-x0x.netlify.app/mirror/)
3. Press **Connect** on the page.
4. If the browser asks for permission to use MIDI devices, allow it. If it asks which device, choose `Camel Groove FM-1`.
5. Keep the page open while you play. The picture follows the FM-1 screen: press a button or turn a knob on the FM-1 and you see the change on the computer.

What to expect from the speed: since 0.2.12-beta the mirror is much faster, in playback and in the menus. A button press or a knob turn shows almost at once, even while the sequencer is playing; changing page fills in quickly, over about half a second at most; the playhead and meters follow smoothly without the picture freezing, though still not as fluidly as video. The boot logo is not mirrored, because USB is not up yet while it shows.

Nothing is sent while the page is closed: with no mirroring page open, the FM-1 sends no screen data at all, so a DAW on the same port sees nothing extra. If you unplug the cable or close the page, mirroring stops by itself; open the page and press **Connect** again to restart it.

Smoother in 0.2.13-beta: on a real computer the mirror could still stutter, because not every computer/cable takes the screen data as fast as it is sent. The FM-1 now adapts: if the computer falls behind, it sends smaller pieces, less often, and skips stale picture parts instead of queueing them — so the picture follows what is on the screen now, without seconds of lag, and speeds back up by itself when the computer keeps up. Fast-moving parts (meters, playhead) update at a calmer rate on purpose; button presses and knob turns still show at once.

Faster in 0.2.12-beta: the FM-1 now sends only the parts of the screen that actually changed, and the page redraws only those parts, so the picture no longer freezes or crawls during playback. Install 0.2.12-beta (with a backup first) to get the full speed-up; the faster page alone already helps a little with older firmware.

Fixed in 0.2.11-beta: in 0.2.10-beta the mirroring page connected but showed a black picture, because it decoded the screen data wrongly. The page now decodes it correctly, so the picture appears; that page fix alone works with 0.2.10-beta already installed, and the 0.2.11-beta firmware also cleans up a rare boundary that could reset the picture's colours.

If you see nothing: check that the cable is a data cable and the FM-1 is switched on; reload the page and press **Connect** again; make sure the MIDI permission is allowed and `Camel Groove FM-1` is the selected device; and close other MIDI apps that may be holding the port.

---

## 15. Reference and attribution

This is an independently written user guide for **CAMEL GROOVE by JiannisCamel**. It describes the CAMEL GROOVE instrument layout and controls recorded for this build; it is not the upstream X0X manual and should not be used as a substitute for documentation matching another firmware version.

The upstream X0X project maintains its original manual online:

- [Upstream X0X manual](https://charlesvestal.github.io/fm1-x0x/manual/)
- [Upstream X0X source repository](https://github.com/charlesvestal/fm1-x0x)

The upstream manual was consulted as a technical reference for the general FM-1/X0X control environment. This guide's wording has been independently written and its CAMEL GROOVE-specific descriptions are based on the project's 19 November 2026 master checkpoint. Upstream X0X identifies its software as **GPL-3.0-only**; distribution of firmware derived from it must preserve the applicable licence notices and provide the corresponding source as required by that licence. The project's credits and licence bundle are published with this release — see the [licences page](../../licenses/).

---

**CAMEL GROOVE by JiannisCamel**  
M-VAVE FM-1 · English Beta Edition
