#pragma once
#include <QImage>
#include <QString>

// ARM's hidden result pointer lets the hook forward Nickel's Volume return
// storage without defining, allocating or copying a private Volume layout.
// Full function-body signatures gate this ABI on each Qt generation. No book
// database is opened or written by this fix.
using NfxParseMetadata = void (*)(void *, bool, const void *, const void *, QString *, QString *);
using NfxRetrieveCover = QImage (*)(void *, const void *, const void *, const QString &, void *, void *);
extern NfxParseMetadata nfx_native_parse_metadata;
extern NfxRetrieveCover nfx_native_retrieve_cover;
bool nfx_initialize_covers();
bool nfx_remove_cover_cache();
extern "C" __attribute__((visibility("default"))) void nfx_parse_metadata(void *, bool, const void *, const void *, QString *, QString *);
extern "C" __attribute__((visibility("default"))) QImage nfx_retrieve_cover(void *, const void *, const void *, const QString &, void *, void *);
