#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make (or verify) a complete CAMEL GROOVE source backup archive.

A full backup contains everything needed to rebuild and re-test a release
without the original working tree:

    camel-groove-<version>-source/
      README-BACKUP.txt     what this archive is, and what is in it
      MANIFEST.sha256       SHA-256 of every other file in the archive
      source/               the source tree, INCLUDING build/gen/*.h
      site/                 the published site (firmware, emulator, manuals)
      logs/                 project logs given with --log
      <root files>          files given with --root-file (BUILD-LOG.md, ...)

The generated headers under source/build/gen/ are the point: an earlier
backup omitted them while its documentation claimed they were included, so
the archive alone could neither rebuild the firmware nor run the full host
tests. This tool therefore refuses to create an archive without them
(--allow-missing-headers overrides, for a deliberately partial archive, and
the README then says so).

Build outputs other than build/gen/*.h, reference checkouts, caches and
anything that looks like a secret (by filename, and by a content scan for
token-shaped strings) are excluded; a content-scan finding aborts the run
unless --allow-secret-findings is given after human review. Findings are
reported by path and pattern name only, never by value.

Examples:
  python3 tools/make_full_backup.py --version 0.2.16 \
      --source ~/workspace/camel-xox/work/camelxox \
      --site /path/to/published-site \
      --log ~/workspace/camel-xox/BUILD-LOG.md \
      --root-file ~/workspace/camel-xox/CHANGELOG.md \
      --out ~/workspace/camel-xox/camel-groove-0.2.16-source.zip
  python3 tools/make_full_backup.py --verify camel-groove-0.2.16-source.zip
  python3 tools/make_full_backup.py --verify camel-groove-0.2.16-source.zip --run-tests
"""
import argparse
import datetime
import hashlib
import os
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

REQUIRED_HEADERS = [
    "build/gen/felucca_font.h",
    "build/gen/x0x_drum_samples.h",
    "build/gen/x0x_drum_tables.h",
    "build/gen/ann_words.h",
]
EXCLUDE_DIRS = {".git", "__pycache__", "node_modules", ".venv", ".mypy_cache"}
EXCLUDE_SUFFIXES = {".pyc", ".o", ".a", ".so", ".dylib"}
# Known junk that accumulates in the working tree / a hand-assembled site and
# must not ride along in a backup (the source files themselves are left put):
# editor backups, pre-change snapshots, the abandoned make_pages visual
# experiments and landing patcher, temp stage scripts, OS sidecars.
JUNK_NAME = __import__("re").compile(
    r"(^\._|\.bak|\.pre_|~$|\.swp$|\.tmp$|\.orig$|:Zone\.Identifier$"
    r"|^make_pages_visual|^patch_camelxox_landing|^\.run_.*temp)")
SITE_EMU_FILES = {"index.html", "worklet.js", "words.js", "audio-visual.js",
                  "project-transfer.js", "midi-sync.js", "fm1-blue.webp",
                  "x0x.wasm"}  # midi-sync.js: emulator MIDI clock sync (0.2.45)


def is_junk_name(name):
    return (name in (".DS_Store", "Thumbs.db", "Zone.Identifier")
            or bool(JUNK_NAME.search(name)))
SECRET_NAME = re.compile(
    r"(^\.env($|\.)|token|secret|credential|\.pem$|\.key$|^id_rsa|^\.netrc$|\.p12$|\.pfx$)",
    re.IGNORECASE,
)
SECRET_CONTENT = [
    ("github-token", re.compile(r"ghp_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}")),
    ("netlify-token", re.compile(r"nfp_[A-Za-z0-9]{20,}")),
    ("openai-style-key", re.compile(r"sk-[A-Za-z0-9]{20,}")),
    ("aws-access-key", re.compile(r"AKIA[0-9A-Z]{16}")),
    ("private-key", re.compile(r"-----BEGIN [A-Z ]*PRIVATE KEY-----")),
    ("assigned-secret", re.compile(
        r"(?i)(api[_-]?key|access[_-]?token|auth[_-]?token|secret|password)"
        r"\s*[:=]\s*['\"][^'\"\s]{12,}['\"]")),
]


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def collect(root: Path, arc_prefix: str, is_source: bool):
    """Return ([(arcname, path)], [skipped descriptions])."""
    files, skipped = [], []
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = Path(dirpath).relative_to(root)
        keep = []
        for d in sorted(dirnames):
            rel = rel_dir / d
            if d in EXCLUDE_DIRS:
                skipped.append(f"{arc_prefix}/{rel}/ (excluded directory)")
            elif is_source and rel.parts[0] == "build" and rel != Path("build/gen"):
                # Only build/gen/*.h is kept from build/ (handled below).
                if rel != Path("build"):
                    skipped.append(f"{arc_prefix}/{rel}/ (build output)")
                else:
                    keep.append(d)
            else:
                keep.append(d)
        dirnames[:] = keep
        for name in sorted(filenames):
            path = Path(dirpath) / name
            rel = rel_dir / name
            arc = f"{arc_prefix}/{rel.as_posix()}"
            if path.is_symlink():
                skipped.append(f"{arc} (symlink, not followed)")
                continue
            if is_source and rel.parts[0] == "build":
                if rel.parent == Path("build/gen") and name.endswith(".h"):
                    files.append((arc, path))
                else:
                    skipped.append(f"{arc} (build output)")
                continue
            if is_junk_name(name) or path.suffix in EXCLUDE_SUFFIXES:
                skipped.append(f"{arc} (junk/cache/build artefact)")
                continue
            if is_source and rel.parent == Path(".") and path.suffix in (".wav", ".png"):
                # 0.2.43: example renders/screenshots at the tree root are
                # outputs, not source (they bloated the archive and made
                # its size contradict the README). assets/ media stays.
                skipped.append(f"{arc} (example render at tree root, output not source)")
                continue
            if (not is_source and rel.parent == Path("emu")
                    and name not in SITE_EMU_FILES):
                skipped.append(f"{arc} (junk in site emu/: not an emulator file)")
                continue
            if SECRET_NAME.search(name):
                skipped.append(f"{arc} (secret-looking filename, excluded)")
                continue
            files.append((arc, path))
    return files, skipped


def scan_secrets(files):
    findings = []
    for arc, path in files:
        try:
            if path.stat().st_size > 2_000_000:
                continue
            text = path.read_bytes().decode("utf-8", errors="strict")
        except (OSError, UnicodeDecodeError):
            continue
        for label, pattern in SECRET_CONTENT:
            if pattern.search(text):
                findings.append((arc, label))
    return findings


def make_backup(args) -> int:
    source = Path(args.source).expanduser().resolve()
    if not source.is_dir():
        print(f"error: --source {source} is not a directory", file=sys.stderr)
        return 2
    out = Path(args.out).expanduser().resolve()
    for label, root in [("source", source)] + (
            [("site", Path(args.site).expanduser().resolve())] if args.site else []):
        if out == root or root in out.parents:
            print(f"error: --out must not be inside the {label} tree", file=sys.stderr)
            return 2
    if out.exists() and not args.force and not args.dry_run:
        print(f"error: {out} exists (use --force to overwrite)", file=sys.stderr)
        return 2

    missing_headers = [h for h in REQUIRED_HEADERS if not (source / h).is_file()]
    if missing_headers and not args.allow_missing_headers:
        print("error: generated headers missing from the source tree:", file=sys.stderr)
        for h in missing_headers:
            print(f"  {h}", file=sys.stderr)
        print("Build once (./build.sh or host/build_host.sh) so they exist, or pass "
              "--allow-missing-headers for a deliberately partial archive.", file=sys.stderr)
        return 2

    version = args.version[:-5] if args.version.endswith("-beta") else args.version
    top = f"camel-groove-{version}-beta-source"
    files, skipped = collect(source, f"{top}/source", is_source=True)
    if args.site:
        site = Path(args.site).expanduser().resolve()
        if not site.is_dir():
            print(f"error: --site {site} is not a directory", file=sys.stderr)
            return 2
        f, s = collect(site, f"{top}/site", is_source=False)
        files += f
        skipped += s
    for log in args.log or []:
        p = Path(log).expanduser().resolve()
        if p.is_dir():
            f, s = collect(p, f"{top}/logs/{p.name}", is_source=False)
            files += f
            skipped += s
        elif p.is_file():
            files.append((f"{top}/logs/{p.name}", p))
        else:
            print(f"error: --log {p} not found", file=sys.stderr)
            return 2
    for extra in args.root_file or []:
        p = Path(extra).expanduser().resolve()
        if not p.is_file():
            print(f"error: --root-file {p} not found", file=sys.stderr)
            return 2
        files.append((f"{top}/{p.name}", p))

    files.sort(key=lambda item: item[0])
    findings = scan_secrets(files)
    if findings and not args.allow_secret_findings:
        print("error: possible secrets found (path and pattern only):", file=sys.stderr)
        for finding in findings:
            print(f"  {finding[0]} [{finding[1]}]", file=sys.stderr)
        print("Review them; re-run with --allow-secret-findings only if they are "
              "known false positives.", file=sys.stderr)
        return 2

    date = args.date or datetime.date.today().isoformat()
    entries = []  # (arcname, bytes)
    for arc, path in files:
        entries.append((arc, path.read_bytes()))
    total = sum(len(data) for _, data in entries)

    wavs = all((source / "assets/909" / n).is_file() for n in ("hh.wav", "ride.wav", "crash.wav"))
    barlow = (source / "assets/fonts/BarlowSemiCondensed-SemiBold.ttf").is_file()
    fwsc_lines = []
    for arc, data in entries:
        base = arc.rsplit("/", 1)[-1]
        if arc.startswith(f"{top}/site/firmware/") and f"-{version}-beta" in base and base.endswith(".fwsc"):
            fwsc_lines.append(f"  {arc[len(top) + 1:]}  {len(data)} B  SHA-256 {sha256(data)}")
    header_lines = []
    for h in REQUIRED_HEADERS:
        arc = f"{top}/source/{h}"
        data = dict(entries).get(arc)
        header_lines.append(f"  {h}  {'MISSING' if data is None else f'{len(data)} B  SHA-256 {sha256(data)}'}")

    readme = f"""CAMEL GROOVE {version}-beta — full source backup ({date})

source/  the full source tree, manuals and docs included, WITH the generated
         headers in source/build/gen/ (listed below), so this archive alone
         can rebuild the firmware and run the host tests.
site/    the website as given to the backup tool (firmware package,
         emulator, manuals + PDFs), when included. It may be a DRAFT preview
         build: its presence here does not mean this version was published
         to production or tested on a real FM-1; see the logs/changelog.
logs/    project logs given to the backup tool, when included.
MANIFEST.sha256  SHA-256 of every file in this archive except itself.
         Verify after unpacking:  sha256sum -c MANIFEST.sha256
         (run it from inside the {top}/ directory)

Generated headers included:
{chr(10).join(header_lines)}

Binary inputs in source/: 909 WAVs {'included' if wavs else 'NOT included (the generated headers above cover them)'};
Barlow TTFs {'included' if barlow else 'NOT included (the generated font header above covers them)'}.
{'Firmware package(s) for this version in site/:' + chr(10) + chr(10).join(fwsc_lines) if fwsc_lines else 'No site/firmware package for this version was included.'}

Restore / check:
  unzip camel-groove-{version}-source.zip
  cd {top} && sha256sum -c MANIFEST.sha256
  cd source && tests/run_tests.sh     # host tests + simulator scenarios
  ./build.sh                          # firmware package (needs the JieLi toolchain)

Test notes: tests/run_tests.sh skips the three engine reference tests
(drum909 needs a 9W9 checkout, drum808 an 8W8 checkout, bass303 a
schwung-303 checkout -- set NINEW9_DIR / EIGHTW8_DIR / SCHWUNG303)
and update-loader (needs AC79_SDK); everything else runs from this
archive alone. The target disassembly (x0x.dis at the archive root,
when given) is the artifact the target DSP budget check reads; no
.map/.elf is produced by the JieLi build, so none is included.
Browser and real-FM-1 verification are NOT part of this archive:
see the logs for what was actually tested, and on what.

Excluded on purpose: build outputs other than build/gen/*.h, example
renders/screenshots at the source tree root (*.wav/*.png outputs),
reference
checkouts under build/, caches (__pycache__, .pyc), junk (editor backups
.bak*, .pre_* snapshots, make_pages_visual*/patch_camelxox_landing*
experiments, temp stage scripts, .DS_Store/Thumbs.db, Windows
Zone.Identifier sidecars, stray non-emulator files in site/emu/), symlinks,
and anything secret-looking.
Shell scripts (.sh) are stored executable.
No secrets or tokens are included (filename filter + content scan
{'passed' if not findings else 'findings reviewed and allowed by the operator'}).
GPL-3.0-only, see source/LICENSE.
"""
    entries.append((f"{top}/README-BACKUP.txt", readme.encode()))
    entries.sort(key=lambda item: item[0])
    seen, duplicates = set(), []
    for arc, _data in entries:
        if arc in seen:
            duplicates.append(arc)
        seen.add(arc)
    if duplicates or f"{top}/MANIFEST.sha256" in seen:
        print("error: duplicate archive entries or a pre-existing MANIFEST.sha256: "
              + ", ".join(sorted(set(duplicates))), file=sys.stderr)
        return 2
    # The manifest lists every other file, never itself: a self-entry can
    # never verify (its hash would have to include its own line).
    manifest = "".join(f"{sha256(data)}  {arc[len(top) + 1:]}\n" for arc, data in entries)
    entries.append((f"{top}/MANIFEST.sha256", manifest.encode()))
    entries.sort(key=lambda item: item[0])

    print(f"backup: {len(entries)} files, {total} B of payload, "
          f"{len(skipped)} skipped entries")
    for item in skipped:
        print(f"  skipped {item}")
    if missing_headers:
        print(f"  WARNING: missing generated headers: {', '.join(missing_headers)}")
    if args.dry_run:
        print("dry run: no archive written")
        return 0

    stamp = tuple(int(x) for x in date.split("-")) + (0, 0, 0)
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for arc, data in entries:
            info = zipfile.ZipInfo(arc, date_time=stamp)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (0o755 if arc.endswith(".sh") else 0o644) << 16
            zf.writestr(info, data)
    print(f"backup: wrote {out} ({out.stat().st_size} B, "
          f"SHA-256 {sha256(out.read_bytes())})")
    return 0


def verify_backup(args) -> int:
    archive = Path(args.verify).expanduser().resolve()
    if not archive.is_file():
        print(f"error: {archive} not found", file=sys.stderr)
        return 2
    print(f"verify: {archive} ({archive.stat().st_size} B, "
          f"SHA-256 {sha256(archive.read_bytes())})")
    with tempfile.TemporaryDirectory(prefix="camel-backup-verify-") as tmp:
        with zipfile.ZipFile(archive) as zf:
            names = zf.namelist()
            for name in names:
                parts = Path(name).parts
                if name.startswith("/") or ".." in parts:
                    print(f"error: unsafe path in archive: {name}", file=sys.stderr)
                    return 2
            zf.extractall(tmp)
        roots = [p for p in Path(tmp).iterdir() if p.is_dir()]
        if len(roots) != 1:
            print(f"error: expected one top directory, found {[r.name for r in roots]}",
                  file=sys.stderr)
            return 2
        root = roots[0]
        manifest = root / "MANIFEST.sha256"
        if not manifest.is_file():
            print("error: MANIFEST.sha256 missing", file=sys.stderr)
            return 2
        listed, bad = {}, []
        duplicate_names = sorted({n for n in names if names.count(n) > 1})
        for line in manifest.read_text().splitlines():
            digest, _, rel = line.partition("  ")
            rel = rel[2:] if rel.startswith("./") else rel
            if rel == "MANIFEST.sha256":
                bad.append("MANIFEST.sha256 (manifest must not list itself)")
                continue
            if rel in listed:
                bad.append(f"{rel} (duplicate manifest entry)")
            listed[rel] = digest
            target = root / rel
            if not target.is_file() or sha256(target.read_bytes()) != digest:
                bad.append(rel)
        on_disk = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()}
        unlisted = sorted(on_disk - set(listed) - {"MANIFEST.sha256"})
        print(f"verify: {len(listed)} files in manifest, {len(bad)} mismatched/missing, "
              f"{len(unlisted)} unlisted")
        for rel in bad + unlisted:
            print(f"  BAD {rel}")
        missing = [h for h in REQUIRED_HEADERS if not (root / "source" / h).is_file()]
        print(f"verify: generated headers {'all present' if not missing else 'MISSING: ' + ', '.join(missing)}")
        secret_names = [n for n in names if SECRET_NAME.search(Path(n).name)]
        with zipfile.ZipFile(archive) as zf:
            non_exec = [i.filename for i in zf.infolist()
                        if i.filename.endswith(".sh")
                        and not (i.external_attr >> 16) & 0o111]
            junk = [n for n in names if is_junk_name(Path(n).name)
                    or "__pycache__" in n or n.endswith(".pyc")
                    or ("/site/emu/" in n and Path(n).parent.name == "emu"
                        and Path(n).name not in SITE_EMU_FILES)]
        print(f"verify: non-executable .sh: {non_exec or 'none'}; "
              f"junk files: {junk or 'none'}")
        print(f"verify: secret-looking filenames: {secret_names or 'none'}")
        if duplicate_names:
            print(f"verify: duplicate archive entries: {duplicate_names}")
        ok = (not bad and not unlisted and not missing and not secret_names
              and not non_exec and not junk and not duplicate_names)
        if args.run_tests and ok:
            print("verify: running source/tests/run_tests.sh ...")
            proc = subprocess.run(["sh", "tests/run_tests.sh"], cwd=root / "source",
                                  capture_output=True, text=True)
            tail = proc.stdout.strip().splitlines()[-40:]
            print("\n".join(tail))
            if proc.stderr.strip():
                print(proc.stderr.strip()[-2000:], file=sys.stderr)
            print(f"verify: run_tests.sh exit {proc.returncode}")
            ok = proc.returncode == 0
        print(f"verify: {'OK' if ok else 'FAILED'}")
        return 0 if ok else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--version", help="release version, e.g. 0.2.16")
    ap.add_argument("--source", help="source tree directory")
    ap.add_argument("--site", help="published site directory (optional)")
    ap.add_argument("--log", action="append", help="log file or directory (repeatable)")
    ap.add_argument("--root-file", action="append",
                    help="file to place at the archive root (repeatable)")
    ap.add_argument("--out", help="output .zip path")
    ap.add_argument("--date", help="archive date YYYY-MM-DD (default: today)")
    ap.add_argument("--force", action="store_true", help="overwrite --out")
    ap.add_argument("--dry-run", action="store_true", help="list and check, write nothing")
    ap.add_argument("--allow-missing-headers", action="store_true",
                    help="allow a deliberately partial archive without build/gen/*.h")
    ap.add_argument("--allow-secret-findings", action="store_true",
                    help="proceed despite content-scan findings (after review)")
    ap.add_argument("--verify", metavar="ZIP", help="verify an existing backup archive")
    ap.add_argument("--run-tests", action="store_true",
                    help="with --verify: also run the extracted host tests")
    args = ap.parse_args()
    if args.verify:
        return verify_backup(args)
    if not (args.version and args.source and args.out):
        ap.error("--version, --source and --out are required (or use --verify)")
    return make_backup(args)


if __name__ == "__main__":
    raise SystemExit(main())
