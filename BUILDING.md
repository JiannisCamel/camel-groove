# Building CAMEL GROOVE

The build makes three files in `build/`:

| File | What |
| --- | --- |
| `x0x.bin` | the firmware app |
| `loader/ota.bin` | the update loader |
| `x0x.fwsc` | the installable package (app + loader) |

## Prerequisites

- Python 3 with Pillow: `pip3 install Pillow`
- On macOS or other non-Linux x86-64 hosts, Docker is used to run each tool in a
  `linux/amd64` `debian:bookworm-slim` container (Rosetta on Apple silicon). Keep the source
  tree in a folder Docker can share. On Ubuntu/WSL2 x86-64, the toolchain runs natively and Docker is not required.
- The JieLi Linux toolchain (clang 4.0.1 for pi32v2, from JieLi's package server):

  ```
  tools/get_toolchain.sh            # installs to ~/.jieli/toolchain
  ```

- The JieLi AC79 SDK (Apache-2.0). The package uses three of its files
  (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); they are not part of this tree.

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

- Node.js (optional, for the web tests).

On Linux x86-64 (including Ubuntu under WSL2) the firmware toolchain runs natively and Docker is not needed. The browser emulator is a separate build and additionally requires Emscripten (`emcc`) and Node.js. To install the official Emscripten SDK locally under `~/emsdk` (without changing `.bashrc` or system packages), run:

  ```sh
  tools/setup_emsdk.sh
  . "$HOME/emsdk/emsdk_env.sh"       # in each new WSL terminal
  tools/setup_emsdk.sh --check       # verify emcc and Node.js
  ```

  The script uses the official emsdk installer and its `latest` SDK target; it does not touch the JieLi/AC79 toolchain. See the [official Emscripten install guide](https://emscripten.org/docs/getting_started/downloads.html).

## Build

```
./build.sh
```

`JIELI_TOOLCHAIN` and `AC79_SDK` override the default locations
(`~/.jieli/toolchain`, `~/fw-AC79_AIoT_SDK`).

`./build.sh --release 0.2.61-beta` makes a release build; the package is `build/x0x-0.2.61-beta.fwsc` (identity `FM-1_302`, Camel Groove's own fixed identity from 0.2.45 on; older versions keep their historical `FM-1_9XXYYZZ` identity).

For a release validation run on the already-configured Linux/WSL2 build machine, use:

```
tools/camelxox_release_check.sh 0.2.61-beta
```

This preserves existing target artifacts under `build/pre-release-preserved/`, builds the
versioned `.fwsc`, checks the target DSP loop budget and installer protocol, and runs the browser
emulator regression tests when both Emscripten and Node.js are available. It does not install
or update toolchains, flash the FM-1, sign artifacts, push Git, or deploy a site. If Emscripten
is unavailable, the target build and checks still run and the emulator stage is explicitly skipped.

On macOS with podman instead of Docker, put a `docker` script that runs `exec podman "$@"` first
on your PATH. `X0X_JOBS` (default 4) limits parallel compiles: a podman machine drops
connections when many containers start at once.

Build option: `X0X_CDC=1` adds Felucca's USB serial function (off by default: one plain
MIDI interface). Development builds only: `tools/build.py` refuses `X0X_CDC=1` (and
`X0X_DEBUG=1`) in a `--release` build, and a release build also fails if the SDK files
differ from the pinned AC79NN_SDK_V1.2.1_2023-12-13 hashes.

The build uses the generated headers in `build/gen/`: the font and the nonlinear DSP tables (the
legacy percussion samples are only needed by the 909 fidelity tests;
`tools/gen_drum_samples.py --tables-only` makes the tables without the
909 WAVs). These headers are committed in the
repository and included in full backup archives; `tools/build.py` regenerates one when it is
missing or when an input present in the tree (Barlow TTFs, 909 WAVs, `firmware/words.tsv`) is
newer than it, and uses it as-is when those binary inputs are absent. If both a header and its
inputs are absent, the device build fails loudly rather than substituting assets; only the
host simulator falls back (bundled Terminus font, announced when it
does so), and that fallback must never be used for a device release. It fails if a soft-double routine is linked (a `double` crept in) and
checks the image, RAM and pool sizes. The host test runner also checks the target DSP
loop-cost budget against `tests/target_budget.txt` when `build/x0x.dis` exists; refresh that
budget only after reviewing a deliberate target-side DSP change.

## Tests

```
tests/run_tests.sh
```

Runs, on the build machine: the maths library against libm; the sequencer and TB-3PO
(against the pinned, minimal schwung-tb3po generator reference in `tests/refs/`, or an
upstream checkout supplied through `TB3PO_REF`); each engine against its
original (9W9, 8W8, schwung-303 — the scripts in `tests/host/` say where they look
for those sources); flash storage; Felucca's update-path tests against `build/x0x.fwsc`
(the loader test needs `AC79_SDK`); and the whole app in the simulator
(`tests/scenarios/*.x0x`), with its screenshots and audio in `build/scenarios/`.

`host/build_host.sh` builds the simulator alone; `build/host/x0x_host SCRIPT OUTDIR` runs one
script (the command list is at the top of `host/x0x_host.c`). The simulator scenarios can also
be run directly, in parallel, with `tests/run_scenarios.sh` (default two workers; set
`X0X_TEST_JOBS` to change this). The 909 sample-fidelity tests (`drum-pan`, `dsp-hash`) run
whenever the 909 WAVs or the generated sample header are present, and are reported as skipped
only when both are absent.

## Install

Do not use the upstream X0X or Felucca public installer for CAMEL GROOVE. Until the CAMEL GROOVE release
site has been built and reviewed, install only a verified package with the project command-line
installer. The generated CAMEL GROOVE site includes its own Web MIDI installer.

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/x0x.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Or, to install your own build from the web installer, make a local copy of the site and open it from `localhost`
(Web MIDI needs a secure context):

```
./build.sh --release 0.2.61-beta                  # the site wants a release build (identity FM-1_302)
X0X_VERSION=0.2.61-beta sh web/emu/build.sh      # build/emu/ (needs Emscripten)
CAMEL_XOX_REPO_URL=https://github.com/JiannisCamel/camel-groove \
  python3 tools/make_pages.py build/x0x-0.2.61-beta.fwsc 0.2.61-beta build/pages
cd build/pages && python3 -m http.server 8000
# open http://localhost:8000/install/
```

Installing firmware is at your own risk. If the FM-1 no longer starts but reaches the chip's
update mode (4C4A:8057 on USB), `tools/fm1_rescue.sh` puts stock back from a Mac (V15 or V16, whichever bootloader the FM-1 has) (docs/CAMEL-XOX_USER_GUIDE.md,
Recovery); otherwise recovery needs [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).

## Publishing the CAMEL GROOVE site

The CAMEL GROOVE GitHub repository is
[github.com/JiannisCamel/camel-groove](https://github.com/JiannisCamel/camel-groove).
Set `CAMEL_XOX_REPO_URL=https://github.com/JiannisCamel/camel-groove` before
running `tools/make_pages.py` so the Source card links there; only a
`https://github.com/OWNER/REPOSITORY` URL is accepted, which prevents the
CAMEL GROOVE site from linking to the upstream X0X repository by mistake.
Without it, the Source card is omitted.

For Netlify, configure the existing site to publish the generated static site
directory (the `OUT_DIR` argument passed to `tools/make_pages.py`). The output
must be a child of this project's `build/` directory. The generator refuses to
replace an existing directory unless it carries its own CAMEL GROOVE output marker;
this prevents a typo or an arbitrary path from causing unrelated files to be
deleted. It stages a complete site first and swaps it into place only after the
build succeeds. Do not change the existing production deploy until the new
output has been reviewed and the Netlify Git connection/build settings are
explicitly confirmed. The site generator still requires a release `.fwsc`
package and a built `build/emu` directory; it does not create either one.

## Publishing a release (inherited upstream workflow — not how CAMEL GROOVE releases)

CAMEL GROOVE releases are published by hand: draft deploy first, production
only with the project owner's explicit approval, then the GitHub repo sync.
The tag workflow below is inherited from X0X and is not present in this tree.

Push a version tag (for example `v1.1.1`) to run `.github/workflows/release.yml`. It calls
[`zvenson/fm1-build` at `v1`](https://github.com/zvenson/fm1-build/tree/v1), the same reviewed
builder used by [Melodee](https://github.com/keremimo/melodee/commit/4f5fb6df7cb5573bd4694df78f81a0a416c0dfd2).
The builder runs X0X's `./build.sh --release VERSION` and `tests/run_tests.sh`, then signs
GitHub build provenance for both `x0x-VERSION.fwsc` and `x0x-VERSION-app.bin`. The reference
engines used by the host tests are fetched at fixed commits. Test failures block attestation
and publication.

The workflow prepares a draft, verifies the packages' SHA-256 checksums and attestations
against the shared builder, source tag and commit, then publishes the release. Tags with a
suffix (such as `v1.2-beta`) become prereleases. An existing public release is never rebuilt;
use a new tag. Reruns can resume a draft. A manual run on a branch builds and attests a
development package, available in the run's `packages` artifact, without creating a release.
The verification job searches the downloaded artifact recursively for `.fwsc` and
`*-app.bin` files. This is intentional: GitHub artifact uploads preserve paths relative to
the glob's common directory, so the original `build/release-assets/` prefix is stripped
after download. The job fails closed if it finds no package to verify.

To verify a downloaded release package yourself (requires GitHub CLI authentication):

```sh
tag=v1.1.1
repo=JiannisCamel/camel-groove
gh release download "$tag" --repo "$repo" --dir build/verify --pattern '*.fwsc'
git fetch origin "refs/tags/$tag:refs/tags/$tag"
gh attestation verify "build/verify/x0x-${tag#v}.fwsc" --repo "$repo" \
  --signer-workflow zvenson/fm1-build/.github/workflows/build.yml \
  --source-ref "refs/tags/$tag" --source-digest "$(git rev-parse "$tag^{commit}")"
```

The same command verifies the release's `*-app.bin`. `SHA256SUMS` accompanies the downloads;
checksums alone do not establish signed build provenance. The Firmware Hub recognises the
shared builder's signed attestations as evidence that a package was built from source.

The publication bundle is prepared locally for the existing Netlify project. Download the
attested `.fwsc` from the release into `build/`, then run:

```sh
tools/publish_pages.sh VERSION                 # writes build/pages/
# Review build/pages/ before creating a draft deploy:
netlify deploy --dir=build/pages
```

`tools/publish_pages.sh` builds the matching Emscripten browser emulator and assembles the
landing page, Web MIDI installer, manuals (English/Greek/current), mirror and
backup pages, what's-new, third-party license notices, reader words and the
exact firmware package. It fail-closes on any version mismatch (package
identity, the version string baked into the emulator wasm, the visible
emulator version, the manuals, what's-new), then generates the manual PDFs
itself (`tools/make_pdfs.py`, WeasyPrint — set `CAMEL_PDF_PYTHON` if it is
not in `python3`) from the assembled manual HTML, so a stale PDF from an
older manual can never be copied in, and finally runs
`tools/check_site_links.py` (local links, PDFs present and fresh, versions,
no junk in the site). No WeasyPrint means no bundle: the manual selector
links the PDFs, so they are not optional. Before a release, update the landing status line in
`tools/make_pages.py` (draft preview vs production) to match what is true. It does **not** push to GitHub Pages, change a Git remote, or deploy to Netlify. The
`netlify deploy` command without `--prod` creates a draft deploy/preview; do not use `--prod`
until the preview has been reviewed and explicitly approved. Keep the existing `camel-groove`
production deployment untouched during preparation. (The old
`camel-x0x` site is only a 301 redirect to camel-groove.netlify.app;
never deploy the site there.)
