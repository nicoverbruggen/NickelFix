#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace nfx6 {
// The corrections to Kobo's reader JavaScript (TENG). Each correction lists
// the minified shapes of the code it replaces, one per firmware it was written
// for. A resource gets a correction when every anchor of one shape occurs in
// it exactly as often as expected. When Kobo fixes or rewrites that code, no
// shape matches and the correction stays off, on any firmware version.
QStringList supportedCorrections();
// Applies the corrections chosen after preflight to one resource. Returns false
// when the path is not a TENG script or nothing applies.
bool rewrite(const QString &path, QByteArray &data);
// Activates corrections without scanning Qt resources. For tests.
void activateCorrections(const QStringList &names);
// The corrections one resource accepts, without changing it. For tests.
QStringList corrections(const QByteArray &data);
}
