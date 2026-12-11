// SPDX-License-Identifier: GPL-3.0-only
// The web mirror viewer (web/mirror/index.html, between its PARSER markers) fed a stream
// encoded exactly as the firmware encodes it: mirror.c records (0xA7 reset, 0xA6 palette,
// 0xA5 rect + RLE) cut into <=112-byte DATA chunks, each chunk pack7'd on its own with
// mirror.c's mir_pack7 — the 8-to-7 LSB-first bitstream of ota.c, NOT header-group pack7.
// (0.2.10 shipped a header-group decoder here: every real DATA chunk failed, the canvas
// stayed black while HELLO worked. This test is that regression.)
//   node tests/host/mirror_viewer_test.mjs
import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const html = fs.readFileSync(path.join(root, "web/mirror/index.html"), "utf8");
const m = /\/\* PARSER START \*\/([\s\S]*?)\/\* PARSER END \*\//.exec(html);
if (!m) { console.log("FAIL no PARSER markers in web/mirror/index.html"); process.exit(1); }
const MirrorParser = new Function(`"use strict";\n${m[1]}\nreturn MirrorParser;`)();

let fails = 0;
const check = (ok, msg) => { console.log(`${ok ? "ok  " : "FAIL"} ${msg}`); if (!ok) fails++; };

// mirror.c mir_pack7, byte for byte: 8-to-7 bitstream, LSB first
function fwPack7(bytes) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of bytes) {
    acc |= b << nb; nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return out;
}

// A screen like a real one: black ground, cyan/amber/white content, >128 palette
// indices in play (index and RGB565 bytes above 127 must survive pack7), literal
// runs and repeat runs, rects split across chunk boundaries.
function buildStream() {
  const pal = [0x0000, 0x07FF, 0xFD20, 0xFFFF];
  for (let i = 4; i < 200; i++) pal.push((i * 257) & 0xFFFF);
  const s = [0xA7];
  pal.forEach((c, idx) => s.push(0xA6, idx, c & 0xFF, c >> 8));
  const rect = (x, y, w, h, px) => {  // px: w*h palette indices, RLE as mirror.c
    s.push(0xA5, x, y, w - 1, h - 1);
    let i = 0;
    while (i < px.length) {
      let run = 1;
      while (i + run < px.length && px[i + run] === px[i] && run < 128) run++;
      if (run >= 3) { s.push(127 + run, px[i]); i += run; continue; }
      const lit = [];
      while (i < px.length && lit.length < 128) {
        let r = 1;
        while (i + r < px.length && px[i + r] === px[i] && r < 128) r++;
        if (r >= 3) break;
        if (lit.length + r > 128) break;
        for (let k = 0; k < r; k++) lit.push(px[i]);
        i += r;
      }
      s.push(lit.length - 1, ...lit);
    }
  };
  const screen = new Uint16Array(240 * 240);
  const fill = (x, y, w, h, idx) => {
    const px = [];
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) {
      px.push(idx); screen[(y + j) * 240 + x + i] = pal[idx];
    }
    rect(x, y, w, h, px);
  };
  fill(0, 0, 240, 20, 1);          // header band
  fill(0, 20, 240, 138, 0);        // main ground
  fill(8, 28, 100, 60, 2);         // amber block
  fill(0, 158, 240, 82, 0);        // knobs ground
  // literal-heavy strip: every pixel a different high index
  const px = [];
  for (let j = 0; j < 4; j++) for (let i = 0; i < 240; i++) {
    const idx = 4 + ((i + j * 37) % 196);
    px.push(idx); screen[(100 + j) * 240 + i] = pal[idx];
  }
  rect(0, 100, 240, 4, px);
  fill(200, 200, 40, 40, 3);       // white block, bottom right
  return { stream: s, screen };
}

const { stream, screen } = buildStream();
let resyncs = 0;
const p = new MirrorParser(() => resyncs++);
// chunk as mir_tick does: <=112 stream bytes, extended to swallow a run of
// data 0xA7 whole rather than let the next chunk start with one (only a
// restart starts with 0xA7; palette entry 167 is A6 A7 A7 A7)
function chunksOf(stream) {
  const out = [];
  for (let off = 0; off < stream.length;) {
    let n = Math.min(112, stream.length - off);
    while (off + n < stream.length && n < 112 + 48 && stream[off + n] === 0xA7) n++;
    out.push(stream.slice(off, off + n));
    off += n;
  }
  return out;
}
const wire = chunksOf(stream);
let seq = 0, accepted = 0, chunks = 0;
for (const chunk of wire) {
  chunks++;
  if (p.feedData(seq & 127, fwPack7(chunk))) accepted++;
  seq++;
}
check(accepted === chunks, `all ${chunks} firmware-encoded chunks accepted (${accepted})`);
check(!p.desynced && resyncs === 0, "no desync / resync on a clean stream");
let wrong = 0, nonblack = 0;
for (let k = 0; k < screen.length; k++) {
  if (p.palette[p.fb[k]] !== screen[k]) wrong++;
  if (screen[k] !== 0) nonblack++;
}
check(wrong === 0, `decoded screen is the screen, pixel for pixel (${wrong} wrong)`);
check(nonblack > 10000, `screen is not black (${nonblack} non-black pixels)`);

// a lost chunk desyncs, and the RESYNC restart stream (0xA7 first) recovers it
const p2 = new MirrorParser(() => {});
let s2 = 0;
for (const chunk of wire) { if (s2 !== 3) p2.feedData(s2 & 127, fwPack7(chunk)); s2++; }
check(p2.desynced, "seq gap desyncs");
let s3 = 40;
for (const chunk of wire) p2.feedData(s3++ & 127, fwPack7(chunk));
let wrong2 = 0;
for (let k = 0; k < screen.length; k++) if (p2.palette[p2.fb[k]] !== screen[k]) wrong2++;
check(!p2.desynced && wrong2 === 0, `resync stream recovers the whole screen (${wrong2} wrong)`);

console.log(fails ? `${fails} FAIL` : "mirror viewer ok");
process.exit(fails ? 1 : 0);
