# CAMEL GROOVE by JiannisCamel
## User Guide — English Beta Edition

**Edition:** Beta
**Version:** 0.2.69-beta
**Device:** M-VAVE FM-1

New in 0.2.69-beta — techno-rebetiko remix: a Greek track remixed with techno. The kick is a continuous four-on-the-floor under the zeibekiko 9/8 and hasapiko 2/4, with a synthesized darbuka/toumbeleki (DUM/TEK membrane voice, no samples) on top; the Latin kit (conga/clave/maracas) and cowbell are gone from techno-rebetiko. The bouzouki always leads in front (approved sound untouched), intro and ending play the full theme, and in the middle (build/drop) fast tracks breathe with sparser bouzouki notes. Fast Greek tracks are a little slower now, never above 130 BPM (106–130 by world); already-slow tracks are not slower. Saved patterns keep their old sound; the same CG-R code makes the new remix track, not exactly the 0.2.67 one. Techno and breakbeat are unchanged.

**Firmware identity:** `FM-1_302` (Camel Groove's own fixed identity from 0.2.45; older Camel Groove releases reported a version-coded `FM-1_9000…` identity)

---

## Contents

1. Instrument layout
2. Panel controls
3. Sequencer and patterns
4. TB-3PO melodic generation
5. TECHNO REBETIKO generation and KOMPANIA accompaniment
6. PLUCK string instruments
7. HOME: JAM, MIXER, SONG
8. MIDI
9. MIX, FX and GLOBAL
10. PERFX performance effects
10A. One-shot sounds (1-SHOT)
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
| **SYNTH 3** | Preset synthesizer: 8 presets, 64-step lane |

The 909 is not an active instrument in CAMEL GROOVE. Since 0.2.19 there is no BREAK part and no loop/sample player: SYNTH 3 is fully synthesized, like the rebetiko instruments.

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

After the track pages there is a **KIT** page with one knob, `ACCENT` — how much louder the accented steps are (the kit's accent depth, not its level; the kit level is the 808 channel in the mixer). LT, MT and HT can switch between Tom and Conga. RS switches between Rim and Claves, and CP between Clap and Maracas. Alternate sounds retain their own settings. CH chokes OH.

### 1.2 303A

303A is the acid bass voice. Since 0.2.21 a new project starts it
**sweet and round** — tamed resonance and envelope sweep, a gentle
accent and a little Soft drive instead of the old screaming RAT acid —
so it sits with techno and techno rebetiko; turn `Reso` and
`EnvMod` up and the acid bite is still there. Saved projects keep
their own 303 settings exactly. Its sound pages are:

- **TONE:** `Cutoff`, `Reso`, `EnvMod`, `Decay`
- **VOICE:** `Accent`, `Wave`, `Drive`, `Slide`
- In the `SEL` list (**MORE**): `Tune`, `Volume`, `DrvTyp`, `AccDec`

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
9. `Dub Stab` (0.2.37, hand-pick only: techno AUTO does not draw it)

**VA pages and parameters:**

- **SYNTH:** `Engine`, `Preset`, `Cutoff`, `Reso`
- **ENVELOPE:** `Attack`, `Decay`, `Sustain`, `Release`
- **VOICE:** `OscMix`, `Detune`, `Volume`, `Pulse`

**FM presets:**

1. `FM Rumble Bass`
2. `Metallic Stab`
3. `Acid FM`
4. `Digital Rave`
5. `Soft Clang`
6. `Sub FM`
7. `FM Lead`
8. `Hard Digital`

**FM pages and parameters:**

- **FM:** `Engine`, `Preset`, `Ratio`, `Index`
- **FM TONE:** `Feedback`, `Attack`, `Decay`, `Sustain`
- **ENVELOPE:** `Release`, `Volume`

SYNTH 2 has its own VA/FM/PLUCK engine selector and separate preset banks for VA and FM; the PLUCK instruments are described in section 6.

### 1.5 SYNTH 3 (new in 0.2.19, replacing BREAK)

SYNTH 3 is the fifth part: a preset synthesizer that works in both
worlds of CAMEL GROOVE — techno and techno rebetiko. Two detuned
oscillators, a sine sub and FM into a resonant filter; no samples.

1. Turn `ALGO` to **SYNTH 3** (the fifth part, shown as `S3` on HOME).
2. Press `EDIT` once. Check the title: **SYNTH**.
3. Turn **knob 1 (`PRESET`)** to choose a preset (0.2.61). The presets
   are **not** on the white keys any more: the screen says
   `KNOB 1: PRESET - WHITE: STEPS`, and the white keys keep their normal
   job — they are the pattern's steps, and a step switches on or off
   **the moment you press the key** (section 3.2).

| Knob 1 position | Preset | Character |
|---|---|---|
| 1 | ACID LEAD | detuned saw lead, resonant filter envelope |
| 2 | TECHNO PAD | electronic chord pad (chords work) |
| 3 | TECHNO STAB | short bright stab |
| 4 | ACID LINE | narrow resonant acid line, MOD = glide |
| 5 | TECHNO PLUCK | short electronic synth pluck |
| 6 | ROLLING BASS | sustained rolling bass |
| 7 | TECHNO BASS | tight sub punch |
| 8 | CHORD STAB | bright electronic chord stab |

The knobs on the **SYNTH** page are **knob 1 `PRESET`**, **knob 2
`CUTOFF`**, **knob 3 `RESO`** and **knob 4 `ENV`** (filter-envelope
amount); `MOD` (each preset's own character: detune, FM bite, glide…)
and `LEVEL` are in the `SEL` list (**MORE**). Centre (64) is the preset
as designed. Knob values are **remembered per preset** and saved with
the project.

**SYNTH 3 second page — `FILTER`.** On the SYNTH 3 part, press
`EDIT` again to open its second page, titled `FILTER`: knob 1
`FILTER` (the channel DJ filter, centre off), knob 2 `MOD`, knob 3
`REV` (reverb send), knob 4 `DLY` (delay send) — so you can open
the sound up or push it into the effects without leaving the part.
The first page keeps `PRESET` / `CUTOFF` / `RESO` / `ENV`. Turn a
knob and you hear the change at once (preview note, below); the
values are saved with the project and are global — never written
as a p-lock or motion lane.

**You hear every turn at once (0.2.61).** Turning the SYNTH 3 preset,
`CUTOFF`, `RESO`, `ENV` or `MOD` plays a short **preview note**
(about 0.35 s) with the new setting, so the change is audible even
where the lane is sparse or quiet; the preset previews on every
change, the continuous knobs are throttled while you sweep. The same
preview note plays when you turn SYNTH 2's engine, instrument, `Body`,
`Pick`, `Damp`, `Sustain`, `Volume` or DJ `FILTER` (section 6).
Preset and filter knobs are **global**: they are never written as a
p-lock or a motion lane, and turning one clears any old lane for that
knob in this pattern (a preset change also clears the recalled knobs'
lanes), so **the playing pattern follows the knob immediately** — it
no longer keeps the old sound while only the preview changes.

The lane is a full melodic lane like the others: **64 steps** on `SEQ`
(`OCT+`/`OCT-` move between step pages 1–16, 17–32, 33–48, 49–64),
held-step editing, keyboard/free-play, recording, p-locks, probability,
and the TB-3PO generator on `ARP` (`OCT+` new line, `OCT-` mutate;
Hijaz by default). One-shots and the 16 performance effects work over it
as over every part.

---

## 2. Panel controls

### 2.1 Panel buttons

The panel labels are:

`FX`, `SEL`, `ENV`, `LFO`, `EDIT`, `GLO`, `HOME`, `SAVE`, `ARP`, `SEQ`, `PLAY`, `REC`, `OCT-`, `OCT+`.

- **HOME:** press once and check the title: **JAM** (also the boot page). Press HOME again: **MIXER**. Press HOME again: **808 MIX**, the 808 faders (ALGO picks the drum track, knob 1 its volume; white keys 1–16 are the one-shots and every black key 1–11 throws the last sound (TRIPLET, CLIMB, FALL, RISER, DOWN, LONG, PUSH, STUTTER, BOUNCE, WAVE, ROLL — no PERFX here, they live on the FX button's PERFX page); tap `OCT+` alone for patterns 17–32). Press HOME again: **SONG** (the P1 bars table). Press HOME again: back to **JAM**. In a list or question, it acts as Back/Cancel.
- **SEL:** opens the current screen as a list. In a list, it executes the selected action; in a question, it selects Yes.
- **EDIT:** on PART, advances to the next sound page. From other screens, it selects the PART view; from MIX, it first selects the current mix part.
- **ARP:** opens the generator pages and advances through them. On a melodic part: `GENERATE`, then `SCALE` (TB-3PO, section 4). On the 808, press ARP once and check the title (**808 GROOVE**), press ARP again (**REBETIKO**), again (**KOMPANIA**) — section 5. JAM is the first HOME page (section 5.2).
- **FX:** opens the FX pages straight on `PERFX` (section 10); press FX again for `REVERB`, again for `DELAY`.
- **GLO:** opens or closes GLOBAL.
- **SEQ:** opens SEQ settings or advances to the next page.
- **PLAY:** starts or stops playback.
- **REC:** arms/cancels the REC LOOP **on every page** (section 10A; on JAM, knob 1 does the same). Pattern recording is unchanged where it already lived.
- **SAVE:** on the **JAM** page, tap `SAVE` once to keep a favourite copy of the track in the next empty pattern and save the project (section 5.2); it never overwrites a pattern. On every other page `SAVE` saves normally. It also acts as a modifier for pattern-copy and editing commands. `GLOBAL → PROJECT` includes `SAVE PROJECT`.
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

**A step switches on or off the moment you press its white key
(0.2.61)** — on every instrument: the 808 drum tracks and the 303A,
SYNTH 1, SYNTH 2 and SYNTH 3 lanes. Press once and the step is on;
press the same key again and it is off. You no longer have to let go
quickly for the change to count. Holding the step and turning a knob
still edits it (note/gate/accent/slide, or a p-lock): the step comes
back on for the edit, exactly as before.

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

TB-3PO creates and mutates melodic lines for `303A`, `SYNTH 1`, `SYNTH 2` and `SYNTH 3`. On the 808 the same `OCT+`/`OCT-` keys generate and mutate an 808 groove instead (the **808 GROOVE** page).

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
| `OUSAK` | Ousak dromos |
| `RAST` | Rast dromos |
| `SABAH` | Sabah dromos |
| `HIJKAR` | Hijazkar dromos |

The seventh scale, **Hijaz** (`HIJ`), is also used by the REBETIKO generator (section 5).

### 4.3 Generate and Mutate

`Generate` creates a new line using the current settings. `Mutate` re-evaluates about 25% of the steps, potentially changing whether a step plays or changing its note. The operation preserves the selected `ROOT` and `SCALE`. If generation produces no active note, the first step is forced to be a note.

The approximately 25% figure describes internal algorithm behaviour; it is not a selectable UI value. `MUTATE` sets how often TB-3PO mutates the line by itself: every 1–16 bars, or `OFF`.

---

## 5. TECHNO REBETIKO generation and KOMPANIA accompaniment

REBETIKO writes a complete song by itself, or continues from notes you play. Since 0.2.19 it is **techno rebetiko**, not plain rebetiko: the rebetiko melody, kompania and bouzouki play over a techno groove, the sounds intermingled, while the zeibekiko feel stays. It lives on the generator pages (`V_GEN`): from the 808, press `ARP` once and check the title (**808 GROOVE**), press `ARP` again to reach the REBETIKO page, and `ARP` once more for the KOMPANIA page (section 5.1).

- **Rhythm (0.2.21: the techno beat leads):** generating sets a drawn **106–130 BPM by world (PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO DUB 106–112, HASAPIKO ACID 124–130)** (AUTO variety) — a techno tempo, not a zeibekiko pace — and the rebetiko follows it. Zeibekiko 9/8 (2+2+2+3), 18 steps, with the techno groove in charge: four-on-the-floor kick on the group starts (steps 1, 5, 9, 13) **and on the last group's push (step 17)**, so the floor never limps through the long group; snare/clap backbeat on steps 5 and 13, the zeibekiko push on 17, closed hi-hat with breathing holes (never under an open hat), open hi-hat on the offbeats. The 9/8 grouping rides on top in the accents and the melody. The INTRO keeps the kick/hat pulse under a sparse melody; the ENDING thins out. Exception since 0.2.60: HASAPIKO ACID plays true hasapiko 2/4 — a 16-step phrase, dum on every beat, tek on beat 2, tek-a lift on the offbeats; melody, bass and kompania follow the 2/4. The other worlds stay zeibekiko 9/8.
- **Mode:** Hijaz (`HIJ`, the seventh scale; also available in TB-3PO, section 4.2). The first song in an empty melody uses Hijaz and leaves `HIJ` selected, unless a dromos (`OUSAK`/`RAST`/`SABAH`/`HIJKAR`, after `HIJ` on the SCALE knob) was chosen first — then OCT+ generates in that dromos. On JAM, the 15th white key draws a random world and a random dromos instead (section 5.2); OCT+ here respects the dromos you chose.
- **Melody:** plays on Synth 2 (bouzouki), with the kompania accompaniment underneath (section 5.1); **bass:** on Synth 1, rolling with breathing gaps (group starts only in the INTRO/ENDING) and following the harmony — each group's chord root, the fifth at the tail/push (step 17); **techno layers:** 303A answers with a sparse Hijaz offbeat line and SYNTH 3 (techno synth layer) stabs behind the strings.
- **OCT+:** new song. If the pattern has notes and is not already a techno-rebetiko song (for example an techno track), `OCT+` asks first — `NEW TECHNO REBETIKO? / CLEARS THIS PATTERN` (`SEL`: yes, `HOME`: no), even when the 303A lane is empty. The question stays until you answer; there is no timeout. With an empty pattern, or on a techno-rebetiko song, `OCT+` writes a new song immediately.
- **OCT-:** continue/mutate — never asks; the 303A/SYNTH 3 techno layers are re-derived from the mutated harmony. The first two steps stay as the phrase's anchor; some melody notes move within the scale (the rhythm stays), the drums change a little, and the Synth 1 bass is retuned to the new harmony, keeping its rhythm.
- **Seed:** play 1–2 notes on the keys before generating. The first note sets the key (for example D gives a song in D) and becomes the new root; the phrase starts from those notes, and each generation still varies. With no notes played, it creates on its own.
- **Knobs on the REBETIKO page:** `DENS` (melody density), `ROOT` (key), `SCALE` (scale), `MUTATE` (`OFF`, or auto-mutate the melody every 1–16 bars).
- **Scale:** the scale on screen is the scale that plays (`MIN` is natural minor, `MAJ` is major; `HARM` plays as natural minor in REBETIKO).

**Notes:**

- Since 0.2.30, `OCT+` on the REBETIKO page **respects your knobs** — `ROOT`, `DENS`, tempo, your chosen instruments, kompania and mixer stay as you set them. Since 0.2.37 the song **opens on the INTRO and stays there** (AUTO off): press `PLAY`, it loops the intro, and you call THEME/ANSWER/ENDING from JAM when you are ready — or switch AUTO on (the 5th white key) and it advances by itself. Only the very first song on an empty melody switches Synth 2 to `PLUCK` / Bouzouki for you. The one-press track (the 15th white key on the JAM page) draws root, tempo and instruments itself and seats the mixer, and likewise opens and holds the intro.
- The **303A and SYNTH 3 lanes are rewritten** when a new techno-rebetiko song is generated (after confirmation, see above). If you change your mind after generating, `HOME + REC` (Undo) brings the old lines back.
- Generation changes the open pattern. Press `SAVE` to keep it.

### 5.1 KOMPANIA accompaniment and the following bass

New in 0.2.7-beta, a rebetiko song gets a **kompania**: a second synthesized voice — no samples — that plays short chord chops under the bouzouki, in the zeibekiko 9/8 rhythm. The chords follow the song's Hijaz harmony and melody live, so if you edit the melody, the accompaniment follows it.

The kompania has its own page, **KOMPANIA**, next to REBETIKO: from the 808, press `ARP` once and check the title (**808 GROOVE**), `ARP` again for the REBETIKO page, and `ARP` once more for KOMPANIA. The keys and `OCT+`/`OCT-` work there exactly as on the REBETIKO page: play 1–2 notes to seed, `OCT+` for a new song, `OCT-` to continue it.

The four knobs on the KOMPANIA page:

- **Komp Lev:** the accompaniment's level. `0` switches the kompania off.
- **Instrument:** the instrument — `Kithara` (warm and deep, the default) or `Baglamas` (one octave higher, much brighter, with a very short chop). The screen shows which one is selected.
- **Chop Dens:** how busy the chops are — higher values add more chops between the group starts.
- **Komp Damp:** how much each chord is damped — higher values cut the chord shorter, like a palm coming down on the strings.

Turning **Komp Lev**, **Instrument** or **Komp Damp** plays one preview chop at once with the new setting, even while the sequencer is stopped, so you can hear the change immediately. The kompania plays only on a rebetiko song, whatever engine the Synth 2 lead is using; outside a rebetiko song it stays silent. The kompania lives on the Synth 2 channel together with the bouzouki, in the background; Synth 1 plays only the following bass, so isolating/soloing Synth 1 leaves just the bass and muting Synth 2 silences bouzouki and kompania together. The bottom line of the KOMPANIA page says whether it will speak in playback — `KOMPANIA ON`, `KOMPANIA READY: PLAY`, or `KOMPANIA OFF` with the reason (`LEVEL 0`, `SYN2 MUTED`, `NOT REBETIKO`, `OTHER PATTERN`) — because the preview chop sounds even when playback accompaniment cannot. Generating or continuing a rebetiko song brings all five parts to the song’s pattern, so the melody, bass and kompania cannot be left behind on another pattern. Rebetiko songs saved with older versions are recognised when the project loads and gain the kompania right away, with no need to regenerate them. The kompania settings are saved with the project.

The **Synth 1 bass follows the harmony** too: it plays the root of each group's harmony, with the fifth at the tail/push of the bar. When you continue the song with `OCT-`, the bass is retuned to the new harmony while keeping its rhythm. Outside a rebetiko song, Synth 1 is unchanged.

### 5.2 JAM sections and AUTO — live sections, or a whole track by itself (0.2.18)

**JAM** is the first HOME page and the boot page: press `HOME` once and
check the title: **JAM**. The black keys **1–5** open and close the five
channels (808, 303A, SYNTH 1, SYNTH 2, SYNTH 3); seed notes are played on
the REBETIKO and KOMPANIA pages. A generated song is now an arrangement: the motif (**THEME**) is
stored in the melody lane's steps 19–36 and its **ANSWER** in steps 37–54
(you can edit them there), and the playing window (steps 1–18) is the
section you call. Nothing plays a fixed song by itself unless you switch
AUTO on.

1. Generate a song (`OCT+` on REBETIKO), or press the **15th white key** on JAM for a
   whole **techno rebetiko** track (it asks first — `CLEARS THIS
   PATTERN` — if the pattern has notes and is not already rebetiko).
2. Press `PLAY`.
3. the **1st white key** INTRO (sparse), **2** THEME (the motif), **3** ANSWER,
   **4** ENDING (the cadence home). The section lands at the next bar
   line, never mid-bar; the screen and the key LED show what is playing
   and what is queued. the **6th white key** is a fill bar.
4. the **5th white key** switches **AUTO** on/off: the arrangement evolves by itself
   (intro → theme → answer → ending → theme → answer, then it loops,
   with fills), like a full track. The intro is **4 bars** and it
   builds in order — never straight to the full part. Call any section by hand, or press **5** again, or stop —
   you are in charge again at once. A generated track does **not**
   switch AUTO on by itself (0.2.37): it opens on the intro and
   holds it until you move.
5. the **14th white key** makes a whole **techno** track in this pattern
   and plays its **intro loop** (it asks first if the pattern has
   notes and is not already techno). Each press draws a style —
   **acid, dub, ethnic, minimal or modulation** (ethnic is only a
   Hijaz colour on the 303; minimal is sparser and more repetitive,
   and in modulation the movement of the filters and modulation
   carries the track — the notes stay sparse while the sound keeps
   evolving) — and the whole cast: drums, the acid 303 line, Synth 1
   bass, the Synth 2 stab and the SYNTH 3 pad/chord layer, with no
   string sounds and no kompania. Since 0.2.42 the Synth 2 stab
   changes on every track: it draws a rhythmic figure (16 two-bar
   figures, silent and sparse ones included; dub sparse and dark,
   minimal and modulation sparser), a pitch scheme in a lower register and a sound
   (Hard Saw, Acid Pulse, Resonant Stab, Rave PWM, Sub Square, Short
   Pluck, and Dub Stab in dub), with low per-track reverb/delay
   sends — a dry techno stab, not the same echo tail everywhere.
   The three synthesizers (Synth 1 + Synth 2 + SYNTH 3) are drawn
   as one of 16 matched cast combinations per style, so all
   three play and fit each other. The INTRO holds until you call
   BUILD/DROP/BREAK by hand (the 2nd, 3rd and 4th white keys), or switch AUTO on with the
   5th white key for the sequence. On a techno track the 1st to 4th white keys are
   INTRO/BUILD/DROP/BREAK. `OCT+` on JAM regenerates the current
   kind: a new techno track on a techno track, a new rebetiko
   song on a rebetiko song, a new breakbeat track on a breakbeat
   track (asking first before clearing another genre, as the 14th,
   15th and 16th white keys do). `OCT-` makes a variation of the
   current kind: a new techno or breakbeat variation, or
   continue/mutate the rebetiko theme as before.
6. the **16th white key** makes a whole **breakbeat** track in this
   pattern (new in 0.2.61) and plays its **intro loop** (it asks
   first — `NEW BREAKBEAT TRACK? / CLEARS THIS PATTERN` — if the
   pattern has notes and is not already breakbeat). The
   drums are **broken, not four-on-the-floor**: a syncopated kick
   around a backbeat snare, driving hats and, on the harder tracks,
   ghost snares, toms and clap/rim colour. Over them sit the 303
   line, a syncopated Synth 1 bass that follows the broken kick,
   SYNTH 3 stab answers and the **Prodigy-style synth voice on
   SYNTH 2**, seated **about 9 dB lower by mixer level only**
   (SYNTH 2 mixer 49 on aggressive tracks, 61 on soft ones) — its
   riff and character are unchanged, only its level, so the drums,
   303, bass and SYNTH 3 are all heard beside it. Each press draws
   **aggressive** about 60% of the time (**132–139 BPM**, denser
   drums and riff; the banner says `BREAKBEAT`) or **soft** about
   40% of the time (**124–131 BPM**, fewer kicks, hats on 8ths, no
   ghost snares, everything sparser and cleaner; the banner says
   `BREAKBEAT SOFT`) — it is not always fast and aggressive. The
   1st to 4th white keys are INTRO/BUILD/DROP/BREAK, the 5th is
   AUTO and the 6th is FILL, exactly as on a techno track, and the
   intro holds until you move. `OCT+` on JAM makes a new breakbeat
   track on a breakbeat track; `OCT-` makes a variation that keeps
   the aggressive or soft style. **Nothing is locked:** the
   generator only seats the cast when the track is made — afterwards
   the Prodigy voice is yours to change like any other sound: turn
   SYNTH 2's **knob 2 (`Instrument`)** or its engine to pick another
   instrument, and its filter on the **STRING page, knob 4
   (`FILTER`, the DJ low/high-pass)**; every turn plays a preview
   note and the playing pattern follows at once (sections 1.5 and 6).
7. **Your own sections:** call a section on JAM
   (white 1–4: INTRO / THEME / ANSWER / ENDING in rebetiko, INTRO /
   BUILD / DROP / BREAK in techno/breakbeat), then edit or record
   notes/drums on the part pages while it plays. Your changes are
   stored per section as MIDI/note events — never audio — saved
   with the pattern and the project, and they come back every time
   you call that section; a `*` on the JAM section box marks a
   section that carries your notes. AUTO plays them in order
   INTRO → THEME → ANSWER → ENDING (techno: INTRO → BUILD → DROP →
   BREAK). Honest limit: the pattern holds **36 note events total**
   across the four sections in its existing spare bytes — enough
   to make each section yours, not four whole new patterns; beyond
   that the oldest other-section edits drop first. This limit is
   deliberate: no extra RAM, no pattern-format change, old patterns
   untouched.
8. **Longer melody:** every new generated track — techno,
   breakbeat or rebetiko — runs the full **4 bars** (64 steps;
   72 zeibekiko steps in rebetiko), and the lead melody walks a
   longer arc over the four bars instead of repeating one bar:
   bar 1 states the phrase, bar 2 answers it, bar 3 opens it,
   bar 4 turns it home to the root. Each genre's own lead carries
   it — bouzouki in techno-rebetiko, the 303 in techno, the
   Prodigy riff in breakbeat (no bouzouki outside rebetiko).
   MODULATION is the exception: its phrase repeats exactly while
   the generated filter lane moves. Old saved patterns keep the
   loop length they were saved with. Your section edits play over
   every bar of the arc.

**Effects on the JAM keys (0.2.61).** The one-shots have left the JAM
page: the **white keys 7–13** and the **black keys 6–11** are
performance effects. **Your choice: tap a key once and the effect latches on, tap it
again and it goes off — or hold the key down and the effect is
on while you hold it, let go and it is off.** (The FX `PERFX`
page keeps hold + double-tap latch, section 10.) Leaving the JAM page switches them all off.

| Key | Effect |
|---|---|
| White 7 | `ECHO` |
| White 8 | `DUB` |
| White 9 | `DRIVE` |
| White 10 | `CRUSH` |
| White 11 | `LOW` |
| White 12 | `HIGH` |
| White 13 | `SUB` |
| Black 6 | `PHASER` |
| Black 7 | `FLANGE` |
| Black 8 | `CHORUS` |
| Black 9 | `TREMOLO` |
| Black 10 | `PAN` |
| Black 11 | `PITCH` |

`SPRING`, `BAND` and `SHIMMER` stay on the FX `PERFX` page only.
Black keys 1–5 still open and close the five channels (and
`SEL` + black 1–5 still locks a part). One exception: while the
REC LOOP is armed or recording, the white keys are the one-shots
again so they can be recorded, black 6–8 throw the last sound and
black 9–11 stay effects (section 10A).

**Song code (0.2.57; breakbeat codes in 0.2.61).** A track made with
the 14th (TECHNO), 15th (REBETIKO) or 16th (BREAKBEAT) white key shows
its code at the bottom of the JAM page, e.g. `CG-4821 TECHNO` or
`CG-B4821 BREAKBEAT`. The same code makes the same track again. On
the device: go to the JAM page, hold `SEL`, press the four digits on
the white keys (the 1st white key is 1, the 10th white key is 0),
let go of `SEL`, then press the **14th white key for techno**, the
**15th white key for techno rebetiko** or the **16th white key for
breakbeat**. In the emulator, open `emu/?seed=CG-T4821` for techno,
`emu/?seed=CG-R4821` for techno rebetiko or `emu/?seed=CG-B4821` for
breakbeat. A variation (`OCT-`), a song from your seed notes, or your
own edits are not in the code.

**Every generate press is a different track.** Generating draws the
whole cast from a seed: tempo (techno rebetiko by world — PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO DUB 106–112, HASAPIKO ACID 124–130 BPM; techno
by style — dub 118–124, acid 126–132, minimal 122–128, ethnic
124–130 BPM, modulation 124–131 BPM (Energy is no longer generated; old Energy patterns still play); breakbeat aggressive 132–139, soft 124–131 BPM),
root/key, SYNTH 3, Synth 1 and Synth 2 presets
(rebetiko stays on the plucked strings — bouzouki, tzouras, baglamas
or kithara; techno is electronic VA/FM + SYNTH 3 TECHNO
STAB/ACID LEAD/ACID LINE/TECHNO PAD/CHORD STAB, with no strings
and no kompania),
kompania (rebetiko only), 303 knob settings,
the 808 kit's character, drum groove, swing, the section form and
the loop length (always the full 4 bars — 64 steps, 72 in zeibekiko — with the lead melody walking a longer arc over the four bars instead of repeating one bar; old saved patterns keep their saved length). Two
presses in a row no longer sound like the same track. Seed notes still
set the root when you play them.

**Balance and stereo (0.2.43).** A generated TECHNO track seats
itself from the factory defaults first (drum levels, tune, decay,
sends, kit level, SYNTH 3 level, reverb), so a track you tweaked by
hand cannot leak into the next one; then the drawn cast and kit
character go on top. Levels are rebalanced by measurement: drums a
little down, the 303 and SYNTH 3 up, the Synth 2 stab present but
not on top, and the master compressor gentler (less makeup, higher
threshold) so the limiter is not engaged all the time. The delay is
wider and Synth 2 / SYNTH 3 sit left and right, so a TECHNO track
uses the stereo field instead of sitting in the middle. In the
ethnic style SYNTH 3 draws a non-chord preset (ACID LEAD, ACID LINE
or TECHNO PLUCK), so no minor chord fights the Hijaz colour on the
303. `OCT-` is genre-safe: on the REBETIKO or KOMPANIA page over a
techno track it warns and changes nothing (vary techno from the JAM
page), and on an empty pattern it says there is no song yet instead
of mutating nothing. Section edits are remembered up to **36 edits
in total** across the four sections; beyond that the store keeps a
fair share from every section (the section you are editing keeps
the largest share), so no section can silently eat the others.

**Worlds and a random dromos (0.2.58).** The 15th white key on JAM no
longer makes Hijaz every time: each press draws a random **world** and
a random **dromos** (HIJ, OUSAK, RAST, SABAH, HIJKAR). The screen shows
both with the song code, for example `SMYRNA HIJKAR CG-8563`, and the
same code remakes the same world, dromos and track. The worlds are
seatings of tempo, density, kompania and instruments: **PIRAEUS**
124–128 BPM, **SMYRNA** 116–121 BPM and sparser, **ZEIBEKIKO DUB**
106–112 BPM, slow and sparse, **HASAPIKO ACID** 124–130 BPM, dense
with the 303 in front (true hasapiko 2/4 drums since 0.2.60, a 16-step phrase — melody, bass and kompania follow the 2/4). To choose the
world yourself:

1. Press `HOME` once. Check the title: **JAM**.
2. Hold `SEL` down.
3. Hold the **1st white key** for PIRAEUS, the **2nd** for SMYRNA,
   the **3rd** for ZEIBEKIKO DUB or the **4th** for HASAPIKO ACID,
   and keep holding.
4. The screen says `HOLD: SMYRNA` (for example) and the track is
   made in that world, in its own dromos (PIRAEUS Hijaz, SMYRNA Rast,
   ZEIBEKIKO DUB Ousak, HASAPIKO ACID Sabah). Let go.

A short tap of `SEL` + white key still types a song-code digit,
exactly as before; only holding makes a world.

**Quality, variety and one-shot level (0.2.58).** Both generators seat
their instruments and levels per instrument drawn. Synth 2 draws its
preset together with filter/envelope/FX shaping (cutoff, resonance,
attack, decay, sustain, release, detune, pulse width, reverb/delay
sends, pan) per style, so the same preset sounds different on every
track — more sounds without new presets. Intro, build/theme,
drop/answer and break/ending each draw their turnaround (rhythm,
positions, contour) per track, so the ending does not play the same
turnaround every time; only the last hit home on the root always
stays. The 16 one-shots are normalised into one level family and play
at the same level as the playing track, not louder and not quieter.

**Variety, banner and protections (0.2.59).** Generated tracks vary
more: worlds and dromoi really change from track to track, and each
dromos phrases, harmonises and cadences in its own voice. When you
generate, the blue banner shows the kind — TECHNO ACID, DUB, MINIMAL,
ETHNIC or MODULATION, `BREAKBEAT` or `BREAKBEAT SOFT` (0.2.61), or the world
and dromos for techno rebetiko (for example `SMYRNA HIJKAR`) — and
stays about 2.6 seconds; the song code stays in the footer. The CPU
guard steps down smoothly one level at a time, kompania keeps the
right strings when voices are limited, and one-shots never exceed
their voice limit.

**Favourite copy on JAM (0.2.55).** When a track you like is playing:

1. Press `HOME` once. Check the title: **JAM**.
2. Tap `SAVE` once (a short tap, not a hold).
3. Read the screen: `FAVOURITE SAVED -> P<n>` means the whole track was copied into the next empty pattern `P<n>` and the project was saved. If the save has to wait until playback stops, the screen says `FAVOURITE -> P<n> AT STOP`. Every tap takes the next empty pattern after the current one, so tapping SAVE again copies into the following empty pattern. If every pattern is full, it says `SAVED (NO EMPTY PATTERN)` (or `NO EMPTY: SAVES AT STOP` while playing) and only saves the project.

A favourite copy never overwrites anything: it only ever goes into an empty pattern. On every other page, tapping `SAVE` saves the project normally, exactly as before.

**Techno styles.** TECHNO now draws five styles, each with
its own 303 filter character and density: ACID (bright, biting;
rolling, syncopated or driving phrases; about one in five runs
faster, 134–138 BPM), DUB (dark, sparse, long slides), ETHNIC
(Hijaz colour), MINIMAL (darkest, sparsest) and the new MODULATION:
a complex 303 phrase that repeats exactly while its filter sweeps
by itself over two bars. The sweep is one generated motion lane on
the 303 cutoff, saved and copied with the pattern; a lane you
recorded yourself is never overwritten, and if the motion pool is
full the banner says `MODULATION: MOTION FULL` and the track plays
without the sweep. Breakbeat riffs vary in their second bar and the
303 steps aside under the guitar's chord moves.

**Hybrid generation (0.2.65).** Hybrid generation in all three genres — TECHNO, TECHNO-REBETIKO, BREAKBEAT. A small mechanism of our own learns the movements of each track's own theme at generation time and answers them: the ANSWER melody in techno-rebetiko, and the second bar of the 303 in techno and breakbeat. Sounds and levels are also seated at generation, so a new track starts balanced. Honestly stated: this is AI-assisted hybrid procedural generation — not a neural network trained on songs, and no model or code from anyone else; everything runs on the device itself, with no samples. Boot recall is fixed: at switch-on the first pattern plays with its own instruments, and the final Camel Groove logo now shows on the device screen. Saved patterns keep their sound — older patterns play as before, and patterns born with the new generation remember their own sound seating when you come back to them. Please note: the same CG code will not sound exactly as it did in 0.2.66 (nor in 0.2.64) — theme, drums and rhythm stay, but the intro/ending, the answer and the sound/level seating change. Saved patterns are safe and play as before.
**Intro/ending and hybrid (0.2.67).** In all three genres the INTRO and ENDING (techno/breakbeat INTRO and BREAK) differ every time a track is generated — no two tracks open or close quite the same. The hybrid reads the build — the full THEME/BUILD part, not the sparse intro — and answers it gradually across the track, choosing and tweaking fitting sounds and filters as it goes, with clean, balanced mixer levels.


**Patterns remember their instruments (0.2.64).** A pattern generated with 0.2.64 or later remembers its own instruments, mixer, kit and effects: switch from a techno-rebetiko pattern to a breakbeat pattern and back, and each plays with its own cast — bouzouki stays bouzouki, the breakbeat synth stays itself — without reselecting the genre first. Preset changes you make on a pattern (Synth 1, Synth 2, Synth 3 presets) are kept with that pattern. Patterns saved with older versions keep the saved sound as before; they do not gain remembered instruments. Knob tweaks beyond presets (cutoff, sends and the like) are not kept per pattern. Changing genre on JAM always asks first now — `CLEARS THIS PATTERN` (`SEL`: yes, `HOME`: no) — including techno to breakbeat and breakbeat to techno; pressing the same genre again does not ask. Behind the bouzouki, the kompania is always guitar or baglamas, even in old saved projects.

The black keys 1–5 on JAM open and close the five channels; seed notes are played on the REBETIKO/KOMPANIA pages. Sections rewrite the
playing window's drums/bass/melody from the stored theme, so edits to the
window are replaced at the next section call — edit the stored theme
(steps 19–36) to keep them. AUTO is a performance state, not saved; the
arrangement itself is saved with the pattern. In SONG playback the song's
bars decide and sections are off.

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

Five settings: `Body` and `Pick` on the `PLUCK` page, `Damp`,
`Sustain` and `Volume` on the `STRING` page — and, since 0.2.61,
**knob 4 on the `STRING` page is `FILTER`**, SYNTH 2's DJ
low/high-pass filter (centre is off, left low-pass, right high-pass),
so the filter is under your hand on the same page. Turning the
engine, the instrument, `Body`, `Pick`, `Damp`, `Sustain`, `Volume`
or `FILTER` plays a short preview note with the new setting, and
these knobs are global — never a p-lock or motion lane — so the
playing pattern follows the turn immediately (section 1.5). Nothing
here is locked by a generator: a generated track (breakbeat
included) only seats its cast when it is made; afterwards you can
change SYNTH 2's instrument, engine and filter freely. Your PLUCK
tweaks are saved with the project and restored when it loads. Since
0.2.55 the bouzouki and baglamas string pots are cleaner — only
those two instruments' pots changed.

---

## 7. HOME: JAM, MIXER, SONG

HOME gathers the live pages. Press `HOME` once: **JAM** (sections, AUTO,
TECHNO on the 14th white key, REBETIKO on the 15th, BREAKBEAT on the 16th (far right, lit);
white 7–13 and black 6–11 are tap/hold effects (one tap latches); black
keys 1–5 open/close the channels — section 5.2). Press `HOME`
again: **MIXER**, the whole mixer. Press `HOME` again: **808 MIX**,
the 808 faders (ALGO picks the drum track; knob 1 is its volume,
knobs 2–4 pan/reverb/delay; white keys 1–16 are the one-shots and
every black key 1–11 throws the last sound — TRIPLET, CLIMB, FALL,
RISER, DOWN, LONG, PUSH, STUTTER, and BOUNCE, WAVE, ROLL on black
9–11 so no key is empty. There are no PERFX on this page; the sixteen
performance effects live on the FX button's PERFX page. Tapping
`OCT+` alone still chooses patterns 17–32, so you can jam from HOME's
third press). Press `HOME` again: **SONG**, the P1 bars
table. Press `HOME` again: back to **JAM**. Turning `SELECT` on HOME
also walks its pages: JAM, MIXER, 808 MIX, PERFORM (patterns; knobs `TEMPO`,
`SWING`, master `FILTER` and `PUMP`), 1-SHOT and 1-SHOT REC.

1. Press `HOME` once. Check the title: **JAM**.
2. Press `HOME` again. Check the title: **MIXER**.
3. Press a black key **1–5** once to pick that channel (808, 303A,
   SYNTH 1, SYNTH 2, SYNTH 3). The screen shows whose knobs they are.
4. Press the **same black key again** to mute that channel; press it
   once more to bring it back. **Each pattern remembers its own
   closed channels** (and closed drum tracks): close drums and bass
   on P2, press `SAVE`, go back to P1 and they are open there; P2
   keeps them closed, also after switching the FM-1 off and on. That
   is how you build a song pattern by pattern. A favourite copy
   (JAM, tap `SAVE`) carries the track's mixer with it.

The four knobs set the picked channel: `LEVEL`, `FILTER`, `REV`, `DLY`.
`FILTER` is a DJ filter: centre is off, turn left for a low-pass closing
down, right for a high-pass opening up; the strip shows `LP`/`HP` while
it is on. White keys still choose patterns on this page. The same
channel controls are on the MIX `PARTS` page (black keys pick/mute the
same way; `PAN` is in that page's `SEL` list).

---

## 8. MIDI

Default MIDI channels are:

| Part | MIDI Channel |
|---|---:|
| 808 | 11 |
| 303A | 2 |
| SYNTH 1 | 3 |
| SYNTH 2 | 4 |
| SYNTH 3 | 5 |

Each part can be assigned a different channel or set to `OFF` in `GLOBAL` MIDI settings.

**MIDI clock out over USB (0.2.55).** To check or change it:

1. Press `GLO` once. Check the title: **GLOBAL**.
2. Open the `MIDI` group.
3. The first row is `CLOCK OUT USB`. It is `ON` by default: the FM-1 sends MIDI clock and start/stop over the USB cable, so a computer or another USB-MIDI device can follow its tempo. Turn it `OFF` there if you do not want clock sent.

The clock goes out over USB only. The TRS socket is MIDI in only — it never sends clock out.

The recorded `GLOBAL → MIDI` options are:

- `CLOCK OUT USB` (`ON` by default; USB only)
- `NOTES OUT`
- MIDI channel per part
- `CC OUT`: `OFF`, `KNOBS` or `ALL`
- `MIX MIDI CH`: channel 1–16 or `OFF`

---

## 9. MIX, FX and GLOBAL

### 9.1 MIX

The `MIX PARTS` page provides, per part, on the knobs:

- `LEVEL`
- `FILTER` (DJ low/high-pass, centre off)
- `REV`
- `DLY`

`PAN` is in the page's `SEL` list. Black keys 1–5 pick the channel, the
same key again mutes it — the same as the HOME MIXER (section 7).
MIDI: a part's DJ filter is CC 85 on its own channel; SYNTH 3's
CUTOFF/RESO/ENV/MOD/PRESET are CC 16/17/18/19/20 on its channel
(CUTOFF also answers CC 74, RESO CC 71).

There is also a separate `808 MIX` page for drum tracks and a `MASTER` page.

**Finding your way in MIX (fixed in 0.2.21):**

1. Press `LFO` once. Check the title: **PARTS**.
2. Turn `ALGO` right or left to choose the part: 808, 303A, SYNTH 1,
   SYNTH 2, SYNTH 3 — it cycles, so one more click right from SYNTH 3
   is the 808 again, and one click left from the 808 is SYNTH 3. You
   stay on **PARTS**; the screen and a screen reader name the part.
3. Turn `SELECT` right once. Check the title: **808 MIX** — the drum
   tracks. Turn `ALGO` to choose the instrument (BD, SD, LT … CY, OH,
   CH, cycling), or press its black key **1–11**. The page does not
   change; the four knobs are that instrument's LEVEL/PAN/REV/DLY.
4. Turn `SELECT` right once more. Check the title: **MASTER**. One
   more click right cycles back to **PARTS**; `SELECT` left goes the
   other way round.

In MIX, `HOME + black key` also mutes the corresponding channel.

### 9.2 FX

Press `FX` once and check the title: **PERFX**, the 16 performance effects (section 10). Press `FX` again: **REVERB** — knobs `DECAY`, `TONE`, `REV RETURN` (how much reverb comes back) and `DLY RETURN` (how much delay comes back). Press `FX` a third time: **DELAY** — knobs `TIME`, `FEEDBACK`, `DLY RETURN` and `TAPE` (left: clean digital delay; right: tape, wearing more as you turn). More settings are in the `SEL` list, under their screen names: `REV LOW CUT`, `DLY LOW CUT`, the delay `TONE`, and `PING WIDTH` (the ping-pong width).

### 9.3 GLOBAL

The `GLOBAL` groups are:

- `MIDI`
- `AUDIO`
- `KEYS AND SCREEN`
- `PROJECT`
- `SYSTEM`

Recorded options:

- **MIDI:** first row `CLOCK OUT USB` (`ON` by default; clock out over USB only — the TRS socket is MIDI in only and sends no clock)
- **AUDIO:** `OUTPUT` (`NORMAL`/`LOUD`), `USB AUDIO` (`FOLLOWS KNOB`/`FULL`)
- **SYSTEM:** `PERFORMANCE` (section 11.2), `2ND CORE` (`ON`/`OFF`, takes effect on next power-on), `ABOUT CAMEL GROOVE` (version, memory and CPU), `BATTERY`
- **KEYS AND SCREEN:** `LIGHTS` (`OFF`/`ON`/`KEYS`), `KEY SOUND` (`STOPPED`/`ALWAYS`), `THEME` (`GREEN`/`AMBER`/`CYAN`/`RED`/`MONO`, default `CYAN`)
- **PROJECT:** `SAVE PROJECT`, `AUTOSAVE` (`ON`/`OFF`), `CLEAR PATTERN`, `FACTORY RESET`

**Screen colour:** A new project, a factory reset and a first visit to the emulator start in `CYAN` (the boot logo is cyan too). If a theme is already saved on your FM-1 — or in the emulator's saved browser project — it is kept after upgrading; switch it once under `GLO → KEYS AND SCREEN → THEME → CYAN` and it will be remembered. The 808 accent follows the theme: in `CYAN` the whole 808 page (and the 808 on HOME, SONG, FX and MIX) is cyan, with red kept only for indicators such as REC and warnings; `AMBER` keeps the original look (amber text, red grid).

Use destructive clear or reset actions only when you are certain you intend to change project data.

---

## 10. PERFX performance effects

Press `FX` once: it opens straight on `PERFX` (then `REVERB`, then `DELAY`). The sixteen white
keys are effects, in four rows of four (their names are shown on screen in
a grid); black keys **1–11** still play the 808 drum tracks. The effects work on
everything playing at the time — rebetiko, techno, 303, SYNTH 3, all
together. The layout is new in 0.2.17-beta (the 0.2.15 REPEAT/WASH/FREEZE/
REVERSE/TAPE/RISER/STAIRS/GATE are gone); LOW, HIGH, FLANGE, BAND and DUB
keep their smooth 0.2.16 moves, and every new effect likewise glides in
and out musically — nothing steps abruptly.

**How they play:** hold a white key and the effect fades in; let go and it
fades back out. **Double-tap** a white key to **latch** its effect on —
it stays until you tap that key once more. Effects stack: hold or latch
several together (for example `LOW` + `SUB`, or `ECHO` + `SPRING`).
Leaving the page switches everything off. The four knobs are live:
**WET** (how strong every effect is), **TONE** (filter corners, drive and
crush colour), **DEPTH** (modulation / drive / sub strength) and
**SPACE** (echo / spring / shimmer amount). They are performance
settings, not saved with the project. The key LEDs show what is on; a
latched effect blinks.

| Keys | Effects |
|---|---|
| 1–4 | `ECHO` dotted-eighth echo over the dry sound, `SPRING` spring-reverb boing (the bouzouki amp), `PHASER` sweeping allpass, `CHORUS` gentle stereo width |
| 5–8 | `LOW` deep low-pass sweep, `HIGH` thin bright high-pass sweep, `FLANGE` sweeping comb, `BAND` telephone band with drive |
| 9–12 | `SHIMMER` octave-up halo with an echo tail, `DRIVE` warm soft-clip fattening, `CRUSH` bit/sample-rate crunch, `DUB` the melodic parts thrown into a loud decaying delay |
| 13–16 | `TREMOLO` pulsing volume on the tempo, `PAN` auto-pan left/right, `PITCH` octave-up blend, `SUB` (SUB DROP) a sine falling 120 → 38 Hz, retriggered every beat while held |

**The same effects on JAM (0.2.61):** thirteen of these effects also
live on the JAM page — white keys 7–13 (`ECHO`, `DUB`, `DRIVE`,
`CRUSH`, `LOW`, `HIGH`, `SUB`) and black keys 6–11 (`PHASER`,
`FLANGE`, `CHORUS`, `TREMOLO`, `PAN`, `PITCH`) — but there they are
with the same behaviour as here: **hold the key and the effect
is on, let go and it is off; or tap once to latch it on, tap
again to switch it off — your choice**. `SPRING`, `BAND` and `SHIMMER` are on this
PERFX page only. Leaving JAM switches its effects off (section 5.2).

Notes: ECHO, SPRING, SHIMMER and DUB are added over the untouched dry
sound, so the kick and bass keep driving. Since 0.2.20 ECHO is a true
dotted-eighth on the send delay (it follows the tempo); DUB's WET/SPACE
glide instead of stepping; PITCH/SHIMMER really rise an octave;
SUB DROP follows the MASTER volume; and stacked effects pass a soft
ceiling so they do not clip harshly. Knob 0 means 0 (WET 0 = no
effect). Leaving the page switches held/latched effects off, and
leaving a one-shot page stops held repeats. All sixteen effects live here on the PERFX page (thirteen of them
also on JAM, tap/hold, since 0.2.61); HOME's 808 MIX page has
one-shot throw effects on its black keys instead (section 7).

## 10A. One-shot sounds (1-SHOT)

Sixteen synthesized performance loops — no samples — with a
techno-ethnic character, on the white keys of the pages whose keys
choose nothing. Nothing else changed: every page that chose patterns,
steps, notes or tracks still does exactly that. (Redesigned from the
ground up in 0.2.28: the previous set was one FM recipe with long
tails and sounded like bells, all the same. These are subtractive
loops — saw, pulse, square, sub, noise, membrane — with filter
envelopes, gates measured in sequencer steps, and no instrument
names or Hijaz phrases. The short-gesture rules are inspired by
RhinoTiger's one-shots; the sounds are our own.)

**Where they play**

| Page | White keys | Black keys |
|---|---|---|
| HOME `1-SHOT` (turn SELECT four clicks right from `JAM`) | sounds 1–16 | 1–8 throw the last sound |
| HOME `1-SHOT REC` (one more click right) | sounds 1–16 | 1–8 throw the last sound |
| MIX (all pages) | sounds 1–16 | PARTS: 1–5 still pick the part, 6–8 throw; 808 MIX: tracks as before; MASTER: 1–8 throw |
| FX `REVERB` and `DELAY` | sounds 1–16 | 1–8 throw |
| FX `PERFX` | the 16 effects (section 10) | one-shot drums, as before |
| HOME `MIXER` | patterns, as before | 1–5 pick/mute the channel (section 7) |
| HOME `808 MIX` | sounds 1–16 | 1–11 throw the last sound (TRIPLET…STUTTER, BOUNCE, WAVE, ROLL); tap `OCT+` alone patterns 17–32 (ALGO picks the fader track) |
| HOME `JAM` | 1–4 sections, 5 AUTO, 6 FILL, 7–13 tap/hold effects ECHO/DUB/DRIVE/CRUSH/LOW/HIGH/SUB, 14 TECHNO, 15 REBETIKO, 16 BREAKBEAT (far right, lit; section 5.2); knobs REC/BARS/PLAY/CLEAR (REC LOOP). While REC LOOP is armed/recording the white keys are the one-shots again | 1–5 open/close the channels; 6–11 tap/hold effects PHASER/FLANGE/CHORUS/TREMOLO/PAN/PITCH (while REC LOOP records: 6–8 throw, 9–11 effects) |
| HOME `PERFORM`, SONG, part/SEQ/REBETIKO/KOMPANIA pages | patterns / steps / seed notes, as before | mutes / tracks / seed notes, as before |

**The loops** (each a half-bar or one-bar loop with its own waveform,
register, rhythm and gate): 1 SUBDUB (layered sine sub, dub spacing), 2 KICKFIL
(drum fill: kick beats + double-kick at the bar's end), 3 ACID (saw
bass + octave layer, resonant filter), 4 ETHBASS (pulse bass with
flat-2/flat-6 accents), 5 STAB (offbeat chord stab), 6 DARKCHD (dark
square chord, long), 7 ARP (saw 16ths, minor arpeggio), 8 ETHARP
(thin pulse, syncopated, high), 9 PLUCK (round pluck, FM only in the
attack), 10 HOOK (square lead with vibrato), 11 PULSE (offbeat synth
chord, half-bar), 12 OCTARP (soft square 16ths alternating octaves,
half-bar), 13 SNRROLL (drum fill: snare roll accelerating into 32nds
at the bar's end), 14 TOMFILL (drum fill: descending toms), 15 HATFILL
(drum fill: hat bursts over a pitched layer, half-bar), 16 SWELL (slow
saw swell over the whole bar). Twelve are layered synth loops (main
waveform + aux layer + sub), four are drum FX fills with a synth body
underneath, so every one is audible over the playing track; levels
were seated in the mix, not just solo. **They follow the playing
song's root and scale (0.2.44):** over techno rebetiko they play in
Hijaz (major third, flat second — no minor third fighting the
bouzouki), over TECHNO in the generator's minor/dorian/phrygian
(Hijaz in the ethnic style), and over a pattern you wrote yourself
they read the key from the notes playing. Every pitched layer —
main note, chord tone underneath, tuned drum fills — lands in that
scale, held loops and the REC LOOP included: generate a new track
and they adapt at the next hit. Knob 2 on the `1-SHOT` page is ROOT:
`FOLLOW` takes the song's root and scale, or pick a root yourself
(the scale still follows, moved with your root). The `1-SHOT` knobs
are LEVEL, ROOT, REV and DLY (its reverb/delay sends); they are
performance settings and are not saved with the project.

**Playing them:** tap a white key and the loop plays once. While the
sequencer plays it starts on the nearest 16th note — press on the
beat and it sounds on the beat, press late in a step and it waits for
the coming one — so it is always in time, swing included; while
stopped it sounds at once. The loop knows the bar: patterns live in
bar coordinates and rotate to wherever the bar is when you press, so
STAB and PULSE always land on the offbeats and the drum fills always
fill the bar's end, whenever the key goes down (the first hit is at
most 3 steps after your quantized press; the long pads DARKCHD and
SWELL start at the press itself). Hold a white key and the loop repeats on the same swung grid,
evolving over an 8-repeat cycle: the filter opens and closes, the
strength breathes, the stereo place drifts, and arps/melodic loops
walk by scale degrees — bass and chord loops stay on the tonic, so
a held loop never wanders off the track under it. Let go and the
current loop finishes; let go in the gap after the last hit and the
next repeat never starts. Gates are measured in steps, so the loops
tighten and stretch with the tempo, and a new bass or top hit palms
the previous one down (choke).

**Throws (black keys 1–8)** play the last white sound you touched in a
rhythm, starting on the nearest 16th: 1 TRIPLET (3 hits in 2 steps),
2 CLIMB (8 hits up to the octave), 3 FALL (8 hits down), 4 RISER
(hits speed up and rise), 5 DOWN (hits slow down and fall), 6 LONG
(one hit, gate stretched), 7 PUSH (hits at steps 0, 3, 6, 10, 14, 15,
anticipating the bar), 8 STUTTER (8 fast hits, the last an octave
up). The transpose follows the sound, inside the song's scale: bass
lands on the root/fifth/octave, arps, melodic sounds and chords move
by scale degrees, and the drum fills keep their pitch (their tuned
body is in the scale too).

The screen shows the sixteen names on the `1-SHOT` page with the last
sound lit, the key lights show where the sounds and throws are, and a
screen reader announces the sound or throw by name.

**REC LOOP — record your throws into a loop (new in 0.2.21).** What you
play can repeat by itself, in time with the sequencer, for 1–4 bars:

Since 0.2.53 the REC LOOP knobs are on the **JAM** page itself — no
SELECT walk. (The old `1-SHOT REC` page stays: turn `SELECT` right five
times from JAM; the same four knobs work there.) Since 0.2.54 the red
`REC` switch does the same job on JAM: press it once to arm, press it
again to cancel the arm — or, while recording, to end the take early
and keep what you played. Knob 1 keeps working and shows the same
state. **The REC LOOP now works on every page:** press `REC` on the
page you are on to arm it there — you no longer have to go back to
JAM first — and the loop keeps playing when you change page. The
`BARS` / `PLAY` / `CLEAR` knobs stay on JAM (and on the `1-SHOT REC`
page). `HOME + REC` (Undo) and `SAVE + REC` (clear part) are
unchanged everywhere.
While the loop is armed or recording, the white keys are the
one-shots on **every** page (black 6–8 throw), wherever you are;
the key release always goes back to the one-shot that took the
press, even after the take ends or you change page. On part/seq/gen
pages `REC` keeps its pattern-recording job, unless a take is
running — then it ends the take. `HOME`/`SAVE` combinations keep
their jobs. The loop belongs to the track you played it over:
generating a new track or changing genre (white 14/15/16, a song
code, `OCT+`, or an `OCT-` variation) clears it by itself, so it
never plays over the next track. On the same track — sections,
fills, effects, page changes — it stays. It is session-only:
power off and it is gone.

1. Press `PLAY` once. Check: the sequencer is playing.
2. Stay on the page you are on, or press `HOME` once and check the
   title: **JAM** (the `BARS` knob is there).
3. On JAM, turn knob 2 (`BARS`) to the loop length you want: 1, 2, 3 or 4 bars
   (2 is the start value).
4. Press the red `REC` switch once — or turn knob 1 (`REC`) right once, to `ARM`. Check: the screen says
   `REC ARMED`, and a screen reader says it too. Recording starts by
   itself at the next bar line — you do not have to hit the downbeat.
5. When the screen says `RECORDING`, play the white keys 1–16 (the
   one-shots again while recording; black keys 6–8 throw the last
   sound, black 9–11 are the TREMOLO/PAN/PITCH effects, black 1–5
   still open/close the channels): taps, holds and throws all
   record, quantized to the 16th grid.
6. After the bars you chose, the loop plays back by itself with the
   sequencer (`LOOP PLAYING`) and the section keys return. Hands off:
   it repeats.
7. Knob 3 (`PLAY`): turn it left to `OFF` to mute the loop, right to
   `ON` to bring it back, in time. Knob 4 (`CLEAR`, turn right once)
   wipes it. Turning `REC` to `ARM` again records another layer over
   the loop (overdub); `CLEAR` first if you want a fresh loop.
   Turning `REC` back left while armed cancels the arm; while
   recording it ends the take early and keeps what you played.

The bottom line of the `1-SHOT REC` page shows the loop state, its
length and how many hits are stored (for example `LOOP PLAYING
2 BARS 12 HITS`), and the footer reminds you: `REC: ARM / PLAY THE
KEYS / LOOP REPEATS`. Many sounds can play at once — hold several
white keys together and they all record and replay together. If you
hold a sound live while the loop is also holding it (or the other way
round), letting go with one hand does not cut the other hold: the
repeats continue until both have let go (0.2.22).

The loop holds up to **96 events**; if it fills, the screen shows `FULL` and further hits are not stored — `CLEAR` and record again, or use fewer bars. The loop is a performance tool: it is **not saved** with the project
and is forgotten at power-off. Stopping the sequencer ends a recording
and keeps it; pressing `PLAY` again starts the loop from its top. A
hold records as a hold, so it replays evolving, not frozen.

---

## 11. SONG and PERF

### 11.1 SONG

Press `HOME` four times from elsewhere (JAM, MIXER, 808 MIX, then SONG) and check the title: **SONG** — the table of bars, each row showing the pattern (P1, P2, …) each part plays. SONG organizes five independent pattern slots:

- 808
- 303A
- SYNTH 1
- SYNTH2
- SYNTH 3

Available actions include `Insert`, `Delete` and `Clear Song`, with repeat settings from `x1` to `x8`. Each new bar repeats the previous one; the first bar is populated with the current sequence patterns.

The BAR pages are definitive (fixed in 0.2.20): page 1 is `BAR`, `808`, `303A`, `SYNTH 1`; page 2 is `BAR`, `SYNTH2`, `SYNTH 3`, `REPEAT`. Turn SELECT to move between the two pages.

### 11.2 PERF

The `PERF` screen shows how hard the FM-1 itself is working. To get
there, step by step:

1. Press `GLO` once. The **GLOBAL** list opens.
2. Turn `SELECT` right **18 clicks**, until `PERFORMANCE` is lit
   (under the `SYSTEM` header, near the end of the list). Check the
   lit row says `PERFORMANCE`.
3. Press `SEL` once. You are on the **PERF** screen.

It shows `CLOCK` (MHz) and `2 CORES` at the top; `LOAD` % (average),
`PEAK` % and `DROPOUTS`; below, each stage's share (`808`, `303A`,
`SYNTH 1`, `SYNTH 2`, `SYNTH 3`, `FX`, `MASTER`, `SEQ`, `MIX`) — the
808 and SYNTH 3 run on the second core, the rest on the first. Bottom
right, `GUARD L0`–`L3` and how often the overload guard engaged
(0.2.26): on dense tracks it first caps voices (one-shots, SYNTH 3,
kompania); at L2/L3 the PERF16 stack goes on a cost budget (0.2.28)
— a filter gesture, ECHO and DUB keep priority, cheap effects
(TREMOLO, PAN, SUB, CRUSH) may stay, and the heavy SPRING, SHIMMER
and PITCH are shed first, instead of letting the audio distort. Your
held/latched effects are not forgotten: they glide back when the
guard steps down. Knob 1
turns on `STALLS` (`FETCH`/`READ`/`WRITE`).

**PERF TEST** (15 seconds, three scenarios: `FACTORY LOOP`,
`ALL FIVE`, `WORST CASE` — the last is a dense AUTO-like load with
kompania, a SYNTH 3 pad, a PERFX effect stack and held one-shots):

1. From the **PERF** screen press `SEL` once. A list opens.
2. Turn `SELECT` right **1 click**, to `RUN PERF TEST`.
3. Press `SEL` once. It says `PERF TEST: 15 SECONDS` and plays by
   itself. Touch nothing (`HOME` or `PLAY` stops it).
4. When it says **`PERF TEST DONE`**, photograph the screen: the three
   scenarios with their percentage (the busiest core), peak in
   brackets and cycles/sample. That photo is the measurement.
5. Your project is untouched: patterns, sound, tempo and mutes come
   back as they were.

---

## 12. Saving, compatibility and notes

`SAVE` saves the project — on the JAM page a tap of `SAVE` also keeps a favourite copy of the track in the next empty pattern (section 5.2); on every other page it saves normally. `GLOBAL → PROJECT` also contains `SAVE PROJECT` and `AUTOSAVE` (`ON`/`OFF`).

**Upgrading to 0.2.19 or later — back up first.** BREAK is gone. Old projects
open fine: drums, 303A, Synth 1, Synth 2, song, motion lanes and sound
are kept; the BREAK lane becomes an **empty SYNTH 3 lane** and the mixer
DJ filters start off. What does not come back: BREAK patterns, loop
choices, slices and generator settings, and any loops you uploaded into
the sample slots (they stay in the device's flash, unused, but nothing
plays them; the upload page/tool no longer writes them). A `.x0b` backup
from an older version restores the same way. Once you save in 0.2.19 or later the
project is converted; keep your old backup if you might go back to an
older firmware.

Flash compatibility: CAMEL GROOVE supports FM-1 units with Puya P25Q80 (JEDEC ID 0x856014) or UCUN UC25HQ80 (JEDEC ID 0xB36014). Other flash IDs are not confirmed as compatible.

Over USB, the FM-1 shows up on the computer as a MIDI device called `Camel Groove FM-1`.

**Moving a project between the emulator and the FM-1 (.x0b file):**

Emulator to FM-1:

1. In the emulator, save your project first (`SAVE`), then use its **Export .x0b** button — a `.x0b` file downloads.
2. Connect the FM-1 by USB and stop playback on it.
3. Open the site's **Back up your project** page in Chrome or Edge and choose the `.x0b` file under **Restore**.
4. The FM-1 screen asks `RESTORE FROM USB?` — press `SEL` to restore (this replaces the project on the device), or `HOME` to cancel. A damaged file or a pulled cable changes nothing.

FM-1 to emulator: on the same backup page choose **Back up** to download the device's project as `.x0b`, then use **Import .x0b** in the emulator and confirm the replacement.

If the saved settings are damaged, Camel Groove falls back to its default settings (including the `CYAN` theme) and your 32 patterns stay exactly as saved. Only a project that itself cannot be read resets everything.

**Emulator:** The browser emulator shows the blue transparent FM-1 with a large screen that fills its square, running the same firmware. A first visit starts in `CYAN`; a saved browser project keeps its saved theme. For the screen reader options see section 13: use your own screen reader — this page's voice is not included.

This is the English beta working manual. It does not include firmware installation instructions and does not claim to document every function; detailed FX/MIX parameters remain candidates for later additions after confirmation. Sections 5, 6, 7 and 10 cover TECHNO REBETIKO generation with the KOMPANIA accompaniment, PLUCK string instruments, the HOME MIXER and PERFX performance effects; sections 13 and 14 cover the screen reader and screen mirroring.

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
2. Open the mirroring page in Chrome, Edge or Opera: [the mirroring page](../../mirror/)
3. Press **Connect** on the page.
4. If the browser asks for permission to use MIDI devices, allow it. If it asks which device, choose `Camel Groove FM-1`.
5. Keep the page open while you play. The picture follows the FM-1 screen: press a button or turn a knob on the FM-1 and you see the change on the computer.

What to expect from the speed: the FM-1 sends only the parts of the screen that changed, adapts to how fast your computer takes them, and skips stale picture parts instead of queueing them, so button presses and knob turns show quickly and the picture follows what is on the screen now. Fast-moving parts (meters, playhead) update at a calmer rate on purpose, and during playback the picture can still lag or stutter on some computers/cables — it is a playing aid, not video. Since 0.2.27 the stream no longer slows itself down when a computer takes a few milliseconds per USB transfer (that self-slowing was what froze playback mirroring); it sends at whatever rate the computer actually takes. In 0.2.46 the picture should move more smoothly during playback: fast-moving parts update more often, deferred parts are repaired sooner, and a backlog drains faster instead of arriving in bursts. In 0.2.47 a page change lands as one burst instead of trickling in strips, so the old page does not linger, and the viewer no longer redraws the whole picture for every new colour. In 0.2.48 the picture itself travels about a third lighter (repeated rows and recent colours in shorthand, narrower changed areas) and background repairs while playing are paced so they cannot steal speed from the playback updates, so PLAY and page changes should keep up better on computers that take the stream slowly, and a new page is shown whole after a brief hold instead of arriving in strips. In 0.2.49 the picture packs about a fifth smaller again (repeated shapes sent once and pointed to, near-identical shades sharing a colour), less picture waits in line ahead of a knob turn, a new page shows sooner and keeps arriving at full speed until it has landed, and a backlog travels in bigger parcels. In 0.2.50 a page change during PLAY lands whole: the viewer holds the old page until the new one has fully arrived and shows it at once, and meters/scope/playhead updates wait while it lands instead of stealing speed. The boot logo is not mirrored, because USB is not up yet while it shows.

Nothing is sent while the page is closed: with no mirroring page open, the FM-1 sends no screen data at all, so a DAW on the same port sees nothing extra. If you unplug the cable or close the page, mirroring stops by itself; open the page and press **Connect** again to restart it. If it stutters, note the diagnostic numbers under the picture (fps, KB/s, worst gap of the last 5 seconds — shown as "max gap (5s)" — desyncs, and the device counters CH/RF/RP/DF/RG/PL) while it happens and report them: RF climbing fast means the computer drains USB slowly, RP/DF climbing means the picture is coalescing, RG near 1024 means backlog on the device, and a large max gap with small counters points at the cable or computer. `__mirrorStats` in the browser console has the same numbers in full.

If you see nothing: check that the cable is a data cable and the FM-1 is switched on; reload the page and press **Connect** again; make sure the MIDI permission is allowed and `Camel Groove FM-1` is the selected device; and close other MIDI apps that may be holding the port.

---

## 15. Reference and attribution

This is an independently written user guide for **CAMEL GROOVE by JiannisCamel**. It describes the CAMEL GROOVE instrument layout and controls recorded for this build; it is not the upstream X0X manual and should not be used as a substitute for documentation matching another firmware version.

The upstream X0X project maintains its original manual online:

- [Upstream X0X manual](https://charlesvestal.github.io/fm1-x0x/manual/)
- [Upstream X0X source repository](https://github.com/charlesvestal/fm1-x0x)

The upstream manual was consulted as a technical reference for the general FM-1/X0X control environment. This guide's wording has been independently written and its CAMEL GROOVE-specific descriptions describe the 0.2.55-beta production build. Upstream X0X identifies its software as **GPL-3.0-only**; distribution of firmware derived from it must preserve the applicable licence notices and provide the corresponding source as required by that licence. The project's credits and licence bundle are published with this release — see the [licences page](../../licenses/).

---

**CAMEL GROOVE by JiannisCamel**  
M-VAVE FM-1 · English Beta Edition
