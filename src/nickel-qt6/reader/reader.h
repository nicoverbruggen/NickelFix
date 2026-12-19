#pragma once
#include <QIODevice>
#include <QPixmap>
#include <QFileInfo>

// Weight requires matching TENG scripts and a separate persistent page hash.
// The advanced preview follows weight activation. Menu previews are independent.
void nfx_initialize_reader();
extern QString (*nfx_native_settings_hash)(void *, void *);
extern QByteArray (*nfx_native_read_all)(QIODevice *);
extern QPixmap (*nfx_native_font_preview)(const QString &, const QString &);
// The 6.1 overload is an instance method. The older overload is static.
extern QPixmap (*nfx_native_font_preview_sized)(void *, const QString &, const QString &, int);
extern void *(*nfx_font_manager)();
extern QFileInfoList (*nfx_font_files)(void *, const QString &, const QString &);

struct _FcPattern;
using NfxFontconfigGet = int (*)(const _FcPattern *, const char *, int, int *);
extern NfxFontconfigGet nfx_native_fc_bool;
extern NfxFontconfigGet nfx_native_fc_integer;
