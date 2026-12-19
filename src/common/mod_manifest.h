#pragma once

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace nfx {

// NickelHook parks the final installed library in the parent folder until
// init returns. Hash those bytes so upgrades also refresh existing manifests.
inline bool writeManifest(const QString &directory, const QString &library, const QByteArray &version)
{
    QFile plugin(library);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!plugin.open(QIODevice::ReadOnly) || !hash.addData(&plugin)) return false;

    const QByteArray data = QByteArray(
        "[mod]\n"
        "schema=1\n"
        "library=libnickelfix.so\n"
        "name=NickelFix\n"
        "creator=Nico Verbruggen\n"
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        "description=Improves text layout, keeps book covers visible and reduces memory use during sync.\n"
#else
        "description=Fixes text spacing and font weight and keeps book covers visible in your library.\n"
#endif
        "version=") + version + "\nsha256=" + hash.result().toHex() + '\n';

    if (QFileInfo(directory).isSymLink() || !QDir().mkpath(directory)) return false;
    const QString path = directory + "/mod.manifest";
    const QFileInfo target(path);
    if (target.isSymLink() || (target.exists() && !target.isFile())) return false;
    QFile current(path);
    if (current.open(QIODevice::ReadOnly) && current.read(data.size() + 1) == data) return true;

    QSaveFile output(path);
    return output.open(QIODevice::WriteOnly) && output.write(data) == data.size() && output.commit();
}

inline bool removeManifest(const QString &directory)
{
    if (QFileInfo(directory).isSymLink()) return false;
    const QString path = directory + "/mod.manifest";
    return !QFile::exists(path) || QFile::remove(path);
}

}
