# NickelFix

NickelFix fixes bugs and performance issues in stock Nickel on Kobo and Nickel-based Tolino eReaders. Each fix can be turned off separately. NickelFix checks compatibility at startup and automatically skips fixes that fail these checks.

> [!IMPORTANT]
> **NickelFix4 replaces NickelTypeFix.** Install the complete package to replace the old plugin and keep its settings.

![NickelFix4 improves KEPUB layout, chapter loading and Wi-Fi idle behavior. NickelFix6 improves font weight and previews. On supported Kobo firmware, both preserve library covers and add actions to rescan books and refresh EPUB artwork.](doc/images/nickelfix-overview.svg)

[For Kobo engineers](doc/kobo-engineering.md) · [Installation](#installation) · [Fixes](#fixes) · [Configuration](doc/configuration.md) · [KEPUB comparisons](doc/comparisons.md) · [Compatibility](#compatibility)

## Installation

Choose the package for your firmware line. Use the listed version or higher within that line.

| Firmware | Minimum version | Mod | Package |
| --- | --- | --- | --- |
| Kobo 4.x (Qt5) | 4.21.15015 | NickelFix4 | `KoboRoot.tgz` |
| Kobo 5.x (Qt6) | 5.18.270971 | NickelFix6 | `Kobo.tgz` |
| [Nickel-based Tolino 5.x](#tolino-compatibility) (Qt6) | 5.18.264769 | NickelFix6 | `Kobo.tgz` |
| Kobo 6.x (Qt6) | 6.0.276679 | NickelFix6 | `Kobo.tgz` |

Individual fixes have their own [compatibility checks](#compatibility). A firmware update can change the code a fix depends on, even if the package still loads.

Copy the matching archive into your eReader's `.kobo` folder, eject it, and let the device install the update. Do not rename an archive to install it on a different firmware generation. Configuration and logs live in `.adds/nickel-fix/`.

### Replacing NickelTypeFix

Install the full `KoboRoot.tgz` package so NickelFix4 cleanly replaces NickelTypeFix (don't copy the library file manually). Your `.adds/nickel-type-fix/` folder stays intact, and you can copy any `ntf_*` settings you want to keep into `.adds/nickel-fix/config` (see [migrating from NickelTypeFix](doc/configuration.md#migrating-from-nickeltypefix)).

### Uninstalling

Create `.adds/nickel-fix/uninstall-now`, or delete `.adds/nickel-fix/uninstall`, then restart Nickel. Uninstalling NickelFix does not reinstall NickelTypeFix.

## Fixes

### NickelFix4 and NickelFix6

#### Sideloaded EPUB covers

Nickel sometimes uses the first page of an EPUB as its cover, giving you a plain title page or a small image surrounded by white space. On compatible firmware, NickelFix reads the cover image embedded in the EPUB instead, supporting both modern EPUB 3 and older cover metadata (see [details and limits](doc/configuration.md#sideloaded-epub-covers)).

New books use the cover automatically. To refresh existing sideloaded EPUBs on internal storage, open **My Books → Books → ⋯ → Regenerate EPUB covers**. This can take a while. You can use the reader again when the progress dialog closes. Cancel stops the pass and keeps completed covers. Your books, KEPUBs, purchases and library loans stay untouched.

##### Standard Ebooks on Kobo OS 4

Both screenshots show the same eight EPUBs from [Standard Ebooks](https://standardebooks.org/) on a Clara BW. Stock Nickel shows their title pages. After regenerating covers with NickelFix4, My Books shows the cover art embedded in each EPUB.

| Before | After |
|---|---|
| <img src="doc/images/screenshots/epub-covers-broken.png" alt="My Books showing eight plain title pages as covers, starting with The Adventures of Sherlock Holmes" width="375"> | <img src="doc/images/screenshots/epub-covers-correct.png" alt="The same eight books in the same order with their illustrated Standard Ebooks covers" width="375"> |

##### The Stormlight Archive on Kobo OS 6.1

On a Clara BW, Kobo OS 6.1 shows the correct artwork when you add these books, but rebuilding missing thumbnails can render the cover page with its margins (see *The Way of Kings* in the bottom row). These four Brandon Sanderson EPUBs use legacy cover metadata; NickelFix6 reads it and restores the original artwork.

| Rebuilt without legacy cover support | Rebuilt with NickelFix6 |
|---|---|
| <img src="doc/images/screenshots/stormlight-covers-before.png" alt="My Books with a small cover for The Way of Kings inside a large white frame" width="375"> | <img src="doc/images/screenshots/stormlight-covers-after.png" alt="The same eight books with the four Stormlight Archive covers at their full height" width="375"> |

#### Library covers

- **Saved store covers:** Saves store covers downloaded on Home and My Books to the device so they don't disappear after a restart.
- **Missing cover fallback:** Keeps showing a book's previous cover when a sync changes it, until Nickel finishes downloading the replacement.

See [library cover details](doc/configuration.md#library-covers) for cache limits, caveats and log messages.

#### Rescan books

On compatible firmware, open **My Books → Books → ⋯ → Rescan books** to import books copied to the reader without a USB reconnect. This works independently of EPUB cover correction and does not clear the thumbnail cache.

### NickelFix4 (Kobo 4.x / Qt5)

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

- **Reader weight and font previews:** Makes the Weight slider thicken text smoothly without switching to a bold font (keeping bold and italic text in the book intact), updates the Before/After preview to match, and fixes font previews in the font menu.
- **Typography:** Disables font hinting in the book reader for cleaner text (leaving menus untouched) and fixes uneven first-line spacing around large drop caps.

See [NickelFix6 details](doc/configuration.md#nickelfix6-reader-weight-and-font-previews) for how the weight slider works and its configuration flags. The [engineering guide for Rakuten Kobo](doc/kobo-engineering.md) covers root causes and source-level proposals for every fix.

## Configuration

Edit `.adds/nickel-fix/config` (`key:value`, one per line) and restart Nickel. All fixes are enabled by default on compatible firmware; set `nf_enabled:0` to disable everything.

An [experimental USB handoff option](doc/configuration.md#experimental-usb-handoff) is available for testing on selected MediaTek readers. It is off by default and still needs hardware validation.

See the [configuration and fix reference](doc/configuration.md) for every flag, startup log checks and how to enable Kobo's [`optimizeLegibility`](doc/configuration.md#enabling-optimizelegibility) setting on Kobo 4.x.

## Compatibility

Packages target firmware generations, not device models. At startup, NickelFix checks the parts of Nickel that each fix uses. If a check fails, the fixes that need that part stay off. For example, a change to the EPUB cover worker can hide Regenerate EPUB covers while leaving Rescan books available. Check `.adds/nickel-fix/nickel-fix.log` after firmware updates.

On Kobo 4.21, NickelFix4 keeps the stock text shaper and skips real small caps, wishlist sync, Wi-Fi idle and library covers.

See the [validation guide](doc/validation.md#compatibility-checks) for compatibility check details, NickelHook's boot failsafe and device acceptance tests.

### Tolino compatibility

Nickel-based Tolino 5.x uses Qt6 and takes NickelFix6. Android-based Tolino devices are not supported. Tolino uses a different cover cache. NickelFix leaves Tolino covers to Nickel. Rescan books and the reader fixes have separate compatibility checks.

## Documentation

- [Configuration and fix reference](doc/configuration.md): all config flags, `optimizeLegibility`, migration notes and per-fix details.
- [KEPUB reader comparisons](doc/comparisons.md) show typography and SVG images before and after the fixes.
- [KEPUB reader fixes](doc/kepub-reader.md): technical breakdown of the Qt5 KEPUB renderer patches.
- [Reader fixtures](doc/reader-fixtures.md): how to reproduce KEPUB comparisons with public-domain books and the compass fixture.
- [Engineering guide for Rakuten Kobo](doc/kobo-engineering.md): affected firmware versions, root causes and source-level fix proposals.
- [Validation and building](doc/validation.md): build details, headless tests, compatibility checks and device acceptance steps.

## License and credits

NickelFix is [MIT-licensed](LICENSE) and uses [NickelHook](https://github.com/pgaskin/NickelHook).
