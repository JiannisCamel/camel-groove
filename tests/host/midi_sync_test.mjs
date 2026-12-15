// SPDX-License-Identifier: GPL-3.0-only
// MIDI sync (web/emu/midi-sync.js): clock 24 ppqn from PLAY-light beats, Start/Stop,
// tempo following, opt-in silence. Run: node tests/host/midi_sync_test.mjs
import { MidiSync, MidiFanout } from "../../web/emu/midi-sync.js";
import assert from "node:assert";

function rig() {
  const sent = [];
  let t = 0, timerFn = null;
  const sync = new MidiSync({
    send: (bytes, ts) => sent.push({ b: bytes[0], ts }),
    now: () => t,
    setTimer: (fn) => { timerFn = fn; return 1; },
    clearTimer: () => { timerFn = null; },
  });
  return {
    sync, sent,
    set time(v) { t = v; },
    get time() { return t; },
    tick() { if (timerFn) timerFn(); },
    beats(from, count, beatMs) {
      for (let i = 0; i < count; i++) {
        const beatAt = from + i * beatMs;
        while (t < beatAt) { t = Math.min(t + 25, beatAt); this.tick(); }  // the 25 ms scheduler
        sync.frameButtons(1 << 10, t);       // PLAY light on (beat)
        sync.frameButtons(0, t + beatMs / 4); // ...and off again
        this.tick();
      }
      const end = from + count * beatMs;
      while (t < end) { t = Math.min(t + 25, end); this.tick(); }
    },
  };
}

// opt-in: beats alone send nothing
{
  const r = rig();
  r.beats(0, 4, 480);
  assert.equal(r.sent.length, 0, "nothing sent before enabling");
  assert.ok(Math.abs(r.sync.bpm - 125) < 1, "tempo still measured: " + r.sync.bpm);
}

// enabled: Start on first beat, 24 clocks per beat, tempo followed
{
  const r = rig();
  r.sync.setEnabled(true);
  r.beats(1000, 5, 500);                       // 120 BPM
  assert.equal(r.sent[0].b, 0xfa, "Start first");
  assert.equal(r.sent[0].ts, 1000, "Start on the beat");
  const clocks = r.sent.filter((s) => s.b === 0xf8);
  assert.ok(clocks.length >= 96, "at least 4 beats of clock: " + clocks.length);
  const span = clocks[72].ts - clocks[24].ts;   // two beats once tempo is measured
  assert.ok(Math.abs(span - 1000) < 30, "24 ppqn over two beats: " + span);
  assert.ok(Math.abs(r.sync.bpm - 120) < 1, "bpm 120: " + r.sync.bpm);
  // tempo change to 150 BPM (400 ms beats): followed within a few beats
  r.beats(1000 + 5 * 500, 6, 400);
  assert.ok(Math.abs(r.sync.bpm - 150) < 3, "bpm follows to ~150: " + r.sync.bpm);
  // beats stop: Stop after the timeout, then silence
  const before = r.sent.length;
  r.time += 2000; r.tick();
  assert.equal(r.sent.at(-1).b, 0xfc, "Stop when beats end");
  r.time += 2000; r.tick();
  assert.equal(r.sent.length, before + 1, "nothing after Stop");
}

// PLAY press while running stops promptly; disabling mid-run sends Stop
{
  const r = rig();
  r.sync.setEnabled(true);
  r.beats(0, 3, 480);
  r.sync.playPressed(1000);
  r.time = 1400; r.tick();
  assert.equal(r.sent.at(-1).b, 0xfc, "Stop after PLAY press");
  r.beats(2000, 2, 480);
  assert.equal(r.sent.filter((s) => s.b === 0xfa).length, 2, "Start again on next run");
  r.sync.setEnabled(false);
  assert.equal(r.sent.at(-1).b, 0xfc, "Stop on disable");
  const n = r.sent.length;
  r.beats(4000, 3, 480);
  assert.equal(r.sent.length, n, "silent while disabled");
}

// no device attached: enabling is refused, nothing sent
{
  const r = rig();
  r.sync.setSend(null);
  r.sync.setEnabled(true);
  assert.equal(r.sync.enabled, false, "cannot enable without a device");
  r.beats(0, 3, 480);
  assert.equal(r.sent.length, 0);
}

// Phase lock under jittery beat observations (worklet edges: ~ms jitter;
// frame fallback would be ~33 ms quantization). Deterministic pseudo-random.
function jitterRig() {
  const r = rig();
  let seed = 1234567;
  const rnd = () => (seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648;
  // true beats at the given times; observed edges jittered by +-amp ms.
  // Returns mean |phase error| of the clock pulse nearest each true beat,
  // over beats [fromBeat, toBeat).
  r.run = (trueBeats, amp, fromBeat, toBeat) => {
    r.sync.setEnabled(true);
    for (const tb of trueBeats) {
      const obs = tb + (rnd() * 2 - 1) * amp;
      while (r.time < obs) { r.time = Math.min(r.time + 20, obs); r.tick(); }
      r.sync.beatAt(obs);
      r.tick();
    }
    const end = trueBeats.at(-1) + 600;
    while (r.time < end) { r.time = Math.min(r.time + 20, end); r.tick(); }
    const clocks = r.sent.filter((s) => s.b === 0xf8).map((s) => s.ts);
    // beat i's own pulse is clocks[24i] (Start on beat 0) -- measuring the
    // nearest pulse instead would hide a constant phase offset
    let sum = 0, max = 0, n = 0;
    for (let i = fromBeat; i < Math.min(toBeat, trueBeats.length); i++) {
      const err = Math.abs(clocks[24 * i] - trueBeats[i]);
      sum += err; max = Math.max(max, err); n++;
    }
    return { mean: sum / n, max };
  };
  return r;
}
{
  // steady 120 BPM, +-3 ms observation jitter: phase locks to a few ms
  const beats = Array.from({ length: 48 }, (_, i) => 1000 + i * 500);
  const { mean, max } = jitterRig().run(beats, 3, 16, 48);
  console.log(`phase lock jitter+-3ms: mean ${mean.toFixed(2)} ms, max ${max.toFixed(2)} ms`);
  assert.ok(mean < 4, "mean phase error small: " + mean);
  assert.ok(max < 10, "max phase error bounded: " + max);
}
{
  // even with +-16 ms jitter (frame-quantization scale) phase stays bounded,
  // no drift accumulation over 48 beats
  const beats = Array.from({ length: 48 }, (_, i) => 1000 + i * 500);
  const { mean, max } = jitterRig().run(beats, 16, 16, 48);
  console.log(`phase lock jitter+-16ms: mean ${mean.toFixed(2)} ms, max ${max.toFixed(2)} ms`);
  assert.ok(mean < 10, "mean phase error bounded under big jitter: " + mean);
  assert.ok(max < 25, "max phase error bounded under big jitter: " + max);
}
{
  // slow drift: tempo slides 500 -> 480 ms/beat over 48 beats; grid follows
  const beats = [1000];
  for (let i = 1; i < 48; i++) beats.push(beats.at(-1) + 500 - (20 * i) / 47);
  const r = jitterRig();
  const { mean, max } = r.run(beats, 2, 32, 48);
  console.log(`drift 500->480ms: mean ${mean.toFixed(2)} ms, max ${max.toFixed(2)} ms, bpm ${r.sync.bpm.toFixed(1)}`);
  assert.ok(mean < 6, "phase follows drift: " + mean);
  assert.ok(Math.abs(r.sync.bpm - 125) < 2, "bpm tracks drift end: " + r.sync.bpm);
}
{
  // tempo step 500 -> 400 ms/beat at beat 16: relocks within a few beats
  const beats = Array.from({ length: 40 }, (_, i) =>
    i < 16 ? 1000 + i * 500 : 1000 + 16 * 500 + (i - 16) * 400);
  const r = jitterRig();
  const { mean, max } = r.run(beats, 2, 24, 40);
  console.log(`tempo step 120->150bpm: mean ${mean.toFixed(2)} ms, max ${max.toFixed(2)} ms, bpm ${r.sync.bpm.toFixed(1)}`);
  assert.ok(mean < 6, "phase relocks after tempo step: " + mean);
  assert.ok(Math.abs(r.sync.bpm - 150) < 2, "bpm after step: " + r.sync.bpm);
}

// Clock offset trim: +30 ms sends every pulse (and Start) 30 ms later,
// -30 ms sends them 30 ms earlier; the period itself does not change.
for (const off of [30, -30]) {
  const r = rig();
  r.sync.setOffset(off);
  r.sync.setEnabled(true);
  r.beats(1000, 8, 500);                       // 120 BPM
  const start = r.sent.find((x) => x.b === 0xfa);
  assert.ok(Math.abs(start.ts - (1000 + off)) < 2, `Start offset ${off}: ${start.ts}`);
  const clocks = r.sent.filter((x) => x.b === 0xf8).map((x) => x.ts);
  for (let i = 4; i < 8; i++) {
    const err = clocks[24 * i] - (1000 + i * 500);
    assert.ok(Math.abs(err - off) < 3, `beat ${i} offset ${off}: err ${err.toFixed(1)}`);
  }
  const span = clocks[24 * 7] - clocks[24 * 5];
  assert.ok(Math.abs(span - 1000) < 5, `period unchanged at offset ${off}: ${span}`);
  console.log(`offset ${off > 0 ? "+" : ""}${off}ms: pulses shifted, period intact`);
}
// Live offset change mid-run: glides to the new phase, no tempo jump/drift.
{
  const r = rig();
  r.sync.setEnabled(true);
  r.beats(1000, 8, 500);
  r.sync.setOffset(40);                        // user drags the slider while playing
  r.beats(1000 + 8 * 500, 10, 500);
  const clocks = r.sent.filter((x) => x.b === 0xf8).map((x) => x.ts);
  // settled: last beats sit at +40 ms, spacing still one beat per 24 pulses
  for (let i = 15; i < 18; i++) {
    const err = clocks[24 * i] - (1000 + i * 500);
    assert.ok(Math.abs(err - 40) < 4, `live offset settled beat ${i}: err ${err.toFixed(1)}`);
  }
  const span = clocks[24 * 17] - clocks[24 * 15];
  assert.ok(Math.abs(span - 1000) < 5, "no drift after live offset: " + span);
  // during the glide pulse spacing stays sane (no bunching/reordering)
  for (let i = 1; i < clocks.length; i++)
    assert.ok(clocks[i] > clocks[i - 1], "pulses stay in order at " + i);
  console.log("live offset change: glides to +40 ms, no drift");
}


// ---- multiple outputs: tick as many synths as you like, all follow together
function fanRig() {
  let t = 0, timerFn = null;
  const fanout = new MidiFanout({ now: () => t });
  const sync = new MidiSync({
    send: fanout.send,
    now: () => t,
    setTimer: (fn) => { timerFn = fn; return 1; },
    clearTimer: () => { timerFn = null; },
  });
  const mkOut = (id, name) => {
    const sent = [];
    return { id, name, sent, send: (bytes, ts) => sent.push({ b: bytes[0], ts }) };
  };
  return {
    sync, fanout, mkOut,
    set time(v) { t = v; },
    get time() { return t; },
    tick() { if (timerFn) timerFn(); },
    beats(from, count, beatMs) {
      for (let i = 0; i < count; i++) {
        const beatAt = from + i * beatMs;
        while (t < beatAt) { t = Math.min(t + 25, beatAt); this.tick(); }
        sync.frameButtons(1 << 10, t);
        sync.frameButtons(0, t + beatMs / 4);
        this.tick();
      }
      const end = from + count * beatMs;
      while (t < end) { t = Math.min(t + 25, end); this.tick(); }
    },
  };
}
{
  // two ticked outputs get byte-identical Start/clock/Stop at identical times
  const r = fanRig();
  const a = r.mkOut("1", "Boss RC-5"), b = r.mkOut("2", "Circuit Tracks");
  r.fanout.attach(a); r.fanout.attach(b);
  r.sync.setOffset(39);                        // the user's chain trim applies to all
  r.sync.setEnabled(true);
  r.beats(1000, 6, 500);
  r.time += 2000; r.tick();                    // beats end -> Stop
  assert.ok(a.sent.length > 100, "output A received the clock: " + a.sent.length);
  assert.deepEqual(b.sent, a.sent, "both outputs identical pulses/timestamps");
  assert.equal(a.sent[0].b, 0xfa, "Start first on both");
  assert.equal(a.sent.at(-1).b, 0xfc, "Stop last on both");
  console.log("multi-output: two synths, identical clock/Start/Stop, offset shared");
}
{
  // unticking one mid-run stops only that one; the other keeps playing
  const r = fanRig();
  const a = r.mkOut("1", "A"), b = r.mkOut("2", "B");
  r.fanout.attach(a); r.fanout.attach(b);
  r.sync.setEnabled(true);
  r.beats(1000, 4, 500);
  const aBefore = a.sent.length, bBefore = b.sent.length;
  r.fanout.detach("1");
  assert.equal(a.sent.at(-1).b, 0xfc, "unticked output gets its Stop");
  r.beats(1000 + 4 * 500, 4, 500);
  assert.equal(a.sent.length, aBefore + 1, "unticked output silent after Stop");
  assert.ok(b.sent.length > bBefore + 48, "other output keeps the clock");
  assert.ok(!b.sent.some((x) => x.b === 0xfc), "no Stop to the one still ticked");
  console.log("multi-output: untick stops only that synth");
}
{
  // nothing ticked: total silence even when enabled and playing;
  // ticking one mid-run joins it on the next beat with its own Start
  const r = fanRig();
  const a = r.mkOut("1", "A");
  r.sync.setEnabled(true);
  r.beats(1000, 4, 500);
  assert.equal(a.sent.length, 0, "no output ticked = nothing sent");
  r.fanout.attach(a);                          // ticked while playing (t=3000, a beat)
  r.beats(3000, 4, 500);
  assert.equal(a.sent[0].b, 0xfa, "late joiner gets a Start");
  const startTs = a.sent[0].ts;
  assert.ok(Math.abs((startTs - 1000) % 500) < 30, "Start lands on a beat: " + startTs);
  const clocks = a.sent.filter((x) => x.b === 0xf8);
  assert.ok(clocks.every((x) => x.ts >= startTs), "no clocks before its Start");
  assert.ok(clocks.length >= 48, "late joiner receives the clock: " + clocks.length);
  // unplugged device whose send throws: no error, others unaffected
  const bad = { id: "9", name: "gone", send: () => { throw new Error("gone"); } };
  r.fanout.attach(bad);
  r.beats(5000, 2, 500);
  r.fanout.detach("9");
  assert.ok(a.sent.length > clocks.length, "survivor unaffected by dead output");
  console.log("multi-output: none ticked = silence; late tick joins on the beat");
}

console.log("midi_sync_test: OK");
