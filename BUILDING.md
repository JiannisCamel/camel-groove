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

`./build.sh --release 0.2.12-beta` makes a release build; the package is `build/x0x-0.2.12-beta.fwsc`
(published on the site as `camel-groove-0.2.12-beta.fwsc`, identity `FM-1_9000212`).

For a release validation run on the already-configured Linux/WSL2 build machine, use:

```
tools/camelxox_release_check.sh 0.2.12-beta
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
MIDI interface).

The build uses `build/gen/`, whose headers are committed in this tree: the font, the 909 drum
samples and tables, the built-in break loops and the screen-reader words. They are deterministic,
and a fresh clone builds byte-identical firmware from them; `tools/build.py` regenerates only a
header that is missing. The binary inputs they come from (the Barlow TTFs, the 909 WAVs) are not
in this tree — see README.md. To regenerate the headers, delete `build/gen/*.h` and provide those
inputs. Opt-in, `X0X_BREAK_BANK=DIR` builds the break bank from one-bar WAVs instead
(`tools/import_breaks.py` makes such a folder from BB Gen's samples, in `build/breaks/`); see
README.md, Breaks. The break bank itself is rendered by the 909 port on the host
(`tools/gen_builtin_break.sh`, needs a host `cc`). The build fails if a soft-double routine is
linked (a `double` crept in) and checks the image, RAM and pool sizes. The host test runner also
checks the target DSP loop-cost budget against `tests/target_budget.txt` when `build/x0x.dis`
exists; refresh that budget only after reviewing a deliberate target-side DSP change.

## Tests

```
tests/run_tests.sh
```

Runs, on the build machine: the maths library against libm; the sequencer and TB-3PO
(against the pinned, minimal schwung-tb3po generator reference in `tests/refs/`, or an
upstream checkout supplied through `TB3PO_REF`); each engine against its
original (9W9, 8W8, schwung-303, BB Gen — the scripts in `tests/host/` say where they look
for those sources); flash storage; Felucca's update-path tests against `build/x0x.fwsc`
(the loader test needs `AC79_SDK`); and the whole app in the simulator
(`tests/scenarios/*.x0x`), with its screenshots and audio in `build/scenarios/`.

`host/build_host.sh` builds the simulator alone; `build/host/x0x_host SCRIPT OUTDIR` runs one
script (the command list is at the top of `host/x0x_host.c`).

## Install

Do not use the upstream X0X or Felucca public installer for CAMEL GROOVE. The CAMEL GROOVE site
(https://camel-x0x.netlify.app) has its own Web MIDI installer for the current release. To install
a package you built yourself, use the project command-line installer below, or a local copy of
the site. Before installing anything, verify the package's SHA-256 against the release notes.

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/x0x.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Or, to install your own build from the web installer, make a local copy of the site and open it from `localhost`
(Web MIDI needs a secure context):

```
./build.sh --release 0.2.12-beta                     # the site wants a release build (identity FM-1_9XY)
python3 tools/make_pages.py build/x0x-0.2.12-beta.fwsc 0.2.12-beta build/pages
cd build/pages && python3 -m http.server 8000
# open http://localhost:8000/install/
```

Installing firmware is at your own risk. If the FM-1 no longer starts but reaches the chip's
update mode (4C4A:8057 on USB), `tools/fm1_rescue.sh` puts stock back from a Mac (V15 or V16, whichever bootloader the FM-1 has) (docs/CAMEL-XOX_USER_GUIDE.md,
Recovery); otherwise recovery needs [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).

## Publishing the CAMEL GROOVE site

The landing page generator links the Source card to this repository,
<https://github.com/JiannisCamel/camel-groove>, by default. Set `CAMEL_XOX_REPO_URL` to a
different HTTPS GitHub URL before running `tools/make_pages.py` to override it; only
`https://github.com/OWNER/REPOSITORY` is accepted. This prevents the CAMEL GROOVE site from
linking to the upstream X0X repository by mistake.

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

### Manuals and PDF downloads

The beta manuals (`manual/en/`, `manual/el/`) and the current guide (`manual/current/`)
are generated by `tools/make_pages.py` from `docs/CAMEL-XOX_ENGLISH_BETA_MANUAL.md`,
`docs/CAMEL-XOX_GREEK_BETA_MANUAL.md` and `docs/CAMEL-XOX_USER_GUIDE.md` through
`tools/manual_html.py`; the generated HTML pages are build output and are not committed
to this repository. The contents list is linked to the numbered sections; the generator
recognises both the English `Contents` and the Greek `Περιεχόμενα` headings. Each beta
manual page also carries a "Download PDF" link (added by `tools/manual_html.py --pdf`).

The PDFs themselves are generated artifacts, not repository files: export them from the
generated manual pages (headless Chromium, CDP `Page.printToPDF`, A4, no backgrounds and
no header/footer) and place them next to the pages as
`manual/en/CAMEL-GROOVE_English_Beta_User_Guide.pdf` and
`manual/el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf` before deploying. They are binary, so
they cannot be published through the GitHub connector; keep them out of the repository
and regenerate them whenever the manuals change.

The historical X0X manual (`docs/MANUAL.md`) is kept as a Markdown source, but its rendered
HTML (`docs/manual.html`) is not committed: it described the old 909/808/303A/303B layout,
not the current instrument, and no page links to it. Render it on demand with
`python3 tools/manual_html.py docs/MANUAL.md` (the generator's default output); the file is
git-ignored so a local render is never committed by accident.

## Publishing a release

There is no GitHub Actions release workflow in this repository: the old
`.github/workflows/release.yml` (an X0X-era workflow that called an external builder) is
deliberately not published. Releases are built and checked locally, then published by hand:

```sh
./build.sh --release X.Y-beta               # build/x0x-X.Y-beta.fwsc
tools/camelxox_release_check.sh X.Y-beta    # target build, DSP budget, installer protocol, emulator tests
tests/run_tests.sh                          # host tests
```

Verify the package before publishing anything: compare its SHA-256 with the one recorded
in the release notes, and check the installer reports the expected identity
(`FM-1_9XXYYZZ`). An existing public release is never rebuilt; use a new version.

The publication bundle is prepared locally for the existing Netlify project:

```sh
tools/publish_pages.sh VERSION                 # writes build/pages/
# Review build/pages/ before creating a draft deploy:
netlify deploy --dir=build/pages
```

`tools/publish_pages.sh` builds the matching Emscripten browser emulator and assembles the
landing page, Web MIDI installer, current guide, break uploader, backup page, third-party
license notices and exact firmware package. It does **not** push to GitHub Pages, change a Git remote, or deploy to Netlify. The
`netlify deploy` command without `--prod` creates a draft deploy/preview; do not use `--prod`
until the preview has been reviewed and explicitly approved. Keep the existing `camel-x0x`
production deployment untouched during preparation.
