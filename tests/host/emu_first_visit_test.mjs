// SPDX-License-Identifier: GPL-3.0-only
// Demo seeding: fresh browsers and byte-identical known factory/old-demo
// stores get the current demo; edited/own/empty/corrupt stores are kept;
// ?demo=current only asks (confirm) instead of silently replacing.
import fs from "node:fs";
import crypto from "node:crypto";
const html = fs.readFileSync(new URL("../../web/emu/index.html", import.meta.url), "utf8");
let failures = 0;
const ok = (cond, label) => { console.log(`${cond ? "ok  " : "FAIL"} ${label}`); if (!cond) failures++; };

// Extract the decision block and run it with mocked browser globals.
const block = /const DEMO_VERSION[\s\S]*?\n}\n(?=const DEMO_STORE_B64|\/\/ One specific)/.exec(html)
  || /const DEMO_VERSION[\s\S]*?async function demoSeedDecision\(\) \{[\s\S]*?\n\}/.exec(html);
if (!block) { console.log("FAIL demoSeedDecision block missing"); process.exit(1); }
// demoSeedDecision/guidedProjectIsPersonal parse via the corrupt-storage guard
const guard = /\/\/ --- corrupt-storage guard: begin[^\n]*\n([\s\S]*?)\/\/ --- corrupt-storage guard: end/.exec(html);
if (!guard) { console.log("FAIL corrupt-storage guard block missing"); process.exit(1); }
const ids = [0, 1, 2, 3, 5, 6];
const canonHash = (raw) => crypto.createHash("sha256")
  .update(ids.map((id) => id + ":" + (raw[id] || "")).join("|")).digest("hex");
const getConst = (n) => JSON.parse(new RegExp("const " + n + " = (\\{.*?\\});", "s").exec(html)[1]);

async function decide(rawText, search = "") {
  const store = new Map();
  if (rawText !== null) store.set("x0x-emu-store", rawText);
  const localStorage = {
    getItem: (k) => (store.has(k) ? store.get(k) : null),
    setItem: (k, v) => store.set(k, String(v)),
  };
  const fn = new Function("localStorage", "STORE_KEY", "PROJECT_OBJECT_IDS", "location",
    `${guard[1]}\n${block[0]}\nreturn demoSeedDecision;`);
  return fn(localStorage, "x0x-emu-store", ids, { search, hostname: "camel-groove.netlify.app" })();
}

ok(await decide(null) === "seed", "fresh browser gets demo");
ok(await decide("{}") === "keep", "existing empty store is preserved");
ok(await decide("not-json") === "keep", "unreadable existing store is preserved");
ok(await decide(JSON.stringify(getConst("DEMO_STORE_B64"))) === "keep", "current demo already saved: kept");
ok(await decide(JSON.stringify(getConst("DEMO_PREV_B64"))) === "seed", "untouched old demo pick 1 upgraded");
ok(await decide(JSON.stringify(getConst("DEMO_PREV2_B64"))) === "seed", "untouched old demo pick 2/3 upgraded");
const edited = getConst("DEMO_STORE_B64"); edited["1"] = edited["1"].slice(0, -4) + "AAAA";
ok(await decide(JSON.stringify(edited)) === "keep", "edited demo (own work) is preserved");
ok(await decide(JSON.stringify({ 0: "AQID", 1: "BAUG" })) === "keep", "own saved project is preserved");
ok(await decide(JSON.stringify({ 0: "AQID" }), "?demo=current") === "confirm",
   "?demo=current asks before replacing own project");
ok(await decide(JSON.stringify(getConst("DEMO_STORE_B64")), "?demo=current") === "keep",
   "?demo=current with current demo already saved: no prompt");
ok(canonHash(getConst("DEMO_STORE_B64")) ===
   /DEMO_CURRENT_HASH = "([0-9a-f]{64})"/.exec(html)[1], "current demo hash matches embedded track");
ok(/demoDecision === "confirm"[\s\S]*?confirm\(/.test(html), "confirm gate present in switchOn");
ok(/needsDemo \? demoStore\(\) : loadStore\(\)/.test(html), "demo seeds fixed track, else saved store");

// Guided Play (ChatGPT audit 0.2.57): never silently clear a personal
// pattern. Untouched demo/factory may proceed; own/edited/corrupt asks.
const gBlock = /let guidedMadeTrack[\s\S]*?async function guidedProjectIsPersonal\(\) \{[\s\S]*?\n\}/.exec(html);
ok(!!gBlock, "guided personal-project check present");
async function guidedPersonal(rawText, madeTrack = false) {
  const store = new Map();
  if (rawText !== null) store.set("x0x-emu-store", rawText);
  const localStorage = { getItem: (k) => (store.has(k) ? store.get(k) : null),
                         setItem: (k, v) => store.set(k, String(v)) };
  const fn = new Function("localStorage", "STORE_KEY", "PROJECT_OBJECT_IDS", "location",
    `${guard[1]}\n${block[0]}\n${gBlock[0].replace("let guidedMadeTrack = false;", `let guidedMadeTrack = ${madeTrack};`)}\nreturn guidedProjectIsPersonal;`);
  return fn(localStorage, "x0x-emu-store", ids, { search: "", hostname: "camel-groove.netlify.app" })();
}
ok(await guidedPersonal(null) === false, "guided: fresh browser proceeds");
ok(await guidedPersonal(JSON.stringify(getConst("DEMO_STORE_B64"))) === false,
   "guided: untouched demo proceeds");
ok(await guidedPersonal(JSON.stringify(getConst("DEMO_PREV_B64"))) === false,
   "guided: untouched old demo proceeds");
const edited2 = getConst("DEMO_STORE_B64"); edited2["1"] = edited2["1"].slice(0, -4) + "AAAA";
ok(await guidedPersonal(JSON.stringify(edited2)) === true, "guided: edited demo asks first");
ok(await guidedPersonal(JSON.stringify({ 0: "AQID", 1: "BAUG" })) === true,
   "guided: own project asks first");
ok(await guidedPersonal("not-json") === true, "guided: unreadable store asks first");
ok(await guidedPersonal(JSON.stringify({ 0: "AQID" }), true) === false,
   "guided: track it just made may be replaced without asking");
// Play-after-refresh fix (2026-12-22): the confirm moved BEFORE the genre
// tap (Cancel touches nothing; same-genre generation, where the firmware
// asks nothing, is covered too), and the firmware CLEARS question is then
// answered SEL with no second dialog. Detail: emu_play_refresh_test.mjs.
ok(/personal && !confirm\([\s\S]*?await tapKey\(WHITE_K\[whiteIndex\]\)/.test(html),
   "guided: confirm gate before generating");
ok(/personal && !confirm\([\s\S]*?Kept your pattern — nothing was replaced/.test(html),
   "guided: cancel keeps the pattern, nothing touched");
// Reader/guided/record fixes (audit 2026-12-16): visible why, voice pref
// fallback, guided state check, double-press guards, Safari fullscreen,
// visible save failure.
ok(/id="reader-why"/.test(html) && /\$\("reader-why"\)\.textContent = why/.test(html),
   "reader: disabled Read/Say explain themselves visibly, not only in title");
ok(/Nobody is chosen, so nothing is read out/.test(html),
   "reader: Nobody choice explained visibly");
ok(/prefs\.rmode === "voice"[\s\S]*?prefs\.rmode = "sr"/.test(html)
   && !/import\("\.\/reader\/tts\.js"\)/.test(html),
   "reader: old voice pref falls back to own screen reader, no tts load");
ok(/readerProbe = true/.test(html) && /onJamPage\(screen\)/.test(html)
   && /could not confirm a track is playing/.test(html),
   "guided: checks JAM page and playing state before saying playing");
ok(/switchOnPromise/.test(html) && /node = null; audioCtx = null/.test(html),
   "switch on: double-press guard and failure resets node/audioCtx");
ok(/recStarting/.test(html), "record: double-press guard while starting");
ok(/webkitFullscreenElement/.test(html) && /webkitfullscreenchange/.test(html)
   && /webkitExitFullscreen/.test(html),
   "fullscreen: Safari webkit element/event/exit handled");
ok(/saveStoreFailed/.test(html) && /could not be saved in this browser/.test(html),
   "saveStore: failure is visible, not silent");
process.exit(failures ? 1 : 0);
