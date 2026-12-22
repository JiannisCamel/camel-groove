// SPDX-License-Identifier: GPL-3.0-only
// Play after refresh (Jiannis, 2026-12-22): opening the draft link, Play
// worked; after a refresh it did not. Root causes covered here:
//  1. firstVisitDemo's SAVE re-serializes the demo, so the stored bytes
//     hash differently from the embedded demo and the untouched demo was
//     classified as a personal project. Same-session guided Play hid it
//     (guidedMadeTrack, page memory); a refresh lost that, so Play of
//     another genre stopped at the replace-confirm and looked dead.
//  2. AudioContext was created after awaits and resume() was never
//     re-attempted once a node existed, so a suspended/interrupted
//     context left the worklet frozen and probeScreen timed out.
//  3. probeScreen returned the stale previous screen as if fresh, and
//     heard() only captured the screen text after the words file loaded.
// Logic is extracted from web/emu/index.html and run with mocked browser
// globals in "refresh" state (fresh page memory, old localStorage). When
// a built x0x.wasm is available (EMU_WASM, or the draft site-staging
// beside this tree) the saved-demo hash and the refresh genre flow are
// also checked against the real firmware.
import fs from "node:fs";
import crypto from "node:crypto";
const html = fs.readFileSync(new URL("../../web/emu/index.html", import.meta.url), "utf8");
let failures = 0;
const ok = (cond, label) => { console.log(`${cond ? "ok  " : "FAIL"} ${label}`); if (!cond) failures++; };

const guard = /\/\/ --- corrupt-storage guard: begin[^\n]*\n([\s\S]*?)\/\/ --- corrupt-storage guard: end/.exec(html);
const demoBlock = /const DEMO_VERSION[\s\S]*?async function demoSeedDecision\(\) \{[\s\S]*?\n\}/.exec(html);
const guidedBlock = /let guidedMadeTrack[\s\S]*?async function rememberGuidedTrack\(\) \{[\s\S]*?\n\}/.exec(html);
ok(!!guard && !!demoBlock && !!guidedBlock, "extractable guard/demo/guided blocks present");
const ids = [0, 1, 2, 3, 5, 6];
const canonHash = (raw) => crypto.createHash("sha256")
  .update(ids.map((id) => id + ":" + (raw[id] || "")).join("|")).digest("hex");
const getConst = (n) => JSON.parse(new RegExp("const " + n + " = (\\{.*?\\});", "s").exec(html)[1]);

// A "refresh": brand-new page memory (guidedMadeTrack=false), same storage.
function refreshedPage(store) {
  const localStorage = {
    getItem: (k) => (store.has(k) ? store.get(k) : null),
    setItem: (k, v) => store.set(k, String(v)),
    removeItem: (k) => store.delete(k),
  };
  const fn = new Function("localStorage", "STORE_KEY", "PROJECT_OBJECT_IDS", "location",
    `${guard[1]}\n${demoBlock[0]}\n${guidedBlock[0]}\nreturn { guidedProjectIsPersonal, rememberGuidedTrack };`);
  return fn(localStorage, "x0x-emu-store", ids, { search: "", hostname: "draft--camel-groove.netlify.app" });
}
const storeWith = (rawText, extra = {}) => new Map([["x0x-emu-store", rawText], ...Object.entries(extra)]);

// --- personal-project classification after refresh
ok(await refreshedPage(storeWith(JSON.stringify(getConst("DEMO_STORE_B64")))).guidedProjectIsPersonal() === false,
   "refresh: embedded demo proceeds without confirm");
const own = JSON.stringify({ 0: "AQID", 1: "BAUG" });
ok(await refreshedPage(storeWith(own)).guidedProjectIsPersonal() === true,
   "refresh: own saved project still asks first (never silently replaced)");
ok(await refreshedPage(storeWith(own, { "camel-guided-store-hash": canonHash(JSON.parse(own)) }))
     .guidedProjectIsPersonal() === false,
   "refresh: store unchanged since guided Play made its track proceeds");
ok(await refreshedPage(storeWith(own, { "camel-guided-store-hash": "0".repeat(64) }))
     .guidedProjectIsPersonal() === true,
   "refresh: own SAVE after guided Play (hash changed) asks again");
{ // rememberGuidedTrack persists the hash a refresh later checks
  const store = storeWith(own);
  await refreshedPage(store).rememberGuidedTrack();
  ok(store.get("camel-guided-store-hash") === canonHash(JSON.parse(own)),
     "rememberGuidedTrack stores the current store hash");
  ok(await refreshedPage(store).guidedProjectIsPersonal() === false,
     "refresh after rememberGuidedTrack proceeds");
}

// --- audio: created/resumed synchronously in the press; resume retried
const audioBlock = /function ensureAudioContext\(\) \{[\s\S]*?\n\}\n(?=\/\/ One start at a time)/.exec(html);
const switchBlock = /let switchOnPromise = null;\nfunction switchOn\(\) \{[\s\S]*?\n\}/.exec(html);
ok(!!audioBlock && !!switchBlock, "ensureAudioContext/resumeAudio/switchOn present");
function audioPage({ nodeExists, resumeBehaviour }) {
  const events = [];
  class FakeAudioContext {
    constructor() { this.state = "suspended"; this.sampleRate = 44100; events.push("created"); }
    resume() {
      events.push("resume");
      if (resumeBehaviour === "hang") return new Promise(() => {});
      if (resumeBehaviour === "reject") return Promise.reject(new Error("not allowed"));
      this.state = "running"; return Promise.resolve();
    }
  }
  const fn = new Function("AudioContext", "switchOnOnce",
    `let node = ${nodeExists ? "{}" : "null"}, audioCtx = null;\n${audioBlock[0]}\n${switchBlock[0]}\n` +
    `return { switchOn, state: () => audioCtx && audioCtx.state };`);
  return { ...fn(FakeAudioContext, async () => { events.push("switchOnOnce"); }), events };
}
{
  const p = audioPage({ nodeExists: false, resumeBehaviour: "run" });
  const pending = p.switchOn();
  ok(p.events.join(",") === "created,resume,switchOnOnce",
     "switchOn creates + resumes the context synchronously, before any await");
  await pending;
}
{
  const p = audioPage({ nodeExists: true, resumeBehaviour: "run" });
  // node exists but context was suspended after switch-on: press retries
  const pending = p.switchOn();
  ok(p.events.includes("resume"), "switchOn with existing node re-attempts resume in the press");
  ok(await pending === true && p.state() === "running", "resumed context reports running");
}
{
  const p = audioPage({ nodeExists: true, resumeBehaviour: "hang" });
  const t0 = Date.now();
  const result = await p.switchOn();
  ok(result === false && Date.now() - t0 < 3000,
     "a resume() that never settles times out instead of wedging Play");
}
{
  const p = audioPage({ nodeExists: true, resumeBehaviour: "reject" });
  ok(await p.switchOn() === false, "a rejected resume() is reported, not thrown into Play");
}

// --- probeScreen: fresh answer only, never the stale screen
const probeBlock = /async function probeScreen\(\) \{[\s\S]*?\n\}/.exec(html);
ok(!!probeBlock, "probeScreen present");
async function probe(answer) {
  const fn = new Function("answer",
    `let node = {}, lastScreen = "HOME. JAM: stale";
     const R_HELLO = 1, R_WHERE = 3;
     const sendReader = (...b) => { if (answer && b[0] === R_WHERE) setTimeout(() => { lastScreen = answer; }, 30); };
     ${probeBlock[0]}
     return probeScreen;`);
  return fn(answer)();
}
ok(await probe("") === "", "probeScreen with no answer returns empty, not the stale JAM screen");
ok(await probe("NEW TECHNO REBETIKO? CLEARS THIS PATTERN. SEL: YES. HOME: NO")
     === "NEW TECHNO REBETIKO? CLEARS THIS PATTERN. SEL: YES. HOME: NO",
   "probeScreen returns the fresh screen");

// --- guided flow shape: confirm before the genre tap, none in the poll
const guidedFn = /async function guidedPlay\(whiteIndex, label\) \{[\s\S]*?\n\}\n\$\("guided-techno"\)/.exec(html);
ok(!!guidedFn, "guidedPlay present");
const g = guidedFn[0];
ok(g.indexOf("personal && !confirm(") > -1
   && g.indexOf("personal && !confirm(") < g.indexOf("await tapKey(WHITE_K[whiteIndex])"),
   "guided: personal-project confirm happens before generating");
ok((g.match(/confirm\(/g) || []).length === 1,
   "guided: exactly one confirm (none buried in the CLEARS poll)");
ok(/const prompt = screen\.includes\("CLEARS THIS PATTERN"\);[\s\S]*?\/\/ Already approved[\s\S]*?await tapBtn\(BTN\.SEL\)/.test(g),
   "guided: firmware CLEARS question answered SEL after approval");
ok(g.includes('audioCtx.state !== "running"') && g.includes("Press this Play button once more"),
   "guided: paused sound is named, with the press-again remedy");
ok(g.includes('$("guided-breakbeat")'), "guided: breakbeat button disabled while busy too");
ok(/lastScreen = text; lastFlags = flags;\s*\n\s*if \(rmode\(\) === "off"\) continue;/.test(html),
   "heard: screen captured at once; Nobody still hears nothing (no emulator voice)");

// --- service worker: JS network-first, cache bumped
const sw = fs.readFileSync(new URL("../../web/emu/sw.js", import.meta.url), "utf8");
ok(sw.includes("playfix1"), "sw: cache name bumped for this fix");
ok(/endsWith\('\/x0x\.wasm'\) \|\| url\.pathname\.endsWith\('\.js'\)/.test(sw),
   "sw: emulator JS network-first like the WASM (same generation after refresh)");

// --- real firmware, when a built wasm is at hand
const wasmCandidates = [process.env.EMU_WASM,
  new URL("../../../site-staging/emu/x0x.wasm", import.meta.url).pathname,
  new URL("../../build/emu/x0x.wasm", import.meta.url).pathname].filter(Boolean);
const wasmPath = wasmCandidates.find((p) => fs.existsSync(p));
if (!wasmPath) {
  console.log("skip wasm checks (no x0x.wasm found; set EMU_WASM)");
} else {
  const demo = getConst("DEMO_STORE_B64");
  async function boot(storeB64) {
    let mem;
    const clock = { clock_time_get: (i, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; } };
    const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasmPath), { wasi_snapshot_preview1: clock });
    const ex = instance.exports; mem = ex.memory; ex._initialize();
    for (const [o, b64] of Object.entries(storeB64)) {
      const b = Buffer.from(b64, "base64");
      new Uint8Array(mem.buffer, ex.web_store(+o), b.length).set(b);
      ex.web_store_set_len(+o, b.length);
    }
    ex.web_master(2800); ex.web_boot();
    const render = (ms) => { const n = Math.round(ms * 44.1); for (let d = 0; d < n; d += 128) ex.web_render(Math.min(128, n - d)); };
    const tapBtn = (b) => { ex.web_buttons(1 << b); render(160); ex.web_buttons(0); render(160); };
    const tapKey = (k) => { ex.web_keys(1 << k); render(160); ex.web_keys(0); render(160); };
    const store = () => {
      const raw = {};
      for (let o = 0; o < ex.web_nobj(); o++) {
        const n = ex.web_store_len(o);
        if (n > 0) raw[o] = Buffer.from(new Uint8Array(mem.buffer, ex.web_store(o), n)).toString("base64");
      }
      return raw;
    };
    const screen = () => {
      const send = (...b) => { const bytes = [0x7D, 0x53, 0x52, ...b];
        new Uint8Array(mem.buffer, ex.web_sysex_in(), bytes.length).set(bytes); ex.web_sysex(bytes.length); render(200); };
      ex.web_said_clear(); send(1, 1); send(3); render(400);
      const n = ex.web_said_len();
      const b = new Uint8Array(mem.buffer, ex.web_said_buf(), n).slice(); ex.web_said_clear();
      return String.fromCharCode(...b.filter((c) => c < 128));
    };
    return { ex, mem, render, tapBtn, tapKey, store, screen };
  }
  const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
  // First visit: demo seed + firstVisitDemo (HOME, SAVE, HOME x3)
  const first = await boot(demo); first.render(500);
  first.tapBtn(6); first.render(200); first.tapBtn(7); first.render(500);
  const savedDemo = first.store();
  const savedHash = canonHash(savedDemo);
  ok(savedHash !== canonHash(demo),
     "wasm: demo as saved by firstVisitDemo really hashes differently (the bug)");
  ok(html.includes(`"${savedHash}"`),
     "wasm: saved-demo hash is the one DEMO_SAVED_HASHES recognizes");
  ok(await refreshedPage(storeWith(JSON.stringify(savedDemo))).guidedProjectIsPersonal() === false,
     "refresh with untouched saved demo: Play proceeds, no confirm");
  // Refresh, then Play techno rebetiko: CLEARS -> SEL (guided's answer) -> plays
  const again = await boot(savedDemo); again.render(500);
  again.tapKey(WHITE[14]); again.render(800);
  ok(again.screen().includes("CLEARS THIS PATTERN"),
     "wasm refresh: other-genre Play reaches the firmware CLEARS question");
  again.tapBtn(1); // SEL yes, as guidedPlay answers after approval
  let lit = false, peak = 0;
  for (let t = 0; t < 40; t++) {
    again.render(100);
    if (again.ex.web_lit_buttons() & (1 << 10)) lit = true;
    for (const v of new Float32Array(again.mem.buffer, again.ex.web_out_l(), 128))
      peak = Math.max(peak, Math.abs(v));
  }
  ok(lit && peak > 0.05, `wasm refresh: track plays after SEL (PLAY lit, peak ${peak.toFixed(3)})`);
}
process.exit(failures ? 1 : 0);
