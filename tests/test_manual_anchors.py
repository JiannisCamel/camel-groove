#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Manual TOC/anchor check (0.2.21): every in-page link in the manuals
and the changelog resolves to an id on the same page, ids are unique
and non-empty, and the Greek manual's contents list is links (its
"Περιεχόμενα" heading was not recognised, so it rendered as plain
text, and Greek headings slugged to empty ids)."""
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SRC / "tools"))
import manual_html  # noqa: E402

DOCS = ["docs/CAMEL-XOX_ENGLISH_BETA_MANUAL.md",
        "docs/CAMEL-XOX_GREEK_BETA_MANUAL.md",
        "docs/CAMEL-XOX_USER_GUIDE.md",
        "docs/NEW.md"]
failed = False
for doc in DOCS:
    body = manual_html.convert((SRC / doc).read_text())
    ids = re.findall(r'id="([^"]*)"', body)
    hrefs = re.findall(r'href="#([^"]+)"', body)
    broken = [h for h in hrefs if h not in ids]
    dupes = sorted({i for i in ids if ids.count(i) > 1})
    empty = ids.count("")
    print(f"{doc}: {len(hrefs)} in-page links, {len(broken)} broken, "
          f"{len(dupes)} duplicate ids, {empty} empty ids")
    if broken or dupes or empty:
        failed = True
        if broken:
            print(f"  broken: {broken}")
        if dupes:
            print(f"  duplicates: {dupes}")
    toc = re.search(r'<nav class="contents".*?</nav>', body, re.S)
    if toc:
        # contents numbering must match the body: the explicit number is
        # in the link text (10A stays 10A, not the list's 11th item)
        entries = re.findall(r'<a href="#(s\d+[A-Z]?)">(\d+[A-Z]?)\. ', toc.group(0))
        bad = [(href, num) for href, num in entries if href != "s" + num]
        print(f"  contents entries numbered as body: {len(entries)}"
              + (f", MISMATCH {bad}" if bad else ""))
        if bad or not entries:
            failed = True
    if "GREEK" in doc:
        toc = re.search(r'<nav class="contents".*?</nav>', body, re.S)
        links = re.findall(r'href="#(s\d+[A-Z]?)"', toc.group(0)) if toc else []
        print(f"  Greek contents links: {len(links)} ({', '.join(links)})")
        if len(links) < 15:
            failed = True
            print("  FAIL: Greek contents list is not linked")
sys.exit(1 if failed else 0)
