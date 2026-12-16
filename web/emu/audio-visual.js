// SPDX-License-Identifier: GPL-3.0-only
// Audio-reactive visualization: a vivid light-organ glow behind the
// synthesizer panel (.device::before / .devicebox::before in index.html,
// driven by --glow-level / --glow-hue on <body>) and the waveform line
// inside the synthesizer (#audio-visual canvas).
//
// Two data sources, because one was not enough on phones (Jiannis,
// 2026-12-16: on his phone neither the glow behind nor the waveform
// inside played, even with the analyser in the audible path):
//   - the worklet measures its own output samples and sends a waveform
//     + RMS/peak/bass about 30 times a second (msg.visual). This is
//     the primary source on touch devices and the fallback everywhere
//     the analyser reads flat while sound is playing -- it cannot be
//     starved by a mobile browser's analyser handling.
//   - the AnalyserNode, primary on desktop, where it is proven.
//
// Reduced motion no longer freezes the display: the phone setting
// "remove animations" was a second way both effects could look dead.
// Instead the glow keeps one hue, pulses gently and slowly, and the
// waveform draws smaller -- present and following the music, without
// colour travel or sharp flares.
export function startAudioVisual(analyser) {
  const canvas = document.getElementById("audio-visual");
  if (!canvas) return null;
  const ctx = canvas.getContext("2d", { alpha: true });
  if (!ctx) return null;
  const root = document.body.style;
  const reducedMq = window.matchMedia("(prefers-reduced-motion: reduce)");
  let reducedMotion = reducedMq.matches;
  // Touch device? Coarse pointer, any coarse pointer (stylus phones),
  // or touch points with a phone/tablet-sized viewport (desktop-site
  // mode reports a fine pointer on some phones).
  const touchLike = () =>
    window.matchMedia("(pointer: coarse)").matches ||
    window.matchMedia("(any-pointer: coarse)").matches ||
    ((navigator.maxTouchPoints || 0) > 0 &&
     Math.min(window.innerWidth, window.innerHeight) <= 1024);
  let coarse = touchLike();
  let samples = null, spectrum = null, binHz = 43;
  if (analyser) {
    analyser.fftSize = 1024;
    analyser.smoothingTimeConstant = 0.84;
    samples = new Uint8Array(analyser.fftSize);
    spectrum = new Uint8Array(analyser.frequencyBinCount);
    binHz = (analyser.context ? analyser.context.sampleRate : 44100) / analyser.fftSize;
  }
  const band = (lo, hi) => {
    const a = Math.max(1, Math.floor(lo / binHz));
    const b = Math.min(spectrum.length - 1, Math.ceil(hi / binHz));
    let sum = 0;
    for (let i = a; i <= b; i++) sum += spectrum[i];
    return sum / ((b - a + 1) * 255);
  };
  let width = 0, height = 0, lastFrame = 0, raf = 0;
  let level = 0, hue = 190, frame = 0, bassSlow = 0;
  let worklet = null, workletAt = 0;   // latest msg.visual + when it landed
  let analyserFlatSince = 0;

  function updateGlow(rms, bass, colourEnergy) {
    // Calibrated on real groove levels (rms ~0.05-0.12).
    const target = Math.min(1, Math.max(0, (rms - 0.008) * 5.5 + bass * 1.1));
    bassSlow += (bass - bassSlow) * 0.06;
    const hit = Math.max(0, bass - bassSlow) * 5.0;
    const drive = Math.min(1, target + hit);
    // Deep pulse, smooth both ways; reduced motion: slower and capped.
    const attack = reducedMotion ? 0.18 : 0.75;
    const release = reducedMotion ? 0.08 : 0.30;
    level += (drive - level) * (drive > level ? attack : release);
    if (level < 0.004) level = 0;
    if (!reducedMotion)
      hue = (hue + level * 1.15 + colourEnergy * 0.35) % 360;
    const shown = reducedMotion ? Math.min(level, 0.55) : level;
    root.setProperty("--glow-level", shown <= 0.01 ? "0" :
      (0.05 + 0.95 * Math.pow(shown, 1.5)).toFixed(3));
    if (++frame % 2 === 0 || reducedMotion)
      root.setProperty("--glow-hue", (reducedMotion ? 190 : hue).toFixed(1));
  }
  function resize() {
    const rect = canvas.getBoundingClientRect();
    const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
    width = rect.width; height = rect.height;
    canvas.width = Math.max(1, Math.round(width * dpr));
    canvas.height = Math.max(1, Math.round(height * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }
  function drawWave(values, fromWorklet) {
    ctx.clearRect(0, 0, width, height);
    if (!width || !height || !values.length) return;
    const mid = height * 0.5;
    const amp = height * (coarse ? 0.48 : 0.37) * (reducedMotion ? 0.6 : 1);
    const gradient = ctx.createLinearGradient(0, 0, width, 0);
    gradient.addColorStop(0, coarse ? "rgba(27,220,220,0.95)" : "rgba(27,200,200,0.6)");
    gradient.addColorStop(0.48, "rgba(82,220,225,1)");
    gradient.addColorStop(1, "rgba(245,160,70,1)");
    ctx.beginPath();
    for (let i = 0; i < values.length; i++) {
      const x = values.length > 1 ? i / (values.length - 1) * width : 0;
      const v = fromWorklet ? values[i] : (values[i] - 128) / 128;
      const boosted = coarse
        ? Math.sign(v) * Math.min(1, Math.pow(Math.abs(v) * 2.4, 0.8))
        : Math.sign(v) * Math.min(1, Math.abs(v) * 1.35);
      const y = mid + boosted * amp;
      if (!i) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.globalCompositeOperation = "lighter";
    ctx.lineJoin = "round";
    ctx.lineCap = "round";
    ctx.strokeStyle = gradient;
    // Phone line, measured thinner (Jiannis, 2026-12-16: it played but
    // was far too thick): outer/core strokes ~40% narrower and their
    // glow ~45% tighter than the first working phone version -- e.g. a
    // 77px-tall portrait canvas goes 5.0/2.6px to 3.0/1.6px, a 120px
    // landscape canvas 6.6/3.6px to 4.1/2.3px. Still bolder and
    // brighter than desktop so it stays clearly visible on a phone.
    // Desktop is untouched: 1.5px floor, height * 0.015.
    ctx.lineWidth = coarse ? Math.max(3, height * 0.034) : Math.max(1.5, height * 0.015);
    ctx.shadowColor = "#48cfd0";
    ctx.shadowBlur = coarse ? Math.max(8, height * 0.15) : Math.max(7, height * 0.12);
    ctx.stroke();
    if (coarse) {
      const core = ctx.createLinearGradient(0, 0, width, 0);
      core.addColorStop(0, "rgba(190,255,255,1)");
      core.addColorStop(0.48, "rgba(220,255,255,1)");
      core.addColorStop(1, "rgba(255,214,150,1)");
      ctx.strokeStyle = core;
      ctx.lineWidth = Math.max(1.6, height * 0.019);
      ctx.shadowBlur = Math.max(4, height * 0.075);
      ctx.stroke();
    }
    ctx.shadowBlur = 0;
    ctx.globalCompositeOperation = "source-over";
  }
  function draw(now) {
    raf = requestAnimationFrame(draw);
    if (document.hidden || now - lastFrame < 33) return;
    lastFrame = now;
    // A stale or zero canvas box (rotation, fullscreen, browser chrome
    // showing/hiding) must never leave the waveform invisible.
    const rect = canvas.getBoundingClientRect();
    if (Math.abs(rect.width - width) > 2 || Math.abs(rect.height - height) > 2)
      resize();
    const workletFresh = worklet && now - workletAt < 200;
    let analyserPeak = 0, analyserRms = 0;
    if (analyser) {
      analyser.getByteTimeDomainData(samples);
      let squares = 0;
      for (let i = 0; i < samples.length; i++) {
        const v = (samples[i] - 128) / 128;
        squares += v * v;
        if (Math.abs(v) > analyserPeak) analyserPeak = Math.abs(v);
      }
      analyserRms = Math.sqrt(squares / samples.length);
    }
    // Analyser flat while the worklet hears sound: trust the worklet.
    if (workletFresh && worklet.peak > 0.02 && analyserPeak < 0.004) {
      if (!analyserFlatSince) analyserFlatSince = now;
    } else analyserFlatSince = 0;
    const useWorklet = workletFresh &&
      (coarse || !analyser || (analyserFlatSince && now - analyserFlatSince > 250));
    if (useWorklet) {
      // bass from the worklet is an RMS of a ~140 Hz one-pole; scale it
      // into the same range the spectrum band gave the glow before.
      updateGlow(worklet.rms, Math.min(0.35, worklet.bass * 2.2), worklet.rms);
      drawWave(worklet.wave, true);
    } else if (analyser) {
      analyser.getByteFrequencyData(spectrum);
      updateGlow(analyserRms, band(35, 160), band(300, 2400) + band(4000, 9000));
      drawWave(samples, false);
    } else if (workletFresh) {
      updateGlow(worklet.rms, Math.min(0.35, worklet.bass * 2.2), worklet.rms);
      drawWave(worklet.wave, true);
    }
  }
  function onResize() { coarse = touchLike(); resize(); }
  function onReduced() { reducedMotion = reducedMq.matches; }
  resize();
  window.addEventListener("resize", onResize, { passive: true });
  window.addEventListener("orientationchange", onResize, { passive: true });
  if (window.visualViewport)
    window.visualViewport.addEventListener("resize", onResize, { passive: true });
  const ro = typeof ResizeObserver !== "undefined" ? new ResizeObserver(onResize) : null;
  if (ro) ro.observe(canvas);
  if (reducedMq.addEventListener) reducedMq.addEventListener("change", onReduced);
  raf = requestAnimationFrame(draw);
  return {
    // Called from the worklet frame handler (~30/s). If rAF is being
    // throttled (some mobile browsers pause it during touch/scroll),
    // draw straight from here so the display never freezes mid-play.
    push(visual) {
      if (!visual || !visual.wave) return;
      worklet = visual;
      workletAt = performance.now();
      if (!document.hidden && performance.now() - lastFrame > 120)
        draw(performance.now());
    },
    stop() {
      cancelAnimationFrame(raf);
      window.removeEventListener("resize", onResize);
      window.removeEventListener("orientationchange", onResize);
      if (window.visualViewport)
        window.visualViewport.removeEventListener("resize", onResize);
      if (ro) ro.disconnect();
      if (reducedMq.removeEventListener) reducedMq.removeEventListener("change", onReduced);
      ctx.clearRect(0, 0, width, height);
      root.setProperty("--glow-level", "0");
    },
  };
}
