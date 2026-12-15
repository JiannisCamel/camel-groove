// SPDX-License-Identifier: GPL-3.0-only
// The web mirror viewer (web/mirror/index.html, between its PARSER markers) fed a stream
// encoded exactly as the firmware encodes it: mirror.c records (0xA7 reset, 0xA6 palette,
// 0xA5 rect + RLE) cut into <=112-byte DATA chunks, each chunk pack7'd on its own with
// mirror.c's mir_pack7 — the 8-to-7 LSB-first bitstream of ota.c, NOT header-group pack7.
// (0.2.10 shipped a header-group decoder here: every real DATA chunk failed, the canvas
// stayed black while HELLO worked. This test is that regression.)
// Also: the visible max gap is a 5 s window (0.2.46), driven from the page's own code;
// a first-set palette entry does not dirty the whole picture (0.2.47); and the 0.2.48
// 0xA8 rect (lit4-MTF / rep / row-copy / lit8 tokens, MTF reset at 0xA7, HELLO ver=2),
// encoded here token by token exactly as mirror.c defines them.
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

// 0.2.46: the visible max gap is the worst gap of the last 5 s, not
// all-time (one early hiccup used to mask whether PLAY is smooth now).
// Extract the real noteGap/pruneGapWindow from the page and drive them.
const gm = /var gapWindow = \[\];[\s\S]*?\n}\nfunction noteGap[\s\S]*?\n}/.exec(html);
check(!!gm, "gap-window code present in web/mirror/index.html");
check(html.includes('max gap (5s)'), "stats line labels the 5 s max gap");
if (gm) {
  const mirrorStats = { maxGap5sMs: 0 };
  const { noteGap, pruneGapWindow } = new Function(
    "mirrorStats", `"use strict";\n${gm[0]}\nreturn { noteGap, pruneGapWindow };`)(mirrorStats);
  noteGap(1000, 900);                       // an early hiccup
  noteGap(2000, 40);
  check(mirrorStats.maxGap5sMs === 900, `recent max gap sees the hiccup (${mirrorStats.maxGap5sMs})`);
  noteGap(6500, 30);                        // hiccup now over 5 s old
  check(mirrorStats.maxGap5sMs === 40, `max gap (5s) forgets the old hiccup (${mirrorStats.maxGap5sMs})`);
  pruneGapWindow(13000);                    // a stall: no new chunks at all
  check(mirrorStats.maxGap5sMs === 0, `max gap (5s) decays in a stall (${mirrorStats.maxGap5sMs})`);
}

// 0.2.47: a first-set palette entry does not dirty the whole picture
// (a page change adds many colours; full redraws made it unstable),
// a changed entry does.
{
  const p3 = new MirrorParser(() => {});
  let s4 = 0;
  const feed = (bytes) => p3.feedData(s4++ & 127, fwPack7(bytes));
  feed([0xA7]);
  p3.clearDirty();
  feed([0xA6, 5, 0xFF, 0x07]);              // first set, index 5
  check(!p3.dirty, "first-set palette entry leaves the picture clean");
  feed([0xA6, 5, 0x00, 0xF8]);              // changed entry
  check(p3.dirty && p3.dirtyX1 === 239 && p3.dirtyY1 === 239,
        "changed palette entry dirties the whole picture");
  p3.clearDirty();
  feed([0xA6, 5, 0x00, 0xF8]);              // same value again
  check(!p3.dirty, "unchanged palette entry leaves the picture clean");
}

// 0.2.49: the page announces HELLO ver=3 (it understands 0xA9; a
// 0.2.48 page sends ver=2 and gets 0xA8, an old page ver=1 / 0xA5).
check(html.includes("sendCmd(1, [3,"), "viewer sends HELLO ver=3");

// 0.2.48 0xA8 stream, hand-encoded per mirror.c: every token type, a
// copy crossing a row boundary, lit4 after lit8 brought new indices
// into the MTF table, an odd-length lit4 (pad nibble), and a second
// 0xA7 proving the MTF table resets with the palette (the same lit4
// nibbles must decode to the reset table's indices, not the moved ones).
{
  const pal = [0x0000, 0x07FF, 0xFD20, 0xFFFF, 0xF800, 0x07E0];
  for (let i = 6; i < 64; i++) pal.push((i * 1029) & 0xFFFF);
  const mtf = Array.from({ length: 16 }, (_, i) => i);
  const touch = (idx) => {
    const pos = mtf.indexOf(idx);
    if (pos === 0) return;
    mtf.splice(pos < 0 ? 15 : pos, 1);
    mtf.unshift(idx);
  };
  const stream = [0xA7];
  pal.forEach((c, idx) => stream.push(0xA6, idx, c & 0xFF, c >> 8));
  const screen = new Uint16Array(240 * 240);
  // rect 10,20 8x4: rows of indices; row0 lit8 (new indices 40..47 enter
  // the table), row1 lit4 of the same indices (now in the table), row2
  // copy of row1, row3 rep + lit4 odd length. Then a copy token that
  // crosses the row boundary inside a second rect.
  const rows = [
    [40, 41, 42, 43, 44, 45, 46, 47],
    [40, 41, 42, 43, 44, 45, 46, 47],
    [40, 41, 42, 43, 44, 45, 46, 47],
    [3, 3, 3, 3, 3, 1, 2, 1],
  ];
  rows.forEach((row, j) => row.forEach((idx, i) => { screen[(20 + j) * 240 + 10 + i] = pal[idx]; }));
  stream.push(0xA8, 10, 20, 7, 3);
  stream.push((3 << 6) | 7, ...rows[0]);            // lit8 x8
  rows[0].forEach(touch);
  const nib = [];
  for (const idx of rows[1]) { nib.push(mtf.indexOf(idx)); touch(idx); }
  stream.push((0 << 6) | 7);                        // lit4 x8
  for (let k = 0; k < 8; k += 2) stream.push((nib[k] << 4) | nib[k + 1]);
  stream.push((2 << 6) | 7);                        // copy x8 (row above), no MTF update
  stream.push((1 << 6) | 4, 3);                     // rep x5 of index 3
  touch(3);
  const nib2 = [];
  for (const idx of [1, 2, 1]) { nib2.push(mtf.indexOf(idx)); touch(idx); }
  stream.push((0 << 6) | 2, (nib2[0] << 4) | nib2[1], nib2[2] << 4);  // lit4 x3, pad nibble
  // second rect 10,24 8x2: lit8 row, then copy of 12 crossing into row 2
  const r2 = [50, 51, 52, 53, 54, 55, 56, 57];
  r2.forEach((idx, i) => { screen[24 * 240 + 10 + i] = pal[idx]; });
  for (let i = 0; i < 8; i++) screen[25 * 240 + 10 + i] = pal[r2[i]];
  stream.push(0xA8, 10, 24, 7, 1);
  stream.push((3 << 6) | 7, ...r2);
  r2.forEach(touch);
  stream.push((2 << 6) | 7);                        // copy x8 = the row above
  const p8 = new MirrorParser(() => {});
  let seq8 = 0, ok8 = 0;
  for (const chunk of chunksOf(stream)) if (p8.feedData(seq8++ & 127, fwPack7(chunk))) ok8++;
  check(!p8.desynced, "0xA8 stream accepted, no desync");
  let wrong8 = 0;
  for (let k = 0; k < screen.length; k++) if (p8.palette[p8.fb[k]] !== screen[k]) wrong8++;
  check(wrong8 === 0, `0xA8 decoded screen is the screen (${wrong8} wrong)`);
  // MTF reset at 0xA7: after the stream above the table has moved; a
  // fresh 0xA7 + palette + lit4 of nibbles 0,1,2 must give indices
  // 0, then 0 again (1 moved behind 0? no: touch(0) no-op, nibble 1 ->
  // index 1, touch -> [1,0,2..], nibble 2 -> index 2), proving reset.
  const s9 = [0xA7, 0xA6, 0, 0x00, 0x00, 0xA6, 1, 0xFF, 0x07, 0xA6, 2, 0x20, 0xFD,
              0xA8, 0, 0, 2, 0, (0 << 6) | 2, (0 << 4) | 1, 2 << 4];
  p8.feedData(seq8++ & 127, fwPack7(s9));
  check(!p8.desynced && p8.fb[0] === 0 && p8.fb[1] === 1 && p8.fb[2] === 2,
        `MTF resets at 0xA7 (fb ${p8.fb[0]},${p8.fb[1]},${p8.fb[2]})`);
  // a copy with no row above in the rect is a stream error -> desync
  const p9 = new MirrorParser(() => {});
  p9.feedData(0, fwPack7([0xA7, 0xA6, 0, 0, 0, 0xA8, 0, 0, 3, 0, (2 << 6) | 3]));
  check(p9.desynced, "0xA8 copy in the first row desyncs");
}

// 0.2.49 0xA9 stream, hand-encoded per mirror.c: lit8, lz back into
// the same rect (including an overlapping copy), rep, copy, lit4.
{
  const pal = [0x0000, 0x07FF, 0xFD20, 0xFFFF, 0xF800, 0x07E0, 0x001F, 0xFFE0];
  const stream = [0xA7];
  pal.forEach((c, idx) => stream.push(0xA6, idx, c & 0xFF, c >> 8));
  const screen = new Uint16Array(240 * 240);
  const row = [1, 2, 3, 4, 5, 6, 7, 0];
  // rect 10,20 16x2: row0 = row+row via lit8 x8 + lz dist 8 len 8;
  // row1 = copy x16 (row above). Then rect 10,22 8x1: lit8 [1,2],
  // lz dist 2 len 6 (overlap: 1,2,1,2,1,2).
  for (let j = 0; j < 2; j++)
    for (let i = 0; i < 16; i++) screen[(20 + j) * 240 + 10 + i] = pal[row[i % 8]];
  stream.push(0xA9, 10, 20, 15, 1);
  stream.push((3 << 5) | 7, ...row);                 // lit8 x8
  stream.push((4 << 5) | 7, 7, 0);                   // lz len 8, dist 8
  stream.push((2 << 5) | 15);                        // copy x16
  for (let i = 0; i < 8; i++) screen[22 * 240 + 10 + i] = pal[i % 2 ? 2 : 1];
  stream.push(0xA9, 10, 22, 7, 0);
  stream.push((3 << 5) | 1, 1, 2);                   // lit8 x2
  stream.push((4 << 5) | 5, 1, 0);                   // lz len 6, dist 2 (overlap)
  const pa = new MirrorParser(() => {});
  let seqa = 0;
  for (const chunk of chunksOf(stream)) pa.feedData(seqa++ & 127, fwPack7(chunk));
  check(!pa.desynced, "0xA9 stream accepted, no desync");
  let wronga = 0;
  for (let k = 0; k < screen.length; k++) if (pa.palette[pa.fb[k]] !== screen[k]) wronga++;
  check(wronga === 0, `0xA9 decoded screen is the screen (${wronga} wrong)`);
  const pb = new MirrorParser(() => {});
  pb.feedData(0, fwPack7([0xA7, 0xA6, 0, 0, 0, 0xA9, 0, 0, 3, 0, (4 << 5) | 3, 0, 0]));
  check(pb.desynced, "0xA9 lz before rect start desyncs");
}

// 0.2.50 presentation hold: PAGE holds the old page whole until cmd 19
// LANDED (whole new page arrived), 120 ms quiet, or 2.5 s max -- a page
// needs 0.7-1.4 s at the real drain, so the 0.2.49 180 ms cap presented
// it in strips over the old page. Small updates present immediately.
{
  const Hold = MirrorParser.PresentationHold;
  check(!!Hold, "presentation hold present in the parser block");
  check(html.includes("cmd === 18"), "page handles the PAGE cmd 18");
  check(html.includes("cmd === 19"), "page handles the LANDED cmd 19");
  const h = new Hold();
  check(h.shouldPresent(1000), "no signal: small updates present immediately");
  h.onPageChange(1000);
  for (let t = 1010; t < 2000; t += 10) h.onChunk(t);
  check(!h.shouldPresent(2000), "holding old page whole while new page lands (1 s)");
  h.onLanded();
  check(h.shouldPresent(2001), "LANDED presents the whole new page");
  const h2 = new Hold();
  h2.onPageChange(0);
  h2.onChunk(500);
  check(!h2.shouldPresent(619), "quiet 120 ms not yet reached");
  check(h2.shouldPresent(620), "presents after 120 ms quiet (fallback)");
  const h3 = new Hold();
  h3.onPageChange(0);
  for (let t = 25; t < 2500; t += 25) h3.onChunk(t);
  check(!h3.shouldPresent(2499), "holding under a steady stream");
  check(h3.shouldPresent(2500), "max hold 2.5 s presents anyway");
}

console.log(fails ? `${fails} FAIL` : "mirror viewer ok");
process.exit(fails ? 1 : 0);
