#include "clear.h"
#include "epub.h"
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QTouchEvent>
#include <QVBoxLayout>
#include <QWidgetAction>

namespace {
// Nickel sends touch events without synthesized mouse clicks.
class Button : public QPushButton {
public:
    Button(const QString &label, QWidget *parent = nullptr) : QPushButton(label, parent) {
        setAttribute(Qt::WA_AcceptTouchEvents);
        setAutoDefault(false);
    }
    bool event(QEvent *event) override {
        switch (event->type()) {
        case QEvent::TouchBegin:
            setDown(true);
            return true;
        case QEvent::TouchEnd: {
            auto *touch = static_cast<QTouchEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const auto &points = touch->points();
            const bool inside = points.size() == 1 && rect().contains(points.first().position().toPoint());
#else
            const auto &points = touch->touchPoints();
            const bool inside = points.size() == 1 && rect().contains(points.first().pos().toPoint());
#endif
            const bool activate = isDown() && inside;
            setDown(false);
            if (activate) click();
            return true;
        }
        case QEvent::TouchCancel:
            setDown(false);
            return true;
        default: return QPushButton::event(event);
        }
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        const QColor background = isFlat() ? QColor(Qt::white) : QColor(217, 217, 217);
        painter.fillRect(rect(), isDown() ? QColor(Qt::black) : background);
        painter.setPen(isDown() ? Qt::white : Qt::black);
        if (isFlat()) {
            painter.drawText(rect().adjusted(height() / 3, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text());
        } else {
            painter.drawText(rect(), Qt::AlignCenter, text());
        }
    }
};

// Nickel replaces punctuation in image IDs. Use the actual library mapping
// instead of trying to turn a thumbnail filename back into a book path.
bool readBookIds(const QString &connection, nfx::BookIds &books)
{
    auto db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
    db.setDatabaseName(QStringLiteral("/mnt/onboard/.kobo/KoboReader.sqlite"));
    db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
    if (!db.open()) return false;
    QSqlQuery query(db);
    query.setForwardOnly(true);
    if (!query.exec(QStringLiteral("SELECT ImageID, ContentID FROM content WHERE BookID IS NULL "
                                   "AND ImageID GLOB 'file____mnt_onboard_*_[eE][pP][uU][bB]'"))) return false;
    while (query.next()) {
        const QByteArray id = query.value(0).toString().toUtf8();
        // A shared cache entry has no single owner. Leave it alone.
        books.insert(id, books.contains(id) ? QString() : query.value(1).toString());
    }
    return !query.lastError().isValid();
}

class ClearJob : public QThread {
public:
    nfx::ClearResult result;
    void run() override
    {
        const QString connection = QStringLiteral("nickelfix-epub-covers");
        nfx::BookIds books;
        const bool ok = readBookIds(connection, books);
        // Release the read transaction before opening any EPUBs.
        QSqlDatabase::removeDatabase(connection);
        if (!ok) {
            ++result.failed;
            return;
        }
        result = nfx::clearEpubThumbnails(QStringLiteral("/mnt/onboard/.kobo-images"), books,
            [](const QString &bookId) { return !nfx::epubCover(bookId).isNull(); });
    }
};

QScrollBar *pageBar(QWidget *library)
{
    auto *scroll = library->findChild<QWidget *>("scrollContainer");
    if (!scroll || !scroll->inherits("ScrollableContentWidgetBase")) return nullptr;
    auto *bar = scroll->findChild<QScrollBar *>("scrollBar");
    return bar && bar->inherits("TouchScrollBar") ? bar : nullptr;
}

bool refreshBooks(QWidget *library, QDialog *dialog)
{
    if (!nfx::purgeMemoryImages() || !library || !library->isVisible()) return false;
    // Reselect the current layout. A repaint or a request for the same page
    // reuses the existing cover widgets without asking for the images again.
    const char *signal = library->inherits("DragonListLibraryView") ? "listView" : "coverView";
    if (!QMetaObject::invokeMethod(library, signal, Qt::QueuedConnection)) return false;

    // Nickel replaces the view and starts at page one. Look up the new view
    // when the result dialog closes, once the library has its page count.
    auto *bar = pageBar(library);
    if (bar && bar->isVisible() && bar->value() > 1) {
        const int page = bar->value();
        const QByteArray type = library->metaObject()->className();
        auto *window = library->window();
        QObject::connect(dialog, &QDialog::finished, window, [window, type, page] {
            for (auto *view : window->findChildren<QWidget *>("DragonLibraryView")) {
                if (!view->isVisible() || type != view->metaObject()->className()) continue;
                auto *current = pageBar(view);
                if (current && current->maximum() >= page && current->value() != page)
                    QMetaObject::invokeMethod(view, "goToPage", Qt::QueuedConnection, Q_ARG(int, page));
                break;
            }
        });
    }
    // Home keeps its current reads alive while My Books is open. Purging
    // the shared cache leaves a separate decoded image in each tile.
    auto *home = library->window()->findChild<QWidget *>("HomePageView");
    if (!home) return true;
    if (!home->inherits("HomePageView")) return false;
    bool refreshed = true;
    for (auto *tile : home->findChildren<QWidget *>()) {
        if (tile->inherits("BookCoverView") && !nfx::refreshHomeCover(tile)) refreshed = false;
    }
    return refreshed;
}

void confirm(QPointer<QWidget> library, QFont font, int height)
{
    static QPointer<ClearJob> active;
    if (active) return;
    auto *dialog = new QDialog(library->window(), Qt::Dialog | Qt::FramelessWindowHint);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("nfxClearDialog");
    // Scale the dialog with the active menu row and keep the menu typeface
    // for the title and actions.
    const int padding = height * 5 / 8;
    dialog->setFixedWidth(qMin(library->window()->width() - height, height * 10));
    dialog->setStyleSheet("QDialog {background:white; border:3px solid black;} QLabel {color:black;}");
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(padding, padding, padding, padding);
    layout->setSpacing(height / 2);
    auto *title = new QLabel(QStringLiteral("Clear EPUB thumbnails?"), dialog);
    QFont heading(font);
    heading.setItalic(false);
    heading.setPixelSize(padding);
    title->setFont(heading);
    title->setWordWrap(true);
    layout->addWidget(title);
    auto *message = new QLabel(QStringLiteral("NickelFix checks sideloaded EPUBs on internal storage and skips books without a readable cover. "
        "For other EPUBs, artwork saved only in the cache will be lost.\n\n"
        "Purchases and library loans synced through Kobo are unaffected."), dialog);
    QFont body(font);
    body.setItalic(false);
    body.setFamily(QStringLiteral("DefaultSansSerif"));
    body.setStyleHint(QFont::SansSerif);
    message->setFont(body);
    message->setWordWrap(true);
    layout->addWidget(message);
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(height / 7);
    auto *cancel = new Button(QStringLiteral("Cancel"), dialog);
    auto *clear = new Button(QStringLiteral("Clear"), dialog);
    for (auto *button : {cancel, clear}) {
        button->setFont(font);
        const int textWidth = button->fontMetrics().boundingRect(button->text()).width();
        button->setFixedSize(qMax(height * 5 / 2, textWidth + height), height);
    }
    cancel->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(clear);
    buttons->addStretch();
    layout->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    QObject::connect(clear, &QPushButton::clicked, dialog, [=] {
        if (active) return;
        clear->hide();
        cancel->hide();
        title->setText(QStringLiteral("Checking EPUB covers…"));
        message->setText(QStringLiteral("Large libraries may take a while. Nickel will rebuild covers as you browse."));
        auto *job = new ClearJob;
        active = job;
        QObject::connect(job, &QThread::finished, dialog, [=] {
            title->setText(QStringLiteral("EPUB thumbnail cache"));
            const auto result = job->result;
            QString report = result.removed == 1 ? QStringLiteral("Removed 1 cached image.")
                                                 : QStringLiteral("Removed %1 cached images.").arg(result.removed);
            if (result.skipped) report += result.skipped == 1 ? QStringLiteral(" Skipped 1 book.")
                                                              : QStringLiteral(" Skipped %1 books.").arg(result.skipped);
            if (result.failed) report += QStringLiteral(" Some files could not be cleared.");
            if (result.removed) {
                report += refreshBooks(library, dialog)
                    ? QStringLiteral(" Covers will refresh as you browse.")
                    : QStringLiteral(" Restart Nickel to refresh covers.");
            }
            message->setText(report);
            cancel->setText(QStringLiteral("OK"));
            cancel->show();
            const QPoint center = dialog->geometry().center();
            dialog->adjustSize();
            dialog->move(center - dialog->rect().center());
        });
        QObject::connect(job, &QThread::finished, job, &QObject::deleteLater);
        job->start(QThread::LowPriority);
    });
    dialog->ensurePolished();
    dialog->resize(dialog->width(), layout->totalHeightForWidth(dialog->width()));
    dialog->open();
    dialog->move(library->window()->geometry().center() - dialog->rect().center());
}

class BookMenu : public QObject {
public:
    BookMenu(QObject *parent, bool covers, nfx::PlugManagerGetter scanner)
        : QObject(parent), covers(covers), scanner(scanner) {}
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() != QEvent::Show || !object->inherits("NickelTouchMenu")) return false;
        auto *menu = qobject_cast<QMenu *>(object);
        if (!menu || !menu->parentWidget() || menu->parentWidget()->objectName() != "topMenu") return false;
        // Match the Books overflow menu independently of the UI language.
        QWidget *bar = menu->parentWidget()->parentWidget();
        if (!bar || bar->objectName() != "menuBarContainer" || !(bar = bar->parentWidget())
            || !bar->inherits("DragonMenuBar")) return false;
        auto *library = bar->parentWidget();
        if (!library || !(library = library->parentWidget()) || library->objectName() != "DragonLibraryView"
            || !(library->inherits("DragonLibraryView") || library->inherits("GridLibraryView")
                 || library->inherits("DragonListLibraryView"))) return false;
        for (auto *action : menu->actions())
            if (action->objectName() == "nfxClearEpub" || action->objectName() == "nfxRescan") return false;
        auto *item = menu->findChild<QLabel *>("menuTextItemLabel");
        if (!item) return false;
        const QFont font = item->font();
        const int height = item->height();
        const QRect before = menu->geometry();
        auto addButton = [=](const QString &name, const QString &label) {
            menu->addSeparator();
            auto *action = new QWidgetAction(menu);
            action->setObjectName(name);
            auto *button = new Button(label);
            button->setObjectName(name + "Button");
            button->setFont(font);
            button->setFixedHeight(height);
            button->setFlat(true);
            button->setMinimumWidth(button->fontMetrics().boundingRect(label).width() + height);
            action->setDefaultWidget(button);
            menu->addAction(action);
            return button;
        };
        // Ask Nickel to scan local storage, without simulating USB events.
        QObject *manager = scanner ? scanner() : nullptr;
        const bool rescan = manager && manager->inherits("PlugWorkflowManager")
            && manager->thread() == qApp->thread() && manager->metaObject()->indexOfSlot("sync()") >= 0;
        if (!rescan && !covers) return false;
        if (rescan) {
            auto *scan = addButton(QStringLiteral("nfxRescan"), QStringLiteral("Rescan books"));
            connect(scan, &QPushButton::clicked, manager, [=] {
                menu->close();
                QMetaObject::invokeMethod(manager, "sync", Qt::QueuedConnection);
            });
        }
        if (covers) {
            auto *clear = addButton(QStringLiteral("nfxClearEpub"), QStringLiteral("Clear EPUB thumbnail cache"));
            connect(clear, &QPushButton::clicked, library, [=] {
                menu->close();
                confirm(library, font, height);
            });
        }
        menu->resize(menu->sizeHint());
        menu->move(before.right() + 1 - menu->width(), before.top());
        return false;
    }
private:
    const bool covers;
    const nfx::PlugManagerGetter scanner;
};
}

void nfx::installBooksMenu(bool covers, PlugManagerGetter scanner)
{
    if (qApp) qApp->installEventFilter(new BookMenu(qApp, covers, scanner));
}
