#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the CAMEL GROOVE publication site (static output for the configured hosting provider):

  index.html                  CAMEL GROOVE landing page, install, manual, emulator and project tools
  emu/                        CAMEL GROOVE in the browser (web/emu: build/emu, from web/emu/build.sh), with the screen reader
                              (words.js, words/ below, and fm1-reader's voice in emu/reader/)
  install/index.html          the web installer (web/x0x_installer.html, with fm1pkg.js, fm1ota.js
                              and the package's metadata inlined; Chrome or Edge, Web MIDI)
  mirror/index.html           the FM-1 screen mirrored large on the computer (web/mirror/)
  backup/index.html           the project to a file and back (web/backup/index.html; Chrome or Edge, Web MIDI)
  manual/index.html          the CAMEL GROOVE user guide (tools/manual_html.py, from docs/CAMEL-XOX_USER_GUIDE.md)
  new/index.html, img/new/    what's new in each version (the same, from docs/NEW.md)
  firmware/x0x-VERSION.fwsc   the package the installer writes; also the download
  licenses/                   GPL, MIT and font license notices

  tools/make_pages.py build/x0x-0.1-beta.fwsc 0.1-beta OUT_DIR

The package must be a release build (./build.sh --release X.Y-beta) and the VERSION argument must
match it exactly: the package identity (FM-1_302 from 0.2.45; legacy FM-1_9XXYYZZ before), the version string baked into
build/emu/x0x.wasm, the visible emulator version, the manuals and docs/NEW.md are all checked
against VERSION and any mismatch aborts (fail-closed) instead of labelling one version's
firmware/emulator/manuals as another's."""
import html
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import uuid
from pathlib import Path
from urllib.parse import urlsplit

SRC = Path(__file__).resolve().parents[1]
BUILD_ROOT = (SRC / "build").resolve()
SITE_MARKER = ".camel-xox-generated-site"
SITE_MARKER_CONTENT = "CAMEL-XOX generated publication output; safe to replace.\n"  # marker kept: old generated dirs must stay recognised
PRODUCTION_VERSION = "0.2.45-beta"  # the production release; anything else built here is a draft preview
EMU_FILES = ("index.html", "worklet.js", "words.js", "audio-visual.js",
             "project-transfer.js", "midi-sync.js", "fm1-blue.jpg", "x0x.wasm")  # allowlist: build/emu junk stays out
PRODUCTION_HOSTNAME = "camel-x0x.netlify.app"
GOATCOUNTER_ENDPOINT = "https://camelgroove.goatcounter.com/count"
# Private, anonymous statistics for Jiannis only (no public counter): pageviews on the
# homepage/installer/emulator/manuals, plus download/install events. GoatCounter uses
# no cookies; we send no names, device serials or project data. The script is loaded
# only on the production hostname, so Netlify drafts and localhost never pollute the
# numbers. Events fired before count.js arrives are queued and flushed on load.
ANALYTICS_SNIPPET = """<script>
(function () {
  var queue = [];
  function send(name) {
    if (window.goatcounter && window.goatcounter.count) {
      window.goatcounter.count({ path: name, title: name, referrer: "", event: true, no_session: true });
      return true;
    }
    return false;
  }
  window.camelGrooveCount = function (name) {
    if (location.hostname !== "__PRODUCTION_HOSTNAME__") return;
    if (!send(name)) queue.push(name);
  };
  document.addEventListener("click", function (e) {
    var a = e.target.closest && e.target.closest("[data-camel-download]");
    if (a) window.camelGrooveCount("download-" + a.getAttribute("data-camel-download"));
  });
  if (location.hostname !== "__PRODUCTION_HOSTNAME__") return;
  var script = document.createElement("script");
  script.async = true;
  script.src = "https://gc.zgo.at/count.js";
  script.dataset.goatcounter = "__GOATCOUNTER_ENDPOINT__";
  script.onload = function () { queue.splice(0).forEach(send); };
  document.head.appendChild(script);
})();
</script>
""".replace("__PRODUCTION_HOSTNAME__", PRODUCTION_HOSTNAME).replace("__GOATCOUNTER_ENDPOINT__", GOATCOUNTER_ENDPOINT)


def add_analytics_html(page, label):
    """Insert the analytics snippet once, immediately before </body>."""
    if GOATCOUNTER_ENDPOINT in page:
        raise SystemExit(f"{label}: analytics snippet already present")
    if page.count("</body>") != 1:
        raise SystemExit(f"{label}: expected exactly one </body> for analytics")
    return page.replace("</body>", ANALYTICS_SNIPPET + "</body>", 1)


def add_analytics_file(path):
    path.write_text(add_analytics_html(path.read_text(encoding="utf-8"), str(path)), encoding="utf-8")


def expected_identity(version):
    """The package identity a release build of `version` carries (tools/build.py --release).

    Camel Groove has its own fixed identity, FM-1_302, from 0.2.45 on. Older releases keep
    the historical version-coded FM-1_9XXYYZZ identity.
    """
    m = re.fullmatch(r"(\d{1,2})\.(\d{1,2})(?:\.(\d{1,2}))?(-[A-Za-z0-9]+)?", version)
    if not m:
        raise SystemExit(f"version {version!r}: use X.Y[.Z][-suffix], up to two digits each")
    version_tuple = (int(m[1]), int(m[2]), int(m[3] or 0))
    return "FM-1_302" if version_tuple >= (0, 2, 45) else "FM-1_9%02d%02d%02d" % version_tuple


def check_wasm_version(wasm, version):
    """Fail unless the emulator wasm was built with exactly this X0X_VERSION."""
    want = b"CAMEL GROOVE " + version.upper().encode()
    if not re.search(re.escape(want) + rb"(?![0-9A-Za-z.-])", wasm):
        raise SystemExit(
            f"build/emu/x0x.wasm does not carry {want.decode()!r}: it was built for another "
            f"version (or DEV); rebuild it with X0X_VERSION={version} sh web/emu/build.sh")


def is_junk(name):
    """Editor/OS/build junk that must never reach the published site (source files stay put)."""
    return (name in (".DS_Store", "Thumbs.db", "__pycache__") or name.startswith("._")
            or name.endswith(("~", ".swp", ".tmp", ".pyc", ":Zone.Identifier"))
            or ".bak" in name or ".pre_" in name)


def _ignore_junk(_dir, names):
    return [n for n in names if is_junk(n)]
sys.path.insert(0, str(SRC / "web"))
from make_site import product_of, strip_module  # noqa: E402  (Felucca's: the package format)

def source_repo_url():
    """Return the configured CAMEL GROOVE source URL, or None until our repo exists."""
    value = os.environ.get("CAMEL_XOX_REPO_URL", "").strip()
    if not value:
        return None
    parsed = urlsplit(value)
    # Only accept a plain GitHub repository URL. Never render arbitrary HTML/URLs.
    if (parsed.scheme != "https" or parsed.netloc.lower() != "github.com"
            or parsed.username or parsed.password or parsed.query or parsed.fragment
            or not re.fullmatch(r"/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/?", parsed.path)):
        raise SystemExit("CAMEL_XOX_REPO_URL must be https://github.com/OWNER/REPOSITORY")
    return value.rstrip("/")

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CAMEL GROOVE by JiannisCamel · FM-1 Groovebox</title>
<meta name="description" content="CAMEL GROOVE by JiannisCamel: an 808 drum machine, 303 A acid bassline, dedicated Synth 1 bass, Synth 2 VA/FM/PLUCK synth and SYNTH 3 preset synth for the M-VAVE FM-1. Techno meets rebetiko.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow:wght@400;500;600;700&family=Barlow+Semi+Condensed:wght@600;700&display=swap">
<style>
:root { color-scheme:dark; --ink:#f4f8ff; --muted:#b9c8da; --cyan:#43e4ee; --blue:#438bff; --purple:#ae83ff; --line:#42617b; }
* { box-sizing:border-box; }
html { background:#080d18; }
body {
 margin:0; padding:28px clamp(14px,3vw,48px) 70px; color:var(--ink);
 background:radial-gradient(ellipse at 0% 0%,#07556a 0,transparent 38rem),radial-gradient(ellipse at 100% 8%,#44236f 0,transparent 40rem),radial-gradient(ellipse at 65% 100%,#102f61 0,transparent 42rem),linear-gradient(135deg,#070c16,#101a2c 52%,#090f20);
 font:400 17px/1.6 "Barlow","Helvetica Neue",Arial,sans-serif; position:relative; isolation:isolate;
}
/* page-wide electronic waveform ambience — behind the original cards */
body:before { content:""; position:fixed; inset:0; z-index:-1; pointer-events:none; opacity:1;
 background-image:radial-gradient(ellipse at 14% 78%,#24d9ef18,transparent 36%),radial-gradient(ellipse at 88% 24%,#a77cff20,transparent 38%),url("data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHdpZHRoPSIxODAwIiBoZWlnaHQ9IjExMDAiIHZpZXdCb3g9IjAgMCAxODAwIDExMDAiPgo8ZGVmcz4KIDxsaW5lYXJHcmFkaWVudCBpZD0iYSIgeDE9IjAiIHkxPSIwIiB4Mj0iMSIgeTI9IjAiPjxzdG9wIHN0b3AtY29sb3I9IiMzMWQ5ZWQiLz48c3RvcCBvZmZzZXQ9Ii41MiIgc3RvcC1jb2xvcj0iIzQzOGJmZiIvPjxzdG9wIG9mZnNldD0iMSIgc3RvcC1jb2xvcj0iI2IxN2NmZiIvPjwvbGluZWFyR3JhZGllbnQ+CiA8ZmlsdGVyIGlkPSJnIj48ZmVHYXVzc2lhbkJsdXIgc3RkRGV2aWF0aW9uPSI3Ii8+PC9maWx0ZXI+CjwvZGVmcz4KPGcgZmlsbD0ibm9uZSIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIj4KIDxwYXRoIGQ9Ik0tODAgNjQwIEMxMDAgNjQwIDEwMCA0MjAgMjUwIDQyMCBTNDAwIDg2MCA1NTAgODYwIFM3MDAgNTEwIDg1MCA1MTAgUzEwMDAgNzgwIDExNTAgNzgwIFMxMzAwIDM1MCAxNDUwIDM1MCBTMTYwMCA2NTAgMTg4MCA2NTAiIHN0cm9rZT0idXJsKCNhKSIgc3Ryb2tlLXdpZHRoPSIxMiIgb3BhY2l0eT0iLjE2IiBmaWx0ZXI9InVybCgjZykiLz4KIDxwYXRoIGQ9Ik0tODAgNjQwIEMxMDAgNjQwIDEwMCA0MjAgMjUwIDQyMCBTNDAwIDg2MCA1NTAgODYwIFM3MDAgNTEwIDg1MCA1MTAgUzEwMDAgNzgwIDExNTAgNzgwIFMxMzAwIDM1MCAxNDUwIDM1MCBTMTYwMCA2NTAgMTg4MCA2NTAiIHN0cm9rZT0idXJsKCNhKSIgc3Ryb2tlLXdpZHRoPSIzIiBvcGFjaXR5PSIuMzQiLz4KIDxwYXRoIGQ9Ik0tODAgNzIwIEM4MCA3MjAgMTIwIDU5MCAyNTAgNTkwIFM0MjAgNzkwIDU2MCA3OTAgUzcyMCA1NzAgODYwIDU3MCBTMTAyMCA3MDAgMTE2MCA3MDAgUzEzMjAgNTAwIDE0NjAgNTAwIFMxNjQwIDcyMCAxODgwIDcyMCIgc3Ryb2tlPSIjNmFkZmYyIiBzdHJva2Utd2lkdGg9IjIiIG9wYWNpdHk9Ii4yMiIvPgogPHBhdGggZD0iTS04MCAzMDAgQzEwMCAzMDAgMTIwIDE5MCAyNTAgMTkwIFM0MjAgMzkwIDU2MCAzOTAgUzcyMCAyMzAgODYwIDIzMCBTMTAyMCAzNjAgMTE2MCAzNjAgUzEzMjAgMTQwIDE0NjAgMTQwIFMxNjQwIDMxMCAxODgwIDMxMCIgc3Ryb2tlPSIjYTc3Y2ZmIiBzdHJva2Utd2lkdGg9IjIiIG9wYWNpdHk9Ii4xOCIvPgo8L2c+PC9zdmc+");
 background-size:cover,cover,cover; background-position:center; background-repeat:no-repeat; }
main { width:100%; max-width:112rem; margin:0 auto; }
.hero {
 position:relative; isolation:isolate; overflow:hidden; display:grid; grid-template-columns:minmax(0, .78fr) minmax(420px,1.22fr); align-items:center; gap:clamp(18px,3vw,52px);
 min-height:390px; padding:clamp(24px,3.2vw,48px); margin:0 0 24px; border:1px solid #43d9e899; border-radius:24px;
 background:linear-gradient(112deg,#081a2beF 0%,#101b35ed 53%,#21183bed 100%),url("img/camelxox-visual.svg") center/cover;
 box-shadow:0 24px 70px #0008,inset 0 0 55px #43d9e817;
}
.hero:before { content:""; position:absolute; inset:0; z-index:-1; pointer-events:none; background:radial-gradient(ellipse at 15% 85%,#43e4ee2b,transparent 42%),radial-gradient(ellipse at 88% 12%,#ae83ff38,transparent 40%); }
.hero:after { content:""; position:absolute; left:0; right:0; bottom:0; height:3px; background:linear-gradient(90deg,var(--cyan),var(--blue),var(--purple),var(--cyan)); box-shadow:0 0 20px #43e4ee88; }
.hero-copy { position:relative; z-index:1; }
h1 { margin:0 0 18px; font:700 clamp(3.2rem,6vw,6.2rem)/.94 "Barlow Semi Condensed","Barlow",sans-serif; letter-spacing:.015em; background:linear-gradient(100deg,#fff 8%,#b7eaff 46%,#c5aaff 88%); -webkit-background-clip:text; background-clip:text; color:transparent; filter:drop-shadow(0 8px 26px #43d9e833); }
.kicker { color:var(--cyan); text-transform:uppercase; letter-spacing:.2em; font-size:.82rem; font-weight:700; margin:0 0 10px; }
.tagline { margin:0 0 24px; max-width:32rem; color:#e4edf8; font-size:clamp(1.2rem,2vw,1.75rem); line-height:1.25; font-weight:600; }
.parts { display:flex; flex-wrap:wrap; gap:9px; max-width:34rem; }
.parts span { border:1px solid #55dff0cc; border-radius:999px; padding:9px 15px; background:linear-gradient(120deg,#12445bcc,#30214dcc); color:#f3fcff; font-size:.98rem; font-weight:700; letter-spacing:.035em; box-shadow:inset 0 1px #ffffff20,0 0 16px #43d9e81c; text-shadow:0 0 10px #43d9e855; }
.parts span.rebetiko { border-color:#ffb35c; background:linear-gradient(120deg,#8a4308e6,#c2660ae6); color:#fff6e8; box-shadow:inset 0 1px #ffffff33,0 0 18px #f0a04366; text-shadow:0 0 10px #f0a04388; }
.parts span:nth-child(4n+1) { color:#e879ff; }
.parts span:nth-child(4n+3) { color:#4dff9d; }
.parts span:nth-child(4n+4) { color:#ffe94d; }
.status strong { color:#ffe94d; text-shadow:0 0 12px #ffdf0088; }
.brand-mark { position:absolute; top:20px; right:22px; width:clamp(66px,7vw,100px); height:auto; object-fit:contain; z-index:2; filter:drop-shadow(0 0 18px #43d9e899); }
.hero-visual { display:flex; align-items:center; justify-content:center; min-width:0; min-height:330px; position:relative; overflow:visible; }
.hero-visual:before { content:""; position:absolute; width:92%; aspect-ratio:1; border-radius:50%; background:radial-gradient(circle,#43d9e82c 0,#438bff18 44%,transparent 70%); filter:blur(8px); }
.hero-image { position:relative; display:block; width:min(125%,900px); max-width:none; height:clamp(320px,38vw,500px); object-fit:contain; margin:0; transform:scale(1.22); filter:drop-shadow(0 28px 42px #000e) drop-shadow(0 0 24px #43d9e855); }

/* CAMEL GROOVE music visualizer: oscilloscope traces, spectrum and 16-step sequencer */
.music-visuals { position:relative; display:grid; grid-template-columns:1.45fr 1fr; gap:16px; margin:0 0 22px; padding:18px; overflow:hidden; border:1px solid #4bddec88; border-radius:18px; background:linear-gradient(115deg,#071b2beF,#101c35f2 52%,#211638f2); box-shadow:0 18px 44px #0007,inset 0 0 38px #40ddeb12; }
.music-visuals:before { content:""; position:absolute; inset:0; pointer-events:none; background:radial-gradient(ellipse at 15% 45%,#00d9ff20,transparent 45%),radial-gradient(ellipse at 90% 30%,#a45cff25,transparent 48%); }
.visual-block { position:relative; min-width:0; border:1px solid #5adbea44; border-radius:12px; padding:12px 14px; background:#0713219c; }
.visual-label { display:flex; justify-content:space-between; gap:12px; margin:0 0 8px; color:#dffaff; font-size:.78rem; font-weight:700; letter-spacing:.16em; text-transform:uppercase; }
.visual-label span:last-child { color:#7eeaf4; letter-spacing:.08em; }
.scope-svg { display:block; width:100%; height:108px; overflow:visible; }
.scope-grid { stroke:#5b9fb522; stroke-width:1; }
.scope-wave { fill:none; stroke:#4be8f1; stroke-width:2.5; stroke-linecap:round; filter:drop-shadow(0 0 5px #3deaff); }
.scope-wave.alt { stroke:#ae83ff; stroke-width:1.8; opacity:.88; filter:drop-shadow(0 0 5px #a66dff); }
.scope-wave.third { stroke:#4e94ff; stroke-width:1.6; opacity:.75; }
.step-grid { display:grid; grid-template-columns:repeat(16,minmax(0,1fr)); gap:5px; align-items:end; height:88px; padding:5px 0 2px; }
.step { height:var(--h); min-height:10px; border-radius:4px 4px 2px 2px; background:linear-gradient(180deg,#a98aff,#477fff 55%,#27d9ed); box-shadow:0 0 10px #49dff055; opacity:var(--o); }
.step:nth-child(4n+1),.step:nth-child(4n+3) { background:linear-gradient(180deg,#62f4e6,#168ab9); }
.step:nth-child(4n+2) { background:linear-gradient(180deg,#c49aff,#784bcb); }
.step:nth-child(4n) { background:linear-gradient(180deg,#75aaff,#3458b7); }
.step-legend { display:flex; justify-content:space-between; color:#a9c1d8; font-size:.72rem; margin-top:8px; }
.visual-caption { position:relative; grid-column:1/-1; display:flex; justify-content:space-between; flex-wrap:wrap; gap:8px 18px; padding:2px 3px 0; color:#b8cee3; font-size:.78rem; letter-spacing:.07em; }
.visual-caption b { color:#72eaf2; font-weight:700; }
@media(max-width:760px) { .music-visuals { grid-template-columns:1fr; padding:12px; gap:10px; } .visual-caption { grid-column:auto; } }

@media (prefers-reduced-motion: reduce) { .ways > a,.ways .card { transition:none; } .ways > a:hover,.ways .card:hover { transform:none; } }
/* EL/EN switch: both languages are in the page, one is shown */
.lang-el { display:none !important; }
body.el .lang-el { display:revert !important; }
body.el .lang-en { display:none !important; }
.lang-switch { display:flex; justify-content:flex-end; gap:6px; margin:0 0 14px; }
.lang-switch button { font:700 .9rem "Barlow",sans-serif; color:var(--muted); background:#101c35cc; border:1px solid #49627f; border-radius:999px; padding:6px 16px; cursor:pointer; }
.lang-switch button[aria-pressed="true"] { color:#06202b; background:var(--cyan); border-color:var(--cyan); }
.listen { display:flex; flex-wrap:wrap; align-items:center; gap:14px 22px; border:1px solid #43d9e866; border-radius:14px; padding:16px 20px; margin:0 0 20px; background:linear-gradient(100deg,#123344e8,#1b2039e8 62%,#2b1d40e8); box-shadow:0 12px 32px #0004; }
.listen strong { font:700 1.3rem "Barlow Semi Condensed","Barlow",sans-serif; color:#fff; }
.listen .track { color:var(--cyan); font-weight:700; letter-spacing:.04em; }
.listen audio { flex:1 1 280px; min-width:240px; }
.listen span.note { color:#b9c8da; font-size:.95rem; }
.screens { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:14px; margin:0 0 2rem; }
.screens figure { margin:0; border:1px solid #49627f; border-radius:14px; padding:14px; background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); text-align:center; }
.screens img { width:min(100%,240px); height:auto; border-radius:8px; image-rendering:pixelated; }
.screens figcaption { margin-top:10px; color:#d0deef; font-size:.98rem; }
.screens figcaption b { color:#fff; }
.changed { border:1px solid #49627f; border-radius:14px; padding:14px 18px; margin:0 0 1.4rem; background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); }
.changed h2 { margin:0 0 10px; font:700 1.5rem "Barlow Semi Condensed","Barlow",sans-serif; color:#fff; }
.changed ul { margin:0; padding-left:1.2rem; color:#d0deef; }
.changed li { margin:3px 0; }
.changed-more { margin:8px 0 0; font-size:.95rem; }
.changed b.ver { color:var(--cyan); }
@media(max-width:760px) { .screens { grid-template-columns:1fr; } }
.status { border:1px solid #43d9e866; border-left:4px solid var(--cyan); background:linear-gradient(100deg,#123344e8,#1b2039e8 62%,#2b1d40e8); border-radius:12px; padding:13px 18px; margin:0 0 20px; box-shadow:0 12px 32px #0004; color:#dce9f8; }
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:14px; margin:0 0 2rem; }
.ways > a,.ways .card { display:block; min-width:0; text-decoration:none; color:var(--ink); background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); border:1px solid #49627f; border-radius:14px; padding:18px 21px; box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; transition:transform .18s,border-color .18s,box-shadow .18s; position:relative; overflow:hidden; }
.ways > a:before,.ways .card:before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--cyan),var(--blue),var(--purple)); }
.ways > a:hover,.ways .card:hover { transform:translateY(-3px); border-color:var(--cyan); box-shadow:0 16px 34px #0006,0 0 20px #43d9e81c; }
.ways a:focus-visible,a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
.ways strong { display:block; margin-bottom:5px; font:700 1.35rem "Barlow Semi Condensed","Barlow",sans-serif; color:#ffffff; text-shadow:0 0 14px #43d9e833; }
.ways span { color:#d0deef; font-size:1rem; }
.emu-head { display:flex; align-items:center; gap:16px; margin-bottom:8px; }
.emu-icon { width:118px; height:74px; object-fit:contain; flex:0 0 auto; border:1px solid #43d9e877; border-radius:12px; background:radial-gradient(circle at 50% 60%,#12445b99,#0a1428 75%); padding:4px; filter:drop-shadow(0 6px 14px #000a) drop-shadow(0 0 12px #43d9e855); }
.emu-title { display:block; min-width:0; }
.emu-kicker { display:block; color:var(--cyan) !important; font-size:.82rem !important; font-weight:700; letter-spacing:.22em; text-transform:uppercase; margin-bottom:2px; }
.emu-title strong { margin-bottom:0; }
.donate-links { display:flex; flex-wrap:wrap; gap:10px; margin-top:12px; }
.donate-links a { display:inline-block; padding:9px 18px; border-radius:999px; border:1px solid #ffb35c99; background:linear-gradient(120deg,#8a430866,#2b1d40cc); color:#fff3e0 !important; font-weight:700; text-decoration:none; box-shadow:0 6px 16px #0005,inset 0 1px #ffffff22; }
.donate-links a:hover { border-color:#ffb35c; box-shadow:0 8px 20px #0006,0 0 16px #f0a04344; }
/* warm lively heading colours, balanced cycle, readable on dark */
/* card headings below (Support / Install / Backup / FM-1 screen …):
   strong fluorescent glow, clearly coloured, same family */
.ways > *:nth-child(4n+1) strong { color:#ff4dff; text-shadow:0 0 10px #ff00e6cc,0 0 24px #d946ef99; }
.ways > *:nth-child(4n+2) strong { color:#4dd2ff; text-shadow:0 0 10px #00bfffcc,0 0 24px #438bff99; }
.ways > *:nth-child(4n+3) strong { color:#39ff8e; text-shadow:0 0 10px #00ff77cc,0 0 24px #22ff8899; }
.ways > *:nth-child(4n+4) strong { color:#fff01f; text-shadow:0 0 10px #ffe600cc,0 0 24px #ffdf0099; }
/* donation is a normal half-width card under the emulator (not a long
   full-width strip), sized to its content */
.ways .donate { grid-column:auto; align-self:start; }
.ways .donate strong { color:#ff9d2e; text-shadow:0 0 10px #ff8c00cc,0 0 24px #f0a04399; }
.listen strong { color:#4dff9d; text-shadow:0 0 16px #22ff8899; }
.changed h2,.screens h2 { color:#e879ff; text-shadow:0 0 16px #d946ef99; }
.screens figure:nth-child(4n+1) figcaption b { color:#e879ff; text-shadow:0 0 12px #d946ef88; }
.screens figure:nth-child(4n+2) figcaption b { color:#93ccff; }
.screens figure:nth-child(4n+3) figcaption b { color:#4dff9d; text-shadow:0 0 12px #22ff8888; }
.screens figure:nth-child(4n+4) figcaption b { color:#ffe94d; text-shadow:0 0 12px #ffdf0088; }
.changed .ver { color:#ffe94d; text-shadow:0 0 12px #ffdf0088; }
.faq { border:1px solid #49627f; border-radius:14px; padding:18px 21px; margin:0 0 2rem; background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); }
.faq h2 { margin:0 0 10px; font:700 1.5rem "Barlow Semi Condensed","Barlow",sans-serif; color:#4dff9d; text-shadow:0 0 16px #22ff8899; }
.faq details { border-top:1px solid #49627f66; padding:10px 0; }
.faq details:first-of-type { border-top:0; }
.faq summary { cursor:pointer; font-weight:700; color:#e879ff; text-shadow:0 0 12px #d946ef66; }
.faq details:nth-of-type(3n+2) summary { color:#4dff9d; text-shadow:0 0 12px #22ff8866; }
.faq details:nth-of-type(3n) summary { color:#ffe94d; text-shadow:0 0 12px #ffdf0066; }
.faq summary:hover { color:var(--cyan); }
.faq p { margin:8px 0 2px; color:#d0deef; }


.ways .card { border-color:#806ab5aa; }
.ways .card a { color:var(--cyan); text-decoration:none; }
/* heading links (Install) keep the fluorescent heading colour, underlined
   so they still read as links; body links stay blue */
.ways .card strong a:not(.new) { color:inherit; text-shadow:inherit; text-decoration:underline; text-decoration-thickness:2px; text-underline-offset:4px; }
.ways .card a.new { font:500 .92rem "Barlow",sans-serif; margin-left:.5rem; color:#d5c7ff; }
p.small { color:#aebbd0; font-size:.88rem; margin-top:1.7rem; padding:16px 18px; border-top:1px solid #43d9e844; }
.video { position:relative; aspect-ratio:16/9; max-width:100%; margin:1.5rem 0; border-radius:12px; overflow:hidden; background:#000; }
.video iframe { position:absolute; inset:0; width:100%; height:100%; border:0; }
a { color:var(--cyan); }
@media(max-width:760px) { body { padding:16px 12px 44px; } .hero { grid-template-columns:1fr; gap:8px; padding:74px 19px 22px; min-height:0; } .hero-copy { text-align:center; } .tagline { margin-left:auto; margin-right:auto; } .parts { justify-content:center; margin:auto; } .hero-visual { min-height:250px; } .hero-image { width:min(112%,680px); height:clamp(260px,68vw,390px); transform:scale(1.04); } .brand-mark { top:12px; right:14px; width:62px; } .ways { grid-template-columns:1fr; gap:12px; } }
</style>

<style>
/* CAMEL GROOVE blue FM-1 hero photo (transparent cutout, slight diagonal like the old hero) */
@media (min-width: 761px) {
  .hero-image {
    transform: rotate(-7deg) scale(1.02) translate(-14px,14px) !important;
    transform-origin: center center !important;
  }
}
@media (min-width: 761px) and (max-width: 1050px) {
  .hero-image {
    transform: rotate(-7deg) scale(0.9) translate(0,10px) !important;
  }
}
</style>

</head>
<body>
<main>
<div class="lang-switch" role="group" aria-label="Language / Γλώσσα">
<button type="button" id="lang-en" aria-pressed="true">EN</button>
<button type="button" id="lang-el" aria-pressed="false">ΕΛ</button>
</div>
<header class="hero">
<img class="brand-mark" src="img/jc-logo.png" alt="JC logo">
<div class="hero-copy">
<p class="kicker">JIANNISCAMEL PRESENTS</p>
<h1>CAMEL GROOVE</h1>
<p class="tagline"><span class="lang-en">Techno meets rebetiko. One compact groovebox.</span><span class="lang-el">Το techno συναντά το ρεμπέτικο. Ένα μικρό groovebox.</span></p>
<div class="parts" aria-label="Instrument engines"><span>808 DRUMS</span><span>303A ACID</span><span>SYNTH 1 BASS</span><span>SYNTH 2 VA/FM/PLUCK</span><span>SYNTH 3</span><span class="rebetiko">TECHNO REBETIKO</span></div>
</div>
<div class="hero-visual"><img class="hero-image" src="img/fm1-blue-hero.webp" alt="M-VAVE FM-1 synthesizer in transparent blue case running CAMEL GROOVE"></div>
</header>
<section class="listen" aria-label="Listen / Άκου">
<strong><span class="lang-en">Listen</span><span class="lang-el">Άκου</span></strong>
<span class="track">TECHNO ACID — generated by CAMEL GROOVE</span>
<audio controls preload="none" src="audio/techno-acid.mp3"></audio>
<span class="note"><span class="lang-en">Generated by CAMEL GROOVE itself: go to the JAM page, then press the 7th white key for a techno track (the 8th white key makes techno rebetiko). It plays only when you press play.</span><span class="lang-el">Φτιαγμένο από το ίδιο το CAMEL GROOVE: πήγαινε στη σελίδα JAM και πάτα το 7ο άσπρο πλήκτρο για techno κομμάτι (το 8ο άσπρο πλήκτρο φτιάχνει techno rebetiko). Παίζει μόνο όταν πατήσεις play.</span></span>
</section>
<div class="status">__STATUS__</div>
<nav class="ways" aria-label="CAMEL GROOVE project">
  <a href="emu/" class="emu-card"><span class="emu-head"><img class="emu-icon" src="img/fm1-blue-hero.webp" alt="M-VAVE FM-1 synthesizer"><span class="emu-title"><span class="emu-kicker">Emulator</span><strong><span class="lang-en">Try it in the browser</span><span class="lang-el">Δοκίμασέ το στον browser</span></strong></span></span><span class="lang-en">Listen right here, and play it with a mouse, a touch screen or the keyboard. It runs the same code as the FM-1, so you don't need one.</span><span class="lang-el">Άκουσέ το εδώ και παίξε με ποντίκι, οθόνη αφής ή πληκτρολόγιο. Τρέχει τον ίδιο κώδικα με το FM-1, οπότε δεν χρειάζεσαι συσκευή.</span></a>
  <div class="card"><strong><a href="install/"><span class="lang-en">Install v__VERSION____DRAFT_TAG__</span><span class="lang-el">Εγκατάσταση v__VERSION____DRAFT_TAG__</span></a> <a class="new" href="new/"><span class="lang-en">What's new?</span><span class="lang-el">Τι άλλαξε;</span></a></strong><span class="lang-en">Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span><span class="lang-el">Σύνδεσε το FM-1 με USB και εγκατάστησε από Chrome ή Edge. Δεν χρειάζεται να εγκαταστήσεις τίποτα στον υπολογιστή σου.</span></div>
  <div class="card donate"><strong><span class="lang-en">Support Camel Groove</span><span class="lang-el">Στήριξε το Camel Groove</span></strong><span class="lang-en">Camel Groove is free and open source, made with love. If it makes you smile, you can leave a small tip — thank you.</span><span class="lang-el">Το Camel Groove είναι ελεύθερο και ανοιχτού κώδικα, φτιαγμένο με αγάπη. Αν σε κάνει να χαμογελάς, μπορείς να αφήσεις ένα μικρό φιλοδώρημα — ευχαριστώ.</span><span class="donate-links"><a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a><a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a></span></div>
  <a href="manual/"><strong><span class="lang-en">User manuals · English / Ελληνικά</span><span class="lang-el">Οδηγοί χρήσης · English / Ελληνικά</span></strong><span class="lang-en">Choose the English or Greek beta manual, or open the current general user guide.</span><span class="lang-el">Διάλεξε τον αγγλικό ή τον ελληνικό οδηγό beta, ή άνοιξε τον τρέχοντα γενικό οδηγό χρήσης.</span></a>
  <a href="backup/"><strong><span class="lang-en">Back up your project</span><span class="lang-el">Κράτα αντίγραφο του project σου</span></strong><span class="lang-en">Save your project to a file and load it back later. You can keep as many as you like.</span><span class="lang-el">Αποθήκευσε το project σου σε αρχείο και φόρτωσέ το ξανά αργότερα. Κράτα όσα θέλεις.</span></a>
  <a href="licenses/"><strong><span class="lang-en">Licenses &amp; credits</span><span class="lang-el">Άδειες &amp; αναφορές</span></strong><span class="lang-en">Open-source licenses, font notices and third-party attributions.</span><span class="lang-el">Άδειες ανοιχτού κώδικα, σημειώσεις γραμματοσειρών και αναφορές τρίτων.</span></a>
  <div class="card"><strong><span class="lang-en">Your FM-1 screen on your computer</span><span class="lang-el">Η οθόνη στον υπολογιστή σου</span></strong><span class="lang-en"><a href="mirror/">See the screen big</a> — the FM-1 screen itself, exactly as it is, live on your computer while you play the physical buttons (Chrome, Edge or Opera, FM-1 on USB). Honest caveat: the mirror can lag or freeze for a moment while the FM-1 is busy playing; it catches up by itself, and reconnecting the viewer now restarts the stream cleanly. Or <a href="https://charlesvestal.github.io/fm1-reader/">hear it spoken</a> with the screen reader companion (optional external FM-1 screen-reader project; it is not part of this CAMEL GROOVE release bundle).</span><span class="lang-el"><a href="mirror/">Δες την οθόνη μεγάλη</a> — την ίδια την οθόνη του FM-1, ακριβώς όπως είναι, ζωντανά στον υπολογιστή σου ενώ παίζεις με τα πραγματικά κουμπιά (Chrome, Edge ή Opera, FM-1 σε USB). Ειλικρινής σημείωση: η ζωντανή οθόνη μπορεί να καθυστερήσει ή να παγώσει για λίγο όσο το FM-1 παίζει· συνέρχ��ται μόνη της, και η επανασύνδεση του viewer ξαναξεκινά τη ροή καθαρά. Ή <a href="https://charlesvestal.github.io/fm1-reader/">άκουσέ την να διαβάζεται</a> με τον screen reader (προαιρετικό εξωτερικό project· δεν είναι μέρος αυτής της έκδοσης CAMEL GROOVE).</span></div>
  <a href="firmware/__PKG__" download data-camel-download="__VERSION__"><strong><span class="lang-en">Download CAMEL GROOVE __PKG__</span><span class="lang-el">Κατέβασε το CAMEL GROOVE __PKG__</span></strong><span class="lang-en">For the command-line installer: <code>python3 tools/fm1_install.py __PKG__</code></span><span class="lang-el">Για εγκατάσταση από γραμμή εντολών: <code>python3 tools/fm1_install.py __PKG__</code></span></a>
  __SOURCE_CARD__
  <div class="card"><strong><span class="lang-en">Community &amp; feedback</span><span class="lang-el">Κοινότητα &amp; σχόλια</span></strong><span class="lang-en">Found a bug, or have an idea? <a href="https://github.com/JiannisCamel/camel-groove/issues">Open an issue on GitHub</a> — or browse the <a href="https://github.com/JiannisCamel/camel-groove">production source code</a> (the repository carries the __PRODUCTION_VERSION__ production source, GPL-3.0-only). Greek or English, both welcome.</span><span class="lang-el">Βρήκες λάθος ή έχεις ιδέα; <a href="https://github.com/JiannisCamel/camel-groove/issues">Άνοιξε ένα issue στο GitHub</a> — ή δες τον <a href="https://github.com/JiannisCamel/camel-groove">πηγαίο κώδικα της production έκδοσης</a> (το αποθετήριο έχει τον πηγαίο κώδικα της __PRODUCTION_VERSION__, GPL-3.0-only). Ελληνικά ή αγγλικά, και τα δύο ευπρόσδεκτα.</span></div>
</nav>
<section class="screens" aria-label="Screens / Οθόνες">
<figure><img src="img/screen-jam.png" alt="JAM page: INTRO, THEME, ANSWER, ENDING, AUTO, FILL, TECHNO, REBETIKO"><figcaption><b>JAM</b> — <span class="lang-en">call the sections live while the song plays.</span><span class="lang-el">κάλεσε τα μέρη ζωντανά ενώ παίζει το κομμάτι.</span></figcaption></figure>
<figure><img src="img/screen-perfx.png" alt="PERFX page: 16 performance effects"><figcaption><b>PERFX</b> — <span class="lang-en">16 performance effects under your fingers.</span><span class="lang-el">16 εφέ performance στα δάχτυλά σου.</span></figcaption></figure>
<figure><img src="img/screen-mixer.png" alt="HOME mixer: five channels with level, filter, reverb and delay"><figcaption><b>MIXER</b> — <span class="lang-en">open and close the five channels as you jam.</span><span class="lang-el">άνοιγε και κλείνε τα πέντε κανάλια καθώς τζαμάρεις.</span></figcaption></figure>
<figure><img src="img/screen-oneshot.png" alt="1-SHOT page: 12 layered synth loops + 4 drum FX fills (SUBDUB, KICKFIL, ACID, ETHBASS, STAB, DARKCHD, ARP, ETHARP, PLUCK, HOOK, PULSE, OCTARP, SNRROLL, TOMFILL, HATFILL, SWELL)"><figcaption><b>1-SHOT</b> — <span class="lang-en">12 layered synth loops + 4 drum fills to throw over the playing track — they land on the beat whenever you press.</span><span class="lang-el">12 layered synth loops + 4 drum fills για να ρίχνεις πάνω στο κομμάτι — πέφτουν στον ρυθμό όποτε κι αν πατήσεις.</span></figcaption></figure>
<figure><img src="img/screen-synth3.png" alt="SYNTH 3 page: eight presets, cutoff, resonance, envelope, mod"><figcaption><b>SYNTH 3</b> — <span class="lang-en">eight techno synthesizer presets: acid lead, pad, stab, acid line, pluck, basses, chord stab.</span><span class="lang-el">οκτώ techno synthesizer presets: acid lead, pad, stab, acid line, pluck, μπάσα, chord stab.</span></figcaption></figure>
<figure><img src="img/screen-rebetiko.png" alt="REBETIKO page: Hijaz zeibekiko song generation"><figcaption><b>REBETIKO</b> — <span class="lang-en">a zeibekiko song in Hijaz, generated from your seed notes.</span><span class="lang-el">ζεϊμπέκικο τραγούδι σε Hijaz, από τις νότες που δίνεις.</span></figcaption></figure>
<figure><img src="img/screen-home.png" alt="HOME page: five parts, patterns, tempo, swing, filter, pump"><figcaption><b>HOME</b> — <span class="lang-en">all five parts at a glance: patterns, mutes, tempo.</span><span class="lang-el">και τα πέντε μέρη με μια ματιά: patterns, mutes, tempo.</span></figcaption></figure>
</section>
<section class="changed">
<h2><span class="lang-en">What changed</span><span class="lang-el">Τι άλλαξε</span></h2>
<ul>
<li><b class="ver">0.2.45</b> <span class="lang-en">— Camel Groove gets its own fixed FM-1 identity, FM-1_302, instead of the old version-coded number inside X0X's range. Sound, TECHNO style, techno rebetiko, levels and projects are unchanged; the backup page and tool recognise both FM-1_302 and older Camel Groove devices.</span><span class="lang-el">— το Camel Groove αποκτά δική του σταθερή ταυτότητα FM-1, FM-1_302, αντί για τον παλιό αριθμό έκδοσης μέσα στο εύρος του X0X. Ήχος, TECHNO στυλ, techno rebetiko, εντάσεις και projects ίδια· η σελίδα και το εργαλείο backup αναγνωρίζουν και FM-1_302 και παλιότερες συσκευές Camel Groove.</span></li>
<li><b class="ver">0.2.44</b> <span class="lang-en">— the one-shot loops follow the playing song, root and scale, in both modes: Hijaz over techno rebetiko (no minor third against the bouzouki), minor/dorian/phrygian over TECHNO, your own key over a manual pattern. Held loops stay on the tonic instead of wandering, throws move inside the scale, REC LOOP adapts to a new track. Same TECHNO style, same techno rebetiko, same levels.</span><span class="lang-el">— τα one-shot loops ακολουθούν το κομμάτι που παίζει, ρίζα και κλίμακα, και στα δύο modes: Hijaz πάνω σε techno rebetiko (καμία μινόρε τρίτη κόντρα στο μπουζούκι), minor/dorian/phrygian πάνω σε TECHNO, το δικό σου κλειδί πάνω σε χειροκίνητο pattern. Τα κρατημένα loops μένουν στην τονική αντί να φεύγουν, οι ρίψεις κινούνται μέσα στην κλίμακα, το REC LOOP προσαρμόζεται σε νέο κομμάτι. Ίδιο TECHNO στυλ, ίδιο techno rebetiko, ίδιες εντάσεις.</span></li>
<li><b class="ver">0.2.43</b> <span class="lang-en">(draft) — deep-audit fixes, same TECHNO style and techno rebetiko sound: scale masks corrected, ethnic SYNTH 3 non-chord (no minor chord against Hijaz), true 20/35/45 loop draw, genre-safe OCT−, factory seating before every generated track, fair section-edit memory (36 edits), rebalanced TECHNO levels with a gentler master and real stereo width, PERFX/one-shot/kompania levels seated, restore/USB/mirror/installer/undo fixes.</span><span class="lang-el">(draft) — διορθώσεις βαθύ ελέγχου, ίδιο TECHNO στυλ και ίδιος ήχος techno rebetiko: σωστές μάσκες κλιμάκων, ethnic SYNTH 3 χωρίς συγχορδία (καμία μινόρε κόντρα στο Hijaz), αληθινή κλήρωση λούπας 20/35/45, ασφαλές OCT− ανά είδος, εργοστασιακό κάθισμα πριν κάθε φτιαγμένο κομμάτι, δίκαιη μνήμη αλλαγών μερών (36 αλλαγές), ξανακαθισμένες εντάσεις TECHNO με ηπιότερο master και αληθινό στέρεο πλάτος, καθισμένες στάθμες PERFX/one-shot/kompania, διορθώσεις restore/USB/mirror/installer/undo.</span></li>
<li><b class="ver">0.2.42</b> <span class="lang-en">(draft) — the Synth 2 stab is drawn per track now: 16 rhythmic figures (silent/sparse included, dub dark, energy denser), lower pitch schemes, 7 VA stab sounds, low per-track reverb/delay sends, and Synth 1 + Synth 2 + SYNTH 3 drawn as one of 32 matched cast combos per style. No more identical beep-beep. Rebetiko untouched.</span><span class="lang-el">(draft) — το stab του Synth 2 κληρώνεται ανά κομμάτι τώρα: 16 ρυθμικές φιγούρες (και σιωπηλές/αραιές, dub σκοτεινό, energy πυκνότερο), χαμηλότερα pitch, 7 VA ήχοι stab, χαμηλά reverb/delay sends ανά κομμάτι, και Synth 1 + Synth 2 + SYNTH 3 ως ένας από 32 ταιριασμένους συνδυασμούς ανά στυλ. Τέλος το ίδιο μπιπ-μπιπ. Rebetiko ίδιο.</span></li>
<li><b class="ver">0.2.41</b> <span class="lang-en">(draft) — the mode is TECHNO now, clean: drums + 303 acid (minor, no Hijaz) + bass + sparse stab/pad only, swing 0-4, levels re-seated. No organ lines, no strings. Rebetiko untouched.</span><span class="lang-el">(draft) — το mode λέγεται TECHNO τώρα, καθαρά: drums + 303 acid (μινόρε, χωρίς Hijaz) + μπάσο + αραιό stab/pad μόνο, swing 0-4, επίπεδα σωστά. Χωρίς γραμμές αρμονίου, χωρίς έγχορδα. Rebetiko ίδιο.</span></li>
</ul>
<p class="changed-more"><a href="new/"><span class="lang-en">Older versions…</span><span class="lang-el">Παλιότερες εκδόσεις…</span></a></p>
</section>
<section class="faq" aria-label="FAQ">
<h2><span class="lang-en">Frequently asked questions</span><span class="lang-el">Συχνές ερωτήσεις</span></h2>
<details><summary><span class="lang-en">What is Camel Groove?</span><span class="lang-el">Τι είναι το Camel Groove;</span></summary>
<p><span class="lang-en">Free, open-source firmware for the M-VAVE FM-1 groovebox, by JiannisCamel: 808 drums, 303A acid, Synth 1 bass, Synth 2 VA/FM/PLUCK and SYNTH 3 — five parts that generate and play techno and techno rebetiko. All sounds are synthesized on the device; the rebetiko strings (bouzouki, baglamas, tzouras, guitar) are synthesized too, no recordings.</span><span class="lang-el">Ελεύθερο firmware ανοιχτού κώδικα για το groovebox M-VAVE FM-1, από τον JiannisCamel: drums 808, 303A acid, μπάσο Synth 1, Synth 2 VA/FM/PLUCK και SYNTH 3 — πέντε μέρη που φτιάχνουν και παίζουν techno και techno rebetiko. Όλοι οι ήχοι συντίθενται στη συσκευή· και τα ρεμπέτικα έγχορδα (μπουζούκι, μπαγλαμάς, τζουράς, κιθάρα) είναι συνθετικά, χωρίς ηχογραφήσεις.</span></p></details>
<details><summary><span class="lang-en">How do I install it?</span><span class="lang-el">Πώς το εγκαθιστώ;</span></summary>
<p><span class="lang-en">Back up your project first (next question). Then connect the FM-1 by USB, open the <a href="install/">installer page</a> in Chrome or Edge, and follow the steps there — nothing to install on your computer. Custom firmware is at your own risk; you can always go back to the official firmware with M-VAVE's M-UPGRADE.</span><span class="lang-el">Πρώτα κράτα αντίγραφο του project σου (επόμενη ερώτηση). Μετά σύνδεσε το FM-1 με USB, άνοιξε τη <a href="install/">σελίδα εγκατάστασης</a> σε Chrome ή Edge και ακολούθησε τα βήματα εκεί — δεν εγκαθιστάς τίποτα στον υπολογιστή σου. Το custom firmware είναι με δική σου ευθύνη· μπορείς πάντα να γυρίσεις στο επίσημο firmware με το M-UPGRADE της M-VAVE.</span></p></details>
<details><summary><span class="lang-en">How do I back up my project?</span><span class="lang-el">Πώς κρατάω αντίγραφο του project μου;</span></summary>
<p><span class="lang-en">Open the <a href="backup/">backup page</a> in Chrome or Edge with the FM-1 on USB: save your project to a .x0b file, and load it back later from the same page. The same file moves a track between the emulator and the device.</span><span class="lang-el">Άνοιξε τη <a href="backup/">σελίδα backup</a> σε Chrome ή Edge με το FM-1 σε USB: αποθήκευσε το project σου σε αρχείο .x0b και φόρτωσέ το ξανά αργότερα από την ίδια σελίδα. Το ίδιο αρχείο μεταφέρει κομμάτι ανάμεσα σε emulator και συσκευή.</span></p></details>
<details><summary><span class="lang-en">Can I try it without an FM-1?</span><span class="lang-el">Μπορώ να το δοκιμάσω χωρίς FM-1;</span></summary>
<p><span class="lang-en">Yes — the <a href="emu/">browser emulator</a> runs the same code as the device. Play it with a mouse, a touch screen or the keyboard, and export your track as .x0b for a real FM-1 later.</span><span class="lang-el">Ναι — ο <a href="emu/">emulator στον browser</a> τρέχει τον ίδιο κώδικα με τη συσκευή. Παίξε με ποντίκι, οθόνη αφής ή πληκτρολόγιο, και εξήγαγε το κομμάτι σου ως .x0b για πραγματικό FM-1 αργότερα.</span></p></details>
<details><summary><span class="lang-en">Techno or techno rebetiko — how do I generate a track?</span><span class="lang-el">Techno ή techno rebetiko — πώς φτιάχνω κομμάτι;</span></summary>
<p><span class="lang-en">Go to the JAM page. Press the 7th white key for a techno track (acid, dub, energy or ethnic style), or the 8th white key for techno rebetiko — bouzouki and baglamas over a techno beat, zeibekiko 9/8 in Hijaz. Every generated track starts on the intro and holds it; call build, drop and break with the white keys, or press the 5th white key (AUTO) to let it run by itself.</span><span class="lang-el">Πήγαινε στη σελίδα JAM. Πάτα το 7ο άσπρο πλήκτρο για techno κομμάτι (acid, dub, energy ή ethnic στυλ), ή το 8ο άσπρο πλήκτρο για techno rebetiko — μπουζούκι και μπαγλαμάς πάνω σε techno ρυθμό, ζεϊμπέκικο 9/8 σε Hijaz. Κάθε φτιαγμένο κομμάτι ξεκινά στο intro και το κρατά· κάλεσε build, drop και break με τα άσπρα πλήκτρα, ή πάτα το 5ο άσπρο πλήκτρο (AUTO) να τρέξει μόνο του.</span></p></details>
<details><summary><span class="lang-en">Is it free? Can I support it?</span><span class="lang-el">Είναι δωρεάν; Μπορώ να το στηρίξω;</span></summary>
<p><span class="lang-en">Camel Groove is free software under GPL-3.0-only. If it makes you smile, a small tip via <a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a> or <a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a> is very welcome — thank you.</span><span class="lang-el">Το Camel Groove είναι ελεύθερο λογισμικό με άδεια GPL-3.0-only. Αν σε κάνει να χαμογελάς, ένα μικρό φιλοδώρημα μέσω <a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a> ή <a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a> είναι πολύ ευπρόσδεκτο — ευχαριστώ.</span></p></details>
</section>
<p class="small"><span class="lang-en">To restore official firmware, use M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>. For older versions, use "Back to the stock firmware" in the installer. M-VAVE and FM-1 are trademarks of their owners.</span><span class="lang-el">Για να γυρίσεις στο επίσημο firmware, χρησιμοποίησε το M-UPGRADE της M-VAVE από το <a href="https://www.m-vave.com/download">m-vave.com/download</a>. Για παλιότερες εκδόσεις, το «Back to the stock firmware» στον installer. Τα M-VAVE και FM-1 είναι σήματα των ιδιοκτητών τους.</span></p>
<p class="small"><span class="lang-en">Anonymous statistics: visits, firmware downloads and completed installs are counted without cookies or personal identifiers.</span><span class="lang-el">Ανώνυμα στατιστικά: οι επισκέψεις, τα downloads του firmware και οι ολοκληρωμένες εγκαταστάσεις μετρώνται χωρίς cookies ή προσωπικά αναγνωριστικά.</span></p>
<p class="small">© 2026 JiannisCamel — <a href="licenses/">CAMEL GROOVE</a> <span class="lang-en">is free software under GPL-3.0-only.</span><span class="lang-el">είναι ελεύθερο λογισμικό με άδεια GPL-3.0-only.</span></p>
</main>
<script>
(function () {
  var saved = null;
  try { saved = localStorage.getItem("camel-groove-lang"); } catch (e) {}
  var q = new URLSearchParams(location.search).get("lang");
  function set(lang) {
    document.body.classList.toggle("el", lang === "el");
    document.documentElement.lang = lang;
    document.getElementById("lang-en").setAttribute("aria-pressed", lang === "en");
    document.getElementById("lang-el").setAttribute("aria-pressed", lang === "el");
    try { localStorage.setItem("camel-groove-lang", lang); } catch (e) {}
  }
  document.getElementById("lang-en").addEventListener("click", function () { set("en"); });
  document.getElementById("lang-el").addEventListener("click", function () { set("el"); });
  set(q === "el" || q === "en" ? q : (saved === "el" ? "el" : "en"));
})();
</script>
__ANALYTICS__
</body>
</html>
"""


def safe_output_path(out):
    """Resolve a publication destination without allowing arbitrary deletion."""
    requested = Path(out)
    if not requested.is_absolute():
        requested = SRC / requested
    if requested.is_symlink():
        raise SystemExit(f"refusing symlink output directory: {requested}")
    resolved = requested.resolve()
    if resolved == BUILD_ROOT or BUILD_ROOT not in resolved.parents:
        raise SystemExit(f"output directory must be a child of {BUILD_ROOT}: {resolved}")
    if requested.exists():
        if not requested.is_dir():
            raise SystemExit(f"output path exists and is not a directory: {requested}")
        marker = resolved / SITE_MARKER
        if marker.is_symlink() or not marker.is_file() or marker.read_text(encoding="utf-8") != SITE_MARKER_CONTENT:
            raise SystemExit(
                f"refusing to replace an unowned directory: {resolved}\n"
                f"Choose a new output directory under {BUILD_ROOT}, or move the existing directory yourself."
            )
    return resolved


def main(pkg, version, out):
    pkg = Path(pkg)
    out = safe_output_path(out)
    raw = pkg.read_bytes()
    product = product_of(raw)
    want_product = expected_identity(version)
    if product != want_product:
        raise SystemExit(f"{pkg}: identity {product!r} does not match version {version} "
                         f"(expected {want_product!r}): refusing to label one version's "
                         f"package as another; make a release build (./build.sh --release {version})")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"camel-groove-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    emu = SRC / "build" / "emu"
    if not (emu / "x0x.wasm").exists():
        raise SystemExit("no build/emu/x0x.wasm: run web/emu/build.sh (needs Emscripten)")
    check_wasm_version((emu / "x0x.wasm").read_bytes(), version)
    emu_page = (emu / "index.html").read_text(encoding="utf-8") if (emu / "index.html").exists() else ""
    if "__VERSION__" in emu_page or f"CAMEL GROOVE {version}" not in emu_page:
        raise SystemExit(f"build/emu/index.html does not show CAMEL GROOVE {version}: rebuild the "
                         f"emulator with X0X_VERSION={version} sh web/emu/build.sh")
    for doc in ("docs/CAMEL-XOX_ENGLISH_BETA_MANUAL.md", "docs/CAMEL-XOX_GREEK_BETA_MANUAL.md",
                "docs/CAMEL-XOX_USER_GUIDE.md"):
        if version not in (SRC / doc).read_text(encoding="utf-8"):
            raise SystemExit(f"{doc} does not mention {version}: update the manuals before "
                             f"assembling a {version} site")
    if f"## {version}" not in (SRC / "docs" / "NEW.md").read_text(encoding="utf-8"):
        raise SystemExit(f"docs/NEW.md has no '## {version}' entry: add it before assembling the site")
    out.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix=".camel-xox-pages-stage-", dir=BUILD_ROOT))
    try:
        for d in ("install", "manual", "firmware", "mirror", "backup", "new", "licenses"):
            (stage / d).mkdir(parents=True)
        shutil.copy(pkg, stage / "firmware" / name)
        # the installer
        page = (SRC / "web" / "x0x_installer.html").read_text(encoding="utf-8")
        lib = strip_module((SRC / "web" / "fm1pkg.js").read_text(encoding="utf-8")) + "\n" + \
            strip_module((SRC / "web" / "fm1ota.js").read_text(encoding="utf-8"))
        channel = ("production release" if version == PRODUCTION_VERSION
                   else "draft preview, not a production release")
        meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                           "channel": channel, "production": PRODUCTION_VERSION})
        for mark in ("/*LIB*/", "/*META*/"):
            if page.count(mark) != 1:
                raise SystemExit(f"x0x_installer.html must contain {mark} once")
        installer_page = page.replace("/*LIB*/", lib).replace("/*META*/", meta)
        (stage / "install" / "index.html").write_text(
            add_analytics_html(installer_page, "install/index.html"), encoding="utf-8")
        # the screen mirror page (BREAK and its loop uploader are gone since 0.2.19)
        shutil.copy(SRC / "web" / "mirror" / "index.html", stage / "mirror" / "index.html")
        # the backup page (self-contained)
        shutil.copy(SRC / "web" / "backup" / "index.html", stage / "backup" / "index.html")
        # bilingual beta manuals and the preserved current user guide
        manual_root = stage / "manual"
        for subdir in ("en", "el", "current"):
            (manual_root / subdir).mkdir(parents=True, exist_ok=True)

        subprocess.run([
            sys.executable, str(SRC / "tools" / "manual_html.py"),
            str(SRC / "docs" / "CAMEL-XOX_USER_GUIDE.md"),
            str(manual_root / "current" / "index.html")
        ], check=True, capture_output=True)

        for lang, source in (
            ("en", "CAMEL-XOX_ENGLISH_BETA_MANUAL.md"),
            ("el", "CAMEL-XOX_GREEK_BETA_MANUAL.md"),
        ):
            target = manual_root / lang / "index.html"
            subprocess.run([
                sys.executable, str(SRC / "tools" / "manual_html.py"),
                str(SRC / "docs" / source), str(target)
            ], check=True, capture_output=True)
            if lang == "el":
                page = target.read_text(encoding="utf-8")
                if page.count('<html lang="en">') != 1:
                    raise SystemExit("Greek manual: unexpected HTML language declaration")
                target.write_text(page.replace('<html lang="en">', '<html lang="el">', 1), encoding="utf-8")

        for manual_page in (manual_root / "current" / "index.html",
                            manual_root / "en" / "index.html",
                            manual_root / "el" / "index.html"):
            add_analytics_file(manual_page)

        selector = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>User manuals · CAMEL GROOVE</title>
<style id="camel-xox-shared-theme">
:root { color-scheme:dark; --cx-ink:#edf6ff; --cx-muted:#b7c9dc; --cx-cyan:#43e4ee; --cx-blue:#438bff; --cx-purple:#ae83ff; }
html { min-height:100%; background:#080d18 !important; }
body {
 min-height:100vh; color:var(--cx-ink) !important;
 background:
  radial-gradient(ellipse at 0% 0%,#07556a88 0,transparent 34rem),
  radial-gradient(ellipse at 100% 8%,#44236f77 0,transparent 38rem),
  radial-gradient(ellipse at 65% 100%,#102f6177 0,transparent 42rem),
  linear-gradient(135deg,#070c16,#101a2c 52%,#090f20) !important;
 background-attachment:fixed !important;
 font-family:"Barlow","Segoe UI",Arial,sans-serif !important;
 isolation:isolate; position:relative;
}
body:before {
 content:""; position:fixed; inset:0; z-index:-1; pointer-events:none; opacity:.42;
 background:
  radial-gradient(ellipse at 50% 50%,transparent 40%,#02061166 100%),
  repeating-linear-gradient(132deg,transparent 0 150px,#53ddeb0d 151px 152px,transparent 153px 300px),
  linear-gradient(90deg,transparent 0 49.9%,#59d8e90a 50%,transparent 50.1%);
}
h1,h2,h3,h4 { color:#f1f8ff !important; text-shadow:0 0 20px #43d9e822; }
p,li,label,small { color:var(--cx-muted); }
a { color:var(--cx-cyan) !important; text-decoration-color:#43e4ee88; }
a:hover { color:#fff !important; text-shadow:0 0 12px #43e4ee55; }
hr { border:0; height:1px; background:linear-gradient(90deg,transparent,#43e4ee88,#ae83ff88,transparent); }
pre,code,kbd { color:#dffaff; border-color:#43d9e855 !important; }
pre { background:linear-gradient(120deg,#081827ef,#17152cef) !important; border:1px solid #42617b !important; border-radius:12px; box-shadow:0 12px 30px #0005; }
table { border-color:#42617b !important; }
th { color:#eafaff; background:#123348 !important; }
td { border-color:#34516c !important; }
:focus-visible { outline:2px solid var(--cx-cyan) !important; outline-offset:3px; }
@media(max-width:700px) { body { background-attachment:scroll !important; } }
</style>
<meta name="description" content="CAMEL GROOVE manuals in English and Greek.">
<style>
:root { color-scheme: light dark; --bg: #f4f5f6; --ink: #1c1f23; --muted: #5b626a; --rule: #d9dde1; --card: #fff; --accent: #a35a08; }
@media (prefers-color-scheme: dark) { :root { --bg:#131518; --ink:#e6e8eb; --muted:#9aa1a9; --rule:#2d3137; --card:#1a1d21; --accent:#f0a043; } }
body { margin:0; padding:48px 18px; background:var(--bg); color:var(--ink); font:17px/1.6 "Barlow","Helvetica Neue",Arial,sans-serif; }
main { max-width:42rem; margin:auto; }
h1 { font-size:2.4rem; line-height:1.1; }
p { color:var(--muted); }
nav { display:grid; gap:12px; margin:28px 0; }
nav a { display:block; padding:18px 20px; border:1px solid var(--rule); border-radius:10px; background:var(--card); color:var(--ink); text-decoration:none; }
nav a:hover, nav a:focus-visible { border-color:var(--accent); outline-color:var(--accent); }
strong { display:block; color:var(--accent); font-size:1.25rem; }
small { color:var(--muted); }
</style>
</head>
<body>
<main>
<h1>CAMEL GROOVE Manuals</h1>
<p>Select your preferred language for the beta manual. The current general user guide is also available below.</p>
<nav aria-label="Manual languages">
<a href="en/"><strong>English</strong><small>English Beta Manual</small></a>
<a href="en/CAMEL-GROOVE_English_Beta_User_Guide.pdf"><strong>English PDF</strong><small>English Beta Manual, PDF download</small></a>
<a href="el/"><strong>Ελληνικά</strong><small>Ελληνικό Beta Manual</small></a>
<a href="el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf"><strong>Ελληνικά PDF</strong><small>Ελληνικό Beta Manual, λήψη PDF</small></a>
<a href="current/"><strong>Current User Guide</strong><small>General instrument and operation guide</small></a>
</nav>
<p><small>Anonymous statistics: manual visits are counted without cookies or personal identifiers. · Ανώνυμα στατιστικά: οι επισκέψεις στον οδηγό μετρώνται χωρίς cookies ή προσωπικά αναγνωριστικά.</small></p>
<p><a href="../">← Back to CAMEL GROOVE</a></p>
</main>
</body>
</html>
"""
        (manual_root / "index.html").write_text(
            add_analytics_html(selector, "manual/index.html"), encoding="utf-8")
        # what's new (the same converter; its pictures beside it)
        subprocess.run([sys.executable, str(SRC / "tools" / "manual_html.py"), str(SRC / "docs" / "NEW.md"),
                        str(stage / "new" / "index.html")], check=True, capture_output=True)
        shutil.copytree(SRC / "docs" / "img" / "new", stage / "new" / "img" / "new", ignore=_ignore_junk)
        # third-party notices and the exact license texts required by bundled components/assets
        licenses = stage / "licenses"
        shutil.copy(SRC / "LICENSE", licenses / "GPL-3.0.txt")
        shutil.copy(SRC / "LICENSES" / "Open303-MIT.txt", licenses / "Open303-MIT.txt")
        shutil.copy(SRC / "LICENSES" / "MPL-2.0.txt", licenses / "MPL-2.0.txt")
        shutil.copy(SRC / "LICENSES" / "Apache-2.0.txt", licenses / "Apache-2.0.txt")
        shutil.copy(SRC / "assets" / "fonts" / "Barlow-OFL.txt", licenses / "Barlow-OFL.txt")
        shutil.copy(SRC / "assets" / "fonts" / "Terminus-LICENSE.txt", licenses / "Terminus-OFL.txt")
        shutil.copy(SRC / "web" / "FUKIAI-LICENSE.txt", licenses / "Fukiai-MIT.txt")
        notices_text = (SRC / "THIRD_PARTY_NOTICES.md").read_text(encoding="utf-8")
        link_map = {
            "(LICENSE)": "(GPL-3.0.txt)",
            "(LICENSES/Open303-MIT.txt)": "(Open303-MIT.txt)",
            "(assets/fonts/Barlow-OFL.txt)": "(Barlow-OFL.txt)",
            "(assets/fonts/Terminus-LICENSE.txt)": "(Terminus-OFL.txt)",
            "(web/FUKIAI-LICENSE.txt)": "(Fukiai-MIT.txt)",
            "(LICENSES/MPL-2.0.txt)": "(MPL-2.0.txt)",
            "(LICENSES/Apache-2.0.txt)": "(Apache-2.0.txt)",
        }
        for old_link, new_link in link_map.items():
            notices_text = notices_text.replace(old_link, new_link)
        # the visible name must match the published file (audit 0.2.20:
        # LICENSE/Terminus-LICENSE.txt/FUKIAI-LICENSE.txt pointed at
        # GPL-3.0.txt/Terminus-OFL.txt/Fukiai-MIT.txt)
        for old_name, new_name in (("[`LICENSE`]", "[`GPL-3.0.txt`]"),
                                   ("[`Terminus-LICENSE.txt`]", "[`Terminus-OFL.txt`]"),
                                   ("[`FUKIAI-LICENSE.txt`]", "[`Fukiai-MIT.txt`]")):
            notices_text = notices_text.replace(old_name, new_name)
        notices_copy = licenses / "THIRD_PARTY_NOTICES.md"
        notices_copy.write_text(notices_text, encoding="utf-8")
        shutil.copy(SRC / "LICENSING.md", licenses / "LICENSING.md")
        subprocess.run([sys.executable, str(SRC / "tools" / "manual_html.py"), str(notices_copy),
                        str(licenses / "index.html")], check=True, capture_output=True)
        # the landing page
        repo = source_repo_url()
        is_prod = version == PRODUCTION_VERSION
        if repo and is_prod:
            source_text_en = "The GitHub repository carries the full production source for this release — firmware, emulator, manuals and build tools, GPL-3.0-only."
            source_text_el = "Το αποθετήριο στο GitHub έχει τον πλήρη πηγαίο κώδικα αυτής της production έκδοσης — firmware, emulator, οδηγοί και εργαλεία, GPL-3.0-only."
        else:
            source_text_en = f"The GitHub repository carries the full production source for {PRODUCTION_VERSION} — firmware, emulator, manuals and build tools, GPL-3.0-only. This draft's source is published with its production release."
            source_text_el = f"Το αποθετήριο στο GitHub έχει τον πλήρη πηγαίο κώδικα της production έκδοσης {PRODUCTION_VERSION} — firmware, emulator, οδηγοί και εργαλεία, GPL-3.0-only. Ο πηγαίος κώδικας αυτού του draft δημοσιεύεται με την production έκδοσή του."
        source_card = (f'<a href="{html.escape(repo, quote=True)}"><strong><span class="lang-en">Source code on GitHub</span>'
                       '<span class="lang-el">Πηγαίος κώδικας στο GitHub</span></strong>'
                       f'<span class="lang-en">{html.escape(source_text_en)}</span>'
                       f'<span class="lang-el">{html.escape(source_text_el)}</span></a>' if repo else "")
        if is_prod:
            status = ('<span class="lang-en">CAMEL GROOVE __VERSION__ — <strong>production release</strong>. '
                      'Matching firmware package, Web MIDI installer, browser emulator and user guides. '
                      '<strong>Back up your project before installing.</strong> Since 0.2.19 there is no BREAK part: '
                      'old projects open with an empty SYNTH 3 lane where BREAK was, and BREAK patterns and uploaded loops do not come back.</span>'
                      '<span class="lang-el">CAMEL GROOVE __VERSION__ — <strong>production έκδοση</strong>. '
                      'Firmware, εγκατάσταση από τον browser, emulator και οδηγοί χρήσης μαζί. '
                      '<strong>Κράτα αντίγραφο του project σου πριν την εγκατάσταση.</strong> Από την 0.2.19 δεν υπάρχει μέρος BREAK: '
                      'τα παλιά projects ανοίγουν με άδεια λωρίδα SYNTH 3 εκεί που ήταν το BREAK, και τα patterns και τα ανεβασμένα loops του BREAK δεν γυρίζουν.</span>')
        else:
            status = ('<span class="lang-en">CAMEL GROOVE __VERSION__ — <strong>draft preview</strong> (not a production release; production remains '
                      + PRODUCTION_VERSION + '). Matching firmware package, Web MIDI installer, browser emulator and user guides. '
                      '<strong>Back up your project before installing.</strong> Since 0.2.19 there is no BREAK part: '
                      'old projects open with an empty SYNTH 3 lane where BREAK was, and BREAK patterns and uploaded loops do not come back.</span>'
                      '<span class="lang-el">CAMEL GROOVE __VERSION__ — <strong>draft preview</strong> (όχι production έκδοση· production παραμένει η '
                      + PRODUCTION_VERSION + '). Firmware, εγκατάσταση από τον browser, emulator και οδηγοί χρήσης μαζί. '
                      '<strong>Κράτα αντίγραφο του project σου πριν την εγκατάσταση.</strong> Από την 0.2.19 δεν υπάρχει μέρος BREAK: '
                      'τα παλιά projects ανοίγουν με άδεια λωρίδα SYNTH 3 εκεί που ήταν το BREAK, και τα patterns και τα ανεβασμένα loops του BREAK δεν γυρίζουν.</span>')
        (stage / "index.html").write_text(LANDING.replace("__STATUS__", status)
                                        .replace("__DRAFT_TAG__", "" if is_prod else " (draft)")
                                        .replace("__VERSION__", html.escape(version))
                                        .replace("__PKG__", name).replace("__SOURCE_CARD__", source_card)
                                        .replace("__PRODUCTION_VERSION__", html.escape(PRODUCTION_VERSION))
                                        .replace("__ANALYTICS__", ANALYTICS_SNIPPET),
                                        encoding="utf-8")
        (stage / "img").mkdir(exist_ok=True)
        shutil.copy2(SRC / "assets" / "jc-logo.png", stage / "img" / "jc-logo.png")
        shutil.copy2(SRC / "docs" / "img" / "fm1-blue-hero.webp", stage / "img" / "fm1-blue-hero.webp")
        shutil.copy2(SRC / "docs" / "img" / "fm1-panel.svg", stage / "img" / "fm1-panel.svg")
        shutil.copy2(SRC / "docs" / "img" / "camelxox-visual.svg", stage / "img" / "camelxox-visual.svg")
        for shot in ("screen-jam.png", "screen-perfx.png", "screen-mixer.png", "screen-oneshot.png", "screen-synth3.png", "screen-rebetiko.png", "screen-home.png"):
            shutil.copy2(SRC / "docs" / "img" / shot, stage / "img" / shot)
        (stage / "audio").mkdir(parents=True, exist_ok=True)
        shutil.copy2(SRC / "docs" / "audio" / "techno-acid.mp3", stage / "audio" / "techno-acid.mp3")
        # the emulator: an allowlist, so stray build/emu files (x0x_web.c, .words_check, backups)
        # never reach the site; the reader voice directory, when built, is copied junk-filtered
        (stage / "emu").mkdir()
        for fname in EMU_FILES:
            if not (emu / fname).is_file():
                raise SystemExit(f"build/emu/{fname} missing: rebuild with X0X_VERSION={version} "
                                 f"sh web/emu/build.sh")
            shutil.copy2(emu / fname, stage / "emu" / fname)
        add_analytics_file(stage / "emu" / "index.html")
        if (emu / "reader").is_dir():
            shutil.copytree(emu / "reader", stage / "emu" / "reader", ignore=_ignore_junk)
        # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
        shutil.copytree(SRC / "web" / "words", stage / "words",
                        ignore=lambda _d, names: [n for n in names if is_junk(n) or not n.endswith(".json")])
        (stage / "reader").mkdir()                     # (the screen reader's first test address: moved)
        (stage / "reader" / "index.html").write_text(
            '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Screen reader companion · CAMEL GROOVE</title>\n'
            '<meta http-equiv="refresh" content="0; url=https://charlesvestal.github.io/fm1-reader/">\n</head>\n<body>\n<main>\n'
            '<h1>The screen reader has moved</h1>\n<p>It is now at <a href="https://charlesvestal.github.io/fm1-reader/">'
            'charlesvestal.github.io/fm1-reader</a>.</p>\n</main>\n</body>\n</html>\n', encoding="utf-8")
        (stage / "_headers").write_text("/words/*\n  Access-Control-Allow-Origin: *\n", encoding="utf-8")
        (stage / ".nojekyll").write_text("")
        (stage / SITE_MARKER).write_text(SITE_MARKER_CONTENT, encoding="utf-8")
        previous = None
        if out.exists():
            previous = BUILD_ROOT / f".camel-xox-pages-old-{uuid.uuid4().hex}"
            os.replace(out, previous)
        try:
            os.replace(stage, out)
        except Exception:
            if previous is not None and previous.exists() and not out.exists():
                os.replace(previous, out)
            raise
        if previous is not None:
            shutil.rmtree(previous)
        print(f"site: {out}: CAMEL GROOVE landing, install/ ({product}), manual/, emulator/, mirror/, backup/, new/, licenses/, firmware/{name} ({len(raw)} B)")
    except BaseException:
        if stage.exists():
            shutil.rmtree(stage, ignore_errors=True)
        raise


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
