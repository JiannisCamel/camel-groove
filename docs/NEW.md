# What's new

The newest entries at the top describe CAMEL GROOVE. The dated 1.2.x and earlier entries below are inherited X0X/Felucca history and do not describe the current CAMEL GROOVE instrument layout.

The newest version first. **0.2.71-beta** (25 December 2026); **0.2.70-beta was the previous production release** (24 December 2026); **0.2.69-beta was an earlier production release** (24 December 2026); **0.2.68-beta was an earlier production release** (22 December 2026); **0.2.67-beta was an earlier production release** (22 December 2026); **0.2.66-beta was an earlier production release** (20 December 2026); **0.2.65-beta was an earlier production release** (20 December 2026); **0.2.64-beta was an earlier production release** (19 December 2026); **0.2.63-beta was an earlier production release** (19 December 2026; 0.2.62-beta was withdrawn, the number is skipped); **0.2.60-beta was an earlier production release**
(17 December 2026); **0.2.59-beta was an earlier production release**
(17 December 2026); **0.2.58-beta was an earlier production release**
(16 December 2026); **0.2.57-beta was an earlier production release**
(16 December 2026); **0.2.55-beta was an earlier production release**
(16 December 2026), 0.2.54-beta was the previous production release
(16 December 2026), 0.2.53-beta was the previous production release
(16 December 2026), and 0.2.52-beta was an earlier production release
(16 December 2026). Install with the
[web installer](../install/); the [manual](../manual/) covers
everything in detail.

## 0.2.71-beta · 25 December 2026

- Two independent decks on one mixer. Deck A is the real TECHNO engine
  (drums, 303, bass, SYNTH 3, own patterns/sections); Deck B is the Greek
  bouzouki track (own world, dromos, rhythm, sections). Neither follows
  the other's notes or rhythm; they sync only in tempo, section and fixed
  mixer levels.
- Greek channel fixed: a different Greek melody in every track and
  section, intro/theme/answer/ending fill and empty differently, the
  ending changes, bouzouki stays in its middle register, intros vary.
- Emulator header links sit low, level with the bottom of the logo.
- Saved patterns keep their old sound; CG codes remake a different track
  than in 0.2.70. Back up before installing.

## 0.2.70-beta · 24 December 2026

- New in 0.2.70-beta — Two turntables: Greek music AND techno together. The bouzouki and kompania play a long Greek melody in their own world, dromos, rhythm and sections, while drums, 303, bass and SYNTH 3 play independent techno with their own notes and patterns — they do not follow the Greek track. The two decks sync only in tempo and section (sharing the tonic so they do not clash); mute the bouzouki and pure techno remains. The 303 plays its own acid line below the dominant bouzouki, levels are seated per track, generated phrases run beyond 64 steps in every genre (128 steps; 144 in zeibekiko), sections differ in intensity, and the hasapiko sub is tamed. SOLO no longer changes saved mutes and TECHNO recall keeps its instruments. The emulator starts on HOME/JAM. Saved patterns keep their old sound; CG codes remake a different track than in 0.2.69.

## 0.2.69-beta · 24 December 2026

- Techno with bouzouki, solo tracks, ENV opens SONG, 808 MIX drum mutes, PERFX black-key effects, sixteen chosen one-shots, worlds with their own dromoi, never above 127 BPM.

## 0.2.68-beta · 22 December 2026

- Techno-rebetiko remix edition: a Greek track remixed with techno.
  The kick is a continuous four-on-the-floor under the zeibekiko
  9/8 and hasapiko 2/4 — it never jumps with the Greek grouping —
  and a synthesized darbuka/toumbeleki (DUM/TEK membrane voice, no
  samples) plays the Greek percussion on top. The Latin kit
  (conga/clave/maracas) and the cowbell are gone from
  techno-rebetiko, and the SYNTH 3 pluck/pad that could sound like
  a laterna no longer plays there.
- The bouzouki always leads in front (the approved bouzouki sound
  itself is untouched), the kompania kithara sits quieter behind
  it, intro and ending play the full theme, and in the middle
  (build/drop) fast tracks breathe with sparser, longer bouzouki
  notes instead of a rush.
- Fast Greek tracks are a little slower, never above 130 BPM
  (106–130 by world: PIRAEUS 118–124, SMYRNA 112–118, ZEIBEKIKO
  DUB 106–112, HASAPIKO ACID 124–130); already-slow tracks are
  not made slower.
- Saved patterns keep their old sound exactly. Please note: the
  same CG-R code now makes the new remix track, not exactly the
  0.2.67 one. Techno and breakbeat are unchanged, Prodigy
  included.

## 0.2.67-beta · 22 December 2026

- Your own sections (safe form): edit/record notes per section
  (INTRO/THEME/ANSWER/ENDING), stored as MIDI/note events with
  the pattern, marked `*` on JAM, AUTO plays them in order.
  Limit: 36 note events total across the four sections — no extra
  RAM and no pattern-format change, by design.
- Longer melody in all genres: every new generated track runs the
  full 4 bars (64 steps; 72 zeibekiko) and the lead — bouzouki in
  techno-rebetiko, 303 in techno, Prodigy riff in breakbeat —
  walks a melodic arc over the bars instead of repeating one bar.
  Techno styles are acid / dub / ethnic / minimal / modulation;
  Energy is no longer generated (old Energy patterns still play —
  the Energy entries below are history of their versions). REC
  LOOP arms on every page with the white one-shots while armed,
  and SYNTH 3 gains a `FILTER` page (`EDIT` again: knob 1
  `FILTER`, 2 `MOD`, 3 `REV`, 4 `DLY`).
- REC LOOP belongs to its track: generating a new track or
  changing genre (white 14/15/16, a song code, `OCT+`, or an
  `OCT-` variation) clears it by itself, so it never plays over
  the next track; on the same track (sections, fills, effects,
  page changes) it stays. Session-only, forgotten at power-off.

- Intro/ending differ every time in all three genres: the hybrid
  reads the build, not the sparse intro, and answers gradually;
  sounds/filters are chosen and seated at generation, mixer levels
  balanced. Genre keys are far right and lit orange (white 14
  TECHNO, 15 REBETIKO, 16 BREAKBEAT; white 7–13 JAM effects).
- Please note: the same CG code will not sound exactly as it did
  in 0.2.66 — the longer melody, new intro/ending sections and the
  minimal/modulation styles change the track the code remakes.
  Saved patterns keep their sound.

## Site address · 18 December 2026

- The site moved to **https://camel-groove.netlify.app/**. The old
  address camel-x0x.netlify.app redirects every page to the same page
  at the new address, so existing links keep working. The firmware is
  unchanged (0.2.61-beta).

## 0.2.66-beta · 20 December 2026

- REC LOOP fix: a one-shot held while recording and released after the take had ended could stick and repeat forever — CLEAR and STOP could not stop it. Now the key release always reaches the one-shot, and CLEAR and STOP release every held one-shot. Sound and CG codes unchanged from 0.2.65.

## 0.2.65-beta · 20 December 2026

- Hybrid generation in all three genres — TECHNO, TECHNO-REBETIKO, BREAKBEAT. A small mechanism of our own learns the movements of each track's own theme at generation time and answers them: the ANSWER melody in techno-rebetiko, and the second bar of the 303 in techno and breakbeat. Sounds and levels are also seated at generation, so a new track starts balanced. Honestly stated: this is AI-assisted hybrid procedural generation — not a neural network trained on songs, and no model or code from anyone else; everything runs on the device itself, with no samples. Boot recall is fixed: at switch-on the first pattern plays with its own instruments, and the final Camel Groove logo now shows on the device screen. Saved patterns keep their sound — older patterns play as before, and patterns born with the new generation remember their own sound seating when you come back to them. Please note: the same CG code will not sound exactly as it did in 0.2.64 — theme, drums and rhythm stay, but the answer and the sound/level seating change.

## 0.2.64-beta · 19 December 2026

- Patterns generated from now on remember their own instruments,
  mixer, kit and effects. Switch between techno, techno-rebetiko and
  breakbeat patterns and each plays with its own cast — no need to
  reselect the genre first. Preset changes on a pattern stay with
  that pattern.
- Changing genre on JAM always asks first (`CLEARS THIS PATTERN`,
  `SEL` yes, `HOME` no), including techno to breakbeat and back.
  The same genre again does not ask.
- Old saved patterns keep the saved sound; they do not gain
  remembered instruments. Behind the bouzouki the kompania is
  guitar/baglamas again, even in old projects — never the old
  electric-guitar sound.
- Sound itself unchanged from 0.2.63. Same song code, same track.
- Site: star rating fixed on the emulator page; home and emulator
  share one common count.

## 0.2.63-beta · 19 December 2026

- Cleaner synthesized bouzouki: almost dry while playing (delay send 0–6,
  reverb 2–8), less tremolo re-pluck (12%), clearer pick; Stop now clears
  the delay tail instead of repeating the last note.
- More variety everywhere, same identity: techno-rebetiko worlds
  (PIRAEUS / SMYRNA / ZEIBEKIKO DUB / HASAPIKO) each drum and accompany
  differently, four rebetiko fill families, manual regeneration and LOCK
  keep the world; breakbeat soft has many more drum/Synth 1 phrases;
  techno Synth 1 / Synth 3 phrases vary per style. Electronic sounds were
  widened only in techno and breakbeat, not in techno rebetiko.
- Old saved rebetiko projects play Bouzouki instead of the breakbeat
  preset; breakbeat keeps its Prodigy-style preset exactly. 303 unchanged.
- Song codes CG-T/CG-R/CG-B make a different track than in 0.2.61
  (same code, same track within 0.2.63).
- Site: five-star rating on the home page and the emulator page.

## 0.2.61-beta · 18 December 2026 (production release)

- **BREAKBEAT, a third generator on the 9th white key.** On the JAM
  page the 7th white key makes TECHNO, the 8th makes REBETIKO and
  now the **9th white key makes BREAKBEAT**: broken drums — no
  four-on-the-floor, kick syncopations around a backbeat snare,
  ghost snares and toms — a Prodigy-style synth riff seated under
  the other parts so everything is heard, the 303 in front, bass
  syncopations and SYNTH 3 stab answers. Sections work as in the
  other genres: intro / build / drop / break on white keys 1–4,
  AUTO on the 5th. About 60% of tracks are aggressive
  (132–139 BPM, denser drums and riff) and 40% are soft
  (124–131 BPM, sparser; the banner says `BREAKBEAT SOFT`). The
  emulator page has a **Play breakbeat** button beside Play techno
  and Play techno rebetiko.
- **Breakbeat song codes `CG-Bxxxx`.** A breakbeat track shows its
  code like the others, and the same code remakes the same track:
  on the device hold `SEL` on JAM, press the four digits on the
  white keys (white 10 is 0), then press the **9th white key**; in
  the emulator open `emu/?seed=CG-Bxxxx` with your four digits.
  `OCT+` stays breakbeat, an `OCT-` variation keeps the style, and
  lock part works as before.
- **Hold/latch effects on JAM instead of one-shots.** The
  one-shots have left the JAM page (they stay on HOME's 808 MIX
  page, and on JAM while the REC LOOP is armed so they can still be
  recorded). In their place, white keys 10–16 and black keys 6–11
  are effects you **hold or latch**: hold the key and the effect
  is on, let go and it closes; tap a key once to latch the
  effect on, tap it again to switch it off — or hold it for as
  long as you want it (your choice),
  and leaving JAM closes them. White 10 ECHO, 11 DUB, 12 DRIVE,
  13 CRUSH, 14 LOW, 15 HIGH, 16 SUB; black 6 PHASER, 7 FLANGE,
  8 CHORUS, 9 TREMOLO, 10 PAN, 11 PITCH. SPRING, BAND and SHIMMER
  stay on the FX → PERFX page only. Black keys 1–5 still open/close
  the five channels, white keys 1–9 stay lit, and the effect keys
  stay dark unless active (latched ones blink). While the REC LOOP is
  armed the white keys are the one-shots again and black keys 6–8
  throw the last sound, as before.
- **SYNTH 3 presets on knob 1, white keys are steps again.** On the
  SYNTH page knob 1 is now PRESET (then CUTOFF / RESO / ENV, with
  MOD / LEVEL on the more page); the presets no longer sit on the
  white keys, so the white keys toggle SYNTH 3 steps like every
  other instrument.
- **Preview notes, and the pattern follows at once.** Turning the
  SYNTH 3 preset, CUTOFF, RESO, ENV or MOD — or changing a SYNTH 2
  instrument/engine or its filter — plays a short preview note so
  you hear the change even between pattern hits, and the playing
  pattern takes the new sound immediately: preset and filter knobs
  are global now, so no recorded motion lane or p-lock quietly
  rewrites them back on the next step. SYNTH 3 also sits higher in
  the breakbeat mix, so its preset and filter changes are audible
  in the track, not only in the preview.
- **Steps toggle on the press.** On every instrument (808, 303,
  SYNTH 1, SYNTH 2, SYNTH 3) a step switches on or off the moment
  you press its key — no quick-tap timing to miss, in the emulator
  or on the device. Holding a step and turning a knob still edits
  and p-locks that step, exactly as before.
- **Nothing is locked to the generated cast.** What a generator
  picks is only the starting point: after a track is made, every
  instrument stays changeable — including the breakbeat synth,
  whose instrument/engine you can change on the SYNTH 2 page and
  whose filter is knob 4 (FILTER) on the STRING page.
- **Emulator page tidier.** The presets panel below the emulator
  synthesizer is removed — presets live on the synthesizer itself,
  so the panel only repeated them.

## 0.2.60-beta · 17 December 2026 (previous production release)

- **HASAPIKO ACID plays true hasapiko 2/4.** The world no longer
  rides the zeibekiko 9/8: drums, melody phrase, bass, kompania
  chops and section cadences run in 16 steps (two 2/4 bars), dum
  on every beat, tek on beat 2, tek-a lift on the offbeats. The
  other worlds stay zeibekiko 9/8.
- **All 12 roots.** Both generators now draw every root, including
  C#, F# and Ab (before: 9 of 12, with D/G/A doubled).
- **Sharper bouzouki.** The synthesized bouzouki is brighter and
  more live-sounding: more pick, less filtering, faster attack —
  less piano/laterna, more like a player in the room. The other
  string instruments are unchanged.
- **Song codes page and press kit on the site.** The homepage now
  has Play and Song-code buttons up top; [codes/](../codes/) lists
  ready CG-xxxx codes you can play in the emulator or type on the
  device, and [press/](../press/) collects copy-ready text,
  posters, videos and images for anyone writing about Camel Groove.
- **Easier emulator page.** "Start here" over the Play buttons,
  tappable INTRO/BUILD/DROP/BREAK/AUTO, a plain-words JAM card,
  preset categories/favourites/compare, secondary panels folded
  into "More", and fullscreen now snaps exactly to the synthesizer
  with Mute/Exit always visible.
- **Note: song codes CG-xxxx from 0.2.59 make a different track**
  in 0.2.60. Within 0.2.60 the same code remakes the same track.

## 0.2.59-beta · 17 December 2026 (production release)

- **More variety in every generated track.** Worlds and dromoi really
  change from track to track (no root is locked to one world any
  more), melody themes repeat far less, and each dromos — HIJ, OUSAK,
  RAST, SABAH, HIJKAR — phrases, harmonises and cadences in its own
  voice; OUSAK no longer speaks like PHRY. Worlds differ more in
  density, swing, kit and kompania. The zeibekiko phrase ending now
  approaches the root smoothly with each dromos's own note.
  **Note: a song code CG-xxxx from 0.2.58 now makes a different
  track.** Within 0.2.59 the same code still remakes exactly the
  same world, dromos and track — including a world you chose
  yourself, whose code now remakes that world.
- **The banner shows the kind again.** When you generate, the blue
  banner shows TECHNO ACID / DUB / ENERGY / ETHNIC, or the world and
  dromos for techno rebetiko (for example `SMYRNA HIJKAR`), and stays
  about 2.6 seconds so you can read it. The song code stays in the
  footer below.
- **Protective fixes.** FX Fold/Crush drive is applied once with a
  clamp and a DC blocker (it could explode before); the 303 lite
  mode under CPU overload is clamped stable; the PERF ceiling covers
  release tails; the installer reports stock-firmware success only
  for a real V15/V16 identity. The minor SYNTH 3 PAD no longer plays
  over major-third dromoi (Hijaz/Rast/Hijazkar). ENERGY tempo is
  capped at 136 BPM.
- **CPU guard, smoother.** The guard now steps down one level at a
  time instead of jumping straight back to full voices, so a short
  break no longer brings everything back for one block before the
  drop cuts it again. Kompania keeps the right strings for the strum
  direction when voices are limited, one-shots never exceed their
  voice limit (kick/bass hits are protected when voices are stolen),
  and the master chain idles bit-identically in silence.
- **Emulator page safety.** Imported `.x0b` files are size-checked
  before they are read, one corrupted part of a saved project no
  longer loses the other five (it resets that part with a warning),
  and a Content-Security-Policy runs in report-only mode.

## 0.2.58-beta · 16 December 2026 (previous production release)

- **Worlds and a random dromos.** The 8th white key on JAM (techno
  rebetiko) no longer makes Hijaz every time: each press draws a
  random **world** — PIRAEUS (124–128 BPM), SMYRNA (116–121, sparser),
  ZEIBEKIKO DUB (110–116, slow and sparse), HASAPIKO ACID (132–140,
  dense, 303 in front; the drums stay zeibekiko 9/8) — and a random
  **dromos** (HIJ, OUSAK, RAST, SABAH, HIJKAR). The screen shows both,
  e.g. `SMYRNA HIJKAR CG-8563`, and the same song code remakes the
  same world, dromos and track. To choose the world yourself: on the
  JAM page hold `SEL` and **hold** the 1st white key (PIRAEUS), the
  2nd (SMYRNA), the 3rd (ZEIBEKIKO DUB) or the 4th (HASAPIKO ACID)
  until the screen says `HOLD: <world>`; a chosen world plays in its
  own dromos (Hijaz, Rast, Ousak, Sabah). A short tap of SEL + white
  key still types a song-code digit, exactly as before.
- **Better seating, more sounds.** Both generators seat their
  instruments and levels per instrument drawn, and Synth 2 now draws
  its preset together with filter/envelope/FX shaping (cutoff,
  resonance, attack, decay, sustain, release, detune, pulse width,
  reverb/delay sends, pan) per style — the same preset sounds
  different on every track, so there are more sounds without new
  presets. Melody phrases answer and thin out instead of repeating
  exactly; the techno 303's second bar echoes the first with octave
  turnarounds.
- **Section turnarounds change every track.** Intro, build/theme,
  drop/answer and break/ending each draw their rhythm, positions and
  contour per track — the ending no longer plays the same turnaround
  every time. Only the last hit home on the root always stays, so the
  section still closes properly. Same song code, same turnarounds; a
  locked melody keeps its own.
- **One-shots at the track's level.** The 16 one-shots are normalised
  into one level family and sit inside the band at the drop's level —
  no longer some much louder and some quieter than the playing track.

## 0.2.57-beta · 16 December 2026 (previous production release)

- **Dromoi scale tables.** On the REBETIKO page, knob 3 (SCALE) now
  continues past HIJ: OUSAK, RAST, SABAH, HIJKAR — the Greek roads as
  scale tables for techno rebetiko, no new engines. AUTO still makes
  Hijaz exactly as before; a chosen dromos is respected on OCT+.
  One-shots follow the dromos too. Default sound unchanged.
- **Song code.** A track made with the 7th (TECHNO) or 8th
  (REBETIKO) white key on JAM now shows its code, e.g. `CG-4821
  TECHNO`, at the bottom of the JAM page. The same code makes the
  same track again: on the device hold `SEL` on JAM and press the
  four digits on the white keys (white 10 is 0), then press the 7th
  white key for techno or the 8th for techno rebetiko; in the
  emulator open `emu/?seed=CG-T4821` or `emu/?seed=CG-R4821`.
  A variation (OCT-) or a seeded song has no code.
- **Undo a generation, lock a part.** After generating, hold `HOME`
  and press `REC` to go back to the previous track (with its tempo
  and song code); hold `HOME` and press `PLAY` to come forward
  again. Hold `SEL` and press a black key 1–5 to lock a part
  (1 = 808, 2 = 303A, 3 = SYNTH 1, 4 = SYNTH 2, 5 = SYNTH 3):
  generating again changes everything else and keeps the locked
  part's notes and sound. Same black key again unlocks. In techno
  rebetiko the 808 or the SYNTH 2 melody can lock; the screen says
  so for the others.
- **Guided emulator, export, cheat sheet.** The emulator page now
  opens with two big buttons, **Play techno** and **Play techno
  rebetiko** — one press starts a generated track (it asks first
  before replacing a personal pattern). Record/Stop plus
  **Download WAV** and **Download MIDI** export what you hear.
  A one-page cheat sheet (English/Greek)
  is on the site (today it lives with the manuals). Homepage cards now stack one per row on
  phones.

## 0.2.56-beta · 16 December 2026 (previous production release)

- **Drum-track mutes follow the pattern in SONG too.** The song
  bars still decide the five channel mutes, but each pattern's own
  closed drum tracks now load with the pattern that plays, bar by
  bar (before, they could stay over from the previous pattern).
  A live drum-track toggle while the song plays is performance-only,
  like the channel toggles.
- **Installer backup confirmation.** Pressing Install first asks
  explicitly whether the project is backed up; Cancel backs out
  before anything is written.
- Site hardening and wording: safe security headers, precise
  anonymous-statistics wording, corrected font notices. Sound and
  projects are unchanged.

## 0.2.55-beta · 16 December 2026 (production release)

- **Each pattern remembers its own closed channels.** Close drums
  and bass on P2 in the MIXER (or on JAM's black keys 1–5), press
  `SAVE`, go back to P1: open there. P2 keeps them closed, also
  after switching the FM-1 off and on — build a song pattern by
  pattern. Closed drum tracks are per pattern too, a favourite
  copy carries the track's mixer, and a new AUTO track still comes
  out whole.
- **Cleaner bouzouki and baglamas.** The bouzouki and baglamas
  string pots are cleaner — only those two instruments' pots
  changed.
- **Throw effects on every black key of 808 MIX.** On HOME's 808 MIX
  page (press HOME three times, check the title) the PERFX are gone
  from the black keys: white keys 1–16 stay the one-shots and every
  black key 1–11 throws the last sound, as on the 1-SHOT page —
  TRIPLET, CLIMB, FALL, RISER, DOWN, LONG, PUSH, STUTTER, plus the
  new BOUNCE, WAVE and ROLL on black 9–11 so no key is empty. The
  sixteen PERFX live on the FX button's PERFX page. Tapping `OCT+`
  alone still chooses patterns 17–32, and `SEL` is the ordinary list
  again. Throws from black 9–11 record into the REC LOOP too.
- **Phone visualization that cannot be starved.** The emulator's
  light-organ glow behind the panel and the waveform inside the
  synthesizer are now driven on phones by the audio worklet's own
  output measurement, not only by an AnalyserNode some mobile
  browsers leave flat; a larger halo spills behind the panel, and
  reduced-motion phones get a gentle single-hue pulse instead of a
  frozen display.
- **MIDI clock out over USB, on by default.** Press `GLO` once
  (check the title: **GLOBAL**), open the `MIDI` group: the first
  row is `CLOCK OUT USB`, `ON` by default, so a computer or
  another USB-MIDI device can follow the FM-1's tempo. USB only —
  the TRS socket is MIDI in only and never sends clock out.
- **Favourite copy on JAM.** On the JAM page, tap `SAVE` once and
  the whole track is copied into the next empty pattern and the
  project is saved: `FAVOURITE SAVED -> P<n>` (or
  `FAVOURITE -> P<n> AT STOP` if the save waits until playback
  stops; every tap takes the next empty pattern after the current
  one; `SAVED (NO EMPTY PATTERN)` / `NO EMPTY: SAVES AT STOP` if
  every pattern is full). It never overwrites a pattern. On every
  other page `SAVE` saves normally. Identity stays `FM-1_302`.

## 0.2.54-beta · 16 December 2026 (previous production release)

- **The red REC switch works the REC LOOP on JAM.** On the JAM page,
  press the red `REC` switch once to arm the REC LOOP, again to cancel
  the arm — or, while recording, to end the take early and keep what
  you played. It does exactly knob 1's `ARM`/`OFF`, and knob 1 keeps
  working and shows the same state. On every other page `REC` still
  toggles pattern recording, and `HOME + REC` (Undo) and `SAVE + REC`
  (clear part) are unchanged everywhere. Sound, patterns and projects
  are unchanged, identity `FM-1_302`.

## 0.2.53-beta · 16 December 2026

- **REC LOOP on the JAM page.** No SELECT walk to record any more: on JAM
  (HOME once, the boot page) knob 1 is `REC` (turn right to `ARM`), knob 2
  `BARS` (1–4), knob 3 `PLAY` (loop on/muted), knob 4 `CLEAR`. While armed
  or recording the screen shows `REC ARMED` / `RECORDING` with the bars,
  the white keys are the sixteen one-shots and black keys 6–8 throw the
  last sound (black 1–5 still open/close the channels); when the loop
  plays, the section keys return. White keys 9–16 are one-shots 9–16 at
  any time. The old `1-SHOT REC` page stays, with the same four knobs.
  The melody knobs (DENS/ROOT/SCALE/MUTATE) stay on the REBETIKO page.
  Sound, patterns and projects are unchanged, identity `FM-1_302`.

## 0.2.52-beta · 16 December 2026

- **HOME gathers the live pages.** Press HOME once: JAM (intro / build /
  drop / break, AUTO, TECHNO white 7, REBETIKO white 8, and the five
  channels open/close on black keys 1–5). Press HOME again: the whole
  MIXER. Press HOME again: 808 MIX, the 808 faders on screen
  and knobs (ALGO picks the drum track, knob 1 its volume; black keys
  1–11 are the first eleven PERFX, white keys 1–16 the one-shots). Press HOME again: SONG, the P1
  bars table. Press HOME again:
  back to JAM, which is also the boot page. JAM is no longer an ARP
  generator page — the 808 stays a clean instrument (808 GROOVE,
  REBETIKO, KOMPANIA). Seed notes are played on REBETIKO/KOMPANIA.
- **FX opens straight on PERFX.** Press FX once and the 16 performance
  effects are already on screen — no three presses through REVERB and
  DELAY first. Press FX again for REVERB, again for DELAY. Sound,
  patterns and projects are unchanged, and the identity stays
  `FM-1_302`.

## 0.2.51-beta · 15 December 2026

- **Boots straight onto the JAM page.** Power on and the intro / build /
  drop / break sections are already on screen, with AUTO, TECHNO (white
  key 7) and REBETIKO (white key 8) one press away — no three presses
  from the 808 page first. Everything else is unchanged: sound, TECHNO
  style, techno rebetiko, levels, patterns and projects, and the
  identity stays `FM-1_302`.
- **Emulator light organ and demo track.** The browser emulator now
  glows behind the synthesizer with the rhythm, changing colours as it
  plays, and PLAY starts a full techno track with every part together.
  On a phone held sideways the synthesizer stretches to fill the whole
  screen.

## 0.2.50-beta · 15 December 2026

- **Page changes during PLAY land whole.** On the device a steady
  screen and PLAY alone were smooth in 0.2.49, but changing page
  while playing stuck the two pages together until STOP. The viewer
  now holds the old page whole until the new one has fully arrived
  and then shows it at once, and while a page is landing it has
  absolute priority: meters, scope and playhead updates wait (the
  newest state is repaired in after) instead of stealing speed
  mid-landing. Sound, TECHNO style, techno rebetiko, levels,
  patterns and projects are unchanged, and the identity stays
  `FM-1_302`. (This was the production release before 0.2.51-beta;
  the draft-preview wording in the entries below is the status at the
  time each was written.)

## 0.2.49-beta · 15 December 2026 (draft preview)

- **The mirrored screen lags less.** 0.2.48 was much better on the
  device but still laggy at the measured 6.3–9.5 KB/s host drain.
  The picture now packs about a fifth smaller again: repeated shapes
  inside a changed area are sent once and pointed to, and
  near-identical shades (anti-aliased fringes, gradient steps) share
  one colour, so they collapse into runs. Less picture waits in line
  ahead of a knob turn (smaller queue targets), a new page shows
  after a shorter hold and keeps arriving at full speed until it has
  landed instead of slowing down halfway, background repairs arrive
  in smaller, more frequent rounds, and a backlog travels in bigger
  parcels, which may double the speed on computers whose limit is
  per message rather than per transfer. Sound, TECHNO style, techno
  rebetiko, levels, patterns and projects are unchanged, and the
  identity stays `FM-1_302`. Production remains 0.2.45-beta until
  this draft is tested on the device.

## 0.2.48-beta · 15 December 2026 (draft preview)

- **The mirrored screen travels lighter.** Measured on the real setup,
  the computer takes the mirror stream at only about 6.3–9.5 KB/s,
  while PLAY asked for roughly 13–15.8 KB/s and a page change was
  12.8–19.3 KB — so the picture fell behind however the pacing was
  tuned. Now the stream itself is about a third smaller: a new rect
  packing sends repeated rows and recent colours in shorthand (an
  older mirror page still gets the old packing), changed areas are
  cut in narrower 4-pixel column blocks, and background repair rounds
  while playing are paced so they cannot steal speed from the
  playback updates. A page change is also announced to the mirror
  explicitly (the old guess from drawing sizes almost never fired
  during playback), and the mirror page holds the picture for a
  moment and then shows the new page whole instead of in strips. Sound, TECHNO style, techno rebetiko, levels,
  patterns and projects are unchanged, and the identity stays
  `FM-1_302`. Production remains 0.2.45-beta until this draft is
  tested on the device.

## 0.2.47-beta · 15 December 2026 (draft preview)

- **Steadier screen mirroring, page changes first.** 0.2.46 was much
  better on the device, but changing page still crawled and the old
  page lingered in strips. A large change now lands as one burst:
  repair rounds start at once and encode more, more chunks leave per
  tick while the backlog drains, and small playback updates wait
  until the new page is on screen. The viewer page also no longer
  redraws the whole picture for every new colour. Sound, TECHNO
  style, techno rebetiko, levels, patterns and projects are
  unchanged, and the identity stays `FM-1_302`. Production remains
  0.2.45-beta until this draft is tested on the device.

## 0.2.46-beta · 15 December 2026 (draft preview)

- **Smoother screen mirroring during playback.** The mirrored picture
  still stuttered in bursts on the real device with PLAY. The caps
  behind the bursts are loosened: fast-moving parts (playhead, meters)
  update about 30 times a second instead of 20, deferred parts are
  repaired sooner while playing, and a backlog drains faster instead
  of arriving in bursts. The numbers under the picture now show the
  worst gap of the last 5 seconds ("max gap (5s)"), so they describe
  how it is playing now, not an old hiccup. Sound, TECHNO style,
  techno rebetiko, levels, patterns and projects are unchanged, and
  the identity stays `FM-1_302`. Production remains 0.2.45-beta until
  this draft is tested on the device.

## 0.2.45-beta · 15 December 2026

- **Camel Groove gets its own FM-1 identity: `FM-1_302`.** Older
  releases reported a version-coded identity (`FM-1_9000244` for
  0.2.44), which sits inside X0X's identity range; the Firmware Hub
  check flagged it as another card's. From 0.2.45 the identity is
  fixed at `FM-1_302` for this and every later release (30 for
  Greece, 2 for techno + rebetiko), so the plain M-UPGRADE handshake
  and the full identity are the same. The update loader is unchanged
  (`ota-FM-1_900`, Felucca's). Sound, TECHNO style, techno rebetiko,
  levels, patterns and projects are unchanged. The backup page and
  `tools/x0x_backup.py` recognise both `FM-1_302` and older Camel
  Groove devices (`FM-1_90001xx`/`FM-1_90002xx`), so a backup made
  on 0.2.44 restores on 0.2.45 and the other way round.

## 0.2.44-beta · 14 December 2026

- **The one-shot loops follow the song — root and scale, both
  modes.** They used to be natural minor over the root whatever was
  playing, and a held bass/chord loop transposed itself through a
  minor progression under a track that stayed on the tonic, so some
  loops changed note and wandered off the music. Now every pitched
  layer (main note, chord tone underneath, tuned drum fills) lands
  in the playing song's scale: Hijaz over techno rebetiko (major
  third, flat second — no minor third against the bouzouki), the
  generator's minor/dorian/phrygian over TECHNO (Hijaz colour in the
  ethnic style), and the key read from your own notes over a manual
  pattern. Bass/chord holds stay on the tonic (filter, strength and
  stereo still evolve), arps and throws move by scale degrees, bass
  throws land on the root/fifth/octave, and held loops plus the REC
  LOOP adapt at the next hit when a new track is generated. The ROOT
  knob still overrides the root; the scale follows, transposed with
  it. TECHNO style, techno rebetiko sound, levels, intro hold and
  loop lengths are unchanged.

## 0.2.43-beta · 14 December 2026 (draft preview)

- **Deep-audit fixes after 0.2.42; the TECHNO style and the techno
  rebetiko sound are kept.** Generate: three scale masks corrected
  (phrygian, minor pentatonic, major pentatonic — notes outside the
  scale could be drawn); the ethnic style's SYNTH 3 is a non-chord
  preset now, so no minor chord fights the Hijaz colour; loop
  lengths really draw 20/35/45 (1/2/4 bars); OCT− keeps form, swing
  and loop length, and is genre-safe (on the REBETIKO/KOMPANIA page
  over a techno track it warns and changes nothing; on an empty
  pattern it says there is no song yet); a generated track seats
  factory defaults first (drum levels/tune/decay/sends, kit level,
  SYNTH 3 level, reverb) so hand tweaks cannot leak into the next
  track; clearing a part clears its arrangement, copying carries
  it; section fills no longer land in intro/break; the Synth 2
  figure is never silent through the whole DROP; section edits
  beyond 36 in total are shared fairly between sections.
- **Sound, measured and moderate:** TECHNO levels rebalanced
  (drums down a little, 303 and SYNTH 3 up, Synth 2 stab present),
  gentler master compressor so the limiter is not always engaged,
  wider delay and left/right Synth 2 / SYNTH 3 so TECHNO uses the
  stereo field, PERFX makeup seated (DRIVE/SUB/LOW down a little,
  HIGH/BAND up, LOW+HIGH together no longer near-silent, SPRING and
  SHIMMER trimmed), SYNTH 3 chord presets no longer jump with voice
  count, one-shots about 3 dB louder with trims, kompania baglamas
  louder and less harsh. Techno rebetiko generation is unchanged
  apart from the scale-mask and drum-rate bug fixes and the
  baglamas level.
- **Code/USB/emulator:** restore clamps Synth 2 by the saved
  engine (a VA preset no longer collapses when the running engine
  is pluck); a SysEx abort can no longer interleave with the next
  transfer; the screen mirror reconnects cleanly after a port
  change or reload; backup no longer fights the mirror; unplugging
  USB releases only USB-held notes; the installer always closes its
  link and verifies the rebooted identity; undo aborts keep redo
  history; the backup page states honestly that staging a restore
  erases the previous-save fallback copy.

## 0.2.42-beta · 14 December 2026 (draft preview)

- **The Synth 2 stab changes with every TECHNO track.** It used to be
  the same high beep-beep on every press (steps 2/10/14, note
  60+root, Resonant Stab/Sub Square, fixed wet reverb/delay sends).
  Now each press draws a rhythmic figure (16 two-bar figures, silent
  and one-hit ones included; dub sparse and dark, energy denser), a
  pitch scheme in a lower register, and a **matched cast combo**:
  Synth 1 bass + Synth 2 stab + SYNTH 3 pad/stab are drawn as one of
  32 curated combinations (8 per style) so all three synthesizers
  play and fit each other. Synth 2 sounds rotate through Hard Saw,
  Acid Pulse, Resonant Stab, Rave PWM, Sub Square, Short Pluck and
  (dub only) Dub Stab, with low, per-track reverb/delay sends —
  mostly dry, sometimes completely dry. BUILD/BREAK keep the drawn
  figure's own hits instead of forcing step 2/10. A real preset bug
  is fixed too: a TECHNO press right after rebetiko clamped every
  drawn Synth 2 VA preset above 3 down to 3, because the clamp read
  the engine state before the audio side had applied the engine
  change -- the first instrument stuck, whatever the cast drew.
  Levels are rebalanced by measurement: 303 in front, Synth 2 down,
  SYNTH 3 up, and the intro is audible (303 on 8ths, bass quarters,
  both pad hits) while still holding. Loop lengths and techno
  rebetiko are unchanged.

## 0.2.41-beta · 14 December 2026 (draft preview)

- The mode is called **TECHNO** now, clean and simple. Each press draws
  a style -- **acid, dub techno, energy techno or ethnic** -- all
  electronic techno music; ethnic is only a Hijaz colour on the 303. It is drums +
  303 acid line in minor/dorian/phrygian (no Hijaz) + Synth 1 bass +
  sparse Synth 2 stab + SYNTH 3 pad/chord stab only. The three
  independent melodic lines that read as organ/tsifteteli are gone,
  swing is 0-4, no zeibekiko rim/cowbell, 126-134 BPM, levels
  re-seated (drums front, bass under). No strings, no kompania, no
  FM lead in techno. Techno rebetiko untouched.

## 0.2.40-beta · 14 December 2026 (draft preview)

- Deep sound pass: the child-organ/laterna colour is gone. SYNTH 3 now
  uses real PolyBLEP saw/pulse oscillators instead of an additive sine
  stack; FM Lead (was ratio-2 hollow), Sub Square (was 50% square with
  organ sustain), Sub FM, Detuned Lead and the Synth 1 pedal basses
  revoiced with shorter sustains/releases; voice-count gain no longer
  pumps levels; ethnic AUTO opens the SYNTH 3 filter. Drums, 303 and
  kompania strings unchanged.

## 0.2.39-beta · 14 December 2026 (draft preview)

**SYNTH 3 is a techno synthesizer now.** All eight presets were
rebuilt as electronic techno sounds — **ACID LEAD, TECHNO PAD, TECHNO
STAB, ACID LINE, TECHNO PLUCK, ROLLING BASS, TECHNO BASS, CHORD
STAB** — saw-like harmonic stacks, fast attacks and resonant filter
envelopes, no vibrato and no string body. Ethnic techno draws only
TECHNO STAB / ACID LEAD / ACID LINE / TECHNO PAD / CHORD STAB from
SYNTH 3, so ethnic means the Hijaz line over a techno foundation, not
guitar-like sounds: the plucked strings live only in the
kompania/techno rebetiko side, which still sounds Greek. Techno
rebetiko generation, cast and seating are unchanged (its SYNTH 3 layer
behind the strings is now TECHNO PLUCK / TECHNO PAD / ACID LINE).
Draft preview, not production; **back up before installing**.

## 0.2.38-beta · 14 December 2026 (draft preview)

**Ethnic techno is acid techno again, on the liked 0.2.26 base, with
an electronic cast — and both modes draw a longer loop.** The 0.2.37
dub/deep/hypnotic redesign is gone: ethnic techno (the 7th white key on the JAM page)
restores the 0.2.26/0.2.34 generation — Hijaz independent-note lines
with the acid 303 in front (density 48–77), Synth 2/3 lines above,
zeibekiko rim/cowbell figures in the techno grid, drawn bass figures,
124–134 BPM, and the full 0.2.26 INTRO (stored kick/hat groove, Synth
2 line whole), still opening on the INTRO and holding it. The cast is
electronic only: Synth 2 VA Resonant Stab / Sub Square / Detuned Lead
or FM Sub FM / FM Lead, SYNTH 3 ETHNIC LEAD / SWEET LINE / DUB PAD —
no plucked strings, no kompania, and the 0.2.37 `Dub Stab` / `DUB
CHORD` are not drawn (they stay in their banks to pick by hand). The
factory mixer/master and BD/CH/OH at 64 are seated explicitly.
Techno rebetiko's generation, cast and seating are untouched. Both
modes now draw a **loop length of 1, 2 or 4 bars** (ethnic 16/32/64
steps, rebetiko 18/36/72 zeibekiko steps; larger preferred): bars
after the first carry a turnaround variation inside the same section,
so the exact loop turns around later, not every bar. And switching
genre always asks first: the 8th white key / `OCT+` on an ethnic pattern (and
the 7th white key on a rebetiko pattern) show `CLEARS THIS PATTERN` — `SEL`
yes, `HOME` no — even when the 303 lane is empty. Draft preview, not
production; **back up before installing**.

## 0.2.37-beta · 14 December 2026 (draft preview)

**Ethnic techno is techno now, and every track opens on the intro.**
Techno rebetiko is untouched — it was praised on the device, so its
generation, cast and seating are exactly as before. Ethnic techno is
redesigned as a pure techno foundation in four drawn styles: **dub**
(118–124 BPM, space, dotted-eighth tape delay), **deep** (122–128,
offbeat open hats and bass), **hypnotic** (126–132, driving hats,
rolling/gallop bass) and **acid-lite** (128–134, a sweet 303 lead).
Fixed roles: 808 groove (kick tuned to the root), Synth 1 sub bass,
Synth 2 dub chord stabs (new VA preset `Dub Stab`), SYNTH 3 chord
top (new preset `DUB CHORD`) or pad, 303 off or sparse. No
bouzouki/string sounds, no Hijaz motif, no zeibekiko figures:
natural-minor harmony with an occasional ♭2 colour note. And a
generated track — ethnic (the 7th white key on the JAM page), techno rebetiko (the 8th white key) or
`OCT+` on REBETIKO — **opens on the INTRO and holds it**: no
automatic advance. Call BUILD/DROP/BREAK (or THEME/ANSWER/ENDING) by
hand, or switch AUTO on (the 5th white key) and the form runs from a 4-bar
intro. Draft preview, not production; **back up before installing**.

## 0.2.36-beta · 14 December 2026 (draft preview)

**The generators learn arranging, and every preset is measured.**
Both AUTO modes now write one small motif and repeat it (A A A B)
over a shared i–♭II–i–V Hijaz progression, with pauses, stepwise
melodies and a cadence home — instead of independent random notes.
One lead at a time: the strings lead, SYNTH 3 and the kompania
answer in the pauses, the 303 is a low ostinato. A generated track
starts sparse on the INTRO and builds in order — intro, build,
drop, break (techno rebetiko: intro, theme, answer, ending, the
same flow) — then loops; no form jumps from intro to drop. AUTO
seats its own mixer, master, scale (Hijaz) and density every press.
Presets, measured before/after: FM ratios snap to musical values
with an index envelope, a post lowpass and DC blocker (inharmonic
energy 44–97% → ~0%); VA gets a real 2-pole resonant filter, pulse
DC removal and symmetric detune; bouzouki/tzouras/baglamas/kithara
and the kompania get tuning compensation (flat up to −25 cents →
within ±3.5 cents), a peaking wooden body instead of a lowpass
(the string's harmonics are back) and balanced levels; SYNTH 3
gains its missing 4th harmonic, a true filter cutoff and seated
gains; defaults now match the preset name on screen. Arranging
principles are general practice, clean-room — no code, patterns or
presets copied from other firmwares. Edits you make in any
section (drop/break included) now stay in that section — across
section changes, stop, save and reboot. LOW/HIGH sweep stronger
and smoother; TREMOLO, PAN, PITCH and SUB DROP hit harder.
Draft preview, not
production; **back up before installing**.

## 0.2.35-beta · 14 December 2026 (draft preview)

**Targeted fixes on the restored 0.2.26 sound — generate structure
unchanged.** Synth defaults that sounded out of tune/distorted inside
AUTO tracks are cleaned up: FM bass/lead presets use harmonic ratios
(~1/~2) with lower index (no bell clang), Detuned Lead/SYNTH 3 detune
and vibrato are gentler, pluck/kompania excitation no longer clips,
the double course is +2.6 cents instead of +6.9, Analog Punch is less
hot, and AUTO now centres the 303 tune and sets its volume. Techno
rebetiko leads with bouzouki (62.5%) + baglamas (25%), kompania is
75% baglamas, SYNTH 3 no longer draws the rival ETHNIC LEAD and sits
behind the strings, and the 303 is seated lower. Ethnic techno gets a
little more energy: tempo 127–137 BPM (was 124–134) and kick/hats a
touch forward; melodies, forms and cast are otherwise the restored
0.2.26 ones. Draft preview, not production; **back up before
installing**.

## 0.2.34-beta · 14 December 2026 (draft preview)

**The 0.2.26 sound is back.** On the device, both AUTO modes — ethnic
techno above all — sounded right in 0.2.26 and wrong after the
0.2.27–0.2.33 sound/generate passes, so those passes are reverted as a
whole: the generators (melodic phrases, harmony, casts, tempos, forms,
sections), synth voicing (FM/VA/SYNTH 3/pluck/kompania presets and
engines), factory mixer/master seating, half-step gates, flat
velocities and the master/fxbus/808 levels are exactly 0.2.26 again —
host renders of both AUTO modes are bit-identical to 0.2.26. Kept from
the later drafts: the new one-shots, the mirror fix, the site
(donation links, Emulator icon, warm headings) and the bug fixes
(undo/USB/MIDI/stuck notes, PERFX smoothing, guard cost budget,
kompania level-0, seed-note clamp; `octave_range` is live again with
the restored generator). Draft preview, not production; **back up
before installing**.

## 0.2.33-beta · 14 December 2026 (draft preview)

**Sound and mix: hollow synths and a squashed AUTO, fixed by
measurement.** Two audits rendered every preset and sixteen AUTO
tracks. The synths were near-sines (fundamental 65–100% of sustain):
the VA filter was a one-pole that topped out at 1666 Hz with no
envelope, FM ratios sat between integers (48–58% inharmonic clang in
the attack, and half-step gates meant AUTO heard only that attack),
the bouzouki's body was a 420 Hz lowpass replacing the dry string
(fundamental 100%), SYNTH 3 was organ sines. AUTO had every part
raised additively since 0.2.29: 808+303+bass were 95% of ethnic
power, makeup +15 dB, limiter gain reduction −5.7…−7.9 dB constantly,
crest 13.7/12.8 dB against 17.7/16.0 in 0.2.23. Fixes: VA 2-pole SVF
with filter envelope and log cutoff to 8 kHz; FM ratio snap to exact
integer/half, index floor, post lowpass; pluck/kompania dry string
dominant with parallel peaking body and presence; SYNTH 3 harmonics
4/6/7/8 and FM floor; per-part highpass; 75% gates; velocity
phrasing; preset levels seated; AUTO mixer/master seated calmly
(levels 100/78/88/96/96 ethnic, 98/76/86/100/96 rebetiko, COMP
95→50, makeup +6 dB) with cast caps (no SYNTH 3 bass/stab in AUTO,
303/kompania/kick caps). Measured after: AUTO crest 17.2/17.0 dB,
limiter mostly idle, FM attack inharmonic under 3%, lead fundamentals
mostly 45–75%. AUTO is a few dB quieter at the same MASTER — turn it
up. Draft preview, not production; **back up before installing**;
the ear verdict on the device is still pending.

## 0.2.32-beta · 14 December 2026 (draft preview)

**A deep audit pass: faults fixed everywhere, sound seated.** Three
audits (firmware code, DSP, docs/site/tools) were worked through.
Firmware: undo is bounded and resyncs, and AUTO no longer records
gestures; USB SysEx aborts cleanly; MIDI maps and stuck notes fixed;
ping-pong, motion clear, transport and seed clamp corrected; AUTO
resets its filter; kompania level 0 is truly off; PERFX BAND smooths,
FLANGE TONE, HIGH makeup, DRIVE unity and SPACE floor corrected;
ethnic bass follows sections; one-shot fills sit at the right levels.
DSP: SYNTH 3 polyphony gain, VA pulse DC, FM DC blocker and preset
trims, 808 rimshot/clap/cowbell trim, pluck high register and
retrigger, master/FX makeup. Docs/site/tools: NEW restore page,
manuals, installer/emulator version labels, fail-closed page
generation, PDF generation and link check, test identity, and build
RAM/SDK/CDC and target-budget checks. The FX help card no longer
promises a KIT DRIVE that is not there (REVERB, DELAY, TAPE, PERFX).
Draft preview, not production; **back up before installing**.

## 0.2.31-beta · 14 December 2026 (draft preview)

**Ethnic techno: the techno foundation first.** On the device the
0.2.30 ethnic techno sounded like Greek rebetiko, not techno: the
rebetiko layers stacked (kompania in the ethnic INTRO/BREAK, strings
leading about 70% of the time, the Hijaz progression in the bass,
Synth 2/3 over the bass in the mix, a sparse intro kick and a late
DROP). Now the techno foundation leads from the first bar: no
kompania in ethnic techno at all (it belongs to techno rebetiko),
the plucked strings are colour about 30% of the time instead of the
lead, SYNTH 3 draws a techno cast, the bass is a root pedal weighted
to the offbeats, the mixer seats 808/303/bass over Synth 2/3, the
intro is a full floor and the DROP lands by about bar 5, with a
fixed offbeat open hat and sparse rimshot/cowbell. Tempos drawn by
AUTO are ethnic techno 126–136 BPM and techno rebetiko 122–128 BPM;
the kompania level draw for rebetiko is 60–84. The 0.2.30 phrase,
harmony and seating work underneath is unchanged. Whether it now
sounds like techno is the tester's ear on the device. Draft preview,
not production; **back up before installing** as always.

## 0.2.30-beta · 14 December 2026 (draft preview)

**The generators learn phrases, harmony and seating.** A measured audit
of both AUTO modes (64 seeds each, full-form renders) found the same
roots everywhere: melodies were independent random notes (motif repeat
~0%, mean leap 6 semitones), the Hijaz tonic chord was minor against a
major-third melody, ethnic techno sat on a static root pedal with
Synth 2 and Synth 3 in the same register (20% unison), sections were
inverted (full INTRO, strings missing from the DROP), the kompania
measured 11–17 dB under the lead, and the master limiter sat on its
ceiling with the MASTER knob feeding it. Now: a phrase generator
(motif stated, repeated, answered by its mirror, cadence home; tied
long notes), the tonic is major {0,4,7} with V closing the bar,
ethnic techno borrows the rebetiko progression (I–♭II–iv–V per
quarter, bass follows, Synth 2 echoes the lead an octave below in its
gaps), sections rise INTRO < BUILD < DROP, drums de-stacked (no
snare/tom pile on the zeibekiko push, open hats ring, rolls are the
fill's), kompania audible (cast level/density up, off-kick chops, and
it joins ethnic INTRO/BREAK), cast fixes (DUB PAD and Detuned Lead out
of AUTO, no double pluck, VA/FM seating), AUTO seats the mixer
(levels, pans, reverb sends, unmute), and the MASTER volume sits
after the limiter with gentler makeup. OCT+ on the REBETIKO page now
respects your ROOT/tempo/presets/kompania and opens on the THEME (it
looped the sparse INTRO); AUTO the 7th and 8th white keys still draw a whole new
track. Measured after: motif repeat 29–35% (ethnic lead/303), unison
0%, rebetiko melody 10.8 notes/bar with 51% stepwise motion, drums
40.2 → 28.3 hits/bar, stereo side/mid roughly tripled. Whether it
sounds right is the tester's ear on the device.

## 0.2.29-beta · 14 December 2026 (draft preview)

**One-shots you can hear, on the beat.** On the device some 0.2.28
loops were too quiet or inaudible over the track and did not always
sit with the beat. Measured: in-mix loudness spread 13.4 dB (RIM
-21 dB under the track, CLAP -20, ACID -18, against SWELL -8) —
sparse short hits, one waveform each, masked by kick/bass/hats, and
the press was the loop's phase, so an offbeat loop tapped on the
beat played on the beat. Now: twelve layered synth loops (main
waveform + aux layer in its own waveform + sine sub) and four drum
FX fills (KICKFIL double-kick, SNRROLL snare roll into 32nds,
TOMFILL descending toms, HATFILL hat bursts — each over a synth
body), denser patterns, levels seated in the mix (spread 3.1 dB,
-9.4 to -6.4 dB under the reference track), the LEVEL-100 gain
raised 0.65 to 0.85, and patterns in bar coordinates: a press
quantizes to the nearest 16th and the loop rotates to the bar, so
STAB/PULSE land on offbeats and fills fill the bar's end whenever
you press (first hit at most 3 steps later; DARKCHD/SWELL pads start
at the press). REC LOOP records and replays the same bar phase. Root
still follows the song. Whether they sound right is the tester's ear.

## 0.2.28-beta · 14 December 2026 (draft preview)

**One-shots rebuilt as techno-ethnic loops.** The 0.2.27 set still
sounded like bells, all the same, on the device — one FM-sine recipe
at inharmonic ratios, index held for hundreds of milliseconds, tails
of seconds. The core is new: subtractive waveforms (saw, pulse,
square, sine-sub, noise, membrane) through a 2-pole filter with a
cutoff envelope, soft-clip drive on bass/stab, choke groups for bass
and hats, gates measured in sequencer steps (13 of 16 at most 2
steps; SUBDUB, DARKCHD and SWELL are the deliberate long ones), and
FM only as a 20–50 ms attack transient at index ≤ 0.9. Sixteen loops
of a half-bar or a bar, each with its own waveform, register, rhythm,
gate and stereo place: SUBDUB, RUMBLE, ACID, ETHBASS, STAB, DARKCHD,
ARP, ETHARP, PLUCK, HOOK, HATS, SHAKER, CLAP, TOMS, RIM, SWELL — no
instrument names, no Hijaz phrases; natural minor over the root with
rare flat-2/flat-6 ethnic accents. A tap plays the loop once from
your press (quantized to the nearest 16th, swing included — tap CLAP
on the backbeat, HATS on the offbeat); holding repeats it evolving
over an 8-repeat cycle (filter, velocity, pan, FM index and a class
transpose); releasing in the gap after the last hit cancels the
pending repeat. Throws keep their rhythms with the transpose adapted
to the sound's class, and ZEIBEK becomes PUSH (steps 0, 3, 6, 10, 14,
15, anticipating the bar). REC LOOP, quantization, swing and the
overload guard cap are unchanged. Measured solo at 124 BPM: peaks
0.29–0.47, no pair of loops above 0.84 spectrally similar, nothing
ringing past its loop end. The short-gesture rules are inspired by
RhinoTiger's one-shots (GPL-3.0, credited in the notices); the code
and voicings are our own. Whether they now sound right is the
tester's ear, not a measurement.

**Guard stack budget, and a wording correction.** The overload
guard's PERF16 cap counted effects and kept the three filters first,
so cheap stacks were shed while heavy ones passed, and L3 could
leave two filters and nothing musical. L2/L3 are now cost budgets
spent in musical priority order (filter gesture, ECHO, DUB first;
SPRING, SHIMMER, PITCH shed first; cheap effects may stay; a lone
heavy effect still sounds). And the 0.2.26 entry below no longer
claims more than was shown: the tester confirmed on his FM-1 with
0.2.26 that the overload distortion he had heard was gone — that is
the evidence, not a general guarantee for every track and stack.
Draft preview, not production; **back up before installing** as
always.

## 0.2.27-beta · 14 December 2026 (draft preview)

**Synth defaults without bells.** On the device some default synth
sounds rang like bells, jumped out, or sounded strange. Every preset
was measured solo and in a mix (spectrum, inharmonic energy, loudness,
tail). The FM banks were the cause: their Ratio pots sat between
integer ratios with a high index held constant for the whole note —
30–97% of the sustain energy was inharmonic, centroid up to 7.2 kHz.
Now all FM presets sit on integer ratios with a seated index/feedback,
and the FM index itself decays with the Decay knob, so the attack keeps
its character and the sustain settles round instead of ringing. The VA
bank is level-seated (phrase RMS was 0.040–0.157 across presets, now
0.054–0.089), tzouras/baglamas sit with the bouzouki instead of under
it, and SYNTH 3's loudest presets (TECHNO STAB peaked 0.70) are seated
with the rest. A fresh project now really starts on the Acid Pulse it
shows, and the generic FM pots start on a round ratio. AUTO's cast
widens a little — Acid Bite, Rubber FM, Acid Pulse and Acid FM return
at low weight now that they measure as smooth as the rest; Reese Drive,
Dark Growl and the clang/stab voices stay hand-pick only. Saved
projects keep every setting and format; only the sustain of FM patches
is less metallic, and re-picking a preset loads its new voicing.
Rhythm, tempos and variety are unchanged.

**Screen mirror without the PLAY freeze.** The mirror still froze on
the real device (reported on 0.2.26). Diagnosis: the old adaptive pace
collapsed on any computer whose USB transfers take a few ms to
complete — one refusal shrank the chunk, the next stretched the
interval, and the stream settled at ~7 KB/s, below the PLAY load, so
the picture moved in bursts a second apart. Now chunks are always
full-size, a refusal is retried at the next millisecond, two chunks
may queue on USB, and repair rounds are rate-capped while playing so
they cannot storm the main loop. The mirror page shows diagnostic
numbers under the picture (fps, KB/s, worst gap, and the device's own
counters) — if it still stutters, those numbers say where. Not yet
proven on hardware; that verdict is the tester's.

**One-shots that differ** (superseded by the 0.2.28 loop redesign
above). On the device the 16 one-shots sounded the
same, same rhythm — measured, they were: 13 of 16 taps were a single
hit of the same bright FM pluck recipe (centroid 3–7.7 kHz), BOUZOUKI
and TZOURAS spectrally 0.99 identical, levels from RMS 0.031 to
0.120. Now every sound has its own rhythmic pattern (bouzouki
tremolo figure, dum-tek-dum, muted guitar chop off the beat, santuri
roll, one long klarino note, sub drop…), its own register, timbre
and length, and seated levels; no pair measures above 0.88 similar.
A tap plays the pattern, holding repeats it walked up the Hijaz,
throws fire single hits as before, quantization and swing unchanged.
Whether they now sound good is the tester's ear, not a measurement.
Draft preview, not
production; **back up before installing** as always.

## 0.2.26-beta · 14 December 2026 (draft preview)

**CPU pass — the overload distortion the tester heard, addressed.**
The tester later confirmed on his FM-1 with 0.2.26 that the overload
distortion he had heard was gone; that confirmation is the evidence
for this entry, not a general guarantee. On the
device (not the emulator) dense AUTO tracks sat at roughly 75–95% of a
core and crossed 100% with a PERF16 stack or one-shots on top; the old
overload guard only lightened the 303 and 808 tails, too late. Now:
SYNTH 3 runs its filter/FM/vibrato coefficients at control rate and
builds its harmonics from two sines instead of four (host time −45%,
golden audio within 0.11% RMS); PERF16 with nothing held is capture
only, and its amounts/LFOs run at control rate; the mixer is one fused
pass per part and silent Synth 1/2 are not rendered or mixed; the
plucked strings' per-sample divide is cached. The overload guard is
graded with hysteresis: L1 (avg >76%) caps one-shots/SYNTH 3/kompania
voices, L2 (avg >85%) adds the old 303/808 step and caps the PERF16
stack (a count cap in 0.2.26, a cost budget since 0.2.28), L3 (avg
>90%) caps harder (1 one-shot, 1 kompania string, tighter stack);
it lets go only after a calm stretch, so it cannot
flap. The PERF screen now measures honestly: 808 and SYNTH 3 time
themselves on their own core (SYNTH 3 read 0% before), the mixer has
its own MIX stage, the guard shows its level (GUARD L0–L3), and PERF
TEST's WORST CASE is a dense-AUTO-like load (pluck + kompania, SYNTH 3
pad, DJ filters off centre, a six-effect PERF16 stack, held one-shots)
reporting the busiest core. No musical change, no format change;
**back up before installing** as always.

## 0.2.25-beta · 14 December 2026 (draft preview)

**AUTO balance.** The master was not clipping (measured peak ~0.40,
0% clip); individual parts were jumping out and sounding distorted.
AUTO now draws only smooth voices: Synth 1 clean/round basses (never
Acid Bite, Reese Drive, Dark Growl), ethnic techno strings about 70%
of the time with only mild VA/FM otherwise, SYNTH 3 knobs capped
(cutoff ≤82, reso ≤58, env ≤68, mod ≤52), 303 capped (reso ≤68,
accent ≤64, Soft drive almost always, RAT rare and low), kompania
level/density capped. The plucked strings and kompania guitar/baglamas
are revoiced softer and seated lower (softer pick, lower gain/volume,
a little excitation headroom): solo peaks drop from 0.63/0.76 to
0.34/0.36 for kompania guitar/baglamas and from 0.66–0.74 to
0.49–0.55 for the plucked strings. Tempo, root, kit,
groove and form variety are unchanged; the rhythm is unchanged. Harsh
presets remain available by hand. Draft preview, not production;
**back up before installing** as always.

## 0.2.24-beta · 14 December 2026 (draft preview)

**A correction pass.** A fresh audit of the whole project found ten
small faults; all are fixed, each with a test that proves it. No new
features, no format change; **back up before installing** as always.
This is a draft preview build, not a production release.

- **REC LOOP throws no longer double.** A throw played into the
  recording bar sounded twice on its step (the live throw plus the
  loop's copy); now the recording bar hears exactly the throw, and
  the loop repeats it from the next bar.
- **A full REC LOOP keeps its endings.** When the 96-event list filled
  up, a held sound's release could be lost and the hold stuck on
  replay. Space is now reserved for the releases, so a full loop
  always lets go.
- **Undo/redo of a preset sounds like the screen.** Undoing a preset
  change restored the preset's factory pots in the engine while the
  screen kept your tweaks; now the sound and the screen agree after
  undo and after redo.
- **FILL plays once.** A hand-called FILL used to repeat every bar
  until another section was called; now the plain section returns at
  the next bar line.
- **Preview notes let go.** A held preview note (SYNTH 3 preset,
  REBETIKO/KOMPANIA/JAM seed, FREE PLAY/REC keyboard, held step)
  could stick when you changed page or a question opened; it is now
  released on the change.
- **Every pattern is checked on load.** Only pattern 1 was sanitized
  after loading, so a zeibekiko song on another pattern could lose
  its kompania; all 32 patterns are checked now.
- **Restore starts clean.** Restoring a USB backup left JAM/AUTO, a
  latched PERFX effect and the REC LOOP running into the restored
  project; they are cleared now.
- **One-shots land on the rhythm.** A tap used to quantize to the
  *next* 16th, so an on-the-beat press sounded a whole step late;
  now it takes the nearest 16th. Hold repeats and throw hits follow
  the swing instead of drifting a swing offset early on odd steps,
  and the tremolo/shaker retriggers and the ANSWER phrase follow the
  tempo grid instead of fixed milliseconds. The sixteen sounds are
  redesigned: the first eight ethnic (BOUZOUKI, BAGLAMA, TZOURAS,
  TAXIMI, DAOULI, DUM, TEK, ZILIA), the second eight
  techno-rebetiko / Greek (KITHARA, SANTURI, KLARINO, VIOLI, STAB,
  SUBDROP, SEISTRO, ANSWER) — more melodic, more rhythmic, made to
  loop.
- Small guards: Synth 2 resonance clamps at its design maximum,
  mutated notes stay inside 0–127, and the screen reader learned the
  REC LOOP phrases.

## 0.2.23-beta · 14 December 2026 (draft preview)

**The 16 PERFX, measured.** A new host test sweeps sine tones through
the performance effects and checks what each one really does to the
sound; three of them were not doing what their names say, and are
corrected. No new features, no format change; **back up before
installing** as always. This is a draft preview build, not a
production release.

- **BAND really bands.** It used to let the lows through (100 Hz was
  +1.8 dB, louder than dry). Now, at TONE centre, 100 Hz is −4.9 dB,
  the middle (400 Hz) +2.4 dB and 6.4 kHz −12.1 dB — a proper
  band-pass voice.
- **HIGH is gentler.** Its passband was +7 dB over dry; now +4.3 dB,
  so holding HIGH lifts the top without jumping the whole level.
- **LOW and HIGH answer at once.** They used to glide three times over
  (amount, corner sweep and mix stacked), needing 1.4 s (LOW) and
  0.9 s (HIGH) to reach 90% of their cut — they felt dead. Now one
  smooth glide, like every other effect: 90% in 0.43 s / 0.29 s,
  heard immediately, still musical. BAND likewise.
- **DRIVE pushes less.** It added +5 dB RMS; now +3.5 dB — still
  drive, less of a volume jump when you grab it.
- **AUTO now mixes the cast every press.** Generating a track used to
  give near-identical results — same tempo, same root, same presets,
  same kit (measured: 32 ethnic-techno seeds made only 4 distinct drum
  patterns). Now each press draws tempo (techno rebetiko 120–128,
  ethnic techno 124–134 BPM), root/key, SYNTH 3 / Synth 1 / Synth 2
  presets (rebetiko stays on bouzouki/tzouras/baglamas/kithara; ethnic
  techno mixes strings with VA/FM), kompania, 303 settings, 808 kit
  character, groove, densities, swing and section form. Same Hijaz
  ethnic identity, a different track each time (32 seeds now: 8–9
  roots, 8–11 tempos, 30–32 drum patterns).
- Under the hood, a 1,152-byte UI sound buffer moved out of the tight
  main RAM into the pool, giving the firmware more breathing room
  (about 3 KB of main RAM free now).
- Tests: the new sine-sweep response test covers LOW/HIGH/FLANGE/BAND
  at all TONE positions, all 16 effects for level/peak/DC sanity, and
  stacked pairs; the full test suite passes.

## 0.2.22-beta · 14 December 2026 (draft preview)

**REC LOOP fixes from a second audit.** No new sounds, no format
change; **back up before installing** as always. This is a draft
preview build, not a production release.

- **The `1-SHOT REC` page now shows its loop state.** The bottom line
  (`LOOP EMPTY / REC ARMED / RECORDING / LOOP PLAYING / LOOP MUTED`,
  bars and hit count) and the footer instructions (`REC: ARM / PLAY
  THE KEYS / LOOP REPEATS`) were never drawn — the page check looked
  for the `R` of `REC` one letter too far right in the title.
- **A hold shared by you and the loop no longer cuts out.** Holding a
  sound live (say BAGLAMA) while the loop holds the same sound, then
  letting go, used to stop the loop's repeats; the loop letting go
  likewise cut your live hold. Ownership is now counted: the repeats
  continue until both you and the loop have let go, and a second
  press does not restart the hold's evolution. Muting or clearing the
  loop still releases only the loop's holds, never yours.
- **Manuals and site audited against this firmware (docs only, same
  0.2.22-beta package):** current-guide MIDI channels corrected
  (808=11, 303A=2, Synth 1=3, Synth 2=4, SYNTH 3=5), its rebetiko
  rhythm/OCT−/JAM text brought up to the 124 BPM techno-led truth,
  FX/PERFX/one-shot/REC LOOP (96-event FULL) details completed in the
  English and Greek manuals, mirror speed claims made honest, stale
  BREAK text removed from the emulator page, and the site generator
  re-synced with the published pages so the whole site rebuilds from
  source.
- Tests: new scenarios for the shared hold in both directions and for
  a completely full loop (96 events, 4 bars, four sounds held at
  once, overdub past the cap sets FULL and stays at 96); the REC
  LOOP's per-step code is now in the target cost budget.

## 0.2.21-beta · 13 December 2026 (draft)

**Sweet 303, a techno beat that leads, and a REC LOOP for your
one-shot throws.** Three things Jiannis asked for after hearing
0.2.20. **Back up before installing** (as always).

- **The 303 starts sweet.** A new project no longer opens with the
  screaming RAT acid line that fought the bouzouki: resonance and
  envelope sweep are tamed, the accent is a nudge, and a little Soft
  drive warms instead of fizzing (measured on the same Hijaz line:
  spectral centroid 2215 → 1193 Hz). The acid is still in there —
  turn RESO/ENVMOD up and it bites. Saved projects keep their own
  303 settings exactly; nothing about the project format changed.
- **Techno rebetiko: the techno beat leads.** It used to catch the
  rebetiko rhythm (96 BPM, the floor limping through the long
  zeibekiko group). Generating now sets **124 BPM**, the kick is
  four-on-the-floor plus the last group's push, and the Synth 1 bass
  rolls in 16ths — bouzouki, kompania and Hijaz follow the techno
  groove, with the 9/8 grouping riding on top in the accents and the
  melody. Ethnic techno is unchanged.
- **REC LOOP (HOME → 1-SHOT REC).** Record your one-shot taps, holds
  and throws into a 1–4 bar loop that repeats with the sequencer,
  quantized to the 16th grid: set BARS, turn REC to ARM while playing
  (recording starts at the next bar line by itself), play, and the
  loop takes over. PLAY mutes/brings it back in time, CLEAR wipes
  it, REC again overdubs another layer. A hold replays as an evolving
  hold. Session-only: the loop is never saved and is forgotten at
  power-off. The MIXER page moved one SELECT click further right.
- **MIX navigation fixed.** ALGO now cycles through all five parts
  and back to the 808 in both directions, always landing on PARTS
  (it used to stop at both ends, and returning to the 808 dropped you
  on the 808 MIX track page). On the 808 MIX page ALGO chooses the
  drum instrument, cycling the 11 tracks without changing page (the
  black keys 1–11 do the same), and SELECT cycles the MIX pages
  PARTS → 808 MIX → MASTER → PARTS.

## 0.2.20-beta · 13 December 2026 (draft)

**Audit fixes: the effects and one-shots now do what their names say.**
Nothing was replaced and no musical choices were changed; upgrading
keeps your patterns and settings. **Back up before installing** (as
always, and especially from 0.2.18 or older: BREAK is gone since
0.2.19, old projects open with an empty SYNTH 3 lane).

- **PITCH and SHIMMER really rise an octave** (a granular read-head bug
  kept them pinned at the dry pitch). **ECHO is a true dotted-eighth**
  on the send delay and follows the tempo; **DUB** glides with WET and
  SPACE instead of stepping. **SUB DROP follows the MASTER volume**,
  stacked effects pass a soft ceiling instead of clipping harshly, and
  DRIVE/BAND/HIGH got a gentle makeup. Knob 0 means 0 now (WET 0 = no
  effect; one-shot LEVEL 0 = silent).
- **One-shots:** the auxiliary oscillator no longer jumps phase every
  cycle (that DC/buzz under DRONE and friends is gone), and stealing a
  voice fades the old hit out instead of clicking. SYNTH 3 retriggers
  fade too; its RESO knob now scales each preset's own resonance, and
  DUB PAD / ETHNIC BASS / TECHNO BASS peaks are trimmed.
- **HOME MIXER DJ filter** sweeps at the same speed on every channel,
  left and right together. **Ethnic techno BUILD/DROP** densities were
  swapped; BUILD now builds and DROP drops.
- **Firmware safety:** damaged motion lanes, song and generator fields
  are sanitised on load; sound/settings are clamped centrally; a save
  that does not fit now really writes nothing; Synth 2 VA/FM preset
  changes sync the knobs you see and save; leaving PERFX or a one-shot
  page stops held effects/repeats; SONG BAR page 1 shows SYNTH 1 (it
  repeated 808); probability-skipped notes no longer go out over MIDI.
- Site/manuals: backup + BREAK warning on the home page and installer,
  BREAK remnants removed from texts and credits, broken anchors fixed,
  licence names corrected, manuals updated in English and Greek.

## 0.2.19-beta · 13 December 2026 (draft)

**SYNTH 3 replaces BREAK, HOME gets a MIXER, and AUTO rebetiko is now
TECHNO REBETIKO.** Asked for and approved by Jiannis: the fifth part is
no longer a breakbeat player.

- **SYNTH 3:** preset synthesizer (no samples), 7 presets on white keys
  1–7 of its SYNTH page — ETHNIC LEAD, DUB PAD, TECHNO STAB, SWEET
  LINE, PLUCK, ETHNIC BASS, TECHNO BASS. Knobs CUTOFF/RESO/ENV/MOD,
  remembered per preset. Full 64-step lane, TB-3PO generator (Hijaz),
  keyboard/recording/p-locks like the other melodic parts.
- **HOME MIXER:** HOME now has PERFORM → 1-SHOT → MIXER. Black keys 1–5
  pick the channel, the same key again mutes it; knobs LEVEL / FILTER
  (DJ low/high-pass, centre off) / REV / DLY. MIX PARTS works the same
  (PAN moved into its SEL list).
- **TECHNO REBETIKO:** generating rebetiko (REBETIKO OCT+, the 8th white key on the JAM page)
  no longer makes plain rebetiko — bouzouki, kompania and melody play
  over a techno groove inside the zeibekiko 9/8: kick on the group
  starts, snare/clap backbeat, hats on every 16th, rolling Synth 1
  bass, a sparse Hijaz 303A offbeat line and SYNTH 3 chord stabs.
  Ethnic techno (the 7th white key) generates as before, now with a SYNTH 3
  TECHNO STAB lead line too.
- **What is lost:** the BREAK part, its loops/slices/groove/retrig and
  generator settings, and any loops uploaded into the sample slots —
  they stay in the flash unused, but nothing plays them, and the upload
  page/tool no longer writes them. **Back up before installing.** Old
  projects and `.x0b` backups open with everything else kept and an
  empty SYNTH 3 lane where BREAK was; saving converts the project.
  Undo history is a little shorter (the pool now holds the bigger
  patterns).
- With BREAK gone, the BB Gen / schwung-breakbeat code and its
  attribution question are gone too. Firmware image shrank by ~115 KB;
  more RAM and pool free than before.

## 0.2.18-beta · 13 December 2026 (draft)

JAM fixes from playing it: **OCT+ regenerates the current kind** — on an
ethnic techno track it makes a new ethnic techno track (it used to make
a rebetiko song), on a rebetiko song a new rebetiko song; OCT- makes a
variation of the current kind. Clearing still asks first, as before.
And the JAM white keys moved: **the 6th FILL, the 7th TECHNO, the 8th REBETIKO** (the 5th AUTO
unchanged), so FILL is no longer last.

## 0.2.17-beta · 13 December 2026 (draft)

Three things, all asked for: the **new effects layout**, **live jam
sections with AUTO full tracks** (rebetiko and techno), and a **smoother
screen mirror**.

- **PERFX, new layout:** 1 ECHO, 2 SPRING, 3 PHASER, 4 CHORUS, 5 LOW,
  6 HIGH, 7 FLANGE, 8 BAND, 9 SHIMMER, 10 DRIVE, 11 CRUSH, 12 DUB,
  13 TREMOLO, 14 PAN, 15 PITCH, 16 SUB DROP. REPEAT/WASH/FREEZE/
  REVERSE/TAPE/RISER/STAIRS/GATE are gone. LOW/HIGH/FLANGE/BAND/DUB keep
  their smooth 0.2.16 moves; every new effect glides in and out
  musically. Hold = on, release = off, double-tap = latch, stackable,
  knobs WET/TONE/DEPTH/SPACE live.
- **JAM page** (ARP past KOMPANIA): the 1st to 4th white keys call INTRO/THEME/ANSWER/
  ENDING live at the next bar line while the loop runs, 8 = fill. The
  theme (melody steps 19-36) and answer (37-54) are stored and editable.
- **AUTO** (the 5th white key): the arrangement evolves by itself with fills —
  intro/theme/answer/ending for rebetiko. the 7th white key = a whole rebetiko
  track in one press; the 6th white key = a whole ethnic techno track (Hijaz over a techno groove) (INTRO/BUILD/DROP/
  BREAK, 128 BPM). A hand section call, the 5th white key again, or STOP takes
  over at once. Nothing is cleared without asking first.
- **Mirror:** screen pieces aligned to whole USB packets (the old pieces
  could never keep up with a once-a-millisecond host, so PLAY froze),
  smaller/later repair while playing, a piece sent right after each
  frame, richer `__mirrorStats` diagnostics.

## 0.2.16-beta · 13 December 2026 (draft)

The performance effects learned to move musically: **LOW, HIGH, FLANGE,
BAND and DUB sweep smoothly** in and out instead of stepping, with the
knobs live while held. (This entry was missing from the changelog and
was merged back in during the 0.2.20 audit; the layout itself was
replaced by 0.2.17, keeping these smooth moves.)

## 0.2.15-beta · 13 December 2026 (draft)

The performance effects, redesigned: **16 effects on one page**,
replacing PERFX and PERFX2. Upgrading keeps your patterns and settings;
the old effects (ECHO, FILTER, BREAK, HALF, GATE, FILL, REPEAT, ROLL,
TRANCE) are gone, replaced by these.

- **Where:** press FX three times — REVERB, DELAY, PERFX. The sixteen
  white keys are the effects, in four rows shown on screen; the black
  keys still play one-shot drums. The one-shot sounds (0.2.14) are
  unchanged everywhere else.
- **REPEAT (the 1st to 4th white keys):** REP1/4, REP1/4T, REP1/8, REP1/8T — the last
  quarter / triplet / eighth loops while held, starting exactly on the
  next 16th-note grid line.
- **FILTER (5-8):** LOW (deep, about 250 Hz), HIGH, FLANGE, BAND
  (telephone).
- **SPACE (9-12):** WASH (a smeared cloud over the dry sound), FREEZE
  (the delay sustains), REVERSE, DUB (the old ECHO throw, stronger).
- **MOTION (13-16):** TAPE stop, RISER (stronger), STAIRS (pitch steps
  on the grid), GATE (hard chop, kick and bass left clean).
- **Playing:** hold = on, 100% wet; release = back at once. Double-tap
  a white key to latch its effect on, tap once more for off. Effects
  stack. Knobs WET / TONE / DEPTH / SPACE are live on the page.
  REPEAT/REVERSE/STAIRS/TAPE are mono while held.
- Manuals updated in English and Greek.

## 0.2.14-beta · 13 December 2026 (draft)

One-shot performance sounds, everywhere the keys are free. Nothing was
replaced, and upgrading keeps your patterns and settings.

- **Sixteen synthesized sounds, no samples:** TAXIMI, BAGLAMA, RIP,
  TZOURAS, DAOULI, DUM, TEK, SEISTRO, ZILIA, BELL, DRONE, KLAKETA,
  SPOON, STAB, ANSWER and FINALE — Hijaz / rebetiko-techno character,
  tuned to the song's root.
- **Where:** the white keys of HOME's new second page `1-SHOT` (turn
  SELECT one click right from `PERFORM`), every MIX page, and FX
  `REVERB`/`DELAY`. `PERFORM` keeps its patterns and mutes, PERFX and
  PERFX2 are unchanged, and the step/note pages choose exactly as
  before.
- **Playing:** a tap lands on the next 16th while the sequencer plays
  (at once while stopped); holding repeats evolving — pitch walking
  the Hijaz scale, breathing strength, drifting stereo. Black keys
  1–8 throw the last sound: TRIPLET, CLIMB, FALL, RISER, DOWN, LONG,
  ZEIBEK and STUTTER.
- The `1-SHOT` knobs (LEVEL, ROOT, REV, DLY) are performance settings,
  not saved. REC does not record one-shots yet.
- Manuals updated in English and Greek.

## 0.2.13-beta · 11 December 2026

New performance effects and a mirror that adapts to your computer.
Nothing was replaced, and upgrading keeps your patterns and settings.

- **PERFX2 (press FX four times):** four new momentary effects on white
  keys 1–4, over the whole system, black keys still one-shot drums, and
  all eight PERFX effects unchanged. **ROLL** loops the last 16th note
  (beat-repeat) while held. **TAPE** is a tape stop: the sound winds
  down while held and spins back up when you let go. **TRANCE** is a
  trance gate chopping on the 16th-note grid. **RISER** grows a rising
  sweep while held and decays on release.
- **ECHO / FREEZE / FILTER, fixed properly:** ECHO is now a dub throw
  (the melodic parts into a loud, decaying delay), FREEZE cuts the
  delay input and sustains what the loop holds instead of just adding
  feedback, and FILTER is a resonant DJ drop to about 900 Hz, swept,
  not a muffle.
- **Returns on the main knobs:** the reverb and delay returns
  (`RvLvl`, `DlLvl`) are on the REVERB page's knobs, `DlLvl` also on
  DELAY. A new project's 303A delay send starts at 48 instead of 80
  (less wet); your saved projects keep their own values.
- **Mirror that adapts:** on a real computer the screen mirror could
  still stutter when the computer or cable could not take the data as
  fast as it was sent. The FM-1 now notices, sends smaller pieces less
  often, and skips stale picture parts instead of queueing them, so
  the picture follows the screen now without seconds of lag — and it
  speeds back up by itself when the computer keeps up. Button presses
  and knob turns still show at once; fast meters move calmer on
  purpose.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.13-beta.fwsc` with the file below.

## 0.2.12-beta · 11 December 2026

The screen mirror is much faster, in playback and in the menus. Nothing
was replaced, and upgrading keeps your patterns and settings.

- **No more freezing picture:** in 0.2.11-beta the mirroring page could
  freeze and crawl, worst of all while the sequencer was playing. The
  FM-1 now sends only the parts of the screen that actually changed —
  a knob value, the playhead, a meter — instead of resending large
  areas, and button presses and knob turns jump the queue ahead of
  background refreshes. The page redraws only the changed parts too.
- **What you should feel:** a press or a knob turn shows almost at
  once, even during playback; changing page fills in quickly; the
  playhead follows smoothly without seconds-long freezes. It is still
  a mirror over USB-MIDI, not video, so very fast meters are calmer
  than on the real screen — that is deliberate, so your presses stay
  instant.
- Install 0.2.12-beta for the full speed-up (backup first, as always);
  the faster page alone already helps a little with older firmware.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.12-beta.fwsc` with the file below.

## 0.2.11-beta · 11 December 2026

Screen mirroring fix: the picture now appears. Nothing was replaced, and
upgrading keeps your patterns and settings.

- **The mirroring page showed a black picture in 0.2.10-beta:** it connected
  and said HELLO, but decoded the screen data wrongly, so every picture
  chunk was thrown away and the canvas stayed black. The page now decodes
  the stream the way the FM-1 sends it, and the screen appears large on
  your computer as intended. This page fix alone would give you the picture
  with the 0.2.10-beta firmware already installed — no reinstall needed for
  the picture itself.
- **The firmware is fixed too:** a rare screen-data boundary could make the
  page reset its colours mid-picture; 0.2.11-beta sends that boundary
  cleanly, so the picture cannot be spoiled that way. Install it when
  convenient, with a backup first as always.
- A regression test now feeds the real page parser with firmware-encoded
  chunks and checks the decoded screen pixel for pixel, so this cannot
  silently come back.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.11-beta.fwsc` with the file below.

## 0.2.10-beta · 11 December 2026

Your FM-1 screen on your computer. Nothing was replaced, and upgrading
keeps your patterns and settings.

- **Screen mirroring:** open the new [mirroring page](../mirror/) in
  Chrome, Edge or Opera, connect the FM-1 by USB, press **Connect**, and
  the FM-1 screen itself appears large on your computer, exactly as it is,
  while you work the physical buttons and knobs. A button press or knob
  turn shows almost at once; changing page fills in over about half a
  second; the playhead follows smoothly, if not as fluidly as video.
- It sits beside the screen reader on the home page, under "Your FM-1
  screen on your computer": see the screen big, or hear it spoken. The
  manuals cover both side by side.
- Nothing is sent while the mirroring page is closed, so a DAW on the
  same port sees nothing extra. Mirroring starts and stops by itself with
  the page.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.10-beta.fwsc` with the file below.

## 0.2.9-beta · 11 December 2026

Clean, strong bass and a clearer kompania. Nothing was replaced, and upgrading
keeps your patterns and settings.

- **Three clean Synth 1 basses:** presets 9–11 are **Clean Sub**, **Dub
  Round** and **Analog Punch**, synthesized with no samples. The original
  eight FM bass presets are still there.
- **Analog Punch is the fresh-project default:** firm attack, clear presence
  and a strong mixer level, with Synth 1 reverb and delay sends at 0 so the
  bass stays clean and dry beside the drums. A saved project keeps its own
  Synth 1 preset, level and sends; choose Analog Punch once to use it there.
- **The kompania sits clearer in the mix:** the kithara is brighter and the
  accompaniment level is easier to hear under the bouzouki.
- **The KOMPANIA page says whether accompaniment will play:** its bottom line
  shows `KOMPANIA ON`, `KOMPANIA READY: PLAY`, or `KOMPANIA OFF` with the
  reason (`LEVEL 0`, `SYN2 MUTED`, `NOT REBETIKO`, `OTHER PATTERN`). The
  preview chop still sounds when you turn a knob.
- Generating or continuing a rebetiko song brings the 808, 303A, Synth 1 and
  Synth 2 to the song's pattern, so melody, bass and kompania cannot be left
  behind on another pattern.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.9-beta.fwsc` with the file below.

## 0.2.8-beta · 11 December 2026

Kompania knob fixes, so the accompaniment page answers clearly. Nothing was
replaced, and upgrading keeps your patterns and settings.

- **The KOMPANIA knobs now speak up:** turning Komp Lev, Instrument or
  Komp Damp plays one preview chop at once with the new setting, even while
  the sequencer is stopped. Level, density and damping have stronger,
  clearer ranges with no dead zones.
- **Baglamas now stands apart from Kithara:** one octave higher, much
  brighter, with a very short chop, while Kithara stays warm and deep. The
  screen shows clearly which instrument is selected.
- The kompania now plays in a rebetiko song whatever engine the Synth 2 lead
  is using — it no longer stays silent when the lead is not PLUCK. Older
  saved rebetiko songs are recognised more reliably too.
- Manuals updated in English and Greek, with PDFs.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.8-beta.fwsc` with the file below.

## 0.2.7-beta · 11 December 2026

The rebetiko song gets a kompania. Nothing was replaced, and upgrading keeps
your patterns and settings.

- **KOMPANIA accompaniment:** a second synthesized voice — no samples — plays
  short chord chops under the bouzouki in the zeibekiko 9/8 rhythm, following
  the song's Hijaz harmony and melody live. Choose warm Kithara or bright
  Baglamas on the new KOMPANIA page next to REBETIKO (press ARP once more),
  with Komp Lev (0 is off), Komp Ins, Chop Dens and Komp Damp knobs.
- The kompania plays only in a rebetiko song while Synth 2 is PLUCK; outside
  rebetiko it is silent. Older saved rebetiko songs gain the accompaniment when
  they load, without regenerating them, and its settings are saved with the
  project.
- **Synth 1 bass follows the harmony** in a rebetiko song: the root of each
  group, with the fifth at the tail and push. OCT- re-tunes the bass to the
  new harmony while keeping its rhythm. Outside rebetiko, Synth 1 is unchanged.
- Manuals updated in English and Greek, with PDFs. The screen reader words now
  include KOMPANIA, Komp and Chop Dens.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.7-beta.fwsc` with the file below.

## 0.2.6-beta · 11 December 2026

Screen reader fix for the real FM-1, plus corrected manuals. No new music, no new
features, nothing replaced, and upgrading keeps your patterns and settings.

- The FM-1 now points the external FM-1 Screen Reader page at the words file on
  this site. Before, it pointed at an old upstream address that no longer exists,
  so the reader could not load Camel Groove's words.
- The words file now knows the Camel Groove words: REBETIKO, ZEIBEKKIKO, HIJ
  (Hijaz), PLUCK, PERFX, Bouzouki, Tzouras, Baglamas and Kithara, among others,
  so they are spoken properly instead of as raw screen text.
- The manuals now have a screen reader section (real FM-1 with the FM-1 Screen
  Reader page in Chrome, Edge or Opera; Connect and MIDI permission), and were
  corrected against the recent releases: CYAN is the default theme and the 808
  accent follows the theme, a saved theme is kept after upgrading, damaged
  settings no longer wipe your patterns, and the REBETIKO/PLUCK descriptions
  match the instrument (including the MUTATE knob and the zeibekiko drum steps).
- The emulator is unchanged: "Your own screen reader" works as before, and
  "This page's voice" is still not included — the emulator does not speak by
  itself.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.6-beta.fwsc` with the file below.

## 0.2.5-beta · 11 December 2026

New default screen colour: Camel Groove now starts in **cyan**, matching the blue transparent
case, instead of the amber it inherited from X0X. The boot logo is cyan too. Nothing else
changed — no new music, no new features, nothing replaced — and upgrading keeps your patterns
and settings.

- Default THEME is now CYAN for a new project, a factory reset and a first visit to the
  emulator. All five themes (GREEN, AMBER, CYAN, RED, MONO) are still there under
  GLOBAL → THEME.
- Your saved theme is kept: if your FM-1 (or your browser's saved emulator project) already
  has a theme saved, it stays as it is after upgrading — switch it once under
  GLOBAL → THEME → CYAN and it will be remembered.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.5-beta.fwsc` with the file below.

## 0.2.4-beta · 11 December 2026

Bug-fix release: no new music, no new features, nothing replaced, and upgrading from any
earlier beta keeps your patterns and settings.

- Damaged saved settings no longer wipe the project: if the settings stored on the FM-1 are
  broken, the instrument now falls back to its default settings and your 32 patterns stay
  exactly as saved. Only a project that itself cannot be read still resets everything.
- On the REBETIKO page, OCT+ now asks first before it clears a 303A line: the screen shows
  "NEW REBETIKO SONG? CLEARS THE 303A LINE" — SEL says yes and generates the song, HOME says
  no and nothing is lost. If the 303A line is empty, OCT+ still generates a song at once, with
  no question. OCT- (continue the song) never asks and never touches the 303A line.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.4-beta.fwsc` with the file below.

## 0.2.3-beta · 11 December 2026

Bug-fix release: no new music, no new features, nothing replaced, and upgrading from any
earlier beta keeps your patterns and settings. **Do not install 0.2.2-beta:** its USB product
name is cut off ("Camel Groove FM-"), so installers cannot find the FM-1 reliably. 0.2.3-beta
fixes that. If you already run 0.2.2-beta, install 0.2.3-beta to get the correct USB name; the
music is unchanged.

- USB product name: over USB the FM-1 now shows up in full as "Camel Groove FM-1" (was cut off
  at "Camel Groove FM-").
- Rebetiko scales: the scale on screen is now the scale that plays — MIN really plays natural
  minor and MAJ really plays major (Hijaz, the first song's scale, is unchanged).
- Rebetiko DENS knob now works (it was ignored; the density was fixed).
- Synth 2 PLUCK tweaks are no longer lost when a project loads, and changing the engine to
  PLUCK by hand now keeps the saved pots in sync.
- Performance effects (PERFX) no longer stick when you leave the page with a key held, and
  FILL no longer sticks when the sequencer is stopped. The first step after stop/start no
  longer replays an old drum step.
- Mixer levels, tempo and accent from a stored project are now clamped to their valid ranges,
  and stored patterns are checked as they load.
- Small robustness fixes: plucked-string notes stay in range, the delay resyncs at exactly
  20 BPM, and the break outline no longer races the break player.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.3-beta.fwsc` with the file below.

## 0.2.2-beta · 11 December 2026

Small release: the FM-1 now identifies itself as Camel Groove over USB, the homepage carries
the JC monogram, and the licence notices name the JieLi SDK copyright holder. The program is
unchanged apart from the USB product name; nothing was replaced, and upgrading from 0.2.1-beta
keeps your patterns and settings. 0.2.1-beta was installed on a real FM-1 and works.

- USB product name: over USB the FM-1 now shows up as "Camel Groove FM-1" (was "X0X FM-1").
  The web installer and the command-line installer find it the same way as before.
- Homepage: the JC monogram is now the brand mark on the homepage.
- Licence notices: the JieLi AC79 SDK attribution is complete — copyright holder Zhuhai Jieli
  Technology Co., Ltd. and the pinned SDK version are now named on the licences page.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.2-beta.fwsc` with the file below.

## 0.2.1-beta · 10 December 2026

CAMEL GROOVE: the project is renamed, with its own boot logo. The program is unchanged apart from
the rename and the fixes below; nothing was replaced, and upgrading from 0.2-beta keeps your
patterns and settings.

- Renamed: CAMEL-XOX is now **CAMEL GROOVE** — on the site, in the manuals, in the emulator and on
  the FM-1 itself (boot logo and ABOUT screen). The site address stayed camel-x0x.netlify.app at the time; since 18 December 2026 it is camel-groove.netlify.app, and the old address redirects there.
- Own boot logo: the FM-1 now shows the user's JC monogram at startup, with CAMEL GROOVE
  underneath. The boot screen exists only on the device; the emulator starts straight into the
  groovebox.
- Manuals updated for 0.2-beta: REBETIKO, PLUCK string instruments and PERFX, in English and
  Greek, with matching PDF downloads.
- Mobile visualizer fixed: the waveform no longer drifts onto the keys in landscape fullscreen,
  and it no longer stutters on rotation. New Fullscreen button on the emulator page.
- Licence clean-up: outdated licence documents removed from the site, fm1-reader credited for the
  emulator's words file, and the emulator no longer offers a built-in voice whose files are not
  in the bundle.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
camel-groove-0.2.1-beta.fwsc` with the file below.

## 0.2-beta · 10 December 2026

The rebetiko release, tested on a real FM-1. The program is unchanged apart from the one addition
below; nothing was replaced.

- REBETIKO page (V_GEN → REBETIKO): zeibekiko in 9/8 with Hijaz. OCT+ writes a new song, OCT−
  continues it, and one or two notes on the keys seed the generator, which continues from your
  input.
- Four synthesized string instruments on Synth 2 (ENGINE → PLUCK): bouzouki, tzouras, baglamas and
  guitar. No samples; every sound is synthesized.
- PERFX page (V_FX, FX×3): eight performance effects on the white keys (echo, freeze, filter,
  break, half-time, gate, fill, repeat) plus one-shot drums on the black keys, working across the
  whole groovebox.
- The bouzouki sound is reworked: warmer body, softer pick, longer sustain.

Install: [web installer](../install/) (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py
x0x-0.2-beta.fwsc` with the file below.

## CAMEL GROOVE development snapshot · 18 November 2026

The CAMEL GROOVE instrument layout is now 808, 303 A, Synth 1, Synth 2 and BREAK. The former live 909 part has been removed. Synth 1 is a dedicated compact-FM bass synthesizer with eight factory patches: Deep Round, Pure Sub, Acid Bite, Rubber FM, Reese Drive, Pluck Bass, Dark Growl and Long Sub. Synth 2 remains an independent VA/FM synthesizer.

Sound revision 9 migrates the incompatible Synth 1 sound block in older supported saves while retaining the other parts' sound settings. Host checks cover the bass preset bank, preset save/reload, migration and MIDI CC integration. This is a development snapshot, not a published device release: target firmware build, resource validation and FM-1 hardware testing are still required.

## 1.2.0 · 1 November 2026

- Tap tempo. Hold HOME and tap SEQ in time, from any screen, playing or stopped. From the third tap
  in a row it sets the tempo and follows the last four taps; playing, each tap also puts the beat on
  your tap. One or two stray taps change nothing. Thanks @TomPeak.
- MIDI CC in and out. A controller turns X0X's knobs: each part on its own channel, the mixer, the
  effects and the master on MIX MIDI CH (1). The map is fixed and matches CTL-1's, so CTL-1 plays
  X0X as it comes. GLO > CC OUT sends the knobs you turn (KNOBS), or also what knob motion and p-locks
  play (ALL), never at the cost of a note. Section 16 of the manual has the map.
- A new reverb, ROOM: smoother and wider, with less fizz on low tails such as a tom's. It replaces the
  old one; your DECAY and TONE settings carry over. Thanks @luchak.
- PING WIDTH (FX, in SEL's list) sets how far apart ping-pong's echoes sit: 0 is off, 127 hard left
  and right, and between, closer together. A new project starts at 20. It replaces the PING-PONG
  switch. Thanks @luchak.
- Turning SWING while playing no longer pushes parts off the beat, and a random or reverse 303 with
  swing stays on its grid. Thanks @luchak.
- A BD's pan motion in a project from before 9 October now stays on the pan when it loads, instead of
  moving to the reverb send. Thanks @luchak.
- The 303, 909 and 808 use less of the processor for exactly the same sound, after Optimist's
  speed-ups (henri): the busiest test pattern's peak went from 102% to 99%.
- The installer takes M-VAVE's stock firmware V16 as well as V15.
- The emulator and the site's pages work with a screen reader and the keyboard.
- Releases are now built and signed on GitHub, so the Firmware Hub can check where a package came
  from. Thanks @keremimo.

## 1.1.0 · 15 October 2026

- X0X works with a screen reader. Plug the FM-1 into a computer and open the
  [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) in Chrome or Edge. It reads out
  what the screen shows: each page and its knobs, a knob's value as you turn it, list rows with their
  place, help cards, questions, steps you put on or off, play and stop, and every message, in words
  ("bass drum tune 37"). It can speak with its own voice or pass the words to your own screen reader
  (VoiceOver, NVDA, JAWS). The FM-1 stays silent until the page connects, so a DAW never sees it.

## 1.0.9 · 15 October 2026

- A new [backup page](../backup/) saves your project to a file and puts it back, so you can keep several
  projects or try another firmware and come back. The FM-1 asks before a restore replaces anything.
  Break loops aren't included; load them again from their WAVs.
- The break has a filter. Press EDIT on the break and turn SELECT to SOUND. Turn FILTER left for a
  low-pass and right for a high-pass; the middle is off. A high-pass leaves a loop's hats under your own
  kick and snare.
- X0X runs the processor at 1.38 / 1.60V, the voltages M-VAVE's own firmware uses. Some FM-1s crashed
  with both cores at the lower voltages custom firmware inherited. GLO > PERFORMANCE shows them.
- After a crash, GLO > PERFORMANCE keeps its numbers in red until you switch off, so you can photograph
  them.
- A save cut off by switching off loads the save before it, instead of an empty project.

## 1.0.8 · 14 October 2026

- Hold ENV and turn a knob to put it back to its default.
- In safe mode, hold OCT- and OCT+ for 5 seconds to reach the update mode.
- GLO > 2ND CORE says AT THE NEXT POWER-ON when you change it.

## 1.0.7 · 14 October 2026

- GLO > 2ND CORE turns the second core on or off from the next start. It's on by default. If X0X
  crashes with both cores running, it turns the second core off by itself and carries on with one. After
  a crash while starting, it starts on one core, once.
- X0X raises one of the processor's supplies from 1.40V to 1.50V when it starts. At 1.40V, some FM-1s
  misread their memory when both cores are busy, and crash.
- Thanks to the testers who measured their FM-1s, and to Jangada and Melodee for theirs.

## 1.0.6 · 11 October 2026

- The 303s have free play. Press SEQ, turn SELECT to the KEYS page and set FREE PLAY to ON. The keys
  play the 303 on every 303 screen without writing anything, so you can try lines and shape the sound
  first; REC still records.
- The song plays from the SONG screen. Press PLAY there and the song plays from the selected bar, and
  keeps playing wherever you go. PLAY anywhere else plays the patterns. The MODE setting is gone.
- Set GLO > USB AUDIO to FULL to keep USB audio at full level whatever the MASTER knob says, so you can
  record over the cable with the speaker turned down. FOLLOWS KNOB is the default and works as before.
- GLO is in sections: MIDI, AUDIO, KEYS AND SCREEN, PROJECT, SYSTEM.

## 1.0.5 · 10 October 2026

- X0X checks the second processor core more sharply. On an FM-1 whose second core misreads, it now also
  catches the one misread 1.0.4 could miss, and carries on with one core. Nothing changes on an FM-1
  whose cores both work.

## 1.0.4 · 10 October 2026

- On FM-1s whose second processor core doesn't work reliably, X0X notices and carries on with one core,
  instead of clicking or stopping in the middle of an update. GLO > PERFORMANCE says 2 CORES, or
  1 CORE: BAD READS on such a unit. Thanks to Jangada's maintainer for the measurements and the fixes.
- A crash on the second core no longer freezes the FM-1.

## 1.0.3 · 10 October 2026

- GLO > BATTERY shows the battery's charge: FULL, 2/3, 1/3 or EMPTY, or USB POWER while a computer powers
  the FM-1.

## 1.0.2 · 10 October 2026

- Probability cycles count from the first pass again when the 909 changes pattern, as the other parts
  already did. Switch patterns and a 1:4 step plays on the new pattern's first bar.

## 1.0.1 · 10 October 2026

- A step's probability can be a cycle. Hold a step and turn SELECT down past 5% for 1:2, 2:2, 1:3 … 8:8.
  A step at 1:4 plays on the first of every four passes of its pattern, 2:4 on the second.

![The 909 grid with OH selected; the top line says STEP 15: 1:4. The OH P-LOCK STEP 15 knobs: DECAY 97, TUNE 64.](img/new/1.0.1-cycle.png "STEP 15: 1:4, the open hat on the first of every four passes")

## 1.0 · 10 October 2026

### Highlights
- X0X uses both of the FM-1's processor cores, so there are no dropouts, even on the most complex patterns. The busiest test pattern went from about 115% to 68% load. Thanks @keremimo (Melodee)
- Navigation is simpler. HOME is for the pattern and song, SEQ for the selected part's steps, EDIT for its sound. Press a button again, or turn SELECT, for the next page.
- Screens are clearer. Each knob row says whose knobs they are, a hint line shows what the keys do, holding any button explains it, and labels are clearer throughout.
- Each part has up to 64 steps, and there are 32 patterns.
- A step can have p-locks and a probability. On EDIT, hold a step and turn a knob for a p-lock. Hold a step and turn SELECT for its probability.
- The drums have a mixer with per-track mutes, sends and hit meters.
- A new break tool loads and manages your own loops from the browser (BR1, BR2…). (Removed in 0.2.19 with the BREAK part.)

![HOME: a line of steps for each part, 909, 808, 303A, 303B and BRK, and a row of pattern slots. PERFORM: TEMPO 125 bpm, SWING 50%, FILTER OFF, PUMP 4.0 dB.](img/new/1.0-home.png "HOME: a line per part in every pattern with notes")
![303A on SEQ: the notes on the piano roll, one long note where two are tied. The P1 SEQUENCE knobs: LENGTH 16 st, RATE 1/16, DIRECTION FWD, TRANSP 0 st.](img/new/1.0-303-steps.png "The 303's steps on SEQ, two ties as one long note")
![The 909 with BD's step 5 held: BD P-LOCK STEP 5 (1/2), TUNE 54 marked as locked, ATTACK 13, DECAY 80, P.DPTH 0.](img/new/1.0-plock.png "A p-lock: the kick's own TUNE on step 5")
![The 909 grid with OH selected; the top line says STEP 3: 50%. The OH P-LOCK STEP 3 knobs: DECAY 97, TUNE 64.](img/new/1.0-probability.png "Probability: STEP 3 at 50%")
![MIX: 909: a meter and a fader for each track, BD to RD, OH selected. The 909 MIX: OH knobs: LEVEL 60, PAN C, REV 0, DLY 0.](img/new/1.0-drum-mixer.png "The 909 mixer, its meters lit by a hit")
![The MIX screen: the output's waveform pumping, COMP -12dB, PUMP 4.0dB, AUDIO LOAD 3%. The MASTER knobs: DRIVE 41, COMP 75%, PUMP 4.0 dB, FILTER OFF.](img/new/1.0-master.png "MASTER: the output level, the pump at work")
![The SONG screen: bar 1 plays P1 on every part, with x4 beside it; bar 2 P2, bar 3 P5, bar 4 END. The REPEAT knob reads x4.](img/new/1.0-song-repeat.png "The song, bar 1 played four times")

### Sequencing
- 303 note entry is new. REC turns the keys into a keyboard, and ties show as one long note. Hold a step and press OCT to move it an octave.
- Hold SAVE and press a white key to copy and paste a whole pattern.
- Song bars can repeat, ×1 to ×8.
- A break step can have its own slice. Hold the step and press black keys 1–8.
- The break's COMPLEXITY now eases ROLL and FILL in gently.

### Sound and mix
- Both kicks have reverb and delay sends.
- The 909 snare has DECAY.
- The master has one-knob COMP and FILTER, and the MASTER page shows the output level.
- The factory reverb is calmer.
- OUTPUT LOUD is for quiet headphones.
- The 808's hats always choke like the 909's. The CHOKE setting is gone.

### MIDI
- Each part has a MIDI channel, in and out, or OFF.
- The tempo readout is steady when following an external clock.

### Feel and fixes
- Knobs no longer miss or double clicks, and small turns are exact.
- Key lights have two brightness levels. A chosen key is bright, an available one dim.
- Saving waits until you stop, so the audio never cuts out.
- B CHANCE works without PHRASE.
- CLEAR PATTERN no longer leaves a bar showing on HOME.
- The keys no longer trigger steps or slices on the MASTER and FX screens.

Projects saved with 0.10 load as they were.

## Earlier versions

<details><summary>0.10.3-beta · 8 October 2026</summary>

- PLAY is green. It uses its green light, and turns red only while recording (REC on). Its glow is green too.

</details>

<details><summary>0.10.2-beta · 8 October 2026</summary>

- The buttons can be read in the dark. The buttons that aren't lit now glow dimly, so their labels can be read on the black FM-1. The KEY LIGHTS setting is now LIGHTS. ON shows the key lights and the glow, KEYS shows the key lights only, and OFF neither. ON is the default, and a saved "on" becomes ON.
- The performance page also reports how deep the interrupts' stack has gone.

</details>

<details><summary>0.10.1-beta · 6 October 2026</summary>

- Turning volume, pan or the sends quickly no longer zippers. Part volume, pan and sends, the master volume and every drum voice's pan now glide over about 10 ms instead of jumping.

</details>

<details><summary>0.10-beta · 6 October 2026</summary>

- This fixes the brightness freeze. Setting BRIGHTNESS low could freeze the FM-1, and it then stayed stuck at the boot screen (dim, no input) even after reinstalling. The setting is gone, a saved value is ignored, and the screen is always at full brightness. If your FM-1 is stuck, install 0.10-beta from the web installer.
- X0X is stereo. Every part has a PAN on its SENDS page or on MIX > PANS, and so does every 909 voice and 808 track (the last setting on its page). With everything centred it sounds exactly as before.
- The reverb is stereo, and the delay can ping-pong. The ping-pong delay is PING on the FX TAPE page; delay times over one second stay centred.
- TRS MIDI IN takes notes, clock and transport from the TRS jack, the same as over USB.

</details>

<details><summary>0.9-beta · 5 October 2026</summary>

- Over USB, the FM-1 shows up on a computer as a 44.1 kHz audio input ("X0X FM-1"), with no driver. It is resampled to the computer's USB clock, so live monitoring (an AU host, a DAW) doesn't drift or drop out.
- USB MIDI clock and transport are fixed. Clock, Start, Stop and Continue sent over USB were ignored; X0X now follows a DAW's clock and transport.
- Busy patterns drop out less. Audio renders in 11.6 ms blocks, so a heavy step no longer overruns. This adds 5.8 ms of latency.
- 808 voices stop once their tail is 60 dB under the hit, saving CPU without changing what you hear.
- On the 303, holding a step no longer toggles it; only a tap does. Holding or editing a step follows KEY SOUND like the drum keys, so it's silent while the pattern plays.
- On TB-3PO, the GENERATE and SCALE knobs no longer rewrite the line. They set up the next OCT+ (new line) or OCT- (mutate). The screen marks changed settings with a star.

</details>

<details><summary>0.8-beta · 5 October 2026</summary>

- Fast knob turns count. A quick flick no longer gets lost, because the encoder decoder keeps up with skipped states.
- X0X has an overload guard. When the FM-1 nears its CPU limit, the 303s drop oversampling and the 808's tails end sooner instead of dropping out. GUARD shows next to the audio load, and the performance page counts how often it engaged.
- The screen tears less. The display runs at 60 MHz, the main area sends only what changed, and both halves change together. Some tearing remains, because the FM-1 has no tearing-sync line.

</details>

<details><summary>0.7-beta · 5 October 2026</summary>

- Knobs accelerate by speed. Turn slowly for single steps, quickly to sweep; a fast half turn covers the whole range.
- GLO > BRIGHTNESS sets the screen's brightness, 1 to 8.
- tools/upload_breaks.py no longer crashes when given more loops than fit, and retries a write the USB link lost.

</details>

<details><summary>0.6-beta · 5 October 2026</summary>

- Knobs and LEDs keep up under load. The key/knob/LED matrix scan now keeps its rhythm while the audio renders. Fast knob turns no longer lose their steps, and the LEDs no longer flicker with the audio load. (Found on the first hardware run.)

</details>

<details><summary>0.5-beta · 5 October 2026</summary>

- Hold HOME and press REC to undo, or PLAY to redo, up to 32 steps. Undo covers sounds, patterns, the song and knob motion, CLEAR PATTERN and FACTORY RESET included. The screen says what was undone.
- GLO > AUTOSAVE is on by default. While stopped, changes save themselves after 4 s of quiet. Saves now write only what changed.
- Hold any button for a second and a help card shows what it does on the current screen, with its combinations.
- After two failed starts, X0X starts in safe mode with no sound and USB on, so the web installer can always reach it. It used to drop into the chip's update mode, which no installer can see. PLAY tries again.
- After a crash, the next start says so and shows where.
- The web installer can put M-VAVE's stock firmware (FM-1 V15) back.
- The browser version can load your own breaks.

</details>

<details><summary>0.4-beta · 4 October 2026</summary>

- Black drum keys select silently while the pattern plays. They still sound when stopped and with REC on. This is the new GLO > KEY SOUND, STOPPED by default; ALWAYS keeps the old behaviour.
- The 303 lines start empty, like the drums. A fresh FM-1 (or FACTORY RESET) no longer plays two generated lines. OCT+ on TB-3PO writes one. Saved projects are unchanged.
- A delay division longer than the 2 s line (1/2. below 90 BPM, 1/2 below 60) now halves and stays on the beat instead of being cut off the grid.
- GLO > ABOUT shows the real version (every release said 0.1).
- X0X runs in the browser, at https://charlesvestal.github.io/fm1-x0x/emu/
- The manual's Troubleshooting section is new. It explains how to recover an FM-1 that won't start, from a Mac.

</details>

<details><summary>0.3-beta · 4 October 2026</summary>

- X0X no longer crashes on hardware with the "X0X CRASH" screen soon after start. A divide-by-zero trap fired in the master limiter. The trap is off and the divide is clamped.
- It includes the PERFORMANCE screen and PERF TEST in the GLO menu from 0.2-beta.

</details>

<details><summary>0.2-beta · 4 October 2026</summary>

It still has not run on a real FM-1. This build measures itself, so the first install tells us what the FM-1 can do. Installing is at your own risk; M-VAVE's updater (M-UPGRADE) puts the official firmware back.

Please run the performance test. Open GLO > PERFORMANCE, then SEL > RUN PERF TEST. It plays three built-in patterns for about 15 seconds, puts your project back as it was, and shows a table. A photo of that screen is the most useful thing you can send.

- Install: https://charlesvestal.github.io/fm1-x0x/install/
- Manual: https://charlesvestal.github.io/fm1-x0x/manual/

Changes since 0.1-beta:
- The PERFORMANCE page shows the clock, audio load and peak, dropouts, and each part's share of the CPU. It has RUN PERF TEST.
- A new big-beat factory mix has the break up front, the 909 kick under it, RAT 303s into tape delay, and a pumping master.
- The kick no longer clicks. The 909 kick's attack is back to 9W9's, the pump eases in, and there's a look-ahead limiter.
- The engines are cheaper. Silent parts are skipped, the master is lighter, tanh is faster, and the RAT clipper has no square roots or divides.
- The manual is rewritten in plain sentences, with a Getting started tour.

</details>

<details><summary>0.1-beta · 4 October 2026</summary>

First public build. It has not yet run on a real FM-1, so the first people to install it are the first test. Installing is at your own risk; M-VAVE's updater (M-UPGRADE) puts the official firmware back.

- Install: https://charlesvestal.github.io/fm1-x0x/install/ (Chrome or Edge, the FM-1 on USB), or `python3 tools/fm1_install.py x0x-0.1-beta.fwsc` with the file below.
- Manual: https://charlesvestal.github.io/fm1-x0x/manual/

What's in it:
- A 909 (from 9W9 / ER-99) and an 808 (from 8W8), eleven tracks each
- Two 303s (from schwung-303 / Open303), each with a TB-3PO line generator
- A breakbeat generator (from BB Gen); load your own breaks with `tools/upload_breaks.py`
- 16 patterns, each part on its own pattern; a song mode; recorded knob moves
- Reverb and tape delay sends on every part; a master compressor with kick-keyed pump, a filter and a limiter
- A big-beat factory mix

</details>

