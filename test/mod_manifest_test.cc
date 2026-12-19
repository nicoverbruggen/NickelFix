#include "../src/common/mod_manifest.h"
#include <QTemporaryDir>
#include <cstdlib>

static void require(bool ok) { if (!ok) std::abort(); }

int main()
{
    QTemporaryDir root;
    require(root.isValid());
    const QString folder = root.filePath("nickel-fix");
    QFile plugin(root.filePath("libnickelfix.so.failsafe"));
    require(plugin.open(QIODevice::WriteOnly) && plugin.write("abc") == 3);
    plugin.close();
    require(nfx::writeManifest(folder, plugin.fileName(), "1.0"));
    QFile manifest(folder + "/mod.manifest");
    require(manifest.open(QIODevice::ReadOnly));
    const auto first = manifest.readAll();
    require(first.startsWith("[mod]\nschema=1\nlibrary=libnickelfix.so\n"));
    require(first.contains("\nname=NickelFix\n"));
    require(first.contains("\nversion=1.0\nsha256=ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n"));
    manifest.close();

    require(plugin.open(QIODevice::WriteOnly) && plugin.write("new") == 3);
    plugin.close();
    require(nfx::writeManifest(folder, plugin.fileName(), "1.0"));
    require(manifest.open(QIODevice::ReadOnly));
    require(manifest.readAll().contains("sha256=" + QCryptographicHash::hash("new", QCryptographicHash::Sha256).toHex()));
    manifest.close();
    require(nfx::removeManifest(folder) && !manifest.exists());
    require(nfx::removeManifest(folder));
}
