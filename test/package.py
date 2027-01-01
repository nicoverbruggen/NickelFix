#!/usr/bin/env python3
"""Check install paths, file permissions, ARM ABI and Qt dependencies."""
import argparse
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import tarfile
import tempfile


def check(package, qt, readelf):
    library = 'usr/local/Kobo/imageformats/libnickelfix.so' if qt == 5 else 'imageformats/libnickelfix.so'
    expected = {library}
    retired = {
        'usr/local/Kobo/imageformats/libnickeltypefix.so',
        'usr/local/Kobo/imageformats/libnickeltypefix.so.failsafe',
        'usr/local/Kobo/libnickeltypefix.so.failsafe',
    } if qt == 5 else set()
    expected.update(retired)
    if qt == 5:
        expected.add('mnt/onboard/.adds/nickel-fix/uninstall')
    with tarfile.open(package) as archive:
        entries = archive.getmembers()
        names = [str(PurePosixPath(entry.name)) for entry in entries]
        if set(names) != expected or len(names) != len(expected):
            raise ValueError(f'unexpected package paths: {names}')
        if any(not entry.isfile() or entry.mode & 0o022 or entry.uid or entry.gid for entry in entries):
            raise ValueError('package files must be root-owned and not group/other writable')
        if any(entries[names.index(name)].size != 0 for name in retired):
            raise ValueError('retired NickelTypeFix entries must be empty markers')
        plugin = entries[names.index(library)]
        if plugin.mode & 0o111 != 0o111:
            raise ValueError('plugin must be executable')
        data = archive.extractfile(plugin).read()
    if len(data) < 52 or data[:6] != b'\x7fELF\x01\x01' or struct.unpack_from('<H', data, 18)[0] != 40:
        raise ValueError('plugin must be a little-endian ELF32 ARM library')
    if not struct.unpack_from('<I', data, 36)[0] & 0x400:
        raise ValueError('plugin must use the ARM hard-float ABI')
    if any(symbol in data for symbol in (b'_nh_settings_hook', b'_nh_settings_add_widget_hook', b'HomePreview')):
        raise ValueError('interactive settings UI found in release plugin')
    if b'_ntf_lineHeightScalars' in data:
        raise ValueError('line-spacing feature must not be included')
    if b'nfx_request_prices' in data:
        raise ValueError('obsolete void price-vector hook must not be included')
    patch_symbols = (b'nfx_addHighlightingJS', b'nfx_cleanup_wishlist', b'nfx_get_price', b'nfx_wifi_idle',
                     b'_ZN10TapGesture10setPressedEb', b'_ZN18GridViewItemWidgetC1EP7QWidget')
    if qt == 5 and not all(symbol in data for symbol in patch_symbols):
        raise ValueError('Qt5 patch entry points are missing')
    if b'\nnf_epub_cover:1\n' not in data:
        raise ValueError('EPUB cover selection must default to enabled')
    if qt == 5 and not all(key in data for key in (b'\nnf_sync_prices:1\n', b'\nnf_tap_idle:1\n')):
        raise ValueError('Qt5 must enable wishlist cleanup suppression and the on-demand tap timer by default')
    if qt == 5 and b'\nnf_highlight_range:1\n' not in data:
        raise ValueError('Qt5 must enable the KEPUB highlight correction by default')
    if qt == 5 and b'\nntf_svg_images:1\n' not in data:
        raise ValueError('Qt5 must enable linked SVG rendering by default')
    if qt == 6 and b'\nnf_p365_frontlight:1\n' not in data:
        raise ValueError('Qt6 must enable the guarded P365 frontlight fix by default')
    if qt == 5 and b'nf_p365_frontlight' in data:
        raise ValueError('P365 frontlight option found in Qt5 package')
    if qt == 6 and b'ntf_svg_images' in data:
        raise ValueError('Qt5 SVG option found in Qt6 package')
    if qt == 5 and b'\nnf_book_grid:1\n' not in data:
        raise ValueError('Qt5 must enable My Books grid setup by default')
    if qt == 6 and any(symbol in data for symbol in patch_symbols + (b'_ntf_',)):
        raise ValueError('Qt6 must not contain Qt5 patches')
    if qt == 6 and b'nfx_draw_image' in data:
        raise ValueError('retired compositor hook found')
    with tempfile.TemporaryDirectory(prefix='nhm-package-', dir=package.parent) as folder:
        path = Path(folder) / 'libnickelfix.so'
        path.write_bytes(data)
        dynamic = subprocess.run([readelf, '-d', str(path)], check=True, text=True, capture_output=True).stdout
    dependencies = re.findall(r'\(NEEDED\).*\[([^]]+)\]', dynamic)
    modules = ('Core', 'Gui', 'Sql', 'Widgets', 'DBus') if qt == 5 else ('Core', 'Gui', 'Sql')
    required = {f'libQt{qt}{module}.so.{qt}' for module in modules}
    if not required.issubset(dependencies) or any(name.startswith(f'libQt{11-qt}') for name in dependencies):
        raise ValueError(f'wrong Qt dependencies: {dependencies}')
    print(f'{package}: package paths, permissions, ARM hard-float and Qt{qt} dependencies passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('package', type=Path)
    parser.add_argument('--qt', type=int, choices=(5, 6), required=True)
    parser.add_argument('--readelf', default='readelf')
    args = parser.parse_args()
    check(args.package, args.qt, args.readelf)
