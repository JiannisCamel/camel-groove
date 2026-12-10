#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the CAMEL GROOVE publication site (static output for the configured hosting provider):

  index.html                  CAMEL GROOVE landing page, install, manual, emulator and project tools
  emu/                        CAMEL GROOVE in the browser (web/emu: build/emu, from web/emu/build.sh), with the screen reader
                              (words.js, words/ below, and fm1-reader's voice in emu/reader/)
  install/index.html          the web installer (web/x0x_installer.html, with fm1pkg.js, fm1ota.js
                              and the package's metadata inlined; Chrome or Edge, Web MIDI)
  breaks/index.html           your own break loops onto the FM-1 (web/x0x_breaks.html with
                              x0x_breaks.js inlined; Chrome or Edge, Web MIDI)
  backup/index.html           the project to a file and back (web/backup/index.html; Chrome or Edge, Web MIDI)
  manual/index.html          the CAMEL GROOVE user guide (tools/manual_html.py, from docs/CAMEL-XOX_USER_GUIDE.md)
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
SITE_MARKER = ".camel-groove-generated-site"
SITE_MARKER_CONTENT = "CAMEL GROOVE generated publication output; safe to replace.\n"
sys.path.insert(0, str(SRC / "web"))
from make_site import product_of, strip_module  # noqa: E402  (Felucca's: the package format)

def source_repo_url():
    """Return the CAMEL GROOVE source URL (CAMEL_XOX_REPO_URL overrides the default)."""
    value = os.environ.get("CAMEL_XOX_REPO_URL", "https://github.com/JiannisCamel/camel-groove").strip()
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
<meta name="description" content="CAMEL GROOVE by JiannisCamel: an 808 drum machine, 303 A acid bassline, dedicated Synth 1 bass, Synth 2 VA/FM synth and breakbeat player for the M-VAVE FM-1.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow:wght@400;600&family=Barlow+Semi+Condensed:wght@600;700&display=swap">
<style>
:root {
  color-scheme: dark;
  --ground:#0b0e14; --ink:#f1f4fa; --muted:#a2adbd;
  --rule:#293345; --card:#151c29; --accent:#ff9b45;
  --cyan:#43d9e8; --purple:#a78bfa;
}
* { box-sizing:border-box; }
body {
  margin:0; padding:58px 20px 72px;
  color:var(--ink);
  background:
    radial-gradient(ellipse at 12% 8%, #173c4b88, transparent 34rem),
    radial-gradient(ellipse at 90% 28%, #49245a55, transparent 32rem),
    linear-gradient(145deg,#090c12,#111827 58%,#0b1018);
  font:400 17px/1.65 "Barlow","Helvetica Neue",Arial,sans-serif;
}
main { max-width:68rem; margin:0 auto; position:relative; }
.hero {
  position:relative; isolation:isolate; overflow:hidden;
  padding:26px 30px 30px; margin-bottom:26px;
  border:1px solid #43d9e855; border-radius:24px;
  background:linear-gradient(110deg,#071522dd,#11152ddd 58%,#160e27dd),url("img/camelxox-visual.svg") center/cover;
  box-shadow:0 22px 65px #0008, inset 0 0 45px #43d9e811;
}
.hero:after {
  content:""; position:absolute; inset:0; z-index:-1; pointer-events:none;
  background:radial-gradient(ellipse at 78% 18%,#a78bfa22,transparent 42%),
             radial-gradient(ellipse at 15% 85%,#43d9e822,transparent 45%);
}
h1 {
  margin:0 0 .5rem;
  font:700 clamp(3rem,8vw,5.2rem)/1 "Barlow Semi Condensed","Barlow",sans-serif;
  letter-spacing:.025em;
  background:linear-gradient(95deg,#fff 12%,#ffad59 48%,#49dce9 88%);
  -webkit-background-clip:text; background-clip:text; color:transparent;
  text-shadow:0 8px 38px #ff9b4522;
}
.brand-mark { position:absolute; top:22px; right:24px; width:132px; height:132px; object-fit:contain; opacity:.98; filter:drop-shadow(0 0 22px #43d9e888); }
.hero-image {
  display:block; width:100%; max-height:500px; object-fit:contain;
  margin:26px auto 30px;
  filter:drop-shadow(0 20px 38px #0009);
}
.lede { color:var(--muted); margin:0 0 1.8rem; max-width:48rem; font-size:1.08rem; }
.status {
  border:1px solid #43d9e855; border-left:4px solid var(--cyan);
  background:linear-gradient(100deg,#15313b99,#171d2a);
  border-radius:12px; padding:15px 19px; margin:0 0 2rem;
  box-shadow:0 12px 35px #0003;
}
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:15px; margin:0 0 2rem; }
.ways > a, .ways .card {
  display:block; min-width:0; text-decoration:none; color:var(--ink);
  background:linear-gradient(145deg,#1a2433,#121925);
  border:1px solid var(--rule); border-radius:15px; padding:19px 21px;
  box-shadow:0 10px 28px #0003;
  transition:transform .18s ease,border-color .18s ease,background .18s ease;
}
.ways > a:hover, .ways .card:hover {
  transform:translateY(-3px); border-color:var(--cyan);
  background:linear-gradient(145deg,#203344,#171d2b);
}
.ways a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
.ways strong {
  display:block; margin-bottom:5px;
  font:600 1.3rem "Barlow Semi Condensed","Barlow",sans-serif;
  color:var(--accent);
}
.ways span { color:var(--muted); font-size:.95rem; }
.ways .card { border-color:#a78bfa66; }
.ways .card strong { color:var(--purple); }
.ways .card a { color:var(--purple); text-decoration:none; }
.ways .card a:hover { text-decoration:underline; }
.ways .card a.new { font:400 .95rem "Barlow",sans-serif; margin-left:.5rem; }
p.small { color:var(--muted); font-size:.9rem; margin-top:2rem; }
.video { position:relative; aspect-ratio:16/9; max-width:100%; margin:1.5rem 0; border-radius:10px; overflow:hidden; background:#000; }
.video iframe { position:absolute; inset:0; width:100%; height:100%; border:0; }
a { color:var(--cyan); }
a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
@media (max-width:650px) {
  body { padding:38px 15px 52px; }
  .ways { grid-template-columns:1fr; }
  .hero { padding:78px 17px 22px; border-radius:17px; }
  .hero-image { max-height:310px; }
  .brand-mark { top:12px; right:14px; width:64px; height:64px; }
}
</style>
</head>
<body>
<main>
<header class="hero">
<img class="brand-mark" src="img/camelxox-jianniscamel-logo.png" alt="33/6 JiannisCamel logo">
<h1>CAMEL GROOVE</h1>
<img class="hero-image" src="img/fm1-panel.svg" alt="M-VAVE FM-1 running CAMEL GROOVE firmware">
<p class="lede">A five-part groovebox firmware for the M-VAVE FM-1 by JiannisCamel: 808 drums, a 303 A acid bassline,
a dedicated eight-preset Synth 1 bass, an independent Synth 2 VA/FM synthesizer, and a breakbeat player.
Write patterns, generate melodic lines with TB-3PO, arrange songs and record knob motion.</p>
</header>
<div class="status">CAMEL GROOVE release __VERSION__. This site contains the matching firmware package, Web MIDI installer, browser emulator and current user guide. Read the release notes and verify the package version before installing.</div>
<nav class="ways" aria-label="CAMEL GROOVE project">
  <a href="emu/"><strong>Try it in the browser</strong><span>Listen right here, and play it with a mouse, a touch screen or the keyboard. It runs the same code as the FM-1, so you don't need one.</span></a>
  <div class="card"><strong><a href="install/">Install v__VERSION__</a> <a class="new" href="new/">What's new?</a></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></div>
  <a href="manual/"><strong>User manuals · English / Ελληνικά</strong><span>Choose the English or Greek beta manual, or open the current general user guide.</span></a>
  <a href="breaks/"><strong>Your own breaks</strong><span>Drop in your own loops and send them to the BREAK part from Chrome or Edge.</span></a>
  <a href="backup/"><strong>Back up your project</strong><span>Save your project to a file and load it back later. You can keep as many as you like.</span></a>
  <a href="licenses/"><strong>Licenses &amp; credits</strong><span>Open-source licenses, font notices and third-party attributions.</span></a>
  <a href="https://charlesvestal.github.io/fm1-reader/"><strong>Screen reader companion</strong><span>Optional external FM-1 screen-reader project; it is not part of this CAMEL GROOVE release bundle.</span></a>
  <a href="firmware/__PKG__"><strong>Download CAMEL GROOVE __PKG__</strong><span>For the command-line installer: <code>python3 tools/fm1_install.py __PKG__</code></span></a>
  __SOURCE_CARD__
</nav>
<p class="small">To restore official firmware, use M-VAVE's own updater, M-UPGRADE, from
<a href="https://www.m-vave.com/download">m-vave.com/download</a>. M-UPGRADE 3.11 finds v__VERSION__ but not older
versions. For those, use "Back to the stock firmware" in the installer. M-VAVE and FM-1 are trademarks of their owners.</p>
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
    stage = Path(tempfile.mkdtemp(prefix=".camel-groove-pages-stage-", dir=BUILD_ROOT))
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

        pdf_names = {   # the PDF downloads live beside the generated pages; exported separately
            "en": "CAMEL-GROOVE_English_Beta_User_Guide.pdf",
            "el": "CAMEL-GROOVE_Greek_Beta_User_Guide.pdf",
        }
        for lang, source in (
            ("en", "CAMEL-XOX_ENGLISH_BETA_MANUAL.md"),
            ("el", "CAMEL-XOX_GREEK_BETA_MANUAL.md"),
        ):
            target = manual_root / lang / "index.html"
            subprocess.run([
                sys.executable, str(SRC / "tools" / "manual_html.py"),
                str(SRC / "docs" / source), str(target),
                "--pdf", pdf_names[lang]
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
<title>User manuals · CAMEL GROOVE</title>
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
<a href="el/"><strong>Ελληνικά</strong><small>Ελληνικό Beta Manual</small></a>
<a href="current/"><strong>Current User Guide</strong><small>General instrument and operation guide</small></a>
</nav>
<p><a href="../">← Back to CAMEL GROOVE</a></p>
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
                       '<span>CAMEL GROOVE source code on GitHub.</span></a>' if repo else "")
        (stage / "index.html").write_text(LANDING.replace("__VERSION__", html.escape(version))
                                        .replace("__PKG__", name).replace("__SOURCE_CARD__", source_card),
                                        encoding="utf-8")
        (stage / "img").mkdir(exist_ok=True)
        shutil.copy2(SRC / "docs" / "img" / "fm1-panel.svg", stage / "img" / "fm1-panel.svg")
        shutil.copy2(SRC / "docs" / "img" / "camelxox-jianniscamel-logo.png", stage / "img" / "camelxox-jianniscamel-logo.png")
        shutil.copy2(SRC / "docs" / "img" / "camelxox-visual.svg", stage / "img" / "camelxox-visual.svg")
        shutil.copytree(emu, stage / "emu")
        # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
        shutil.copytree(SRC / "web" / "words", stage / "words")
        (stage / "reader").mkdir()                     # (the screen reader's first test address: moved)
        (stage / "reader" / "index.html").write_text(
            '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Screen reader companion · CAMEL GROOVE</title>\n'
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
        print(f"site: {out}: CAMEL GROOVE landing, install/ ({product}), manual/, emulator/, breaks/, backup/, new/, licenses/, firmware/{name} ({len(raw)} B)")
    except BaseException:
        if stage.exists():
            shutil.rmtree(stage, ignore_errors=True)
        raise


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
