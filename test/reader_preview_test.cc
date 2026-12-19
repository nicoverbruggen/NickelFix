#include "../src/nickel-qt6/reader/csm_preview.cc"
#include <QSlider>
#include <QElapsedTimer>
#include <cstdio>

static void check(bool condition, const char *message)
{
    if (!condition) qFatal("%s", message);
}

static QStringList fixturePaths;
static QStringList fixtureFiles(const QString &) { return fixturePaths; }

static quint64 ink(const QImage &image)
{
    quint64 sum = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) sum += 255 - qGray(image.pixel(x, y));
    return sum;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QLabel before, after;
    QSlider slider;
    slider.setRange(0, 8);
    slider.setValue(0);
    for (QLabel *label : {&before, &after}) {
        label->resize(340, 180);
        QFont font(QStringLiteral("DejaVu Sans"));
        font.setPixelSize(24);
        label->setFont(font);
        label->setText(QStringLiteral("Hamburgefonts\nRegular and italic text 123"));
        QPalette palette;
        palette.setColor(QPalette::Window, Qt::white);
        palette.setColor(QPalette::WindowText, Qt::black);
        label->setPalette(palette);
    }
    auto *reference = new nfx6::Preview(&before, nullptr, 1);
    new nfx6::Preview(&after, &slider, 0, reference);
    const QImage baseline = before.grab().toImage();
    check(baseline == after.grab().toImage(), "equal strengths produced different previews");
    check(ink(baseline) > 100000, "preview did not render text");
    QElapsedTimer timer;
    timer.start();
    quint64 previous = ink(baseline);
    for (int step = 1; step <= 8; ++step) {
        slider.setValue(step);
        const QImage image = after.grab().toImage();
        check(ink(image) > previous, "slider did not increase preview thickness");
        previous = ink(image);
        check(before.grab().toImage() == baseline, "slider changed BEFORE");
    }
    std::printf("Preview sweep: %lld ms for eight cached strength changes\n", static_cast<long long>(timer.elapsed()));
    QFont bold = after.font();
    bold.setWeight(QFont::Bold);
    const QImage strong = after.grab().toImage();
    after.setFont(bold);
    check(after.grab().toImage() == strong, "native weight selected a bold preview face");
    slider.setValue(0);
    check(after.grab().toImage() == baseline, "returning to the original strength changed pixels");
    reference->setBaseline(9);
    check(ink(before.grab().toImage()) > ink(baseline), "reopened BEFORE did not use the saved strength");
    QLabel complete, overflow;
    for (QLabel *label : {&complete, &overflow}) {
        label->setFont(QFont(QStringLiteral("DejaVu Sans")));
        QFont font = label->font(); font.setPixelSize(24); label->setFont(font);
        label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        label->resize(200, 52);
        label->setMargin(4);
        new nfx6::Preview(label, nullptr, 1);
    }
    complete.setText(QStringLiteral("First"));
    overflow.setText(QStringLiteral("First\nSecond"));
    check(complete.grab().toImage() != overflow.grab().toImage(), "preview omitted the partially visible final line");
    complete.setMargin(12);
    complete.resize(200, 100);
    const auto inset = complete.grab().toImage();
    for (int y = 1; y < 12; ++y) for (int x = 1; x < inset.width() - 1; ++x)
        check(qGray(inset.pixel(x, y)) == qGray(complete.palette().color(QPalette::Window).rgb()), "preview ignored the label margin");

    if (app.arguments().size() > 1) {
        fixturePaths = {app.arguments()[1]};
        const QRawFont fileFont(fixturePaths[0], 24);
        check(fileFont.isValid(), "custom font fixture is invalid");
        const QString family = fileFont.familyName();
        check(!QFontDatabase::families().contains(family, Qt::CaseInsensitive), "custom font fixture is already registered");
        QLabel fallback, loaded, expected;
        for (QLabel *label : {&fallback, &loaded, &expected}) {
            QFont font(family); font.setPixelSize(24); label->setFont(font);
            label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            label->setFrameStyle(QFrame::Box);
            label->setMargin(3);
            label->setText(QStringLiteral("Libron Hamburgefonts 123"));
            label->resize(340, 180);
        }
        new nfx6::Preview(&fallback, nullptr, 1);
        const auto missing = fallback.grab().toImage();
        new nfx6::Preview(&loaded, nullptr, 1, nullptr, fixtureFiles);
        const auto actual = loaded.grab().toImage();
        check(actual != missing, "custom preview still uses the fallback font");
        check(!QFontDatabase::families().contains(family, Qt::CaseInsensitive), "preview leaked a font registration");
        const int ownedElsewhere = QFontDatabase::addApplicationFont(fixturePaths[0]);
        check(ownedElsewhere >= 0, "reference font could not be loaded");
        new nfx6::Preview(&expected, nullptr, 1, nullptr, fixtureFiles);
        check(expected.grab().toImage() == actual, "preview differs from the registered custom font");
        check(QFontDatabase::families().contains(family, Qt::CaseInsensitive), "preview removed another owner's registration");
        QFontDatabase::removeApplicationFont(ownedElsewhere);
        std::puts("PASS: custom font after cold start, registration cleanup and matching glyph pixels");
    }
    std::puts("PASS: live preview, fixed BEFORE, neutral font weight, normal clipping and label margins");
}
