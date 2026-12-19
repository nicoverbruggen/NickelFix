#include "stroke_width.h"
#include "preview_fonts.h"
#include <QFontMetricsF>
#include <QApplication>
#include <QAbstractSlider>
#include <QEvent>
#include <QGlyphRun>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTextLayout>
#include <QTimer>
#include <map>
#include <utility>
#include <vector>

namespace nfx6 {
namespace {

// Keep layout and source glyphs across slider changes. Advances stay fixed.
class Preview : public QObject {
    QLabel *label;
    QPointer<Preview> peer;
    QPointer<QAbstractSlider> slider;
    int beforeStep;
    QFont lastFont;
    QString lastText;
    QRect lastRect, lastContentRect;
    int lastIndent = -2, lastFrameWidth = -1;
    Qt::Alignment lastAlignment{};
    PreviewFontFiles fontFiles;
    struct Placement { size_t glyph; QPointF position; };
    std::vector<QPainterPath> glyphs;
    std::vector<Placement> placements;
public:
    Preview(QLabel *target, QAbstractSlider *control, int baseline, Preview *reference = nullptr, PreviewFontFiles files = nullptr)
        : QObject(target), label(target), peer(reference), slider(control), beforeStep(baseline), fontFiles(files) {
        setObjectName(QStringLiteral("nfx6CSMPreview"));
        label->installEventFilter(this);
        if (slider) connect(slider, &QAbstractSlider::valueChanged, label, qOverload<>(&QWidget::update));
        label->update();
    }
    void setBaseline(int step) { beforeStep = step; label->update(); }
    void prepare() {
        QFont font = label->font();
        font.setWeight(QFont::Normal);
        font.setStyleName(QString());
        font.setHintingPreference(QFont::PreferNoHinting);
        const QString text = peer ? peer->label->text() : label->text();
        const int margin = label->margin();
        const QRect contentRect = label->contentsRect().adjusted(margin, margin, -margin, -margin);
        const auto alignment = label->alignment();
        const int requestedIndent = label->indent(), frameWidth = label->frameWidth();
        const auto matches = [&](const Preview &other) {
            return font == other.lastFont && text == other.lastText
                && contentRect == other.lastContentRect && alignment == other.lastAlignment
                && requestedIndent == other.lastIndent && frameWidth == other.lastFrameWidth;
        };
        if (matches(*this)) return;
        glyphs.clear(); placements.clear();
        const auto remember = [&](const QRect &rect) {
            lastFont = font; lastText = text; lastRect = rect; lastContentRect = contentRect;
            lastAlignment = alignment; lastIndent = requestedIndent; lastFrameWidth = frameWidth;
        };
        if (peer) {
            peer->prepare();
            if (matches(*peer)) {
                glyphs = peer->glyphs; placements = peer->placements;
                remember(peer->lastRect);
                return;
            }
        }
        PreviewFonts registered(font.family(), fontFiles);
        QRect rect = contentRect;
        int indent = requestedIndent;
        if (indent < 0) indent = frameWidth ? qRound(QFontMetricsF(font).horizontalAdvance(QLatin1Char('x')) / 2) : 0;
        if (alignment & Qt::AlignLeft) rect.adjust(indent, 0, 0, 0);
        else if (alignment & Qt::AlignRight) rect.adjust(0, 0, -indent, 0);
        QTextLayout layout(QString(text).replace('\n', QChar(0x2028)), font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        option.setAlignment(alignment & Qt::AlignHorizontal_Mask);
        layout.setTextOption(option);
        layout.beginLayout();
        QList<QTextLine> lines;
        qreal y = 0;
        while (rect.width() > 0 && y < rect.height()) {
            QTextLine line = layout.createLine();
            if (!line.isValid()) break;
            line.setLineWidth(rect.width());
            line.setPosition(QPointF(rect.left(), rect.top() + y));
            lines.append(line);
            y += line.height();
        }
        layout.endLayout();
        if (y < rect.height()) {
            const qreal offset = alignment & Qt::AlignBottom ? rect.height() - y
                : alignment & Qt::AlignVCenter ? (rect.height() - y) / 2 : 0;
            for (auto &line : lines) line.setPosition(line.position() + QPointF(0, offset));
        }
        QList<QRawFont> fonts;
        std::map<std::pair<int,quint32>,size_t> cache;
        for (const auto &line : lines) for (const auto &run : line.glyphRuns()) {
            const auto raw = run.rawFont();
            int fontIndex = fonts.indexOf(raw);
            if (fontIndex < 0) { fontIndex = fonts.size(); fonts.append(raw); }
            const auto indexes = run.glyphIndexes();
            const auto positions = run.positions();
            for (qsizetype i = 0; i < indexes.size(); ++i) {
                const auto p = positions[i];
                const auto key = std::make_pair(fontIndex, indexes[i]);
                auto found = cache.find(key);
                if (found == cache.end()) {
                    const auto path = raw.pathForGlyph(indexes[i]);
                    if (path.isEmpty()) continue;
                    found = cache.emplace(key, glyphs.size()).first;
                    glyphs.push_back(path);
                }
                placements.push_back({found->second, p});
            }
        }
        remember(rect);
    }
    bool eventFilter(QObject *object, QEvent *event) override {
        if (object != label || event->type() != QEvent::Paint) return false;
        try {
            prepare();
            const int step = slider ? slider->value() + 1 : beforeStep;
            const QColor color = label->palette().color(QPalette::WindowText);
            QPainter painter(label);
            painter.fillRect(label->rect(), label->palette().brush(QPalette::Window));
            painter.setPen(label->palette().color(QPalette::WindowText));
            painter.drawRect(label->rect().adjusted(0, 0, -1, -1));
            painter.setClipRect(lastRect.intersected(label->rect().adjusted(1, 1, -1, -1)));
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setBrush(color);
            const qreal width = strokeWidth(step - 1) / label->devicePixelRatioF();
            painter.setPen(width > 0 ? QPen(color, width, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin)
                                     : QPen(Qt::NoPen));
            for (const auto &item : placements) {
                painter.save();
                painter.translate(item.position);
                painter.drawPath(glyphs[item.glyph]);
                painter.restore();
            }
            return true;
        } catch (...) { return false; }
    }
};

class PreviewObserver : public QObject {
    PreviewFontFiles fontFiles;
public:
    PreviewObserver(QObject *parent, PreviewFontFiles files) : QObject(parent), fontFiles(files) {}
    bool eventFilter(QObject *object, QEvent *event) override {
        auto *widget = qobject_cast<QWidget *>(object);
        if (event->type() == QEvent::Show && widget && widget->inherits("AdvancedFontSettingsView"))
            QTimer::singleShot(0, widget, [widget, files = fontFiles] {
                auto *slider = widget->findChild<QAbstractSlider *>(QStringLiteral("weightScrubber"));
                auto *before = widget->findChild<QLabel *>(QStringLiteral("lblBefore"));
                auto *after = widget->findChild<QLabel *>(QStringLiteral("lblAfter"));
                if (!slider || !before || !after || slider->minimum() != 0 || slider->maximum() != 8) return;
                slider->setTracking(true);
                auto *reference = dynamic_cast<Preview *>(before->findChild<QObject *>(QStringLiteral("nfx6CSMPreview")));
                if (reference) reference->setBaseline(slider->value() + 1);
                else {
                    reference = new Preview(before, nullptr, slider->value() + 1, nullptr, files);
                    new Preview(after, slider, 0, reference, files);
                }
            });
        return false;
    }
};
}
void installCSMPreview(PreviewFontFiles files) { qApp->installEventFilter(new PreviewObserver(qApp, files)); }
}
