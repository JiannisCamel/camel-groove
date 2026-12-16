#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check an assembled CAMEL GROOVE site before it is deployed anywhere.

  tools/check_site_links.py SITE_DIR VERSION

Fails (exit 1, every problem listed) when:
  - a local href/src in any .html points at a file that is not in the site
    (a directory link must contain index.html);
  - the landing page, installer metadata, visible emulator version, manual
    HTML or what's-new page does not name VERSION, or the installer does not
    state draft-vs-production;
  - the firmware package identity or the emulator wasm version string does
    not match VERSION (one version labelled as another);
  - a manual PDF is missing, is not a PDF, or is older than the manual HTML
    beside it (a stale PDF from an older manual);
  - junk (editor backups, Zone.Identifier, .DS_Store, stray build files in
    emu/) has reached the site.
External links are not fetched: this is the local-links/PDF check the publish
flow runs, offline and deterministic."""
import re
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SRC / "web"))
sys.path.insert(0, str(SRC / "tools"))
from make_site import product_of  # noqa: E402
from make_pages import (EMU_FILES, GOATCOUNTER_ENDPOINT, PRODUCTION_HOSTNAME,  # noqa: E402
                        PRODUCTION_VERSION, expected_identity, is_junk)

PDFS = (("en", "CAMEL-GROOVE_English_Beta_User_Guide.pdf"),
        ("el", "CAMEL-GROOVE_Greek_Beta_User_Guide.pdf"))
LINK = re.compile(r'(?:href|src)="([^"]+)"')


def find_broken_links(site):
    """[(page, link)] for local links whose target is not in the site."""
    site = Path(site).resolve()
    broken = []
    for page in sorted(site.rglob("*.html")):
        for link in LINK.findall(page.read_text(encoding="utf-8", errors="replace")):
            parts = urlsplit(link)
            if parts.scheme or parts.netloc or not parts.path:
                continue  # external, mailto:, data:, or a bare #fragment
            target = (site / unquote(parts.path.lstrip("/"))) if parts.path.startswith("/") \
                else (page.parent / unquote(parts.path))
            target = Path(re.sub(r"/+", "/", str(target)))
            # normalise .. without requiring the target to exist
            parts_list = []
            for part in target.parts:
                if part == "..":
                    if parts_list:
                        parts_list.pop()
                elif part != ".":
                    parts_list.append(part)
            target = Path(*parts_list) if parts_list else target
            if target.is_dir():
                target = target / "index.html"
            if not target.is_file():
                broken.append((str(page.relative_to(site)), link))
    return broken


def pdf_problems(site, version):
    problems = []
    for lang, pdf_name in PDFS:
        html_path = site / "manual" / lang / "index.html"
        pdf_path = site / "manual" / lang / pdf_name
        if not pdf_path.is_file():
            problems.append(f"manual/{lang}/{pdf_name}: missing (run tools/make_pdfs.py)")
            continue
        data = pdf_path.read_bytes()
        if not data.startswith(b"%PDF") or len(data) < 10000:
            problems.append(f"manual/{lang}/{pdf_name}: not a plausible PDF ({len(data)} B)")
        if html_path.is_file() and pdf_path.stat().st_mtime < html_path.stat().st_mtime - 5:
            problems.append(f"manual/{lang}/{pdf_name}: older than manual/{lang}/index.html "
                            f"(stale PDF from an older manual; regenerate with tools/make_pdfs.py)")
    return problems


ANALYTICS_PAGES = ("index.html", "install/index.html", "emu/index.html",
                   "manual/index.html", "manual/en/index.html", "manual/el/index.html",
                   "manual/current/index.html")
NO_ANALYTICS_PAGES = ("backup/index.html", "mirror/index.html", "new/index.html",
                      "licenses/index.html", "reader/index.html")


def analytics_problems(site, version):
    """The private GoatCounter snippet must be present once, production-only, on
    exactly the measured pages, with versioned download/install events."""
    site = Path(site)
    problems = []

    def text(rel):
        p = site / rel
        return p.read_text(encoding="utf-8", errors="replace") if p.is_file() else ""

    for rel in ANALYTICS_PAGES:
        page = text(rel)
        if page.count(GOATCOUNTER_ENDPOINT) != 1:
            problems.append(f"{rel}: GoatCounter endpoint must appear exactly once")
        if page.count(f'location.hostname !== "{PRODUCTION_HOSTNAME}"') != 2:
            problems.append(f"{rel}: analytics must be gated to {PRODUCTION_HOSTNAME}")
        for marker in ("navigator.globalPrivacyControl", "navigator.doNotTrack",
                       "sessionNoCount"):
            if marker not in page:
                problems.append(f"{rel}: analytics must honour {marker}")
    for rel in NO_ANALYTICS_PAGES:
        if GOATCOUNTER_ENDPOINT in text(rel):
            problems.append(f"{rel}: analytics snippet must not be on this page")
    home = text("index.html")
    if 'href="?camel-no-count=1"' not in home or "Global Privacy Control" not in home:
        problems.append("index.html: analytics opt-out / DNT-GPC wording missing")
    if f'data-camel-download="{version}"' not in home or '"download-"' not in home:
        problems.append(f"index.html: missing download-{version} event")
    install = text("install/index.html")
    for event in ("install-start-", "install-success-"):
        if f"camelGrooveCount(`{event}${{meta.version}}`)" not in install:
            problems.append(f"install/index.html: missing {event}<version> event")
    if install.count("!isStock && window.camelGrooveCount") != 3:
        problems.append("install/index.html: stock installs must not count as Camel Groove")
    return problems


def meta_problems(site):
    """Titles/descriptions/og, cheat-sheet links and the sitemap (audit
    2026-12-16): the Greek manual titled in Greek, no doubled CAMEL GROOVE
    on the licences page, Back up (not Backup) everywhere, og meta on the
    licences and current-guide pages too, an installer description, the
    cheat sheet linked where it is mentioned, and a sitemap that lists
    the current guide and both manual PDFs."""
    site = Path(site)
    problems = []

    def text(rel):
        p = site / rel
        return p.read_text(encoding="utf-8", errors="replace") if p.is_file() else ""

    def need(rel, marker, why):
        if marker not in text(rel):
            problems.append(f"{rel}: {why} (missing {marker!r})")

    need("manual/el/index.html", "<title>Οδηγός χρήσης · CAMEL GROOVE</title>",
         "Greek manual title must be Greek")
    need("manual/el/index.html", '<html lang="el">', "Greek manual lang")
    need("licenses/index.html", "<title>Third-party notices · CAMEL GROOVE</title>",
         "licences title must not double the name")
    need("licenses/index.html", 'href="THIRD_PARTY_NOTICES.md"',
         "licences page must link the plain-text notices")
    need("backup/index.html", "<title>Back up · CAMEL GROOVE</title>", "backup title")
    need("backup/index.html", 'property="og:title" content="Back up · CAMEL GROOVE"',
         "backup og:title must match its title (Back up, not Backup)")
    need("install/index.html", '<meta name="description"', "installer meta description")
    for rel in ("licenses/index.html", "manual/current/index.html"):
        need(rel, 'property="og:image"', "og meta missing")
        need(rel, '<meta name="description"', "meta description missing")
    need("manual/index.html", 'href="../cheat-sheet.pdf"',
         "manual index must link the cheat sheet visibly")
    need("index.html", 'href="cheat-sheet.pdf"',
         "homepage must link the cheat sheet where it mentions it")
    cheat = site / "cheat-sheet.pdf"
    if not cheat.is_file() or not cheat.read_bytes().startswith(b"%PDF"):
        problems.append("cheat-sheet.pdf: missing or not a PDF")
    sitemap = text("sitemap.xml")
    for url in ("manual/current/", "manual/en/CAMEL-GROOVE_English_Beta_User_Guide.pdf",
                "manual/el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf", "cheat-sheet.pdf"):
        if f"https://{PRODUCTION_HOSTNAME}/{url}" not in sitemap:
            problems.append(f"sitemap.xml: missing {url}")
    if f"Sitemap: https://{PRODUCTION_HOSTNAME}/sitemap.xml" not in text("robots.txt"):
        problems.append("robots.txt: missing sitemap line")
    return problems


def check_site(site, version):
    site = Path(site)
    problems = [f"{page}: broken local link {link!r}" for page, link in find_broken_links(site)]
    problems += pdf_problems(site, version)
    problems += analytics_problems(site, version)
    problems += meta_problems(site)

    def text(rel):
        p = site / rel
        return p.read_text(encoding="utf-8", errors="replace") if p.is_file() else ""

    if version not in text("index.html"):
        problems.append(f"index.html does not name {version}")
    install = text("install/index.html")
    if f'"version": "{version}"' not in install:
        problems.append(f"install/index.html metadata does not name {version}")
    channel = "production release" if version == PRODUCTION_VERSION else "draft preview"
    if channel not in install or PRODUCTION_VERSION not in install:
        problems.append(f"install/index.html does not state {channel!r} / production {PRODUCTION_VERSION}")
    emu_page = text("emu/index.html")
    if "__VERSION__" in emu_page or f"CAMEL GROOVE {version}" not in emu_page:
        problems.append(f"emu/index.html does not visibly show CAMEL GROOVE {version}")
    wasm = site / "emu" / "x0x.wasm"
    want = b"CAMEL GROOVE " + version.upper().encode()
    if not wasm.is_file() or not re.search(re.escape(want) + rb"(?![0-9A-Za-z.-])", wasm.read_bytes()):
        problems.append(f"emu/x0x.wasm does not carry {want.decode()!r}")
    for rel in ("manual/en/index.html", "manual/el/index.html", "manual/current/index.html",
                "new/index.html"):
        if version not in text(rel):
            problems.append(f"{rel} does not mention {version}")
    pkg = site / "firmware" / f"camel-groove-{version}.fwsc"
    if not pkg.is_file():
        problems.append(f"firmware/camel-groove-{version}.fwsc: missing")
    elif product_of(pkg.read_bytes()) != expected_identity(version):
        problems.append(f"firmware/{pkg.name}: identity {product_of(pkg.read_bytes())!r} "
                        f"does not match {version}")
    for path in sorted(site.rglob("*")):
        if path.is_file() and is_junk(path.name):
            problems.append(f"junk in site: {path.relative_to(site)}")
    emu_dir = site / "emu"
    if emu_dir.is_dir():
        for path in sorted(emu_dir.iterdir()):
            if path.is_file() and path.name not in EMU_FILES:
                problems.append(f"junk in site: emu/{path.name} (not an emulator file)")
    return problems


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    problems = check_site(sys.argv[1], sys.argv[2])
    for problem in problems:
        print(f"site-check: FAIL {problem}")
    if problems:
        print(f"site-check: {len(problems)} problem(s) in {sys.argv[1]} for {sys.argv[2]}")
        sys.exit(1)
    print(f"site-check: {sys.argv[1]} local links, PDFs, versions, analytics and junk all ok for {sys.argv[2]}")
