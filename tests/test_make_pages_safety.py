#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Safety tests for the static-site generator's output-directory handling."""
import tempfile
import unittest
import sys
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import make_pages


class MakePagesOutputSafety(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="camel-groove-pages-test-")
        self.root = Path(self.tmp.name)
        self.src = self.root / "repo"
        self.build = self.src / "build"
        self.build.mkdir(parents=True)
        self.old_src = make_pages.SRC
        self.old_build = make_pages.BUILD_ROOT
        make_pages.SRC = self.src
        make_pages.BUILD_ROOT = self.build

    def tearDown(self):
        make_pages.SRC = self.old_src
        make_pages.BUILD_ROOT = self.old_build
        self.tmp.cleanup()

    def test_accepts_new_child_of_build(self):
        self.assertEqual(make_pages.safe_output_path("build/pages"), self.build / "pages")

    def test_rejects_build_root_itself(self):
        with self.assertRaises(SystemExit):
            make_pages.safe_output_path(self.build)

    def test_rejects_path_outside_build(self):
        with self.assertRaises(SystemExit):
            make_pages.safe_output_path(self.root / "outside")

    def test_refuses_unowned_existing_directory_without_touching_it(self):
        out = self.build / "pages"
        out.mkdir()
        sentinel = out / "keep-me.txt"
        sentinel.write_text("do not delete", encoding="utf-8")
        with self.assertRaises(SystemExit):
            make_pages.safe_output_path(out)
        self.assertEqual(sentinel.read_text(encoding="utf-8"), "do not delete")

    def test_accepts_only_marked_generated_directory(self):
        out = self.build / "pages"
        out.mkdir()
        (out / make_pages.SITE_MARKER).write_text(
            make_pages.SITE_MARKER_CONTENT, encoding="utf-8")
        self.assertEqual(make_pages.safe_output_path(out), out)


    def test_accepts_valid_camel_xox_repository_url(self):
        with patch.dict("os.environ", {"CAMEL_XOX_REPO_URL": "https://github.com/owner/camel-xox/"}):
            self.assertEqual(make_pages.source_repo_url(), "https://github.com/owner/camel-xox")

    def test_rejects_repository_url_with_query_or_extra_path(self):
        for value in (
            "https://github.com/owner/camel-xox?tab=readme",
            "https://github.com/owner/camel-xox/tree/main",
            "https://github.com.evil.example/owner/camel-xox",
        ):
            with self.subTest(value=value), patch.dict("os.environ", {"CAMEL_XOX_REPO_URL": value}):
                with self.assertRaises(SystemExit):
                    make_pages.source_repo_url()

    def test_open303_mit_license_and_third_party_notices_are_bundled(self):
        project = Path(__file__).resolve().parents[1]
        mit = (project / "LICENSES" / "Open303-MIT.txt").read_text(encoding="utf-8")
        notices = (project / "THIRD_PARTY_NOTICES.md").read_text(encoding="utf-8")
        self.assertIn("Copyright (c) 2009 Robin Schmidt", mit)
        self.assertIn("The MIT License", mit)
        self.assertIn("Open303-MIT.txt", notices)
        self.assertIn("FUKIAI-LICENSE.txt", notices)

    def test_rejects_symlink_output(self):
        target = self.root / "outside"
        target.mkdir()
        link = self.build / "pages-link"
        try:
            link.symlink_to(target, target_is_directory=True)
        except (OSError, NotImplementedError):
            self.skipTest("directory symlinks are unavailable")
        with self.assertRaises(SystemExit):
            make_pages.safe_output_path(link)


if __name__ == "__main__":
    unittest.main(verbosity=2)
