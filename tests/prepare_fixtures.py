#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Decode the checked-in base64 flash fixtures for host simulator scenarios.

The .bin.b64 files are the checked-in form (text-only upload paths); the
decoded .bin files are generated and git-ignored. In a full working tree the
.bin files may already exist: they are rewritten only when their content
differs from the decoded .b64, so a stale fixture cannot silently survive.
"""
import base64
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "tests" / "fixtures"

for encoded in sorted(list(FIXTURES.glob("*.bin.b64")) + list(FIXTURES.glob("*.x0b.b64"))):
    target = encoded.with_suffix("")
    data = base64.b64decode(encoded.read_bytes(), validate=True)
    if not target.exists() or target.read_bytes() != data:
        target.write_bytes(data)
        print(f"fixture: {target.name}")
