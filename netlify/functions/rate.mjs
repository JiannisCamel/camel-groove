// Camel Groove star rating — Netlify Function + Netlify Blobs.
// GET  -> {average, count}
// POST {stars:1..5, token:"<32-64 hex>"} -> {average, count}
// Stores only sha256(voter token) -> stars. No names, no comments,
// no IP addresses, no cookies. Same browser re-voting replaces its vote.
import { getStore, connectLambda } from "@netlify/blobs";
import { validStars, validToken, voterKey, aggregate } from "./rate-core.mjs";

const json = (obj, status = 200) =>
  new Response(JSON.stringify(obj), {
    status,
    headers: { "Content-Type": "application/json", "Cache-Control": "no-store" },
  });

async function current(store) {
  const { blobs } = await store.list({ prefix: "v/" });
  const values = [];
  for (const b of blobs.slice(0, 5000)) {
    const v = await store.get(b.key, { type: "json" });
    if (v) values.push(v.stars);
  }
  return aggregate(values);
}

const main = async (req) => {
  const store = getStore({ name: "camel-groove-ratings" });
  if (req.method === "GET") return json(await current(store));
  if (req.method !== "POST") return json({ error: "method" }, 405);

  // Same-site only: Origin, when sent, must match the request host.
  const origin = req.headers.get("origin");
  if (origin && new URL(origin).host !== new URL(req.url).host)
    return json({ error: "origin" }, 403);
  if (!(req.headers.get("content-type") || "").includes("application/json"))
    return json({ error: "content-type" }, 415);

  const text = await req.text();
  if (text.length > 256) return json({ error: "too large" }, 413);
  let body;
  try { body = JSON.parse(text); } catch { return json({ error: "json" }, 400); }
  if (!validStars(body.stars) || !validToken(body.token))
    return json({ error: "stars/token" }, 400);

  await store.setJSON(voterKey(body.token), { stars: body.stars });
  return json(await current(store));
};

export default main;
export const config = { path: "/.netlify/functions/rate" };
export const handler = async (event) => { connectLambda(event);
  const url = `https://${event.headers?.host || "camel-groove.netlify.app"}${event.path || "/.netlify/functions/rate"}`;
  const req = new Request(url, { method: event.httpMethod || "GET", headers: event.headers || {}, body: ["GET","HEAD"].includes(event.httpMethod) ? undefined : event.body });
  const res = await main(req);
  return { statusCode: res.status, headers: Object.fromEntries(res.headers), body: await res.text() };
};
