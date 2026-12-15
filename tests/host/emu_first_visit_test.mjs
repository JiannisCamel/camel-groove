// SPDX-License-Identifier: GPL-3.0-only
// A fixed demo techno track is seeded only for a genuinely new browser store. Existing
// projects, including empty or unreadable saved values, must never be replaced.
import fs from "node:fs";
const html = fs.readFileSync(new URL("../../web/emu/index.html", import.meta.url), "utf8");
const match = /function firstVisitNeedsDemo\(\)\s*\{[\s\S]*?\n\}/.exec(html);
if (!match) throw new Error("firstVisitNeedsDemo() is missing");
const check = new Function("localStorage", "STORE_KEY", `return (${match[0]});`);
let failures = 0;
function test(value, expected, label, throws = false) {
  const storage = { getItem: () => { if (throws) throw new Error("storage blocked"); return value; } };
  const actual = check(storage, "x0x-emu-store")();
  const ok = actual === expected;
  console.log(`${ok ? "ok  " : "FAIL"} ${label}`);
  if (!ok) failures++;
}
test(null, true, "fresh browser gets demo");
test("{}", false, "existing empty store is preserved");
test("{\"0\":\"AQID\"}", false, "existing saved project is preserved");
test("not-json", false, "unreadable existing store is preserved");
test(null, false, "blocked storage does not trigger destructive seeding", true);
if (!/if\s*\(needsDemo\)\s*await firstVisitDemo\(\)/.test(html)) {
  console.log("FAIL demo is gated by the first-visit check"); failures++;
} else console.log("ok   demo is gated by the first-visit check");
if (!/DEMO_STORE_B64/.test(html) || !/needsDemo \? demoStore\(\) : loadStore\(\)/.test(html) || !/BTN\.SAVE/.test(html)) {
  console.log("FAIL demo seeds the fixed techno track and SAVEs it"); failures++;
} else console.log("ok   demo seeds the fixed techno track and SAVEs it");

const resumeAt = html.indexOf("await ac.resume();", html.indexOf("await ready;"));
const demoAt = html.indexOf("if (needsDemo) await firstVisitDemo();", html.indexOf("await ready;"));
if (resumeAt < 0 || demoAt < 0 || resumeAt > demoAt) {
  console.log("FAIL AudioContext resumes before timed first-visit demo input"); failures++;
} else console.log("ok   AudioContext resumes before timed first-visit demo input");
process.exit(failures ? 1 : 0);
