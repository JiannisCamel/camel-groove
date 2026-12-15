// SPDX-License-Identifier: GPL-3.0-only
// A restrained audio-reactive glow inside the FM-1 display. The firmware's
// non-black LCD pixels are composited above this canvas by index.html.
// The same analyser also drives a vivid light-organ glow behind the whole
// synthesizer panel (the panel's own rounded shape, blurred, .device::before
// in index.html, reaching only ~40-70 px past the panel edges):
// brightness pulses deeply with the bass and
// overall level (strong flare on each hit, clear fall between hits), and
// the saturated colour clearly travels cyan -> green ->
// violet -> pink -> orange as the music plays. Transitions are smoothed,
// so it breathes with the rhythm without ever strobing like a club light.
// It fades out in silence. With reduced motion, both the glow and the
// waveform stay still: a static halo and one flat waveform line.
export function startAudioVisual(analyser) {
  const canvas = document.getElementById("audio-visual");
  if (!canvas || !analyser) return;
  const ctx = canvas.getContext("2d", { alpha: true });
  if (!ctx) return;
  const root = document.body.style;
  const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  analyser.fftSize = 1024;
  analyser.smoothingTimeConstant = 0.84;
  const samples = new Uint8Array(analyser.fftSize);
  const spectrum = new Uint8Array(analyser.frequencyBinCount);
  const sampleRate = analyser.context ? analyser.context.sampleRate : 44100;
  const binHz = sampleRate / analyser.fftSize;
  const band = (lo, hi) => {
    const a = Math.max(1, Math.floor(lo / binHz));
    const b = Math.min(spectrum.length - 1, Math.ceil(hi / binHz));
    let sum = 0;
    for (let i = a; i <= b; i++) sum += spectrum[i];
    return sum / ((b - a + 1) * 255);
  };
  let width = 0, height = 0, lastFrame = 0, raf = 0;
  let level = 0, hue = 190, frame = 0, bassSlow = 0;
  if (reducedMotion) {
    // A still halo: present, but nothing pulses or changes colour.
    root.setProperty("--glow-hue", "190");
    root.setProperty("--glow-level", "0.22");
  }
  function updateGlow() {
    if (reducedMotion) return;
    analyser.getByteFrequencyData(spectrum);
    let squares = 0;
    for (let i = 0; i < samples.length; i++) {
      const v = (samples[i] - 128) / 128;
      squares += v * v;
    }
    const rms = Math.sqrt(squares / samples.length);
    const bass = band(35, 160);
    const mid = band(300, 2400);
    const high = band(4000, 9000);
    // Calibrated on real groove levels (rms ~0.05-0.12, bass band
    // ~0.08-0.20). The sustained part deliberately sits mid-range
    // (~0.4-0.7) so it never saturates into a static block; the flare
    // comes from the beat transient below. Silence is 0.
    const target = Math.min(1, Math.max(0, (rms - 0.008) * 5.5 + bass * 1.1));
    // Beat transient: bass above its own slow average is a hit landing.
    // High gain so every hit clearly flares the halo up toward full.
    bassSlow += (bass - bassSlow) * 0.06;
    const hit = Math.max(0, bass - bassSlow) * 5.0;
    const drive = Math.min(1, target + hit);
    // Deep pulse: fast attack on the hit (0.75/frame at 30 fps, so the
    // flare lands within a frame or two) and a release of 0.30/frame,
    // so between hits the light clearly falls back within ~150 ms.
    // Both are exponential smoothing, never an on/off strobe.
    level += (drive - level) * (drive > level ? 0.75 : 0.30);
    if (level < 0.004) level = 0;
    // Colour travels the full wheel while music plays — cyan, green,
    // violet, pink, orange — faster when the groove is louder, and the
    // spectral balance nudges it further (bass toward green, mids/highs
    // toward violet/pink/orange). In silence it stops where it is.
    hue = (hue + level * 1.15 + (mid + high) * 0.35) % 360;
    // Deep opacity swing so the pulse reads unmistakably: a low floor
    // and a 1.5 power curve mean the gaps between hits dip to a faint
    // wash while hits flare to near-full saturated colour — roughly a
    // 3:1 brightness ratio across each beat, still smooth, no strobe.
    root.setProperty("--glow-level", level <= 0.01 ? "0" :
      (0.05 + 0.95 * Math.pow(level, 1.5)).toFixed(3));
    // Repainting the blurred shape is the expensive part; refresh the
    // hue every other frame, still smooth at this frame rate.
    if (++frame % 2 === 0) root.setProperty("--glow-hue", hue.toFixed(1));
  }
  function resize() {
    const rect = canvas.getBoundingClientRect();
    const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
    width = rect.width; height = rect.height;
    canvas.width = Math.max(1, Math.round(width * dpr));
    canvas.height = Math.max(1, Math.round(height * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  function draw(now) {
    raf = requestAnimationFrame(draw);
    if (document.hidden || now - lastFrame < 33) return;
    lastFrame = now;
    analyser.getByteTimeDomainData(samples);
    updateGlow();
    ctx.clearRect(0, 0, width, height);
    // Jiannis, 2026-12-15: a slightly thicker line and somewhat bigger
    // waves -- a measured step up, not an exaggerated effect.
    const mid = height * 0.5, amp = height * 0.37;
    const gradient = ctx.createLinearGradient(0, 0, width, 0);
    gradient.addColorStop(0, "rgba(27,200,200,0.6)");
    gradient.addColorStop(0.48, "rgba(82,220,225,1)");
    gradient.addColorStop(1, "rgba(245,160,70,1)");
    ctx.beginPath();
    for (let i = 0; i < samples.length; i++) {
      const x = i / (samples.length - 1) * width;
      const v = (samples[i] - 128) / 128;
      const boosted = Math.sign(v) * Math.min(1, Math.abs(v) * 1.35);
      const y = mid + boosted * amp;
      if (!i) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.globalCompositeOperation = "lighter";
    ctx.lineJoin = "round";
    ctx.lineCap = "round";
    ctx.strokeStyle = gradient;
    ctx.lineWidth = Math.max(1.5, height * 0.015);
    ctx.shadowColor = "#48cfd0";
    ctx.shadowBlur = Math.max(7, height * 0.12);
    ctx.stroke();
    ctx.shadowBlur = 0;
    ctx.globalCompositeOperation = "source-over";
  }
  function drawStillWaveform() {
    ctx.clearRect(0, 0, width, height);
    ctx.beginPath();
    ctx.moveTo(0, height * 0.5);
    ctx.lineTo(width, height * 0.5);
    ctx.lineCap = "round";
    ctx.strokeStyle = "rgba(82,220,225,0.75)";
    ctx.lineWidth = Math.max(1.5, height * 0.015);
    ctx.stroke();
  }
  function onResize() {
    resize();
    if (reducedMotion) drawStillWaveform();
  }
  resize();
  window.addEventListener("resize", onResize, { passive: true });
  if (reducedMotion) drawStillWaveform();
  else raf = requestAnimationFrame(draw);
  return () => {
    cancelAnimationFrame(raf);
    window.removeEventListener("resize", onResize);
    ctx.clearRect(0, 0, width, height);
    root.setProperty("--glow-level", "0");
  };
}
