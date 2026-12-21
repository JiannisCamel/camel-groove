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
  codes/index.html            song codes CG-xxxx: ready codes to play, own-code opener, device steps (web/codes/)
  press/index.html, press/assets/  press kit: copy-paste text, posters, videos, images (web/press/)
  manual/index.html          the CAMEL GROOVE user guide (tools/manual_html.py, from docs/CAMEL-XOX_USER_GUIDE.md)
  new/index.html, img/new/    what's new in each version (the same, from docs/NEW.md)
  firmware/x0x-VERSION.fwsc   the package the installer writes; also the download
  licenses/                   GPL, MIT and font license notices
  cheat-sheet.pdf             one-page English/Greek cheat sheet (docs/cheat-sheet.pdf)
  sitemap.xml, robots.txt     search-engine index (every public page, manuals and PDFs)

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

sys.path.insert(0, str(Path(__file__).resolve().parent))
from lang_switch import apply_lang_switch  # EN/ΕΛ σηματάκι on every page

SRC = Path(__file__).resolve().parents[1]
BUILD_ROOT = (SRC / "build").resolve()
SITE_MARKER = ".camel-xox-generated-site"
SITE_MARKER_CONTENT = "CAMEL-XOX generated publication output; safe to replace.\n"  # marker kept: old generated dirs must stay recognised
PRODUCTION_VERSION = "0.2.64-beta"  # the production release; anything else built here is a draft preview
EMU_FILES = ("index.html", "worklet.js", "words.js", "audio-visual.js",
             "project-transfer.js", "midi-sync.js", "export.js", "fm1-blue.webp", "x0x.wasm",
             # PWA (home-screen app): manifest, service worker and icons
             "manifest.webmanifest", "sw.js", "apple-touch-icon.png",
             "icon-192.png", "icon-512.png", "icon-maskable-512.png",
             "favicon-camel-groove-v2.png", "apple-touch-icon-camel-groove-v2.png",
             "icon-192-camel-groove-v2.png", "icon-512-camel-groove-v2.png",
             "icon-maskable-512-camel-groove-v2.png")  # allowlist: build/emu junk stays out
PRODUCTION_HOSTNAME = "camel-groove.netlify.app"
GOATCOUNTER_ENDPOINT = "https://camelgroove.goatcounter.com/count"
# Private, anonymous statistics for Jiannis only (no public counter): pageviews on the
# homepage/installer/emulator/manuals, plus download/install events. GoatCounter uses
# no cookies; we send no names, device serials or project data. The script is loaded
# only on the production hostname, so Netlify drafts and localhost never pollute the
# numbers. Events fired before count.js arrives are queued and flushed on load.
# Jiannis asked (2026-12-15) that his own visits not be counted: opening any page
# once with ?camel-no-count=1 stores a localStorage flag in that browser and
# analytics then never load there (?camel-count=1 removes that flag). The flag is
# per origin, so it must be set on the production hostname, once per browser.
# Browser Do Not Track / Global Privacy Control signals are honoured too and
# cannot be overridden by ?camel-count=1. If localStorage is unavailable, the
# explicit ?camel-no-count=1 choice still suppresses counting for that visit.
# It is not a cookie and identifies nobody; it only switches counting off.
ANALYTICS_SNIPPET = """<script>
(function () {
  var NO_COUNT_KEY = "camel-groove-no-count";
  var sessionNoCount = false;
  function browserAsksNoCount() {
    var dnt = navigator.doNotTrack || window.doNotTrack || navigator.msDoNotTrack;
    return navigator.globalPrivacyControl === true || dnt === "1" || dnt === "yes";
  }
  function noCount() {
    if (sessionNoCount || browserAsksNoCount()) return true;
    try { return localStorage.getItem(NO_COUNT_KEY) === "1"; } catch (e) { return false; }
  }
  try {
    var params = new URLSearchParams(location.search);
    if (params.has("camel-no-count")) {
      sessionNoCount = true;
      var stored = true;
      try { localStorage.setItem(NO_COUNT_KEY, "1"); } catch (e) { stored = false; }
      var note = document.createElement("div");
      note.textContent = stored
        ? "Οι επισκέψεις από αυτόν τον browser δεν μετρώνται πια. · Visits from this browser are no longer counted."
        : "Αυτή η επίσκεψη δεν μετριέται· ο browser δεν επέτρεψε μόνιμη αποθήκευση της επιλογής. · This visit is not counted; the browser did not allow the choice to be stored.";
      note.style.cssText = "position:fixed;left:50%;bottom:18px;transform:translateX(-50%);z-index:9999;background:#123348;color:#f3fcff;border:1px solid #43e4ee;border-radius:999px;padding:10px 18px;font:600 15px system-ui,sans-serif;box-shadow:0 8px 30px #000a";
      document.body.appendChild(note);
      setTimeout(function () { note.remove(); }, 6000);
    } else if (params.has("camel-count")) {
      try { localStorage.removeItem(NO_COUNT_KEY); } catch (e) { /* nothing stored */ }
    }
  } catch (e) { /* malformed query: DNT/GPC and any stored flag still apply */ }
  var queue = [];
  function send(name) {
    if (window.goatcounter && window.goatcounter.count) {
      window.goatcounter.count({ path: name, title: name, referrer: "", event: true, no_session: true });
      return true;
    }
    return false;
  }
  window.camelGrooveCount = function (name) {
    if (location.hostname !== "__PRODUCTION_HOSTNAME__" || noCount()) return;
    if (!send(name)) queue.push(name);
  };
  document.addEventListener("click", function (e) {
    var a = e.target.closest && e.target.closest("[data-camel-download]");
    if (a) window.camelGrooveCount("download-" + a.getAttribute("data-camel-download"));
  });
  if (location.hostname !== "__PRODUCTION_HOSTNAME__" || noCount()) return;
  var script = document.createElement("script");
  script.async = true;
  script.src = "https://gc.zgo.at/count.js";
  script.dataset.goatcounter = "__GOATCOUNTER_ENDPOINT__";
  script.onload = function () { queue.splice(0).forEach(send); };
  document.head.appendChild(script);
})();
</script>
""".replace("__PRODUCTION_HOSTNAME__", PRODUCTION_HOSTNAME).replace("__GOATCOUNTER_ENDPOINT__", GOATCOUNTER_ENDPOINT)


# Social-share (Facebook/Twitter) preview: without og:image, Facebook picks the
# first page image -- the transparent JC logo on white. Point every page at the
# opaque 1200x630 synthesizer card instead. Absolute production URL on purpose:
# drafts share the same preview image once live.
OG_IMAGE_URL = "https://camel-groove.netlify.app/img/card.png"
OG_DESCRIPTION = ("CAMEL GROOVE by JiannisCamel: techno and techno rebetiko groovebox "
                  "firmware for the M-VAVE FM-1. Techno meets rebetiko.")


def og_meta(title, url):
    return (
        f'<meta property="og:type" content="website">\n'
        f'<meta property="og:site_name" content="CAMEL GROOVE">\n'
        f'<meta property="og:title" content="{html.escape(title, quote=True)}">\n'
        f'<meta property="og:description" content="{html.escape(OG_DESCRIPTION, quote=True)}">\n'
        f'<meta property="og:url" content="{url}">\n'
        f'<meta property="og:image" content="{OG_IMAGE_URL}">\n'
        f'<meta property="og:image:width" content="1200">\n'
        f'<meta property="og:image:height" content="630">\n'
        f'<meta property="og:image:type" content="image/png">\n'
        f'<meta property="og:image:alt" content="CAMEL GROOVE — Techno meets rebetiko. '
        f'One compact groovebox for the M-VAVE FM-1.">\n'
        f'<meta name="twitter:card" content="summary_large_image">\n'
        f'<meta name="twitter:title" content="{html.escape(title, quote=True)}">\n'
        f'<meta name="twitter:description" content="{html.escape(OG_DESCRIPTION, quote=True)}">\n'
        f'<meta name="twitter:image" content="{OG_IMAGE_URL}">\n'
    )


def add_og_file(path, title, url):
    page = path.read_text(encoding="utf-8")
    if "og:image" in page:
        return
    if page.count("</head>") != 1:
        raise SystemExit(f"{path}: expected exactly one </head> for og meta")
    path.write_text(page.replace("</head>", og_meta(title, url) + "</head>", 1), encoding="utf-8")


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
__OG_META__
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
 min-height:345px; padding:clamp(22px,2.9vw,42px); margin:0 0 24px; border:1px solid #43d9e899; border-radius:24px;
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
.hero-visual { display:flex; align-items:center; justify-content:center; min-width:0; min-height:295px; position:relative; overflow:visible; }
.hero-visual:before { content:""; position:absolute; width:92%; aspect-ratio:1; border-radius:50%; background:radial-gradient(circle,#43d9e82c 0,#438bff18 44%,transparent 70%); filter:blur(8px); }
.hero-image { z-index:1; }
a.version-badge { text-decoration:none; cursor:pointer; transition:transform .18s ease, box-shadow .18s ease, border-color .18s ease; }
a.version-badge:hover, a.version-badge:focus-visible { transform:translateX(-50%) translateY(-2px); border-color:#d8fbff; background:linear-gradient(120deg,#1a6284f2,#46307af2); box-shadow:inset 0 1px #ffffff77,0 0 48px #43d9e8ee,0 0 18px #39ff8e88,0 6px 18px #0008; text-shadow:0 0 14px #b8f7ff; outline:none; }
.version-badge { position:absolute; left:50%; bottom:14px; transform:translateX(-50%); z-index:10; white-space:nowrap; border:1px solid #7df3ff; border-radius:999px; padding:7px 18px; background:linear-gradient(120deg,#12445bf2,#30214df2); color:#f3fcff; font-size:.95rem; font-weight:700; letter-spacing:.06em; box-shadow:inset 0 1px #ffffff33,0 0 22px #43d9e899; text-shadow:0 0 10px #43d9e8aa; }
.hero-image { position:relative; display:block; width:min(125%,900px); max-width:none; height:clamp(285px,34vw,445px); object-fit:contain; margin:0; transform:scale(1.22); filter:drop-shadow(0 28px 42px #000e) drop-shadow(0 0 24px #43d9e855); }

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
/* top 2x2 grid under the hero: Emulator | MIDI sync / Listen | screen */
.top-row { display:grid; grid-template-columns:minmax(0,1fr) minmax(0,1fr); gap:12px; align-items:stretch; margin:0 0 16px; }
.top-col { display:grid; grid-template-rows:1fr 1fr; gap:12px; min-width:0; }
.listen { display:flex; flex-direction:column; align-items:center; justify-content:center; text-align:center; gap:5px; border:1px solid #43d9e866; border-radius:14px; padding:12px 16px; margin:0; background:linear-gradient(100deg,#123344e8,#1b2039e8 62%,#2b1d40e8); box-shadow:0 12px 32px #0004; }
.listen strong { font:700 1.2rem "Barlow Semi Condensed","Barlow",sans-serif; color:#fff; }
.listen .track { color:var(--cyan); font-weight:700; letter-spacing:.04em; }
.listen audio { width:min(100%,420px); }
.listen span.note { color:#b9c8da; font-size:.9rem; line-height:1.35; }
.top-row .card { display:block; min-width:0; color:var(--ink); background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); border:1px solid #49627f; border-radius:14px; padding:12px 16px; box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; position:relative; overflow:hidden; }
.top-row .card:before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--cyan),var(--blue),var(--purple)); }
/* Card system: every feature card carries one large icon in a glowing
   rounded well at its right edge, vertically centred, with reserved room
   so title and text keep a clean measure and never run underneath. */
.card-icon { box-sizing:border-box; width:88px; height:88px; padding:15px; position:absolute; right:18px; top:50%; transform:translateY(-50%); margin:0; pointer-events:none; border:1px solid color-mix(in srgb,currentColor 45%,transparent); border-radius:24px; background:radial-gradient(circle at 50% 38%,color-mix(in srgb,currentColor 20%,transparent),#0a142866 72%); box-shadow:inset 0 1px #ffffff18,0 10px 24px #0006; filter:drop-shadow(0 0 12px currentColor); }
.card-icon-right { right:18px; }
.top-row { gap:16px; margin-bottom:16px; }
.top-col { gap:16px; }
.top-row .card { padding:20px 22px; border-radius:18px; transition:transform .18s,border-color .18s,box-shadow .18s; }
.top-row .card:hover { transform:translateY(-3px); border-color:var(--cyan); box-shadow:0 16px 34px #0006,0 0 20px #43d9e81c; }
.top-row .card:has(.card-icon), .ways > .card:has(.card-icon), .ways > a:has(.card-icon) { padding-right:130px; }
.top-row .card strong { font-size:1.38rem; line-height:1.12; margin-bottom:7px; letter-spacing:.01em; }
.top-row .card span { font-size:.98rem; line-height:1.48; }
.listen { position:relative; overflow:hidden; align-items:flex-start; text-align:left; justify-content:center; gap:4px; padding:12px 130px 12px 22px; border-radius:18px; min-height:212px; box-sizing:border-box; }
.listen strong { font-size:1.38rem; line-height:1.12; }
.listen audio { width:min(100%,380px); }
.listen .track-row { display:flex; align-items:center; gap:10px; width:min(100%,420px); }
.listen .track { flex:0 0 118px; line-height:1.15; font-size:.92rem; }
.listen .track-row audio { flex:1; min-width:0; height:30px; }
.listen span.note { font-size:.85rem; line-height:1.3; }
.ways { gap:16px; }
.ways > a,.ways .card { padding:20px 22px; border-radius:18px; min-height:132px; }
.ways > .card:has(.card-icon), .ways > a:has(.card-icon) { padding-right:130px; }
.ways strong { font-size:1.42rem; line-height:1.12; margin-bottom:7px; }
.ways span { line-height:1.48; }
.emu-top { min-height:148px; padding-right:216px !important; }
.emu-icon { right:18px; width:176px; height:112px; border-radius:18px; }
@media(max-width:760px) {
  .card-icon { width:68px; height:68px; padding:11px; right:12px; border-radius:19px; }
  .top-row .card:has(.card-icon), .ways > .card:has(.card-icon), .ways > a:has(.card-icon) { padding-right:98px; }
  .listen { padding:14px 98px 14px 18px; min-height:0; }
  .listen .track { flex-basis:104px; }
  .top-row .card,.ways > a,.ways .card { padding-top:18px; padding-bottom:18px; padding-left:18px; }
  .emu-top { min-height:118px; padding-right:158px !important; }
  .emu-icon { width:132px; height:88px; right:12px; }
}
.top-row .card strong { display:block; margin-bottom:3px; font:700 1.2rem "Barlow Semi Condensed","Barlow",sans-serif; }
.top-row .midi-card strong { color:#4dd2ff; text-shadow:0 0 10px #00bfffcc,0 0 24px #438bff99; }
.top-row .screen-card strong { color:#ff4dff; text-shadow:0 0 10px #ff00e6cc,0 0 24px #d946ef99; }
.top-row .emu-top { text-decoration:none; }
.top-row .emu-top strong { color:#39ff8e; text-shadow:0 0 10px #00ff77cc,0 0 24px #22ff8899; }
.top-row .card span { color:#d0deef; font-size:.95rem; line-height:1.35; }
.top-row .card a { color:var(--cyan); text-decoration:none; font-weight:700; }
.top-row .card a:hover { text-decoration:underline; }
@media(max-width:760px) { .top-row { grid-template-columns:1fr; } }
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
/* version badge on the hero image; the long status paragraph lives at the page foot */
.status-footer { margin:1.7rem 0 0; font-size:.92rem; opacity:.92; }
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:14px; margin:0 0 2rem; }
.ways > a,.ways .card { display:block; min-width:0; text-decoration:none; color:var(--ink); background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); border:1px solid #49627f; border-radius:14px; padding:18px 21px; box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; transition:transform .18s,border-color .18s,box-shadow .18s; position:relative; overflow:hidden; }
.ways > a:before,.ways .card:before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--cyan),var(--blue),var(--purple)); }
.ways > a:hover,.ways .card:hover { transform:translateY(-3px); border-color:var(--cyan); box-shadow:0 16px 34px #0006,0 0 20px #43d9e81c; }
.ways a:focus-visible,a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
.ways strong { display:block; margin-bottom:5px; font:700 1.35rem "Barlow Semi Condensed","Barlow",sans-serif; color:#ffffff; text-shadow:0 0 14px #43d9e833; }
.ways span { color:#d0deef; font-size:1rem; }
.emu-top { min-height:118px; padding-right:196px !important; }
.emu-head { display:block; margin-bottom:4px; }
.emu-icon { position:absolute; right:14px; top:50%; transform:translateY(-50%); width:168px; height:100px; object-fit:contain; filter:drop-shadow(0 8px 18px #000a) drop-shadow(0 0 16px #43d9e877); }
@media(max-width:760px) { .emu-top { min-height:104px; padding-right:158px !important; } .emu-icon { width:132px; height:80px; right:10px; } }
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
@media(max-width:760px) { body { padding:16px 12px 44px; } .hero { grid-template-columns:1fr; gap:8px; padding:74px 19px 22px; min-height:0; } .hero-copy { text-align:center; } .tagline { margin-left:auto; margin-right:auto; } .parts { justify-content:center; margin:auto; } .hero-visual { min-height:225px; } .hero-image { width:min(112%,680px); height:clamp(235px,60vw,350px); transform:scale(1.04); } .brand-mark { top:12px; right:14px; width:62px; } .ways { grid-template-columns:1fr; gap:12px; } }

/* One card system for the whole homepage: every section below the hero
   sits in a box with the same rhythm as the top 2x2 — title and text
   left, one large glowing icon at the right edge, nothing naked. */
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:16px; margin:0 0 16px; align-items:stretch; }
.ways > a, .ways .card { display:block; position:relative; overflow:hidden; min-width:0; text-decoration:none; color:var(--ink); background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); border:1px solid #49627f; box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; padding:20px 22px; border-radius:18px; min-height:148px; }
.ways > a:before, .ways .card:before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--cyan),var(--blue),var(--purple)); }
.ways strong { display:block; }
.ways > a:has(.card-icon), .ways > .card:has(.card-icon) { padding-right:130px; }
.ways strong { font-size:1.38rem; line-height:1.12; margin-bottom:7px; }
.ways span { font-size:.98rem; line-height:1.48; }
.ways .donate { align-self:stretch; }
.ways .community { grid-column:1 / -1; min-height:132px; }
.screens-panel, .changed, .faq, .footer-notes {
  border:1px solid #49627f; border-radius:18px; padding:20px 22px; margin:0 0 16px;
  background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5);
  box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; position:relative; overflow:hidden;
}
.screens-panel:before, .changed:before, .faq:before, .footer-notes:before {
  content:""; position:absolute; inset:0 auto 0 0; width:3px;
  background:linear-gradient(var(--cyan),var(--blue),var(--purple));
}
.screens-panel h2, .changed h2, .faq h2 { margin:0 0 14px; font:700 1.5rem "Barlow Semi Condensed","Barlow",sans-serif; }
.screens-panel h2 { color:#4dd2ff; text-shadow:0 0 16px #00bfff99; }
.screens { display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:14px; margin:0; }
.screens figure { margin:0; border:1px solid #49627f; border-radius:14px; padding:14px; background:#0a142866; text-align:center; box-shadow:inset 0 1px #ffffff0c; }
.screens img { width:min(100%,240px); height:auto; border-radius:8px; image-rendering:pixelated; }
.changed ul { list-style:none; margin:0; padding:0; display:grid; gap:12px; }
.changed li { margin:0; border:1px solid #49627f66; border-radius:14px; padding:14px 16px; background:#0a142866; color:#d0deef; line-height:1.5; }
.changed .ver { display:inline-block; margin-right:6px; padding:2px 10px; border:1px solid #ffe94d88; border-radius:999px; background:#2b240866; }
.changed-more { margin:14px 0 0; }
.faq { display:block; }
.faq details { border:1px solid #49627f66; border-radius:14px; padding:12px 16px; margin:0 0 10px; background:#0a142866; }
.faq details:last-of-type { margin-bottom:0; }
.footer-notes { display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:14px; }
.footer-notes p.small { margin:0; padding:14px 16px; border:1px solid #49627f66; border-radius:14px; background:#0a142866; color:#b9c8da; font-size:.9rem; line-height:1.5; }
.status-footer { border-radius:18px; padding:20px 22px; margin:0; }
@media(max-width:1050px) { .screens { grid-template-columns:repeat(2,minmax(0,1fr)); } }
@media(max-width:760px) {
  /* Mobile only: one full-width card per row. This block sits after the
     two-column .ways rule above, so it wins on phones; desktop (>760px)
     keeps the approved two-column layout pixel-identical. */
  .ways { grid-template-columns:1fr; gap:12px; }
  .ways code { overflow-wrap:anywhere; }
  .ways > a:has(.card-icon), .ways > .card:has(.card-icon) { padding-right:98px; }
  .ways > a, .ways .card { min-height:118px; padding-top:18px; padding-bottom:18px; padding-left:18px; }
  .screens { grid-template-columns:1fr; }
  .footer-notes { grid-template-columns:1fr; }
  .screens-panel, .changed, .faq, .footer-notes { padding:18px; }
}
/* One hover light for the whole homepage: every card, banner, panel and
   screen icon lights up behind the cursor in its own colour, top to
   bottom — the lower boxes glow exactly like the first four. */
.hero, .top-row .card, .listen, .ways > a, .ways .card,
.screens-panel, .screens figure, .changed, .changed li,
.faq, .faq details, .footer-notes, .footer-notes p.small,
.status-footer {
  --glow:#43d9e8;
  transition:transform .18s ease,border-color .18s ease,box-shadow .18s ease;
}
.top-row .emu-top, .listen { --glow:#39ff8e; }
.top-row .midi-card { --glow:#4dd2ff; }
.top-row .screen-card { --glow:#ff4dff; }
.ways > *:nth-child(4n+1) { --glow:#ff4dff; }
.ways > *:nth-child(4n+2) { --glow:#4dd2ff; }
.ways > *:nth-child(4n+3) { --glow:#39ff8e; }
.ways > *:nth-child(4n+4) { --glow:#ffe94d; }
.ways .donate { --glow:#ff9d2e; }
.ways .community { --glow:#ff4dff; }
.screens figure:nth-child(4n+1) { --glow:#e879ff; }
.screens figure:nth-child(4n+2) { --glow:#93ccff; }
.screens figure:nth-child(4n+3) { --glow:#4dff9d; }
.screens figure:nth-child(4n+4) { --glow:#ffe94d; }
.changed, .changed li { --glow:#ffe94d; }
.faq { --glow:#4dff9d; }
.faq details:nth-of-type(3n+1) { --glow:#e879ff; }
.faq details:nth-of-type(3n+2) { --glow:#4dff9d; }
.faq details:nth-of-type(3n) { --glow:#ffe94d; }
.top-row .card:hover, .listen:hover, .ways > a:hover, .ways .card:hover,
.screens figure:hover, .changed li:hover, .faq details:hover,
.footer-notes p.small:hover {
  transform:translateY(-3px);
  border-color:var(--glow);
  box-shadow:0 16px 34px #0006,0 0 30px color-mix(in srgb,var(--glow) 55%,transparent),inset 0 0 24px color-mix(in srgb,var(--glow) 14%,transparent);
}
.hero:hover, .screens-panel:hover, .changed:hover, .faq:hover,
.footer-notes:hover, .status-footer:hover {
  border-color:var(--glow);
  box-shadow:0 16px 34px #0006,0 0 30px color-mix(in srgb,var(--glow) 45%,transparent),inset 0 0 24px color-mix(in srgb,var(--glow) 10%,transparent);
}
/* The big hero banner lights up too — glow only, it leads nowhere;
   only the small version badge inside it is a link (to Install). */
.hero:hover { border-color:#7df3ff; box-shadow:0 24px 70px #0008,0 0 44px #43d9e866,inset 0 0 70px #43d9e82b; }
.hero .hero-image { transition:filter .18s ease; }
.hero:hover .hero-image { filter:drop-shadow(0 28px 42px #000e) drop-shadow(0 0 38px #43d9e8aa); }
.card:hover .card-icon, .ways > a:hover .card-icon, .listen:hover .card-icon {
  box-shadow:inset 0 1px #ffffff33,0 10px 24px #0006,0 0 26px color-mix(in srgb,var(--glow) 70%,transparent);
}
.screens figure img { transition:filter .18s ease; }
.screens figure:hover img { filter:drop-shadow(0 0 14px color-mix(in srgb,var(--glow) 75%,transparent)); }
@media (prefers-reduced-motion: reduce) {
  .top-row .card:hover, .listen:hover, .ways > a:hover, .ways .card:hover,
  .screens figure:hover, .changed li:hover, .faq details:hover,
  .footer-notes p.small:hover { transform:none; }
}
/* star rating: small letters only, in the EN/EL row above the hero */
.rating-top { display:inline-flex; align-items:center; gap:8px; margin-right:12px; color:#ffd24d; font-weight:700; font-size:.92rem; }
.rating-stars { display:inline-flex; gap:1px; }
.lang-switch .rating-stars button { background:none; border:0; border-radius:6px; padding:2px 1px; min-width:34px; min-height:38px; font-size:2rem; line-height:1; color:#aebdd2; cursor:pointer; transition:transform .12s,color .12s,text-shadow .12s; text-shadow:0 0 2px #000,0 1px 3px #000; }
.lang-switch .rating-stars button:hover,.lang-switch .rating-stars button:focus-visible { transform:scale(1.2); outline:none; }
.lang-switch .rating-stars button.on { color:#ffd24d; text-shadow:0 0 10px #ffb300cc; }
.rating-avg { color:#e8eef7; font-size:.9rem; font-weight:600; white-space:nowrap; }
.rating-avg b { color:#ffd24d; }
@media(max-width:640px){ .rating-label{display:none} .rating-top{gap:5px;margin-right:6px} .lang-switch .rating-stars button{font-size:1.85rem;padding:2px 0;min-width:30px;min-height:36px} .rating-avg{display:none} .rating-avg{font-size:.82rem} }
.social-icons{display:flex;gap:9px;margin:0 0 10px 2px}
.social-icons a{display:inline-flex;align-items:center;justify-content:center;width:38px;height:38px;border-radius:50%;border:1px solid #7df3ff88;background:#0a1428aa;color:#eafcff;box-shadow:0 6px 16px #0006;transition:transform .15s,box-shadow .15s,border-color .15s}
.social-icons a:hover,.social-icons a:focus-visible{transform:translateY(-2px);border-color:#7df3ff;box-shadow:0 8px 22px #43d9e855;outline:none}
.social-icons svg{width:19px;height:19px;fill:currentColor}
@media(max-width:760px){.social-icons{justify-content:flex-start}}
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


<style>
/* draft variant: compact hero + two actions */
.hero{min-height:270px;padding:clamp(18px,2.2vw,32px);margin-bottom:18px}
h1{font-size:clamp(2.7rem,5vw,4.9rem);margin-bottom:12px}
.tagline{margin-bottom:16px;font-size:clamp(1.1rem,1.7vw,1.45rem)}
.hero-visual{min-height:225px}
.hero-image{height:clamp(215px,26vw,335px)}
.hero-actions{display:flex;flex-wrap:wrap;gap:10px;margin:0 0 18px}
.hero-actions a{display:inline-flex;align-items:center;gap:8px;text-decoration:none;font-weight:800;font-size:1.02rem;padding:12px 20px;border-radius:999px;border:1px solid #7df3ff;color:#06202b;background:linear-gradient(120deg,#43e4ee,#7df3ff);box-shadow:0 0 22px #43d9e866;transition:transform .15s,box-shadow .15s}
.hero-actions a.codes-btn{color:#fff6e8;border-color:#ffb35c;background:linear-gradient(120deg,#c2660a,#f08a1d);box-shadow:0 0 22px #f0a04355}
.hero-actions a:hover,.hero-actions a:focus-visible{transform:translateY(-2px);box-shadow:0 0 34px #43d9e8aa;outline:none}
.hero-actions a.codes-btn:hover{box-shadow:0 0 34px #f0a043aa}
.press-small{margin:-4px 0 16px;font-size:.95rem;color:#aebbd0}
.press-small a{color:#ffb84d;font-weight:700}
@media(max-width:760px){.hero{padding:58px 16px 18px;gap:4px}.hero-visual{min-height:175px}.hero-image{height:clamp(175px,48vw,260px)}.hero-actions{justify-content:center}.hero-actions a{flex:1 1 100%;justify-content:center;padding:13px 16px}}
/* draft v3: measured smaller hero actions + engine pills (Jiannis, mobile) */
.hero-actions{gap:8px;margin:0 0 14px}
.hero-actions a{font-size:.92rem;padding:9px 16px;box-shadow:0 0 16px #43d9e855}
.hero-actions a.codes-btn{box-shadow:0 0 16px #f0a04344}
.parts{gap:7px}
.parts span{font-size:.85rem;padding:6px 11px}
@media(max-width:760px){
 .hero-actions{gap:7px;margin:0 0 12px}
 .hero-actions a{flex:0 1 min(86%,310px);justify-content:center;font-size:.9rem;padding:8px 14px}
 .parts{gap:6px}
 .parts span{font-size:.79rem;padding:5px 10px;letter-spacing:.02em}
}

/* draft v4: visible press-kit banner under manuals */
.ways > a.press-banner{border-color:#f0a04388;background:linear-gradient(125deg,#2b2118f5,#1d1a2ff5 60%,#251d3bf5)}
.ways > a.press-banner:before{background:linear-gradient(#ffb35c,#f08a1d,#ff4dff)}
.ways > a.press-banner strong{color:#ffb35c;text-shadow:0 0 10px #ff8c00cc,0 0 24px #f0a04399}
.ways > a.press-banner:hover{border-color:#ffb35c;box-shadow:0 16px 34px #0006,0 0 20px #f0a04333}
</style>
</head>
<body>
<main>
<div class="lang-switch" role="group" aria-label="Language / Γλώσσα">
<span class="rating-top" aria-label="Rate Camel Groove / Βαθμολόγησε το Camel Groove"><span class="rating-label"><span class="lang-en">Rate</span><span class="lang-el">Βαθμολόγησε</span></span><span class="rating-stars" role="radiogroup" aria-label="Stars / Αστέρια"><button type="button" data-stars="1" role="radio" aria-checked="false" aria-label="1 star / 1 αστέρι" title="1/5">★</button><button type="button" data-stars="2" role="radio" aria-checked="false" aria-label="2 stars / 2 αστέρια" title="2/5">★</button><button type="button" data-stars="3" role="radio" aria-checked="false" aria-label="3 stars / 3 αστέρια" title="3/5">★</button><button type="button" data-stars="4" role="radio" aria-checked="false" aria-label="4 stars / 4 αστέρια" title="4/5">★</button><button type="button" data-stars="5" role="radio" aria-checked="false" aria-label="5 stars / 5 αστέρια" title="5/5">★</button></span><span class="rating-avg" id="rating-avg"></span></span><button type="button" id="lang-en" aria-pressed="true">EN</button>
<button type="button" id="lang-el" aria-pressed="false">ΕΛ</button>
</div>
<nav class="social-icons" aria-label="JiannisCamel social media">
<a href="https://www.facebook.com/CamelGrooveFM1" target="_blank" rel="noopener" aria-label="Facebook" title="Facebook"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M13.5 21v-7h2.4l.4-3h-2.8V9.1c0-.9.3-1.5 1.6-1.5h1.3V4.9c-.3 0-1.1-.1-2-.1-2 0-3.4 1.2-3.4 3.5V11H8.5v3H11v7h2.5z"/></svg></a>
<a href="https://www.instagram.com/jiannis_camel/" target="_blank" rel="noopener" aria-label="Instagram" title="Instagram"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 8.8A3.2 3.2 0 1 0 12 15.2 3.2 3.2 0 0 0 12 8.8zm0-2.1a5.3 5.3 0 1 1 0 10.6 5.3 5.3 0 0 1 0-10.6zm6.9-.3a1.2 1.2 0 1 1-2.4 0 1.2 1.2 0 0 1 2.4 0zM12 4.2c2.5 0 2.8 0 3.8.1 2.6.1 3.8 1.3 3.9 3.9 0 1 .1 1.3.1 3.8s0 2.8-.1 3.8c-.1 2.6-1.3 3.8-3.9 3.9-1 .1-1.3.1-3.8.1s-2.8 0-3.8-.1c-2.6-.1-3.8-1.3-3.9-3.9-.1-1-.1-1.3-.1-3.8s0-2.8.1-3.8c.1-2.6 1.3-3.8 3.9-3.9 1-.1 1.3-.1 3.8-.1M12 2.5c-2.6 0-2.9 0-3.9.1-3.4.2-5.2 2-5.4 5.4 0 1-.1 1.3-.1 4s0 3 .1 4c.2 3.4 2 5.2 5.4 5.4 1 .1 1.3.1 3.9.1s2.9 0 3.9-.1c3.4-.2 5.2-2 5.4-5.4.1-1 .1-1.3.1-4s0-3-.1-4c-.2-3.4-2-5.2-5.4-5.4-1-.1-1.3-.1-3.9-.1z"/></svg></a>
<a href="https://www.tiktok.com/@jianniscamel1" target="_blank" rel="noopener" aria-label="TikTok" title="TikTok"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M16.6 3c.4 2 1.8 3.4 3.9 3.6v3c-1.5 0-2.8-.5-3.9-1.3v6.2c0 3.4-2.4 5.5-5.4 5.5A5.2 5.2 0 0 1 6 14.8c0-3 2.3-5.2 5.4-5.1v3.1c-1.3-.3-2.4.6-2.4 2 0 1.2.9 2.1 2.1 2.1 1.4 0 2.4-1 2.4-2.7V3h3.1z"/></svg></a>
<a href="https://www.youtube.com/@Jiannis-Camel" target="_blank" rel="noopener" aria-label="YouTube" title="YouTube"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M21.6 7.2a2.5 2.5 0 0 0-1.8-1.8C18.3 5 12 5 12 5s-6.3 0-7.8.4A2.5 2.5 0 0 0 2.4 7.2 26 26 0 0 0 2 12a26 26 0 0 0 .4 4.8 2.5 2.5 0 0 0 1.8 1.8c1.5.4 7.8.4 7.8.4s6.3 0 7.8-.4a2.5 2.5 0 0 0 1.8-1.8A26 26 0 0 0 22 12a26 26 0 0 0-.4-4.8zM10 15.2V8.8L15.5 12z"/></svg></a>
</nav>
<section class="hero">
<img class="brand-mark" src="img/jc-logo.png" alt="JC logo">
<div class="hero-copy">
<p class="kicker">JIANNISCAMEL PRESENTS</p>
<h1>CAMEL GROOVE</h1>
<p class="tagline"><span class="lang-en">Techno meets rebetiko. One compact groovebox.</span><span class="lang-el">Το techno συναντά το ρεμπέτικο. Ένα μικρό groovebox.</span></p>
<div class="hero-actions"><a href="emu/"><span class="lang-en">▶ Play in the emulator</span><span class="lang-el">▶ Παίξε στον emulator</span></a><a class="codes-btn" href="codes/"><span class="lang-en">Song codes CG</span><span class="lang-el">Κωδικοί κομματιών CG</span></a></div>
<div class="parts" aria-label="Instrument engines"><span>808 DRUMS</span><span>303A ACID</span><span>SYNTH 1 BASS</span><span>SYNTH 2 VA/FM/PLUCK</span><span>SYNTH 3</span><span class="rebetiko">TECHNO REBETIKO</span><span>BREAKBEAT</span></div>

</div>
<div class="hero-visual"><img class="hero-image" src="img/fm1-blue-hero.webp" alt="M-VAVE FM-1 synthesizer in transparent blue case running CAMEL GROOVE"><a class="version-badge" href="install/" aria-label="CAMEL GROOVE __VERSION__ — Install / Εγκατάσταση">CAMEL GROOVE __VERSION____DRAFT_TAG__</a></div>
</section>
<div class="top-row">
<div class="top-col">
  <a href="emu/" class="card emu-top"><span class="emu-head"><img class="emu-icon" src="img/fm1-blue-hero.webp" alt="M-VAVE FM-1 synthesizer"><span class="emu-title"><span class="emu-kicker">Emulator</span><strong><span class="lang-en">Try it in the browser</span><span class="lang-el">Δοκίμασέ το στον browser</span></strong></span></span><span class="lang-en">Play it here with mouse, touch or keyboard — same code as the FM-1, no device needed.</span><span class="lang-el">Παίξε το εδώ με ποντίκι, αφή ή πληκτρολόγιο — ίδιος κώδικας με το FM-1, χωρίς συσκευή.</span></a>
<section class="listen" aria-label="Listen / Άκου">
<strong><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M11 33v-9a13 13 0 0 1 26 0v9"/><rect x="6" y="30" width="9" height="13" rx="3.5"/><rect x="33" y="30" width="9" height="13" rx="3.5"/><path d="M21 18.5v11l9-5.5z" fill="currentColor" stroke="none"/></svg><span class="lang-en">Listen</span><span class="lang-el">Άκου</span></strong>
<span class="track-row"><span class="track">TECHNO ACID</span>
<audio controls preload="none" src="audio/techno-acid.mp3" aria-label="Techno acid, generated by Camel Groove"></audio></span>
<span class="track-row"><span class="track">TECHNO REBETIKO<br><small>zeibekiko 9/8</small></span>
<audio controls preload="none" src="audio/techno-rebetiko.mp3" aria-label="Techno rebetiko, generated by Camel Groove"></audio></span>
<span class="track-row"><span class="track">BREAKBEAT</span>
<audio controls preload="none" src="audio/breakbeat.mp3" aria-label="Breakbeat, generated by Camel Groove"></audio></span>
<span class="note"><span class="lang-en">All three made by CAMEL GROOVE itself. JAM page: 7th white key techno, 8th techno rebetiko, 9th breakbeat.</span><span class="lang-el">Και τα τρία φτιαγμένα από το ίδιο το CAMEL GROOVE. Σελίδα JAM: 7ο άσπρο πλήκτρο techno, 8ο techno rebetiko, 9ο breakbeat.</span></span>
<script>document.querySelectorAll(".listen audio").forEach(function(a){a.addEventListener("play",function(){document.querySelectorAll(".listen audio").forEach(function(b){if(b!==a)b.pause();});});});</script>
</section>
</div>
<div class="top-col">
  <div class="card midi-card"><strong><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="14" cy="24" r="10"/><circle cx="9" cy="26" r="1.7" fill="currentColor" stroke="none"/><circle cx="11.5" cy="20.5" r="1.7" fill="currentColor" stroke="none"/><circle cx="16.5" cy="20.5" r="1.7" fill="currentColor" stroke="none"/><circle cx="19" cy="26" r="1.7" fill="currentColor" stroke="none"/><circle cx="14" cy="29.5" r="1.7" fill="currentColor" stroke="none"/><circle cx="34" cy="24" r="10"/><circle cx="29" cy="26" r="1.7" fill="currentColor" stroke="none"/><circle cx="31.5" cy="20.5" r="1.7" fill="currentColor" stroke="none"/><circle cx="36.5" cy="20.5" r="1.7" fill="currentColor" stroke="none"/><circle cx="39" cy="26" r="1.7" fill="currentColor" stroke="none"/><circle cx="34" cy="29.5" r="1.7" fill="currentColor" stroke="none"/></svg><span class="lang-en">MIDI sync — your synths, in time</span><span class="lang-el">MIDI sync — τα synths σου, στον ρυθμό</span></strong><span class="lang-en">The <a href="emu/">browser emulator</a> syncs your synths over MIDI: tick as many as you like, press PLAY, all get clock + start/stop together. Offset slider (ms) for your chain. Chrome/Edge, opt-in only.</span><span class="lang-el">Ο <a href="emu/">emulator στον browser</a> συγχρονίζει τα synths σου μέσω MIDI: τίκαρε όσα θες, πάτα PLAY, όλα παίρνουν clock + start/stop μαζί. Ρυθμιστής μετατόπισης (ms) για την αλυσίδα σου. Chrome/Edge, μόνο αν το ανοίξεις.</span></div>
  <div class="card screen-card"><strong><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="6" y="9" width="36" height="25" rx="3"/><path d="M18 41h12M24 34v7"/></svg><span class="lang-en">Your FM-1 screen on your computer</span><span class="lang-el">Η οθόνη στον υπολογιστή σου</span></strong><span class="lang-en"><a href="mirror/">See the screen big</a> — live on your computer while you play the real buttons (Chrome/Edge/Opera, USB). Or <a href="https://charlesvestal.github.io/fm1-reader/">hear it spoken</a> with the screen reader. It can lag a moment while playing; it catches up itself.</span><span class="lang-el"><a href="mirror/">Δες την οθόνη μεγάλη</a> — ζωντανά στον υπολογιστή σου ενώ παίζεις με τα πραγματικά κουμπιά (Chrome/Edge/Opera, USB). Ή <a href="https://charlesvestal.github.io/fm1-reader/">άκουσέ την να διαβάζεται</a> με τον screen reader. Μπορεί να καθυστερήσει λίγο όσο παίζει· συνέρχεται μόνη της.</span></div>
</div>
</div>
<nav class="ways" aria-label="CAMEL GROOVE project">
  <div class="card"><strong><a href="install/"><span style="color:#4dd2ff"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M24 7v24m0 0-9-9m9 9 9-9M9 41h30"/></svg></span><span class="lang-en">Install v__VERSION____DRAFT_TAG__</span><span class="lang-el">Εγκατάσταση v__VERSION____DRAFT_TAG__</span></a> <a class="new" href="new/"><span class="lang-en">What's new?</span><span class="lang-el">Τι άλλαξε;</span></a></strong><span class="lang-en">Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span><span class="lang-el">Σύνδεσε το FM-1 με USB και εγκατάστησε από Chrome ή Edge. Δεν χρειάζεται να εγκαταστήσεις τίποτα στον υπολογιστή σου.</span></div>
  <div class="card donate"><strong><span style="color:#ffd24d"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="8" y="20" width="32" height="8"/><path d="M12 28v13h24V28M24 20v21M24 20c-6 0-9-2.5-9-6 0-3 2.5-5 5-4 3 1 4 6 4 10zm0 0c6 0 9-2.5 9-6 0-3-2.5-5-5-4-3 1-4 6-4 10z"/></svg></span><span class="lang-en">Support Camel Groove</span><span class="lang-el">Στήριξε το Camel Groove</span></strong><span class="lang-en">Camel Groove is free and open source, made with love. If it makes you smile, you can leave a small tip — thank you.</span><span class="lang-el">Το Camel Groove είναι ελεύθερο και ανοιχτού κώδικα, φτιαγμένο με αγάπη. Αν σε κάνει να χαμογελάς, μπορείς να αφήσεις ένα μικρό φιλοδώρημα — ευχαριστώ.</span><span class="donate-links"><a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a><a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a></span></div>
  <a href="manual/"><strong><span style="color:#39ff8e"><svg class="card-icon card-icon-right" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M24 13c-4-3.5-9-5-16-5v29c7 0 12 1.5 16 5 4-3.5 9-5 16-5V8c-7 0-12 1.5-16 5zm0 0v29"/></svg></span><span class="lang-en">User manuals · English / Ελληνικά</span><span class="lang-el">Οδηγοί χρήσης · English / Ελληνικά</span></strong><span class="lang-en">Choose the English or Greek beta manual, or open the current general user guide.</span><span class="lang-el">Διάλεξε τον αγγλικό ή τον ελληνικό οδηγό beta, ή άνοιξε τον τρέχοντα γενικό οδηγό χρήσης.</span></a>
  <a class="press-banner" href="press/"><strong><span style="color:#ffb35c"><svg class="card-icon card-icon-right" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M7 12h26v28H13a6 6 0 0 1-6-6z"/><path d="M7 34a6 6 0 0 1 6 6"/><path d="M33 18h6a2 2 0 0 1 2 2v14a6 6 0 0 1-6 6h-2"/><path d="M12 18h7M12 24h16M12 30h10"/><rect x="21" y="15" width="6" height="9" rx="3"/><path d="M19 21a5 5 0 0 0 10 0M24 26v4"/></svg></span><span class="lang-en">Press kit — writing about Camel Groove?</span><span class="lang-el">Press kit — γράφεις για το Camel Groove;</span></strong><span class="lang-en">Ready text, posters, videos and images for articles, videos and posts — copy, download, publish.</span><span class="lang-el">Έτοιμο κείμενο, αφίσες, βίντεο και εικόνες για άρθρα, βίντεο και αναρτήσεις — αντίγραψε, κατέβασε, δημοσίευσε.</span></a>
  <a href="backup/"><strong><span style="color:#4dd2ff"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 6h19l7 7v29H12z"/><path d="M17 6v11h16V6M17 42V28h16v14"/></svg></span><span class="lang-en">Back up your project</span><span class="lang-el">Κράτα αντίγραφο του project σου</span></strong><span class="lang-en">Save your project to a file and load it back later. You can keep as many as you like.</span><span class="lang-el">Αποθήκευσε το project σου σε αρχείο και φόρτωσέ το ξανά αργότερα. Κράτα όσα θέλεις.</span></a>
  <a href="codes/"><strong><span style="color:#43e4ee"><svg class="card-icon card-icon-right" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="6" y="14" width="36" height="20" rx="4"/><path d="M13 24h.01M20 24h.01M27 24h.01M34 24h.01" stroke-width="5"/></svg></span><span class="lang-en">Song codes CG-xxxx</span><span class="lang-el">Κωδικοί κομματιών CG-xxxx</span></strong><span class="lang-en">Same code, same track. Play ready techno, techno rebetiko and breakbeat (CG-B) codes in the emulator, and share your own.</span><span class="lang-el">Ίδιος κωδικός, ίδιο κομμάτι. Παίξε έτοιμους κωδικούς techno, techno rebetiko και breakbeat (CG-B) στον emulator, και μοιράσου τους δικούς σου.</span></a>
  <a href="licenses/"><strong><span style="color:#c49aff"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M14 5h20v38H14z"/><path d="M19 14h10M19 21h10M19 28h6"/><circle cx="31" cy="36" r="5"/><path d="M29 40l-1.5 5L31 43l3.5 2L33 40"/></svg></span><span class="lang-en">Licenses &amp; credits</span><span class="lang-el">Άδειες &amp; αναφορές</span></strong><span class="lang-en">Open-source licenses, font notices and third-party attributions.</span><span class="lang-el">Άδειες ανοιχτού κώδικα, σημειώσεις γραμματοσειρών και αναφορές τρίτων.</span></a>
  <a href="firmware/__PKG__" download data-camel-download="__VERSION__"><strong><span style="color:#39ff8e"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M24 6v22m0 0-8-8m8 8 8-8"/><path d="M8 34v6a2 2 0 0 0 2 2h28a2 2 0 0 0 2-2v-6"/></svg></span><span class="lang-en">Download CAMEL GROOVE __PKG__</span><span class="lang-el">Κατέβασε το CAMEL GROOVE __PKG__</span></strong><span class="lang-en">For the command-line installer: <code>python3 tools/fm1_install.py __PKG__</code></span><span class="lang-el">Για εγκατάσταση από γραμμή εντολών: <code>python3 tools/fm1_install.py __PKG__</code></span></a>
  __SOURCE_CARD__
  <div class="card community"><strong><span style="color:#ff4dff"><svg class="card-icon" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="17" cy="17" r="6"/><path d="M6 41c0-6 5-10 11-10s11 4 11 10"/><circle cx="34" cy="19" r="5"/><path d="M33 31c5 0 9 3.5 9 9"/></svg></span><span class="lang-en">Community &amp; feedback</span><span class="lang-el">Κοινότητα &amp; σχόλια</span></strong><span class="lang-en">Found a bug, or have an idea? <a href="https://github.com/JiannisCamel/camel-groove/issues">Open an issue on GitHub</a> — or browse the <a href="https://github.com/JiannisCamel/camel-groove">production source code</a> (the repository carries the __PRODUCTION_VERSION__ production source, GPL-3.0-only). Greek or English, both welcome.</span><span class="lang-el">Βρήκες λάθος ή έχεις ιδέα; <a href="https://github.com/JiannisCamel/camel-groove/issues">Άνοιξε ένα issue στο GitHub</a> — ή δες τον <a href="https://github.com/JiannisCamel/camel-groove">πηγαίο κώδικα της production έκδοσης</a> (το αποθετήριο έχει τον πηγαίο κώδικα της __PRODUCTION_VERSION__, GPL-3.0-only). Ελληνικά ή αγγλικά, και τα δύο ευπρόσδεκτα.</span></div>
</nav>
<p class="press-small"><span class="lang-en">Writing about Camel Groove?</span><span class="lang-el">Γράφεις για το Camel Groove;</span> <a href="press/">Press kit</a> <span class="lang-en">— ready text, posters, videos and images.</span><span class="lang-el">— έτοιμο κείμενο, αφίσες, βίντεο και εικόνες.</span></p>
<section class="screens-panel" aria-label="Screens / Οθόνες">
<h2><span class="lang-en">Inside Camel Groove</span><span class="lang-el">Μέσα στο Camel Groove</span></h2>
<div class="screens">
<figure><img src="img/screen-jam.png" alt="JAM page: INTRO, THEME, ANSWER, ENDING, AUTO, FILL, TECHNO, REBETIKO, BREAKBEAT"><figcaption><b>JAM</b> — <span class="lang-en">call the sections live while the song plays.</span><span class="lang-el">κάλεσε τα μέρη ζωντανά ενώ παίζει το κομμάτι.</span></figcaption></figure>
<figure><img src="img/screen-perfx.png" alt="PERFX page: 16 performance effects"><figcaption><b>PERFX</b> — <span class="lang-en">16 performance effects under your fingers.</span><span class="lang-el">16 εφέ performance στα δάχτυλά σου.</span></figcaption></figure>
<figure><img src="img/screen-mixer.png" alt="HOME mixer: five channels with level, filter, reverb and delay"><figcaption><b>MIXER</b> — <span class="lang-en">open and close the five channels as you jam.</span><span class="lang-el">άνοιγε και κλείνε τα πέντε κανάλια καθώς τζαμάρεις.</span></figcaption></figure>
<figure><img src="img/screen-oneshot.png" alt="1-SHOT page: 12 layered synth loops + 4 drum FX fills (SUBDUB, KICKFIL, ACID, ETHBASS, STAB, DARKCHD, ARP, ETHARP, PLUCK, HOOK, PULSE, OCTARP, SNRROLL, TOMFILL, HATFILL, SWELL)"><figcaption><b>1-SHOT</b> — <span class="lang-en">12 layered synth loops + 4 drum fills to throw over the playing track — they land on the beat whenever you press.</span><span class="lang-el">12 layered synth loops + 4 drum fills για να ρίχνεις πάνω στο κομμάτι — πέφτουν στον ρυθμό όποτε κι αν πατήσεις.</span></figcaption></figure>
<figure><img src="img/screen-synth3.png" alt="SYNTH 3 page: eight presets, cutoff, resonance, envelope, mod"><figcaption><b>SYNTH 3</b> — <span class="lang-en">eight techno synthesizer presets: acid lead, pad, stab, acid line, pluck, basses, chord stab.</span><span class="lang-el">οκτώ techno synthesizer presets: acid lead, pad, stab, acid line, pluck, μπάσα, chord stab.</span></figcaption></figure>
<figure><img src="img/screen-rebetiko.png" alt="REBETIKO page: Hijaz zeibekiko song generation"><figcaption><b>REBETIKO</b> — <span class="lang-en">a zeibekiko song in the dromos you choose, generated from your seed notes.</span><span class="lang-el">ζεϊμπέκικο τραγούδι στον δρόμο που διαλέγεις, από τις νότες που δίνεις.</span></figcaption></figure>
<figure><img src="img/screen-home.png" alt="HOME page: five parts, patterns, tempo, swing, filter, pump"><figcaption><b>HOME</b> — <span class="lang-en">all five parts at a glance: patterns, mutes, tempo.</span><span class="lang-el">και τα πέντε μέρη με μια ματιά: patterns, mutes, tempo.</span></figcaption></figure>
</div>
</section>
<section class="changed">
<h2><span class="lang-en">What changed</span><span class="lang-el">Τι άλλαξε</span></h2>
<ul>
<li><b class="ver">0.2.64</b> <span class="lang-en">— patterns generated from now on remember their own instruments: switch between techno, techno-rebetiko and breakbeat patterns and each plays with its own cast, no need to reselect the genre first. Preset changes on a pattern stay with that pattern. Changing genre on JAM now always asks first (CLEARS THIS PATTERN), techno to breakbeat and back included. Old saved patterns keep the saved sound; behind the bouzouki the kompania is guitar/baglamas again, never the old electric-guitar sound. Sound itself unchanged from 0.2.63; same song code, same track.</span><span class="lang-el">— τα patterns που φτιάχνονται από τώρα θυμούνται τα δικά τους όργανα: αλλάζεις ανάμεσα σε techno, techno-rebetiko και breakbeat patterns και το καθένα παίζει με τα δικά του, χωρίς να ξαναδιαλέξεις είδος. Οι αλλαγές preset σε ένα pattern μένουν σε αυτό. Η αλλαγή είδους στη JAM ρωτάει τώρα πάντα πρώτα (CLEARS THIS PATTERN), και techno προς breakbeat και αντίστροφα. Τα παλιά αποθηκευμένα patterns κρατούν τον αποθηκευμένο ήχο· πίσω από το μπουζούκι η κομπανία είναι ξανά κιθάρα/μπαγλαμάς, ποτέ ο παλιός ήχος ηλεκτρικής κιθάρας. Ο ήχος ίδιος με 0.2.63· ίδιος κωδικός, ίδιο κομμάτι.</span></li>
<li><b class="ver">0.2.63</b> <span class="lang-en">— cleaner synthesized bouzouki (nearly dry while playing, Stop clears the echo), distinct PIRAEUS / SMYRNA / ZEIBEKIKO DUB / HASAPIKO worlds and fills, many more breakbeat-soft and techno phrases. Song codes make a different track than in 0.2.61. (0.2.62 was withdrawn.)</span><span class="lang-el">— καθαρότερο συνθετικό μπουζούκι (σχεδόν ξηρό ενώ παίζει, το Stop καθαρίζει το echo), ξεχωριστοί κόσμοι ΠΕΙΡΑΙΑΣ / ΣΜΥΡΝΗ / ZEIBEKIKO DUB / ΧΑΣΑΠΙΚΟ και γυρίσματα, πολύ περισσότερες φράσεις breakbeat-soft και techno. Οι κωδικοί κομματιών βγάζουν άλλο κομμάτι από την 0.2.61. (Η 0.2.62 αποσύρθηκε.)</span></li>
<li><b class="ver">0.2.61</b> <span class="lang-en">— production release: a third genre, BREAKBEAT, on the JAM page's 9th white key (7th techno, 8th techno rebetiko) — breakbeat/industrial with broken drums, no four-on-the-floor, a Prodigy-style synth and 303 attack; each press draws an aggressive or a softer track, so it is not always fast and hard. Breakbeat tracks carry CG-Bxxxx song codes (same code, same track; ready codes on the song-codes page). On JAM the white keys 10–16 and black keys 6–11 are now tap/hold performance effects — hold a key and the effect plays, let go and it stops; tap once to latch it on, tap again to switch it off. SYNTH 3 presets sit on knob 1 of the SYNTH page, so the white keys are steps again, and preset/filter changes are heard at once in the pattern.</span><span class="lang-el">— production release: τρίτο είδος, BREAKBEAT, στο 9ο άσπρο πλήκτρο της σελίδας JAM (7ο techno, 8ο techno rebetiko) — breakbeat/industrial με σπασμένα τύμπανα, χωρίς four-on-the-floor, synth σε στυλ Prodigy και επίθεση 303· κάθε πάτημα τραβάει επιθετικό ή πιο απαλό κομμάτι, όχι πάντα γρήγορο και σκληρό. Τα breakbeat κομμάτια έχουν κωδικούς CG-Bxxxx (ίδιος κωδικός, ίδιο κομμάτι· έτοιμοι κωδικοί στη σελίδα κωδικών). Στη JAM τα άσπρα πλήκτρα 10–16 και τα μαύρα 6–11 είναι τώρα εφέ performance με πάτημα ή κράτημα — κράτα το πλήκτρο και το εφέ παίζει, άσ' το και σταματά· ένα πάτημα το κλειδώνει ανοιχτό, πάτημα ξανά το κλείνει, ή κράτα το όσο θέλεις. Τα presets του SYNTH 3 είναι στο knob 1 της σελίδας SYNTH, ώστε τα άσπρα πλήκτρα να είναι ξανά βήματα, και οι αλλαγές preset/φίλτρου ακούγονται αμέσως στο pattern.</span></li>
<li><b class="ver">0.2.60</b> <span class="lang-en">— previous production release: HASAPIKO ACID now plays true hasapiko 2/4 (16 steps, dum/tek) instead of zeibekiko 9/8; the other worlds stay zeibekiko. Both generators draw all 12 roots. The synthesized bouzouki is sharper and more live-sounding. New on the site: a song-codes page with ready CG-xxxx codes to play, a press kit, and an easier emulator page (Start here, tappable INTRO/BUILD/DROP/BREAK/AUTO, preset categories/favourites/compare, fullscreen snaps exactly to the synthesizer). Note: song codes CG-xxxx from 0.2.59 now make a different track — the same code still remakes the same track within 0.2.60.</span><span class="lang-el">— προηγούμενη production release: το HASAPIKO ACID παίζει τώρα αληθινό χασάπικο 2/4 (16 βήματα, dum/tek) αντί για ζεϊμπέκικο 9/8· οι άλλοι κόσμοι μένουν ζεϊμπέκικο. Και οι δύο generators τραβούν και τις 12 ρίζες. Το συνθετικό μπουζούκι είναι πιο οξύ και πιο live. Καινούρια στο site: σελίδα κωδικών με έτοιμους κωδικούς CG-xxxx για να παίξεις, press kit, και ευκολότερη σελίδα emulator («Ξεκίνα εδώ», πατήσιμα INTRO/BUILD/DROP/BREAK/AUTO, κατηγορίες/αγαπημένα/σύγκριση presets, fullscreen ακριβώς στο synthesizer). Σημείωση: οι κωδικοί CG-xxxx της 0.2.59 φτιάχνουν τώρα άλλο κομμάτι — ο ίδιος κωδικός ξαναφτιάχνει το ίδιο κομμάτι μέσα στην 0.2.60.</span></li>
<li><b class="ver">0.2.59</b> <span class="lang-en">— previous production release: more variety in every generated track — worlds and dromoi really change from track to track, and each dromos (HIJ, OUSAK, RAST, SABAH, HIJKAR) now phrases, harmonises and cadences in its own voice. When you generate, the blue banner shows the kind again — TECHNO ACID / DUB / ENERGY / ETHNIC, or the world and dromos (e.g. SMYRNA HIJKAR) — and stays long enough to read; the song code stays below. Protective fixes: FX distortion can no longer explode, the 303 stays stable under CPU overload, the CPU guard steps down smoothly one level at a time, kompania keeps the right strings when the guard limits voices, and one-shots never exceed their voice limit. Note: song codes CG-xxxx from 0.2.58 now make a different track — the same code still remakes the same track within 0.2.59.</span><span class="lang-el">— προηγούμενη production release: περισσότερη ποικιλία σε κάθε φτιαγμένο κομμάτι — κόσμοι και δρόμοι αλλάζουν πραγματικά από κομμάτι σε κομμάτι, και κάθε δρόμος (HIJ, OUSAK, RAST, SABAH, HIJKAR) φράζει, αρμονίζει και καταλήγει με δική του φωνή. Όταν φτιάχνεις κομμάτι, το μπλε banner δείχνει ξανά το είδος — TECHNO ACID / DUB / ENERGY / ETHNIC, ή τον κόσμο και τον δρόμο (π.χ. SMYRNA HIJKAR) — και μένει για να προλάβεις να το διαβάσεις· ο κωδικός μένει κάτω. Προστατευτικές διορθώσεις: το FX distortion δεν μπορεί πια να ξεφύγει, η 303 μένει σταθερή σε υπερφόρτωση CPU, το CPU guard κατεβαίνει ομαλά ένα-ένα επίπεδο, η kompania κρατά τις σωστές χορδές όταν το guard περιορίζει τις φωνές, και τα one-shots δεν ξεπερνούν ποτέ το όριο φωνών τους. Σημείωση: οι κωδικοί CG-xxxx της 0.2.58 φτιάχνουν τώρα άλλο κομμάτι — ο ίδιος κωδικός ξαναφτιάχνει το ίδιο κομμάτι μέσα στην 0.2.59.</span></li>
<li><b class="ver">0.2.58</b> <span class="lang-en">— previous production release: worlds for techno rebetiko — the 8th white key now draws a random world (PIRAEUS, SMYRNA, ZEIBEKIKO DUB, HASAPIKO ACID) and a random dromos (HIJ, OUSAK, RAST, SABAH, HIJKAR), not Hijaz every time; hold SEL and hold white key 1–4 to choose the world yourself. Both generators seat their instruments and levels better, Synth 2 draws its preset together with filter/envelope/FX shaping so the same preset sounds different every track, intro/build/drop/break turnarounds change from track to track, and one-shots now play at the same level as the track, not louder. Same song code, same world, dromos and track.</span><span class="lang-el">— προηγούμενη production release: κόσμοι για techno rebetiko — το 8ο άσπρο πλήκτρο τραβάει τώρα τυχαίο κόσμο (PIRAEUS, SMYRNA, ZEIBEKIKO DUB, HASAPIKO ACID) και τυχαίο δρόμο (HIJ, OUSAK, RAST, SABAH, HIJKAR), όχι Hijaz κάθε φορά· κράτα SEL και κράτα άσπρο πλήκτρο 1–4 για να διαλέξεις εσύ τον κόσμο. Και οι δύο generators κάθονται καλύτερα σε όργανα και εντάσεις, το Synth 2 τραβάει το preset μαζί με φίλτρα/envelope/FX shaping ώστε το ίδιο preset να ακούγεται αλλιώς κάθε κομμάτι, τα γυρίσματα intro/build/drop/break αλλάζουν από κομμάτι σε κομμάτι, και τα one-shots παίζουν τώρα στην ίδια ένταση με το κομμάτι, όχι πιο δυνατά. Ίδιος κωδικός, ίδιος κόσμος, δρόμος και κομμάτι.</span></li>
<li><b class="ver">0.2.57</b> <span class="lang-en">— previous production release: dromoi scale tables (OUSAK, RAST, SABAH, HIJKAR after HIJ on the REBETIKO page SCALE knob; AUTO still Hijaz), song code CG-xxxx on JAM (same code, same track), undo a generation (HOME+REC back, HOME+PLAY forward), lock a part (SEL+black 1–5), guided emulator with big Play techno / Play techno rebetiko buttons plus WAV/MIDI export, <a href="cheat-sheet.pdf">one-page cheat sheet</a>, homepage cards one per row on phones. Default sound unchanged.</span><span class="lang-el">— προηγούμενη production release: δρόμοι (OUSAK, RAST, SABAH, HIJKAR μετά το HIJ στο κουμπί SCALE της σελίδας REBETIKO· το AUTO μένει Hijaz), κωδικός κομματιού CG-xxxx στη JAM (ίδιος κωδικός, ίδιο κομμάτι), undo generation (HOME+REC πίσω, HOME+PLAY μπροστά), κλείδωμα μέρους (SEL+μαύρο 1–5), guided emulator με μεγάλα κουμπιά Play techno / Play techno rebetiko και export WAV/MIDI, <a href="cheat-sheet.pdf">cheat sheet μίας σελίδας</a>, κάρτες αρχικής μία ανά σειρά στο κινητό. Ο βασικός ήχος ίδιος.</span></li>
<li><b class="ver">0.2.56</b> <span class="lang-en">— previous production release: per-pattern closed drum tracks now follow the pattern during SONG playback too (the bars still decide the channels), and the installer asks for an explicit backup confirmation before flashing. Sound and projects unchanged.</span><span class="lang-el">— προηγούμενη production release: τα κλειστά drum tracks κάθε pattern ακολουθούν τώρα το pattern και στην αναπαραγωγή SONG (τα bars αποφασίζουν ακόμα τα κανάλια), και ο installer ζητά ρητή επιβεβαίωση backup πριν το flash. Ήχος και projects ίδια.</span></li>
<li><b class="ver">0.2.55</b> <span class="lang-en">— previous production release: cleaner bouzouki/baglamas string pots only; on HOME's 808 MIX page white keys stay the one-shots and every black key 1–11 throws the last sound (TRIPLET…STUTTER plus BOUNCE/WAVE/ROLL on black 9–11, no PERFX there — they live on the FX button's PERFX page), tap OCT+ alone for patterns 17–32; CLOCK OUT USB is the first GLOBAL MIDI row, ON by default, USB only (TRS is MIDI in only, no clock out); on JAM tap SAVE for a favourite copy into the next empty pattern plus project save, never overwriting (other pages SAVE normally); the emulator light-organ glow behind the panel and the waveform line inside the synthesizer now play on phones too (driven by the audio worklet's own output measurement, larger halo behind the panel, bold bright waveform, gentle single-hue pulse under reduced motion), desktop unchanged; each pattern remembers its own closed mixer channels and drum tracks (close drums+bass on P2, SAVE, P1 stays open), so a song is built pattern by pattern.</span><span class="lang-el">— προηγούμενη production release: καθαρότερα pots χορδών μόνο σε μπουζούκι/μπαγλαμά· στη σελίδα 808 MIX του HOME άσπρα τα one-shots και κάθε μαύρο πλήκτρο 1–11 ρίχνει τον τελευταίο ήχο (TRIPLET…STUTTER και BOUNCE/WAVE/ROLL στα μαύρα 9–11, όχι PERFX εκεί — ζουν στη σελίδα PERFX του κουμπιού FX), πάτα OCT+ μόνο του για patterns 17–32· CLOCK OUT USB πρώτη γραμμή στο GLOBAL MIDI, ON από προεπιλογή, μόνο USB (το TRS μόνο MIDI in, χωρίς clock out)· στη JAM πάτα SAVE για αγαπημένο αντίγραφο στο επόμενο άδειο pattern μαζί με αποθήκευση project, χωρίς ποτέ να γράφει πάνω σε pattern (στις άλλες σελίδες SAVE κανονικά)· το φωτορυθμικό πίσω από το panel και η γραμμή κυματομορφής μέσα στο synthesizer παίζουν τώρα και στο κινητό (από τη μέτρηση εξόδου του ίδιου του audio worklet, μεγαλύτερη λάμψη πίσω από το panel, έντονη φωτεινή κυματομορφή, ήπιος παλμός ενός χρώματος με reduced motion), PC αμετάβλητο· κάθε pattern θυμάται τα δικά του κλειστά κανάλια mixer και drum tracks (κλείσε drums+μπάσο στο P2, SAVE, το P1 μένει ανοιχτό), για χτίσιμο κομματιού pattern προς pattern.</span></li>
<li><b class="ver">0.2.54</b> <span class="lang-en">— previous production release: on the JAM page the red REC switch arms/cancels the REC LOOP, exactly knob 1's ARM/OFF (knob 1 keeps working; on every other page REC still toggles pattern recording, HOME + REC undo and SAVE + REC clear unchanged). Sound and projects are unchanged.</span><span class="lang-el">— προηγούμενη production release: στη σελίδα JAM ο κόκκινος διακόπτης REC οπλίζει/ακυρώνει το REC LOOP, ακριβώς το ARM/OFF του knob 1 (το knob 1 δουλεύει ακόμα· σε κάθε άλλη σελίδα το REC ενεργοποιεί/απενεργοποιεί την εγγραφή στο pattern, HOME + REC undo και SAVE + REC εκκαθάριση αμετάβλητα). Ήχος και projects ίδια.</span></li>
<li><b class="ver">0.2.53</b> <span class="lang-en">— REC LOOP on the JAM page — knob 1 REC/ARM, knob 2 BARS, knob 3 PLAY, knob 4 CLEAR, no SELECT walk; while armed/recording the white keys are the one-shots and the screen shows REC ARMED / RECORDING. The old 1-SHOT REC page stays. Sound and projects are unchanged.</span><span class="lang-el">— REC LOOP στη σελίδα JAM — knob 1 REC/ARM, knob 2 BARS, knob 3 PLAY, knob 4 CLEAR, χωρίς διαδρομή SELECT· όσο είναι οπλισμένο/γράφει τα άσπρα πλήκτρα είναι τα one-shots και η οθόνη δείχνει REC ARMED / RECORDING. Η παλιά σελίδα 1-SHOT REC μένει. Ήχος και projects ίδια.</span></li>
<li><b class="ver">0.2.52</b> <span class="lang-en">— HOME now gathers the live pages — press HOME once for JAM (channels open/close on black keys 1–5), again for the whole MIXER, again for the 808 MIX faders (black 1–11 PERFX, white 1–16 one-shots, ALGO picks the track), again for SONG (the P1 bars), again back to JAM; FX opens straight on PERFX. Sound and projects are unchanged.</span><span class="lang-el">— το HOME μαζεύει τις ζωντανές σελίδες — HOME μία φορά JAM (κανάλια ανοίγουν/κλείνουν στα μαύρα 1–5), ξανά MIXER ολόκληρος, ξανά 808 MIX faders (μαύρα 1–11 PERFX, άσπρα 1–16 one-shots, ALGO διαλέγει track), ξανά SONG (τα P1 bars), ξανά πίσω JAM· το FX ανοίγει κατευθείαν στο PERFX. Ήχος και projects ίδια.</span></li>
<li><b class="ver">0.2.51</b> <span class="lang-en">— the instrument now boots straight onto the JAM page, with intro / build / drop / break on screen and TECHNO and REBETIKO one press away. Sound and projects are unchanged.</span><span class="lang-el">— το όργανο ανοίγει κατευθείαν στη σελίδα JAM, με intro / build / drop / break στην οθόνη και TECHNO και REBETIKO ένα πάτημα μακριά. Ήχος και projects ίδια.</span></li>
<li><b class="ver">0.2.50</b> <span class="lang-en">— changing page while playing no longer sticks the two pages together: the viewer holds the old page whole until the new one has fully arrived and shows it at once, and meters/scope/playhead updates wait while it lands instead of stealing speed. Sound, TECHNO style, techno rebetiko, levels and projects are unchanged.</span><span class="lang-el">— η αλλαγή σελίδας όσο παίζει δεν κολλάει πια τις δύο σελίδες μαζί: η προβολή κρατά την παλιά σελίδα ολόκληρη μέχρι να φτάσει όλη η νέα και τη δείχνει μονομιάς, και οι ενημερώσεις meters/scope/playhead περιμένουν όσο προσγειώνεται αντί να κλέβουν ταχύτητα. Ήχος, TECHNO στυλ, techno rebetiko, εντάσεις και projects ίδια.</span></li>
</ul>
<p class="changed-more"><a href="new/"><span class="lang-en">Older versions…</span><span class="lang-el">Παλιότερες εκδόσεις…</span></a></p>
</section>
<section class="faq" aria-label="FAQ">
<h2><span class="lang-en">Frequently asked questions</span><span class="lang-el">Συχνές ερωτήσεις</span></h2>
<details><summary><span class="lang-en">What is Camel Groove?</span><span class="lang-el">Τι είναι το Camel Groove;</span></summary>
<p><span class="lang-en">Free, open-source firmware for the M-VAVE FM-1 groovebox, by JiannisCamel: 808 drums, 303A acid, Synth 1 bass, Synth 2 VA/FM/PLUCK and SYNTH 3 — five parts that generate and play techno, techno rebetiko and breakbeat. All sounds are synthesized on the device; the rebetiko strings (bouzouki, baglamas, tzouras, guitar) are synthesized too, no recordings.</span><span class="lang-el">Ελεύθερο firmware ανοιχτού κώδικα για το groovebox M-VAVE FM-1, από τον JiannisCamel: drums 808, 303A acid, μπάσο Synth 1, Synth 2 VA/FM/PLUCK και SYNTH 3 — πέντε μέρη που φτιάχνουν και παίζουν techno, techno rebetiko και breakbeat. Όλοι οι ήχοι συντίθενται στη συσκευή· και τα ρεμπέτικα έγχορδα (μπουζούκι, μπαγλαμάς, τζουράς, κιθάρα) είναι συνθετικά, χωρίς ηχογραφήσεις.</span></p></details>
<details><summary><span class="lang-en">How do I install it?</span><span class="lang-el">Πώς το εγκαθιστώ;</span></summary>
<p><span class="lang-en">Back up your project first (next question). Then connect the FM-1 by USB, open the <a href="install/">installer page</a> in Chrome or Edge, and follow the steps there — nothing to install on your computer. Custom firmware is at your own risk; you can always go back to the official firmware with M-VAVE's M-UPGRADE.</span><span class="lang-el">Πρώτα κράτα αντίγραφο του project σου (επόμενη ερώτηση). Μετά σύνδεσε το FM-1 με USB, άνοιξε τη <a href="install/">σελίδα εγκατάστασης</a> σε Chrome ή Edge και ακολούθησε τα βήματα εκεί — δεν εγκαθιστάς τίποτα στον υπολογιστή σου. Το custom firmware είναι με δική σου ευθύνη· μπορείς πάντα να γυρίσεις στο επίσημο firmware με το M-UPGRADE της M-VAVE.</span></p></details>
<details><summary><span class="lang-en">How do I back up my project?</span><span class="lang-el">Πώς κρατάω αντίγραφο του project μου;</span></summary>
<p><span class="lang-en">Open the <a href="backup/">backup page</a> in Chrome or Edge with the FM-1 on USB: save your project to a .x0b file, and load it back later from the same page. The same file moves a track between the emulator and the device.</span><span class="lang-el">Άνοιξε τη <a href="backup/">σελίδα backup</a> σε Chrome ή Edge με το FM-1 σε USB: αποθήκευσε το project σου σε αρχείο .x0b και φόρτωσέ το ξανά αργότερα από την ίδια σελίδα. Το ίδιο αρχείο μεταφέρει κομμάτι ανάμεσα σε emulator και συσκευή.</span></p></details>
<details><summary><span class="lang-en">Can I try it without an FM-1?</span><span class="lang-el">Μπορώ να το δοκιμάσω χωρίς FM-1;</span></summary>
<p><span class="lang-en">Yes — the <a href="emu/">browser emulator</a> runs the same code as the device. Play it with a mouse, a touch screen or the keyboard, and export your track as .x0b for a real FM-1 later.</span><span class="lang-el">Ναι — ο <a href="emu/">emulator στον browser</a> τρέχει τον ίδιο κώδικα με τη συσκευή. Παίξε με ποντίκι, οθόνη αφής ή πληκτρολόγιο, και εξήγαγε το κομμάτι σου ως .x0b για πραγματικό FM-1 αργότερα.</span></p></details>
<details><summary><span class="lang-en">Techno, techno rebetiko or breakbeat — how do I generate a track?</span><span class="lang-el">Techno, techno rebetiko ή breakbeat — πώς φτιάχνω κομμάτι;</span></summary>
<p><span class="lang-en">Go to the JAM page. Press the 7th white key for a techno track (acid, dub, energy or ethnic style), the 8th white key for techno rebetiko — bouzouki and baglamas over a techno beat, zeibekiko 9/8 in a random world and dromos (PIRAEUS/SMYRNA/ZEIBEKIKO DUB/HASAPIKO ACID; HIJ/OUSAK/RAST/SABAH/HIJKAR) — or the 9th white key for breakbeat: broken drums with no four-on-the-floor, a Prodigy-style synth, aggressive or softer from press to press. Every generated track starts on the intro and holds it; call build, drop and break with the white keys, or press the 5th white key (AUTO) to let it run by itself.</span><span class="lang-el">Πήγαινε στη σελίδα JAM. Πάτα το 7ο άσπρο πλήκτρο για techno κομμάτι (acid, dub, energy ή ethnic στυλ), το 8ο άσπρο πλήκτρο για techno rebetiko — μπουζούκι και μπαγλαμάς πάνω σε techno ρυθμό, ζεϊμπέκικο 9/8 σε τυχαίο κόσμο και δρόμο (PIRAEUS/SMYRNA/ZEIBEKIKO DUB/HASAPIKO ACID· HIJ/OUSAK/RAST/SABAH/HIJKAR) — ή το 9ο άσπρο πλήκτρο για breakbeat: σπασμένα τύμπανα χωρίς four-on-the-floor, synth σε στυλ Prodigy, επιθετικό ή πιο απαλό από πάτημα σε πάτημα. Κάθε φτιαγμένο κομμάτι ξεκινά στο intro και το κρατά· κάλεσε build, drop και break με τα άσπρα πλήκτρα, ή πάτα το 5ο άσπρο πλήκτρο (AUTO) να τρέξει μόνο του.</span></p></details>
<details><summary><span class="lang-en">Is it free? Can I support it?</span><span class="lang-el">Είναι δωρεάν; Μπορώ να το στηρίξω;</span></summary>
<p><span class="lang-en">Camel Groove is free software under GPL-3.0-only. If it makes you smile, a small tip via <a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a> or <a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a> is very welcome — thank you.</span><span class="lang-el">Το Camel Groove είναι ελεύθερο λογισμικό με άδεια GPL-3.0-only. Αν σε κάνει να χαμογελάς, ένα μικρό φιλοδώρημα μέσω <a href="https://paypal.com/paypalme/jantonitsas" rel="noopener">PayPal</a> ή <a href="https://buymeacoffee.com/jianniscamel" rel="noopener">Buy Me a Coffee</a> είναι πολύ ευπρόσδεκτο — ευχαριστώ.</span></p></details>
</section>
<div class="footer-notes">
<p class="small"><span class="lang-en">To restore official firmware, use M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>. For older versions, use "Back to the stock firmware" in the installer. M-VAVE and FM-1 are trademarks of their owners.</span><span class="lang-el">Για να γυρίσεις στο επίσημο firmware, χρησιμοποίησε το M-UPGRADE της M-VAVE από το <a href="https://www.m-vave.com/download">m-vave.com/download</a>. Για παλιότερες εκδόσεις, το «Back to the stock firmware» στον installer. Τα M-VAVE και FM-1 είναι σήματα των ιδιοκτητών τους.</span></p>
<p class="small"><span class="lang-en">Anonymous statistics: visits, firmware downloads and completed installs are counted without cookies or persistent identifiers; no IP addresses or full browser strings are stored (anonymous aggregates such as country and browser may be). A browser sending Do Not Track or Global Privacy Control is not counted. You can also <a href="?camel-no-count=1">stop counting this browser</a> (stored locally in this browser; if local storage is unavailable, that choice applies to that visit only).</span><span class="lang-el">Ανώνυμα στατιστικά: οι επισκέψεις, τα downloads του firmware και οι ολοκληρωμένες εγκαταστάσεις μετρώνται χωρίς cookies ή μόνιμα αναγνωριστικά· δεν αποθηκεύονται διευθύνσεις IP ή πλήρη στοιχεία browser (μπορεί να αποθηκεύονται ανώνυμα σύνολα, π.χ. χώρα και browser). Browser που στέλνει Do Not Track ή Global Privacy Control δεν μετριέται. Μπορείς επίσης να <a href="?camel-no-count=1">σταματήσεις τη μέτρηση αυτού του browser</a> (αποθηκεύεται τοπικά σε αυτόν τον browser· αν η τοπική αποθήκευση δεν είναι διαθέσιμη, η επιλογή ισχύει μόνο για εκείνη την επίσκεψη).</span></p>
<p class="small">© 2026 JiannisCamel — <a href="licenses/">CAMEL GROOVE</a> <span class="lang-en">is free software under GPL-3.0-only.</span><span class="lang-el">είναι ελεύθερο λογισμικό με άδεια GPL-3.0-only.</span></p>
</div>
<div class="status status-footer">__STATUS__</div>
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
<script>
(function(){
  var KEY="camel-groove-rating", TOK="camel-groove-rating-token";
  var btns=[].slice.call(document.querySelectorAll(".rating-stars button"));
  var avg=document.getElementById("rating-avg");
  var mine=0; try{mine=parseInt(localStorage.getItem(KEY)||"0",10)||0;}catch(e){}
  function token(){var t=null;try{t=localStorage.getItem(TOK);}catch(e){}
    if(!t||!/^[a-f0-9]{32,64}$/.test(t)){var a=new Uint8Array(16);
      (window.crypto||{}).getRandomValues?a=crypto.getRandomValues(a):a.forEach(function(_,i){a[i]=Math.random()*256|0;});
      t=[].map.call(a,function(b){return("0"+b.toString(16)).slice(-2);}).join("");
      try{localStorage.setItem(TOK,t);}catch(e){}}
    return t;}
  function paint(n){btns.forEach(function(b){var on=+b.dataset.stars<=n;
    b.classList.toggle("on",on);b.setAttribute("aria-checked",+b.dataset.stars===mine?"true":"false");});}
  var lastData=null;
  function isEl(){var q=new URLSearchParams(location.search).get("lang");
    if(q==="el"||q==="en")return q==="el";
    try{var sv=localStorage.getItem("camel-groove-lang");if(sv)return sv==="el";}catch(e){}
    return document.documentElement.lang==="el";}
  function show(data,preview){ lastData=data;
    if(data&&data.count>0){avg.innerHTML="<b>"+data.average.toFixed(1)+"</b>/5 · "+data.count;}
    else avg.textContent="0 "+(isEl()?"ψήφοι":"votes");
  }
  function localData(){return mine?{average:mine,count:1}:{average:0,count:0};}
  paint(mine); show(localData(),false);
  ["lang-en","lang-el"].forEach(function(id){var b=document.getElementById(id);
    if(b)b.addEventListener("click",function(){setTimeout(function(){show(lastData||localData(),false);},0);});});
  fetch("/.netlify/functions/rate",{headers:{"Accept":"application/json"}})
    .then(function(r){if(!r.ok)throw 0;return r.json();})
    .then(function(d){show(d,false);})
    .catch(function(){show(localData(),true);});
  btns.forEach(function(b){
    b.addEventListener("mouseenter",function(){paint(+b.dataset.stars);});
    b.addEventListener("mouseleave",function(){paint(mine);});
    b.addEventListener("focus",function(){paint(+b.dataset.stars);});
    b.addEventListener("blur",function(){paint(mine);});
    b.addEventListener("click",function(){
      mine=+b.dataset.stars; paint(mine);
      try{localStorage.setItem(KEY,String(mine));}catch(e){}
      fetch("/.netlify/functions/rate",{method:"POST",headers:{"Content-Type":"application/json"},
        body:JSON.stringify({stars:mine,token:token()})})
        .then(function(r){if(!r.ok)throw 0;return r.json();})
        .then(function(d){show(d,false);})
        .catch(function(){show(localData(),true);});
    });
  });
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
        for d in ("install", "manual", "firmware", "mirror", "backup", "new", "licenses", "codes", "press"):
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
        # song codes and press kit (self-contained pages; the press assets are
        # binary posters/videos beside the page, kept out of the repo snapshot,
        # so a missing assets directory aborts instead of shipping a broken page)
        for page in ("codes", "press"):
            src_page = SRC / "web" / page / "index.html"
            if not src_page.is_file():
                raise SystemExit(f"web/{page}/index.html missing: the homepage links to {page}/")
            shutil.copy(src_page, stage / page / "index.html")
        press_assets = SRC / "web" / "press" / "assets"
        if not press_assets.is_dir() or not any(press_assets.iterdir()):
            raise SystemExit("web/press/assets missing or empty: the press kit posters/videos "
                             "live there (binary, outside the repo snapshot)")
        shutil.copytree(press_assets, stage / "press" / "assets", ignore=_ignore_junk)
        # bilingual beta manuals and the preserved current user guide
        manual_root = stage / "manual"
        for subdir in ("en", "el", "current"):
            (manual_root / subdir).mkdir(parents=True, exist_ok=True)

        subprocess.run([
            sys.executable, str(SRC / "tools" / "manual_html.py"),
            str(SRC / "docs" / "CAMEL-XOX_USER_GUIDE.md"),
            str(manual_root / "current" / "index.html"),
            "--title=Current user guide · CAMEL GROOVE",
            "--description=The current general user guide for CAMEL GROOVE, "
            "groovebox firmware for the M-VAVE FM-1.",
        ], check=True, capture_output=True)

        for lang, source, extra in (
            ("en", "CAMEL-XOX_ENGLISH_BETA_MANUAL.md",
             ["--title=User manual · CAMEL GROOVE",
              "--description=The English beta user manual for CAMEL GROOVE, "
              "groovebox firmware for the M-VAVE FM-1."]),
            ("el", "CAMEL-XOX_GREEK_BETA_MANUAL.md",
             ["--lang=el", "--title=Οδηγός χρήσης · CAMEL GROOVE",
              "--description=Ο ελληνικός οδηγός χρήσης (beta) του CAMEL GROOVE, "
              "firmware groovebox για το M-VAVE FM-1."]),
        ):
            target = manual_root / lang / "index.html"
            subprocess.run([
                sys.executable, str(SRC / "tools" / "manual_html.py"),
                str(SRC / "docs" / source), str(target), *extra
            ], check=True, capture_output=True)
            if lang == "el" and '<html lang="el">' not in target.read_text(encoding="utf-8"):
                raise SystemExit("Greek manual: unexpected HTML language declaration")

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
<a href="../cheat-sheet.pdf"><strong>Cheat sheet · Σύντομος οδηγός</strong><small>One page, English/Greek, PDF download · Μία σελίδα, English/Ελληνικά, λήψη PDF</small></a>
</nav>
<p><small>Anonymous statistics: manual visits are counted without cookies or persistent identifiers; no IP addresses or full browser strings are stored (anonymous aggregates such as country and browser may be); Do Not Track / Global Privacy Control browsers are not counted, and you can <a href="../?camel-no-count=1">stop counting this browser</a>. · Ανώνυμα στατιστικά: οι επισκέψεις στον οδηγό μετρώνται χωρίς cookies ή μόνιμα αναγνωριστικά· δεν αποθηκεύονται διευθύνσεις IP ή πλήρη στοιχεία browser (μπορεί να αποθηκεύονται ανώνυμα σύνολα, π.χ. χώρα και browser)· browser με Do Not Track / Global Privacy Control δεν μετριέται, και μπορείς να <a href="../?camel-no-count=1">σταματήσεις τη μέτρηση αυτού του browser</a>.</small></p>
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
        lic_page = (licenses / "index.html").read_text(encoding="utf-8")
        lic_h1 = "<h1>CAMEL GROOVE — Third-party notices</h1>"
        if lic_page.count(lic_h1) != 1:
            raise SystemExit("licenses/index.html: expected the notices heading once")
        (licenses / "index.html").write_text(lic_page.replace(lic_h1, lic_h1 +
            '<p>Plain-text files: <a href="THIRD_PARTY_NOTICES.md">THIRD_PARTY_NOTICES.md</a>'
            ' · <a href="LICENSING.md">LICENSING.md</a></p>', 1), encoding="utf-8")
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
                                        .replace("__ANALYTICS__", ANALYTICS_SNIPPET)
                                        .replace("__OG_META__", og_meta("CAMEL GROOVE by JiannisCamel · FM-1 Groovebox", "https://camel-groove.netlify.app/").rstrip()),
                                        encoding="utf-8")
        (stage / "img").mkdir(exist_ok=True)
        shutil.copy2(SRC / "assets" / "jc-logo.png", stage / "img" / "jc-logo.png")
        shutil.copy2(SRC / "docs" / "img" / "fm1-blue-hero.webp", stage / "img" / "fm1-blue-hero.webp")
        shutil.copy2(SRC / "docs" / "img" / "card.png", stage / "img" / "card.png")
        shutil.copy2(SRC / "docs" / "img" / "fm1-panel.svg", stage / "img" / "fm1-panel.svg")
        shutil.copy2(SRC / "docs" / "img" / "camelxox-visual.svg", stage / "img" / "camelxox-visual.svg")
        for shot in ("screen-jam.png", "screen-perfx.png", "screen-mixer.png", "screen-oneshot.png", "screen-synth3.png", "screen-rebetiko.png", "screen-home.png"):
            shutil.copy2(SRC / "docs" / "img" / shot, stage / "img" / shot)
        (stage / "audio").mkdir(parents=True, exist_ok=True)
        shutil.copy2(SRC / "docs" / "audio" / "techno-acid.mp3", stage / "audio" / "techno-acid.mp3")
        shutil.copy2(SRC / "docs" / "audio" / "techno-rebetiko.mp3", stage / "audio" / "techno-rebetiko.mp3")
        shutil.copy2(SRC / "docs" / "audio" / "breakbeat.mp3", stage / "audio" / "breakbeat.mp3")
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
        for og_path, og_title, og_url in (
                (stage / "install" / "index.html", "Install · CAMEL GROOVE", "https://camel-groove.netlify.app/install/"),
                (stage / "emu" / "index.html", "Emulator · CAMEL GROOVE", "https://camel-groove.netlify.app/emu/"),
                (stage / "manual" / "index.html", "User manuals · CAMEL GROOVE", "https://camel-groove.netlify.app/manual/"),
                (stage / "manual" / "en" / "index.html", "User manual · CAMEL GROOVE", "https://camel-groove.netlify.app/manual/en/"),
                (stage / "manual" / "el" / "index.html", "Οδηγός χρήσης · CAMEL GROOVE", "https://camel-groove.netlify.app/manual/el/"),
                (stage / "mirror" / "index.html", "Your FM-1 screen on your computer · CAMEL GROOVE", "https://camel-groove.netlify.app/mirror/"),
                (stage / "manual" / "current" / "index.html", "Current user guide · CAMEL GROOVE", "https://camel-groove.netlify.app/manual/current/"),
                (stage / "licenses" / "index.html", "Third-party notices · CAMEL GROOVE", "https://camel-groove.netlify.app/licenses/"),
                (stage / "backup" / "index.html", "Back up · CAMEL GROOVE", "https://camel-groove.netlify.app/backup/"),
                (stage / "new" / "index.html", "What's new · CAMEL GROOVE", "https://camel-groove.netlify.app/new/"),
                (stage / "codes" / "index.html", "Song codes CG-xxxx · CAMEL GROOVE", "https://camel-groove.netlify.app/codes/"),
                (stage / "press" / "index.html", "Press Kit · CAMEL GROOVE", "https://camel-groove.netlify.app/press/")):
            if og_path.is_file():
                add_og_file(og_path, og_title, og_url)
        # EN/ΕΛ language switch on every page (Jiannis 2026-12-18): English
        # only by default, σηματάκι at the top shows Greek only. Applied
        # last, after analytics/og, so the switch script runs after them.
        for html_path in sorted(stage.rglob("*.html")):
            rel = html_path.relative_to(stage).as_posix()
            html_path.write_text(
                apply_lang_switch(html_path.read_text(encoding="utf-8"), rel),
                encoding="utf-8")
        cheat = SRC / "docs" / "cheat-sheet.pdf"
        if not cheat.is_file() or not cheat.read_bytes().startswith(b"%PDF"):
            raise SystemExit("docs/cheat-sheet.pdf missing or not a PDF: the manual "
                             "selector and homepage link it")
        shutil.copy2(cheat, stage / "cheat-sheet.pdf")
        sitemap_urls = ("", "emu/", "install/", "manual/", "manual/en/", "manual/el/",
                        "manual/current/", "manual/en/CAMEL-GROOVE_English_Beta_User_Guide.pdf",
                        "manual/el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf", "cheat-sheet.pdf",
                        "new/", "licenses/", "mirror/", "backup/", "codes/", "press/")
        (stage / "sitemap.xml").write_text(
            '<?xml version="1.0" encoding="UTF-8"?>\n'
            '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' +
            "".join(f"  <url><loc>https://{PRODUCTION_HOSTNAME}/{u}</loc></url>\n"
                    for u in sitemap_urls) + "</urlset>\n", encoding="utf-8")
        (stage / "robots.txt").write_text(
            f"User-agent: *\nAllow: /\nSitemap: https://{PRODUCTION_HOSTNAME}/sitemap.xml\n",
            encoding="utf-8")
        (stage / "_headers").write_text(
            "/*\n"
            "  X-Content-Type-Options: nosniff\n"
            "  Referrer-Policy: strict-origin-when-cross-origin\n"
            "  Permissions-Policy: camera=(), microphone=(), geolocation=(), payment=(), usb=(), bluetooth=(), serial=(), hid=(), midi=(self), fullscreen=(self)\n"
            # Phase 1 CSP (checks-0.2.59/csp-security.md), REPORT-ONLY first: violations
            # show in the browser console, nothing is blocked yet. Flip the header name
            # to Content-Security-Policy only after a clean draft click-through.
            "  Content-Security-Policy-Report-Only: default-src 'none'; script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval' https://gc.zgo.at; worker-src 'self' blob:; manifest-src 'self'; child-src 'self' blob:; style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; font-src https://fonts.gstatic.com; img-src 'self' data: https://camelgroove.goatcounter.com; media-src 'self'; connect-src 'self' https://camelgroove.goatcounter.com https://camel-groove.netlify.app; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'; frame-ancestors 'self'; upgrade-insecure-requests\n"
            "/words/*\n  Access-Control-Allow-Origin: *\n", encoding="utf-8")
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
