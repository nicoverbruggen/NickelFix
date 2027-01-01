# Engineering guide for Rakuten Kobo

NickelFix documents and corrects bugs and performance problems in stock Nickel. This guide separates the mod's workarounds from the changes Kobo could make with source access.

See [compatibility](compatibility.md) for the firmware and hardware each fix targets. The [reference builds](compatibility.md#reference-builds) identify the examples below.

## A note from the author: please use this work!

I love my Kobo devices! Please feel free to reuse these findings, documentation and fixes, including having coding agents help integrate them into your codebase. The goal is to fix the issues upstream so NickelFix can eventually be deprecated.

No public credit is requested (but would be nice). NickelFix is [MIT-licensed](../LICENSE) and can be used as a starting point for fixes. I would appreciate a short email to the address used in my Git commits to let me know you found this (and hopefully that it helped).

## Where to start

The Qt6 issues come first to make them easier to consider for current firmware work. The Qt5 section covers the legacy reader and system fixes. Fixes for both generations would be welcome. This order is a suggested engineering priority, not a statement about Kobo's internal roadmap.

| Generation | Issues | Implementation |
| --- | --- | --- |
| [Qt6](#qt6) | Clara BW frontlight, reader weight and font previews, EPUB cover regeneration, loss of offline covers after metadata changes | `src/nickel-qt6/frontlight.cc`, `src/nickel-qt6/reader`, `src/common/covers` |
| [Qt5](#construct-my-books-tiles-in-the-grid) | Repeated styling during My Books grid setup | `src/nickel-qt5/library` |
| [Qt5](#qt5) | Wishlist cleanup requests; idle tap timers; Wi-Fi idle timeout; KEPUB typography, SVG images and chapter loading; sideloaded EPUB covers; cover identity changes | `src/nickel-qt5/sync`, `input`, `connectivity`, `kepub-reader`, `covers`, and `src/common/covers` |

The intended scope is Nickel-based Kobo and Tolino devices. Shared branding or hardware does not prove that a particular fix applies. Package installation, native symbols, drawing paths and account services need checks on the relevant firmware. Android-based Tolino software is outside the scope of these Nickel hooks. See the [Tolino compatibility notes](../README.md#tolino-compatibility) for package selection.

The source-level proposals below are recommendations. The mod works without Nickel source access, so its binary hooks and object-layout checks should not be copied into a source integration. Implement the correction in the owning subsystem instead.

## Qt6

### Keep the Clara BW frontlight steady at maximum brightness

#### Problem

On [affected P365 kernels](compatibility.md#clara-bw-frontlight), the LM3697 driver uses a positive brightness percentage directly as an index into each of two 100-entry arrays. Each color row contains 844 bytes. The cool and warm tables start at offsets 36 and 236. At 100%, the driver reads offsets 236 and 436 instead of 234 and 434. The first is the start of the warm table and the second is past its end. The light can change color or go out. Both accesses are still within the row.

#### NickelFix workaround

At 99%, the affected driver reads the last calibrated pair. NickelFix6 sends 99 only when Nickel requests 100. This leaves the rest of the curve and the separate off command unchanged. Nickel still saves and displays 100. The first step down selects 99 and uses the same physical level.

Immediate changes and animated steps reach `WhiteFrontLightChannel::setValue`. The [frontlight check](../src/nickel-qt6/frontlight.cc) verifies this function through its cached value update, including the calls that obtain the device handle and send the command. NickelFix hooks only the `libnickel` import of `ioctl`. Its ARM forwarding code requires the exact return address of that call, request `0xf1` and a scalar value of 100. It changes the outgoing argument in `r2` and keeps the logical value in `r4`. Other callers retain their arguments. Nickel handles failures as usual.

#### Suggested driver correction

Handle zero separately. Validate percentages from 1 through 100 and subtract one before indexing either table. Check every color row at both ends of the range. Recheck the driver and Nickel command before adding a new kernel build to NickelFix.

### Preserve font faces while adjusting stroke weight

#### Problem

The Chromium reader maps the Weight slider to CSS font weights. For static fonts with regular and bold faces, several slider positions select the same face and then jump to bold. Native Qt previews also use a different rendering path from the Chromium reader. Font-menu previews can fall back to another family because Qt has not registered the reader's font files.

#### NickelFix workaround

The reader keeps its nine weight classes and uses them to apply CSS text stroke to the reflowable chapter body and its descendants. Only stroke width receives `!important`. The handler preserves the publication’s font weights. A weight change requests fresh page information so Nickel can display the new image. The native settings hash and reader version distinguish these pages from stock pages and earlier corrections.

WebEngine reads Fontconfig preferences before passing them to the renderer. NickelFix overrides successful lookups for `hinting` and `hintstyle` through WebEngine's two Fontconfig imports. Both imports and the page-cache hook must resolve. Other properties and lookup errors keep their original results. The `nf_no_hinting` switch works independently of stroke width, and each combination has a separate persistent page key.

The native advanced dialog draws a centered stroke on the glyph outlines using the same screen-pixel width as the chapter. Before keeps the opening value and After follows the slider. Font-menu previews register missing reader fonts for the duration of the native preview call. See [the reader corrections](../src/nickel-qt6/reader/assets.cc).

#### With source access

Define the stroke widths in the reader stylesheet. Share the intended visual scale with the advanced font dialog and check it at each device scale. Verify authored emphasis, page-cache reuse and opening the same book again.

### Keep an oversized opening letter from increasing line spacing

In the Chromium reader, a large inline initial can increase the gap between the first two lines of a paragraph. A floated initial sits outside that line box.

On reflowable chapters NickelFix checks the first visible content of each paragraph after reading styles are applied and before pagination. A short inline span qualifies when its font size exceeds 1.6 times the paragraph size. The correction sets its display to `inline-block` and its height and line height to `1em`, using `!important`. Floated, positioned and vertical initials keep the publisher’s layout. The reader settings hash and TENG version distinguish the corrected layout from earlier cached pages.

### Use the declared EPUB cover

On affected Qt5 builds, the ordinary EPUB cover path renders the first spine page. If a book starts with a title page and declares a separate JPEG, all three native cover files can contain that title page. The library then displays the wrong source even at full thumbnail resolution. The Qt6 reference build uses the declared JPEG for the same book on fresh import. If the cached files are missing on restart, its cover worker also renders the first page.

NickelFix checks the call from `AsyncCoverImageWorker::onImageParsed` to the three-argument `Image::generateThumbnailImages`, the following completion signal, the writer wrapper and `Content::getId`. The [hook](../src/common/covers/bridge.cc) substitutes the decoded cover only at that worker call, off the application thread. Nickel still selects the sizes and writes its own files. Cache hits bypass generation. The fix does not require either store-cover fix.

The [reader](../src/common/covers/epub.cc) accepts a single JPEG or SVG manifest item selected by the EPUB 3 `cover-image` property or the legacy `<meta name="cover" content="…"/>` ID. Both declarations must select the same item if present. Duplicate IDs, DTDs, ambiguous packages and unsafe paths cause the reader to fall back to the original page.

The reader checks the ZIP end record before opening the archive with `libzip.so.5` in read-only mode. It accepts a single-disk classic ZIP with at most 16,384 entries and a central directory up to 4 MiB. The limit applies to the index regardless of the total book size. Decompressed limits are 16 KiB for the container XML, 512 KiB for the package and 4 MiB for the JPEG, including up to three optional zero bytes after its end marker. An SVG can contain up to 512 KiB after decompression. Both formats allow up to 4096 pixels per side and 8,388,608 pixels in total.

The SVG reader accepts groups, basic shapes, paths and local `use` references to earlier, completed elements. It writes both `href` and `xlink:href` as `xlink:href` for older Qt renderers. It rejects external resources, scripts, text elements and unsupported drawing elements. The expanded drawing can be up to 32 levels deep. Each element costs one unit plus one for every 64 characters in each attribute value. Each reference counts the target again toward the 8192-unit limit.

The firmware’s SVG image plugin renders the drawing on the cover worker. NickelFix skips fully transparent drawings and fills transparent areas with white before Nickel writes the JPEGs. If the plugin is missing or decoding fails, import keeps Nickel’s image and regeneration skips the book.

Copying the font of an existing menu label to a custom button can scale the text twice. NickelFix adds both [Books actions](../src/common/covers/menu.cc) during `QEvent::Polish`, after Nickel attaches the `LibraryViewMenuController` to the menu and before it positions the popup. The controller’s `createMenuTextItem` and `addWidgetAction` methods provide the same labels, tap handling and separators as the stock rows. Nickel also creates the confirmation and result dialogs. If the dialog functions are unavailable, only Regenerate EPUB covers stays hidden.

The **Regenerate EPUB covers** action runs on a separate thread. It reads top-level image IDs and book paths through a read-only Qt SQL connection to the library. It releases the connection before opening any EPUB. Nickel replaces punctuation with underscores in image IDs, so a cache filename cannot identify the original path by itself. A failed query, missing owner or shared ID leaves the affected files intact.

On the Qt5 reference build, opening My Books requests covers for the visible books. On the Qt6 reference build, import writes covers before My Books opens. After deletion, My Books can request several missing covers and cancel outstanding requests during another layout. A visible book can stay blank. Regeneration therefore uses the four-argument `Image::generateThumbnailImages` directly for `N3_FULL`, `N3_LIBRARY_FULL` and `N3_LIBRARY_GRID`, including books with no cached files. The [bridge](../src/common/covers/bridge.cc) checks the native writer, filename helper, device getter and both content setters. Qt constructs a separate `Volume` for the worker. Neither store-cover fix is required.

The [cache writer](../src/common/covers/clear.cc) uses a new temporary image ID for each book. On the Qt5 reference build, reusing an ID can give a second book the first book’s artwork even after the files move. It checks the numeric bucket directories, rejects links and checks the JPEG start and end markers on all three files before replacing each size with a rename. A failed rename can leave a mix of old and new sizes. IDs ending in `_kepub_epub` stay intact, including ordinary EPUBs named `book_kepub.epub`. Cache files do not record where the artwork came from.

The modal dialog polls the worker every half second. Cancel closes the dialog without waiting for the worker. After a minute without progress the dialog requests cancellation and shows a dismissible warning. The worker checks for cancellation between books and before publishing the images. Another pass cannot start until the worker exits.

Changing files alone can leave old artwork in the visible widgets. The two Qt5 cache examples use identical cache instructions with different addresses. NickelFix verifies the call and data targets separately. After regeneration, the [bridge](../src/common/covers/bridge.cc) checks the shared `ImageCache` object and calls its locked `purge()` method. This drops all decoded images in that cache. Other books retain their files on disk. After cancellation, NickelFix asks each visible book tile to reload its cover in place. On completion, the menu queues the library’s `listView()` or `coverView()` signal to rebuild the current layout. A request for the same page can reuse stale widgets. Reselecting the layout opens page one, so the dialog restores the previous page when it closes if the new view has that page. If the cache functions fail their separate signature checks or the view is unavailable, the dialog suggests restarting Nickel. Cover selection and disk writes still work independently of live refresh.

Home retains a separate decoded image in each current read. Reconfiguring the row can reuse that image. After regeneration, NickelFix finds the `BookCoverView` widgets under `HomePageView`. It checks the complete `VolumePixmapView::getVolume` getter and uses the verified content ID getter. For a sideloaded EPUB it queues `onImageLoaded(QString)` with the book ID. Nickel checks the ID against the tile again before it drops the image. The My Books preview uses three `ThreeBookVolumeView` tiles inside `MyBooksHomeWidget`. They lack the current-read slot. After checking the image ID getter, NickelFix queues a null image through `onImageReady(QImage,QString,QString)` with the image ID and `N3_LIBRARY_FULL` role. Nickel checks both before replacing the source image and clearing its scaled copy. The next paint requests the regenerated thumbnail. An unavailable getter or slot leaves the tile alone and the dialog suggests restarting Nickel.

The separate Rescan books action uses the local import path on Kobo and Nickel-based Tolino. NickelFix checks the initialized return path of `PlugWorkflowManager::sharedInstance`, the manager type, its thread and the zero-argument `sync()` slot. It closes the menu and queues that slot without sending USB events. Failure of this check hides only Rescan books. The action does not depend on the cover worker.

With source access, resolve the declared cover before rendering the first page. Use the first page as a fallback. Track the source of each generated thumbnail so a change in cover selection can refresh first-page thumbnails without replacing custom artwork.

### Retain the last usable cover when its identity changes

On Kobo, a change to the cover URL can change the cache key. On Nickel-based Tolino, the native cache uses the book UUID. Changing a cover URL alone leaves that key intact.

Nickel-based Tolino stores a sideloaded book’s cover as a single file in `.kobo-images`. Its worker can match the Kobo signatures even though the cache has no Kobo thumbnail roles or numeric subdirectories. On Qt6, NickelFix skips the three cover fixes and Regenerate EPUB covers if the `PRODUCT` value from `nickel-env.sh` is missing or identifies a Tolino. Rescan books does not use this cache.

#### Problem and update path

A metadata sync can change a book's `CoverImageId` while the book is not visible on Home or in My Books. Nickel then looks for the new identity. If the replacement cannot be fetched, it can show a placeholder even though the previous cover still exists on storage.

`ResolveMetadataUpdatesCommand::resolveUpdates` retrieves the existing `Volume`, calls `LibraryParser::parseBookMetadata`, and compares the old and new raw image IDs. The parser returns a new `Volume` while the old one remains available, before the caller saves the replacement metadata.

`ImageProvider::retrieveImage` first tries the current image. `Image::image` can read its native disk file; store-book covers are not a network-only path. On a miss, the provider can start its normal asynchronous worker.

When a cover ID changes from A to B, Nickel looks for B’s filename even if A’s file remains on disk. A second change from B to C can arrive before Nickel downloads B. The fallback must keep A until a usable replacement arrives. Metadata updates can run on sync workers, so the transition must be safe off the application thread.

The on-demand `ImageWorker::provideImage` fills the memory cache and emits `imageReady`. A successful library cover download can therefore disappear at restart. A separate hook saves the requested `N3_LIBRARY_GRID` or `N3_LIBRARY_FULL` thumbnail through Nickel’s own writer, on the image worker thread. The worker’s checked function body identifies its device and volume and distinguishes this signal from a sync worker completion. The worker’s volume carries the cover identity for that request, so a late response stays under its original identity. The full-screen role is left for a separate download. Disable this hook with `nf_cover_persist:0`.

#### NickelFix workaround

After the native metadata parser returns, the hook compares the old and new cover IDs, stable book IDs and account identities. It skips unchanged IDs, initial records without an old identity, changed book or account identities, and sideloaded file identities.

For a genuine transition, it preserves valid existing internal-storage covers for `N3_LIBRARY_FULL`, `N3_LIBRARY_GRID` and `N3_FULL`. Storage work runs only off the application thread. The hook uses Nickel's path resolver and forwards the caller's return storage without constructing a guessed `Volume` layout.

The separate cache uses a hash of account and stable book identity, plus the cover role. Only books that undergo a transition acquire entries. There is no full-library backfill, extra network request or mod-owned worker thread. The cache is limited to 64 MiB and 2,048 entries. Encoded size and decoded dimensions are checked; writes use atomic replacement without a direct-write fallback. Missing or invalid B cannot overwrite retained A during B-to-C.

The retrieval hook always calls Nickel first. A valid current image wins. Only a null result permits the retained image to be returned. The fallback is never inserted into Nickel's image cache or written under the new native cover ID, so it does not suppress the replacement download.

The mod does not write Nickel's database or revert the server's desired ID. Its separate copy survives deletion of the original native file and can be reopened after a process restart, subject to its own eviction policy. Uninstall removes the separate cache.

See [`bridge.cc`](../src/common/covers/bridge.cc) and [`cache.cc`](../src/common/covers/cache.cc). The independent switch is `nf_cover_fallback`.

#### With source access

Keep the desired cover identity separate from the last successfully cached identity for each book and cover role. Record a new desired ID immediately, but keep the previous valid image reachable until its replacement is available.

A request should try the desired identity, display the previous image on a miss, and schedule the replacement through the normal download path. Serving the fallback must not mark the new identity as cached or suppress retries.

Decode and validate a download before publication. Write it to a temporary file, publish it atomically, then update the cached-image association through Nickel's own persistence layer. Keep the old association usable until the new one can be recovered after a crash. The existing cache index or a Nickel-managed database record could hold this association; a separate mod cache would be unnecessary.

Check the requested generation when a download completes. If A-to-B-to-C occurs while B downloads, a late B completion must not replace C as the current cover. Cancellation, invalid data and failed downloads must leave the last good image usable.

Cache cleanup must understand these associations. An obsolete identity that still supplies the last usable cover is not an unreferenced file. Retain it within the storage budget, release it after a valid replacement is published, and remove the association when the book or account is removed. Eviction must update the association consistently.

Route on-demand and sync-thumbnail downloads through the same persistent publication path. Otherwise a cover that reappears online can disappear again when its memory-cache entry is lost.

#### Validation and limits

Exercise A-to-B while a different screen is visible and B is unavailable. Repeat B-to-C without obtaining B, then restore connectivity with visibly different artwork. Check Home and Library, grid and list roles, restarts, native-cache cleanup, storage exhaustion, corrupt downloads, account changes, concurrent completions and a late B result after C.

A library thumbnail can reach the in-memory cache without a corresponding file on disk. Check thumbnail persistence separately from cover-ID changes. Start with an empty thumbnail cache for a test book. Serve a distinctive cover, restart Nickel and block further downloads. Verify that My Books still shows the saved thumbnail. Repeat from Home without opening My Books. Check that full-screen artwork still uses its own cache entry.

Nickel’s private C++ interfaces can change without a change to the exported name. The [Qt5](../src/nickel-qt5/covers/signatures.h) and [Qt6](../src/nickel-qt6/covers/signatures.h) signatures cover the instructions that determine the return type, worker field offsets and call sites. Relinking can change addresses. The [matcher](../src/common/compat/code_signature.h) checks each relocated call, tail jump or data reference before excluding its address from the hash. For private data, all references to the same block must agree on its position between two exported symbols. A change to that layout can disable a fix even when the instructions still match.

The Qt6 provider calls the same thumbnail writer as the EPUB worker. Check the provider before installing the EPUB hook. Otherwise the check finds NickelFix’s replacement and disables the fallback. The Qt6 cache and rescan getters register destructors with `__aeabi_atexit`. Their module handle must point to itself at the end of the library’s RELRO segment. A lookup of a nearby Qt symbol can return a copy in the executable.

These checks cover known dependencies. They cannot detect every change in a callee or in an object supplied by another component. Recheck cover generation, downloads, fallback and menu actions on each firmware release.

The mod cannot reconstruct an old cover that was already absent at the transition. External SD storage, transitions on the application thread, and metadata paths that bypass the parser retain stock behavior. The transition hooks and the on-demand persistence hook check their firmware dependencies independently. Before intercepting the image-ready signal, the persistence hook verifies the complete function bodies of the image worker, filename helper and thumbnail writer. A mismatch leaves the native signal connected as usual. The persistence hook accepts UUID image IDs on internal storage, skips existing files, and requires at least 32 MiB of free space.

## Qt5

### Construct My Books tiles in the grid

On affected Qt5 builds, `GridLibraryView` passes the library view to each `GridViewItemWidget` constructor. The grid layout belongs to `scrollableContentContainer` further down the widget tree. When Nickel adds a tile, Qt changes its parent and sends another round of style changes through its children. The same parent change on the Qt6 reference build did not cause an extra round of style changes. The workaround is specific to Qt5.

Nickel then adds the populated library view to the main `QStackedWidget`. Qt changes the parent of the whole page, including every tile. On the Qt6 reference build, the library page does not follow this path.

With `nf_book_grid:1`, [the hooks](../src/nickel-qt5/library/grid.cc) check the controller and constructor bodies before installation. The page shortcut requires the grid call at `0x1a` in `GridAndListLibraryController<GridLibraryView>::loadView` and the base call at `0x10` in `DragonLibraryView`. Only the object under construction on the GUI thread qualifies. After the base widget constructor returns, the hook parents the hidden page to the single visible stack that contains only Home. Nickel still inserts and selects the page after binding the books. An ambiguous stack or navigation from another screen leaves page placement to Nickel.

The tile hook checks the calls that set up the page and the call that inserts the tile. It substitutes the parent only at the tile call at offset `0x80` on the GUI thread. If the view, scroll container or layout does not match, the constructor gets the original parent. Nickel still creates every widget, sets up gestures and adds the tile to the layout. No widget pointers survive the call.

With source access, pass the navigation stack to the page constructor and the grid layout's `parentWidget()` to the tile constructor. Keep the existing gesture delegate and layout insertion.

### Avoid price requests during wishlist cleanup

#### Problem

On affected Qt5 builds, wishlist cleanup loads books to remove purchased items. The loading path also requests prices that cleanup does not use. Each matching volume without a cached price can start a sync worker and an HTTP thread. Those threads can remain after Nickel reports that sync is complete.

This can put pressure on virtual address space. Thread counts alone cannot establish why a particular allocation failed. Check resident memory separately.

#### NickelFix workaround

NickelFix4 suppresses `PriceReceiver::getPrice` only within the cleanup call on the same thread. The scope unwinds on return or exception. Suppression pauses while the wishlist-change signal is delivered, so direct receivers can request prices for visible UI. Other threads, Store callers, the cleanup itself and purchased-item removal keep their native behavior.

The guard checks the cleanup, wishlist-loading and price-lookup implementations and their resolved dependencies. The detour covers virtual calls to `getPrice`. It does not hook `PriceProvider::requestPrices` or alter that function's vector return ABI.

See [`price_sync.h`](../src/nickel-qt5/sync/price_sync.h), [`price_sync.cc`](../src/nickel-qt5/sync/price_sync.cc) and [`price_compat.cc`](../src/nickel-qt5/sync/price_compat.cc). The independent switch is `nf_sync_prices`.

#### With source access

Separate loading wishlist ownership data from loading price data. Cleanup should request only the fields it needs. Visible price consumers should request prices explicitly and retain their normal completion notifications.

Bound concurrent network work and coalesce duplicate requests as a separate protection against legitimate bursts. Do not disable prices globally, cancel all sync when opening a reader, or delay book opening merely because sync exists.

[Check wishlist sync](validation.md#wishlist-sync) with empty, small and large wishlists. Delay price responses and repeat sync. Confirm purchased-item removal and visible price updates. Trace worker creation and destruction after requests finish. NickelFix6 leaves this path unchanged.

### Stop polling idle tap gestures

#### Problem

Each Qt5 `TapGesture` starts a repeating 100 ms timer in its constructor. The recognizer resets the pressed flag and clears the elapsed time for long presses. The timer continues to wake the GUI thread even when the gesture is idle.

On affected Qt5 builds, the recognizer forwards `TouchCancel` to the touch handler. The handler ignores it. A stationary press on a book cover can still open the menu after cancellation.

#### NickelFix workaround

The [tap timer hook](../src/nickel-qt5/input/tap_idle.cc) records the recognizer’s long-press interval for each accepted touch. When the delegate starts Nickel’s stopwatch, the hook schedules the first check at that interval. Nickel checks the elapsed time and sets the held flag. Stopping the stopwatch also cancels the gesture timer and clears its ID. This includes the initial reset that removes the constructor’s repeating timer. On the first release of a possible double tap, the hook cancels the gesture timer and leaves the widget’s double-tap timer active. If Nickel ignores `TouchCancel` during a press, the hook asks Qt to cancel the gesture.

The [gesture signatures](../src/nickel-qt5/input/signatures.h) check each method that controls the timer or handles a gesture. A change to the timer field, the reset callback or a required call target disables the hook. The recognizer can change its device-specific movement thresholds or move these methods without invalidating the checks.

#### With source access

Start the timer only when a press needs a long-press check. Cancel it on release, cancellation, reset and destruction. Preserve the configured hold threshold and any pending single-tap timeout while waiting for a second tap. Test holds at the threshold because restarting a repeating timer changes the phase of its ticks.

### Respect the Wi-Fi idle interval when Bluetooth is off

#### Problem

On builds with a separate idle predicate, `WirelessWatchdog::shouldAttemptToKillWireless` checks a 120-second Wi-Fi interval and a 900-second Bluetooth interval. The Bluetooth heartbeat can initialize its timestamp even when Bluetooth is off, keeping Wi-Fi alive for the longer interval.

On MediaTek readers that use Bluedroid, the service announces the adapter when it starts. Nickel requests Bluetooth and then listens for that announcement. If a status query started the service earlier, Nickel can miss the announcement and leave the Bluetooth switch disabled.

#### NickelFix workaround

NickelFix reads `Adapter1.Powered` without starting the Bluetooth service. An unowned service counts as off. A timeout or an unexpected error leaves the state unknown.

NickelFix checks the idle intervals, timestamp offsets, radio checks and the `forceWifiOn` setting in the native predicate. It resolves relocated calls and data references before comparing the instructions. After an asynchronous query confirms Bluetooth is off, the fix retries Nickel's own watchdog callback. For that predicate call only, it expires the Bluetooth timestamp and restores it afterwards. Native sync, connection, permission and recent-radio vetoes remain in place. Unknown Bluetooth state keeps stock behavior; stale replies after sleep or radio changes are discarded.

On other Qt5 builds, the two elapsed-time comparisons are inside the battery callback itself. There is no separate predicate symbol. NickelFix verifies the callback instructions, call targets and settings reference before intercepting its entry. On a confirmed-off retry, it runs the original callback and restores the real Bluetooth timestamp before Nickel asks permission to shut down, or on return if Nickel declines the attempt. A newer heartbeat is not overwritten.

Compare idle shutdown with Bluetooth off and on. Check that `ForceWifiOn` and active sync still prevent shutdown. Measure radio power separately from the watchdog’s request to turn Wi-Fi off.

The mod never directly turns the radio off. See [`wifi_idle.h`](../src/nickel-qt5/connectivity/wifi_idle.h) and [`wifi_idle.cpp`](../src/nickel-qt5/connectivity/wifi_idle.cpp). The independent switch is `nf_wifi_idle`.

#### With source access

Evaluate each radio's idle state using that radio's actual power and activity state. An inactive Bluetooth heartbeat should not extend the Wi-Fi deadline. Keep connection setup, active work, shutdown permissions and fresh activity as vetoes. Use asynchronous state queries and reject stale results after lifecycle changes.

The Qt6 watchdog example has separate Wi-Fi and Bluetooth watchdogs. NickelFix6 leaves them unchanged. Validate actual radio shutdown timing and power use on hardware, including sleep/wake, reconnection and active sync. Predicate tests alone do not establish battery savings.

### KEPUB highlights at scene dividers

On the affected [reference builds](compatibility.md#reference-builds), WebKit can put the end of a selection on a parent element. Its offset counts children. The fallback in `kobo-highlighting.js` searches from the parent's first child, ignoring that offset, then calls `setEnd` without a character offset. The range can collapse to the chapter heading after Nickel has already recorded the starting element. The saved text is empty and the end precedes the start. Redrawing the highlight can then cover the rest of the chapter.

After `WebkitView::addHighlightingJS()`, NickelFix4 uses `evaluateJavaScriptWithBrokenness` to [wrap the chapter’s save function](../src/nickel-qt5/kepub-reader/highlight_range.h) once. For an element endpoint outside a Kobo span, the wrapper starts at the child just before the boundary. It walks back over breaks and whitespace to the last selected text in a Kobo span and supplies the text length as the end offset. Nickel still calculates the paths and saves the annotation. Painting, ordinary text endpoints and selections without a usable text anchor pass through unchanged.

### KEPUB reader fixes

These fixes target the Qt5 WebKit and font stack. They are not installed in NickelFix6. Some Qt text hooks also affect Nickel UI text, so acceptance must extend beyond book pages. The [detailed renderer analysis](kepub-reader.md) contains interception points and limitations; the [fixture guide](reader-fixtures.md) and [KEPUB reader comparisons](comparisons.md) provide examples.

The WebKit reader can move a centered ornament to the left margin and increase the gap below an inline initial. The [comparison fixtures](reader-fixtures.md#screenshots) also illustrate hinting, vertical text, sentence spacing, tracking, font loading, capital spacing, clipping and small caps. Each issue has its own firmware scope. The package minimum does not establish when a defect first appeared.

#### Glyph hinting (`ntf_no_hinting`)

The iType hinting path can give identical glyphs inconsistent heights. The mod adds `FT_LOAD_NO_HINTING`, with a family allowlist to retain native hinting where desired. Font-weight adjustment remains separate.

With source access, correct the rasterizer's position-dependent grid fitting or select a consistent hinting policy for affected fonts. Test repeated glyphs at different positions and sizes, including fonts that benefit from hinting. Do not infer from the workaround that every font must render unhinted.

#### Vertical CJK (`ntf_vertfix`)

The complex text path selected by `optimizeLegibility` lacks the vertical behavior needed by these books. The mod selects the compatible simple path for vertical views and merges its CSS rule with the existing user stylesheet rather than replacing that stylesheet.

With source access, select the renderer from the writing mode or implement vertical shaping correctly in the complex path. Preserve the reader's and dictionary's other CSS. Test vertical punctuation, direction changes and chapter transitions.

#### Sentence-boundary justification (`ntf_justify_kospan`)

WebKit passes a span's trailing space outside the range Qt justifies, even when that space lies inside the displayed line. Other gaps absorb the expansion. The mod corrects the checked justification range and trailing-space handling together.

With source access, make WebKit and Qt agree on which spaces belong to the line's expansion budget. A sentence-wrapper span must not change justification. Test equivalent text with and without `koboSpan` boundaries, including the final line and trailing whitespace.

#### Punctuation justification (`ntf_justify_punct`)

The firmware classifies General Punctuation characters as opportunities for inter-ideograph expansion. The mod removes that classification for the affected range while leaving the CJK ranges intact.

With source access, correct expansion opportunities using the intended script and punctuation rules. Check dashes, ellipses and quotes alongside CJK text, rather than treating every punctuation character as an ideograph boundary.

#### Tracked spaces (`ntf_letterspace_spaces`)

The firmware first adds letter-spacing, then subtracts it from spaces and the glyphs before them. The mod removes those subtractions and preserves word-spacing.

With source access, apply tracking consistently across the run and add word-spacing independently. Check consecutive spaces, tracked headings and unchanged output when letter-spacing is zero.

#### Reader-font readiness (`ntf_kepub_fontfix`)

A chapter can resolve its CSS before the selected font is ready and retain the fallback. The mod re-injects the reader's font rule once per chapter on the verified reader view.

With source access, coordinate font registration with style resolution and invalidate affected font-dependent layout when the font becomes available. Preserve reading position and leave dictionary and notebook views alone. Verify first-open metrics against a later redraw with the same settings.

#### Capital spacing (`ntf_cpsp_fix`)

The old shaper applies the `cpsp` feature to mixed-case text. The mod clears that feature's lookup count in an in-memory font copy and registers the copy, leaving the original file unchanged.

With source access, control OpenType features at shaping time instead of modifying font tables. Do not enable capital-spacing behavior for ordinary mixed-case text. Preserve kerning, other positioning features and intentional all-capital typography.

#### Font-family quoting (`ntf_quote_fontfamily`)

Injected CSS can contain an unquoted family such as `Source Serif 4`, which WebKit rejects. The mod quotes eligible single-family declarations while preserving generic families and fallback lists.

With source access, serialize dynamic family names as correctly escaped CSS strings at the point where the stylesheet is built. Test digits, quotes and escapes as well as generic families and lists.

#### Page-boundary clipping (`ntf_pagecut_trim`)

Overlapping line boxes can put part of one line on each adjacent page. The mod separates pagination geometry from paint geometry and gives each complete line one owning page. Invalid geometry falls back to native painting.

With source access, retain full ink geometry and explicit line ownership in the page table. Fit complete lines to the viewport without using a shared rectangular cut through overlapping ink. Keep selection, annotations and saved anchors consistent. Check both sides of every corrected boundary across font and spacing changes.

#### Centered images (`ntf_center_images`)

The reader's broad alignment rule can override the author's centered standalone figures. Before pagination, the mod identifies affected image-only blocks and restores their centering in the live document.

With source access, scope the text-alignment override so it preserves figure layout. Mixed text/image blocks, already-centered images and intentional left alignment must remain unchanged.

#### Drop caps (`ntf_dropcap_fix`)

A large non-floating initial can inflate the first line box and shift pagination. The mod constrains narrowly identified initials before the page table is built; floating and positioned initials are excluded.

With source access, handle initial-letter geometry explicitly, or apply a narrowly defined compatibility correction before pagination. Distinguish deliberate author layout from a defect. Test floated, positioned and inline initials and navigation backwards into the chapter.

#### Shaping and repeated line preparation (`ntf_fast_shaping`)

Check whether the legacy shaper repeatedly searches the same font tables and shapes identical text runs more than once when opening a long chapter. The mod selects the available HarfBuzz-NG path when its compatibility dependencies are present, caches bounded shaped results, and skips line preparation only when every item is ready and none is a tab or inline object.

The switch can change glyphs, spacing and line breaks. Compare cached and uncached output with the same shaper. The mod also supplies missing justification classes, adapts vertical font-face handling, and protects the font dropdown during font unregistration and reload.

With source access, integrate the supported shaper throughout the text stack. Keep shaping, justification attributes, vertical substitutions and font lifetimes consistent. Use complete shaping inputs and stable font identity for any output cache; invalidate it when those inputs change. Avoid repeated preparation of already-ready lines while preserving tab and object calculations. Compare multilingual text and Nickel UI as well as chapter-opening time.

#### Mid-parse layout (`ntf_skip_parse_layout`)

Check whether WebKit lays out a long local chapter while parsing it and discards that layout before Nickel displays the chapter. The mod suppresses scheduled relayout during a bounded chapter-load window, preserving forced layout and normal behavior afterwards.

With source access, give the local reader document an explicit loading policy that defers unnecessary progressive layout until parsing completes. Scope it to the owning document, leave browser progressive rendering available, and end it on success, cancellation and destruction. Compare the final page table and normal settings/resize behavior.

#### Real small caps (`ntf_smallcaps`)

WebKit simulates small caps by shrinking uppercase letters to 70% of their original size, even when the font includes dedicated small-cap glyphs. This produces thinner strokes and uneven spacing.

With source access, pass the OpenType `smcp` feature directly to HarfBuzz when a book requests `font-variant: small-caps`. Preserve the original lowercase text during shaping. Keep existing uppercase letters at full size and retain synthetic small caps for fonts without the feature.

#### Local EPUB chunk delivery (`ntf_fast_epub_delivery`)

On affected Qt5 builds, `EpubNetworkReply` can insert fixed pauses between chunks of a local chapter. During a tracked load, the mod changes only the matching 100 ms timer to a zero-delay queued callback. Chunk contents, order, asynchronous delivery and receiver lifetime remain native.

With source access, deliver local data when the consumer is ready without a fixed inter-chunk delay. Keep event-loop yielding, cancellation and backpressure. Test callback order and receiver destruction; do not replace queued delivery with recursive synchronous calls.

#### Linked SVG images

`EpubNetworkReply` can lose detail when it routes linked SVGs through `image/x-kobo`. For `image/svg+xml`, skip the Kobo image handle and pass the original bytes and media type to WebKit.

### Sideloaded EPUB covers

The [EPUB cover section](#use-the-declared-epub-cover) describes the first-page behavior on Qt5 and the shared cover worker fix.

### Cover identity changes

The [Qt6 cover section](#retain-the-last-usable-cover-when-its-identity-changes) also describes the Qt5 defect and source-level proposal. NickelFix4 uses the same bounded, account-scoped cache with Qt5-specific function signatures. The desired-versus-cached identity model should be implemented in both firmware branches that share this behavior.

## Integration and acceptance

NickelFix attempts local compatibility checks rather than relying on a firmware-version whitelist. Missing symbols, changed code or unmatched memory assumptions leave the affected fix inactive. Some fixes share prerequisites. Passing installation checks is not proof of correctness for every book or device.

Kobo can remove these binary workarounds by implementing the corrections in the source that owns the behavior. Retain a stock comparison and focused regression tests for each change. Validate Kobo and Tolino account and UI paths separately where they differ, and measure storage and radio behavior on physical devices.

Use the [validation guide](validation.md) for regression tests and device acceptance. The [renderer analysis](kepub-reader.md) explains the Qt5 layout and text fixes.

## Standby timing

Five seconds after startup, the [compatibility check](compatibility.md#standby-timing) reads short Thumb instruction sequences from exported PowerManager methods. It derives member offsets once. It never searches live memory for plausible timers or timestamps and never calls suspend to test eligibility.

- Follow the timer load in `stop` to `QTimer::stop`. Check the constructor stores the result of `TimerFactory::getNewTimer` at that offset and starts the same timer. Another factory call creates a different timer.
- Read the byte store in `setDeepSuspend`. Require the constructor to initialise that byte and `canSuspend` to use it for the deep-suspend branch.
- Follow the UpdateRequest arm of `filter` to the wall-clock call and its 64-bit store. Match that member in the elapsed-time check, accounting for paired loads and separate low and high words. The `timeLastUsed` accessor reports a different timestamp.
- Decode the positive whole-second interval from the constructor’s MOVW instruction, checking the opcode and destination register (r1 on Qt 5, r3 on Qt 6). Use the live interval for scheduling. Verify the inactivity interval store, comparison and call from `suspend` to `canSuspend`. Check call destinations through the existing branch resolver. An unrecognised compiler pattern disables this feature.
- Verify the singleton construction path. Require static storage to lie in the same module’s writable memory or check the allocation size on the heap path. Check the live thread, timer ownership, repeating mode, timer type and agreement between the live inactivity interval and the recurring timer before installing the event filter. Require a positive whole number of seconds because Qt rounds very coarse timers. Reject intervals that could overflow the timing calculations.

Use twice that interval minus 120 ms as the ceiling (5880 ms for a three-second timer). This reserves 100 ms for timestamp skew and 20 ms before the next poll. Reject a starting target above the ceiling. Clamp each driver's starting target and lower bound to at least Nickel’s inactivity interval.

### Coexistence with other mods

A mod can intercept the eligibility check before standby detection starts. The live destination then differs from the original function. For standby discovery only, the branch resolver can also return the exact PLT slot after validating the call and its instruction boundaries. Check the owning module’s ARM jump-slot relocation, bounded symbol and string tables, exact function name and, for local definitions, the original address. Require an executable replacement in a different loaded module. Reject missing or duplicate matches. Direct branches and other features retain strict destination checks.

NickelFix neither calls the replacement during discovery nor rewrites the slot. Nickel still delivers the call through the installed hooks, including any permission vetoes.

### MediaTek feedback

The [published HWTCON kernel](https://github.com/kobolabs/Kobo-Reader/tree/master/hw/mt8113-libraC_vision7) starts power-down after controller idle. The XON timer starts at power-off. The suspend callback rejects a pending timer or a signal that changed in the last 60 ms. The framebuffer ioctl exposes a configured delay. It provides no live XON countdown.

At startup read HWTCON_GET_PWRDOWN_DELAY and the big-endian day delay from the device tree. The lower bound adds the power-down delay, XON delay rounded up to milliseconds and 60 ms settling time. Start with another 890 ms for submission to idle and scheduling. With a three-second interval and 500 ms power-down, 2750 ms XON gives a 3310 ms minimum and a 4200 ms start. With 4350 ms XON these become 4910 and 5800 ms. This remains a day-mode estimate even when the waveform changes. Missing or out-of-range data leaves the native timer alone.

Record successful display submissions in boot time. Consider polls from one inactivity interval minus 100 ms after submission. Calculate the time remaining to the display target in boot time and to Nickel’s inactivity deadline in wall time since UpdateRequest. Wait for the later deadline, leaving at least 20 ms before the next poll. Discard the delivery if either timestamp changes or Nickel’s inactivity interval has yet to elapse. A precise single shot delivers the original event, preserving Nickel’s permission and wake-alarm checks. Leave deep sleep alone.

For a deferred poll delivered within 50 ms of the display target, compare boot and monotonic clock deltas across synchronous delivery. At least one second asleep counts as a success. Otherwise check at most 128 new records via a private nonblocking /dev/kmsg cursor for an explicit HWTCON XON refusal between suspend entry and exit. Require a working cursor before installing the submission hook. No polling thread or extra suspend request is needed.

A later inactivity deadline can delay delivery beyond the sampling window. Such a delivery cannot confirm the earlier display target. These bounds are experimental. The filter observes all qualifying screen updates, including menus. It does not identify individual page turns.

### Qt update timing

Read the wall-clock timestamp at the discovered UpdateRequest offset. Use the same clock as Nickel and skip the display submission hook on both of these platforms.

- On mxc_epdc_fb, consider update ages from 100 ms up to but excluding Nickel’s inactivity interval. Start 50 ms after that interval and allow convergence to 5 ms after it. Leave at least 50 ms before the next poll. When a private kernel log cursor is available, check for a new kernel suspend error naming a device ending in `.epdc` during synchronous delivery. Without a cursor, use sleep feedback alone. After six confirmed sleeps reduce the 50 ms allowance to 5 ms. Leave already eligible polls alone. Never retry a listener veto.
- For the [SY7636 driver](https://github.com/kobolabs/b300-elipsa), the day delay starts at VCOM disable, after display work. Add 500 ms for estimated power-down to the rounded-up day delay for the lower bound. Start with another 1200 ms for display work. A 2750 ms delay and three-second interval give a 4450 ms start and 3250 ms minimum. Leave at least 50 ms before the next poll. Require readable suspend counters. A single new failure naming 1-0062 during the deferred poll counts as a panel refusal. The device name alone cannot establish XON as its cause.

### Recovery after a display refusal

On all three drivers, reduce the target by 50 ms every six qualifying sleeps until reaching the lower bound. Confirm a full batch at that bound before logging `stable at` and holding the target. Continue checking feedback while stable. The estimate survives book changes in memory. Restarting Nickel clears the history and reads the driver settings again.

A confirmed display refusal ends the hold. Raise the target by 150 ms up to the ceiling and reset the sleep count. Never request an extra suspend. Reduce the target by 50 ms every 30 qualifying sleeps during recovery. If two successive refused targets are within 50 ms, set a learned minimum 50 ms above the higher of the two, capped at the ceiling. Double the batch size up to 120 sleeps. A more distant refusal resets the batch size to 30. Respect both the computed and learned minima.

Only sustained sleeps observed during sampled deferred polls count toward a reduction and clear the refusal count. Three confirmed refusals without such a sleep, or another refusal at the ceiling, remove the filter for the session. A listener veto or immediate wake alone cannot raise the target.

### Returning to native timing

When the filter disengages, the log records the display driver, reason, current target and ceiling. It distinguishes a display refusal at the ceiling from three refusals without sustained sleep and six consecutive inconclusive samples. Clock, suspend counter and kernel log errors identify the failed sampling step. Timer errors identify the changed property or failure to start the deferred timer. A cancelled individual poll leaves the filter in place.

Discard a pending delivery if the update timestamp changes, the timer stops or changes ID, deep sleep starts or the clock falls behind the target. Nickel retains its recurring timer. A change to the expected timer properties, missing sample telemetry or six consecutive inconclusive samples removes the event filter. On HWTCON the log cursor closes and the installed ioctl hook passes calls through without recording submissions. Restarting Nickel probes capabilities again.
