#pragma once
#include <QFontDatabase>
#include <QStringList>

namespace nfx6 {
using PreviewFontFiles = QStringList (*)(const QString &);

// Native Qt does not register every font known to the reader. Keep our
// registrations alive until the preview has finished shaping its glyphs.
class PreviewFonts {
    QList<int> ids;
public:
    PreviewFonts(const QString &family, PreviewFontFiles files) {
        if (!files || QFontDatabase::families().contains(family, Qt::CaseInsensitive)) return;
        for (const auto &path : files(family)) {
            const int id = QFontDatabase::addApplicationFont(path);
            if (id >= 0) ids.append(id);
        }
    }
    ~PreviewFonts() { for (int id : ids) QFontDatabase::removeApplicationFont(id); }
    PreviewFonts(const PreviewFonts &) = delete;
    PreviewFonts &operator=(const PreviewFonts &) = delete;
};
}
