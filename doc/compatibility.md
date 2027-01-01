# NickelFix compatibility

## Package minimums

Install only if your firmware meets the minimum for its line. A newer build can change which fixes load.

| Device and firmware | Minimum version | Package | Archive |
| --- | --- | --- | --- |
| Kobo 4.x | 4.21.15015 | NickelFix4 (Qt5) | `KoboRoot.tgz` |
| Kobo 5.x | 5.18.270971 | NickelFix6 (Qt6) | `Kobo.tgz` |
| Nickel-based Tolino 5.x | 5.18.264769 | NickelFix6 (Qt6) | `Kobo.tgz` |
| Kobo 6.x | 6.0.276679 | NickelFix6 (Qt6) | `Kobo.tgz` |

Android-based Tolino devices are unsupported. Use the [installation instructions](../README.md#installation) for the matching archive.

## Fix coverage

Find your firmware line below, then check the requirements for the fix. The [startup examples](#startup-examples) show which checks older builds can miss. NickelFix checks the functions, data and settings it needs. A failed check can leave one fix off while the others work. After an update, check `.adds/nickel-fix/nickel-fix.log` and compare the affected action with the [fix enabled and disabled](configuration.md).

| Fix or action | Firmware and devices | Requirements and limits |
| --- | --- | --- |
| Rescan books | Kobo 4.x, 5.x and 6.x, Nickel-based Tolino 5.x | Needs the Books menu and local import function. Works independently of cover fixes. |
| Sideloaded EPUB covers | Kobo 4.x, 5.x and 6.x | Needs the Kobo cover worker and thumbnail cache. A book can import with the right art and still need the fix when Nickel rebuilds missing thumbnails. |
| Regenerate EPUB covers | Kobo 4.x, 5.x and 6.x | Also needs the menu, dialogs and native thumbnail writer. Applies to sideloaded EPUBs on internal storage. If live refresh is unavailable, restart Nickel to see the new artwork. |
| Save downloaded covers | Kobo 4.x, 5.x and 6.x | Needs the grid thumbnail writer. Tolino uses a different cache. |
| Keep the previous cover while a replacement downloads | Kobo 4.x, 5.x and 6.x | Requires a matching metadata parser and an existing cached cover. Saving downloads can work without this fix. |
| KEPUB highlight endpoints | Kobo 4.x | Requires Nickel’s WebKit highlighting script, its injection and evaluation methods, and DOM range intersection support. Applies when saving a highlight or editing its selection. |
| KEPUB typography, page layout, SVG images and chapter loading | Kobo 4.x | Each [WebKit fix](configuration.md#nickelfix4-kepub-reader-flags) has its own checks. Some typography fixes require [`optimizeLegibility`](configuration.md#enabling-optimizelegibility). |
| Drop caps | Kobo 4.x, 5.x and 6.x, Nickel-based Tolino 5.x | Applies to inline initials. WebKit and the Qt6 reader use different fixes. |
| Wi-Fi idle timeout | Kobo 4.x | Needs a shared Wi-Fi and Bluetooth watchdog. NickelFix recognizes either a separate idle check or a check inside the battery callback. See [radio behavior](#radio-behavior). |
| Wishlist cleanup | Kobo 4.x | Requires matching cleanup, wishlist and price lookup functions. Ordinary price requests stay active. |
| Idle tap timers | Kobo 4.x | Requires the Qt5 gesture recognizer and timer implementation. |
| My Books grid setup | Kobo 4.x | Only applies to the matching Qt5 cover grid. List view is unchanged. |
| Maximum frontlight brightness | Kobo Clara BW P365 only | Requires a [known affected kernel](#clara-bw-frontlight) and the matching white-channel command. |
| Reader weight | Kobo 5.x and 6.x, Nickel-based Tolino 5.x | Requires matching reader styles and settings hooks. |
| Advanced weight preview and font menu | Kobo 5.x and 6.x, Nickel-based Tolino 5.x | Both need access to the reader fonts. Only the advanced preview depends on the weight correction. |
| Font hinting in WebEngine | Kobo 5.x and 6.x, Nickel-based Tolino 5.x | Requires the font configuration and settings hooks. Independent of reader weight. |

On Qt6, NickelFix skips all three Kobo cover fixes and the regeneration action if `PRODUCT` is empty or contains `Tolino`. A Tolino book has a single cover file keyed by its UUID. It lacks the three Kobo thumbnail sizes.

## Clara BW frontlight

NickelFix6 checks the P365 hardware UUID ending in `0395` and the full running kernel build. The earlier N365 (391), Tolino readers, 4.x kernels and unknown builds retain stock behavior. The firmware versions identify the packages that contain these kernels. The firmware version alone does not enable the fix.

| Kobo package | P365 kernel build (`uname -v`) |
| --- | --- |
| 5.18.270971 | `#1 SMP PREEMPT 1a9262a-20260430T082446-B0612074623` |
| 6.0.276679 | `#1 SMP PREEMPT f2bdeab-20260707T105829-B0924165712` |
| 6.0.279225 | `#1 SMP PREEMPT f2bdeab-20260707T105829-B1015214820` |
| 6.1.286258 | `#1 SMP PREEMPT f2bdeab-20260707T105829-B1031115124` |

## Radio behavior

NickelFix4 checks Bluetooth power without starting a service. On MediaTek `mt8113t-ntx` it queries Bluedroid. On other platforms it queries BlueZ. An unowned service or missing adapter counts as off. A timeout, invalid reply or unavailable bus leaves the state unknown. NickelFix only retries the idle check when Bluetooth is off. Nickel still decides whether Wi-Fi can shut down.

NickelFix6 leaves radio management to Nickel. The [validation procedure](validation.md#compatibility-checks) covers idle shutdown and the first Bluetooth toggle after boot.

## Startup examples

These examples describe startup checks on representative firmware. They do not establish when a problem first appeared or prove that a fix works on physical hardware. A gap between builds means the intervening versions need their own checks.

| Firmware | What to look for |
| --- | --- |
| Kobo 4.21.15015, 4.23.15548 | On Aura One, line layout can activate even though fast text shaping, real small caps and linked SVGs stay off. The grid, cover, wishlist, tap and Wi-Fi fixes stay off. |
| Kobo 4.38.23684, 4.38.23697, 4.38.23828, 4.38.23852 | On the i.MX, Allwinner and MediaTek builds checked, the Wi-Fi log says `inline battery slot`. The tap, wishlist and three cover checks match. The grid setup fix stays off. |
| Kobo 4.42.23291, 4.42.23303 | On Clara Colour (4.42.23291) and Libra Colour (4.42.23303), the Wi-Fi log says `inline battery slot`. EPUB selection and thumbnail persistence activate. Cover fallback stays off because the metadata parser differs. |
| Kobo 4.45.23684, 4.45.23697 | On Clara Colour, Clara BW and Libra Colour, the Wi-Fi log says `resolved` for the separate function. This only establishes that NickelFix found the function. All three cover checks match. The grid setup fix stays off. |
| Kobo 4.46.23836, 4.46.23852 | On Clara Colour, Clara BW and Libra Colour, the separate Wi-Fi function resolves and the grid setup fix activates. |
| Kobo 5.18.270971, 6.0.276679, 6.0.279225, 6.1.286258 | The weight and drop-cap corrections and all three Kobo cover checks activate. |
| Nickel-based Tolino 5.18.264769 | The weight and drop-cap corrections activate. The Kobo cover checks stay off. |

## Reference builds

Use these examples to reproduce a particular behavior in the [engineering guide](kobo-engineering.md) or [validation procedure](validation.md). Unless a row specifies a different build, the Qt5 and Qt6 Kobo examples use 4.46.23852 and 6.1.286258 respectively. The Tolino example uses 5.18.264769.

| Area | Firmware evidence |
| --- | --- |
| Reader weight and previews | Kobo 6.0.279225 and 6.1.286258 show the weight and preview differences. The Qt6 drop-cap example uses 6.1.286258. |
| KEPUB highlight endpoints | Kobo 4.38.23852 and 4.46.23852 can save an end before the start at a scene divider. Kobo 6.1.286258 uses a different reader and saves the selection within the paragraph. |
| KEPUB layout and comparison captures | Kobo 4.21.15015 and 4.46.23836 show the centering and drop-cap issues. The [Clara BW comparisons](reader-fixtures.md#screenshots) and the chapter delivery example use 4.46.23836. The shaping, mid-parse layout and small-cap examples use the 4.46 line. |
| Letter spacing | The WebKit instruction pattern starts at `0x1303bc` in the Kobo 4.38 example and `0x130854` in 4.45. |
| Reader view example | On Kobo 4.45.23697 the reader view needs no pointer adjustment. The destructor thunk at `+24` belongs to a different base. |
| EPUB import and regeneration | On the Qt5 reference build, My Books requests visible covers and can get the first page. On the Qt6 build, import writes the declared artwork, but a rebuild can use the first page. The reused temporary image ID problem occurred on the Qt5 build. |
| Books menu and live refresh | Both reference builds can scale custom labels twice and retain old artwork in My Books and Home. The Qt5 image cache checks also cover 4.38.23852. |
| Cover identity and persistence | Kobo 4.38.23697, 4.38.23852, 4.46.23852, 6.0.279225 and 6.1.286258 show both issues. The Tolino example uses the UUID cache. |
| Rescan books | Local import examples include Kobo 4.46.23852, 5.18.270971, 6.0.276679, 6.0.279225 and 6.1.286258, plus the Tolino reference build. |
| My Books grid | The Qt5 reference build repeats style changes during tile setup. The Qt6 reference build avoids the extra work. |
| Wishlist cleanup and tap handling | Kobo 4.38.23852 and 4.46.23852 show the unwanted price requests, idle polling and ignored touch cancellation. Idle polling also occurs on 4.38.23697. |
| Shared radio watchdog | Libra 2 on 4.38.23697 and 4.38.23852 checks both intervals in the battery callback. Kobo 4.45.23697, 4.46.23836 and 4.46.23852 use a separate idle check. The local instruction pattern also matches 4.45.23684. The runtime check additionally verifies the targets of calls and data references. |
| Bluetooth startup | On MediaTek 4.45.23684, 4.45.23697, 4.46.23836 and 4.46.23852, starting Bluedroid early can hide its adapter announcement from Nickel. Kobo 6.0.279225 has separate Wi-Fi and Bluetooth watchdogs. |
| BlueZ startup | Kobo 5.18.270971, 6.0.276679, 6.0.279225, 6.1.286258 and the Tolino reference build start `bluetoothd` from an init script. They have no D-Bus activation file for BlueZ. |

## Standby timing

NickelFix checks PowerManager and the display driver at startup on both Qt versions. No marker, model number, kernel version or firmware version selects the feature. The checks recognise specific ARM instruction sequences and verify the functions they call. An unrelated relink can change function addresses without disabling the feature.

| Display evidence | Timing reference |
|---|---|
| HWTCON with readable power-down and XON delays and kernel log | Last successful display submission |
| mxc_epdc_fb | Last Qt update request. A readable kernel log also enables recovery on explicit EPDC suspend errors. |
| Empty framebuffer name, SY7636 at 1-0062, valid day delay and suspend counters | Last Qt update request |

NickelFix measures time asleep by comparing `CLOCK_BOOTTIME`, which includes suspend time, with `CLOCK_MONOTONIC`, which excludes it. If either clock is unavailable at startup, NickelFix logs `standby timing inactive` and leaves Nickel in charge of standby. Other fixes remain available.

The Linux 2.6.35.3 kernels shipped with Kobo firmware 4.38.23852 for Mark 3–5 lack `CLOCK_BOOTTIME`. This affects the original Touch, Glo, Aura HD, Aura and Aura H2O even when NickelFix recognises the EPDC display driver. The Mark 6 kernels in the same release provide both clocks. Devices such as the Glo HD and Touch 2.0 still need to pass the PowerManager and display checks.

Other NickelHook mods can redirect calls that PowerManager makes. Standby detection checks the original function associated with each redirected slot. It does not depend on plugin names or installation order. Unverifiable redirects leave native timing in place.

The [timing filter](kobo-engineering.md#standby-timing) requires consistent field locations, a live TimerFactory timer with the expected properties and working clocks. The log message `verified PowerManager` confirms the field and timer checks. Look for `standby timing active` separately. Missing display telemetry or unfamiliar code leaves Nickel’s normal timing in place.

Reference examples include the static singleton on 4.21.15015 and 6.1.286258, and the allocated singleton on 4.23.15548, 4.38.23852 and 4.46.23852. Those examples describe the PowerManager layout only. A matching layout does not establish hardware standby behaviour.
