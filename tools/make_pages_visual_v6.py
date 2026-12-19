#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the CAMEL-XOX publication site (static output for the configured hosting provider):

  index.html                  CAMEL-XOX landing page, install, manual, emulator and project tools
  emu/                        CAMEL-XOX in the browser (web/emu: build/emu, from web/emu/build.sh), with the screen reader
                              (words.js, words/ below, and fm1-reader's voice in emu/reader/)
  install/index.html          the web installer (web/x0x_installer.html, with fm1pkg.js, fm1ota.js
                              and the package's metadata inlined; Chrome or Edge, Web MIDI)
  breaks/index.html           your own break loops onto the FM-1 (web/x0x_breaks.html with
                              x0x_breaks.js inlined; Chrome or Edge, Web MIDI)
  backup/index.html           the project to a file and back (web/backup/index.html; Chrome or Edge, Web MIDI)
  manual/index.html          the CAMEL-XOX user guide (tools/manual_html.py, from docs/CAMEL-XOX_USER_GUIDE.md)
  new/index.html, img/new/    what's new in each version (the same, from docs/NEW.md)
  firmware/x0x-VERSION.fwsc   the package the installer writes; also the download
  licenses/                   GPL, MIT and font license notices

  tools/make_pages.py build/x0x-0.1-beta.fwsc 0.1-beta OUT_DIR

The package must be a release build (./build.sh --release X.Y-beta): its identity, FM-1_9XXYYZZ (FM-1_9XY up to 0.9), is
what the installer checks the download against and what the FM-1 reports after the install."""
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
SITE_MARKER_CONTENT = "CAMEL-XOX generated publication output; safe to replace.\n"
sys.path.insert(0, str(SRC / "web"))
from make_site import product_of, strip_module  # noqa: E402  (Felucca's: the package format)

def source_repo_url():
    """Return the configured CAMEL-XOX source URL, or None until our repo exists."""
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
<title>CAMEL-XOX by JiannisCamel · FM-1 Groovebox</title>
<meta name="description" content="CAMEL-XOX by JiannisCamel: an 808 drum machine, 303 A acid bassline, dedicated Synth 1 bass, Synth 2 VA/FM synth and breakbeat player for the M-VAVE FM-1.">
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
/* restrained technical linework: no dotted wallpaper */
body:before { content:""; position:fixed; inset:0; z-index:-1; pointer-events:none; opacity:.55;
 background:repeating-linear-gradient(128deg,transparent 0 118px,#50ddec12 119px 120px,transparent 121px 238px),linear-gradient(90deg,transparent 0 49.8%,#59d8e90a 50%,transparent 50.2%); }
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
.brand-mark { position:absolute; top:20px; right:22px; width:clamp(66px,7vw,100px); height:auto; object-fit:contain; z-index:2; filter:drop-shadow(0 0 18px #43d9e899); }
.hero-visual { display:flex; align-items:center; justify-content:center; min-width:0; min-height:330px; position:relative; overflow:visible; }
.hero-visual:before { content:""; position:absolute; width:92%; aspect-ratio:1; border-radius:50%; background:radial-gradient(circle,#43d9e82c 0,#438bff18 44%,transparent 70%); filter:blur(8px); }
.hero-image { position:relative; display:block; width:min(125%,900px); max-width:none; height:clamp(320px,38vw,500px); object-fit:contain; margin:0; transform:scale(1.22); filter:drop-shadow(0 28px 42px #000e) drop-shadow(0 0 24px #43d9e855); }
.status { border:1px solid #43d9e866; border-left:4px solid var(--cyan); background:linear-gradient(100deg,#123344e8,#1b2039e8 62%,#2b1d40e8); border-radius:12px; padding:13px 18px; margin:0 0 20px; box-shadow:0 12px 32px #0004; color:#dce9f8; }
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:14px; margin:0 0 2rem; }
.ways > a,.ways .card { display:block; min-width:0; text-decoration:none; color:var(--ink); background:linear-gradient(125deg,#172b42f5,#141d31f5 60%,#251d3bf5); border:1px solid #49627f; border-radius:14px; padding:18px 21px; box-shadow:0 12px 28px #0004,inset 0 1px #ffffff0c; transition:transform .18s,border-color .18s,box-shadow .18s; position:relative; overflow:hidden; }
.ways > a:before,.ways .card:before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--cyan),var(--blue),var(--purple)); }
.ways > a:hover,.ways .card:hover { transform:translateY(-3px); border-color:var(--cyan); box-shadow:0 16px 34px #0006,0 0 20px #43d9e81c; }
.ways a:focus-visible,a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
.ways strong { display:block; margin-bottom:5px; font:700 1.35rem "Barlow Semi Condensed","Barlow",sans-serif; color:#ffffff; text-shadow:0 0 14px #43d9e833; }
.ways span { color:#d0deef; font-size:1rem; }
.ways .card { border-color:#806ab5aa; }
.ways .card a { color:var(--cyan); text-decoration:none; }
.ways .card a.new { font:500 .92rem "Barlow",sans-serif; margin-left:.5rem; color:#d5c7ff; }
p.small { color:#aebbd0; font-size:.88rem; margin-top:1.7rem; padding:16px 18px; border-top:1px solid #43d9e844; }
.video { position:relative; aspect-ratio:16/9; max-width:100%; margin:1.5rem 0; border-radius:12px; overflow:hidden; background:#000; }
.video iframe { position:absolute; inset:0; width:100%; height:100%; border:0; }
a { color:var(--cyan); }
@media(max-width:760px) { body { padding:16px 12px 44px; } .hero { grid-template-columns:1fr; gap:8px; padding:74px 19px 22px; min-height:0; } .hero-copy { text-align:center; } .tagline { margin-left:auto; margin-right:auto; } .parts { justify-content:center; margin:auto; } .hero-visual { min-height:250px; } .hero-image { width:min(112%,680px); height:clamp(260px,68vw,390px); transform:scale(1.12); } .brand-mark { top:12px; right:14px; width:62px; } .ways { grid-template-columns:1fr; gap:12px; } }
</style>
</head>
<body>
<main>
<header class="hero">
<img class="brand-mark" src="img/camelxox-jianniscamel-logo.png" alt="JiannisCamel logo">
<div class="hero-copy">
<p class="kicker">JIANNISCAMEL PRESENTS</p>
<h1>CAMEL-XOX</h1>
<p class="tagline">Five instruments. One compact groovebox.</p>
<div class="parts" aria-label="Instrument engines"><span>808 DRUMS</span><span>303A ACID</span><span>SYNTH 1 BASS</span><span>SYNTH 2 VA/FM</span><span>BREAK PLAYER</span></div>
</div>
<div class="hero-visual"><img class="hero-image" src="https://www.cuvave.com/images/productInfo/fm-1-3.webp" alt="Original M-VAVE FM-1 synthesizer product photograph"></div>
</header>
<div class="status">CAMEL-XOX release __VERSION__. Matching firmware package, Web MIDI installer, browser emulator and user guides.</div>
<nav class="ways" aria-label="CAMEL-XOX project">
  <a href="emu/"><strong>Try it in the browser</strong><span>Listen right here, and play it with a mouse, a touch screen or the keyboard. It runs the same code as the FM-1, so you don't need one.</span></a>
  <div class="card"><strong><a href="install/">Install v__VERSION__</a> <a class="new" href="new/">What's new?</a></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></div>
  <a href="manual/"><strong>User manuals · English / Ελληνικά</strong><span>Choose the English or Greek beta manual, or open the current general user guide.</span></a>
  <a href="breaks/"><strong>Your own breaks</strong><span>Drop in your own loops and send them to the BREAK part from Chrome or Edge.</span></a>
  <a href="backup/"><strong>Back up your project</strong><span>Save your project to a file and load it back later. You can keep as many as you like.</span></a>
  <a href="licenses/"><strong>Licenses &amp; credits</strong><span>Open-source licenses, font notices and third-party attributions.</span></a>
  <a href="https://charlesvestal.github.io/fm1-reader/"><strong>Screen reader companion</strong><span>Optional external FM-1 screen-reader project; it is not part of this CAMEL-XOX release bundle.</span></a>
  <a href="firmware/__PKG__"><strong>Download CAMEL-XOX __PKG__</strong><span>For the command-line installer: <code>python3 tools/fm1_install.py __PKG__</code></span></a>
  __SOURCE_CARD__
</nav>
<p class="small">To restore official firmware, use M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>. For older versions, use "Back to the stock firmware" in the installer. M-VAVE and FM-1 are trademarks of their owners.</p>
</main>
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
    if not re.fullmatch(r"FM-1_9(\d\d|\d{6})", product) or product == "FM-1_900":
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y-beta)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"x0x-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    emu = SRC / "build" / "emu"
    if not (emu / "x0x.wasm").exists():
        raise SystemExit("no build/emu/x0x.wasm: run web/emu/build.sh (needs Emscripten)")
    out.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix=".camel-xox-pages-stage-", dir=BUILD_ROOT))
    try:
        for d in ("install", "manual", "firmware", "breaks", "backup", "new", "licenses"):
            (stage / d).mkdir(parents=True)
        shutil.copy(pkg, stage / "firmware" / name)
        # the installer
        page = (SRC / "web" / "x0x_installer.html").read_text(encoding="utf-8")
        lib = strip_module((SRC / "web" / "fm1pkg.js").read_text(encoding="utf-8")) + "\n" + \
            strip_module((SRC / "web" / "fm1ota.js").read_text(encoding="utf-8"))
        meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name})
        for mark in ("/*LIB*/", "/*META*/"):
            if page.count(mark) != 1:
                raise SystemExit(f"x0x_installer.html must contain {mark} once")
        (stage / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta), encoding="utf-8")
        # the break loop uploader
        page = (SRC / "web" / "x0x_breaks.html").read_text(encoding="utf-8")
        if page.count("/*LIB*/") != 1:
            raise SystemExit("x0x_breaks.html must contain /*LIB*/ once")
        lib = strip_module((SRC / "web" / "x0x_breaks.js").read_text(encoding="utf-8"))
        (stage / "breaks" / "index.html").write_text(page.replace("/*LIB*/", lib), encoding="utf-8")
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

        selector = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>User manuals · CAMEL-XOX</title>
<meta name="description" content="CAMEL-XOX manuals in English and Greek.">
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
<h1>CAMEL-XOX Manuals</h1>
<p>Select your preferred language for the beta manual. The current general user guide is also available below.</p>
<nav aria-label="Manual languages">
<a href="en/"><strong>English</strong><small>English Beta Manual</small></a>
<a href="el/"><strong>Ελληνικά</strong><small>Ελληνικό Beta Manual</small></a>
<a href="current/"><strong>Current User Guide</strong><small>General instrument and operation guide</small></a>
</nav>
<p><a href="../">← Back to CAMEL-XOX</a></p>
</main>
</body>
</html>
"""
        (manual_root / "index.html").write_text(selector, encoding="utf-8")
        # what's new (the same converter; its pictures beside it)
        subprocess.run([sys.executable, str(SRC / "tools" / "manual_html.py"), str(SRC / "docs" / "NEW.md"),
                        str(stage / "new" / "index.html")], check=True, capture_output=True)
        shutil.copytree(SRC / "docs" / "img" / "new", stage / "new" / "img" / "new")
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
        notices_copy = licenses / "THIRD_PARTY_NOTICES.md"
        notices_copy.write_text(notices_text, encoding="utf-8")
        shutil.copy(SRC / "LICENSING.md", licenses / "LICENSING.md")
        subprocess.run([sys.executable, str(SRC / "tools" / "manual_html.py"), str(notices_copy),
                        str(licenses / "index.html")], check=True, capture_output=True)
        # the landing page
        repo = source_repo_url()
        source_card = (f'<a href="{html.escape(repo, quote=True)}"><strong>Source</strong>'
                       '<span>CAMEL-XOX source code on GitHub.</span></a>' if repo else "")
        (stage / "index.html").write_text(LANDING.replace("__VERSION__", html.escape(version))
                                        .replace("__PKG__", name).replace("__SOURCE_CARD__", source_card),
                                        encoding="utf-8")
        (stage / "img").mkdir(exist_ok=True)
        shutil.copy2(SRC / "docs" / "img" / "camelxox-jianniscamel-logo.png", stage / "img" / "camelxox-jianniscamel-logo.png")
        shutil.copy2(SRC / "docs" / "img" / "camelxox-visual.svg", stage / "img" / "camelxox-visual.svg")
        shutil.copytree(emu, stage / "emu")
        # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
        shutil.copytree(SRC / "web" / "words", stage / "words")
        (stage / "reader").mkdir()                     # (the screen reader's first test address: moved)
        (stage / "reader" / "index.html").write_text(
            '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Screen reader companion · CAMEL-XOX</title>\n'
            '<meta http-equiv="refresh" content="0; url=https://charlesvestal.github.io/fm1-reader/">\n</head>\n<body>\n<main>\n'
            '<h1>The screen reader has moved</h1>\n<p>It is now at <a href="https://charlesvestal.github.io/fm1-reader/">'
            'charlesvestal.github.io/fm1-reader</a>.</p>\n</main>\n</body>\n</html>\n', encoding="utf-8")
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
        print(f"site: {out}: CAMEL-XOX landing, install/ ({product}), manual/, emulator/, breaks/, backup/, new/, licenses/, firmware/{name} ({len(raw)} B)")
    except BaseException:
        if stage.exists():
            shutil.rmtree(stage, ignore_errors=True)
        raise


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
