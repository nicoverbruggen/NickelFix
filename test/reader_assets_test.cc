#include "../src/nickel-qt6/reader/cache_version.h"
#include "../src/nickel-qt6/reader/assets.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <cassert>
#include <cstdio>

// NickelHook can call preflight before ordinary C++ static initialization.
// This regression must run before the tables' old dynamic constructors would.
__attribute__((constructor(101))) static void earlyPreflight() {
    const QByteArray version = R"(String("1234567\n").trim())";
    assert(nfx6::corrections(version).contains(QStringLiteral("version")));
    assert(nfx6::corrections(version + version).isEmpty());
    assert(nfx6::corrections("unrecognized reader").isEmpty());
}
// Exercise the real rewrite path even when a build has no firmware files.
// Only the matching fragments are needed. No bundled reader is required.
static void checkRewrite() {
    const QString path = QStringLiteral(":/TENG/kobo/assets/fixture.js");
    const QByteArray original = R"(String("abcdef0\n").trim();this.sectionStyles.setReadingSettings(t,!0),o&&this.resizeObserver.observe(o))";
    auto data = original;
    assert(!nfx6::rewrite(QStringLiteral("/mnt/onboard/book.js"), data) && data == original);
    assert(nfx6::rewrite(path, data));
    assert(data.contains("nfx6FixDropcaps(i),o&&"));
    assert(data.contains("function nfx6FixDropcaps(document)"));
    assert(data.contains("abcdef0--dc1"));
    const auto once = data;
    assert(!nfx6::rewrite(path, data) && data == once);
    auto duplicate = original + original;
    assert(!nfx6::rewrite(path, duplicate) && duplicate == original + original);
    nfx6::activateCorrections({});
    data = original;
    assert(!nfx6::rewrite(path, data) && data == original);
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const QString key(64, QLatin1Char('a'));
    assert(nfx6::cacheSettingsHash(key, false) == key);
    const auto unhinted = nfx6::cacheSettingsHash(key, false, true);
    const auto combined = nfx6::cacheSettingsHash(key, true, true);
    const auto weightOnly = nfx6::cacheSettingsHash(key, true);
    assert(nfx6::cacheSettingsHash(key, true, true, true) != combined);
    assert(nfx6::cacheSettingsHash(key, false, false, true) != key);
    assert(unhinted != key && unhinted != weightOnly);
    assert(combined != key && combined != weightOnly && combined != unhinted);
    assert(nfx6::cacheSettingsHash(key, true) != key);
    assert(nfx6::cacheSettingsHash(key, true).size() == 64);
    assert(nfx6::cacheSettingsHash(QString(), true).isEmpty());
    assert(nfx6::cacheSettingsHash(QString(64, QLatin1Char('z')), true) == QString(64, QLatin1Char('z')));
    assert(nfx6::cacheSettingsHash(key, true) != nfx6::cacheSettingsHash(QString(64, QLatin1Char('b')), true));
    nfx6::activateCorrections({QStringLiteral("drop-caps"), QStringLiteral("version")});
    checkRewrite();
    nfx6::activateCorrections({QStringLiteral("stroke-strength"), QStringLiteral("drop-caps"), QStringLiteral("version")});
    for (int i = 1; i < argc; ++i) {
        QDir directory(QString::fromLocal8Bit(argv[i]));
        int weights = 0, caps = 0, versions = 0;
        for (const auto &name : directory.entryList({QStringLiteral("*.js")}, QDir::Files)) {
            QFile input(directory.filePath(name));
            assert(input.open(QIODevice::ReadOnly));
            auto original = input.readAll();
            const auto names = nfx6::corrections(original);
            // Preflight only enables a correction in a versioned bundle.
            assert(names.isEmpty() || names.contains(QStringLiteral("version")));
            caps += names.contains(QStringLiteral("drop-caps"));
            weights += names.contains(QStringLiteral("stroke-strength"));
            versions += names.contains(QStringLiteral("version"));
            auto changed = original;
            assert(nfx6::rewrite(QStringLiteral(":/TENG/kobo/assets/") + name, changed) == !names.isEmpty());
            if (names.isEmpty()) continue;
            assert(changed != original);
            if (names.contains(QStringLiteral("stroke-strength")))
                assert(changed.count(") !important; }") >= 9);
            auto once = changed;
            assert(!nfx6::rewrite(QStringLiteral(":/TENG/kobo/assets/") + name, changed) && changed == once);
            auto other = original;
            assert(!nfx6::rewrite(QStringLiteral("/mnt/onboard/book.js"), other) && other == original);
            auto duplicated = original + original;
            assert(nfx6::corrections(duplicated).isEmpty());
            QFile output(directory.filePath(name + QStringLiteral(".patched")));
            assert(output.open(QIODevice::WriteOnly) && output.write(changed) == changed.size());
        }
        assert(weights == 1 && caps == 1 && versions == 2);
    }
    std::printf("PASS: reader rewrite and fallback, %d firmware directories checked\n", argc - 1);
}
