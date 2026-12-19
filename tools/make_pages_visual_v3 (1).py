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
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow:wght@400;600&family=Barlow+Semi+Condensed:wght@600;700&display=swap">
<style>
:root {
  color-scheme:dark;
  --ground:#080d16; --ink:#f1f5fb; --muted:#b0bdcf;
  --rule:#34445c; --card:#151f30; --accent:#ffad55;
  --cyan:#42e0ed; --purple:#b39aff;
}
* { box-sizing:border-box; }
html { background:#080d16; }
body {
  margin:0; padding:34px clamp(16px,3vw,48px) 76px;
  color:var(--ink);
  background:
    radial-gradient(ellipse at 4% 12%,#087b9580 0,transparent 34rem),
    radial-gradient(ellipse at 96% 20%,#7437a878 0,transparent 36rem),
    radial-gradient(ellipse at 18% 72%,#b65c2c40 0,transparent 32rem),
    radial-gradient(ellipse at 84% 88%,#174f9a55 0,transparent 38rem),
    linear-gradient(145deg,#070b12 0%,#101a2b 48%,#0a1020 100%);
  font:400 17px/1.65 "Barlow","Helvetica Neue",Arial,sans-serif;
  position:relative; isolation:isolate;
}
body:before {
  content:""; position:fixed; inset:0; z-index:-1; pointer-events:none;
  opacity:.48;
  background:
    repeating-linear-gradient(135deg,transparent 0 74px,#3bd5e90b 75px 76px,transparent 77px 150px),
    radial-gradient(circle at 10% 30%,#48ddeb25 0 2px,transparent 3px),
    radial-gradient(circle at 88% 64%,#c29aff26 0 2px,transparent 3px);
  background-size:auto,46px 46px,58px 58px;
}
main { max-width:88rem; width:100%; margin:0 auto; position:relative; }
.hero {
  position:relative; isolation:isolate; overflow:hidden;
  padding:clamp(24px,3vw,46px); margin:0 calc(-1 * clamp(0px,1vw,14px)) 30px;
  border:1px solid #43d9e899; border-radius:28px;
  background:
    linear-gradient(105deg,#071522d9,#11152dd9 52%,#160e27d9),
    url("img/camelxox-visual.svg") center/cover;
  box-shadow:0 26px 80px #0009, inset 0 0 65px #43d9e822;
}
.hero:before {
  content:""; position:absolute; inset:0; z-index:-1; pointer-events:none;
  background:
    radial-gradient(ellipse at 78% 18%,#b39aff55,transparent 38%),
    radial-gradient(ellipse at 12% 90%,#42e0ed45,transparent 42%),
    linear-gradient(90deg,transparent,#42e0ed0b 50%,transparent);
}
.hero:after {
  content:""; position:absolute; left:0; right:0; bottom:0; height:4px;
  background:linear-gradient(90deg,#42e0ed,#8b83ff,#ffad55,#42e0ed);
  box-shadow:0 0 24px #42e0ed88;
}
h1 {
  margin:0 0 .5rem;
  font:700 clamp(3rem,8vw,6.4rem)/1 "Barlow Semi Condensed","Barlow",sans-serif;
  letter-spacing:.025em;
  background:linear-gradient(95deg,#fff 8%,#ffbd70 42%,#49e5ef 78%,#c2a9ff 100%);
  -webkit-background-clip:text; background-clip:text; color:transparent;
  filter:drop-shadow(0 8px 28px #ff9b4533);
}
.brand-mark { position:absolute; top:22px; right:28px; width:clamp(82px,10vw,148px); height:auto; object-fit:contain; opacity:.99; filter:drop-shadow(0 0 26px #43d9e8aa); }
.hero-image {
  display:block; width:100%; max-height:540px; object-fit:contain;
  margin:30px auto 32px; filter:drop-shadow(0 24px 48px #000c);
}
.lede { color:#c1cede; margin:0 0 1.8rem; max-width:64rem; font-size:clamp(1rem,1.4vw,1.2rem); }
.status {
  border:1px solid #43d9e899; border-left:5px solid var(--cyan);
  background:linear-gradient(100deg,#153b4dcc,#20223dcc 58%,#382047cc);
  border-radius:14px; padding:17px 22px; margin:0 0 2rem;
  box-shadow:0 14px 38px #0005,0 0 28px #43d9e812;
}
.ways { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:18px; margin:0 0 2.2rem; }
.ways > a, .ways .card {
  display:block; min-width:0; text-decoration:none; color:var(--ink);
  background:linear-gradient(135deg,#1b2b40f2,#151b2bf2 58%,#241b36f2);
  border:1px solid #526781; border-radius:18px; padding:22px 25px;
  box-shadow:0 14px 34px #0005,inset 0 1px #ffffff0d;
  transition:transform .18s ease,border-color .18s ease,box-shadow .18s ease,background .18s ease;
  position:relative; overflow:hidden;
}
.ways > a:before, .ways .card:before {
  content:""; position:absolute; left:0; top:0; bottom:0; width:4px;
  background:linear-gradient(#42e0ed,#a78bfa,#ffad55); opacity:.9;
}
.ways > a:hover, .ways .card:hover {
  transform:translateY(-4px); border-color:var(--cyan);
  background:linear-gradient(135deg,#203d53,#1c2340 62%,#302044);
  box-shadow:0 18px 42px #0007,0 0 26px #42e0ed22;
}
.ways a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
.ways strong {
  display:block; margin-bottom:6px;
  font:600 1.42rem "Barlow Semi Condensed","Barlow",sans-serif;
  color:var(--accent); text-shadow:0 0 18px #ffad5525;
}
.ways span { color:#bdcadd; font-size:1rem; }
.ways .card { border-color:#a78bfa88; }
.ways .card strong { color:var(--purple); }
.ways .card a { color:var(--purple); text-decoration:none; }
.ways .card a:hover { text-decoration:underline; }
.ways .card a.new { font:400 .95rem "Barlow",sans-serif; margin-left:.5rem; }
p.small { color:#aebbd0; font-size:.92rem; margin-top:2.2rem; padding:20px 22px; border-top:1px solid #42d9e855; background:linear-gradient(90deg,#12233799,transparent); border-radius:0 0 12px 12px; }
.video { position:relative; aspect-ratio:16/9; max-width:100%; margin:1.5rem 0; border-radius:14px; overflow:hidden; background:#000; box-shadow:0 16px 40px #0008; }
.video iframe { position:absolute; inset:0; width:100%; height:100%; border:0; }
a { color:var(--cyan); }
a:focus-visible { outline:2px solid var(--cyan); outline-offset:3px; }
@media (max-width:650px) {
  body { padding:20px 13px 48px; }
  .ways { grid-template-columns:1fr; gap:13px; }
  .hero { padding:82px 17px 24px; border-radius:18px; margin:0 0 22px; }
  .hero-image { max-height:320px; margin:22px auto; }
  .brand-mark { top:12px; right:14px; width:68px; }
  .ways > a, .ways .card { padding:19px 20px; }
}
</style>
</head>
<body>
<main>
<header class="hero">
<img class="brand-mark" src="img/camelxox-jianniscamel-logo.png" alt="33/6 JiannisCamel logo">
<h1>CAMEL-XOX</h1>
<img class="hero-image" src="img/fm1-panel.svg" alt="M-VAVE FM-1 running CAMEL-XOX firmware">
<p class="lede">A five-part groovebox firmware for the M-VAVE FM-1 by JiannisCamel: 808 drums, a 303 A acid bassline,
a dedicated eight-preset Synth 1 bass, an independent Synth 2 VA/FM synthesizer, and a breakbeat player.
Write patterns, generate melodic lines with TB-3PO, arrange songs and record knob motion.</p>
</header>
<div class="status">CAMEL-XOX release __VERSION__. This site contains the matching firmware package, Web MIDI installer, browser emulator and current user guide. Read the release notes and verify the package version before installing.</div>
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
        shutil.copy2(SRC / "docs" / "img" / "fm1-panel.svg", stage / "img" / "fm1-panel.svg")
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
