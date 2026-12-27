# KEPUB reader fixes

Use the [reader fixtures](reader-fixtures.md) to check their behavior on your firmware.

NickelFix4 corrects defects in Kobo's Qt 5.2 / QtWebKit / Monotype iType reader stack (firmware 4.x): most in text rendering, some in how fast a chapter opens. Each fix has its own configuration switch and checks its required targets. Some fixes share hooks or detours, so a missing target can disable several features. Passing these checks does not prove correct behavior for every font, book, or firmware.

Fixes 1, 2, 6 through 9, 15 and 16 are **PLT hooks** (via NickelHook: it patches a library's `R_ARM_JUMP_SLOT` GOT entries, so it can intercept a *cross-library call* to an exported symbol). The justification fixes 3 and 4 and the letter-spacing fix 5 target functions that are **stripped/inlined** in the shipped binaries, leaving no symbol to hook, so they are applied as **in-memory byte patches** at startup (see [In-memory patching](#in-memory-patching)). Fixes 10 and 11 use a third technique: a short script run in the book's own frame, through the reader's own entry point for that (see [Script in the book's frame](#script-in-the-books-frame)). Nothing is written to any device library on disk; every change is made in the process's memory at boot and is gone when the mod is removed. This is interoperability bugfixing: no Kobo, Qt, or Monotype code is redistributed.

All addresses/offsets below are for the `4.6.2` WebKit/Qt build; the in-memory fixes locate their targets by **pattern**, not by absolute address, so they hold across firmware builds that keep the same instruction sequence.

## Background: two renderers, and why kepub exists

Kobo devices ship with two separate book renderers, and it matters which one is drawing your book.

Plain **epub** files are rendered by Adobe's RMSDK, a licensed third-party engine that Kobo includes for compatibility and for library books with Adobe DRM. Kobo can't do much with it, and it has barely changed in years.

Books from the Kobo store use Kobo's own format instead: **kepub** (typically `*.kepub.epub`), and sideloaded books can be converted to it with a tool like kepubify or Calibre's Kobo plugin. A kepub is an ordinary epub whose HTML has been preprocessed so that every sentence is wrapped in a `<span class="koboSpan">` with its own id. Nickel, the reader application, renders kepubs itself using its built-in browser engine (QtWebKit); a chapter really is a web page. The spans give Nickel stable anchors into the text, and those anchors are what power the kepub reader's nicer experience: precise reading-position tracking, highlights and annotations, footnote popups, reading statistics, and faster page turns.

Kobo’s KEPUB reader uses QtWebKit and Monotype’s iType font rasterizer. NickelFix4 patches this stack. The RMSDK EPUB renderer uses a separate path.

One more piece of context: by default this engine lays text out on WebKit's "simple" path, which is fast but typographically basic. A hidden setting, `webkitTextRendering=optimizeLegibility`, moves it to the "complex" path, which unlocks real OpenType handling: ligatures, proper kerning, and hyphenation. The catch is that several long-standing kepub rendering bugs (broken vertical text, uneven justification) live precisely on that complex path, and they are the reason many readers leave the setting off. Fixes 2, 3, and 4 repair those bugs so the setting becomes safe to turn on; Fixes 1 and 6 apply regardless of it. Fix 5 (letter-spacing) applies wherever a book actually uses `letter-spacing`, which WebKit lays out on the complex path on its own, independent of the setting. Fixes 7 and 12 belong with the first group: `cpsp` is a GPOS feature the complex path applies and the simple path never reaches, and the shaping cost Fix 12 removes is a complex-path cost, so a reader left on the simple path has nothing to gain from either.

Nickel carries no `optimizeLegibility` literal at all: `ReadingSettings::getWebkitTextRendering` reads the setting with `"auto"` as its default and the value is substituted straight into `text-rendering: %1` in the injected stylesheet, so whatever the config says reaches WebKit verbatim.

## In plain language

If you're not a programmer, this section gives you the gist. The rest of the document tells the same story in full technical detail.

**How the Kobo draws a book.** As the background section explains, kepub pages are drawn by the reader's built-in browser engine, and a font renderer turns the letter shapes into pixels. Each fix corrects one specific mistake in that pipeline.

**What "hooking" means.** The mod never edits the Kobo's software on disk. When the reader starts, the mod redirects a few of its internal calls to itself. It works like mail forwarding: a letter sent from one part of the reader to another arrives at the mod first, gets corrected, and is passed on. Remove the mod and the mail goes directly again.

**What an "in-memory patch" is.** Two of the mistakes live in places that can't be intercepted that way. For those, the mod corrects a few bytes in the running copy of the code, the one loaded into memory at boot. The files on disk stay untouched, so every boot starts from the original. The mod also checks that the bytes are exactly what it expects before changing them; if a future firmware changed that code, the fix sits out and nothing is written.

**What "hinting" is (Fix 1).** Fonts can be snapped to the pixel grid to look crisper. Kobo's renderer snaps even fonts that carry no snapping instructions, and its guesswork places some letters a pixel too high or too low. That is the wobble. The fix asks for the letters unsnapped, so every letter lands exactly where the font says it should.

**One sticky note per page (Fix 2).** Every view in the reader (the book page, the dictionary popup, the browser) has a single slot for extra styling instructions. Think of it as one sticky note per view. The reader uses that note for its own instructions, such as your chosen reading font or the dictionary's text size, and the vertical-text fix needs to leave an instruction there too. An earlier version of the fix replaced the whole note, which destroyed whatever was already on it; that is why the dictionary text once turned tiny. The fix now reads the note, adds its one line, and later removes only that line.

**Capitals with too much space after them (Fix 7).** Some fonts include a feature meant for text set in ALL CAPITALS, which adds a little breathing room around each capital. The reader mistakenly uses it for ordinary text too, so a normal word starting with a capital gets an oddly wide gap after that first letter. The fix removes just that one feature from each font as it loads, for any font, so capitals sit normally again; ordinary letter spacing and kerning are left alone.

**Looking at the page before correcting it (Fixes 10 and 11).** Two of the problems can't be described as a styling rule, because the thing that has to be decided isn't written down anywhere in the page. Nothing marks a figure as "the one the author centred", or a letter as "a drop cap and not just an italic word". So for those two, the mod reads the chapter after the reader has laid it out and sets a style on the handful of elements it can identify. It uses the reader's own facility for running a script in a book, the one behind highlights and layout. It only reads the page and adjusts those elements. It adds nothing to the book, sends nothing anywhere, and never touches the book's files.

**Small capitals that are really small capitals (Fix 14).** Some books set names or the first words of a chapter in small capitals. Kobo's reader makes those by shrinking ordinary capitals to 70%, which leaves them thin and cramped beside the text, even when the font has proper small capitals drawn for the job. The fix notices when the font has them and uses those instead, at their real size and with the font's own spacing between them. A font without small capitals is left exactly as before.

**How boot recovery works.** NickelHook renames the plugin out of its load path before installing hooks. After initialization succeeds, it starts a three-second timer to restore the filename. If Nickel exits before that restore, the plugin remains outside its load path on the next boot. A hang during initialization may require a forced restart. The failsafe does not detect errors after the filename is restored. Code patches affect memory, but the mod does write its own config, logs, and recovery markers to disk.

---

## Fix 1: Glyph "wobble" (hinting) · `ntf_no_hinting`

**The bug.** With certain fonts, individual letters drift up or down by a pixel, producing a visibly uneven baseline. The same fonts render cleanly on desktops / KOReader.

**Mechanism.** Kobo's rasterizer, Monotype **iType**, is registered with FreeType as a hinting-capable font driver (its module flags are `0x401` = `FT_MODULE_FONT_DRIVER | DRIVER_HAS_HINTER`). When Nickel loads a glyph *with hinting requested*, which is its default, iType grid-fits the outline. For a glyph carrying **no per-glyph instructions**, iType falls back to its own automatic grid-fitting, snapping the glyph's top to a whole pixel row; that snap is sub-pixel-position-sensitive, so the same letter lands on a different integer height depending on its horizontal position. (`gasp`/`fpgm`/`prep` are not involved; the glyph-load path doesn't read them for uninstructed glyphs.)

The call chain: `QFontEngineFT::loadGlyph` (in Kobo's QPA plugin `libkobo.so`) builds base load flags `0x200`, ORs in the glyph flag `0x8` (→ `0x208`), and calls the imported `FT_Load_Glyph` across the PLT. Inside FreeType, the load-flag mask `0x8002` (`FT_LOAD_NO_AUTOHINT | FT_LOAD_NO_HINTING`) gates whether the driver hints; iType then either auto-gridfits (uninstructed) or runs its bytecode interpreter (instructed).

```
QFontEngineFT::loadGlyph                    (libkobo.so)
  └─▶ FT_Load_Glyph(face, index, 0x208)    ← cross-library PLT call: hooked
        [mod] flags |= FT_LOAD_NO_HINTING (0x2)  →  0x20a
  └─▶ real FT_Load_Glyph
        └─▶ iType: hinting gated off → raw scaled outline, no grid-fit
            snap → a glyph has identical geometry at every position
```

**The fix.** NickelHook hooks `FT_Load_Glyph` in `/usr/local/Kobo/platforms/libkobo.so` and, before the real call, ORs in `FT_LOAD_NO_HINTING` (`0x2`): `0x208` → `0x20a`. iType then emits the raw scaled outline with no grid-fit snap, so every instance of a glyph has identical geometry. The hook is `optional` (a missing/renamed `FT_Load_Glyph` just leaves this fix inert), and an allow-list (`ntf_hinting_allowlist`, matched case-insensitively against `FT_FaceRec::family_name`) exempts families you want natively hinted. This is orthogonal to iType's CSM stem-weighting (the Font Weight control), which is applied via `FT_Set_CSM_Adjustments` *before* the load and is unaffected.

---

## Fix 2: Vertical (tategaki) CJK text · `ntf_vertfix`

**The bug.** With `optimizeLegibility` on (`webkitTextRendering=optimizeLegibility`), vertical Japanese/Chinese books render with the long-vowel mark `ー`, brackets `「」`, and punctuation `、。` horizontal or mislaid.

**Mechanism.** `optimizeLegibility` forces WebKit's **complex text path** (QTextLayout-based), which has no vertical-writing-mode support; WebKit's **simple path** renders tategaki correctly. The only reason a vertical book lands on the broken path is the injected `text-rendering: optimizeLegibility`. The obvious seams can't be used: `KepubBookReader::pageStyleCss` / `setWritingDirection` are C++ *virtual* methods (NickelHook can only patch PLT entries, not vtable slots), and `ReadingSettings::getWebkitTextRendering` is read *once, before* the book's writing mode is parsed, so rewriting its return is futile.

**The fix.** Override `text-rendering` on the *live page* once vertical is known. NickelHook hooks `CustomWebView::setWritingDirection` (`_ZN13CustomWebView19setWritingDirectionE16WritingDirection`, in `libnickel.so.1.0.0`), a PLT-hookable, non-virtual function that fires when a view's writing mode is applied and whose `this` exposes the page. If the direction is vertical, it pushes a **user-origin stylesheet** onto that page's `QWebSettings` via `QWebSettings::setUserStyleSheetUrl` (the settings object reached by calling `CustomWebView::settings`): a base64 `data:` URL of `*{text-rendering:auto !important}`. A user-origin `!important` rule outranks the author's `optimizeLegibility`, so WebKit re-cascades and re-renders on the simple path immediately.

**One slot, many writers.** Each view has one stylesheet URL. Both Nickel and the mod can update it. `WebkitView::addCssToHtml` stores CSS in this slot.

```
WebkitView::addCssToHtml(css)
  └─▶ QWebSettings::setUserStyleSheetUrl(
          CustomWebView::settings(),
          StringUtil::encodeAsUrlData(css, "text/css"))   // → data:text/css;charset=utf-8;base64,…
```

The reader and dictionary can each set their own CSS. The writing direction hook must preserve the stylesheet of the view that triggered it.

```
                      one QUrl per view (the user-stylesheet slot)
                     ┌───────────────────────────────────────────┐
  reader font CSS ──▶│                                           │
  dictionary CSS  ──▶│  data:text/css;charset=utf-8;base64,<b64> │◀── the mod's override
  browser / store ──▶│                                           │
                     └───────────────────────────────────────────┘
                     last write wins: there is no "add one rule"
```

Blindly *clearing* the slot blanked the dictionary (its enlarged-definition CSS vanished, leaving the text unreadably small); blindly *setting* it would wipe the reader's own font CSS and be wiped right back by the next chapter injection.

**Coexistence protocol.** The override travels *inside* whatever the slot holds, so both survive. Nickel and the mod encode the slot in the same `data:text/css;charset=utf-8;base64` shape, so it decodes, edits, and re-encodes losslessly:

| event | slot before | the mod does | slot after |
|---|---|---|---|
| `setWritingDirection(vertical)` | empty | set the pure override | `rule` |
| `setWritingDirection(vertical)` | view's own CSS | decode, merge the rule in | `CSS + rule` |
| CSS injection for a vertical view | anything | append the rule to the CSS in flight | `new CSS + rule` |
| `setWritingDirection(horizontal)` | `CSS + rule` | decode, strip *only its own* rule | `CSS` (or empty) |
| `setWritingDirection(horizontal)` | view's own CSS, no rule | nothing; a foreign slot is never touched | unchanged |

The read-back that drives this (`QWebSettings::userStyleSheetUrl`, dlsym'd) means every decision is made from what the slot *actually* holds, never from remembered state alone. Nickel can temporarily apply a horizontal direction to the reader view during each chapter transition, before the chapter's writing mode is parsed. In a vertical book the rule is therefore stripped and re-merged once per chapter; both operations preserve the slot's other CSS, and the re-merge lands before the vertical mode is applied. The required hooks and lookups must be available before the fix can activate. The vertical enum values (`vertical-rl`, `vertical-lr`) are derived at runtime by calling Nickel's own `writingDirectionFromString` (dlsym'd) rather than hardcoded, so a firmware that renumbers them still works. Every symbol here is `optional`; if one is missing this fix goes inert and the others are unaffected.

---

## Fix 3: Justified text at koboSpan boundaries · `ntf_justify_kospan` (the main justify fix)

**The bug.** In a kepub with justification + `optimizeLegibility` on, justified lines crossing a sentence boundary get a starved space at the boundary while the line's other gaps over-stretch: an uneven line, even in plain text with no special punctuation.

**Mechanism.** kepubify wraps every sentence in its own `<span class="koboSpan">`. On the complex path WebKit draws each span as a **separate justification run** (a separate `QPainter::drawText` → `QScriptLine`). Qt's `QTextEngine::justify` distributes a run's expansion budget only over the index range `[from … from + length − 1]`, but WebCore passes each koboSpan run's **trailing space in `si.trailingSpaces`, *outside* `si.length`**. So the boundary space (the trailing space of one span, mid-line) is never in the justify range, never receives the expansion WebCore already budgeted for it, and stays at natural width; that slack is absorbed by the span's internal spaces instead.

```
one justified line crossing a sentence (koboSpan) boundary:

  [ …end of sentence one.]·[Start of sentence two… ]
  └────── span run A ────┘ └────── span run B ─────┘
                          ^
     the boundary gap is run A's TRAILING space: WebCore hands it to Qt
     in si.trailingSpaces, outside si.length, so justify's range
     [from … from+length−1] never reaches it → it stays natural width
     while run A's inner spaces absorb the stretch budgeted for it
```

**The fix.** Two byte-pairs in `QTextEngine::justify` (`libQtGui.so.4.6.2`) that make the justify range include the trailing space. Both are required (each alone is a no-op), so they're applied **both-or-nothing**:

| site | change | disasm | bytes |
|---|---|---|---|
| A | skip the trailing-trim loop | `bpl.w` → `b.w` | `40 F1 9E 80` → `00 F0 9E B8` |
| B | justify range = length, not length−1 | `subs r3,r4,#1` → `movs r3,r4` | `63 1E` → `23 00` |

Anchors (position-independent, unique in the binary):

- Site A: `15 F8 01 3C D8 06 40 F1 9E 80 04 E0`; edit the 4 bytes at **anchor + 6**.
- Site B: `2C 46 51 E7 63 1E 3B 61 DC D0`; edit the 2 bytes at **anchor + 4**.

The `b.w` in Site A uses the Thumb T4 encoding with S=0 and J1=J2=1 (`f000 b89e`). The `ntf_justify_kospan` switch controls both edits. If either anchor is missing or ambiguous, or the expected bytes differ, the mod skips both. Compare justified spans with single-span, CJK and simple-path text. Check that ligatures remain intact.

---

## Fix 4: Justification around punctuation · `ntf_justify_punct` (secondary)

**The bug.** Justified text can space unevenly around em/en dashes, ellipses, and curly quotes.

**Mechanism.** The device build widened `WebCore::Font::isInterIdeographExpansionTarget` to return `true` for **General Punctuation U+2000–U+206F** (except the hyphens U+2010/U+2011), a range that includes the em dash `, `, en dash `–`, ellipsis `…`, and curly quotes `“ ” ‘ ’`, in addition to the CJK/symbol/fullwidth ranges it's meant for. `canExpandAroundIdeographsInComplexText` is already `true` on the device, so those codepoints get counted as justification-stretch opportunities.

**The fix.** One byte-pair in that function (`libQtWebKit.so.4.6.2`) makes the U+2000–U+206F branch return false. The function is a single out-of-line body; its in-range branch returns "is a target" via `mov r0, r3` (`18 46`), and the patch changes that to `movs r0, #0` (`00 20`). Anchor (the function prologue, the `sub #0x2000 / sub #0x10 / cmp #1 / cmp #0x6f` idiom): `a0 f5 00 52 a2 f1 10 03 01 2b 8c bf 01 23 00 23 6f 2a 88 bf 00 23 0b b1`; edit the 2 bytes at **anchor + 0x18**. Every other range (real CJK, symbols, fullwidth) is untouched. Gated by `ntf_justify_punct`. This is the secondary justify fix; Fix 3 addresses the common visible bug.

---

## Fix 5: Letter-spacing on spaces · `ntf_letterspace_spaces`

**The bug.** CSS `letter-spacing` (tracking) widens the letters of a run but leaves the spaces, and the letter immediately before each space, at their natural width. So any multi-word letter-spaced text (a tracked heading, a styled caption, spaced small-caps) has its letters spread while its words run together. Browsers and the CSS Text spec add the tracking to spaces too.

**Mechanism.** `QTextEngine::shapeText` (`libQtGui.so.4.6.2`) first adds `letterSpacing` to *every* glyph's advance, spaces included. It then runs a separate word/space loop that, for each space glyph, **subtracts** `letterSpacing` back off the space *and* the glyph before it, then adds `wordSpacing` to the space:

```
shapeText: advances_x[i] += letterSpacing   for every glyph i   (spaces included)
then, for each glyph k whose HB_GlyphAttributes.justification is a space:
    advances_x[k]   -= letterSpacing     <- the space loses its tracking
    advances_x[k-1] -= letterSpacing     <- the letter before it loses its tracking
    advances_x[k]   += wordSpacing
```

Kobo’s QtEmbedded build subtracts `letterSpacing` in the space-handling loop. Upstream `QTextEngine::shapeText` adds `wordSpacing` here without subtracting tracking. See the [CSS discussion of tracking spaces](https://github.com/w3c/csswg-drafts/issues/10193). The subtraction leaves the word gaps narrow. Changing the earlier loop that adds tracking would also affect ordinary letters. The fix targets the two subtractions so the space retains its tracking and `wordSpacing` can still apply independently.

**The fix.** Two byte-pairs in that loop (`libQtGui.so.4.6.2`) that `nop.w` the two subtracts, so spaces and the pre-space letter keep the tracking `shapeText` already gave them. `wordSpacing` (added right after) is untouched, and each subtract is `advances -= letterSpacing`, a no-op when there is no letter-spacing, so ordinary text is byte-identical.

| site | change | disasm | bytes |
|---|---|---|---|
| A | space keeps its tracking | `rsb r3,sl,r3` → `nop.w` | `ca eb 03 03` → `af f3 00 80` |
| B | pre-space letter keeps its tracking | `rsbne r5,sl,r5` → `nop.w` | `ca eb 05 05` → `af f3 00 80` |

Anchor (position-independent, unique in the binary), both edits at one site:

- `43 68 18 bf 05 68 ca eb 03 03 18 bf ca eb 05 05 43 60 18 bf 05 60` (22 bytes); edit A at **anchor + 6**, edit B at **anchor + 12**.

The `ntf_letterspace_spaces` switch controls both edits. If the anchor is missing or ambiguous, or the expected bytes differ, the mod skips both. Check that spaces and the letters before them receive the same tracking as other letters. Repeat with tracking disabled.

---

## Fix 6: Reader-font fallback repair · `ntf_kepub_fontfix`

**The bug.** In a kepub book, a chapter's text sometimes renders in the system (fallback) font instead of the chosen reading font, and stays that way on page turns; only changing the font or reopening the book clears it.

**Mechanism.** The reading font is applied as an injected `* { font-family:'<font>' !important; }` rule (`KepubBookReader::pageStyleCss` → `addCssToHtml`), resolved against a `QFontDatabase` application font. If the font isn't ready the instant a chapter first draws, WebKit resolves the family to a substitute. Nothing on a plain page turn re-runs the cascade, so the chapter stays stuck on the fallback.

**The fix.** Re-apply the reader-font rule once per chapter, on an arm/consume rhythm:

```
chapter loads
  ├─▶ WebkitView::addCssToHtml(font CSS)   [hook: ARM: the per-chapter,
  │                                          font-agnostic "fresh chapter drew" signal]
  └─▶ WebkitView::setCurrentPage(n)        [hook: CONSUME: rebuild the font rule
                                             (pageStyleCss) and re-inject it
                                             → WebKit re-resolves the font in place]
page turns within the chapter: nothing armed → nothing done
```

`WebkitView::addCssToHtml` (PLT-hooked, `_ZN10WebkitView12addCssToHtmlE7QString`) fires when a chapter injects its font CSS, which arms the fix; the next `WebkitView::setCurrentPage` (`_ZN10WebkitView14setCurrentPageEi`) consumes it: it calls `KepubBookReader::pageStyleCss` to rebuild the rule and `KepubBookReader::addCssToHtml` (both dlsym'd), which removes the old frame rule (`QWebFrame::removeCSSRule`) and re-sets the page's user stylesheet through the base `WebkitView::addCssToHtml`, so WebKit re-cascades and re-resolves the font in place. This is the same re-inject the reader itself runs on a font size/family change (`applyStyling`), minus the repaginate, so the reading position doesn't move. On an already-correct chapter it renders the identical font and is invisible. A re-entrancy guard keeps the fix's own re-inject from re-arming it, and hooking the `KepubBookReader` constructor (`_ZN15KepubBookReaderC1EP11PluginStateP7QWidget`) resets the per-book state. Every symbol here is `optional`; a missing one sits the fix out. This fix is independent of `optimizeLegibility` and only affects kepub books.

**Identifying the reader view.** The dictionary and notebook also use `WebkitView`. Only the reader’s own view may arm the fix. For each book, the mod checks that the candidate belongs to the live `KepubBookReader` and that its vtable contains the corresponding destructor. A primary base uses `_ZN15KepubBookReaderD1Ev`. A secondary base requires a destructor thunk with the matching pointer adjustment. A thunk at a fixed offset alone cannot identify the view because it may belong to another base. If the check fails, the mod skips the book. In the [reader view example](compatibility.md#reference-builds), `KepubBookReaderBase::locatePages` needs no pointer adjustment. The destructor thunk at `+24` belongs to the base that implements `contentMargins` and `setAutoHighlightStyle`. Using that offset for `WebkitView` would prevent the fix from activating.

---

## Fix 7: Capital spacing (cpsp) · `ntf_cpsp_fix`

**The bug.** Some fonts carry an OpenType `cpsp` (Capital Spacing) feature. It exists to add a little inter-letter room to text set in *all capitals*, and a correct engine applies it only to runs of capitals. Kobo's reader applies it to ordinary mixed-case body text, so every capital is pushed away from the letter after it, leaving a loose gap (the `D` in `Docks` is the giveaway). This is only visible with `optimizeLegibility` on, the path where the reader applies GPOS features at all.

**Mechanism.** With `optimizeLegibility`, Kobo's Qt 5.2 shapes text through its *old* HarfBuzz (`shapeTextWithHarfbuzz`), which applies a font's default-LangSys GPOS features wholesale, with no per-feature curation. `cpsp` is a GPOS single-positioning lookup that adds advance to each capital; because the old shaper enables it unconditionally, it fires on every capital in running text, not just in the all-caps runs it is meant for. (Qt's newer HarfBuzz-NG uses a curated default feature list that excludes `cpsp`, but this firmware defaults to the old shaper.) The feature also can't be gated correctly inside the shaper: `cpsp` and the also-default `case` feature share the same single-positioning code and differ only in data, so there is no per-tag point at which to skip only `cpsp`.

**The fix.** Rather than touch the shaper, drop `cpsp` from the font itself as it loads, which works for any font. `QFontDatabase::addApplicationFont` (PLT-hooked in `libnickel`, `_ZN13QFontDatabase18addApplicationFontERK7QString`) is the call Kobo's `FontManager` uses to register every reader font: core, system, and sideloaded. The hook reads the font file, walks its GPOS `FeatureList`, and for each `cpsp` feature sets that Feature table's `LookupIndexCount` to `0`, so the feature applies no lookups. That is a bounds-checked two-byte edit per feature: no table re-serialization, and `case`, `kern`, and every other feature are left byte-for-byte intact. The edited bytes are then registered with `QFontDatabase::addApplicationFontFromData`. It works because the old shaper reads the default-LangSys features straight from the font, so an empty `cpsp` is simply a no-op.

If the font has no `cpsp` lookup, the file is unreadable, a table is malformed or allocation fails, the hook passes the original file to `addApplicationFont`. Only changed fonts use the in-memory registration path. The hook runs independently of `optimizeLegibility`. To check the visible effect, enable the complex text path and compare capital spacing, kerning and punctuation.

---

## Fix 8: Reader-font family quoting · `ntf_quote_fontfamily`

**The bug.** A reading font whose family name has a whitespace-separated token that starts with a digit (`Source Serif 4`, `Helvetica 75`, `Bitter 24pt`) silently doesn't apply: the text draws in the default font instead, and paging does not fix it. The usual workaround is to rename the font so the number goes away.

**Mechanism.** When Kobo applies your reading font to a kepub, `KepubBookReader::pageStyleCss` builds a rule from a fixed template, `* { font-family: %1 !important; }`, and substitutes the raw family name into `%1` with no quotes. For `Source Serif 4` that yields `font-family: Source Serif 4 !important`, which is invalid CSS: an unquoted `font-family` value is a list of identifiers, and an identifier cannot begin with a digit, so the token `4` is illegal and WebKit drops the whole declaration. The font itself is registered correctly (Kobo loads it into `QFontDatabase` under its true family), so this is purely a quoting oversight. The reader even quotes a hardcoded sibling rule (`rt { font-family: 'Sans-SerifJP' !important; }`) a few bytes away; it just never quotes the dynamic reader rule.

**The fix.** The injected reader CSS flows through `WebkitView::addCssToHtml` (already hooked, `_ZN10WebkitView12addCssToHtmlE7QString`). Before the original runs, the hook scans the stylesheet for each `font-family: <value> !important` declaration and, when the value is not already quoted, wraps it in double quotes, so `Source Serif 4` becomes `"Source Serif 4"` and applies. It leaves already-quoted values alone (so the hardcoded `'Sans-SerifJP'` rule is untouched), skips comma-separated fallback lists and bare CSS generics (`serif`, `sans-serif`, `monospace`, and so on) which have to stay unquoted, and is idempotent. If the toggle is off or nothing matches, the stylesheet passes through byte-for-byte, and the whole pass runs inside the hook's existing exception guard.

---

## Fix 9: kepub page-boundary clipping · `ntf_pagecut_trim`

**The bug.** Depending on the font, the font size and the line spacing, a line of text at a page edge comes out sliced: a page starts with flattened ascenders or a clipped question mark, or ends with cut descenders. The missing ink is not lost. It is painted on the neighbouring page instead, as a thin strip of glyph tops along the bottom of the page before.

**Mechanism.** The kepub reader builds its page table from rectangles for the text runs. `WebkitView::locatePages` collects and sorts them, then chooses a shared boundary for each pair of pages. When two line boxes overlap, Kobo can place that boundary at the end of the earlier box even though the following line has already started. Both pages then paint part of a line which they do not own. At the smallest optional spacing, the overlap also changes Kobo's block handling: ordinary paragraphs and blockquotes can each be pushed onto a separate page.

Shortening overlapping line boxes can remove empty padding, but at tight spacing the overlap can contain visible glyphs. A single rectangular boundary cannot separate two overlapping regions of ink.

**The fix.** Pagination and painting now use separate geometry. The sort hook first keeps the complete line rectangles. It then shortens only the private vector which `locatePages` is about to walk, ending each confirmed line at the next line's start. Kobo still builds the page table, anchors, selections, and saved locations. It now does so without treating the overlap as page content or block overflow.

Painting still uses the complete rectangles. A page renders through the bottom of its last owned real line, even when that extends into the next page's rectangle. The fix checks each page against the viewport height and moves the first real line which cannot fit to the following page. It then uses that new start when checking the next page. This keeps ownership consistent across the book instead of hiding a clipped line during paint. The live painter supplies the exact viewport height after the first render. Until then, the tallest page rectangle is a conservative fallback.

Overlapping paint rectangles need an ownership rule. `WebkitView::pageRect` records the page rectangle. The following `QWebFrame::render` carries a region whose local bounding rectangle matches that page exactly. The fix uses one exact match to identify the reader's frame. Later full paints and partial repaints keep using that proved frame while the same reader is alive. During its render, `QPainter::drawGlyphRun` receives document-space run positions. The page accepts origins from its start up to, but not including, the start of the next page. It rejects the preceding line at the top and the following line at the bottom. Each page therefore paints only the complete lines it owns.

The fix does not read font files, estimate ink bounds, cast Kobo's web-view wrapper to a Qt type, or dereference the captured frame pointer. The boundary guard compares only the line rectangles Kobo already produced. The paint guard compares two public rectangles, then compares the frame pointer by identity. The ownership rule compares the run origin with the corrected page start. A geometry mismatch or invalid run coordinate fails open and paints normally. The whole fix sits out unless all pagination and paint hooks attach, the view is the reader's own view, the writing direction is horizontal, and the call is on the GUI thread.

The correction pass uses the sorted rectangle tops to limit each search. Boundary snapping looks back by the tallest rectangle's height, which includes every box that could end at the boundary and every overlapping peer. Page fitting and render-end calculation inspect only boxes whose tops belong to that page. The geometry guards still make the same decisions. This avoids scanning the whole chapter again for every page.

With verbose logging enabled, the mod reports how many page boundaries moved.

---

## Fix 10: Centred images under a left text alignment · `ntf_center_images`

**The bug.** Set the reader's text alignment to left, or to justified, and a figure the book centred slides to the left margin. Set it back to the publisher's default and the figure is centred again.

**Mechanism.** The alignment setting is applied as an injected rule, `div, p { text-align: <setting> !important; }`. An image alone in a block has no alignment of its own: it is inline content, so the block's `text-align` decides where it sits. The injected rule outranks whatever the book's stylesheet said about that block, so an author's `text-align: center` loses and the image travels left with the text. The book is styled correctly; the reader's own rule is simply too broad.

**The fix.** Put the author's centring back, on the blocks that had it and no others. The script (see [Script in the book's frame](#script-in-the-books-frame)) walks the images in the chapter, climbs out of the koboSpans the reader wraps content in to reach the real block, and requires that block to hold the image and nothing else: one element child, no text. It then asks what the *book* said about that block, reading the matched rules with `getMatchedCSSRules` and skipping the reader's own injected selector. Where the author asked for centre, it centres the image three ways: `text-align: center` on the block, and `display: block` with auto left and right margins on the image itself, each as an inline style with `important` priority.

`text-align` positions inline content. A block image needs automatic side margins to centre it within its parent.

The script runs before the original `KepubBookReaderBase::loadFinished` builds the page table. This lets WebKit reflow the chapter before Nickel chooses page boundaries.

One guard beyond the author's intent: an image that already sits centred is left alone, measured by comparing the gap on each side of the image inside its block and skipping when they match within 2 px. Intent alone is not enough, because when the reader is not overriding the book the image is already where it belongs and rewriting it would reflow the text below it for nothing. An image the author left-aligned, or never styled at all, is left alone; so is one that shares its block with text. Each image is marked once and skipped afterwards.

---

## Fix 11: Oversized drop caps · `ntf_dropcap_fix`

**The bug.** A large opening letter in an inline `<span>` can increase the height of the first line and push the next line down.

**Mechanism.** A drop cap done this way is ordinary inline text at several times the body size, so it takes part in its line box, and a line box grows to fit the tallest inline box on the line. Only the first line is affected, which is what makes the gap read as a mistake rather than as the design.

**The fix.** The span is clamped to `display: inline-block` with a height and a line-height of one em, which takes it out of the line-box maximum while leaving the text wrap alone. Floating it would work too, but a float indents the lines beside it and changes the design the author chose. The script only touches a paragraph's first element child, a `span` that is not a koboSpan, holding at most two characters, whose computed font size is more than 1.6 times the paragraph's.

**Floated and positioned initials.** A floated initial sits outside normal line layout. Constraining its height can collapse the float and let the next line overlap the letter. The script skips floated and positioned elements.

**When to adjust the initial.** Changing the height of the first line after pagination can leave the page table out of date. The chapter-load sequence explains why a change in `addCssToHtml` can come too late.

```
WebkitView::webkitViewLoadFinished
KepubBookReaderBase::loadFinished
WebkitView::locatePages
WebkitView::sortRectsByStart
WebkitView::addCssToHtml
```

The script adjusts the initial before the original `loadFinished` calls `locatePages`. Check the first line when navigating backwards into the chapter.

---

## Fix 12: Slow chapter opening · `ntf_fast_shaping`

**The bug.** Opening a long chapter can stall while `QTextEngine::shapeText` repeatedly searches the font’s GPOS coverage tables.

**Two causes, and each one hides the other.**

*Shaper selection.* `libQtGui` uses an internal flag to select `QTextEngine::shapeTextWithHarfbuzz` or `QTextEngine::shapeTextWithHarfbuzzNG`. The legacy shaper applies a font’s default language system GPOS features even when the text does not need them. This also explains the capital spacing problem in Fix 7.

*Nothing caches a shaped run.* HarfBuzz caches its shape *plan*, the compiled set of lookups for a face and feature set, but never its output, and it cannot: the caller owns the buffer and may vary features per call. WebKit's word-level width cache only covers its simple path, and any font with GPOS takes the complex path. Qt does not cache either. So every occurrence of a word is shaped again from scratch.

**The fix.** Select HarfBuzz NG when the compatibility checks pass and cache repeated runs for the selected shaper.

The flag is a stripped local static reached through the GOT, so there is no symbol to resolve and its offset can change with firmware. `QTextEngine::shapeText` is exported, though, and reads the flag in the clear, so the mod disassembles its own instructions to find it:

```
ldr  r3, [pc, #N]     <- N indexes a literal holding the flag's GOT offset
ldr  r2, [r7, #M]     <- the GOT base, saved in the prologue
ldr  r3, [r2, r3]     <- &useHarfbuzzNG
ldrb r3, [r3, #0]
cmp  r3, #0
```

NickelFix checks the complete inspected prologue, including the GOT spill, and the contiguous selector sequence with a reload from the same stack slot. It matches on Thumb instruction boundaries. The computed GOT must match the module’s actual GOT, every read must stay within readable module mappings, and the selector must be writable, non-executable data containing zero or one. Missing or ambiguous matches leave shaping unchanged.

For non-design metrics, old HarfBuzz rounds GPOS advance adjustments before adding them to the font's base advances. NG leaves these adjustments fractional. Qt then floors each absolute glyph position when drawing, so the same word can have different one-pixel gaps at different horizontal positions. The mod applies the old adjustment rounding to NG runs with advancing glyphs and no positioning offsets. It preserves the base metrics, design metrics, glyph IDs and clusters. Runs with attached marks, offsets, vertical advances or right-to-left text keep their original positioning.

The cache then detours the selected shaper's prologue. On a miss it runs the shaper and the mod's justification and small-caps processing, then records the result; on a hit it replays that result. Replay is intended to preserve glyphs and positions for the same inputs. The [ARM regression suite](https://github.com/nicoverbruggen/NickelTypeFix/tree/72c2bfe1742bb635d2988edceaea73257dd292a5/test/rendering/README.md) compares cached and uncached results separately under each shaper; it does not establish equivalence between the two shapers. The key includes the font definition and engine type, text, kerning flag, paragraph direction, script, sub-font index, item boundaries, small-caps state, and design-metrics mode. Using the font definition rather than an engine pointer avoids confusing a reused allocation with its previous font. A lock guards the table because multiple threads can shape text. Records are capped, items longer than 96 characters are not cached, and a replay is skipped when the glyph buffer has no room.

**Repeated line preparation.** Once shaping is cheap, Qt's surrounding layout work becomes visible. `QTextLine::cursorToX` calls `QTextEngine::shapeLine` for each measured position. That function visits every text item on the line and accumulates its width even when all its glyphs are already ready. In Qt 5.2, that width serves only to calculate tab stops. Ordinary ready items do no work in `shapeText`.

The mod detours `shapeLine` and returns immediately when every item in the line already has glyphs and none is a tab or inline object. Tabs still need width calculation, and objects can resize during preparation, so both keep the original path. It checks the current items on every call and retains no layout pointer or readiness result. This shortcut uses the existing `ntf_fast_shaping` switch, works with either shaper, and sits out independently if its symbol or detour is unavailable. The ARM tests compare wrapping, metrics, cursor positions, and pixels before and after installing it under both shapers.

**One thing the newer shaper does not do.** `shapeTextWithHarfbuzzNG` fills in each glyph's cluster start but never its justification class, while the older path hands the whole attributes array to HarfBuzz, which sets both. `QTextEngine::justify` builds its distribution points from exactly that field, so under the newer shaper it finds none inside a text run. The line still reaches the margin, because the layout stretches the gaps *between* runs. But in a kepub every sentence is its own `koboSpan`, so all of the stretch lands on the spaces after full stops while ordinary word spaces stay tight.

The detour therefore marks a space glyph as a justification point after the real shaper runs, which is what the older shaper's HarfBuzz did. Only glyphs the shaper left unclassified are touched, so the older path and Arabic runs, which use their own classes, are never disturbed. It runs on every path that reaches the real shaper, not only where the cache records, because items too long to cache and items with no room to replay into would otherwise keep the empty classes. And if the engine is switched but the detour cannot be installed, the switch is undone rather than left running, since that combination would break justified text with nothing to report it.

**Font dropdown repair.** The NG flag also changes Qt's text itemization outside WebKit. With the stock shaper, a Latin font name such as `KF Libron` is one item. NG separates the words and space. Qt's rich-text font-engine cache keeps only the last item, matched by position, length and script. After Nickel destroys the menu rows and unregisters their fonts, the single-item label can retain its font engine. The multi-item label needs another font lookup during repaint and resolves to a fallback. Reloading the font does not clear the fallback retained by the label's text format.

The mod captures the selected label's pixels immediately after Nickel changes its HTML through the `QLabel::setText` import, while the preview font is still registered. A temporary event filter paints those pixels through menu cleanup, so the missing font cannot flash on screen. After `adjustFontFamily` returns, when Nickel has reloaded the chosen font, the mod removes the filter and rebuilds the label. It matches the family and the `fontFaceComboBox` ancestor and excludes popup rows. A changed label text bypasses the saved image; hiding, resizing, or restyling the label discards it. The label owns the filter, so destruction also releases it. No extra delayed timer or private widget offsets are used. NG stays enabled by default. If either hook is unavailable, the mod keeps the stock shaper and can still cache its output. The repair addresses this font-lifetime case; it is not a general guarantee that NG leaves all Nickel UI rendering unchanged.

Compare cached and uncached rendering with the same shaper. Check line breaks, glyph positions and page boundaries. Measure chapter opening separately from relayout because opening a book also involves parsing, database access and font registration.

**Vertical font compatibility.** Kobo's simple text path calls `QRawFont::hasVerticalGlyphs` and `QRawFont::substituteWithVerticalVariants` through WebKit's PLT. Both pass the engine's HarfBuzz face to Kobo's vertical-font plugin, which expects a legacy `HB_FaceRec`. The process-wide NG flag changes that shared face slot to an incompatible `hb_face_t`. The resulting mismatch breaks vertical substitutions even after Fix 2 selects the simple path.

The mod hooks those two calls and supplies a separate legacy face built from the same font tables. Qt keeps its NG face and selector unchanged. Each thread retains up to eight legacy faces, with a `QRawFont` keeping each engine alive until its legacy face is freed. If a font or plugin is unavailable, the adapter leaves glyphs unchanged. If either hook or any required face-management symbol is missing at startup, fast shaping keeps the stock shaper and can still cache it.

**Other fixes.** Fixes 3, 5 and 7 stay in place and keep working, since they act on `justify` and on font files rather than on the shaper, and they are what the reader falls back to if this fix sits out.

## Fix 13: Long chapters laid out twice · `ntf_skip_parse_layout`

**The bug.** A kepub chapter that takes more than a quarter second to parse is laid out twice, and the first layout is discarded before anything reaches the screen.

**The cause.** WebCore's `FrameView` keeps a layout timer. Its threshold, `cLayoutScheduleThreshold`, is 250 ms: once the parse has been running that long, `Document::minimumLayoutDelay()` returns 0 and every later `scheduleRelayout` arms the timer with no delay at all. The timer fires while the parser is still working, lays out the part of the document that exists, and that is WebKit's progressive rendering. It is what lets a slow-loading web page show its first paragraphs before the rest arrives. When the parse then ends, `XMLDocumentParser::end` reconstructs the `StyleResolver`, which invalidates the whole render tree, and the document is laid out again from nothing.

Nickel loads the local chapter through `EpubNetworkAccessManager` and waits for `loadFinished` before painting it. The intermediate layout adds work without displaying text.

**The fix.** `FrameView::scheduleRelayout` is made a no-op, but only between `KepubBookReaderBase::startChapterLoad` and `loadFinished`. Only the timer is suppressed. Forced layouts still run, including the one at parse end, which is a direct call rather than a timer fire. Outside that window the real function runs untouched, so resizes, settings changes and everything after the load behave exactly as stock.

Compare the page table and rendered text with the fix enabled and disabled. Use both long chapters and short ones that finish before the layout timer fires.

**Safety.** `libQtWebKit` on the device is stripped, so there is no symbol to resolve. The function is located by a 12-byte prologue signature and the fix sits out unless that matches exactly once inside the library. The window closes three ways: at `loadFinished`, at the reader's destructor, and at a 30-second wall-clock bound. A load that never finishes therefore cannot leave the layout timer suppressed for the rest of the session.

## Fix 14: Real small caps · `ntf_smallcaps`

**The bug.** A book that asks for `font-variant: small-caps` gets capitals shrunk to 70%, whatever the font carries. Standard Ebooks sets names, chapter openings and headings that way, so on this reader every one of them comes out thin, the height of an `x`, and tighter than the text around it. A font with its own small caps (an OpenType `smcp` feature) is loaded and its small caps ignored.

**The cause.** Two layers, both in the Qt 5.2.1 sources that match the device libraries. WebKit's Qt port hands a small caps run to `QTextLayout` with `QFont::SmallCaps` set on the format (`FontQt.cpp:257`) and does nothing else about it. Qt's text engine then splits the run so each lowercase stretch becomes a `SmallCaps` item (`qtextengine.cpp:211`), uppercases the text before shaping (`qtextengine.cpp:890`), and resolves the item to a font engine cloned at `smallCapsFraction`, which is `0.7f` (`qtextengine.cpp:68`, `:1885`). HarfBuzz is asked for `kern` and nothing else (`qtextengine.cpp:1126`). `font-feature-settings` is parsed by WebCore, but the Qt port never reads it, and Qt 5.2 has no API for font features, so no stylesheet can reach `smcp`. On the simple path (no `optimizeLegibility`) WebCore does the same shrinking itself, at `smallCapsFontSizeMultiplier = 0.7f` (`SimpleFontData.cpp:45`), without ever shaping.

**The fix.** Two seams, both required.

`QTextEngine::fontEngine` is exported, and it is the one place every consumer of an item's engine goes through: the shaper, the metrics and the draw. Its detour asks the original for the engine of the same item with the small caps flag cleared, which is the full-size engine, and returns that when the font has `smcp`. Ascent and descent are computed from the full-size engine in both branches of the original, so they are unchanged. A font without `smcp` gets the stock scaled engine and nothing else in this fix runs for it.

The second seam is the shaper detour fix 12 already installs. It receives the uppercased copy of the text, but the item's real lowercase text is still in the engine's layout data at the item's position. For a small caps item it shapes that text through the real shaper instead, then substitutes each glyph through the font's own `smcp` single-substitution table, asks the engine for the new glyphs' advances, and re-applies the font's `kern` pair adjustments between adjacent small caps, scaled to the pixel size. Ligatures the shaper formed in the lowercase text (`office`, `affix`) are opened back into their components from the font's `liga` and `clig` tables first, because a ligature has no small cap form. The small caps flag is part of fix 12's cache key, so a replayed run carries the substituted glyphs. With fix 12 turned off the shaper detour is installed on its own, keeping no records, so this fix does not depend on the faster shaper.

Qt maps uppercase text to glyph IDs before calling either shaper. For a multi-font engine, old HarfBuzz reuses those IDs even when given lowercase text. The fix maps lowercase text through the primary font and replaces only glyph IDs assigned to that font. Fallback glyphs, font boundaries, and line metrics stay as Qt prepared them. A letter missing from the primary font keeps its existing glyph. Mapping uses a temporary buffer so a failed conversion leaves Qt's input intact.

Everything is read from the font's own GSUB and GPOS tables through the engine's sfnt access (`QFontEngine::getSfntTable`), keyed by face rather than by size, so a scaled clone resolves to the same record as the engine it was cloned from. No file is opened and no family name is matched. The reader is not HarfBuzz: it handles Coverage formats 1 and 2, ClassDef formats 1 and 2, single substitution formats 1 and 2, ligature substitution format 1, pair adjustment formats 1 and 2, and Extension lookups, which is what small caps in a book need. A run in a right-to-left context, a glyph from a fallback face, or a glyph the font has no small cap for is left as the shaper produced it.

**What it does not do.** It only runs on the complex path, so it needs `optimizeLegibility` like fixes 3, 7 and 12; on the simple path WebCore shrinks the capitals itself before any shaper is involved. It does not synthesize small caps for a font that has none. `c2sc` (capitals to small caps) is not applied, because Qt only flags lowercase stretches and leaves capitals in a small caps run as capitals, which is what `font-variant: small-caps` means.

**Safety.** The `fontEngine` detour is installed only after the shaper detour is confirmed running; the detour on its own would shape the uppercased text at full size, which is full capitals. A prologue that cannot be relocated sits the fix out with a log line. Every table read is bounds-checked and a malformed table reads as "no small caps", which is the stock outcome. The cache keeps the 32 most recently used font records. Each render holds a shared reference to its record, so eviction does not invalidate data another thread is using. An evicted record is freed after its final reader finishes; revisiting that font rebuilds its record.

## Fix 15: Pauses between EPUB chunks · `ntf_fast_epub_delivery`

Nickel's `EpubNetworkReply` delivers a local chapter to WebKit in chunks. In the [chapter delivery example](compatibility.md#reference-builds), the first read can return 4 KiB, followed by 48 KiB chunks with a 100 ms timer between them. The reader also has a path that uses larger chunks without a delay when advancing toward a saved position.

The fix hooks Nickel's import of `QTimer::singleShotImpl`. During a tracked chapter load, it changes a 100 ms interval to zero only when the receiver's exact Qt class is `EpubNetworkReply`. Qt still queues the original callback with the same receiver and timer type. It retains callback order, cancellation on receiver destruction, and the original chunk contents and sizes. Other classes, intervals, and calls outside the load window pass through. This does not depend on the shaper or `optimizeLegibility`.

The existing chapter-start and load-finished hooks bound the window. Reader destruction closes it, and the existing 30-second limit prevents an unfinished load from keeping it active indefinitely. The feature has its own switch and requires the timer import plus both load hooks. Missing hooks leave the original delays in place. The ARM test checks interval guards, asynchronous execution, callback order, and receiver destruction.

## Fix 16: Linked SVG images · `ntf_svg_images`

Nickel can turn a linked SVG into a bitmap before scaling it up. The [hook](../src/nickel-qt5/kepub-reader/svg_images.cc) skips Kobo's image decoder for `image/svg+xml` at the [verified prefix check](../src/nickel-qt5/kepub-reader/svg_images.h) in `EpubNetworkReply`. WebKit receives the original SVG and draws it at the [displayed size](comparisons.md#fix-16-linked-svg-images).

## Script in the book's frame

Fixes 10 and 11 can't be written as a CSS rule, because what has to be decided is not selectable. No selector asks whether the author centred *this* figure, or whether *this* span is a drop cap rather than an italic phrase. Both questions are answerable by looking at the laid-out document, so the mod looks. This is a third technique alongside the PLT hooks and the byte patches, and it is worth knowing that the mod can run script inside book content.

**How.** Nickel has its own entry point for running script in a book's frame, `WebkitView::evaluateJavaScriptWithBrokenness` (resolved with `nh_dlsym`, `_ZN10WebkitView32evaluateJavaScriptWithBrokennessE7QString`), and the reader itself uses it for highlights and layout. The mod builds one short script per pass and runs it through that. The symbol is `optional`; on a firmware without it, both fixes sit out. It returns a `QVariant` by value, which the call site in `WebkitView::forceLayout` (`0x00bcada4`) confirms: `r0` is the struct-return pointer, `r1` is `this`, and the caller destroys the result afterwards.

**When.** The script runs at the start of the `KepubBookReaderBase::loadFinished` hook. The order depends on what triggered pagination.

- **Chapter load:** `loadFinished` -> `locatePages` -> `addCssToHtml`.
- **Settings change or resize:** `addCssToHtml` -> `locatePages`, with no `loadFinished` at all.

Running only from `loadFinished` covers the settings change too, because of what the script writes. It sets inline styles on elements in the live DOM and marks them, and a settings change re-paginates the same document without reloading it, so those styles and marks are still there and still apply at the new font size. The correction survives; it does not need re-applying. Putting a corrective pass back on the CSS seam would reintroduce exactly the bug above, since both fixes now change vertical layout.

**What it does.** It reads the chapter and sets inline styles on the elements it can identify: `text-align` on a block holding a centred image, `display` and auto side margins on the image itself, and `display`, `height` and `line-height` on a drop-cap span. That is all it writes. It adds no elements, reads nothing from outside the page, sends nothing anywhere, and never touches the book's files on disk. It still has to be idempotent, because a chapter can be loaded more than once in a session: it marks each element it touches with a `data-ntf` attribute, skips a marked element next time, and returns immediately when there is nothing to do. No script is built or run when both fixes are off.

One WebKit detail matters. A style write only marks the render tree dirty; geometry is recomputed later, and pagination reads the tree straight after this call. The script therefore reads `document.body.offsetHeight` to force the recompute synchronously, but only when it actually changed something, so the common no-op pass costs nothing.

**Gates.** The pass runs on the reader's own view (the same identity proof Fix 6 uses), on the GUI thread, and only with the symbol resolved. The whole call sits inside an exception guard: an error skips that one update and logs a line, rather than propagating into Nickel.

---

## In-memory patching

Fixes 3, 4, and 5 target functions with no exported symbol, so they can't use `nh_hook`/`nh_dlsym`. Instead, at NickelHook `init` the mod:

1. **Locates the loaded library** with `dl_iterate_phdr`, matching the object by name (e.g. contains `Gui`, or `WebKit` but not `Widgets`) and taking its executable `PT_LOAD` segment. If the lib isn't mapped yet it is `dlopen`'d first.
2. **Pattern-scans** that segment for the fix's position-independent **anchor** byte sequence, accumulating matches across all matching objects.
3. **Verifies** the exact expected original bytes at `match + offset` (and treats an already-patched site as done).
4. **Writes** the patch: require the 2- or 4-byte Thumb instruction to be naturally aligned, temporarily add write permission while keeping the page executable, replace it with one atomic store, verify the bytes, flush the instruction cache, and restore the segment's original permissions. Nickel already has several threads at plugin initialization, so keeping execute permission avoids faulting an unrelated function which happens to share the page; the atomic store prevents a partially written instruction from being observed if a target is reached unexpectedly.

A fix's edits are all located and verified before *any* is written (both-or-nothing). Anything unexpected (pattern not found, more than one match, or wrong bytes) makes that fix log and leave the library untouched. If a write fails, every changed site is rolled back and verified; an unverifiable rollback invokes the firmware's normal reboot command while NickelHook's boot failsafe is still armed, with the kernel reboot syscall as a fallback.

## Function detour installation

The shaper, `QTextEngine::fontEngine`, and `FrameView::scheduleRelayout` use the shared installer in `src/nickel-qt5/kepub-reader/detour.cc`. The first two resolve exported symbols; the third uses the checked WebKit prologue anchor. These replace the function entry itself, so calls within a library also pass through the mod. The shaper and font-engine detours can therefore affect Qt UI text as well as book text.

The installer reads `/proc/self/maps` to validate the actual mapping and permissions before reading the prologue. It requires readable, executable, non-writable code, word alignment, and a complete target page range within one mapping. It accepts only inspected eight-byte prologues with position-independent instructions. A changed or unsupported prologue leaves the detour inactive. It is not a general Thumb relocator.

The trampoline is allocated writable without execute permission. It contains the displaced instructions, a NOP when needed to align the literal load, and an absolute Thumb jump back to the first undisplaced instruction. Its bytes are checked and its permissions become read-only and executable before the target can reach it. The installer rechecks the original entry, temporarily makes its pages writable while preserving execute permission, writes the two aligned words of the jump, verifies them, and restores the original permissions.

A failure after changing the entry restores the saved instructions and verifies both bytes and permissions before clearing the original-function pointer and releasing the trampoline. If recovery cannot be verified, the shared byte-patch failure handler requests a reboot before NickelHook can disarm its boot failsafe. A successful trampoline remains mapped for the process lifetime.

This runs only inside `ntf_init`. The two word stores do not make the eight-byte jump atomic, and the installer does not stop other threads. No thread may execute the target while it is being replaced. Mapping checks also assume another patcher does not concurrently unmap or change the target. Keeping unrelated code on the page executable does not remove those requirements.

The upstream [detour suite](https://github.com/nicoverbruggen/NickelTypeFix/tree/72c2bfe1742bb635d2988edceaea73257dd292a5/test/detour/) exercises mapping boundaries, instruction boundaries, repeated installation, permission restoration, and injected write and recovery failures on Linux. When compiled for ARM, it also executes a synthetic Thumb function through the replacement and through its original trampoline. This does not prove startup timing or instruction compatibility on every device.

## Firmware tolerance & safety

- Fixes 3, 4 and 5 locate their targets by instruction pattern. The [letter-spacing example](compatibility.md#reference-builds) shows how the address changes between builds. If a target is missing or ambiguous, the corresponding fix stays inactive.
- The hooks and lookups (Fixes 1, 2, and 6 through 11) bind exact symbols and are `optional`; a rename makes that fix inert and leaves the rest running.
- These reader fixes are included only in NickelFix4.
- A healthy boot logs the firmware, build identity, and feature status. Detected installation failures, safety trips, and config errors are logged regardless of the verbosity setting. A config mistake also enables verbose logging for that boot. Set `ntf_log:1` for per-fix traces; an active status reports installation readiness, not proof of correct rendering.
- Nothing is written to any device library on disk; a boot without the mod is stock.
