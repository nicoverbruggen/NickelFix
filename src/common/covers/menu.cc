#include "clear.h"
#include "epub.h"
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QElapsedTimer>
#include <QProgressBar>
#include <QTimer>
#include <QMenu>
#include <QPointer>
#include <QScrollBar>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QWidgetAction>
#include <dlfcn.h>

namespace {
template<typename T>
T resolve(const char *symbol)
{
    return reinterpret_cast<T>(dlsym(RTLD_DEFAULT, symbol));
}

using CreateItem = QWidget *(*)(QObject *, QMenu *, const QString &, bool, bool, const QString &);
using AddAction = QWidgetAction *(*)(QObject *, QMenu *, QWidget *, const char *, bool, bool, bool);

struct DialogApi {
    using SetText = void (*)(QDialog *, const QString &);
    using Create = QDialog *(*)();
    using AddWidget = void (*)(QDialog *, QWidget *);
    const AddWidget addWidget = resolve<AddWidget>("_ZN18ConfirmationDialog9addWidgetEP7QWidget");
    using ShowReject = void (*)(QDialog *, bool);
    const Create getOKDialog = resolve<Create>("_ZN25ConfirmationDialogFactory11getOKDialogEv");
    const SetText title = resolve<SetText>("_ZN18ConfirmationDialog8setTitleERK7QString");
    const SetText text = resolve<SetText>("_ZN18ConfirmationDialog7setTextERK7QString");
    const SetText accept = resolve<SetText>("_ZN18ConfirmationDialog19setAcceptButtonTextERK7QString");
    const SetText reject = resolve<SetText>("_ZN18ConfirmationDialog19setRejectButtonTextERK7QString");
    const ShowReject showReject = resolve<ShowReject>("_ZN18ConfirmationDialog22setRejectButtonVisibleEb");

    bool available() const { return addWidget && getOKDialog && title && text && accept && reject && showReject; }

    QDialog *create() const
    {
        // Nickel sets WA_DeleteOnClose and supplies the localized OK button.
        auto *dialog = getOKDialog();
        return dialog && dialog->inherits("ConfirmationDialog") ? dialog : nullptr;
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
                                   "AND ImageID GLOB 'file____mnt_onboard_*_[eE][pP][uU][bB]' "
                                   "AND lower(ImageID) NOT GLOB '*_kepub_epub'"))) return false;
    while (query.next()) {
        const QByteArray id = query.value(0).toString().toUtf8();
        // A shared cache entry has no single owner. Leave it alone.
        books.insert(id, books.contains(id) ? QString() : query.value(1).toString());
    }
    return !query.lastError().isValid();
}

class CoverJob : public QThread {
public:
    std::atomic<bool> cancelled{false};
    std::atomic<int> total{0}, done{0};
    int updated = 0, skipped = 0, failed = 0;
    bool stopped = false;

    void run() override
    {
        try {
            const QString connection = QStringLiteral("nickelfix-epub-covers");
            nfx::BookIds books;
            const bool ok = readBookIds(connection, books);
            // Release the read transaction before opening any EPUBs.
            QSqlDatabase::removeDatabase(connection);
            if (!ok) {
                stopped = true;
                return;
            }
            total = books.size();
            for (auto it = books.cbegin(); it != books.cend() && !cancelled; ++it) {
                const auto cover = nfx::eligibleEpub(it.key(), it.value()) ? nfx::epubCover(it.value()) : QImage();
                if (cancelled) return;
                if (cover.isNull()) ++skipped;
                else if (nfx::generateCover(it.value(), it.key(), cover, cancelled)) ++updated;
                else ++failed;
                ++done;
            }
        } catch (...) {
            stopped = true;
        }
    }

    QString report() const
    {
        QString text = stopped ? QStringLiteral("Could not finish reading the library. ") : QString();
        text += updated == 1 ? QStringLiteral("Regenerated 1 cover.")
                             : QStringLiteral("Regenerated %1 covers.").arg(updated);
        if (skipped) text += QStringLiteral(" Skipped %1.").arg(skipped);
        if (failed) text += QStringLiteral(" Could not save %1.").arg(failed);
        return text;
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
    if (!dialog) {
        // Cancel returns control immediately. Replacing the layout now would
        // take the reader back to page one after they resumed browsing.
        for (auto *tile : library->findChildren<QWidget *>())
            if (tile->inherits("BookCoverView")) nfx::refreshCover(tile);
    } else {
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
    }
    // Home keeps decoded images in current reads and the My Books preview
    // even after the shared cache is purged.
    auto *home = library->window()->findChild<QWidget *>("HomePageView");
    if (!home) return true;
    if (!home->inherits("HomePageView")) return false;
    bool refreshed = true;
    for (auto *tile : home->findChildren<QWidget *>()) {
        if (tile->inherits("BookCoverView") && !nfx::refreshCover(tile)) refreshed = false;
        if (!tile->inherits("MyBooksHomeWidget")) continue;
        for (auto *cover : tile->findChildren<QWidget *>()) {
            if (cover->inherits("ThreeBookVolumeView") && !nfx::refreshCover(cover)) refreshed = false;
        }
    }
    return refreshed;
}

QPointer<CoverJob> active;

void startGeneration(QPointer<QWidget> library, const DialogApi &api)
{
    if (active || !library) return;
    QPointer<QDialog> progress = api.create();
    if (!progress) return;
    api.title(progress, QStringLiteral("Generating covers…"));
    api.text(progress, QStringLiteral("Reading your library…"));
    api.accept(progress, QStringLiteral("Cancel"));
    auto *bar = new QProgressBar(progress);
    bar->setTextVisible(false);
    bar->setRange(0, 1);
    bar->setValue(0);
    bar->setFixedHeight(progress->fontMetrics().height());
    bar->setStyleSheet(QStringLiteral("QProgressBar { border: 2px solid black; background: white; }"
                                      "QProgressBar::chunk { background: black; }"));
    api.addWidget(progress, bar);

    auto *job = new CoverJob;
    active = job;
    auto *timer = new QTimer(progress);
    auto cancel = [job] { job->cancelled = true; };
    QObject::connect(progress, &QDialog::finished, job, cancel);
    QObject::connect(progress, &QObject::destroyed, job, cancel);

    // Poll on the UI thread to bound e-ink updates. A stalled native call
    // must not hold the dialog open or permit a second concurrent writer.
    QElapsedTimer lastChange;
    lastChange.start();
    QObject::connect(timer, &QTimer::timeout, job, [=]() mutable {
        const int total = job->total.load();
        const int done = job->done.load();
        if (total && (bar->maximum() != total || bar->value() != done)) {
            bar->setRange(0, total);
            bar->setValue(done);
            api.text(progress, QStringLiteral("%1 of %2 EPUBs").arg(done).arg(total));
            lastChange.restart();
        } else if (lastChange.elapsed() >= 60000) {
            cancel();
            timer->stop();
            bar->hide();
            api.title(progress, QStringLiteral("Cover generation stopped"));
            api.text(progress, QStringLiteral("No progress for a minute. You can keep using your reader."));
            api.accept(progress, QStringLiteral("OK"));
        }
    });
    QObject::connect(job, &QThread::finished, qApp, [=] {
        const bool showReport = progress && !job->cancelled;
        const bool refreshed = !(job->updated || job->failed) || refreshBooks(library, showReport ? progress.data() : nullptr);
        if (!showReport) return;
        timer->stop();
        bar->hide();
        api.title(progress, QStringLiteral("EPUB covers"));
        QString report = job->report();
        if (!refreshed) report += QStringLiteral(" Restart Nickel to refresh covers.");
        api.text(progress, report);
        api.accept(progress, QStringLiteral("OK"));
    });
    QObject::connect(job, &QThread::finished, job, &QObject::deleteLater);
    progress->open();
    timer->start(500);
    job->start(QThread::LowPriority);
}

void confirm(QPointer<QWidget> library, const DialogApi &api)
{
    if (!library) return;
    auto *dialog = api.create();
    if (!dialog) return;
    if (active) {
        api.title(dialog, QStringLiteral("EPUB covers"));
        api.text(dialog, QStringLiteral("The previous pass is still stopping. Please try again later."));
        dialog->open();
        return;
    }
    api.title(dialog, QStringLiteral("Regenerate EPUB covers?"));
    api.text(dialog, QStringLiteral("This replaces cached artwork for sideloaded EPUBs on internal storage. "
                                    "It can take a while. You can’t use your reader until it finishes or you cancel."));
    api.reject(dialog, QStringLiteral("Cancel"));
    api.showReject(dialog, true);
    api.accept(dialog, QStringLiteral("Generate"));
    QObject::connect(dialog, &QDialog::accepted, library, [=] { startGeneration(library, api); });
    dialog->open();
}

class BookMenu : public QObject {
public:
    BookMenu(QObject *parent, bool covers, nfx::PlugManagerGetter scanner)
        : QObject(parent), covers(covers), scanner(scanner) {}
    bool available() const { return createItem && addAction && (scanner || (covers && dialogs.available())); }

    bool eventFilter(QObject *object, QEvent *event) override {
        // Nickel polishes the populated menu before computing its popup position.
        if (event->type() != QEvent::Polish || !object->inherits("NickelTouchMenu")) return false;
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
        QObject *controller = nullptr;
        for (auto *child : menu->children()) {
            if (!child->inherits("LibraryViewMenuController")) continue;
            if (controller) return false;
            controller = child;
        }
        if (!controller || !controller->inherits("AbstractNickelMenuController")) return false;
        for (auto *action : menu->actions())
            if (action->objectName() == "nfxRegenerateEpub" || action->objectName() == "nfxRescan") return false;

        // Use the same row and gesture delegate as LibraryViewMenuController::loadView.
        // Leave the slot empty and connect the returned action to our handler.
        auto addItem = [=](const QString &name, const QString &label) -> QAction * {
            auto *item = createItem(controller, menu, label, false, false, QString());
            if (!item || !item->inherits("MenuTextItem") || item->parentWidget() != menu)
                return nullptr;
            auto *action = addAction(controller, menu, item, nullptr, true, true, true);
            if (action) action->setObjectName(name);
            return action;
        };
        // Ask Nickel to scan local storage, without simulating USB events.
        QObject *manager = scanner ? scanner() : nullptr;
        const bool rescan = manager && manager->inherits("PlugWorkflowManager")
            && manager->thread() == qApp->thread() && manager->metaObject()->indexOfSlot("sync()") >= 0;
        if (rescan) {
            auto *scan = addItem(QStringLiteral("nfxRescan"), QStringLiteral("Rescan books"));
            if (scan) connect(scan, SIGNAL(triggered(bool)), manager, SLOT(sync()), Qt::QueuedConnection);
        }
        if (covers && dialogs.available()) {
            auto *generate = addItem(QStringLiteral("nfxRegenerateEpub"), QStringLiteral("Regenerate EPUB covers"));
            if (generate) connect(generate, &QAction::triggered, library, [=] {
                confirm(library, dialogs);
            }, Qt::QueuedConnection);
        }
        return false;
    }
private:
    const bool covers;
    const nfx::PlugManagerGetter scanner;
    const DialogApi dialogs;
    const CreateItem createItem = resolve<CreateItem>("_ZN28AbstractNickelMenuController18createMenuTextItemEP5QMenuRK7QStringbbS4_");
    const AddAction addAction = resolve<AddAction>("_ZN22AbstractMenuController15addWidgetActionEP5QMenuP7QWidgetPKcbbb");
};
}

void nfx::installBooksMenu(bool covers, PlugManagerGetter scanner)
{
    if (!qApp) return;
    auto *filter = new BookMenu(qApp, covers, scanner);
    if (filter->available()) qApp->installEventFilter(filter);
    else delete filter;
}
