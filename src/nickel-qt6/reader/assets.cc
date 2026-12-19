#include "assets.h"
#include "stroke_width.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <vector>

namespace nfx6 {
namespace {
// One replacement. A pattern edit matches a regular expression instead of
// exact text, for code whose minified names change between builds.
struct Edit {
    QByteArray before;
    QByteArray after;
    int count = 1;
    bool pattern = false;
};
using Shape = std::vector<Edit>;
struct Correction {
    const char *name;
    std::vector<Shape> shapes;
};

// Match the handler and all nine stock rules together. Each descendant gets
// the width directly so a book's own stroke declaration cannot defeat inheritance.
const Correction &strokeStrength() {
    static const Correction value = [] {
        Shape tolino{
            {"fontWeight:function(e,t){if(a||e<100||e>900)return!1;const n=Ha.fontWeight;g(\"fw_\"+e,\"fw_\"+t),t===n&&e!==t&&f(\"font-weight\");e===n&&e!==t&&p(\"font-weight\");return!0}",
             "fontWeight:function(e,t){if(a)return!1;g(e>=100&&e<=900?'fw_'+e:'','fw_'+t);return!0}"},
            {"this.sectionStyles.setReadingSettings(e.readingSettings),e.readingSettings.textAlign",
             "this.sectionStyles.setReadingSettings(e.readingSettings),e.readingSettings.fontWeight!==t.readingSettings.fontWeight&&this.updatePageInfoDebounced(),e.readingSettings.textAlign"},
            {"paginationHash:this.pageNav.getPaginationHash()",
             "paginationHash:this.pageNav.getPaginationHash()+'-stroke'+(this.props.readingSettings.fontWeight||100)", 2},
        };
        Shape kobo{
            {"fontWeight:function(e,t){if(l||e<100||e>900)return!1;const n=pl.fontWeight,i=function(e){if(!s)return In('|RX| findClassWithPrefix: \"classList\" is not defined'),null;return Array.from(s).find(t=>t.startsWith(e))}(\"fw_\");p(\"fw_\"+e,i),i&&i!==`fw_${n}`||e===t||b(\"font-weight\");e===n&&e!==t&&y(\"font-weight\");return!0}",
             "fontWeight:function(e,t){if(l)return!1;const old=Array.from(s||[]).find(c=>c.startsWith('fw_'));p(e>=100&&e<=900?'fw_'+e:'',old);return!0}"},
            {"e.readingSettings.textAlign!==t.readingSettings.textAlign?this.updatePageInfoDebounced():n||",
             "e.readingSettings.textAlign!==t.readingSettings.textAlign||e.readingSettings.fontWeight!==t.readingSettings.fontWeight?this.updatePageInfoDebounced():n||"},
        };
        Shape kobo61{
            {"fontWeight:function(e,t){if(c||e<100||e>900)return!1;const n=gl.fontWeight,i=function(e){if(!a)return zt('|RX| findClassWithPrefix: \"classList\" is not defined'),null;return Array.from(a).find(t=>t.startsWith(e))}(\"fw_\");p(\"fw_\"+e,i),i&&i!==`fw_${n}`||e===t||b(\"font-weight\");e===n&&e!==t&&y(\"font-weight\");return!0}",
             "fontWeight:function(e,t){if(c)return!1;const old=Array.from(a||[]).find(c=>c.startsWith('fw_'));p(e>=100&&e<=900?'fw_'+e:'',old);return!0}"},
            {"applyReadingSettings(e,t){const n=this.sectionStyles.setReadingSettings(e);e.textAlign!==t?",
             "applyReadingSettings(e,t){const weightChanged=this.nfxAppliedWeight!==e.fontWeight;this.nfxAppliedWeight=e.fontWeight;const n=this.sectionStyles.setReadingSettings(e);weightChanged||e.textAlign!==t?"},
            {"setContentDocument:function(e,t){r=e,s=r?.querySelector",
             "setContentDocument:function(e,t){nfx6TrackStrokeScale(e);r=e,s=r?.querySelector"},
        };
        // Both readers bind the actual chapter document here. Track changes to
        // WebEngine zoom even if the reader keeps the same weight and document.
        const Edit documentScale{
            "setContentDocument:function(e,t){r=e,o=r?.querySelector",
            "setContentDocument:function(e,t){nfx6TrackStrokeScale(e);r=e,o=r?.querySelector"};
        kobo.push_back(documentScale);
        tolino.push_back({"setContentDocument:function(e,n){r=e,o=r?.querySelector",
            "setContentDocument:function(e,n){nfx6TrackStrokeScale(e);r=e,o=r?.querySelector"});
        for (int step = 0; step < 9; ++step) {
            const auto weight = QByteArray::number((step + 1) * 100);
            const auto selector = "body.rx-reflowable.fw_" + weight;
            const Edit rule{selector + " { font-weight: " + weight + "; }",
                selector + ", " + selector + " * { -webkit-text-stroke-width: calc(var(--nfx-stroke-pixel, 1px) * "
                    + QByteArray::number(strokeWidth(step)) + ") !important; }"};
            tolino.push_back(rule);
            kobo.push_back(rule);
            kobo61.push_back(rule);
        }
        return Correction{"stroke-strength", {tolino, kobo, kobo61}};
    }();
    return value;
}

// A resolution query stops matching when Chromium changes the CSS pixel scale.
// Rearm it at the new scale. Navigation discards the document and its listener.
constexpr char trackStrokeScale[] = R"JS(
function nfx6TrackStrokeScale(doc) {
    const win = doc?.defaultView, root = doc?.documentElement;
    if (!win || !root || root.style.getPropertyValue("--nfx-stroke-pixel")) return;
    function update() {
        const ratio = win.devicePixelRatio || 1;
        root.style.setProperty("--nfx-stroke-pixel", (1 / ratio) + "px", "important");
        win.matchMedia("(resolution: " + ratio + "dppx)").addEventListener("change", update, {once: true});
    }
    update();
}
)JS";

const Correction &dropCaps() {
    static const Correction value{"drop-caps", {
        {{"this.sectionStyles.setReadingSettings(t,!0),o&&this.resizeObserver.observe(o)",
          "this.sectionStyles.setReadingSettings(t,!0),nfx6FixDropcaps(i),o&&this.resizeObserver.observe(o)"}},
        {{"this.sectionStyles.setReadingSettings(t,!0),r&&this.resizeObserver.observe(r)",
          "this.sectionStyles.setReadingSettings(t,!0),nfx6FixDropcaps(n),r&&this.resizeObserver.observe(r)"}},
    }};
    return value;
}

// Inspect the opening span after reading styles are applied, before measuring pages.
constexpr char dropCapScript[] = R"JS(
function nfx6FixDropcaps(document) {
    const view = document.defaultView;
    if (!view || !document.body?.classList.contains('rx-reflowable')) return 0;
    let changed = 0;
    for (const paragraph of document.querySelectorAll('p')) {
        const cap = paragraph.firstElementChild;
        if (!cap || cap.localName.toLowerCase() !== 'span') continue;
        if (cap.classList.contains('koboSpan')) continue;
        if (cap.hasAttribute('data-nfx6-dropcap')) continue;
        // The first element need not be the paragraph's first visible content.
        let startsParagraph = true;
        for (let node = paragraph.firstChild; node && node !== cap; node = node.nextSibling) {
            if (node.nodeType === 3 && node.textContent.trim()) startsParagraph = false;
        }
        if (!startsParagraph) continue;
        const text = cap.textContent.trim();
        if (!text || Array.from(text).length > 2 || cap.querySelector('img,svg,math,br')) continue;
        const style = view.getComputedStyle(cap);
        const base = view.getComputedStyle(paragraph);
        if (style.cssFloat !== 'none' || style.position !== 'static' || style.display !== 'inline'
            || !base.writingMode.startsWith('horizontal')
            || !(parseFloat(style.fontSize) > parseFloat(base.fontSize) * 1.6)) continue;
        cap.setAttribute('data-nfx6-dropcap', '1');
        cap.style.setProperty('display', 'inline-block', 'important');
        cap.style.setProperty('height', '1em', 'important');
        cap.style.setProperty('line-height', '1em', 'important');
        changed++;
    }
    // Pagination must see these line boxes, rather than the layout before the writes.
    if (changed) void document.body.offsetHeight;
    return changed;
}
)JS";

// reader.getVersion() reports TENG's build hash. Adding the rendering version
// tells Nickel and the cache that the pages differ from stock.
const Correction &version() {
static const Correction value{"version", {
    {{R"(String\("([0-9a-f]{7,40})\\n"\)\.trim\(\))", {}, 1, true}},
}};
return value;
}

const auto &allCorrections() {
    // NickelHook may initialize before this translation unit's constructors.
    static const Correction *const all[]{&strokeStrength(), &dropCaps(), &version()};
    return all;
}

// Patched resources end with this line, so a resource is never patched twice.
constexpr char marker[] = "\n/* nickelfix-weight */\n";

QStringList &activeCorrections() { static QStringList value; return value; }

int occurrences(const QByteArray &data, const Edit &edit)
{
    if (!edit.pattern) return int(data.count(edit.before));
    const QString text = QString::fromUtf8(data);
    int found = 0;
    for (auto it = QRegularExpression(QString::fromUtf8(edit.before)).globalMatch(text); it.hasNext(); it.next()) ++found;
    return found;
}

const Shape *matchingShape(const Correction &correction, const QByteArray &data)
{
    const Shape *selected = nullptr;
    for (const auto &shape : correction.shapes) {
        bool matched = true;
        for (const auto &edit : shape) matched = matched && occurrences(data, edit) == edit.count;
        if (!matched) continue;
        if (selected) return nullptr;
        selected = &shape;
    }
    return selected;
}

void apply(const Correction &correction, const Shape &shape, QByteArray &data)
{
    for (const auto &edit : shape) {
        if (!edit.pattern) { data.replace(edit.before, edit.after); continue; }
        QString text = QString::fromUtf8(data);
        const QRegularExpression expression(QString::fromUtf8(edit.before));
        if (&correction == &version()) {
            // Keep TENG's own hash first; the rendering version follows it.
            const auto match = expression.match(text);
            QString suffix;
            if (activeCorrections().contains(QStringLiteral("stroke-strength"))) suffix = QStringLiteral("nickelfix-css-stroke-2");
            if (activeCorrections().contains(QStringLiteral("drop-caps"))) suffix += QStringLiteral("-dc1");
            text.replace(match.capturedStart(), match.capturedLength(),
                         QStringLiteral("String(\"%1-%2\\n\").trim()").arg(match.captured(1), suffix));
        } else {
            text.replace(expression, QString::fromUtf8(edit.after));
        }
        data = text.toUtf8();
    }
}

bool tengScript(const QString &path)
{
    return path.startsWith(QLatin1String(":/TENG/kobo/assets/")) && path.endsWith(QLatin1String(".js"));
}
}

QStringList corrections(const QByteArray &data)
{
    QStringList names;
    if (data.isEmpty() || data.endsWith(marker)) return names;
    for (const auto *correction : allCorrections())
        if (matchingShape(*correction, data))
            names << QString::fromLatin1(correction->name);
    return names;
}

void activateCorrections(const QStringList &names) { activeCorrections() = names; }

QStringList supportedCorrections()
{
    QStringList matches, versioned;
    const QDir directory(QStringLiteral(":/TENG/kobo/assets"));
    for (const auto &name : directory.entryList({QStringLiteral("*.js")}, QDir::Files)) {
        QFile file(directory.filePath(name));
        if (!file.open(QIODevice::ReadOnly)) return {};
        const auto names = corrections(file.readAll());
        matches.append(names);
        if (names.contains(QStringLiteral("version"))) versioned.append(names);
    }
    // Both TENG bundles report a version. Each correction must match a single
    // versioned bundle so cached pages identify the actual rendering settings.
    QStringList supported;
    if (matches.count(QStringLiteral("version")) == 2) {
        for (const auto &name : {QStringLiteral("stroke-strength"), QStringLiteral("drop-caps")})
            if (matches.count(name) == 1 && versioned.contains(name)) supported.append(name);
    }
    return supported;
}

bool rewrite(const QString &path, QByteArray &data)
{
    if (!tengScript(path) || data.isEmpty() || data.endsWith(marker)) return false;
    bool changed = false;
    for (const auto *correction : allCorrections()) {
        if (!activeCorrections().contains(QString::fromLatin1(correction->name))) continue;
        const Shape *shape = matchingShape(*correction, data);
        if (!shape) continue;
        apply(*correction, *shape, data);
        if (correction == &strokeStrength()) data += trackStrokeScale;
        if (correction == &dropCaps()) data += dropCapScript;
        changed = true;
    }
    if (!changed) return false;
    data += marker;
    return true;
}
}
