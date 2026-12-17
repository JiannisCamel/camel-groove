#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""EL/EN language switch (σηματάκι) for every publication page.

Jiannis approved 2026-12-18: English only by default on every page (Greek
letters look strange to foreign visitors), with the same EN/ΕΛ σηματάκι as
the homepage at the top; pressing ΕΛ shows Greek only. The choice is
remembered in the homepage's localStorage key, so it follows the visitor
across the whole site; ?lang=en / ?lang=el also works.

make_pages.py applies apply_lang_switch() to every staged HTML page.
Pages that already carry the switch (homepage, codes) only get their small
content fixes; the rest get the style, button and script injected, plus
page-specific content fixes (emu guided/record Greek, mirror blocks, press
kit blocks, manual selector) as exact replacements. Every replacement is
counted: if a source page drifts, the build aborts instead of silently
shipping a half-bilingual page.
"""
import re

# Pages whose ΕΛ/EN button navigates to the other language's manual.
BUTTON_ATTRS = {
    "manual/en/index.html": ' data-el-url="../el/"',
    "manual/current/index.html": ' data-el-url="../el/"',
    "manual/el/index.html": ' data-en-url="../en/"',
}

ARIA_SNIPPET = """    document.querySelectorAll("[aria-label]").forEach(function (el) {
      if (!el.dataset.langOrigAria) el.dataset.langOrigAria = el.getAttribute("aria-label");
      var v = el.dataset.langOrigAria;
      if (!/[\\u0370-\\u03FF]/.test(v)) return;
      var parts = v.split(/ · | \\/ /);
      var en = parts.filter(function (x) { return !/[\\u0370-\\u03FF]/.test(x); }).join(" · ");
      var elx = parts.filter(function (x) { return /[\\u0370-\\u03FF]/.test(x); }).join(" · ");
      if (en && elx) el.setAttribute("aria-label", lang === "el" ? elx : en);
    });
"""

# Exact content fixes per page: (old, new) pairs, each must occur once.
TRANSFORMS = {
    "index.html": [
        ('<span class="lang-en">User manuals · English / Ελληνικά</span>',
         '<span class="lang-en">User manuals · English / Greek</span>'),
        ('    document.getElementById("lang-el").setAttribute("aria-pressed", lang === "el");\n',
         '    document.getElementById("lang-el").setAttribute("aria-pressed", lang === "el");\n'
         + ARIA_SNIPPET),
        ('        ? "Οι επισκέψεις από αυτόν τον browser δεν μετρώνται πια. · Visits from this browser are no longer counted."\n'
         '        : "Αυτή η επίσκεψη δεν μετριέται· ο browser δεν επέτρεψε μόνιμη αποθήκευση της επιλογής. · This visit is not counted; the browser did not allow the choice to be stored.";',
         '        ? (document.body.classList.contains("el") ? "Οι επισκέψεις από αυτόν τον browser δεν μετρώνται πια." : "Visits from this browser are no longer counted.")\n'
         '        : (document.body.classList.contains("el") ? "Αυτή η επίσκεψη δεν μετριέται· ο browser δεν επέτρεψε μόνιμη αποθήκευση της επιλογής." : "This visit is not counted; the browser did not allow the choice to be stored.");'),
    ],
    "codes/index.html": [
        ('    document.getElementById("lang-el").setAttribute("aria-pressed", lang === "el");\n',
         '    document.getElementById("lang-el").setAttribute("aria-pressed", lang === "el");\n'
         + ARIA_SNIPPET),
    ],
    "manual/index.html": [
        ('<a href="el/"><strong>Ελληνικά</strong><small>Ελληνικό Beta Manual</small></a>',
         '<a href="el/"><strong><span class="lang-en">Greek</span><span class="lang-el">Ελληνικά</span></strong>'
         '<small><span class="lang-en">Greek Beta Manual</span><span class="lang-el">Ελληνικό Beta Manual</span></small></a>'),
        ('<a href="el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf"><strong>Ελληνικά PDF</strong><small>Ελληνικό Beta Manual, λήψη PDF</small></a>',
         '<a href="el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf"><strong><span class="lang-en">Greek PDF</span>'
         '<span class="lang-el">Ελληνικά PDF</span></strong><small><span class="lang-en">Greek Beta Manual, PDF download</span>'
         '<span class="lang-el">Ελληνικό Beta Manual, λήψη PDF</span></small></a>'),
    ],
    "press/index.html": [
        ("<h3>English</h3>", '<h3 class="lang-en">English</h3>'),
        ("<p>Camel Groove is a free generative groovebox firmware",
         '<p class="lang-en">Camel Groove is a free generative groovebox firmware'),
        ("<h3>Ελληνικά</h3>", '<h3 class="lang-el">Ελληνικά</h3>'),
        ("<p>Το Camel Groove είναι δωρεάν firmware",
         '<p class="lang-el">Το Camel Groove είναι δωρεάν firmware'),
        ("<h3>English, short</h3>", '<h3 class="lang-en">English, short</h3>'),
        ('<textarea id="en-short" readonly>', '<textarea class="lang-en" id="en-short" readonly>'),
        ('<p><button class="btn" data-copy="en-short">',
         '<p class="lang-en"><button class="btn" data-copy="en-short">'),
        ("<h3>Ελληνικά, σύντομο</h3>", '<h3 class="lang-el">Ελληνικά, σύντομο</h3>'),
        ('<textarea id="el-short" readonly>', '<textarea class="lang-el" id="el-short" readonly>'),
        ('<p><button class="btn" data-copy="el-short">',
         '<p class="lang-el"><button class="btn" data-copy="el-short">'),
    ],
    "mirror/index.html": [
        ("<title>Camel Groove — Η οθόνη στον υπολογιστή σου / Your FM-1 screen on your computer</title>",
         "<title>Your FM-1 screen on your computer · Η οθόνη στον υπολογιστή σου — Camel Groove</title>"),
        ("<h1>Η οθόνη στον υπολογιστή σου</h1>",
         '<h1><span class="lang-en">Your FM-1 screen on your computer</span>'
         '<span class="lang-el">Η οθόνη στον υπολογιστή σου</span></h1>'),
        ('<p class="tagline">Your FM-1 screen on your computer — exactly as it is on the device, live and big, while you play the real buttons.</p>',
         '<p class="tagline"><span class="lang-en">Your FM-1 screen on your computer — exactly as it is on the device, live and big, while you play the real buttons.</span>'
         '<span class="lang-el">Η οθόνη του FM-1 στον υπολογιστή σου — ακριβώς όπως είναι στη συσκευή, ζωντανά και μεγάλη, όσο παίζεις τα πραγματικά κουμπιά.</span></p>'),
        ("Πάτα «Σύνδεση / Connect» για να ξεκινήσεις · Press Connect to start</small>",
         "Πάτα «Σύνδεση» για να ξεκινήσεις · Press Connect to start</small>"),
        ('<div class="controls"><button id="connectBtn" type="button">Σύνδεση / Connect</button></div>',
         '<div class="controls"><button id="connectBtn" type="button"><span class="lang-en">Connect</span>'
         '<span class="lang-el">Σύνδεση</span></button></div>'),
        ('<p class="hint">Άσε αυτή τη σελίδα ανοιχτή και χειρίσου κανονικά τα κουμπιά και τους επιλογείς του FM-1 — η εικόνα εδώ ακολουθεί ζωντανά.<br>\n'
         '  Keep this page open and use the FM-1 buttons and knobs as usual — the picture here follows live.</p>',
         '<p class="hint"><span class="lang-en">Keep this page open and use the FM-1 buttons and knobs as usual — the picture here follows live.</span>'
         '<span class="lang-el">Άσε αυτή τη σελίδα ανοιχτή και χειρίσου κανονικά τα κουμπιά και τους επιλογείς του FM-1 — η εικόνα εδώ ακολουθεί ζωντανά.</span></p>'),
        ("<h2>Πώς γίνεται</h2>", '<div class="lang-el">\n<h2>Πώς γίνεται</h2>'),
        ("<li>Πάτα το κουμπί <strong>«Σύνδεση / Connect»</strong> σε αυτή τη σελίδα.</li>",
         "<li>Πάτα το κουμπί <strong>«Σύνδεση»</strong> σε αυτή τη σελίδα.</li>"),
        ("<li>Όταν ο browser ζητήσει άδεια για <strong>MIDI</strong>, πάτα <strong>«Να επιτρέπεται» / Allow</strong>.</li>",
         "<li>Όταν ο browser ζητήσει άδεια για <strong>MIDI</strong>, πάτα <strong>«Να επιτρέπεται»</strong>.</li>"),
        ('<h2 class="en">How it works</h2>',
         '</div>\n<div class="lang-en">\n<h2 class="en">How it works</h2>'),
        ("<li>Press the <strong>“Σύνδεση / Connect”</strong> button on this page.</li>",
         "<li>Press the <strong>“Connect”</strong> button on this page.</li>"),
        ('connectBtn.textContent = wantConnected ? "Αποσύνδεση / Disconnect" : "Σύνδεση / Connect";',
         'connectBtn.textContent = wantConnected ? "Disconnect · Αποσύνδεση" : "Connect · Σύνδεση";'),
        ('"Πάτα «Σύνδεση / Connect» για να ξεκινήσεις · Press Connect to start");',
         '"Πάτα «Σύνδεση» για να ξεκινήσεις · Press Connect to start");'),
        ('"Αν εμφανιστεί παράθυρο, πάτα «Να επιτρέπεται» / Allow · If a prompt appears, press Allow");',
         '"Αν εμφανιστεί παράθυρο, πάτα «Να επιτρέπεται» · If a prompt appears, press Allow");'),
    ],
    "emu/index.html": [
        ("<p>in the browser: the same code the FM-1 runs · στον browser: ο ίδιος κώδικας που τρέχει το FM-1 · ",
         '<p><span class="lang-en">in the browser: the same code the FM-1 runs</span>'
         '<span class="lang-el">στον browser: ο ίδιος κώδικας που τρέχει το FM-1</span> · '),
        ("<strong>Βάλ' το σαν app στο iPhone · Add it as an app:</strong>",
         '<span class="lang-en"><strong>Add it as an app on iPhone:</strong>\n'
         '  tap <strong>Share</strong> (the square with the arrow pointing up),\n'
         '  then <strong>"Add to Home Screen"</strong>, then <strong>"Add"</strong>.\n'
         '  A Camel Groove icon goes on your screen and opens fullscreen, like an app.</span>'
         "<span class=\"lang-el\"><strong>Βάλ' το σαν app στο iPhone:</strong>"),
        ("Θα μπει εικονίδιο Camel Groove στην οθόνη σου και θα ανοίγει ολόκληρη οθόνη, σαν app.",
         "Θα μπει εικονίδιο Camel Groove στην οθόνη σου και θα ανοίγει ολόκληρη οθόνη, σαν app.</span>"),
        ('<h2 class="start-here">Ξεκίνα εδώ · Start here — first time? Just press one</h2>',
         '<h2 class="start-here"><span class="lang-en">Start here — first time? Just press one</span>'
         '<span class="lang-el">Ξεκίνα εδώ — πρώτη φορά; Πάτα ένα</span></h2>'),
        ("<p>Camel Groove makes the whole track by itself.</p>",
         '<p><span class="lang-en">Camel Groove makes the whole track by itself.</span>'
         '<span class="lang-el">Το Camel Groove φτιάχνει όλο το κομμάτι μόνο του.</span></p>'),
        ('<button id="guided-techno" type="button">▶ Play techno</button>',
         '<button id="guided-techno" type="button"><span class="lang-en">▶ Play techno</span>'
         '<span class="lang-el">▶ Παίξε techno</span></button>'),
        ('<button id="guided-rebetiko" class="reb" type="button">▶ Play techno rebetiko</button>',
         '<button id="guided-rebetiko" class="reb" type="button"><span class="lang-en">▶ Play techno rebetiko</span>'
         '<span class="lang-el">▶ Παίξε techno rebetiko</span></button>'),
        ('<button id="guided-breakbeat" type="button">▶ Play breakbeat</button>',
         '<button id="guided-breakbeat" type="button"><span class="lang-en">▶ Play breakbeat</span>'
         '<span class="lang-el">▶ Παίξε breakbeat</span></button>'),
        ('<p class="hint" id="guided-hint" aria-live="polite">First Play starts AUTO too: intro, then build, drop and break by itself. White key 5 stops AUTO; white keys 1–4 take over by hand. PLAY stops.</p>',
         '<p class="hint" id="guided-hint" aria-live="polite"><span class="lang-en">First Play starts AUTO too: intro, then build, drop and break by itself. White key 5 stops AUTO; white keys 1–4 take over by hand. PLAY stops.</span>'
         '<span class="lang-el">Το πρώτο Play ανοίγει και το AUTO: intro, μετά build, drop και break μόνο του. Το 5ο άσπρο πλήκτρο σταματάει το AUTO· τα άσπρα 1–4 παίρνουν το χέρι. Το PLAY σταματάει.</span></p>'),
        ("<h2>● Record and Download</h2>",
         '<h2><span class="lang-en">● Record and Download</span><span class="lang-el">● Ηχογράφηση και κατέβασμα</span></h2>'),
        ('<button id="rec-toggle" type="button" aria-pressed="false">● Record</button>',
         '<button id="rec-toggle" type="button" aria-pressed="false"><span class="lang-en">● Record</span>'
         '<span class="lang-el">● Ηχογράφηση</span></button>'),
        ('<button id="wav-download" class="wav" type="button" disabled>Download WAV</button>',
         '<button id="wav-download" class="wav" type="button" disabled><span class="lang-en">Download WAV</span>'
         '<span class="lang-el">Κατέβασε WAV</span></button>'),
        ('<button id="midi-download" class="midi" type="button" disabled>Download MIDI</button>',
         '<button id="midi-download" class="midi" type="button" disabled><span class="lang-en">Download MIDI</span>'
         '<span class="lang-el">Κατέβασε MIDI</span></button>'),
        ('<small id="rec-status" role="status">Press Record, play your track (the Play buttons above, or PLAY on the device), press Stop, then download.\n'
         '    WAV is exactly what you hear; MIDI is the notes, for your DAW. Up to 10 minutes.</small>',
         '<small id="rec-status" role="status"><span class="lang-en">Press Record, play your track (the Play buttons above, or PLAY on the device), press Stop, then download.\n'
         '    WAV is exactly what you hear; MIDI is the notes, for your DAW. Up to 10 minutes.</span>'
         '<span class="lang-el">Πάτα Ηχογράφηση, παίξε το κομμάτι σου (τα κουμπιά Play παραπάνω, ή PLAY στη συσκευή), πάτα Στοπ, μετά κατέβασε.\n'
         '    Το WAV είναι ακριβώς αυτό που ακούς· το MIDI είναι οι νότες, για το DAW σου. Έως 10 λεπτά.</span></small>'),
        ('<div class="start" id="start"><button id="go" type="button">Switch on · Άνοιξέ το</button></div>',
         '<div class="start" id="start"><button id="go" type="button"><span class="lang-en">Switch on</span>'
         '<span class="lang-el">Άνοιξέ το</span></button></div>'),
        ("<span>Outputs · Έξοδοι — tick every synth · τίκαρε κάθε synth</span>",
         '<span><span class="lang-en">Outputs — tick every synth</span>'
         '<span class="lang-el">Έξοδοι — τίκαρε κάθε synth</span></span>'),
        ('<label><input type="checkbox" id="midi-sync-on" disabled> Send clock + start/stop · Στείλε clock + start/stop</label>',
         '<label><input type="checkbox" id="midi-sync-on" disabled> <span class="lang-en">Send clock + start/stop</span>'
         '<span class="lang-el">Στείλε clock + start/stop</span></label>'),
        ("<label>Clock offset · Μετατόπιση clock",
         '<label><span class="lang-en">Clock offset</span><span class="lang-el">Μετατόπιση clock</span>'),
        ("Nothing is sent until you do. Chrome or Edge.\n",
         "Nothing is sent until you do. Chrome or Edge. ·\n"),
        ('<label><input type="radio" name="rmode" value="sr" checked> Your own screen reader · Ο δικός σου αναγνώστης οθόνης</label>',
         '<label><input type="radio" name="rmode" value="sr" checked> <span class="lang-en">Your own screen reader</span>'
         '<span class="lang-el">Ο δικός σου αναγνώστης οθόνης</span></label>'),
        ('> This page\'s voice (not included) · Η φωνή αυτής της σελίδας (δεν περιλαμβάνεται)</label>',
         '> <span class="lang-en">This page\'s voice (not included)</span>'
         '<span class="lang-el">Η φωνή αυτής της σελίδας (δεν περιλαμβάνεται)</span></label>'),
        ('<label><input type="radio" name="rmode" value="off"> Nobody · Κανείς</label>',
         '<label><input type="radio" name="rmode" value="off"> <span class="lang-en">Nobody</span>'
         '<span class="lang-el">Κανείς</span></label>'),
        ('<label><input type="checkbox" id="shortcuts" checked> Keyboard shortcuts · Συντομεύσεις πληκτρολογίου</label>',
         '<label><input type="checkbox" id="shortcuts" checked> <span class="lang-en">Keyboard shortcuts</span>'
         '<span class="lang-el">Συντομεύσεις πληκτρολογίου</span></label>'),
        ('go.textContent = "Starting... · Ξεκινά...";',
         'go.innerHTML = \'<span class="lang-en">Starting...</span><span class="lang-el">Ξεκινά...</span>\';'),
        ('go.textContent = "Switch on · Άνοιξέ το";',
         'go.innerHTML = \'<span class="lang-en">Switch on</span><span class="lang-el">Άνοιξέ το</span>\';'),
        ('$("rec-toggle").textContent = "■ Stop";',
         '$("rec-toggle").textContent = "■ Stop · ■ Στοπ";'),
        ('$("rec-toggle").textContent = "● Record";',
         '$("rec-toggle").textContent = "● Record · ● Ηχογράφηση";'),
    ],
}

# Extra CSS only the emulator page needs (reader "nothing said yet" line).
EXTRA_STYLE = {
    "emu/index.html": (
        'body.el .reader .now:empty::before { content:"Τίποτα δεν ειπώθηκε ακόμη."; }\n'
        '.reader .now:empty::before { content:"Nothing said yet."; }\n'
    ),
}



def _replace_once(page, rel, old, new):
    count = page.count(old)
    if count != 1:
        raise SystemExit(
            f"lang_switch: {rel}: expected exactly one occurrence of "
            f"{old[:70]!r}, found {count}; source page drifted, fix "
            f"tools/lang_switch.py before shipping")
    return page.replace(old, new, 1)


def apply_lang_switch(page, rel):
    """Return `page` (staged HTML at site-relative path `rel`) with the
    EN/ΕΛ switch. Pages already carrying it keep theirs."""
    for old, new in TRANSFORMS.get(rel, []):
        if old == new:
            continue
        page = _replace_once(page, rel, old, new)
    if rel == "mirror/index.html":
        page = _close_mirror_en_block(page)
    if 'id="lang-en"' in page:
        return page
    style = LANG_STYLE
    if rel in EXTRA_STYLE:
        style = style.replace("</style>", EXTRA_STYLE[rel] + "</style>")
    if "</head>" not in page:
        raise SystemExit(f"lang_switch: {rel}: no </head> to inject the style into")
    page = page.replace("</head>", style + "\n</head>", 1)
    greek_page = rel == "manual/el/index.html"  # the Greek manual itself
    button = (
        '<div class="lang-switch" role="group" aria-label="Language / Γλώσσα"'
        + BUTTON_ATTRS.get(rel, "") + ">\n"
        '<button type="button" id="lang-en" aria-pressed="'
        + ("false" if greek_page else "true") + '">EN</button>\n'
        '<button type="button" id="lang-el" aria-pressed="'
        + ("true" if greek_page else "false") + '">ΕΛ</button>\n'
        "</div>\n\n"
    )
    page, n = re.subn(r"(<main[^>]*>\n)", r"\1" + button, page, count=1)
    if n != 1:
        raise SystemExit(f"lang_switch: {rel}: no <main> to put the σηματάκι in")
    if "</body>" not in page:
        raise SystemExit(f"lang_switch: {rel}: no </body> to inject the script into")
    page = page.replace("</body>", LANG_SCRIPT + "\n</body>", 1)
    return page


def _close_mirror_en_block(page):
    """Close the mirror page's English <div class="lang-en"> before the
    </aside> (the Greek block is closed by the transform that opens the
    English one)."""
    marker = '<div class="lang-en">\n<h2 class="en">How it works</h2>'
    start = page.find(marker)
    if start < 0:
        raise SystemExit("lang_switch: mirror/index.html: English block not found")
    end = page.find("</aside>", start)
    if end < 0:
        raise SystemExit("lang_switch: mirror/index.html: English block not closed")
    return page[:end] + "</div>\n" + page[end:]

# Injected style/script, verbatim from the approved draft pages.
LANG_SCRIPT = '<script>\n/* EL/EN language switch, same σηματάκι as the homepage.\n   Default English only; ΕΛ shows Greek only. Choice is remembered\n   in the same localStorage key as the homepage. */\n(function () {\n  var GREEK = /[\\u0370-\\u03FF]/;\n  function sideIsGreek(nodes) {\n    return nodes.some(function (n) { return GREEK.test(n.textContent || ""); });\n  }\n  function wrap(nodes, cls) {\n    var span = document.createElement("span");\n    span.className = cls;\n    nodes.forEach(function (n) { span.appendChild(n); });\n    return span;\n  }\n  /* Split an element whose children contain "EN · ΕΛ" (either order)\n     into lang-en / lang-el spans. */\n  function splitElement(el) {\n    if (!el || el.dataset.langSplit) return false;\n    if (el.querySelector && el.querySelector("input,select,textarea")) return false;\n    if (el.querySelector && el.querySelector(".lang-en,.lang-el")) return false;\n    var kids = Array.prototype.slice.call(el.childNodes);\n    for (var i = 0; i < kids.length; i++) {\n      var n = kids[i];\n      if (n.nodeType !== 3) continue;\n      var seps = [], m, re = /\\s·\\s/g;\n      while ((m = re.exec(n.textContent))) seps.push([m.index, m[0].length]);\n      for (var s = 0; s < seps.length; s++) {\n      var idx = seps[s][0];\n      var before = kids.slice(0, i), after = kids.slice(i + 1);\n      var bTxt = n.textContent.slice(0, idx), aTxt = n.textContent.slice(idx + seps[s][1]);\n      if (bTxt) before.push(document.createTextNode(bTxt));\n      if (aTxt) after.unshift(document.createTextNode(aTxt));\n      if (sideIsGreek(before) === sideIsGreek(after)) continue;\n      var enNodes = sideIsGreek(before) ? after : before;\n      var elNodes = sideIsGreek(before) ? before : after;\n      el.textContent = "";\n      el.appendChild(wrap(enNodes, "lang-en"));\n      el.appendChild(wrap(elNodes, "lang-el"));\n      el.dataset.langSplit = "1";\n      return true;\n      }\n    }\n    return false;\n  }\n  function splitAttrs(el) {\n    ["title", "aria-label"].forEach(function (attr) {\n      var v = el.getAttribute && el.getAttribute(attr);\n      var sep = v && v.indexOf(" · ") >= 0 ? " · " : (v && v.indexOf(" / ") >= 0 ? " / " : null);\n      if (!v || !sep) return;\n      var parts = v.split(sep);\n      var en = parts.filter(function (x) { return !GREEK.test(x); }).join(" · ");\n      var elx = parts.filter(function (x) { return GREEK.test(x); }).join(" · ");\n      if (!en || !elx) return;\n      el.setAttribute("data-lang-en-" + attr, en);\n      el.setAttribute("data-lang-el-" + attr, elx);\n    });\n  }\n  function applyAttrs(lang) {\n    document.querySelectorAll("[data-lang-en-title],[data-lang-en-aria-label]").forEach(function (el) {\n      ["title", "aria-label"].forEach(function (attr) {\n        var v = el.getAttribute("data-lang-" + (lang === "el" ? "el-" : "en-") + attr);\n        if (v) el.setAttribute(attr, v);\n      });\n    });\n  }\n  function scan(root) {\n    var els = root.querySelectorAll ? Array.prototype.slice.call(root.querySelectorAll("*")) : [];\n    els.reverse().forEach(function (el) {\n      if (el.classList && el.classList.contains("lang-switch")) { splitAttrs(el); return; }\n      if (el.closest(".lang-switch")) return;\n      splitAttrs(el);\n      splitElement(el);\n    });\n  }\n  var saved = null;\n  try { saved = localStorage.getItem("camel-groove-lang"); } catch (e) {}\n  var q = new URLSearchParams(location.search).get("lang");\n  var lang = (q === "el" || q === "en") ? q : (saved === "el" ? "el" : "en");\n  var origTitle = document.title;\n  function applyTitle(l) {\n    if (!GREEK.test(origTitle)) return;\n    var parts = origTitle.split(/ · | \\/ /);\n    var en = parts.filter(function (x) { return !GREEK.test(x); }).join(" · ");\n    var elx = parts.filter(function (x) { return GREEK.test(x); }).join(" · ");\n    if (en && elx) document.title = l === "el" ? elx : en;\n  }\n  function set(l) {\n    lang = l;\n    applyTitle(l);\n    document.body.classList.toggle("el", l === "el");\n    document.documentElement.lang = l;\n    document.getElementById("lang-en").setAttribute("aria-pressed", l === "en");\n    document.getElementById("lang-el").setAttribute("aria-pressed", l === "el");\n    applyAttrs(l);\n    try { localStorage.setItem("camel-groove-lang", l); } catch (e) {}\n  }\n  document.getElementById("lang-en").addEventListener("click", function () { var u=document.querySelector(".lang-switch").dataset.enUrl; if(u){try{localStorage.setItem("camel-groove-lang","en");}catch(e){} location.href=u;} else set("en"); });\n  document.getElementById("lang-el").addEventListener("click", function () { var u=document.querySelector(".lang-switch").dataset.elUrl; if(u){try{localStorage.setItem("camel-groove-lang","el");}catch(e){} location.href=u;} else set("el"); });\n  scan(document.body);\n  set(lang);\n  /* Dynamic bilingual strings set by the page JS (status, hints):\n     split them the same way when they appear. */\n  var busy = false;\n  new MutationObserver(function (muts) {\n    if (busy) return;\n    busy = true;\n    try {\n      muts.forEach(function (m) {\n        var t = m.target.nodeType === 3 ? m.target.parentElement : m.target;\n        if (t && t.closest && !t.closest(".lang-switch") && !t.closest("#device")) {\n          delete t.dataset.langSplit;\n          if (splitElement(t)) applyAttrs(lang);\n        }\n      });\n    } finally { busy = false; }\n  }).observe(document.body, { childList: true, subtree: true, characterData: true });\n  /* confirm() dialogs are bilingual too: show only the chosen language */\n  var origConfirm = window.confirm.bind(window);\n  window.confirm = function (msg) {\n    if (typeof msg === "string" && GREEK.test(msg)) {\n      var parts = msg.split(/\\n\\n| · /);\n      var en = parts.filter(function (x) { return !GREEK.test(x); }).join(" ");\n      var elx = parts.filter(function (x) { return GREEK.test(x); }).join(" ");\n      if (en && elx) msg = lang === "el" ? elx : en;\n    }\n    return origConfirm(msg);\n  };\n})();\n</script>'
LANG_STYLE = '<style>\n/* EL/EN switch, same σηματάκι as homepage */\n.lang-el { display:none !important; }\nbody.el .lang-el { display:revert !important; }\nbody.el .lang-en { display:none !important; }\n.lang-switch { display:flex; justify-content:flex-end; gap:6px; margin:0 0 14px; }\n.lang-switch button { font:700 .9rem "Barlow",sans-serif; color:#b7c9dc; background:#101c35cc; border:1px solid #49627f; border-radius:999px; padding:6px 16px; cursor:pointer; }\n.lang-switch button[aria-pressed="true"] { color:#06202b; background:#43e4ee; border-color:#43e4ee; }\n</style>'
