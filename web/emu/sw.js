// SPDX-License-Identifier: GPL-3.0-only
// Camel Groove emulator service worker (PWA).
// Scope is /emu/ only: it caches the emulator shell so the installed
// home-screen app opens fast and keeps working offline. Bump CACHE on
// every emulator release so old shells are dropped on activate.
const CACHE = 'camel-groove-emu-v3-__VERSION__-logo-v2-playfix1';
const SHELL = [
  './',
  './index.html',
  './manifest.webmanifest?v=cg-logo-v2',
  './apple-touch-icon-camel-groove-v2.png',
  './favicon-camel-groove-v2.png',
  './icon-192-camel-groove-v2.png',
  './icon-512-camel-groove-v2.png',
  './icon-maskable-512-camel-groove-v2.png',
  './fm1-blue.webp',
  './x0x.wasm',
  './worklet.js',
  './audio-visual.js',
  './export.js',
  './midi-sync.js',
  './project-transfer.js',
  './words.js'
];

self.addEventListener('install', (event) => {
  event.waitUntil(
    caches.open(CACHE)
      .then((cache) => cache.addAll(SHELL))
      .then(() => self.skipWaiting())
  );
});

self.addEventListener('activate', (event) => {
  event.waitUntil(
    caches.keys()
      .then((keys) => Promise.all(
        keys.filter((k) => k !== CACHE).map((k) => caches.delete(k))))
      .then(() => self.clients.claim())
  );
});

self.addEventListener('fetch', (event) => {
  const req = event.request;
  if (req.method !== 'GET') return;
  const url = new URL(req.url);
  // Only our own /emu/ files: analytics, fonts and the rest of the site
  // always go to the network untouched.
  if (url.origin !== self.location.origin) return;
  if (!url.pathname.startsWith(new URL('./', self.location.href).pathname)) return;

  if (req.mode === 'navigate') {
    // Network first so a new release shows at once; cached shell offline.
    event.respondWith(
      fetch(req)
        .then((res) => {
          const copy = res.clone();
          caches.open(CACHE).then((cache) => cache.put('./index.html', copy));
          return res;
        })
        .catch(() => caches.match('./index.html'))
    );
    return;
  }

  // The firmware WASM and the emulator's own JS are network first: a new
  // release must play at once, never the previous version from cache
  // (2026-12-18: a new visit still played the old version), and index,
  // worklet and WASM must stay the same generation -- a cache-first
  // worklet.js beside a fresh index/WASM after a refresh can leave Play
  // dead. Cache is only the offline fallback.
  if (url.pathname.endsWith('/x0x.wasm') || url.pathname.endsWith('.js')) {
    event.respondWith(
      fetch(req)
        .then((res) => {
          if (res.ok) {
            const copy = res.clone();
            caches.open(CACHE).then((cache) => cache.put(req, copy));
          }
          return res;
        })
        .catch(() => caches.match(req))
    );
    return;
  }

  // Static shell files: cache first, refresh in the background.
  event.respondWith(
    caches.match(req).then((hit) => {
      const refresh = fetch(req)
        .then((res) => {
          if (res.ok) {
            const copy = res.clone();
            caches.open(CACHE).then((cache) => cache.put(req, copy));
          }
          return res;
        })
        .catch(() => hit);
      return hit || refresh;
    })
  );
});
