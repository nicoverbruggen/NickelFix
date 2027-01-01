# NickelFix

NickelFix fixes bugs and performance issues in stock Nickel on Kobo and Nickel-based Tolino eReaders. Each fix can be turned off separately. NickelFix checks compatibility at startup and automatically skips fixes that fail these checks.

> [!IMPORTANT]
> **NickelFix4 replaces NickelTypeFix.** Install the complete package to replace the old plugin and keep its settings.

![On compatible devices, Adaptive Standby in NickelFix4 and NickelFix6 can help extend battery life by letting the reader sleep sooner between page turns. NickelFix4 improves KEPUB layout, chapter loading and Wi-Fi idle behavior. NickelFix6 improves font weight and previews. On supported Kobo firmware, both can display embedded JPEG and self-contained SVG artwork in more sideloaded EPUBs, preserve library covers, rescan books and refresh EPUB artwork.](doc/images/nickelfix-overview.svg)

[For Kobo engineers](doc/kobo-engineering.md) · [Installation](#installation) · [Fixes](#fixes) · [Configuration](doc/configuration.md) · [KEPUB comparisons](doc/comparisons.md) · [Compatibility](doc/compatibility.md)

## Installation

Check the [minimum firmware and fix coverage](doc/compatibility.md) before installing. Choose the archive for your firmware line.

| Firmware | Mod | Package |
| --- | --- | --- |
| Kobo 4.x (Qt5) | NickelFix4 | `KoboRoot.tgz` |
| Kobo 5.x and 6.x, [Nickel-based Tolino 5.x](#tolino-compatibility) (Qt6) | NickelFix6 | `Kobo.tgz` |

Copy the matching archive into your eReader's `.kobo` folder, eject it, and let the device install the update. Do not rename an archive to install it on a different firmware generation. Configuration and logs live in `.adds/nickel-fix/`.

### Replacing NickelTypeFix

Install the full `KoboRoot.tgz` package so NickelFix4 cleanly replaces NickelTypeFix (don't copy the library file manually). Your `.adds/nickel-type-fix/` folder stays intact, and you can copy any `ntf_*` settings you want to keep into `.adds/nickel-fix/config` (see [migrating from NickelTypeFix](doc/configuration.md#migrating-from-nickeltypefix)).

### Uninstalling

Create `.adds/nickel-fix/uninstall-now`, or delete `.adds/nickel-fix/uninstall`, then restart Nickel. Uninstalling NickelFix does not reinstall NickelTypeFix.

## Fixes

### NickelFix4 and NickelFix6

#### Sideloaded EPUB covers

Nickel sometimes uses the first page of an EPUB as its cover, giving you a plain title page or a small image surrounded by white space. On compatible firmware, NickelFix can use the book’s embedded JPEG or SVG cover instead. It recognizes both EPUB 3 and older cover metadata. See [supported covers and limits](doc/configuration.md#sideloaded-epub-covers).

New books use the cover automatically. To refresh existing sideloaded EPUBs on internal storage, open **My Books → Books → ⋯ → Regenerate EPUB covers**. This can take a while. You can use the reader again when the progress dialog closes. Cancel stops the pass and keeps completed covers. Your books, KEPUBs, purchases and library loans stay untouched.

##### Standard Ebooks on Kobo OS 4

Both screenshots show the same eight EPUBs from [Standard Ebooks](https://standardebooks.org/) on a Clara BW. Stock Nickel shows their title pages. After regenerating covers with NickelFix4, My Books shows the cover art embedded in each EPUB.

| Before | After |
|---|---|
| <img src="doc/images/screenshots/epub-covers-broken.png" alt="My Books showing eight plain title pages as covers, starting with The Adventures of Sherlock Holmes" width="375"> | <img src="doc/images/screenshots/epub-covers-correct.png" alt="The same eight books in the same order with their illustrated Standard Ebooks covers" width="375"> |

##### The Stormlight Archive on Kobo OS 6

In this Clara BW example, Kobo OS 6 shows the correct artwork when you add these books, but rebuilding missing thumbnails can render the cover page with its margins (see *The Way of Kings* in the bottom row). These four Brandon Sanderson EPUBs use legacy cover metadata; NickelFix6 reads it and restores the original artwork.

| Rebuilt without legacy cover support | Rebuilt with NickelFix6 |
|---|---|
| <img src="doc/images/screenshots/stormlight-covers-before.png" alt="My Books with a small cover for The Way of Kings inside a large white frame" width="375"> | <img src="doc/images/screenshots/stormlight-covers-after.png" alt="The same eight books with the four Stormlight Archive covers at their full height" width="375"> |

#### Library covers

- **Saved store covers:** Saves store covers downloaded on Home and My Books to the device so they don't disappear after a restart.
- **Missing cover fallback:** Keeps showing a book's previous cover when a sync changes it, until Nickel finishes downloading the replacement.

See [library cover details](doc/configuration.md#library-covers) for cache limits, caveats and log messages.

#### Rescan books

On compatible firmware, open **My Books → Books → ⋯ → Rescan books** to import books copied to the reader without a USB reconnect. This works independently of EPUB cover correction and does not clear the thumbnail cache.

#### Adaptive Standby

After a page turn, the display can still be busy when Nickel first tries to put your Kobo to sleep. If the display blocks that attempt, the reader can stay awake until Nickel checks again. By delaying the first check just enough for the display to finish, NickelFix can help your Kobo **sleep sooner between page turns** and save battery power. The benefit is greatest when the display frequently blocks standby. If your Kobo already sleeps on the first try, you may see little difference.

NickelFix learns from the display and successful sleep periods, so you don't need to turn pages at a steady pace. It gradually shortens the delay after repeated successful sleeps and gives the display more time if it blocks standby. Once the timing settles, NickelFix keeps monitoring it and adjusts again if needed.

NickelFix detects [compatible display drivers and timers](doc/compatibility.md#standby-timing) automatically. Nickel still decides whether to sleep. If NickelFix can't verify the timing or loses reliable feedback, Nickel uses its normal schedule. See [how Adaptive Standby works](doc/kobo-engineering.md#standby-timing) for technical details.

### NickelFix battery life case study

We compared two eight-hour reading sessions on the same Kobo Libra 2. The reader used **16.3% less charge** with NickelFix installed. Adaptive Standby, changes to idle touch handling and faster chapter loading could all have contributed. We tested NickelFix as a whole, so we can't separate their effects. Savings will vary by device, settings and reading habits.

<p align="center">
  <a href="doc/images/libra-2-nickelfix.svg">
    <img src="doc/images/libra-2-nickelfix.svg" width="600" alt="The Libra 2 used 380 mAh with stock Nickel and 318 mAh with NickelFix at 30% frontlight. NickelFix used less charge in every hour and increased time asleep from 67.3% to 78.9%.">
  </a>
</p>

### NickelFix4 (Kobo 4.x / Qt5)

- **KEPUB highlights:** If you drag the selection handle into the gap before a scene divider, the highlight stops at the selected text. Previously saved highlights stay unchanged.
- **KEPUB reader:** Sixteen fixes, including sharper SVG images, cleaner letter rendering, corrected justification and vertical CJK text, real small caps, fixed drop caps and faster chapter loading. See the [reader comparisons](doc/comparisons.md), [KEPUB reader guide](doc/kepub-reader.md) and [renderer flags](doc/configuration.md#nickelfix4-kepub-reader-flags).
- **Wi-Fi idle timeout:** Lets Wi-Fi turn off after 2 minutes of inactivity instead of 15 minutes when Bluetooth is off, without interrupting an active sync.
- **Wishlist sync:** Skips unused price lookups during wishlist cleanup so syncing a large wishlist doesn't waste memory or leave background tasks running after sync finishes.
- **Idle tap timers:** Only checks for long presses when you're touching the screen, instead of checking every 100 ms while the screen is idle.
- Opens **My Books** faster in cover view on compatible Kobo 4.x firmware. See [My Books grid setup](doc/configuration.md#my-books-grid-setup).

#### Sharper SVG images in KEPUBs

NickelFix4 draws linked SVGs at their displayed size so fine lines stay sharp when enlarged.

| Before | After |
|---|---|
| <img src="doc/images/screenshots/kepub-svg-before.png" alt="Blurry compass rose with gray bars on either side" width="375"> | <img src="doc/images/screenshots/kepub-svg-after.png" alt="Sharp compass rose with distinct tick marks and three fine lines on either side" width="375"> |

### NickelFix6 (Kobo/Tolino 5.x–6.x / Qt6)

- On affected Kobo Clara BW (P365) readers, the frontlight can turn yellow or go dark at 100%. NickelFix6 keeps the slider at 100% and sends the driver the last calibrated brightness level. See [affected builds](doc/compatibility.md#clara-bw-frontlight).
- **Reader weight and font previews:** Makes the Weight slider thicken text smoothly without switching to a bold font (keeping bold and italic text in the book intact), updates the Before/After preview to match, and fixes font previews in the font menu.
- **Typography:** Disables font hinting in the book reader for cleaner text (leaving menus untouched) and fixes uneven first-line spacing around large drop caps.

See [NickelFix6 details](doc/configuration.md#nickelfix6-reader-weight-and-font-previews) for how the weight slider works and its configuration flags. The [engineering guide for Rakuten Kobo](doc/kobo-engineering.md) covers root causes and source-level proposals for every fix.

## Configuration

Edit `.adds/nickel-fix/config` (`key:value`, one per line) and restart Nickel. Compatible fixes are enabled by default. Set `nf_enabled:0` to disable everything.

See the [configuration and fix reference](doc/configuration.md) for every flag, startup log checks and how to enable Kobo's [`optimizeLegibility`](doc/configuration.md#enabling-optimizelegibility) setting on Kobo 4.x.

## Compatibility

Packages target firmware generations, not device models. At startup, NickelFix checks the parts of Nickel that each fix uses. If a check fails, the fixes that need that part stay off. For example, a change to the EPUB cover worker can hide Regenerate EPUB covers while leaving Rescan books available. Check `.adds/nickel-fix/nickel-fix.log` after firmware updates.

See [which fixes apply to your reader](doc/compatibility.md#fix-coverage) for hardware requirements, differences between firmware lines and limits on older readers.

See the [validation guide](doc/validation.md#compatibility-checks) for compatibility check details, NickelHook's boot failsafe and device acceptance tests.

### Tolino compatibility

Nickel-based Tolino 5.x uses Qt6 and takes NickelFix6. Android-based Tolino devices are not supported. Tolino uses a different cover cache. NickelFix leaves Tolino covers to Nickel. Rescan books and the reader fixes have separate compatibility checks.

## Documentation

- [Configuration and fix reference](doc/configuration.md): all config flags, `optimizeLegibility`, migration notes and per-fix details.
- [KEPUB reader comparisons](doc/comparisons.md) show typography and SVG images before and after the fixes.
- [KEPUB reader fixes](doc/kepub-reader.md): technical breakdown of the Qt5 KEPUB renderer patches.
- [Reader fixtures](doc/reader-fixtures.md): how to reproduce KEPUB comparisons with public-domain books and the compass fixture.
- [Engineering guide for Rakuten Kobo](doc/kobo-engineering.md): root causes and source-level fix proposals.
- [Validation and building](doc/validation.md): build details, headless tests, compatibility checks and device acceptance steps.

## License and credits

NickelFix is [MIT-licensed](LICENSE) and uses [NickelHook](https://github.com/pgaskin/NickelHook).
