// SPDX-License-Identifier: GPL-3.0-only
// Record & download (draft): capture what the emulator plays and hand it back
// as files. WAV is the audible stereo output, tapped before the page's mute
// gain (the MASTER knob is inside the firmware, so it still counts). MIDI is
// the notes the sequencer itself sends out (drums on their GM notes, each
// part on its MIDI channel), captured in the worklet from plat_midi_out.
//
// This file is pure encoders plus the recorder-worklet source, so the WAV and
// .mid writers can be tested in Node without a browser.

export const RECORDER_WORKLET = `
class CamelRecorder extends AudioWorkletProcessor {
  process(inputs) {
    const inp = inputs[0];
    if (!inp || !inp[0]) return true;
    const l = inp[0], r = inp[1] || inp[0], n = l.length;
    const out = new Int16Array(n * 2);
    for (let i = 0; i < n; i++) {
      const a = Math.max(-1, Math.min(1, l[i]));
      const b = Math.max(-1, Math.min(1, r[i]));
      out[2 * i] = Math.round(a * 32767);
      out[2 * i + 1] = Math.round(b * 32767);
    }
    this.port.postMessage(out, [out.buffer]);
    return true;
  }
}
registerProcessor("camel-recorder", CamelRecorder);
`;

// Interleaved stereo Int16 chunks -> a 16-bit PCM WAV file.
export function encodeWav(chunks, sampleRate) {
  let frames = 0;
  for (const c of chunks) frames += c.length / 2;
  const dataBytes = frames * 4;
  const buf = new ArrayBuffer(44 + dataBytes);
  const v = new DataView(buf);
  const tag = (off, s) => { for (let i = 0; i < 4; i++) v.setUint8(off + i, s.charCodeAt(i)); };
  tag(0, "RIFF"); v.setUint32(4, 36 + dataBytes, true); tag(8, "WAVE");
  tag(12, "fmt "); v.setUint32(16, 16, true);
  v.setUint16(20, 1, true);                 // PCM
  v.setUint16(22, 2, true);                 // stereo
  v.setUint32(24, sampleRate, true);
  v.setUint32(28, sampleRate * 4, true);    // byte rate
  v.setUint16(32, 4, true);                 // block align
  v.setUint16(34, 16, true);                // bits
  tag(36, "data"); v.setUint32(40, dataBytes, true);
  const pcm = new Int16Array(buf, 44, frames * 2);
  let at = 0;
  for (const c of chunks) { pcm.set(c, at); at += c.length; }
  return new Uint8Array(buf);
}

const PPQ = 480;                            // ticks per quarter note in the .mid

function vlq(n) {
  const bytes = [n & 0x7F];
  n >>= 7;
  while (n > 0) { bytes.unshift((n & 0x7F) | 0x80); n >>= 7; }
  return bytes;
}

// events: [{ms, st, d1, d2}] as captured from the firmware (device time).
// Timing comes from the MIDI clock (0xF8, 24 per quarter) when the firmware
// sends it, so the .mid sits on the DAW grid at the track's own tempo;
// without clock, device milliseconds are converted at the estimated tempo.
// Returns {bytes, notes, bpm} or null when no note was captured.
export function buildMidi(events) {
  const clocks = events.filter((e) => e.st === 0xF8);
  let bpm = 120;
  if (clocks.length > 8) {
    const span = clocks[clocks.length - 1].ms - clocks[0].ms;
    if (span > 0) bpm = Math.round((clocks.length - 1) * 60000 / (span * 24));
    bpm = Math.min(300, Math.max(30, bpm));
  }
  const useClock = clocks.length > 8;
  const t0 = events.length ? events[0].ms : 0;
  let clockCount = 0, notes = 0;
  const kept = [];
  for (const e of events) {
    if (e.st === 0xF8) { clockCount++; continue; }
    const kind = e.st & 0xF0;
    if (kind !== 0x80 && kind !== 0x90 && kind !== 0xB0 && kind !== 0xE0) continue;
    const tick = useClock
      ? Math.round(clockCount * PPQ / 24)
      : Math.round((e.ms - t0) * bpm * PPQ / 60000);
    if (kind === 0x90 && e.d2 > 0) notes++;
    kept.push({ tick, st: e.st, d1: e.d1 & 0x7F, d2: e.d2 & 0x7F });
  }
  if (!notes) return null;
  kept.sort((a, b) => a.tick - b.tick);
  // close any note still hanging at the end of the take
  const active = new Map();
  for (const e of kept) {
    const key = ((e.st & 0x0F) << 8) | e.d1;
    if ((e.st & 0xF0) === 0x90 && e.d2 > 0) active.set(key, (active.get(key) || 0) + 1);
    else if ((e.st & 0xF0) === 0x80 || ((e.st & 0xF0) === 0x90 && e.d2 === 0))
      active.set(key, Math.max(0, (active.get(key) || 0) - 1));
  }
  const endTick = kept.length ? kept[kept.length - 1].tick + PPQ / 4 : PPQ;
  for (const [key, count] of active)
    for (let i = 0; i < count; i++)
      kept.push({ tick: endTick, st: 0x80 | (key >> 8), d1: key & 0xFF, d2: 0 });

  const track = [];
  const usPerQuarter = Math.round(60000000 / bpm);
  track.push(0x00, 0xFF, 0x51, 0x03,
             (usPerQuarter >> 16) & 0xFF, (usPerQuarter >> 8) & 0xFF, usPerQuarter & 0xFF);
  const name = "Camel Groove";
  track.push(0x00, 0xFF, 0x03, name.length, ...[...name].map((c) => c.charCodeAt(0)));
  let last = 0;
  for (const e of kept) {
    track.push(...vlq(Math.max(0, e.tick - last)), e.st, e.d1, e.d2);
    last = e.tick;
  }
  track.push(0x00, 0xFF, 0x2F, 0x00);

  const out = [];
  const tag = (s) => { for (const c of s) out.push(c.charCodeAt(0)); };
  const u32 = (n) => out.push((n >> 24) & 0xFF, (n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF);
  const u16 = (n) => out.push((n >> 8) & 0xFF, n & 0xFF);
  tag("MThd"); u32(6); u16(0); u16(1); u16(PPQ);   // format 0, one track
  tag("MTrk"); u32(track.length); out.push(...track);
  return { bytes: new Uint8Array(out), notes, bpm };
}
