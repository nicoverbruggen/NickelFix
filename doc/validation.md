# Validation

Use the [package minimums and fix coverage](compatibility.md) to choose devices. Start with the minimum for each firmware line and repeat on the firmware you plan to support. Include older and newer Kobo hardware, with and without Bluetooth, and Nickel-based Tolino. Use the [reference builds](compatibility.md#reference-builds) to reproduce a specific code path.

Check package installation, startup, settings after an upgrade and removal separately from each fix. Compare the same book or action with the fix off and on. When a prerequisite is missing, verify that Nickel keeps its stock behavior and unrelated fixes still work.

## Building

Use Docker, or set `CONTAINER_ENGINE=podman`. The [build script](../tools/build.sh) pins the SDK images by digest. The repository includes NickelHook. Use `--version VERSION` to override the build version.

```sh
./build.sh
./build.sh --qt 5
./build.sh --qt 6
```

The default builds both targets sequentially, with `JOBS` and `KOBUILD_CPUS` defaulting to one. Packages are written to `build/qt5/KoboRoot.tgz` and `build/qt6/Kobo.tgz` with a copy of `LICENSE` beside each archive. Builds do not install or publish anything.

Before copying either archive to its output directory, the build validates archive contents, permissions, ARM hard-float ABI, Qt dependencies and patch separation. Qt6 builds also run the My Books grid, firmware-guard, Wi-Fi idle, cover-cache and reader regressions against the ARM SDK libraries under QEMU, then reject Qt5 patch entry points in the package. CI uploads the matching packages as `NickelFix4` and `NickelFix6`, using the tag as the version for tag builds.

The Qt5 fixes live in `src/nickel-qt5/`, grouped under `kepub-reader`, `connectivity`, `input`, `sync`, `covers` and `library`. The Qt6 reader fixes live in `src/nickel-qt6/reader`. Both versions use the cover cache and bridge in `src/common/covers`.

## Headless regression tests

Use an existing native Qt6 SDK with Qt DBus. Tests do not open windows. Make `dbus-run-session` and `dbus-daemon` available before configuring CMake to include the Bluetooth activation test. CI runs this test with native Qt5 in the Qt5 package job.

```sh
cmake -S test -B build/tests -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/platform
cmake --build build/tests -j 1
ctest --test-dir build/tests --output-on-failure
python3 -m unittest discover -s test -p 'test_*.py'
node --test test/highlight_range.cjs
node --test test/weight.cjs
```

Run `ctest --test-dir build/tests -R bluetooth_activation --output-on-failure` to check the Bluetooth query alone. The test starts a private bus with activatable Bluedroid and BlueZ services. For each service, the real Wi-Fi idle query must report Bluetooth off and leave the service stopped. The test then starts the service and checks that the same query sees a powered adapter. This does not require a radio.

Firmware-guard regressions reject changed local instructions, wrong call targets, invalid memory ranges, unsupported detour prologues (including PC-relative instructions), and incomplete chapter lifecycle hooks. They also check that unrelated code changes do not disable a matching signature. ARM checks exercise the shaper selector with 32-bit pointers. Runtime acceptance must verify that matching code activates, unrelated library changes remain accepted, and changed local code with unchanged exported symbols stays inactive. The sync regression exercises the actual hook bodies: ordinary requests, nested cleanup, exceptions, ordinary price-lookup return values, disable behavior and another thread's price request during cleanup. The Wi-Fi suite covers confirmed off, on, unknown and delayed Bluetooth replies; invalidation by suspend and radio changes; repeated callbacks; shutdown vetoes; deletion during pending work; and the function fingerprint fallback. Renderer regressions cover page geometry. Replacement regressions check that only empty regular-file markers are removed and nonempty files, symlinks and directories are preserved. Package checks require empty markers at the known NickelTypeFix installation paths and reject the removed line-spacing hook.

## Device acceptance

Install the complete package for the target firmware. On Qt5, check that the installer replaces NickelTypeFix and preserves its settings. Check startup and uninstall. Use the [reader fixtures](reader-fixtures.md) to compare [Qt5 renderer behavior](kepub-reader.md) with each fix off and on. Change typography, close the book and reopen it. Check Wi-Fi idle behavior with Bluetooth on, off and unavailable, with active sync and with other reader mods installed.

Check that NickelModManager displays the name, version and description from `.adds/nickel-fix/mod.manifest`. Compare the manifest’s SHA-256 with the installed library. Repeat after an upgrade and verify that uninstall removes the manifest.

On a disposable installation, interrupt startup while the plugin is parked. Check that the next boot runs without the mod. Reinstall the archive and confirm that the plugin returns to its normal location after startup. The restore thread test simulates a refused launch. A failed launch must leave the plugin parked.

## Compatibility checks

Both packages check the functions they use at startup. They do not select cover fixes by firmware version. Missing symbols, changed instruction patterns or unmatched memory assumptions leave the affected fix inactive, so unrelated firmware changes do not require a new whitelist entry. Some fixes share prerequisites, so a failed check can disable more than one fix. After updating firmware, check `nickel-fix.log` for inactive fixes. An active status means installation checks passed, not that every book or rendering path has been tested.

NickelHook keeps a boot failsafe armed during initialization. If startup fails before it restores the plugin filename, the next boot leaves the plugin unloaded. A hung device may need a forced restart. The failsafe does not detect later crashes or rendering errors. Code patches affect process memory, not the firmware libraries on disk.

Renderer instruction patches require matching code patterns, and detours accept only inspected eight-byte prologues. The shaper selector requires a matching GOT setup, spill and reload sequence, readable module ranges and a writable Boolean selector. Mid-parse layout requires both chapter-start and chapter-finished hooks. The Wi-Fi correction checks its predicate's instruction fingerprint before accessing private timestamp fields. For the inline battery slot, it checks the whole function, its relocated calls, and the settings vtable reference. The native shutdown entry must restore the Bluetooth timestamp before permission callbacks. An unmatched slot or shutdown binding leaves this path inactive.

Sync suppression requires the cleanup and wishlist-change hooks and the Boolean `PriceReceiver::getPrice` entry point in the same loaded `libnickel` module. Local signatures cover cleanup, wishlist loading and price lookup. Relocated calls and data references must resolve to their expected symbols before their addresses are excluded from comparison. A changed instruction or unresolved dependency disables suppression. The checked entry detour covers virtual calls; `PriceProvider::requestPrices` and its vector return remain untouched. Suppression is thread-local, ends when cleanup returns or throws, and pauses during wishlist-change signal delivery.

The ARM guard tests read the ELF dynamic table across adjacent mappings with different permissions. A readable entry in the next mapping must work. A gap, a truncated entry or a missing table must leave the feature off.

Test the split Wi-Fi predicate and the inline battery callback separately. In both cases, keep Bluetooth off and wait for Nickel’s own shutdown request. Repeat with Bluetooth powered and with its state unavailable.

On MediaTek firmware 4, boot with Bluetooth off and Wi-Fi on. Let the idle watchdog check Bluetooth. Verify that the check does not start `com.kobo.mtk.bluedroid`. Turn Bluetooth on in Nickel for the first time since boot. The switch must become usable again and device discovery must work.

Repeat from a cold boot with Wi-Fi off. Test the first toggle from Home, after closing a book and after sleep and wake. Check discovery and an active connection with NickelFix alone, then with other installed mods. On a BlueZ reader, check the initial service state and confirm that a status query leaves it unchanged. On a reader without Bluetooth, confirm that a missing adapter does not block the ordinary Wi-Fi idle check. With the Qt6 package, compare stock radio behavior before and after installation.

## Clara BW frontlight

Use an [affected P365 build](compatibility.md#clara-bw-frontlight) and compare `uname -v` with the startup decision in `nickel-fix.log`. Repeat with `nf_p365_frontlight:0`, with the fix enabled and with `nf_enabled:0`. Restart after each change. Check an N365 and an unknown build as controls. A missing hardware ID, a changed command or a different call target must leave this fix inactive.

Turn off automatic warmth. At minimum warmth and again with some warmth selected, use Nickel’s brightness panel to step from 98% through 100% and back down. Check the displayed value, the white-channel command and the light itself. With the fix active, expect commands 98, 99, 99, 99, 98. Confirm the color stays steady, the slider reaches 100% and the first decrement selects 99%. The next decrement should dim the light. Check off and minimum brightness separately.

Repeat with an animated change and cancel it partway through. At 100%, check sleep and wake, then restart. Verify the saved level, the restored level and the first step down. Repeat with other reader mods enabled. An existing 99% command must stay at 99%. Command traces cannot establish physical light output.

## Linked SVG images

Open the [compass fixture](reader-fixtures.md#linked-svg-images) with `ntf_svg_images:0`, then restart with `ntf_svg_images:1`. The first compass should sharpen to match the next two. The data URL, inline SVG and striped PNG should stay unchanged.

## Wishlist sync

Compare the same populated wishlist with `nf_sync_prices:0` and `nf_sync_prices:1`. Restart Nickel between runs. Check the startup log for `wishlist cleanup price suppression enabled` in the enabled run. Keep My Wishlist closed and leave the server wishlist unchanged.

1. Sample Nickel after startup and again before selecting **Sync now** from Home. Count `syncstateworker` and `Qt HTTP thread` entries in `/proc/<pid>/task/*/comm`. Record `Threads` and `VmSize` from `/proc/<pid>/status`. Use the same time after boot and sampling interval for both runs.
2. Keep sampling until after **Sync complete**. Compare the peaks and the counts that remain after sync. Workers can remain from startup. `VmSize` measures virtual address space. Use `VmRSS` to check resident memory separately.
3. In a controlled test, use matching volumes without cached prices and delay price responses. Verify that cleanup requests prices with the fix off and skips those requests with it on. Check that purchased items leave the wishlist in both runs. If sync empties the test wishlist, repeat with a populated one.
4. Open My Wishlist separately and confirm that visible prices still update. Check Store prices too. These requests can start their own workers.

## KEPUB highlight endpoints

Use a multi-page KEPUB chapter with an anchored heading, a paragraph ending in “Before the final sunset.” and an `<hr/>` with two ems of space above it. Give the heading and each paragraph a distinct `koboSpan` ID. Start with a fresh copy for each run.

1. With `nf_highlight_range:0`, long-press “final” and drag the end handle into the gap just above the divider. Dismiss the menu and turn the page. On affected firmware, the next page is highlighted and the saved bookmark has empty text and an end at the heading.
2. Enable the fix, restart and repeat. The next page should be clear. Turn back and reopen the book after a restart. Only “final sunset.” should be highlighted. For the exact paragraph above, both bookmark paths should identify that paragraph with offsets 11 and 24.
3. Save an ordinary word, then extend the first highlight into the paragraph after the divider. Check that the new endpoint follows the handle and the other highlight stays intact. Existing broken bookmarks should remain unchanged.

## Tap gestures

On compatible Qt5 firmware, confirm that a fresh configuration and one missing `nf_tap_idle` both enable the on-demand timer. Upgrade with `nf_tap_idle:0` and confirm that the stock timer stays active. Test both settings on the same firmware. Count `TapGesture` timer events at idle before and after interaction. Compare short taps, holds through release, double taps, a single tap with double taps enabled, movement outside the target, touch cancellation and rapid repeats. Send a real `TouchCancel` before the deadline. A release is a different event. Verify that no menu appears after the deadline and the next tap works. Repeat with a custom `LongPressInterval` under `[ApplicationPreferences]`. Measure from the start of Nickel’s stopwatch. Confirm the hold never fires early and that the gesture timer stops after recognition or reset. Check that the widget still handles its own double-tap deadline. Change a required call target and confirm the hook stays inactive. Remove event counters before measuring GUI and process CPU. Compare unplugged discharge over matching reader sessions with the same radio and light settings.

## My Books grid setup

The offscreen `book_grid` test checks the parent selection with a grid, a list, a missing or ambiguous page and a changed widget tree. It also checks that adding tiles preserves the selected parent and that parenting the hidden page keeps Home selected until the stack switches pages.

1. On a Qt5 Kobo with the grid fix available, use a library with at least two pages. Set `nf_book_grid:0`, restart and open My Books in cover view from Home. Record the visible tile bounds, labels and covers. Return Home and reopen My Books.
2. Repeat with a fresh configuration and one missing `nf_book_grid`. Both should enable the fix. Set `ntf_log:1` and restart for diagnostics. Look for `My Books grid widgets active` at startup and `My Books grid widgets using page parent` when the grid is built. From Home, also check for `My Books grid using Home stack`. Buffered messages can appear on the next visit. Confirm that Home stays visible until Nickel switches pages. Compare the same tiles, page forward and back, switch to list view and back, change sort, open a tile and check its menu. Repeat after a restart. Confirm the list still uses the stock widget tree.
3. In a disposable build, change one digit of the controller signature or the expected base call target. Expect `My Books grid widgets inactive`, normal navigation and no message about using the page parent. Check that the EPUB cover fix still works. Restore the original build.
4. To profile construction, time `GridLibraryView`, its `DragonLibraryView` base, the navigation tabs, each `GridViewItemWidget` and each layout insertion separately. Count `QEvent::StyleChange` during insertion. Compare with a Qt6 Kobo before considering a Qt6 change. Constructor times include child construction.
5. For timing, remove instrumentation and switch off verbose logging. Alternate the grid setting between fresh starts and restore the same library and thumbnails each time. Time the tap through the first full grid refresh. Record the last cover update separately. On a reader, measure from touch release and exclude the tab highlight. Framebuffer changes can precede the visible e-ink refresh.

## Books menu and text size

1. Open **My Books → Books → ⋯** in cover and list view. Compare **Rescan books** and **Regenerate EPUB covers** with **Manage books**. Each action should appear once and use a `MenuTextItem` with a `RegularElidableLabel`. Check the typeface, text size, left inset, row height and separators. The menu must fit on screen.
2. On Kobo 4.x, turn on **Beta Features → Large Print Mode** and move **Font Scale** to its maximum. On Kobo 6.x, select the largest **Settings → Accessibility → Display & text size** value. Reopen the menu without restarting Nickel. Repeat at the default size and after a restart. Check a small screen and both orientations on a reader that rotates.
3. Tap each action and check that the menu closes. Verify the import and cache behavior below. Check that the warning, Cancel, Generate, progress bar, result and OK all fit. Dismiss and reopen the menu several times. Check that a single tap still starts only one operation.
4. In disposable builds, omit each menu factory symbol in turn. Expect only stock actions. Omit a confirmation dialog symbol and expect Rescan books to remain available. Check that automatic cover selection still works in each case.

## Sideloaded EPUB covers

Use an ordinary EPUB with a distinctive JPEG marked `cover-image`, a matching legacy cover ID and a visibly different first spine page. Use a fresh filename for each import. Keep a KEPUB as a control.

1. On a Qt5 Kobo that renders the first page at import, set `nf_epub_cover:0` and restart. Import the EPUB and open My Books. Compare the screen and all three native JPEGs with the first page and the declared artwork.
2. Enable the fix and restart. The old files must remain unchanged. Open the Books menu in both list and cover view. Choose Regenerate EPUB covers and cancel. Check all files again. Repeat and confirm. Check the number of regenerated covers. Without restarting Nickel or navigating away, wait for the declared artwork to replace the old cover on screen. Check all three regenerated JPEGs. Repeat in list view, after a restart and with a fresh import. Check that the EPUB bytes and the KEPUB covers remain unchanged.
3. Repeat with both store-cover fixes disabled. Try a missing declaration, a conflicting legacy ID and invalid JPEG data. Each must preserve the native first page. A changed worker call or missing ZIP reader must leave this fix inactive.
4. On a Qt6 Kobo that imports the declared artwork, compare stock and NickelFix6 with the same book. Both should use the declared JPEG at import. On a disposable library, remove all three EPUB cache files and restart. Use the menu for the NickelFix run. Stock Nickel should regenerate the first page. With the fix enabled, Nickel should regenerate the declared JPEG.
5. With the fix enabled, remove only the test EPUB’s `N3_LIBRARY_GRID` file and reopen My Books. Check that the other two files stay unchanged. My Books can use `N3_LIBRARY_FULL` without regenerating the grid file.
6. In a library with multiple pages, regenerate covers from page two. Dismiss the result and verify that the same books appear on the same page. Repeat in both layouts and after cancelling mid-pass.
7. With a mismatched memory cache signature, confirm the action still regenerates the files and suggests restarting Nickel.
8. On both Qt5 and Qt6 Kobo readers, use a test profile with Home enabled. Open a sideloaded EPUB so it appears in current reads. Start with distinct stale thumbnails. Check Home before regeneration, then regenerate from My Books with the EPUB off the current page. Return Home without restarting. Verify the declared artwork, the same progress and unchanged KEPUB artwork. Also put three unread EPUBs with stale covers in the My Books preview on Home. Regenerate and check all three on the **first** return to Home. A second visit can hide a missed refresh. Repeat with both store-cover fixes disabled and with a KEPUB in the preview. With an unmatched volume getter, check that My Books still refreshes and the result suggests restarting Nickel.
9. Repeat with a legacy cover ID alone in an EPUB 2 book and an EPUB 3 book. Include a large EPUB over 32 MiB with a small JPEG and a first page that adds margins. Check both fresh import and regeneration. Compare the artwork and aspect ratio in all three sizes. On the same Qt6 firmware, compare regenerated files with the original import.
10. Mix supported books with missing, duplicate, unresolved and conflicting declarations, a damaged JPEG and a JPEG over 4 MiB. Include valid JPEGs between 2 and 4 MiB and examples with one to three trailing zero bytes. Append four zero bytes or a single nonzero byte after the end marker and verify that both examples are skipped. Record file hashes and modification times before regeneration. Only supported books should get new images. Check the skipped book count and verify persistence after restart. Also test a missing library mapping, a shared image ID and a failed database open. None should change the affected files. An image ID with no library record does not count as a skipped book.
11. On the Qt6 Kobo, rescan twice and regenerate at least seven books. Check every visible cover. On both Qt5 and Qt6 Kobo readers, import 200 supported EPUBs with distinct cover art. Replace some images with stale artwork. Leave several books on other pages without any cached images. Confirm the warning, check the progress bar and cancel partway through. Verify that finished covers remain and there are no temporary images. Repeat to completion. Match all 600 images to their books without visiting other pages, then restart and verify the images and book hashes again.
12. In a disposable build, delay generation for over a minute. Check that the warning can be dismissed, navigation works and a second pass cannot overlap the first. Release the worker and check the original images. Simulate a truncated write and verify that the dialog reports a failure and the next book completes. Disable a content setter signature and check that only regeneration disappears.
13. Import an EPUB with a self-contained SVG cover and a different first page. Use a `viewBox` without explicit dimensions, a border and lettering drawn with paths. Reuse shapes with both `href` and `xlink:href`. Check the border, lettering and white background in all three sizes. Start again with the first page cached, regenerate and compare the results with the fresh import after a restart. Repeat with an empty SVG, a missing target and an external image. Regeneration must skip those books and preserve their cached covers.

## Rescan books

1. On both Qt5 and Qt6 Kobo readers, copy a new book into a running test device without triggering import. Choose Rescan books in the Books menu. Wait for the import to finish and the new book to appear. Repeat with no new files and check for duplicates.
2. Repeat in list and cover view with `nf_epub_cover:0`. Expect Rescan books alone. With the cover fix enabled and a mismatched plug manager signature, expect Regenerate EPUB covers alone. With `nf_enabled:0`, expect neither action.

On a Nickel-based Tolino, import a sideloaded EPUB and record the hash of its single cover file. Check that the Books menu offers Rescan books and hides Regenerate EPUB covers. Rescan a second book and verify that the first cover stays unchanged. Check that the three Kobo cover hooks stay inactive.

## Library covers

Run both checks on each firmware build. Use a store fixture with two visibly different covers. Keep the book and account IDs the same.

1. Change the cover ID from A to B while the library is closed. Make B unavailable. Check that the library still shows A after deleting A’s native file and restarting. Confirm that Nickel requests B and that its cache has no copy of A under B’s name. Supply a valid native B and check that it takes priority. Repeat with `nf_cover_fallback:0`.
2. Start from a fresh fixture. Serve B on the first request. Check that B replaces A, then block downloads and restart. Verify the [saved thumbnail](kobo-engineering.md#validation-and-limits) by comparing the artwork with B. A visible fallback can hide a missing thumbnail. Repeat with `nf_cover_persist:0`.

On Qt5 and Qt6, check both fixes after relinking. Keep the worker field offsets and call targets unchanged. Move a private data block with its neighbouring symbols and update every reference to it. Then change one reference, one call target or one instruction at a time. Each change must disable the fix that depends on that function. A mismatch in the shared filename helper must disable both store fixes and hide Regenerate EPUB covers. EPUB cover selection and Rescan books should remain available.

On Qt6, enable all three cover fixes together. Check that installing the EPUB writer hook does not disable fallback. In disposable builds, change one expected signature at a time. A parser mismatch should disable only fallback. A provider worker mismatch should disable only persistence. An EPUB worker mismatch should hide Regenerate EPUB covers and leave both store fixes active. A plug manager mismatch should hide only Rescan books. Check the menu and the startup log in each case.

## Qt6 reader typography

Reader-resource tests run preflight before ordinary C++ static initialization. They reject duplicate or unknown correction anchors, preserve unrelated resources, prevent repeated rewriting and check enabled, disabled and unfamiliar cache keys. The default tests use script fragments. For a release, pass a disposable directory of extracted stock reader scripts for each target firmware to `build/tests/reader_assets`. Check the reported directory count. Run `NFX6_ENGINE=/path/to/weight-bundle.js.patched node --test test/weight.cjs` on each rewritten weight bundle. The JavaScript tests cover Kobo and Tolino slider changes and fixed-layout handling.

Check that Nickel reaches Home in one startup. Open a reflowable book and compare each slider position at the same passage. Include publisher stroke declarations, bold and italic words, both reading themes and stored pages. Check the Before and After previews, page turns, closing and reopening the book, and disabling the fix.

Compare the same passage at the same font, size and weight with `nf_no_hinting` on, off and on again. Verify that toggling it changes glyph pixels and that restoring the setting restores the original pixels. Check the WebEngine hinting log on a fresh book open.

For Qt6 drop caps, compare the first three lines of the same chapter with `ntf_dropcap_fix` disabled and enabled. Confirm that the oversized inline initial remains visible and the first two line gaps match. Repeat independently of reader weight.

## Standby timing

For each fallback, check for one `returning to native timing` entry with the correct driver, reason, target and ceiling. Exercise a refusal at the ceiling and six inconclusive samples at the same target separately. Confirm that only the former reports `display refusal at ceiling`. A new display update that cancels a single delivery should produce no fallback entry.

Build both packages and run the Qt 6 standby_trial test. The test decodes a synthetic layout with all four members moved. It rejects conflicting fields, changed branch destinations, an inverted event check and non-executable code. On each firmware, check nickel-fix.log for the verified interval, update, timer and deep-suspend offsets, followed by standby timing active or inactive. Verify that a valid PowerManager with missing display evidence leaves normal timing in place. The old standby-trial marker must have no effect. Use a build without the filter as the control. Verify that unknown drivers, mismatched PowerManager code, unexpected timers and missing required telemetry leave the native schedule intact. Exercise three- and four-second intervals in the synthetic constructor and check the computed driver minima. Reject a zero or fractional-second period, the wrong register and a MOVT replacing MOVW. On HWTCON, change the Qt update timestamp during a deferral and verify cancellation. Delay delivery more than 50 ms past the display target through the inactivity check and verify that the sleep does not advance learning.

On each driver, check that one confirmed display refusal increases the target by 150 ms up to twice the period minus 120 ms. Verify that 29 sampled sleeps leave the target unchanged and the thirtieth lowers it by 50 ms without crossing the original minimum. Repeat a refusal within 50 ms of the previous refused target and check that the log reports 60, then 120 sleeps per step. Check that the count stays capped and a more distant refusal returns it to 30. Verify that repeated nearby refusals stop reductions 50 ms above the higher refused target, subject to the ceiling. Expect `stable at` only after a full batch at the minimum. Verify that subsequent sleeps hold that target and another confirmed refusal resumes recovery. Confirm that a sampled sustained sleep resets the refusal count. Repeat with identical variable page intervals on both builds and compare actual turn timestamps, missed slots, sleep share and charge used. Check that lost feedback, six consecutive inconclusive samples, three refusals without sustained sleep or another refusal at the cap return control to Nickel. On EPDC, verify that unrelated kernel failures and missing log access never trigger backoff and that each deferral leaves at least 50 ms before the next poll.

Before a reading run, boot with the other mods loaded. Check the current boot’s log for each `verified redirected call`, `verified PowerManager` and finally `standby timing active`. Repeat with different hook providers. The ARM regression test changes the live destination twice and checks that the original relocation still matches. It rejects missing, ambiguous or mismatched metadata. Startup verification alone does not establish a change in sleep duration.

Keep the reader, light, radio state, book and turn schedule fixed. Alternate early and late taps after resume. Match display submissions to the kernel suspend entry, XON errors, retries and actual sleep time. Account separately for book opening. On HWTCON check the submission window. On Libra 2 compare awake time and refused eligibility checks by tap phase. On Elipsa check SY7636 failures and total sleep against the control. Missing display telemetry cannot establish that the panel was idle. Check new updates, permission vetoes, scheduled alarms, manual sleep, wake and ordinary input before extending coverage.

For adaptive HWTCON tests, record startup power-down, XON delay, target and feedback availability. Compare against the control on the same book and schedule. Match each target change to actual sleep or a driver refusal in that attempt. Separate pending timers, settling errors, unrelated failures and immediate wakes. Compare sustained sleep per turn and missed turns. Repeat unchanged on a second model and check both day and night behavior before broadening coverage. Replaying a log tests classification only.
