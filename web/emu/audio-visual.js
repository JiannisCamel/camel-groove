// SPDX-License-Identifier: GPL-3.0-only
// A restrained audio-reactive glow inside the FM-1 display. The firmware's
// non-black LCD pixels are composited above this canvas by index.html.
export function startAudioVisual(analyser) {
  const canvas = document.getElementById("audio-visual");
  if (!canvas || !analyser) return;
  const ctx = canvas.getContext("2d", { alpha: true });
  if (!ctx) return;
  analyser.fftSize = 1024;
  analyser.smoothingTimeConstant = 0.84;
  const samples = new Uint8Array(analyser.fftSize);
  let width = 0, height = 0, lastFrame = 0, raf = 0;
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
    ctx.clearRect(0, 0, width, height);
    const mid = height * 0.5, amp = height * 0.31;
    const gradient = ctx.createLinearGradient(0, 0, width, 0);
    gradient.addColorStop(0, "rgba(27,190,190,0.35)");
    gradient.addColorStop(0.48, "rgba(82,205,210,0.95)");
    gradient.addColorStop(1, "rgba(238,151,68,0.95)");
    ctx.beginPath();
    for (let i = 0; i < samples.length; i++) {
      const x = i / (samples.length - 1) * width;
      const y = mid + (samples[i] - 128) / 128 * amp;
      if (!i) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.globalCompositeOperation = "lighter";
    ctx.strokeStyle = gradient;
    ctx.lineWidth = Math.max(1.2, height * 0.012);
    ctx.shadowColor = "#48cfd0";
    ctx.shadowBlur = Math.max(5, height * 0.09);
    ctx.stroke();
    ctx.shadowBlur = 0;
    ctx.globalCompositeOperation = "source-over";
  }
  resize();
  window.addEventListener("resize", resize, { passive: true });
  raf = requestAnimationFrame(draw);
  return () => {
    cancelAnimationFrame(raf);
    window.removeEventListener("resize", resize);
    ctx.clearRect(0, 0, width, height);
  };
}
