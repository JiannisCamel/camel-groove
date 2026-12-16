// SPDX-License-Identifier: GPL-3.0-only
// The emulator visualization must play on a phone even when the
// AnalyserNode reads flat (mobile browsers) and reduced motion is on:
// the worklet's own output measurement drives glow + waveform.
//   node tests/host/audio_visual_test.mjs
import assert from "node:assert";

let rafCb = null;
let clockMs = 1000;
Object.defineProperty(globalThis, "performance", {
  value: { now: () => clockMs }, configurable: true });
const strokes = [];
const ctx = {
  clearRect() {}, beginPath() {}, moveTo() {}, lineTo() {},
  createLinearGradient() { return { addColorStop() {} }; },
  stroke() { strokes.push(this.lineWidth); },
  setTransform() {},
};
const canvas = {
  width: 0, height: 0,
  getContext: () => ctx,
  getBoundingClientRect: () => ({ width: 380, height: 120 }),
};
const style = { props: {}, setProperty(k, v) { this.props[k] = v; } };
globalThis.document = {
  hidden: false,
  body: { style },
  getElementById: (id) => (id === "audio-visual" ? canvas : null),
};
globalThis.window = {
  innerWidth: 390, innerHeight: 844, devicePixelRatio: 2,
  matchMedia: (q) => ({
    matches: q.includes("reduced-motion") || q.includes("coarse"),
    addEventListener() {}, removeEventListener() {},
  }),
  addEventListener() {}, removeEventListener() {},
};
Object.defineProperty(globalThis, "navigator", { value: { maxTouchPoints: 5 }, configurable: true });
globalThis.requestAnimationFrame = (cb) => { rafCb = cb; return 1; };
globalThis.cancelAnimationFrame = () => { rafCb = null; };

// A flat analyser, as on Jiannis's phone: silence bytes, no spectrum.
const analyser = {
  fftSize: 0, smoothingTimeConstant: 0, frequencyBinCount: 512,
  context: { sampleRate: 44100 },
  getByteTimeDomainData(a) { a.fill(128); },
  getByteFrequencyData(a) { a.fill(0); },
};

const { startAudioVisual } = await import("../../web/emu/audio-visual.js");
const visual = startAudioVisual(analyser);
assert.ok(visual && visual.push, "visual handle returned");

// Worklet hears a loud groove; push it and run frames.
const wave = new Float32Array(96);
for (let i = 0; i < 96; i++) wave[i] = Math.sin(i / 6) * 0.4;
let now = 1000; clockMs = now;
for (let f = 0; f < 12; f++) {
  clockMs = now;
  visual.push({ wave, rms: 0.09, bass: 0.06, peak: 0.45 });
  const cb = rafCb; rafCb = null;
  cb(clockMs = now += 40);
}
const level = parseFloat(style.props["--glow-level"] || "0");
assert.ok(level > 0.15, `glow level follows worklet audio despite flat analyser + reduced motion: ${level}`);
assert.strictEqual(style.props["--glow-hue"], "190.0", "reduced motion: hue stays still");
assert.ok(strokes.length >= 12, `waveform strokes drawn: ${strokes.length}`);
assert.ok(Math.max(...strokes) >= 4, `phone waveform line, bold but thinned at Jiannis's eye: ${Math.max(...strokes)}`);

// Silence from the worklet: the glow falls back toward zero.
for (let f = 0; f < 60; f++) {
  clockMs = now;
  visual.push({ wave: new Float32Array(96), rms: 0, bass: 0, peak: 0 });
  const cb = rafCb; rafCb = null;
  cb(clockMs = now += 40);
}
assert.ok(parseFloat(style.props["--glow-level"] || "0") < 0.05, "glow fades in silence");
visual.stop();
console.log("audio-visual: worklet feed drives glow+waveform on phone (flat analyser, reduced motion)");
