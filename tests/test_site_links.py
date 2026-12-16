#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Local-links / PDF / version checks for the assembled site (tools/check_site_links.py,
tools/make_pages.py): broken local links are found, external/fragment links are not,
a missing or stale manual PDF fails, junk names are recognised, and the package
identity / wasm version checks reject another version's build."""
import os
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_site_links  # noqa: E402
import make_pages  # noqa: E402


class SiteLinks(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="camel-site-test-")
        self.site = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, rel, text):
        path = self.site / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def test_broken_local_links_found_external_ignored(self):
        self.write("index.html",
                   '<a href="manual/">m</a><a href="missing.pdf">p</a>'
                   '<a href="https://example.com/x">e</a><a href="#frag">f</a>'
                   '<a href="mailto:a@b.c">mail</a><img src="img/ok.png">')
        self.write("manual/index.html", '<a href="../index.html">home</a>')
        self.write("img/ok.png", "png")
        broken = check_site_links.find_broken_links(self.site)
        self.assertEqual(broken, [("index.html", "missing.pdf")])

    def test_directory_without_index_is_broken(self):
        self.write("index.html", '<a href="empty/">e</a>')
        (self.site / "empty").mkdir()
        self.assertEqual(check_site_links.find_broken_links(self.site),
                         [("index.html", "empty/")])

    def test_missing_and_stale_pdfs_fail_fresh_pdf_passes(self):
        for lang, name in check_site_links.PDFS:
            self.write(f"manual/{lang}/index.html", "0.2.31-beta manual")
        problems = check_site_links.pdf_problems(self.site, "0.2.31-beta")
        self.assertEqual(len(problems), 2)
        self.assertTrue(all("missing" in p for p in problems))
        old = time.time() - 3600
        for lang, name in check_site_links.PDFS:
            pdf = self.site / "manual" / lang / name
            pdf.write_bytes(b"%PDF-1.7 " + b"x" * 20000)
            os.utime(pdf, (old, old))
        problems = check_site_links.pdf_problems(self.site, "0.2.31-beta")
        self.assertEqual(len(problems), 2)
        self.assertTrue(all("stale" in p for p in problems))
        now = time.time()
        for lang, name in check_site_links.PDFS:
            os.utime(self.site / "manual" / lang / name, (now, now))
        self.assertEqual(check_site_links.pdf_problems(self.site, "0.2.31-beta"), [])

    def test_analytics_pages_events_and_production_gate(self):
        snippet = make_pages.ANALYTICS_SNIPPET
        for rel in check_site_links.ANALYTICS_PAGES:
            extra = ""
            if rel == "index.html":
                extra = ('<a data-camel-download="0.2.45-beta">download</a>'
                         '<a href="?camel-no-count=1">opt out</a> Global Privacy Control')
            if rel == "install/index.html":
                extra = ("!isStock && window.camelGrooveCount "
                         "camelGrooveCount(`install-start-${meta.version}`) "
                         "!isStock && window.camelGrooveCount "
                         "camelGrooveCount(`install-success-${meta.version}`) "
                         "!isStock && window.camelGrooveCount")
            self.write(rel, f"<html><body>{extra}{snippet}</body></html>")
        for rel in check_site_links.NO_ANALYTICS_PAGES:
            self.write(rel, "<html><body>plain</body></html>")
        self.assertEqual(check_site_links.analytics_problems(self.site, "0.2.45-beta"), [])
        # a draft/localhost leak or a second snippet must fail closed
        self.write("emu/index.html", f"<html><body>{snippet}{snippet}</body></html>")
        problems = check_site_links.analytics_problems(self.site, "0.2.45-beta")
        self.assertTrue(any("emu/index.html" in p for p in problems))

    def test_meta_titles_cheat_sheet_and_sitemap(self):
        og = '<meta property="og:image" content="x"><meta name="description" content="d">'
        self.write("manual/el/index.html",
                   '<html lang="el"><title>Οδηγός χρήσης · CAMEL GROOVE</title>')
        self.write("licenses/index.html",
                   '<title>Third-party notices · CAMEL GROOVE</title>'
                   '<a href="THIRD_PARTY_NOTICES.md">n</a>' + og)
        self.write("backup/index.html",
                   '<title>Back up · CAMEL GROOVE</title>'
                   '<meta property="og:title" content="Back up · CAMEL GROOVE">')
        self.write("install/index.html", '<meta name="description" content="d">')
        self.write("manual/current/index.html", og)
        self.write("manual/index.html", '<a href="../cheat-sheet.pdf">cheat</a>')
        self.write("index.html", '<a href="cheat-sheet.pdf">cheat</a>')
        (self.site / "cheat-sheet.pdf").write_bytes(b"%PDF-1.7 cheat")
        host = check_site_links.PRODUCTION_HOSTNAME
        self.write("sitemap.xml", "".join(
            f"<url><loc>https://{host}/{u}</loc></url>" for u in (
                "manual/current/",
                "manual/en/CAMEL-GROOVE_English_Beta_User_Guide.pdf",
                "manual/el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf",
                "cheat-sheet.pdf")))
        self.write("robots.txt", f"Sitemap: https://{host}/sitemap.xml\n")
        self.assertEqual(check_site_links.meta_problems(self.site), [])
        # the pre-fix shapes must fail: English Greek-manual title, no sitemap entry
        self.write("manual/el/index.html", "<title>CAMEL GROOVE · User guide</title>")
        self.write("sitemap.xml", "<urlset></urlset>")
        problems = check_site_links.meta_problems(self.site)
        self.assertTrue(any("manual/el" in p for p in problems))
        self.assertTrue(any("sitemap" in p for p in problems))

    def test_junk_names(self):
        for name in (".DS_Store", "x.c.bak", "make_pages.py.pre_x", "a.py:Zone.Identifier",
                     "._index.html", "x.tmp", "x.pyc"):
            self.assertTrue(make_pages.is_junk(name), name)
        for name in ("index.html", "x0x.wasm", "CAMEL-GROOVE_English_Beta_User_Guide.pdf"):
            self.assertFalse(make_pages.is_junk(name), name)

    def test_identity_and_wasm_version_fail_closed(self):
        self.assertEqual(make_pages.expected_identity("0.2.45-beta"), "FM-1_302")
        self.assertEqual(make_pages.expected_identity("0.2.46-beta"), "FM-1_302")
        self.assertEqual(make_pages.expected_identity("1.0-beta"), "FM-1_302")
        self.assertEqual(make_pages.expected_identity("0.2.44-beta"), "FM-1_9000244")
        self.assertEqual(make_pages.expected_identity("0.2.31-beta"), "FM-1_9000231")
        self.assertEqual(make_pages.expected_identity("0.2.13-beta"), "FM-1_9000213")
        with self.assertRaises(SystemExit):
            make_pages.expected_identity("DEV")
        wasm = b"\x00asm CAMEL GROOVE 0.2.31-BETA\x00"
        make_pages.check_wasm_version(wasm, "0.2.31-beta")  # the matching build passes
        for wrong in ("0.2.30-beta", "0.2.31", "DEV"):
            with self.assertRaises(SystemExit):
                make_pages.check_wasm_version(wasm, wrong)


if __name__ == "__main__":
    unittest.main(verbosity=2)
