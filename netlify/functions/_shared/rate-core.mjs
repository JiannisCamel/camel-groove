// Pure rating logic, unit-tested without Netlify.
import { createHash } from "node:crypto";

export function validStars(v) {
  return Number.isInteger(v) && v >= 1 && v <= 5;
}
export function validToken(t) {
  return typeof t === "string" && /^[a-f0-9]{32,64}$/.test(t);
}
// Only the hash is ever stored: the raw browser token and any IP/name
// never reach storage. One blob per voter hash => re-voting replaces.
export function voterKey(token) {
  return "v/" + createHash("sha256").update("camel-groove-rating:" + token).digest("hex");
}
export function aggregate(values) {
  const stars = values.filter(validStars);
  const count = stars.length;
  const average = count ? Math.round((stars.reduce((a, b) => a + b, 0) / count) * 10) / 10 : 0;
  return { average, count };
}
