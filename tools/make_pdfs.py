#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render the manual PDFs into an assembled site, from the manual HTML in that site.

  tools/make_pdfs.py SITE_DIR VERSION

The English/Greek manual HTML must already carry VERSION (tools/make_pages.py
checks the sources); each PDF is rendered beside its HTML with WeasyPrint and
then checked: %PDF header, a plausible size, and fresher than the HTML it was
rendered from. A stale PDF from an older manual is therefore impossible in
this flow: it is always regenerated, never copied. Needs WeasyPrint in the
interpreter that runs this script (tools/publish_pages.sh finds one, or set
CAMEL_PDF_PYTHON to a python with weasyprint installed)."""
import sys
from pathlib import Path

MANUALS = (("en", "CAMEL-GROOVE_English_Beta_User_Guide.pdf"),
           ("el", "CAMEL-GROOVE_Greek_Beta_User_Guide.pdf"))


def make_pdfs(site, version):
    try:
        from weasyprint import HTML
    except ImportError:
        raise SystemExit("make_pdfs: WeasyPrint is not installed in this python; "
                         "install it or set CAMEL_PDF_PYTHON to a python that has it")
    site = Path(site)
    for lang, pdf_name in MANUALS:
        html_path = site / "manual" / lang / "index.html"
        if not html_path.is_file():
            raise SystemExit(f"make_pdfs: no {html_path}: assemble the site first (tools/make_pages.py)")
        if version not in html_path.read_text(encoding="utf-8"):
            raise SystemExit(f"make_pdfs: {html_path} does not mention {version}: refusing to "
                             f"render a PDF of another version's manual as {version}")
        pdf_path = html_path.parent / pdf_name
        HTML(filename=str(html_path)).write_pdf(str(pdf_path))
        data = pdf_path.read_bytes()
        if not data.startswith(b"%PDF") or len(data) < 10000:
            raise SystemExit(f"make_pdfs: {pdf_path} is not a plausible PDF ({len(data)} B)")
        if pdf_path.stat().st_mtime < html_path.stat().st_mtime - 5:
            raise SystemExit(f"make_pdfs: {pdf_path} is older than its manual HTML: stale PDF")
        print(f"pdf: {pdf_path} ({len(data)} B, from the {version} manual)")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    make_pdfs(sys.argv[1], sys.argv[2])
