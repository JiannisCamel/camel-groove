#!/usr/bin/env python3
"""Create a new CAMEL-XOX preview by changing ONLY index.html from V7."""
from pathlib import Path
import shutil, sys, re, base64

src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('build/site-preview-2026-11-20-visual-v7')
out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path('build/site-preview-2026-11-20-visual-v8')
if not src.is_dir():
    raise SystemExit(f'Source preview not found: {src}')
if out.exists():
    raise SystemExit(f'Refusing to overwrite existing preview: {out}')
index = src / 'index.html'
if not index.is_file():
    raise SystemExit(f'Landing page not found: {index}')
html = index.read_text(encoding='utf-8')
# Remove the added oscilloscope / 16-step cards completely; keep the hero and all navigation cards intact.
html2, removed = re.subn(r'\n<section class="music-visuals"[\s\S]*?</section>\n', '\n', html, count=1)
if removed != 1:
    raise SystemExit('Expected music-visuals section was not found exactly once; nothing changed.')
# A flowing, low-contrast synth waveform as a page-wide background layer, behind all existing cards.
svg = '''<svg xmlns="http://www.w3.org/2000/svg" width="1800" height="1100" viewBox="0 0 1800 1100">
<defs>
 <linearGradient id="a" x1="0" y1="0" x2="1" y2="0"><stop stop-color="#31d9ed"/><stop offset=".52" stop-color="#438bff"/><stop offset="1" stop-color="#b17cff"/></linearGradient>
 <filter id="g"><feGaussianBlur stdDeviation="7"/></filter>
</defs>
<g fill="none" stroke-linecap="round">
 <path d="M-80 640 C100 640 100 420 250 420 S400 860 550 860 S700 510 850 510 S1000 780 1150 780 S1300 350 1450 350 S1600 650 1880 650" stroke="url(#a)" stroke-width="12" opacity=".16" filter="url(#g)"/>
 <path d="M-80 640 C100 640 100 420 250 420 S400 860 550 860 S700 510 850 510 S1000 780 1150 780 S1300 350 1450 350 S1600 650 1880 650" stroke="url(#a)" stroke-width="3" opacity=".34"/>
 <path d="M-80 720 C80 720 120 590 250 590 S420 790 560 790 S720 570 860 570 S1020 700 1160 700 S1320 500 1460 500 S1640 720 1880 720" stroke="#6adff2" stroke-width="2" opacity=".22"/>
 <path d="M-80 300 C100 300 120 190 250 190 S420 390 560 390 S720 230 860 230 S1020 360 1160 360 S1320 140 1460 140 S1640 310 1880 310" stroke="#a77cff" stroke-width="2" opacity=".18"/>
</g></svg>'''
data = base64.b64encode(svg.encode()).decode()
new_bg = f'''/* page-wide electronic waveform ambience — behind the original cards */
body:before {{ content:""; position:fixed; inset:0; z-index:-1; pointer-events:none; opacity:1;
 background-image:radial-gradient(ellipse at 14% 78%,#24d9ef18,transparent 36%),radial-gradient(ellipse at 88% 24%,#a77cff20,transparent 38%),url("data:image/svg+xml;base64,{data}");
 background-size:cover,cover,cover; background-position:center; background-repeat:no-repeat; }}'''
html2, bgcount = re.subn(r'/\* restrained technical linework:[\s\S]*?body:before\s*\{[\s\S]*?\}', lambda _: new_bg, html2, count=1)
if bgcount != 1:
    raise SystemExit('Could not locate the existing background layer; nothing changed.')
# Copy the existing preview byte-for-byte, then replace only the landing page.
shutil.copytree(src, out)
(out / 'index.html').write_text(html2, encoding='utf-8')
print(f'Created {out}')
print('Changed: index.html only (removed the two visualizer panels; added subtle full-page waveform background).')
print('Unchanged: all inner pages, emulator, installer, manuals, breaks, backup, firmware and assets.')
