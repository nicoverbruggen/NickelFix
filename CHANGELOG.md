# Changelog

## Unreleased

- NickelFix4 fixes [a KEPUB highlight that could spread to the end of the chapter](https://github.com/nicoverbruggen/NickelFix/issues/3) after a page turn.

## v1.2

### What's New

- NickelFix now accepts embedded EPUB cover JPEGs up to 4 MiB and up to three zero bytes after the JPEG end marker. This fixes books that showed a cropped first page instead of the full cover.
- The three-book My Books preview on Home now refreshes when you regenerate EPUB covers.

For books already in your library, open **My Books → ⋯ → Regenerate EPUB covers** and choose **Generate**. This updates cached covers and leaves your EPUB files unchanged.

### Installation

- Use **`KoboRoot.tgz`** for Kobo 4.x.
- Use **`Kobo.tgz`** for Kobo 5.x, Kobo 6.x and Nickel-based Tolino 5.x. The EPUB cover fixes apply to Kobo firmware.

## v1.1

### What's New

- On Kobo 4.x, NickelFix4 now checks whether Bluetooth is on without starting the Bluetooth service. Starting it during a Wi-Fi idle check could leave the Bluetooth switch greyed out on some MediaTek readers.
- The [compatibility guide](https://github.com/nicoverbruggen/NickelFix/blob/v1.1/doc/compatibility.md) lists the minimum firmware for each package and the requirements for individual fixes.

NickelFix6 has no behavior changes in this release, so upgrading from v1.0 is not necessary.

### Installation

- Use **`KoboRoot.tgz`** for Kobo 4.x.
- Use **`Kobo.tgz`** for Kobo 5.x, Kobo 6.x and Nickel-based Tolino 5.x.

## v1.0

**NickelFix** is the successor to [NickelTypeFix](https://github.com/nicoverbruggen/NickelTypeFix), and replaces it. For the complete list of included fixes, consult the [README](https://github.com/nicoverbruggen/NickelFix/blob/v1.0/README.md).

### What's New

- For Kobo OS 4, NickelFix contains all of the original fixes included in NickelTypeFix, with new additions that fix long-standing Nickel bugs.

- For Kobo OS 6, NickelFix includes some fixes for the beta releases of Kobo OS 6.0 and Kobo OS 6.1. This is an experimental release for this version of the OS, since the actual OS isn't considered stable yet.

### Installation

- Use **`KoboRoot.tgz`** for Kobo 4.x. Installing alongside NickelTypeFix will replace it.
- Use **`Kobo.tgz`** for Kobo 5.x, Kobo 6.x and Nickel-based Tolino 5.x.
