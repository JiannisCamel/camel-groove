// SPDX-License-Identifier: GPL-3.0-only
// Browser emulator <-> FM-1 .x0b bridge: format-compatible with tools/x0x_backup.py.
import fs from "node:fs";
import { encodeProjectBackup, decodeProjectBackup, PROJECT_OBJECT_IDS } from "../../web/emu/project-transfer.js";
let fails = 0;
function check(ok, label) { console.log(`${ok ? "ok  " : "FAIL"} ${label}`); if (!ok) fails++; }
const store = {};
for (const id of PROJECT_OBJECT_IDS) store[id] = Uint8Array.from({ length: id + 3 }, (_, i) => (i * 17 + id) & 255);
const image = encodeProjectBackup(store);
const decoded = decodeProjectBackup(image);
check(decoded.flags === 0, "flags default to zero");
check(PROJECT_OBJECT_IDS.every((id) => Buffer.from(decoded.store[id]).equals(Buffer.from(store[id]))), "all six project objects round-trip");
check(Buffer.from(encodeProjectBackup(decoded.store, decoded.flags)).equals(Buffer.from(image)), "encode/decode is byte-for-byte stable");
const empty = decodeProjectBackup(encodeProjectBackup({}));
check(Object.keys(empty.store).length === 0, "absent objects remain absent");
for (const [label, mutate] of [
  ["payload CRC", (b) => { b[25] ^= 1; }],
  ["tail CRC", (b) => { b[b.length - 1] ^= 1; }],
  ["header CRC", (b) => { b[12] ^= 1; }],
]) {
  const bad = image.slice(); mutate(bad);
  let refused = false; try { decodeProjectBackup(bad); } catch { refused = true; }
  check(refused, `${label} damage is refused`);
}
if (process.argv[2]) {
  const official = new Uint8Array(fs.readFileSync(process.argv[2]));
  const round = decodeProjectBackup(official);
  check(Buffer.from(encodeProjectBackup(round.store, round.flags)).equals(Buffer.from(official)),
        "matches the firmware-generated .x0b fixture byte for byte");
}
process.exit(fails ? 1 : 0);
