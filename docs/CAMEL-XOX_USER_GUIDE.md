# CAMEL GROOVE by JiannisCamel

## A groovebox for the M-VAVE FM-1

**Version:** 0.2.70-beta


New in 0.2.70-beta — Two turntables: Greek music AND techno together. The bouzouki and kompania play a long Greek melody in their own world, dromos, rhythm and sections, while drums, 303, bass and SYNTH 3 play independent techno with their own notes and patterns — they do not follow the Greek track. The two decks sync only in tempo and section (sharing the tonic so they do not clash); mute the bouzouki and pure techno remains. The 303 plays its own acid line below the dominant bouzouki, levels are seated per track, generated phrases run beyond 64 steps in every genre (128 steps; 144 in zeibekiko), sections differ in intensity, and the hasapiko sub is tamed. SOLO no longer changes saved mutes and TECHNO recall keeps its instruments. The emulator starts on HOME/JAM. Saved patterns keep their old sound; CG codes remake a different track than in 0.2.69.

**Firmware identity:** `FM-1_302` — Camel Groove's own fixed identity from 0.2.45 on. Older Camel Groove releases reported a version-coded `FM-1_9000…` identity; the backup page and `tools/x0x_backup.py` recognise both, and existing `.x0b` projects restore unchanged.

CAMEL GROOVE is a five-part firmware project. Its current instrument layout is:

| Part | Role | Notes |
|---|---|---|
| 808 | Drum machine | Eleven percussion voices, selected from the drum grid |
| 303 A | Acid bassline | The original TB-303-style voice and TB-3PO melodic generator; since 0.2.21 new projects start it sweet and round (Soft drive, tamed resonance), saved projects keep their own settings |
| Synth 1 | Dedicated bass synthesizer | Eleven bass-focused factory patches and its own sequencer lane |
| Synth 2 | Independent synthesizer | Selectable Virtual Analog (VA), FM or PLUCK (synthesized strings) engine, separate preset and voice state |
| SYNTH 3 | Preset synthesizer | 8 techno presets (ACID LEAD … CHORD STAB) on knob 1 (`PRESET`) since 0.2.61 — the white keys are the steps — 64-step lane, CUTOFF/RESO/ENV on knobs 2–4, MOD/LEVEL in the `SEL` list; press `EDIT` again for its second `FILTER` page (knob 1 `FILTER`, knob 2 `MOD`, knob 3 `REV`, knob 4 `DLY`) |

The 909 is not an active instrument in CAMEL GROOVE, and since 0.2.19 there is no BREAK part or loop/sample player. The 808 is the active drum machine and the bar/swing clock source.

Camel Groove includes REBETIKO zeibekiko generation with the KOMPANIA accompaniment, TECHNO and BREAKBEAT generation on the JAM page (14th, 15th and 16th white keys, far right and lit; breakbeat new in 0.2.61), the PLUCK string engine on Synth 2, and PERFX performance effects — see the sections below.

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

The VA factory palette includes Hard Saw, Acid Pulse, Resonant Stab, Rave PWM, Industrial Bite, Sub Square, Detuned Lead, Short Pluck and Dub Stab. The FM palette includes FM Rumble Bass, Metallic Stab, Acid FM, Digital Rave, Soft Clang, Sub FM, FM Lead and Hard Digital.

## Sequencing and patterns

The project stores 32 patterns. Drum and melodic parts can use lengths up to 64 steps. The four melodic lanes are 303 A, Synth 1, Synth 2 and SYNTH 3; they have independent note data and playback settings. TB-3PO generates and mutates melodic patterns using its root, scale, density, accent, slide, octave and seed settings. Since 0.2.61 a step switches on or off **the moment you press its white key**, on every instrument (808, 303A, Synth 1, Synth 2, SYNTH 3) — press again to switch it back; holding the step and turning a knob still edits it or p-locks it, and the step comes back on for the edit. A seventh scale, Hijaz (`HIJ`), is included, and the REBETIKO page (from the 808, ARP twice; ARP once more for the KOMPANIA page) generates complete zeibekiko songs — see the REBETIKO section below.

Patterns can be arranged into a song. Each part has its own mixer channel — press HOME once and check the title (**JAM**), press HOME again for **MIXER**: on MIXER the white keys 1–16 choose patterns (not solo), black keys 1–5 pick the channel and the same black key again mutes it, and the knobs set LEVEL / FILTER (DJ low/high-pass, centre off) / REV / DLY for the picked channel. Press HOME again for **808 MIX**, the 808 faders (ALGO picks the drum track, knob 1 its volume; white keys 1–16 one-shots and every black key 1–11 throws the last sound (TRIPLET…STUTTER, BOUNCE, WAVE, ROLL; no PERFX here), tap OCT+ alone for patterns 17–32); the shared effects and master processing act on the combined output. Rebetiko generation is techno rebetiko: bouzouki/kompania/melody over a techno groove in zeibekiko 9/8, with 303A and SYNTH 3 techno layers. Since 0.2.21 the techno beat leads: generation sets a drawn 106–130 BPM by world (PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO DUB 106–112, HASAPIKO ACID 124–130) (techno draws by style: dub 118–124, acid 126–132, minimal 122–128, ethnic 124–130, modulation 124–131 BPM; Energy no longer generated, old Energy patterns still play), the kick is four-on-the-floor plus the last group's push, and the Synth 1 bass rolls in 16ths — the rebetiko follows the techno groove, the 9/8 grouping riding on top. Old projects open with an empty SYNTH 3 lane where BREAK was — back up first; BREAK data and uploaded loops do not come back.

## REBETIKO generation

REBETIKO writes a complete zeibekiko song by itself, or continues from notes you play. From the 808, press ARP once and check the title (**808 GROOVE**), then press ARP again to reach the REBETIKO page, and ARP once more for the KOMPANIA page.

Since 0.2.21 the techno beat leads: generating sets a drawn
**106–130 BPM by world (PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO DUB 106–112, HASAPIKO ACID 124–130)**, and the rebetiko follows it. TECHNO (press HOME once, check the title JAM — also the boot page — then press the 14th white key) is clean electronic techno:
each press draws a style — **acid** (126–132 BPM), **dub**
(118–124), **ethnic** (124–130; ethnic is
only a Hijaz colour on the 303 line), **minimal** (122–128) or
**modulation** (124–131; the 303 phrase repeats while a generated
filter lane sweeps its cutoff) — and a matched cast: (Energy is no
longer generated; old Energy patterns still play.) drums,
the acid 303 line, Synth 1 bass, a sparse Synth 2 stab whose
rhythmic figure, pitch scheme and sound are drawn per track (16
two-bar figures, silent and sparse ones included), and a SYNTH 3
pad/stab layer (a non-chord preset in the ethnic style, so no minor
chord fights the Hijaz colour). No string sounds and no kompania in
techno; the strings live only in kompania/techno rebetiko. A
generated track opens on its INTRO and holds it until you call
BUILD/DROP/BREAK by hand or switch AUTO on. Every new track runs
the full 4-bar cycle (64 steps; 72 zeibekiko steps in rebetiko),
and the lead melody walks a longer arc over the four bars —
statement, answer, opening, turnaround home — instead of repeating
one bar. Old saved patterns keep their saved loop length. The rhythm is zeibekiko 9/8 (2+2+2+3), 18 steps, with four-on-the-floor kick on the group starts (steps 1, 5, 9, 13) and on the last group's push (step 17), snare/clap backbeat on steps 5 and 13, closed hi-hat on every 16th and open hi-hat on the offbeats; the 9/8 grouping rides on top in the accents and melody. The mode is Hijaz (`HIJ`, the seventh scale, also available in TB-3PO). The melody plays on Synth 2 (bouzouki) with the kompania accompaniment underneath; the Synth 1 bass rolls in 16ths (8ths in INTRO/ENDING), following the harmony — each group's root, the fifth at the tail/push (step 17); 303A answers with a sparse Hijaz offbeat line and SYNTH 3 (techno synth layer) stabs behind the strings.

OCT+ writes a new song; OCT− continues/mutates it — on a rebetiko song it never asks, but over a techno track the REBETIKO/KOMPANIA pages warn and change nothing (vary techno from the JAM page), and on an empty pattern OCT− says there is no song yet; and the 303A/SYNTH 3 techno layers are re-derived from the mutated harmony. The first two steps stay as the phrase's anchor; some melody notes move within the scale (the rhythm stays), the drums change a little, and the Synth 1 bass is retuned to the new harmony, keeping its rhythm. If the pattern has notes and is not already rebetiko, OCT+ asks first — `NEW TECHNO REBETIKO? / CLEARS THIS PATTERN` (`SEL`: yes, `HOME`: no), even when the 303A lane is empty. The question stays until you answer; there is no timeout. `SEL` writes the new song; `HOME` cancels and changes nothing, and your seed notes stay. With an empty pattern, OCT+ writes a new song immediately. Play 1–2 notes on the keys first to seed it: the first note sets the key (for example D gives a song in D) and becomes the new root; the phrase starts from those notes, and each generation still varies. With no notes played, it creates on its own. The four knobs on the REBETIKO page are DENS (melody density), ROOT (key), SCALE (scale) and MUTATE (OFF, or auto-mutate the melody every 1–16 bars). The first song in an empty melody uses Hijaz and leaves HIJ selected, unless you first choose a dromos: SCALE continues past HIJ with OUSAK, RAST, SABAH and HIJKAR (the Greek roads), and OCT+ then generates techno rebetiko in that dromos. On the JAM page the 15th white key draws a random world (PIRAEUS, SMYRNA, ZEIBEKIKO DUB, HASAPIKO ACID) and a random dromos (HIJ, OUSAK, RAST, SABAH, HIJKAR), not Hijaz every time; hold SEL and hold white key 1–4 on JAM to choose the world yourself (a short tap still types a song-code digit). Both generators seat instruments/levels better, Synth 2 draws preset + filter/envelope/FX shaping per track, section turnarounds change every track, and one-shots play at the playing track's level (0.2.58). In 0.2.59 generated tracks vary more (each dromos phrases and harmonises in its own voice), the generate banner shows the kind or the world and dromos for about 2.6 seconds with the song code in the footer, and song codes from 0.2.58 make a different track (the same code still remakes the same track within 0.2.59). In 0.2.60 HASAPIKO ACID plays true hasapiko 2/4 (16 steps, dum/tek) instead of zeibekiko 9/8, both generators draw all 12 roots, the synthesized bouzouki is sharper and more live-sounding, and song codes from 0.2.59 make a different track. In 0.2.61 a third generator joins them: BREAKBEAT on the 16th white key of JAM (below), the JAM white 7–13 and black 6–11 keys are tap/hold effects (one tap latches), SYNTH 3 presets move to knob 1, and preset/filter turns play a preview note with the pattern following at once. The scale on screen is the scale that plays (MIN is natural minor, MAJ is major; HARM plays as natural minor in REBETIKO).

Since 0.2.30 OCT+ on the REBETIKO page respects your settings: ROOT, tempo, presets, kompania and mixer stay as you set them. Since 0.2.37 the song opens on the INTRO and holds it (AUTO off) until you call THEME/ANSWER/ENDING by hand or switch AUTO on (the 5th white key). Only the first song in an empty pattern switches Synth 2 to the plucked strings. The 15th white key on the JAM page still draws a whole new cast and tempo each press, and likewise opens and holds the intro. The 303A and SYNTH 3 lanes are rewritten when a new techno-rebetiko song is generated (after confirmation, see above). If you change your mind after generating, HOME + REC (Undo) brings the old lines back. Generation changes the open pattern — press SAVE to keep it.

### KOMPANIA accompaniment and the following bass

New in 0.2.7-beta, a rebetiko song gets a kompania: a second synthesized voice — no samples — playing short chord chops under the bouzouki in the zeibekiko 9/8 rhythm, following the song's Hijaz harmony and melody live. Its page, KOMPANIA, sits next to REBETIKO: from the 808, press ARP once and check the title (**808 GROOVE**), ARP again for REBETIKO, and ARP once more for KOMPANIA. The keys (1–2 seed notes) and OCT+/OCT− work there exactly as on the REBETIKO page.

Its four knobs are Komp Lev (the accompaniment's level; 0 switches it off), Instrument (Kithara, warm and deep and the default, or Baglamas, one octave higher, much brighter, with a very short chop — the screen shows which is selected), Chop Dens (how busy the chops are) and Komp Damp (how much each chord is damped and cut short). Turning Komp Lev, Instrument or Komp Damp plays one preview chop at once with the new setting, even while the sequencer is stopped. The kompania plays only on a rebetiko song, whatever engine the Synth 2 lead is using; outside a rebetiko song it stays silent. The kompania lives on the Synth 2 channel together with the bouzouki, in the background; Synth 1 plays only the following bass, so isolating/soloing Synth 1 leaves just the bass and muting Synth 2 silences bouzouki and kompania together. The bottom line of the KOMPANIA page says whether it will speak in playback — `KOMPANIA ON`, `KOMPANIA READY: PLAY`, or `KOMPANIA OFF` with the reason (`LEVEL 0`, `SYN2 MUTED`, `NOT REBETIKO`, `OTHER PATTERN`) — because the preview chop sounds even when playback accompaniment cannot. Generating or continuing a rebetiko song brings all five parts to the song’s pattern, so the melody, bass and kompania cannot be left behind on another pattern. Rebetiko songs saved with older versions are recognised when the project loads and gain the kompania without regenerating, and the kompania settings are saved with the project.

The Synth 1 bass follows the harmony too: the root of each group's harmony, with the fifth at the tail/push of the bar. Continuing the song with OCT− retunes the bass to the new harmony while keeping its rhythm; outside a rebetiko song, Synth 1 is unchanged.

## PLUCK string instruments

Synth 2 has a third engine, PLUCK: four synthesized string instruments, with no samples (Karplus-Strong plucked string with body resonance, double courses, pick noise and tremolo). Go to Synth 2 and turn the first knob (Engine) to PLUCK; the page becomes PLUCK and the second knob (Instrument) picks the instrument: Bouzouki (the default — medium body, long decay), Tzouras (one octave up, sharper), Baglamas (one octave up, tighter and shorter), or Kithara (one octave down, deep and long). Body and Pick are on the PLUCK page; Damp, Sustain and Volume are on the STRING page, and since 0.2.61 **knob 4 on the STRING page is `FILTER`**, Synth 2's DJ low/high-pass filter (centre off, left low-pass, right high-pass). Turning the engine, instrument, Body, Pick, Damp, Sustain, Volume or FILTER plays a short preview note (about 0.35 s) with the new setting, and these knobs are global — never a p-lock or motion lane — so the playing pattern follows the turn immediately; the same preview-and-follow rule covers SYNTH 3's preset (knob 1 on its SYNTH page; the white keys are its steps), CUTOFF, RESO, ENV and MOD. Nothing is locked by a generator: a generated track only seats its cast when it is made, and afterwards Synth 2's instrument, engine and filter are yours to change. Your PLUCK tweaks are saved with the project and restored when it loads. Since 0.2.55 the bouzouki and baglamas string pots are cleaner — only those two instruments' pots changed.

## One-shot sounds (1-SHOT) — layered loops + drum fills in 0.2.29-beta

Sixteen synthesized performance loops, no samples: SUBDUB, KICKFIL,
ACID, ETHBASS, STAB, DARKCHD, ARP, ETHARP, PLUCK, HOOK, PULSE,
OCTARP, SNRROLL, TOMFILL, HATFILL, SWELL — twelve layered synth loops
(main waveform + aux layer + sub) and four drum FX fills (kick, snare
roll, toms, hat bursts) with a synth body underneath, each a half-bar
or one-bar techno-ethnic loop with its own register, rhythm and
tempo-aware gate. They follow the playing song's root and scale
(0.2.44): Hijaz over techno rebetiko, the generator's
minor/dorian/phrygian over TECHNO (Hijaz in the ethnic style), the
key read from your own notes over a manual pattern — every pitched
layer, held loops and the REC LOOP included, adapting at the next
hit when a new track is generated. They play
on the white keys where the keys choose nothing: HOME's `1-SHOT` page
(turn SELECT four clicks right from `JAM` — `PERFORM`, two clicks
right, keeps its white patterns and black mutes exactly as before),
every MIX page, and FX `REVERB`/`DELAY`. On the PERFX page are the 16
effects (below); the step/note pages are unchanged. Tap to play the
loop once (quantized to the nearest 16th while playing, swing
included, immediate while stopped; the pattern rotates to the bar, so
offbeats and fills land musically whenever you press — first hit at
most 3 steps later, the long pads start at the press); hold to repeat
it evolving over an 8-repeat cycle (filter, velocity, pan; arps and
melodic loops walk by scale degrees, bass/chords stay on the tonic
so a held loop never wanders off the track). Releasing in the gap after
the last hit cancels the pending repeat. A new bass or top hit chokes
the previous one. Black keys 1–8 throw the last sound: TRIPLET, CLIMB,
FALL, RISER, DOWN, LONG, PUSH (steps 0, 3, 6, 10, 14, 15) and
STUTTER, the transpose adapted to the sound's class and kept inside
the song's scale (bass on root/fifth/octave, the rest by scale degrees). On MIX `PARTS`
black 1–5 still pick the part (6–8 throw) on LFO/MIX `808 MIX` the black
keys still pick tracks, while HOME `808 MIX` throws on every black
key 1–11 (TRIPLET…STUTTER plus BOUNCE, WAVE, ROLL on black 9–11),
white 1–16 one-shots, and tap OCT+ alone for patterns 17–32
(ALGO picks the fader track). The `1-SHOT` knobs are LEVEL, ROOT (`FOLLOW` =
the song's root and scale; a root you pick yourself still keeps the
following scale, transposed with it), REV and DLY; they are not saved
with the project.
Since 0.2.53 the **REC LOOP** knobs are on the JAM page itself (HOME
once, title **JAM**): knob 1 `REC`, knob 2 `BARS` (1–4), knob 3
`PLAY`, knob 4 `CLEAR` — no SELECT walk. Since 0.2.54 the red `REC`
switch arms/cancels the loop too (press again while recording
to end the take early, keeping it); knob 1 keeps working. The REC
LOOP works on every page: press `REC` on the page you are on to arm
it there, and the loop keeps playing when you change page (on
part/seq/gen pages `REC` keeps its pattern-recording job unless a
take is running; `HOME + REC` and `SAVE + REC` are unchanged). The
loop belongs to the track you played it over: generating a new
track or changing genre (white 14/15/16, a song code, `OCT+`, or an
`OCT-` variation) clears it by itself, so it never plays over the
next track; on the same track — sections, fills, effects, page
changes — it stays. Turn `REC` to `ARM` while
playing; the screen shows `REC ARMED`/`RECORDING`, the white keys are
the sixteen one-shots again while recording (black 6–8 throw, black
9–11 the TREMOLO/PAN/PITCH effects, black 1–5 the channels), and
what you tap/hold/throw during those bars repeats by itself with the
sequencer; when the loop plays the section keys return. The old
`1-SHOT REC` page (SELECT right five times from JAM) stays, same knobs,
quantized to the 16th grid. `PLAY` mutes/brings back the loop in
time, `CLEAR` wipes it, `REC` again overdubs, `REC` back left cancels
an arm or ends a take early (keeping it). The page's bottom line shows
the state, bars and hit count; several sounds held together record and
replay together, and a sound held by both you and the loop keeps
repeating until both let go (0.2.22). The loop holds up to 96 events
(`FULL` on screen when it fills). The loop is session-only: never
saved, forgotten at power-off.

## PERFX performance effects — 16 on one page (0.2.17-beta layout)

Press FX once — it opens straight on PERFX (then REVERB, then DELAY). The sixteen white keys are
effects in four rows (names on screen), the black keys play one-shot
drums, and the effects work on everything playing (rebetiko, techno,
303, SYNTH 3). Hold a white key = the effect glides in; release = it
glides out. Double-tap a white key to latch its effect on; tap it once
more to switch it off. Effects stack. Leaving the page switches
everything off. The knobs are live: WET, TONE, DEPTH, SPACE (not saved).
Rows: 1-4 ECHO (dotted-eighth, over the dry), SPRING (spring reverb),
PHASER, CHORUS; 5-8 LOW, HIGH, FLANGE, BAND (smooth sweeps, as 0.2.16);
9-12 SHIMMER (octave halo), DRIVE (warm soft clip), CRUSH (bit/sample
crunch), DUB (delay throw); 13-16 TREMOLO, PAN (auto-pan), PITCH
(octave-up blend), SUB DROP (sine falling 120 to 38 Hz each beat). The
0.2.15 REPEAT/WASH/FREEZE/REVERSE/TAPE/RISER/STAIRS/GATE are gone. Since 0.2.61 thirteen of these effects also live on the JAM page — white keys 7–13 (ECHO, DUB, DRIVE, CRUSH, LOW, HIGH, SUB) and black keys 6–11 (PHASER, FLANGE, CHORUS, TREMOLO, PAN, PITCH) — with the same behaviour as PERFX: **hold the key and the effect is on, let go and it is off; tap once to latch it on, tap again to switch it off**. SPRING, BAND and SHIMMER stay on the PERFX page only. Leaving JAM switches its effects off. Since 0.2.20 ECHO is a true dotted-eighth on the send delay, DUB glides with WET/SPACE, PITCH/SHIMMER really rise an octave, SUB DROP follows MASTER volume, stacked effects pass a soft ceiling, and knob 0 means 0.

## JAM sections and AUTO (0.2.18-beta)

JAM is HOME's first page and the boot page. To reach it: press HOME
once and check the title: **JAM**. Press HOME again for the whole
**MIXER**, again for **808 MIX**, again for **SONG** (the P1 bars
table), again back to JAM.
On JAM the black keys 1–5 open and close the five channels, and the
four knobs are the REC LOOP's (`REC`/`BARS`/`PLAY`/`CLEAR`). A generated rebetiko song stores its THEME
(melody steps 19–36) and ANSWER (37–54); on the JAM page, press the
1st white key for INTRO, the 2nd for THEME, the 3rd for ANSWER and
the 4th for ENDING — the section lands at the next bar line while
the loop runs. Press the 6th white key for a fill bar. Press the
5th white key to switch AUTO on or off: the arrangement evolves by
itself (intro, theme, answer, theme, answer, ending, with fills; a
hand section call, the 5th white key again, or STOP takes charge
back). Press the 15th white key to make a whole techno rebetiko
track; it plays its intro loop and holds it. Press the 14th white
key to make a whole techno track (acid, dub, ethnic, minimal or
modulation style, drawn per press; electronic cast, no kompania, no strings);
it likewise holds the intro — call BUILD, DROP and BREAK with the
2nd, 3rd and 4th white keys, or switch AUTO on with the 5th white
key (the form intro is 4 bars). On a techno track the 1st to 4th
white keys are INTRO/BUILD/DROP/BREAK. Press the **16th white key**
to make a whole **breakbeat** track (new in 0.2.61; it asks first —
`NEW BREAKBEAT TRACK? / CLEARS THIS PATTERN` — if the pattern has
notes and is not already breakbeat): **broken drums, not
four-on-the-floor** (syncopated kick around a backbeat snare,
driving hats, ghost snares/toms/clap colour on the harder tracks),
the 303 line, a syncopated Synth 1 bass following the broken kick,
SYNTH 3 stab answers and the **Prodigy-style synth voice on
Synth 2**, seated **about 9 dB lower by mixer level only** (Synth 2
mixer 49 aggressive, 61 soft) with its riff and character
unchanged, so every instrument is heard beside it. Each press draws
**aggressive** about 60% of the time (132–139 BPM, banner
`BREAKBEAT`) or **soft** about 40% of the time (124–131 BPM, fewer
kicks, hats on 8ths, no ghost snares, sparser and cleaner, banner
`BREAKBEAT SOFT`). Sections, AUTO and FILL work as on techno, the
intro holds, `OCT+` makes a new breakbeat track and `OCT-` a
variation keeping the aggressive/soft style. Nothing is locked:
afterwards change the Prodigy voice freely with Synth 2's knob 2
(`Instrument`), its engine, and its filter on the STRING page knob
4 (`FILTER`) — a preview note plays and the pattern follows at
once. The **white keys 7–13 and black keys 6–11 on JAM are
tap/hold effects** (one tap latches; white 7 ECHO, 8 DUB, 9 DRIVE, 10 CRUSH,
11 LOW, 12 HIGH, 13 SUB; genres far right lit: 14 TECHNO, 15 REBETIKO, 16 BREAKBEAT; black 6 PHASER, 7 FLANGE, 8 CHORUS,
9 TREMOLO, 10 PAN, 11 PITCH): **hold = on, release = off; or tap once to latch it on, tap again to switch it off — your choice**, and leaving JAM switches them off; black 1–5 still
open/close the channels. Song codes cover all three generators:
hold `SEL`, press the four digits on the white keys (1st white key
is 1, 10th is 0), let go of `SEL`, then press the **14th white key
for techno, the 15th for techno rebetiko or the 16th for breakbeat**
— a breakbeat code looks like `CG-B4821` (emulator:
`emu/?seed=CG-B4821`; techno `CG-T…`, rebetiko `CG-R…`). Nothing is erased without
asking first. Patterns generated with 0.2.64 or later remember their
own instruments and preset choices, so switching patterns keeps each
pattern's cast; older patterns keep the saved sound.

**Hybrid generation (0.2.65).** Hybrid generation in all three genres — TECHNO, TECHNO-REBETIKO, BREAKBEAT. A small mechanism of our own learns the movements of each track's own theme at generation time and answers them: the ANSWER melody in techno-rebetiko, and the second bar of the 303 in techno and breakbeat. Sounds and levels are also seated at generation, so a new track starts balanced. Honestly stated: this is AI-assisted hybrid procedural generation — not a neural network trained on songs, and no model or code from anyone else; everything runs on the device itself, with no samples. Boot recall is fixed: at switch-on the first pattern plays with its own instruments, and the final Camel Groove logo now shows on the device screen. Saved patterns keep their sound — older patterns play as before, and patterns born with the new generation remember their own sound seating when you come back to them. In 0.2.67 the INTRO and ENDING (techno/breakbeat INTRO and BREAK) differ every time a track is generated, in all three genres, and the hybrid reads the build — the full THEME/BUILD part, not the sparse intro — and answers it gradually across the track, choosing and tweaking fitting sounds and filters as it goes, with clean, balanced mixer levels. Please note: the same CG code will not sound exactly as it did in 0.2.66 (nor in 0.2.64) — theme, drums and rhythm stay, but the intro/ending, the answer and the sound/level seating change. Saved patterns are safe and play as before. OCT+ on the JAM page regenerates the current kind
(new techno on techno, new rebetiko on rebetiko, new breakbeat on
breakbeat); OCT− makes a
variation of the current kind, keeping its form, swing and loop
length. Section edits are remembered up to 36 edits in total across
the four sections; beyond that, every section keeps a fair share.
Every generate press draws a different cast — tempo (techno
rebetiko 106–130 BPM by world (PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO DUB 106–112, HASAPIKO ACID 124–130); techno by style: dub 118–124, acid 126–132,
minimal 122–128, ethnic 124–130, modulation 124–131 BPM; breakbeat
aggressive 132–139, soft 124–131 BPM), root, SYNTH 3/Synth 1/Synth 2
presets (rebetiko stays on the plucked strings; techno is
electronic VA + SYNTH 3 techno voices), kompania (rebetiko only —
techno has none), 303 settings, 808 kit character, groove, swing,
section form and the full 4-bar loop length (64 steps; 72 zeibekiko steps in rebetiko; old saved patterns keep the length they were saved with) — so
consecutive tracks no longer sound alike.

**Favourite copy (0.2.55):** on the JAM page (press HOME once,
check the title: **JAM**), tap SAVE once and the whole track is
copied into the next empty pattern and the project is saved —
the screen says `FAVOURITE SAVED -> P<n>`, or `FAVOURITE -> P<n> AT STOP`
if the save waits until playback stops; every tap takes the next
empty pattern after the current one; or `SAVED (NO EMPTY PATTERN)`
(`NO EMPTY: SAVES AT STOP` while playing) if every pattern is
full. It never overwrites a pattern. On every other page SAVE
saves normally, as before.

## MIDI defaults

The default part MIDI channels are:

| Part | Default channel |
|---|---:|
| 808 | 11 |
| 303 A | 2 |
| Synth 1 | 3 |
| Synth 2 | 4 |
| SYNTH 3 | 5 |

The channels can be changed in the firmware's global MIDI settings. A channel can be set to OFF to disable MIDI notes and control changes for that part. The mixer has its own configurable MIDI channel.

**MIDI clock out (0.2.55):** press GLO once (check the title:
**GLOBAL**), open the MIDI group, and the first row is
`CLOCK OUT USB`, ON by default — the FM-1 sends MIDI clock and
start/stop over the USB cable so a computer or another USB-MIDI
device can follow its tempo; turn it OFF there if you do not want
clock sent. USB only: the TRS socket is MIDI in only and never
sends clock out.

## Screen reader announcements

CAMEL GROOVE has no voice of its own. It sends short text messages over USB-MIDI to the external [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) page, which speaks them aloud through the computer — useful if the screen is hard to read, or to hear changes while playing.

Connect the FM-1 to a computer with a USB data cable (not a charge-only cable), open the page in Chrome, Edge or Opera, and press **Connect**. Allow the browser's MIDI permission if asked, and choose `Camel Groove FM-1` if it asks which device. Choose a voice on the page, or use your own screen reader if the page offers that option, and keep the page open while you play; the voice comes from the computer, not the FM-1. This does not work on a phone or in Safari, which do not support Web MIDI for this use.

Announcements cover the page name when you move to another page, the parameter name and value when you turn a knob, and other on-screen changes — for example, the REBETIKO, KOMPANIA and PLUCK pages are announced by name. They are in English, using the same words as the screen. In the browser emulator, choose **Your own screen reader** if you already use one; **This page's voice** is not included, so the emulator does not speak by itself. If you hear nothing from the real FM-1, check the cable and that the FM-1 is on, reload the page and press **Connect** again, confirm the MIDI permission and device selection, and check the computer's volume.

## Screen mirroring: your FM-1 screen on your computer

CAMEL GROOVE can also show the FM-1 screen itself, exactly as it is, large on your computer, while you work the physical buttons and knobs. The screen reader above lets you *hear* the screen; mirroring lets you *see* it big. Both are side by side on the home page, under "Your FM-1 screen on your computer".

Connect the FM-1 to a computer with a USB data cable (not a charge-only cable), open the mirroring page in Chrome, Edge or Opera — [the mirroring page](../../mirror/) — and press **Connect**. Allow the browser's MIDI permission if asked, and choose `Camel Groove FM-1` if it asks which device. Keep the page open while you play; the picture follows the FM-1 screen. This does not work on a phone or in Safari, which do not support Web MIDI for this use.

The FM-1 sends only the parts of the screen that changed, adapts to how fast your computer takes them, and skips stale picture parts instead of queueing them, so button presses and knob turns show quickly and the picture follows what is on the screen now. Fast-moving parts (meters, playhead) update at a calmer rate on purpose, and during playback the picture can still lag or stutter on some computers/cables — it is a playing aid, not video. In 0.2.46 playback mirroring should move more smoothly: fast parts update more often, deferred parts are repaired sooner, and a backlog drains faster instead of arriving in bursts. In 0.2.47 a page change lands as one burst instead of trickling in strips, so the old page does not linger. In 0.2.48 the picture itself travels about a third lighter (repeated rows and recent colours in shorthand, narrower changed areas) and background repairs no longer steal speed from playback, so PLAY and page changes should keep up better on computers that take the stream slowly, and a new page is shown whole after a brief hold instead of arriving in strips. In 0.2.49 the picture packs about a fifth smaller again (repeated shapes sent once and pointed to, near-identical shades sharing a colour), less picture waits in line ahead of a knob turn, a new page shows sooner and keeps arriving at full speed until it has landed, and a backlog travels in bigger parcels. In 0.2.50 a page change during PLAY lands whole: the viewer holds the old page until the new one has fully arrived, and meters/scope/playhead wait while it lands. The numbers under the picture show the worst gap of the last 5 seconds ("max gap (5s)"), so they describe how it is playing now, not an old hiccup. The boot logo is not mirrored, because USB is not up yet while it shows. Nothing is sent while the page is closed, so a DAW on the same port sees nothing extra. If you see nothing, check the cable and that the FM-1 is on, reload the page and press **Connect** again, confirm the MIDI permission and device selection, and close other MIDI apps that may be holding the port.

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
python3 tools/fm1_install.py camel-groove-0.2.70-beta.fwsc
python3 tools/fm1_install.py --info
```

The command-line installer needs `mido` and `python-rtmidi`. The Web MIDI installer is served from the CAMEL GROOVE site and requires Chrome or Edge, a secure page context (HTTPS or localhost), and the FM-1 connected over a USB data cable. Over USB, the FM-1 shows up on the computer as a MIDI device called `Camel Groove FM-1`.

## Project backup

Use the publication site's **Back up your project** page to save the FM-1 project to a file and restore it later; `tools/x0x_backup.py` is the command-line alternative.

**Move a project between the browser emulator and the FM-1, step by step:**

Emulator → FM-1:
1. In the emulator, press **SAVE** first (export includes the last saved project, not unsaved edits).
2. Under the emulator, press **Export project (.x0b)** and keep the downloaded file.
3. Connect the FM-1 by USB, open the site's **Back up your project** page in Chrome or Edge, and connect.
4. Stop playback on the FM-1 (press PLAY so it stops).
5. Under **Restore**, choose the `.x0b` file and press **Restore**.
6. On the FM-1 screen, `RESTORE FROM USB?` appears: press **SEL** to restore, or **HOME** to keep what you have. Nothing changes until you press SEL.

FM-1 → emulator:
1. Connect the FM-1 by USB and open **Back up your project**; make a backup file from the FM-1.
2. Open the emulator page and press **Import project (.x0b)**.
3. Choose the backup file and confirm. The emulator reloads with that project. (Export your current browser project first if you want to keep it — import replaces it.) **Back up before upgrading from a version with BREAK (0.2.18 or older):** BREAK is gone since 0.2.19, old projects open with an empty SYNTH 3 lane where BREAK was, and BREAK patterns, loop choices and uploaded loops do not come back. Keep the old backup if you might return to an older firmware.


## Credits and licence

CAMEL GROOVE by JiannisCamel is free software under the GNU General Public License, version 3 only (GPL-3.0-only). It is derived from X0X (Charles Vestal) and Felucca (Hügelton Instruments). The full credits and licence texts are on the [licences page](../../licenses/).
