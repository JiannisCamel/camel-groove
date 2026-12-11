# CAMEL GROOVE by JiannisCamel
## User Guide — English Beta Edition

**Edition:** Beta
**Version:** 0.2.5-beta
**Device:** M-VAVE FM-1

---

## Contents

1. Instrument layout
2. Panel controls
3. Sequencer and patterns
4. TB-3PO melodic generation
5. REBETIKO generation
6. PLUCK string instruments
7. BREAK loops and groove
8. MIDI
9. MIX, FX and GLOBAL
10. PERFX performance effects
11. SONG and PERF
12. Saving, compatibility and notes
13. Reference and attribution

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

### 1.3 SYNTH 1 — FM Bass

SYNTH 1 is a dedicated FM bass instrument. It is not a second general-purpose VA/FM synthesizer.

Its eight factory presets are:

1. `Deep Round`
2. `Pure Sub`
3. `Acid Bite`
4. `Rubber FM`
5. `Reese Drive`
6. `Pluck Bass`
7. `Dark Growl`
8. `Long Sub`

The actual controls shown by the SYNTH 1 interface are:

- **BASS:** `Bass` (preset selector), `Harmonics`, `Bite`, `Growl`
- **ENVELOPE:** `Attack`, `Decay`, `Sustain`, `Release`
- **OUTPUT:** `Volume`

**Important:** The underlying FM DSP also uses parameters such as Ratio, Index and Feedback. These are not the macro controls shown by the dedicated SYNTH 1 bass interface. For device operation, use the labels listed above.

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
- **ARP:** opens TB-3PO. If already there, it advances to the next page — from the 808, pressing ARP again from TB-3PO opens the REBETIKO page (section 5). It is available on the 808 and melodic parts.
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

**Length note:** `LENGTH` ranges from 1 to 16 per step page. The checkpoint also refers to multiple pages and a possible total extension to 64 steps, but the exact page-navigation behaviour is not documented here as definitive.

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
- `OCTS`: octave range, with a maximum displayed value of 2.

Generation follows the selected density and scale. Root notes are favoured on some strong beats.

### 4.2 SCALE

The `SCALE` page includes:

- `ROOT`: root note, C through B.
- `SCALE`: scale selection.
- `OCTAVE`: base octave, with a maximum value of 4.
- `MUTATE`: mutation setting, 0–16.

The recorded starting values are `DENS` 70, `ACCENT` 40, `SLIDE` 25, `OCTS` 2, `ROOT` A, `SCALE` Minor and `OCTAVE` 1.

Available scales are:

| Label | Scale |
|---|---|
| `MIN` | Minor |
| `PHRY` | Phrygian |
| `HARM` | Harmonic Minor |
| `MPEN` | Minor Pentatonic |
| `DOR` | Dorian |
| `MAJ` | Major |

0.2-beta adds a seventh scale, **Hijaz**, also used by the REBETIKO generator (section 5).

### 4.3 Generate and Mutate

`Generate` creates a new line using the current settings. `Mutate` re-evaluates about 25% of the steps, potentially changing whether a step plays or changing its note. The operation preserves the selected `ROOT` and `SCALE`. If generation produces no active note, the first step is forced to be a note.

The approximately 25% figure describes internal algorithm behaviour; it is not a selectable UI value. The `MUTATE` screen setting ranges from 0 to 16.

---

## 5. REBETIKO generation

REBETIKO is the 0.2-beta addition: it writes a complete zeibekiko song by itself, or continues from notes you play. It lives on the generator pages (`V_GEN`): from the 808, press `ARP` to open TB-3PO, then press `ARP` again to reach the REBETIKO page.

- **Rhythm:** zeibekiko 9/8 (2+2+2+3), 18 steps. Kick on the group starts (steps 1, 3, 5, 7), snare on the push, closed hi-hat in between, tom at the end.
- **Mode:** Hijaz (new seventh scale; also available in TB-3PO, section 4.2). The first song in an empty melody uses Hijaz.
- **Melody:** plays on Synth 2 (bouzouki); **bass:** the root on the group starts, on Synth 1.
- **OCT+:** new song. If the 303A line has notes, `OCT+` asks first — `NEW REBETIKO SONG? / CLEARS THE 303A LINE` (`SEL`: yes, `HOME`: no). The question stays until you answer; there is no timeout. `SEL` writes the new song and clears the 303A line; `HOME` cancels and changes nothing, and your seed notes stay. With an empty 303A line, `OCT+` writes a new song immediately.
- **OCT-:** continue/mutate — changes some notes and drums, keeps the start of the phrase.
- **Seed:** play 1–2 notes on the keys before generating. The first note sets the key (for example D gives a song in D), and the phrase starts from those notes; the same input always gives the same song. With no notes played, it creates on its own.
- **Knobs on the REBETIKO page:** `DENS` (density), `ROOT` (key), `SCALE` (scale), `MUT` (how much it changes).

**Notes:**

- Pressing `OCT+` automatically switches Synth 2 to `PLUCK` / Bouzouki, so the song sounds as intended. You can change instrument afterwards from Synth 2 (section 6).
- The **303A line is cleared** when a new rebetiko song is generated (after confirmation, see above) — the rebetiko is its own song, not a layer over an acid line. If you change your mind after generating, `HOME + REC` (Undo) brings the old line back.
- Generation changes the open pattern. Press `SAVE` to keep it.

---

## 6. PLUCK string instruments

Synth 2 has a third engine, `PLUCK`: four synthesized string instruments — no samples. The sound is a Karplus-Strong plucked string with body resonance, double courses, pick noise and tremolo.

To select an instrument, go to Synth 2 → `ENGINE` page → turn the first knob to `PLUCK` → the second knob picks the instrument:

| Instrument | Sound |
|---|---|
| Bouzouki | the default — medium body, long decay |
| Tzouras | one octave up, sharper |
| Baglamas | one octave up, tighter and shorter |
| Kithara | one octave down, deep and long |

Five settings, on the `PLUCK` and `STRING` pages: `Body`, `Pick`, `Damp`, `Sustain`, `Volume`.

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

FX pages include `REVERB` and `DELAY`, with additional settings in their respective lists. Numeric ranges and a complete parameter list are not included because they are not part of the verified information set for this checkpoint. Pressing FX a third time opens the `PERFX` performance-effects page; see section 10.

### 9.3 GLOBAL

The `GLOBAL` groups are:

- `MIDI`
- `AUDIO`
- `KEYS`
- `PROJECT`
- `SYSTEM`

Recorded options:

- **AUDIO:** `OUTPUT` (`NORMAL`/`LOUD`), `USB AUDIO` (`FOLLOWS KNOB`/`FULL`)
- **SYSTEM:** `2ND CORE` (`ON`/`OFF`, takes effect on next power-on), `ABOUT CAMEL GROOVE`, `BATTERY`
- **KEYS:** `LIGHTS` (`OFF`/`ON`/`KEYS`), `KEY SOUND` (`STOPPED`/`ALWAYS`), `THEME` (`GREEN`/`AMBER`/`CYAN`/`RED`/`MONO`)
- **PROJECT:** `SAVE PROJECT`, `AUTOSAVE` (`ON`/`OFF`), `CLEAR PATTERN`, `FACTORY RESET`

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

All effects are momentary (hold the key → it happens, release → it goes back), except `FILL`, which plays one bar.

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

This is the English beta working manual. It does not include firmware installation instructions and does not claim to document every function. BREAK live slicing, the complete SONG BAR-page layout and detailed FX/MIX parameters remain candidates for later additions after confirmation. Sections 5, 6 and 10 cover the 0.2-beta additions (REBETIKO generation, PLUCK string instruments and PERFX performance effects).

---

## 13. Reference and attribution

This is an independently written user guide for **CAMEL GROOVE by JiannisCamel**. It describes the CAMEL GROOVE instrument layout and controls recorded for this build; it is not the upstream X0X manual and should not be used as a substitute for documentation matching another firmware version.

The upstream X0X project maintains its original manual online:

- [Upstream X0X manual](https://charlesvestal.github.io/fm1-x0x/manual/)
- [Upstream X0X source repository](https://github.com/charlesvestal/fm1-x0x)

The upstream manual was consulted as a technical reference for the general FM-1/X0X control environment. This guide's wording has been independently written and its CAMEL GROOVE-specific descriptions are based on the project's 19 November 2026 master checkpoint. Upstream X0X identifies its software as **GPL-3.0-only**; distribution of firmware derived from it must preserve the applicable licence notices and provide the corresponding source as required by that licence. The project's credits and licence bundle are published with this release — see the [licences page](../../licenses/).

---

**CAMEL GROOVE by JiannisCamel**  
M-VAVE FM-1 · English Beta Edition
