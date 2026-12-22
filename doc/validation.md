# Validation

## Building

Use Docker, or set `CONTAINER_ENGINE=podman`. The [build script](../tools/build.sh) pins the SDK images by digest. The repository includes NickelHook. Use `--version VERSION` to override the build version.

```sh
./build.sh
./build.sh --qt 5
./build.sh --qt 6
```

The default builds both targets sequentially, with `JOBS` and `KOBUILD_CPUS` defaulting to one. Packages are written to `build/qt5/KoboRoot.tgz` and `build/qt6/Kobo.tgz` with a copy of `LICENSE` beside each archive. Builds do not install or publish anything.

Before copying either archive to its output directory, the build validates archive contents, permissions, ARM hard-float ABI, Qt dependencies and patch separation. Qt6 builds also run the My Books grid, firmware-guard, cover-cache and reader regressions against the ARM SDK libraries under QEMU, then reject Qt5 patch entry points in the package. CI uploads the matching packages as `NickelFix4` and `NickelFix6`, using the tag as the version for tag builds.

The Qt5 fixes live in `src/nickel-qt5/`, grouped under `kepub-reader`, `connectivity`, `input`, `sync`, `covers` and `library`. The Qt6 reader fixes live in `src/nickel-qt6/reader`. Both versions use the cover cache and bridge in `src/common/covers`.

## Headless regression tests

Use an existing native Qt6 SDK. Tests do not open windows.

```sh
cmake -S test -B build/tests -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/platform
cmake --build build/tests -j 1
ctest --test-dir build/tests --output-on-failure
python3 -m unittest discover -s test -p 'test_*.py'
node --test test/weight.cjs
```

Firmware-guard regressions reject changed local instructions, wrong call targets, invalid memory ranges, unsupported detour prologues (including PC-relative instructions), and incomplete chapter lifecycle hooks. They also check that unrelated code changes do not disable a matching signature. ARM checks exercise the shaper selector with 32-bit pointers. Runtime acceptance must verify that matching code activates, unrelated library changes remain accepted, and changed local code with unchanged exported symbols stays inactive. The sync regression exercises the actual hook bodies: ordinary requests, nested cleanup, exceptions, ordinary price-lookup return values, disable behavior and another thread's price request during cleanup. The Wi-Fi suite covers confirmed off, on, unknown and delayed Bluetooth replies; invalidation by suspend and radio changes; repeated callbacks; shutdown vetoes; deletion during pending work; and the function fingerprint fallback. Renderer regressions cover page geometry. Replacement regressions check that only empty regular-file markers are removed and nonempty files, symlinks and directories are preserved. Package checks require empty markers at the known NickelTypeFix installation paths and reject the removed line-spacing hook.

### USB handoff

Run `ctest --test-dir build/tests -R '^usb_handoff$' --output-on-failure`. The fake device records the order of operations. Expect at most one retry on a busy mount, no export after a failed unmount, and no remount while the host may still own the volume. Check unplug during preparation, repeated events, conflicting ownership and recovery from failed controller shutdown or remount.

The Python lock test pauses the adapter during binding, kills the parent and issues removal. Removal must wait until the adapter exits. To check a Nickel-only restart, simulate the surviving helper bind mount with a pending ticket and failure marker. Leave the onboard configuration and uninstall marker inaccessible. Expect the recovery warning on startup. Repeat with only the pending ticket. Expect instructions to eject before unplugging even if the helper stopped before it could record a failure. Repeat with only the failure marker after a rejected add and disable reinstallation. Verify that the adapter still handles removal, leaves local storage mounted and clears the warning. Clear and recreate the failure marker to verify that the watcher stays active. The plugin must remain installed and must not create files under the unmounted directory.

Use a disposable MediaTek firmware guest and a scratch FAT32 volume to check Nickel’s error handling. Substitute a helper that logs both events, returns failure on `add` and does nothing on `remove`. Connect and disconnect twice. Check the displayed status and the event log against the actual mount and controller state. Expect the volume to stay mounted even if Nickel reports a connection. Never run repair on a mounted or exported volume.

Verify that `USB=1` is recognized with a mains supply and that `USB=0` takes precedence over charger status. Enable `nf_usb_handoff` on a disposable test system. Check the startup log and verify that the helper covers only the recognized firmware script. Cancel once, then connect twice. Verify the host mount and the restored local mount against the same partition. The two mounts must never overlap. Hold a deleted file and a mapping across the next attempt. Expect a warning, no host access and an intact local mount. Release both references, unplug and connect again.

Inject a bind failure before and after the LUN assignment. Verify that rollback clears both the controller and the backing file. Fail the first local remount and check the automatic retry. Keep it failing and verify that the ticket survives. Clear the fault and repeat removal twice. Expect a single restored mount. Test rapid reconnect and restart. With NickelADB installed, check the inactive log, unchanged helper and normal connection flow. Confirm physical host writes, ejection, controller shutdown, remount, recovery and coexistence on spare hardware before release.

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

## Linked SVG images

Open the [compass fixture](reader-fixtures.md#linked-svg-images) with `ntf_svg_images:0`, then restart with `ntf_svg_images:1`. The first compass should sharpen to match the next two. The data URL, inline SVG and striped PNG should stay unchanged.

## Wishlist sync

Compare the same populated wishlist with `nf_sync_prices:0` and `nf_sync_prices:1`. Restart Nickel between runs. Check the startup log for `wishlist cleanup price suppression enabled` in the enabled run. Keep My Wishlist closed and leave the server wishlist unchanged.

1. Sample Nickel after startup and again before selecting **Sync now** from Home. Count `syncstateworker` and `Qt HTTP thread` entries in `/proc/<pid>/task/*/comm`. Record `Threads` and `VmSize` from `/proc/<pid>/status`. Use the same time after boot and sampling interval for both runs.
2. Keep sampling until after **Sync complete**. Compare the peaks and the counts that remain after sync. Workers can remain from startup. `VmSize` measures virtual address space. Use `VmRSS` to check resident memory separately.
3. In a controlled test, use matching volumes without cached prices and delay price responses. Verify that cleanup requests prices with the fix off and skips those requests with it on. Check that purchased items leave the wishlist in both runs. If sync empties the test wishlist, repeat with a populated one.
4. Open My Wishlist separately and confirm that visible prices still update. Check Store prices too. These requests can start their own workers.

## Tap gestures

On compatible Qt5 firmware, confirm that a fresh configuration and one missing `nf_tap_idle` both enable the on-demand timer. Upgrade with `nf_tap_idle:0` and confirm that the stock timer stays active. Test both settings on the same firmware. Count `TapGesture` timer events at idle before and after interaction. Compare short taps, holds through release, double taps, a single tap with double taps enabled, movement outside the target, touch cancellation and rapid repeats. Send a real `TouchCancel` before the deadline. A release is a different event. Verify that no menu appears after the deadline and the next tap works. Repeat with a custom `LongPressInterval` under `[ApplicationPreferences]`. Measure from the start of Nickel’s stopwatch. Confirm the hold never fires early and that the gesture timer stops after recognition or reset. Check that the widget still handles its own double-tap deadline. Change a required call target and confirm the hook stays inactive. Remove event counters before measuring GUI and process CPU. Compare unplugged discharge over matching reader sessions with the same radio and light settings.

## My Books grid setup

The offscreen `book_grid` test checks the parent selection with a grid, a list, a missing or ambiguous page and a changed widget tree. It also checks that adding tiles preserves the selected parent and that parenting the hidden page keeps Home selected until the stack switches pages.

1. On Kobo 4.46.23852, use a library with at least two pages. Set `nf_book_grid:0`, restart and open My Books in cover view from Home. Record the visible tile bounds, labels and covers. Return Home and reopen My Books.
2. Repeat with a fresh configuration and one missing `nf_book_grid`. Both should enable the fix. Set `ntf_log:1` and restart for diagnostics. Look for `My Books grid widgets active` at startup and `My Books grid widgets using page parent` when the grid is built. From Home, also check for `My Books grid using Home stack`. Buffered messages can appear on the next visit. Confirm that Home stays visible until Nickel switches pages. Compare the same tiles, page forward and back, switch to list view and back, change sort, open a tile and check its menu. Repeat after a restart. Confirm the list still uses the stock widget tree.
3. In a disposable build, change one digit of the controller signature or the expected base call target. Expect `My Books grid widgets inactive`, normal navigation and no message about using the page parent. Check that the EPUB cover fix still works. Restore the original build.
4. To profile construction, time `GridLibraryView`, its `DragonLibraryView` base, the navigation tabs, each `GridViewItemWidget` and each layout insertion separately. Count `QEvent::StyleChange` during insertion. Compare with Kobo 6.1.286258 before considering a Qt6 change. Constructor times include child construction.
5. For timing, remove instrumentation and switch off verbose logging. Alternate the grid setting between fresh starts and restore the same library and thumbnails each time. Time the tap through the first full grid refresh. Record the last cover update separately. On a reader, measure from touch release and exclude the tab highlight. Framebuffer changes can precede the visible e-ink refresh.

## Books menu and text size

1. Open **My Books → Books → ⋯** in cover and list view. Compare **Rescan books** and **Regenerate EPUB covers** with **Manage books**. Each action should appear once and use a `MenuTextItem` with a `RegularElidableLabel`. Check the typeface, text size, left inset, row height and separators. The menu must fit on screen.
2. On Kobo 4.x, turn on **Beta Features → Large Print Mode** and move **Font Scale** to its maximum. On Kobo 6.x, select the largest **Settings → Accessibility → Display & text size** value. Reopen the menu without restarting Nickel. Repeat at the default size and after a restart. Check a small screen and both orientations on a reader that rotates.
3. Tap each action and check that the menu closes. Verify the import and cache behavior below. Check that the warning, Cancel, Generate, progress bar, result and OK all fit. Dismiss and reopen the menu several times. Check that a single tap still starts only one operation.
4. In disposable builds, omit each menu factory symbol in turn. Expect only stock actions. Omit a confirmation dialog symbol and expect Rescan books to remain available. Check that automatic cover selection still works in each case.

## Sideloaded EPUB covers

Use an ordinary EPUB with a distinctive JPEG marked `cover-image`, a matching legacy cover ID and a visibly different first spine page. Use a fresh filename for each import. Keep a KEPUB as a control.

1. On Kobo 4.46.23852, set `nf_epub_cover:0` and restart. Import the EPUB and open My Books. Compare the screen and all three native JPEGs with the first page and the declared artwork.
2. Enable the fix and restart. The old files must remain unchanged. Open the Books menu in both list and cover view. Choose Regenerate EPUB covers and cancel. Check all files again. Repeat and confirm. Check the number of regenerated covers. Without restarting Nickel or navigating away, wait for the declared artwork to replace the old cover on screen. Check all three regenerated JPEGs. Repeat in list view, after a restart and with a fresh import. Check that the EPUB bytes and the KEPUB covers remain unchanged.
3. Repeat with both store-cover fixes disabled. Try a missing declaration, a conflicting legacy ID and invalid JPEG data. Each must preserve the native first page. A changed worker call or missing ZIP reader must leave this fix inactive.
4. On Kobo 6.1.286258 compare stock and NickelFix6 with the same book. Both should use the declared JPEG at import. On a disposable library, remove all three EPUB cache files and restart. Use the menu for the NickelFix run. Stock Nickel should regenerate the first page. With the fix enabled, Nickel should regenerate the declared JPEG.
5. With the fix enabled, remove only the test EPUB’s `N3_LIBRARY_GRID` file and reopen My Books. Check that the other two files stay unchanged. My Books can use `N3_LIBRARY_FULL` without regenerating the grid file.
6. In a library with multiple pages, regenerate covers from page two. Dismiss the result and verify that the same books appear on the same page. Repeat in both layouts and after cancelling mid-pass.
7. With a mismatched memory cache signature, confirm the action still regenerates the files and suggests restarting Nickel.
8. On 4.46.23852 and 6.1.286258, use a test profile with Home enabled. Open a sideloaded EPUB so it appears in current reads. Start with distinct stale thumbnails. Check Home before regeneration, then regenerate from My Books with the EPUB off the current page. Return Home without restarting. Verify the declared artwork, the same progress and unchanged KEPUB artwork. With an unmatched volume getter, check that My Books still refreshes and the result suggests restarting Nickel.
9. Repeat with a legacy cover ID alone in an EPUB 2 book and an EPUB 3 book. Include a large EPUB over 32 MiB with a small JPEG and a first page that adds margins. Check both fresh import and regeneration. Compare the artwork and aspect ratio in all three sizes. On 6.1.286258 compare regenerated files with the original import.
10. Mix supported books with missing, duplicate, unresolved and conflicting declarations, a damaged JPEG and an oversized JPEG. Record file hashes and modification times before regeneration. Only supported books should get new images. Check the skipped book count and verify persistence after restart. Also test a missing library mapping, a shared image ID and a failed database open. None should change the affected files. An image ID with no library record does not count as a skipped book.
11. On 6.1.286258, rescan twice and regenerate at least seven books. Check every visible cover. On both 4.46.23852 and 6.1.286258, import 200 supported EPUBs with distinct cover art. Replace some images with stale artwork. Leave several books on other pages without any cached images. Confirm the warning, check the progress bar and cancel partway through. Verify that finished covers remain and there are no temporary images. Repeat to completion. Match all 600 images to their books without visiting other pages, then restart and verify the images and book hashes again.
12. In a disposable build, delay generation for over a minute. Check that the warning can be dismissed, navigation works and a second pass cannot overlap the first. Release the worker and check the original images. Simulate a truncated write and verify that the dialog reports a failure and the next book completes. Disable a content setter signature and check that only regeneration disappears.

## Rescan books

1. On Kobo 4.46.23852 and 6.1.286258, copy a new book into a running test device without triggering import. Choose Rescan books in the Books menu. Wait for the import to finish and the new book to appear. Repeat with no new files and check for duplicates.
2. Repeat in list and cover view with `nf_epub_cover:0`. Expect Rescan books alone. With the cover fix enabled and a mismatched plug manager signature, expect Regenerate EPUB covers alone. With `nf_enabled:0`, expect neither action.

On Tolino 5.18.264769, import a sideloaded EPUB and record the hash of its single cover file. Check that the Books menu offers Rescan books and hides Regenerate EPUB covers. Rescan a second book and verify that the first cover stays unchanged. Check that the three Kobo cover hooks stay inactive.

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
