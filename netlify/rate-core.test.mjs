import { test } from "node:test";
import assert from "node:assert";
import { validStars, validToken, voterKey, aggregate } from "./functions/_shared/rate-core.mjs";

test("stars 1..5 only", () => {
  for (const ok of [1, 2, 3, 4, 5]) assert.equal(validStars(ok), true);
  for (const bad of [0, 6, 2.5, "5", null, NaN]) assert.equal(validStars(bad), false);
});
test("token shape", () => {
  assert.equal(validToken("a".repeat(32)), true);
  assert.equal(validToken("xyz"), false);
  assert.equal(validToken("A".repeat(32)), false);
});
test("voter key is a hash, stable per token, differs across tokens", () => {
  const t = "b".repeat(32);
  assert.equal(voterKey(t), voterKey(t));
  assert.notEqual(voterKey(t), voterKey("c".repeat(32)));
  assert.ok(!voterKey(t).includes(t));
});
test("aggregate average/count, junk filtered", () => {
  assert.deepEqual(aggregate([]), { average: 0, count: 0 });
  assert.deepEqual(aggregate([5, 4, 4]), { average: 4.3, count: 3 });
  assert.deepEqual(aggregate([5, 99, "x"]), { average: 5, count: 1 });
});
