# Configuration and fix reference

Edit `.adds/nickel-fix/config` and restart Nickel. Settings use `key:value`, with one setting per line. A missing key uses its default. All fixes are enabled by default on compatible firmware.

NickelFix also updates `.adds/nickel-fix/mod.manifest` at startup so NickelModManager can display its name, version, description and creator.

## Settings reference

| Setting | Applies to | Effect |
| --- | --- | --- |
| `nf_enabled:0` | Both | Disable all fixes and both Books menu actions. |
| `ntf_log:1` | Both | Enable verbose diagnostics in `nickel-fix.log`. |
| `nf_book_grid:0` | NickelFix4 | Restore stock grid setup in My Books. |
| `nf_epub_cover:0` | Both | Restore stock EPUB cover selection and hide Regenerate EPUB covers. |
| `nf_cover_persist:0` | Both | Disable persistence of on-demand library cover downloads. |
| `nf_cover_fallback:0` | Both | Disable the cover-change fallback. |
| `ntf_dropcap_fix:0` | Both | Disable the drop-cap first-line spacing fix. |
| `ntf_enabled:0` | NickelFix4 | Disable the Qt5 KEPUB renderer group. |
| `ntf_hinting_allowlist:Georgia, Kobo Nickel` | NickelFix4 | Keep native hinting for the listed font families. |
| `nf_usb_handoff:1` | NickelFix4 | Opt in to [experimental USB handoff](#experimental-usb-handoff). Off by default. |
| `nf_wifi_idle:0` | NickelFix4 | Disable the Qt5 Wi-Fi idle timeout correction. |
| `nf_tap_idle:0` | NickelFix4 | Restore the stock Qt5 tap timer. |
| `nf_sync_prices:0` | NickelFix4 | Disable the Qt5 wishlist cleanup correction. |
| `nf_no_hinting:0` | NickelFix6 | Restore stock Qt WebEngine font hinting independently of reader weight. |
| `nf_reader_weight:0` | NickelFix6 | Restore the stock Qt6 reader weight slider. |
| `nf_advanced_font_preview:0` | NickelFix6 | Keep the stock Qt6 advanced weight preview (only applies when `nf_reader_weight` is active). |
| `nf_font_menu_preview:0` | NickelFix6 | Keep stock Qt6 font-menu previews. |

### NickelFix4: KEPUB reader flags

Append `:0` to any flag below to disable that fix individually. See the [KEPUB reader documentation](kepub-reader.md) for causes and implementation, and [KEPUB reader comparisons](comparisons.md) for before/after captures.

| Fix | What it corrects | Flag |
| --- | --- | --- |
| Glyph wobble | Stops font hinting from producing inconsistent glyph heights. `ntf_hinting_allowlist` can preserve native hinting for selected font families. | `ntf_no_hinting` |
| Vertical text | Keeps vertical CJK text on WebKit's compatible rendering path. | `ntf_vertfix` |
| Sentence-boundary justification | Corrects spacing at KEPUB `koboSpan` boundaries. | `ntf_justify_kospan` |
| Punctuation justification | Corrects justification around dashes, ellipses and curly quotes. | `ntf_justify_punct` |
| Tracked spaces | Applies letter-spacing to spaces as well as letters so words do not run together. | `ntf_letterspace_spaces` |
| Reader-font fallback | Reapplies the selected reading font when a chapter initially draws with a fallback font. | `ntf_kepub_fontfix` |
| Capital spacing | Prevents an all-capitals spacing feature from widening gaps after capitals in normal text. | `ntf_cpsp_fix` |
| Font-family quoting | Quotes injected CSS font names so names containing numeric words remain valid. | `ntf_quote_fontfamily` |
| Page-boundary clipping | Prevents overlapping line boxes from splitting a line across adjacent pages. | `ntf_pagecut_trim` |
| Centered images | Preserves a standalone image's centering when reader text alignment changes. | `ntf_center_images` |
| Drop caps | Prevents a non-floating drop cap from inflating the first line and shifting pagination. Also applies on NickelFix6. | `ntf_dropcap_fix` |
| Text shaping and repeated line layout | Uses the newer shaper and reuses already-shaped text instead of re-shaping it. Shaping can change spacing and line breaks. | `ntf_fast_shaping` |
| Mid-parse layout | Skips intermediate chapter layout that WebKit discards before the finished chapter is displayed. | `ntf_skip_parse_layout` |
| Real small caps | Uses the font's existing small-cap glyphs instead of shrinking ordinary capitals. Fonts without small caps retain stock behavior. | `ntf_smallcaps` |
| EPUB chunk delivery | Removes the fixed pause between local chapter chunks while keeping delivery asynchronous. | `ntf_fast_epub_delivery` |
| Linked SVG images | Keeps linked `image/svg+xml` images sharp when enlarged. | `ntf_svg_images` |

The shaping change applies throughout Nickel and can alter glyphs, spacing and line breaks. Vertical text, justification and real small caps depend on WebKit's complex text path; see [Enabling `optimizeLegibility`](#enabling-optimizelegibility) below.

## Enabling `optimizeLegibility`

This stock Kobo setting turns on WebKit's complex text path for advanced typography on Kobo 4.x. Kobo doesn't expose it in the settings menu, and NickelFix doesn't enable it automatically. In `.kobo/Kobo/Kobo eReader.conf`, add the following under the existing `[Reading]` section, or create that section if it is absent:

```ini
[Reading]
webkitTextRendering=optimizeLegibility
```

Reboot after saving. This enables the text path used by the justification and small-caps fixes, while the vertical-text fix keeps vertical books on WebKit's compatible path. Exact results and hyphenation still depend on the font, book styling and reader settings.

## Migrating from NickelTypeFix

Installing the full NickelFix4 archive removes NickelTypeFix before Nickel loads plugins, so the two don't conflict. Don't copy the library file on its own.

Your `.adds/nickel-type-fix/` settings folder is preserved. Settings are not migrated automatically: copy any renderer settings you want to keep into `.adds/nickel-fix/config` and restart Nickel. The `ntf_*` fix names remain the same. NickelTypeFix's optional `ntf_more_spacing` setting is not included; Kobo's line-spacing choices remain unchanged.

Uninstalling NickelFix does not reinstall NickelTypeFix.

## Fix details and log checks

### Experimental USB handoff

Leave `nf_usb_handoff:0` on your everyday reader. Physical USB export and recovery still need hardware tests. Use only a spare MediaTek reader with disposable data and a separate way to restore its configuration. Set `nf_usb_handoff:1` and reboot to test. Check for `USB handoff enabled` or `USB handoff inactive` in the startup log. NickelFix leaves the firmware helper alone when it detects NickelADB or does not recognize the hardware and helper.

NickelFix asks Linux to unmount the internal drive before it starts USB storage. If the drive is busy, it tries once more. Nickel can still show its connected screen after a failure. Follow the USB warning. If the computer sees the drive, eject it before unplugging. If the reader cannot restore local storage, unplug it after ejection and restart. If Nickel restarts with a handoff still pending, NickelFix only monitors recovery until the next restart. This option skips automatic filesystem repair. Set the option back to `0` and reboot to return to the stock helper.


### NickelFix4: Wi-Fi idle timeout

When Bluetooth is off, Nickel can keep Wi-Fi on for the Bluetooth idle interval of fifteen minutes. NickelFix lets Nickel use the two-minute Wi-Fi interval instead, while still checking for active sync, connection setup and recent radio changes. If NickelFix cannot confirm the Bluetooth state or recognize the watchdog code, it leaves the watchdog alone. Set `nf_wifi_idle:0` to disable the fix.

### NickelFix4: wishlist sync

When Nickel checks which purchased books to remove from the wishlist, it also requests prices it never uses. Each request can start a sync worker and an HTTP thread, which on a large wishlist can consume much of Nickel's virtual address space and stay active after sync reports complete.

NickelFix skips the unused price requests during cleanup while still removing purchased books and updating prices in the Store and My Wishlist. Opening My Wishlist can still start many requests at once. Set `nf_sync_prices:0` to disable it.

To [check the fix](validation.md#wishlist-sync), compare sync from Home with the fix off and on, checking for workers left over from startup before you select **Sync now**.

### NickelFix4: idle tap timers

Nickel checks for long presses every 100 ms even when the screen is idle. NickelFix instead schedules a check only when a long-press gesture starts, leaving Nickel in charge of when a hold qualifies and leaving each widget's double-tap timer alone. A hold right at the threshold can register slightly sooner because it no longer waits for the next 100 ms tick.

Check the startup log for `on-demand tap timer enabled`. An upgrade preserves an existing `nf_tap_idle:0`; change it to `1` and restart Nickel to enable the fix.

### NickelFix6: reader weight and font previews

Kobo's reader can treat the Weight slider as a choice between regular and bold font faces. NickelFix instead thickens glyph outlines at the existing slider positions without changing character spacing or line breaks, leaving authored bold and italic styles in place. The advanced font dialog uses a native outline preview where Before keeps the opening value and After follows the slider, and font-menu previews temporarily register reader fonts that native Qt has not loaded.

NickelFix also disables font hinting in Qt WebEngine views (including the book reader) while leaving native menus alone. Set `nf_no_hinting:0` to restore stock hinting independently of reader weight, and `ntf_dropcap_fix:0` to disable the drop-cap spacing fix.

At startup, NickelFix checks the reader scripts and applies CSS text stroke to reflowable books on supported readers, adding 0.125 screen pixels per slider step (up to 1 pixel). Styled pages use a separate cache key so they don't clash with stock cached pages. If script checks fail, Nickel keeps its own weight handling.

### My Books grid setup

On compatible Kobo 4.x firmware, when you open My Books from Home in cover view, NickelFix creates the library page and its tiles in their final containers. This avoids applying styles again when Nickel shows the page. List view, sorting and cover generation stay unchanged. Set `nf_book_grid:0` to turn this fix off.

See the [grid checks](validation.md#my-books-grid-setup) for log messages and comparison steps.

### Sideloaded EPUB covers

On compatible Kobo firmware, NickelFix uses the embedded JPEG declared by the EPUB 3 `cover-image` property or the legacy `<meta name="cover">` tag. If both are present, they must agree (see the [limits](kobo-engineering.md#use-the-declared-epub-cover)).

If the EPUB worker, thumbnail writer, book ID or ZIP reader check fails, Nickel keeps its usual cover and the menu hides Regenerate EPUB covers. If only the manual writer or dialog checks fail, automatic cover selection still works. Rescan books has its own check.

New books use the cover automatically. To refresh existing covers, open **My Books → Books → ⋯ → Regenerate EPUB covers**. NickelFix checks sideloaded EPUBs on internal storage and keeps cached images for any book whose declared cover cannot be read. For supported books, NickelFix replaces all three cached sizes, including any artwork saved only in the cache, while leaving EPUB files, KEPUBs, purchases and library loans intact.

You can use the reader again when the pass finishes or you cancel. The progress bar counts books checked, including books on other pages. Cancel keeps completed covers. If progress stops for a minute, dismiss the warning and continue reading. My Books refreshes the current page and Home reloads covers when you return. If live refresh isn't available on your firmware, the dialog asks you to restart Nickel.

### Library covers

On Tolino, NickelFix leaves the native cache in place and hides Regenerate EPUB covers.

On Kobo, NickelFix checks thumbnail persistence and the [cover-ID fallback](kobo-engineering.md#retain-the-last-usable-cover-when-its-identity-changes) separately, so a firmware build can support one without the other. Check `nickel-fix.log` for `Grid cover persistence active` and `Cover fallback active`.

**Saved store covers (`nf_cover_persist`):** When Home or My Books downloads a missing store cover, NickelFix saves the library thumbnail on internal storage using Nickel's thumbnail writer so it survives restarts. Existing thumbnail files (including empty or corrupt ones) are left alone, so unreadable files may still re-download after a restart. Full-screen artwork keeps its own download and cache entry.

**Missing cover fallback (`nf_cover_fallback`):** On Kobo firmware, sync can change a book's cover ID and cause Nickel to lose track of the previous cached cover before its replacement downloads. NickelFix preserves the previous cover in a separate, account-scoped cache under `.adds/nickel-fix/covers` (limited to 64 MiB and 2,048 entries; older entries can be evicted) and shows it until a valid current cover is available. It never modifies Nickel's database, scans your existing library, or makes extra network requests. Books whose old covers were already missing cannot be recovered. Only internal-storage covers are supported; SD-card covers keep stock behavior. (Tolino uses the book UUID as the cover cache key, so changing a cover URL already leaves cached artwork available.)
