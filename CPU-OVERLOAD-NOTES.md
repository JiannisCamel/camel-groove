# CPU OVERLOAD NOTES — Camel Groove 0.2.26-beta (draft)

For the outside check-up (ChatGPT) and for the device test. Production
remains 0.2.13-beta; 0.2.26-beta is a draft preview only.

## Symptom (real FM-1, not the emulator)

Intermittent distortion like CPU overload on the user's real FM-1;
some AUTO tracks distort continuously. The browser emulator is fine
(a desktop CPU hides it). Memory is within limits but with small
margins (see below).

## Findings (investigation verdict)

- Dense AUTO ≈ 75–95% peak per core; >100% with a PERF16 effect stack
  and/or one-shots on top. (Upstream X0X dense ≈ 68% avg / 84% peak on
  device, for scale.)
- The old overload guard only shed 303 oversampling + 808 tails, and
  only late (avg >85% / block >92%). It never touched synth voices,
  one-shots, kompania strings or the PERF16 stack.
- Main culprits: SYNTH 3 up to 4 voices, ~10 sine polynomials +
  expf + exp2f + 3 divides per voice per sample; PERF16 always
  capturing + 16 amount glides per sample even with nothing held, held
  stack serial on core 0; one-shots 4 voices; pluck/kompania
  Karplus-Strong allpass divide per sample + excitation fm_sinf
  spikes on note-on; mixer 5 passes per part, Synth 1/2 rendered and
  mixed even when silent.
- Core split: core 1 = 808 + SYNTH 3; core 0 = 303 + Synth 1 + Synth 2
  + kompania + mixer + one-shots + FX + master + PERF16 serial tail.
  I-cache 32 KB shared is exceeded by the hot set, so dead-code removal
  and fewer passes also help fetch stalls.
- Profiling was lying: SYNTH 3 read 0% with two cores (the cycle
  counter is core 0's; core 0's wait was billed to the 808), and the
  mixer was not timed at all. There was no real device PERF
  measurement of the worst case.

## Changes in 0.2.26-beta (no musical loss intended)

1. **SYNTH 3** (`firmware/src/dsp/synth3.c`): SVF coefficients, FM
   decay expf, vibrato exp2f/sine and the DUB PAD filter LFO at
   16-sample control rate; envelope/glide steps hoisted (divides were
   per voice per sample); harmonics from sin+cos by exact trig
   identities (2 sine polynomials per oscillator instead of 4).
   Golden audio vs 0.2.25: RMS within 0.11%, peak within 0.16%
   (test: `tests/host/cpu_opt_test.c`, tolerance 0.5% / 1%).
2. **PERF16** (`engine.c: perf16_process`): idle fast path — nothing
   held and all amounts settled ⇒ capture only, output untouched
   sample-for-sample. Amounts and LFOs at 16-sample control rate with
   compounded glide coefficients (same ~120 ms in / ~90 ms out);
   phaser's duplicate sine deduped; crush divide → multiply; capture
   ring pointer hoisted.
3. **Mixer** (`engine.c: mix_mono/mix_808`): one fused pass per part
   (dry L/R + rev + dly + meter) instead of five/seven; glide
   evolution and add order identical to the old add_glide passes;
   meter reads every second sample (UI only). Silent Synth 1 / Synth 2
   (lead + kompania) are neither rendered nor mixed. Dead
   add_glide/meter/scale_glide removed (I-cache).
4. **Strings** (`pluck.c`, `kompania.c`): KS allpass coefficient
   cached (pluck: recomputed only when the delay length moves on a
   slide; kompania: set once at excitation); excitation sine-burst
   divide hoisted. **VA/FM** (`synthva.c`, `synthfm.c`): envelope
   steps, filter coefficients, per-voice increments and PolyBLEP
   reciprocals hoisted per render.
5. **Graded overload guard with hysteresis** (`engine.c: engine_load`,
   `guard_apply`, `pf_guard_held`): upgrades immediate, downgrades
   only after a calm stretch (full calm 3 s under 65% ⇒ off; L3→L2
   after 2 s under 84% avg / 90% block; L1 off after 3 s under 70%
   avg), so it cannot flap.
   - L1 (avg >76% or block >88%): one-shots 4→3 voices, SYNTH 3 4→3,
     kompania 3→2 strings.
   - L2 (avg >85% or block >92%): the old step (303 A lite, 808 tails
     −50 dB) + one-shots →2, SYNTH 3 →2, PERF16 stack capped at
     4 effects (filter row/echo/dub keep priority; heaviest shed).
   - L3 (avg >90% or block >97%): one-shots →1, kompania →1 string,
     PERF16 stack capped at 2 effects.
   Excess voices fade fast (~25–40 ms), new notes/hits steal past the
   cap, held/latched effect state is untouched and the full stack
   returns as the level steps down. `engine_guard_active()` still
   means L2+; the PERF screen shows `GUARD L0`–`L3` + engagement count.
   The guard is off during PERF TEST (full cost measured).
6. **Profiling fixes**: 808 + SYNTH 3 time themselves in 24 MHz ticks
   on whichever core runs them (`eng_prof_ticks`); the mixer has its
   own `PR_MIX` stage; PERF TEST reports the busiest core
   (core 1 = 808+SYNTH 3, core 0 = the rest).
7. **PERF TEST worst case** (`ui.c: perf_build/perf_test_tick`):
   WORST CASE is now a dense-AUTO-like load — rebetiko lane with
   kompania chops (density 96), Synth 2 pluck, SYNTH 3 DUB PAD, every
   DJ filter off centre, a six-effect PERF16 stack
   (PHASER+CHORUS+FLANGE+SHIMMER+DRIVE+TREMOLO) and two held
   one-shots. Everything is restored afterwards. The screen mirror is
   main-loop work, not audio, so it is not in this test; test it
   separately while playing (below).

## Measurements

Host bench (ns/sample, same harness before/after; host divides are
cheap, so target wins from divide removal are larger than shown):

| stage | before | after | Δ |
|---|---|---|---|
| SYNTH 3, 4 voices lead | 939 | 514–524 | ≈ −45% |
| SYNTH 3, 4 voices pad | 834 | 442–453 | ≈ −47% |
| SYNTH 3, 1 voice | 224 | 131–134 | ≈ −42% |
| kompania, 3 strings | 39.9 | 29.8–33.8 | −15…−25% |
| Synth VA, 4 voices | 45.3 | 37.2–47.2 | ≈ −10% |
| Synth FM, 4 voices | 224 | 211 | ≈ −6% |
| pluck excitation | 8839 ns/note | 7724–8284 | ≈ −10% |
| kompania excitation | 14714 ns/chop | 13853–14421 | ≈ −4% |

Static target budget (`tests/target_budget.py` on the real 0.2.26
`build/x0x.dis`, loop-instruction model — not cycles):
perf16_process 34461 → 19259 (−44%), kompania_render_add 7372 → 2113
(−71%), synthva_render 12105 → 3380, synth3_render 30190 → 33134
static (+10% while host time fell ~45%: the model weights the new
control loop's nesting and cannot see the removed divides/expf;
0 divides in its loops now), mix_mono 84 / mix_808 5700 (new, replace
the old multi-pass mixer). synthfm_render and fx_delay budget entries
were stale and were corrected with a note in `tests/target_budget.txt`
(fx_delay is untouched code).

Memory (target build, small margins — watch these):
image 315,892 B; RAM .data+.bss 95,312 / 98,304 B (**2,992 B free**);
pool 334,516 / 344,064 B (**9,548 B free**). Package
`camel-groove-0.2.26-beta.fwsc` 609,717 B, identity `FM-1_9000226`,
SHA-256 `39578af4bc5b3a7ff0791c4b316282792e98c8ac9fc245b3ab27a1f7c6032907`
(deterministic, built twice). Emulator wasm 383,050 B, SHA-256
`c57cd04bf63d268c1531f4d55608e97b240829b94300a48c3b8ce2050f10ec73`.

Tests: full `tests/run_tests.sh` — all passed (54 ok incl. scenarios;
skips only missing upstream refs + update-loader SDK). New
`cpu_opt` golden/caps test included.

## What to check (outside audit)

- Guard thresholds/hysteresis vs the device numbers once the PERF
  photo exists: is L1 at avg 76% early enough, and does the stack cap
  (4/2) ever become audible before distortion would have?
- SYNTH 3 control-rate coefficient steps (2.76 kHz) on fast cutoff
  envelopes (TECHNO STAB/PLUCK presets) — golden RMS says fine, ears
  on device decide.
- PERF16 amount steps ≤0.004 every 16 samples — zipper on DRIVE/LOW?
- Voice-cap steal behaviour under a held chord + AUTO (SYNTH 3 lane is
  mono, so caps should only touch stacked live chords).
- RAM headroom 2,992 B: any new .bss must be justified; pool 9,548 B.
- Mirror + PLAY on device (main-loop load, not in PERF TEST).

## PERF TEST on the device — exact steps for the photo

1. Press `GLO` once. The **GLOBAL** list opens.
2. Turn `SELECT` right **18 clicks**, until `PERFORMANCE` is lit
   (under the `SYSTEM` header, near the end). Check the lit row.
3. Press `SEL` once. You are on the **PERF** screen: `CLOCK`,
   `2 CORES`, `LOAD`/`PEAK`/`DROPOUTS`, stage percentages
   (808/SYNTH 3 = core 1, the rest = core 0), `GUARD L0` bottom right.
4. Press `SEL` once (list opens), turn `SELECT` right **1 click** to
   `RUN PERF TEST`, press `SEL` once. It says
   `PERF TEST: 15 SECONDS` and plays by itself — touch nothing
   (`HOME`/`PLAY` stops it).
5. When it says **`PERF TEST DONE`**, photograph the screen: three
   scenarios (`FACTORY LOOP`, `ALL FIVE`, `WORST CASE`) with
   percentage (busiest core), peak in brackets, cycles/sample.
   That photo is the real device measurement this version needs.
6. Also photograph the live PERF screen while a dense AUTO track
   plays with a PERF16 stack held: `LOAD`/`PEAK`/`DROPOUTS`, the
   stage percentages and `GUARD L?` tell us if the guard engages and
   at which level. Note whether distortion is heard at that moment.
7. Your project is untouched by the test (patterns/sound/tempo/mutes
   restored). Back up before installing, as always.
