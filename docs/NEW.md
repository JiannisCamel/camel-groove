# What's new

The newest entries at the top describe CAMEL GROOVE. The dated 1.2.x and earlier entries below are inherited X0X/Felucca history and do not describe the current CAMEL GROOVE instrument layout.

The newest version first. Install it with the [web installer](../install/); the [manual](../manual/) covers everything in detail.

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
  the FM-1 itself (boot logo and ABOUT screen). The site address stays camel-x0x.netlify.app.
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
- A new [break tool](../breaks/) loads and manages your own loops from the browser (BR1, BR2…).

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

