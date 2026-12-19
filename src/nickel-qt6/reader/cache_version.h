#pragma once
#include <QCryptographicHash>
#include <QString>

namespace nfx6 {
// Native persistent pages can be read before TENG reports its version. Separate
// corrected pages from stock pages without deleting either cache. Keep unknown
// key formats untouched so they cannot become apparently valid cache keys.
inline QString cacheSettingsHash(const QString &native, bool weight, bool noHinting = false, bool dropCaps = false)
{
    if ((!weight && !noHinting && !dropCaps) || native.size() != 64) return native;
    for (QChar c : native) {
        if (!((c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f') || (c >= u'A' && c <= u'F')))
            return native;
    }
    auto key = native.toUtf8();
    if (weight) key += "\nnickelfix-css-stroke-2";
    if (noHinting) key += "\nnickelfix-no-hinting-1";
    if (dropCaps) key += "\nnickelfix-drop-caps-1";
    return QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
}
}
