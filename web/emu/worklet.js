// SPDX-License-Identifier: GPL-3.0-only
// X0X in an AudioWorklet: x0x.wasm is the whole FM-1 app (web/emu/x0x_web.c). Each render
// quantum asks it for 128 frames, which runs the device's clock forward; between quanta the page's
// input goes in and, about 30 times a second, the screen, the lights and any saved objects go out.
// The screen reader (fm1-reader's protocol): the page's reader SysEx goes in through web_sysex, and
// what the device says (whole F0..F7 frames from web_said_buf) goes out as soon as it is said.

const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();

class X0X extends AudioWorkletProcessor {
  constructor() {
    super();
    this.ex = null;
    this.input = null;
    this.sentBlits = -1;
    this.sentWrites = -1;
    this.lastFrame = 0;
    this.playLit = false;
    this.busy = 0;
    this.frames = 0;
    // Visualization feed, measured here from the actual output samples:
    // a 96-point signed-peak waveform plus RMS/peak/bass since the last
    // publish. The page prefers this on phones, where some browsers
    // leave an AnalyserNode flat even in the audible path (Jiannis's
    // phone, 2026-12-16: neither glow nor waveform played).
    this.visWave = new Float32Array(96);
    this.visN = 0; this.visBucket = 0; this.visInBucket = 0;
    this.visSq = 0; this.visBassSq = 0; this.visPeak = 0; this.visLp = 0;
    this.port.onmessage = (e) => this.onMessage(e.data);
  }

  async onMessage(m) {
    if (m.type === "load") {
      try {
      const now = () => BigInt(Math.round(currentTime * 1e9));
      const wasi = {
        clock_time_get: (id, prec, out) => {
          new DataView(this.mem.buffer).setBigUint64(out, now(), true);
          return 0;
        },
        fd_write: (fd, iov, n, out) => { new DataView(this.mem.buffer).setUint32(out, 0, true); return 0; },
        proc_exit: () => {},
      };
      const stub = new Proxy(wasi, { get: (t, k) => (k in t ? t[k] : () => 0) });
      const env = new Proxy({}, { get: () => () => 0 });
      const { instance } = await WebAssembly.instantiate(m.wasm, { wasi_snapshot_preview1: stub, env });
      this.ex = instance.exports;
      this.mem = this.ex.memory;
      if (this.ex._initialize) this.ex._initialize();
      const max = this.ex.web_store_max();
      const nobj = this.ex.web_nobj();
      for (const [obj, bytes] of Object.entries(m.store || {})) {
        const o = +obj;
        /* 0.2.43: guard the object range -- web_store() returns 0
           outside it and writing there corrupts the wasm heap */
        if (!Number.isInteger(o) || o < 0 || o >= nobj) continue;
        // only real buffers: new Uint8Array(number) would allocate that many bytes
        if (!(bytes instanceof ArrayBuffer) && !ArrayBuffer.isView(bytes)) continue;
        const b = new Uint8Array(bytes.buffer || bytes, bytes.byteOffset || 0,
                                 Math.min(bytes.byteLength, max));
        const ptr = this.ex.web_store(o);
        if (!ptr) continue;
        new Uint8Array(this.mem.buffer, ptr, b.length).set(b);
        this.ex.web_store_set_len(o, b.length);
      }
      this.sentWrites = this.ex.web_store_writes();
      this.ex.web_master(m.master ?? 2800);
      this.ex.web_boot();
      this.port.postMessage({ type: "ready" });
      } catch (err) {
        this.port.postMessage({ type: "error", message: String(err && err.message || err) });
      }
    } else if (!this.ex) {
      return;
    } else if (m.type === "midi-capture") {
      if (this.ex.web_midi_set) this.ex.web_midi_set(m.on ? 1 : 0);
    } else if (m.type === "songcode") {
      if (this.ex.web_song_code) this.ex.web_song_code(m.code | 0, m.genre | 0);
    } else if (m.type === "buttons") {
      this.ex.web_buttons(m.mask >>> 0);
    } else if (m.type === "keys") {
      this.ex.web_keys(m.mask >>> 0);
    } else if (m.type === "enc") {
      this.ex.web_enc(m.role, m.n | 0);
    } else if (m.type === "master") {
      this.ex.web_master(m.value | 0);
    } else if (m.type === "sysex") {               // a reader's SysEx, the bytes between F0 and F7
      const b = (Array.isArray(m.bytes) || ArrayBuffer.isView(m.bytes) ? m.bytes : []).slice(0, 64);
      new Uint8Array(this.mem.buffer, this.ex.web_sysex_in(), b.length).set(b);
      this.ex.web_sysex(b.length);
    }
  }

  publish() {
    const ex = this.ex;
    const blits = ex.web_blits();
    const msg = { type: "frame", buttons: ex.web_lit_buttons() >>> 0, keys: ex.web_lit_keys() >>> 0, dim: ex.web_dim_keys() >>> 0 };
    if (this.frames >= 44100) {                       // the share of real time spent running the device
      msg.load = Math.round(100 * this.busy / (this.frames / 44.1));
      this.busy = this.frames = 0;
    }
    const transfer = [];
    if (this.visN > 0) {
      const wave = this.visWave.slice(0, Math.min(96, this.visBucket + 1));
      msg.visual = { wave,
        rms: Math.sqrt(this.visSq / this.visN),
        bass: Math.sqrt(this.visBassSq / this.visN),
        peak: this.visPeak };
      transfer.push(wave.buffer);
      this.visWave.fill(0);
      this.visN = 0; this.visBucket = 0; this.visInBucket = 0;
      this.visSq = 0; this.visBassSq = 0; this.visPeak = 0;
    }
    if (blits !== this.sentBlits) {
      this.sentBlits = blits;
      msg.fb = new Uint16Array(this.mem.buffer, ex.web_fb(), 240 * 240).slice();
      transfer.push(msg.fb.buffer);
    }
    if (ex.web_midi_count) {                          // MIDI export capture
      const n = Math.min(ex.web_midi_count(), 8192);  // the ring's size, whatever the count says
      if (n > 0) {
        const head = ex.web_midi_head(), base = ex.web_midi_buf();
        const view = new DataView(this.mem.buffer);
        const events = new Uint32Array(n * 2);        // pairs: ms, packet
        for (let i = 0; i < n; i++) {
          const at = base + ((head + i) % 8192) * 8;
          events[2 * i] = view.getUint32(at + 4, true);       // now_ms (high word)
          events[2 * i + 1] = view.getUint32(at, true);       // packet (low word)
        }
        ex.web_midi_clear();
        this.port.postMessage({ type: "midi", events }, [events.buffer]);
      }
    }
    const writes = ex.web_store_writes();
    if (writes !== this.sentWrites) {
      this.sentWrites = writes;
      msg.store = {};
      for (let o = 0; o < ex.web_nobj(); o++) {
        const n = ex.web_store_len(o), ptr = ex.web_store(o);
        if (ptr && n >= 0 && n <= ex.web_store_max())
          msg.store[o] = new Uint8Array(this.mem.buffer, ptr, n).slice();
      }
    }
    this.port.postMessage(msg, transfer);
  }

  process(inputs, outputs) {
    if (!this.ex) return true;
    const out = outputs[0];
    const n = Math.min(out[0].length, 1024);   // web_render's out_l/out_r size
    const t0 = clock();
    this.ex.web_render(n);
    this.busy += clock() - t0;
    this.frames += n;
    const said = this.ex.web_said_len();
    if (said) {                                       // what the device said for the reader
      const bytes = new Uint8Array(this.mem.buffer, this.ex.web_said_buf(), said).slice();
      this.ex.web_said_clear();
      this.port.postMessage({ type: "said", bytes }, [bytes.buffer]);
    }
    // PLAY light rising edge = a beat. Report it now, with its audio time,
    // instead of waiting for the ~30/s screen frame: MIDI sync phase-locks
    // to this, and 33 ms of frame quantization is audible as a loose beat.
    const playLit = !!(this.ex.web_lit_buttons() & (1 << 10));
    if (playLit && !this.playLit)
      this.port.postMessage({ type: "beat", at: currentTime + n / sampleRate / 2 });
    this.playLit = playLit;
    out[0].set(new Float32Array(this.mem.buffer, this.ex.web_out_l(), n));
    if (out[1]) out[1].set(new Float32Array(this.mem.buffer, this.ex.web_out_r(), n));
    for (let i = 0; i < n; i++) {
      const mono = out[1] ? (out[0][i] + out[1][i]) * 0.5 : out[0][i];
      const a = Math.abs(mono);
      this.visLp += 0.02 * (mono - this.visLp);   // ~140 Hz one-pole: the bass
      this.visSq += mono * mono;
      this.visBassSq += this.visLp * this.visLp;
      if (a > this.visPeak) this.visPeak = a;
      if (this.visBucket < 96 && a > Math.abs(this.visWave[this.visBucket]))
        this.visWave[this.visBucket] = mono;
      if (++this.visInBucket >= 16) { this.visInBucket = 0; this.visBucket++; }
      this.visN++;
    }
    if (currentTime - this.lastFrame >= 1 / 30) {
      this.lastFrame = currentTime;
      this.publish();
    }
    return true;
  }
}

registerProcessor("x0x", X0X);
