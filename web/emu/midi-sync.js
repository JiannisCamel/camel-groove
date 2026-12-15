// SPDX-License-Identifier: GPL-3.0-only
// MIDI sync out for the browser emulator (phase 1: clock + transport only, no notes).
//
// The emulator WASM does not export tempo/transport, so the page reads them from
// what it already receives: the PLAY button's light, which the firmware lights on
// every beat (eng_step % 4 == 0) while the sequencer runs. The AudioWorklet sees
// that light every render quantum (~2.9 ms) and posts each rising edge with its
// audio timestamp (beatAt); the ~30/s screen frames are only a fallback
// (frameButtons). Beat edges feed a small PLL: the period comes from a linear
// regression over the last beats, and the pulse grid's phase is pulled gently
// toward each real beat, so jitter in the observations does not reach the wire
// and phase cannot drift. A PLAY press while running, or the beats stopping,
// gives the stop. Clock is 24 pulses per quarter note, scheduled ahead with
// Web MIDI timestamps so timer jitter does not reach the wire either.
//
// Opt-in: nothing is sent until setEnabled(true) with a send function attached
// (the page attaches a MidiFanout; with no output ticked it sends nowhere).

const START = 0xfa, STOP = 0xfc, CLOCK = 0xf8;
const DEFAULT_BEAT_MS = 480;              // 125 BPM until the second beat measures the real tempo
const MIN_BEAT_MS = 60000 / 275;          // the firmware's tempo range is 20..275 BPM
const MAX_BEAT_MS = 60000 / 20;
const LOOKAHEAD_MS = 75, TICK_MS = 20;
const HISTORY = 12;                       // beats in the period regression
const PHASE_GAIN = 0.45;                  // fraction of phase error corrected per beat
const OFFSET_SLEW_MS_PER_SEC = 120;       // live offset changes glide, never jump the tempo

export class MidiSync {
  constructor({ send, now, setTimer, clearTimer, onState } = {}) {
    this.send = send || null;
    this.now = now || (() => performance.now());
    this.setTimer = setTimer || ((fn, ms) => setInterval(fn, ms));
    this.clearTimer = clearTimer || ((id) => clearInterval(id));
    this.onState = onState || (() => {});
    this.enabled = false;
    this.started = false;                 // Start sent, clock running
    this.beatMs = DEFAULT_BEAT_MS;
    this.bpm = null;                      // null until measured from two beats
    this.lastBeat = -Infinity;            // last observed beat edge
    this.beatIndex = -1;                  // index of the last observed beat in this run
    this.history = [];                    // [{i, t}] recent beat edges
    this.gridBeat = 0;                    // grid time of beat gridIndex
    this.gridIndex = 0;
    this.nextPulse = 0;                   // absolute pulse count (beat k = pulses 24k..24k+23)
    this.jumpStreak = 0;                  // consecutive beats far from the predicted period
    this.timer = null;
    this.stopCheckAt = Infinity;          // PLAY pressed while running: confirm the stop
    this.playLit = false;
    this.offsetTarget = 0;                // user clock offset ms (+ = clock sent later)
    this.offsetCurrent = 0;               // slewed toward the target while running
    this.lastTickAt = null;
  }

  setSend(send) {
    if (this.started && send !== this.send) this.stop(this.now());
    this.send = send || null;
    if (!this.send) this.enabled = false;
    this.emit();
  }

  // user phase trim in ms, -100..+100 (+ delays the clock, so the synth
  // plays later; - sends it earlier). Applied live, slewed smoothly.
  setOffset(ms) {
    this.offsetTarget = Math.min(100, Math.max(-100, Number(ms) || 0));
    if (!this.started) this.offsetCurrent = this.offsetTarget;
    this.emit();
  }

  setEnabled(on) {
    this.enabled = !!on && !!this.send;
    if (!this.enabled && this.started) this.stop(this.now());
    this.emit();
  }

  // every emulator frame: buttons is the lit-buttons mask, PLAY is bit 10.
  // Fallback only -- the worklet's beatAt() edges are far more precise.
  frameButtons(buttons, t = this.now()) {
    const lit = !!(buttons & (1 << 10));
    if (lit && !this.playLit) this.beat(t);
    this.playLit = lit;
  }

  // a PLAY-light rising edge, timestamped in the audio timeline by the worklet
  // and converted to performance.now() time by the page
  beatAt(t) { this.beat(t); }

  // the user pressed PLAY on the page (any input path): if we are running, this
  // is almost certainly the stop; confirm it shortly after, unless beats continue
  playPressed(t = this.now()) {
    if (this.started) this.stopCheckAt = t + 280;
  }

  beat(t) {
    const gap = t - this.lastBeat;
    const stopAfter = Math.max(950, this.beatMs * 1.9);
    if (this.beatIndex < 0 || gap > stopAfter) {
      // a new run: restart the grid here, keep the last measured tempo as a guess
      this.beatIndex = 0;
      this.history = [{ i: 0, t }];
      this.gridBeat = t;
      this.gridIndex = 0;
      this.jumpStreak = 0;
    } else {
      const k = Math.max(1, Math.round(gap / this.beatMs));   // beats since the last edge
      const interval = gap / k;
      this.beatIndex += k;
      this.history.push({ i: this.beatIndex, t });
      if (this.history.length > HISTORY) this.history.shift();
      if (interval >= MIN_BEAT_MS && interval <= MAX_BEAT_MS) this.measure(interval);
      // phase: pull the grid toward the real beat, gently, without jumps.
      // Pulses already scheduled inside the lookahead keep their timestamps;
      // only the unscheduled ones move, by at most PHASE_GAIN of the error.
      const predicted = this.gridBeat + (this.beatIndex - this.gridIndex) * this.beatMs;
      const err = t - predicted;
      this.gridBeat = predicted + err * PHASE_GAIN;
      this.gridIndex = this.beatIndex;
    }
    this.lastBeat = t;
    if (this.stopCheckAt !== Infinity && t > this.stopCheckAt - 280) this.stopCheckAt = Infinity;
    if (!this.enabled || !this.send) { this.emit(); return; }
    if (!this.started) {
      // Start exactly on this beat, so the synth's bar lines up with the emulator's
      this.started = true;
      this.gridBeat = t;
      this.gridIndex = this.beatIndex;
      this.nextPulse = this.beatIndex * 24;
      this.offsetCurrent = this.offsetTarget;
      this.lastTickAt = t;
      this.send([START], t + this.offsetCurrent);
      this.timer = this.setTimer(() => this.tick(), TICK_MS);
      this.tick();
    }
    this.emit();
  }

  // period estimate: regression slope over the recent beats (jitter averages
  // out), with a fast path when the tempo really jumps (new track, knob turn)
  measure(interval) {
    if (this.bpm === null) {
      this.beatMs = interval;
    } else if (Math.abs(interval - this.beatMs) > this.beatMs * 0.07) {
      if (++this.jumpStreak >= 2) {
        this.history = this.history.slice(-3);   // forget the old tempo
        this.beatMs = interval;
        this.jumpStreak = 0;
      } else {
        this.beatMs += (interval - this.beatMs) * 0.35;
      }
    } else {
      this.jumpStreak = 0;
      const h = this.history;
      if (h.length >= 4) {
        const n = h.length;
        const mi = h.reduce((s, p) => s + p.i, 0) / n;
        const mt = h.reduce((s, p) => s + p.t, 0) / n;
        let cov = 0, varI = 0;
        for (const p of h) { cov += (p.i - mi) * (p.t - mt); varI += (p.i - mi) ** 2; }
        const slope = varI > 0 ? cov / varI : interval;
        if (slope >= MIN_BEAT_MS && slope <= MAX_BEAT_MS)
          this.beatMs = Math.min(Math.max(slope, this.beatMs * 0.97), this.beatMs * 1.03);
      } else {
        this.beatMs += (interval - this.beatMs) * 0.35;
      }
    }
    this.beatMs = Math.min(Math.max(this.beatMs, MIN_BEAT_MS), MAX_BEAT_MS);
    this.bpm = 60000 / this.beatMs;
  }

  pulseTime(abs) {
    return this.gridBeat + this.offsetCurrent
      + (abs - this.gridIndex * 24) * (this.beatMs / 24);
  }

  tick() {
    if (!this.started) return;
    const t = this.now();
    // glide the offset toward its target so a live slider move shifts the
    // phase smoothly instead of jumping (already-scheduled pulses keep
    // their timestamps; only unscheduled ones move)
    if (this.lastTickAt !== null && this.offsetCurrent !== this.offsetTarget) {
      const step = OFFSET_SLEW_MS_PER_SEC * Math.max(0, t - this.lastTickAt) / 1000;
      const d = this.offsetTarget - this.offsetCurrent;
      this.offsetCurrent += Math.sign(d) * Math.min(step, Math.abs(d));
    }
    this.lastTickAt = t;
    const stopAfter = Math.max(950, this.beatMs * 1.9);
    if (t - this.lastBeat > stopAfter || t >= this.stopCheckAt) { this.stop(t); return; }
    const pulseMs = this.beatMs / 24;
    while (this.pulseTime(this.nextPulse) < t + LOOKAHEAD_MS) {
      // Until the second beat measures the real tempo, never schedule past
      // the first beat: the guessed tempo would emit extra/missing pulses
      // and shift the synth's phase for the whole run.
      if (this.bpm === null && this.nextPulse >= (this.gridIndex + 1) * 24) break;
      const at = this.pulseTime(this.nextPulse);
      // Send slightly-late pulses immediately instead of dropping them:
      // a dropped pulse shifts the synth's phase by 1/24 beat for good.
      // (This happens when a negative offset makes the first pulses due
      // before the tempo is measured.) Only drop after a long stall.
      if (at >= t - Math.max(pulseMs, 175)) this.send([CLOCK], Math.max(at, t));
      this.nextPulse++;
    }
  }

  stop(t) {
    if (!this.started) return;
    this.started = false;
    this.stopCheckAt = Infinity;
    if (this.timer !== null) { this.clearTimer(this.timer); this.timer = null; }
    if (this.send) this.send([STOP], t);
    this.emit();
  }

  emit() {
    this.onState({ enabled: this.enabled, started: this.started, bpm: this.bpm, offset: this.offsetTarget });
  }
}

// Fan-out to every ticked MIDI output: all get the same clock pulses and
// Start/Stop at the same timestamps (same phase, same user offset), so a
// whole chain of synths can follow the emulator directly from the computer
// instead of daisy-chaining through each other. Outputs are {id, name, send}
// (Web MIDI outputs fit as-is). Ticking an output while the clock runs
// starts it on the next beat, so its bar lines up; unticking sends it a
// Stop and leaves the others playing. With nothing ticked, silence.
export class MidiFanout {
  constructor({ now } = {}) {
    this.now = now || (() => performance.now());
    this.outputs = new Map();       // id -> {out, pendingStart}
    this.started = false;           // a Start is on the wire, clock running
    this.pulseCount = 0;            // clock pulses since Start (beat = 24)
    this.lastPulseAt = null;        // timestamp of the last pulse sent
    this.pulseMs = null;            // spacing of the last two pulses
    this.send = (bytes, ts) => this.fanout(bytes, ts);
  }

  get size() { return this.outputs.size; }
  has(id) { return this.outputs.has(id); }
  names() { return [...this.outputs.values()].map((e) => e.out.name || e.out.id); }

  attach(out) {
    if (!out || this.outputs.has(out.id)) return;
    const entry = { out, pendingStart: null };
    this.outputs.set(out.id, entry);
    if (this.started) {
      // join on the next beat boundary: Start there, clocks from there on.
      // Pulses already scheduled ahead carry future timestamps, so the
      // boundary is computed from the pulse grid, not from "now".
      const at = this.nextBeatAt();
      entry.pendingStart = at;
      this.deliver(entry, [START], at);
    }
  }

  detach(id) {
    const entry = this.outputs.get(id);
    if (!entry) return;
    this.outputs.delete(id);
    if (this.started && entry.pendingStart === null)
      this.deliver(entry, [STOP], this.now());
    // a pending Start in the future cannot be unsent; a Stop right after
    // it (same timestamp) cancels it before the synth makes a sound
    else if (entry.pendingStart !== null)
      this.deliver(entry, [STOP], entry.pendingStart);
  }

  nextBeatAt() {
    if (this.lastPulseAt === null || !this.pulseMs) return this.now();
    const posInBeat = (this.pulseCount - 1) % 24;   // last pulse's place in its beat
    const steps = 24 - posInBeat;
    let at = this.lastPulseAt + steps * this.pulseMs;
    // the grid may already be scheduled past that beat; take the next one
    while (at < this.now()) at += 24 * this.pulseMs;
    return at;
  }

  deliver(entry, bytes, ts) {
    try { entry.out.send(bytes, ts); } catch { /* device gone */ }
  }

  fanout(bytes, ts) {
    const b = bytes[0];
    if (b === START) {
      this.started = true;
      this.pulseCount = 0;
      this.lastPulseAt = null;
      this.pulseMs = null;
    } else if (b === CLOCK) {
      if (this.lastPulseAt !== null && ts > this.lastPulseAt)
        this.pulseMs = ts - this.lastPulseAt;
      this.lastPulseAt = ts;
      this.pulseCount++;
    } else if (b === STOP) {
      this.started = false;
    }
    for (const entry of this.outputs.values()) {
      if (entry.pendingStart !== null) {
        if (b === CLOCK && ts < entry.pendingStart) continue;  // not its beat yet
        if (b === START) continue;                              // it has its own Start queued
        entry.pendingStart = null;                              // its beat arrived (or Stop)
      }
      this.deliver(entry, bytes, ts);
    }
  }
}
