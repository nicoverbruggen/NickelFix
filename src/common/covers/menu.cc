#include "clear.h"
#include "epub.h"
#include <QApplication>
#include <QDialog>
#include <QEvent>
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
    using ShowReject = void (*)(QDialog *, bool);
    const Create getOKDialog = resolve<Create>("_ZN25ConfirmationDialogFactory11getOKDialogEv");
    const SetText title = resolve<SetText>("_ZN18ConfirmationDialog8setTitleERK7QString");
    const SetText text = resolve<SetText>("_ZN18ConfirmationDialog7setTextERK7QString");
    const SetText accept = resolve<SetText>("_ZN18ConfirmationDialog19setAcceptButtonTextERK7QString");
    const SetText reject = resolve<SetText>("_ZN18ConfirmationDialog19setRejectButtonTextERK7QString");
    const ShowReject showReject = resolve<ShowReject>("_ZN18ConfirmationDialog22setRejectButtonVisibleEb");

    bool available() const { return getOKDialog && title && text && accept && reject && showReject; }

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

void confirm(QPointer<QWidget> library, const DialogApi &api)
{
    static QPointer<ClearJob> active;
    if (active || !library) return;
    auto *dialog = api.create();
    if (!dialog) return;
    api.title(dialog, QStringLiteral("Clear EPUB thumbnails?"));
    api.text(dialog, QStringLiteral("NickelFix clears only sideloaded EPUB thumbnails on internal storage. It skips books without a readable cover. "
                                    "Artwork saved only in the cache will be lost."));
    api.reject(dialog, QStringLiteral("Cancel"));
    api.showReject(dialog, true);
    api.accept(dialog, QStringLiteral("Clear"));
    QObject::connect(dialog, &QDialog::accepted, library, [=] {
        if (active) return;
        auto *progress = api.create();
        if (!progress) return;
        api.title(progress, QStringLiteral("Checking EPUB covers…"));
        api.text(progress, QStringLiteral("Large libraries may take a while. Nickel will rebuild covers as you browse."));
        progress->setEnabled(false);
        progress->open();
        auto *job = new ClearJob;
        active = job;
        QObject::connect(job, &QThread::finished, progress, [=] {
            api.title(progress, QStringLiteral("EPUB thumbnail cache"));
            const auto result = job->result;
            QString report = result.removed == 1 ? QStringLiteral("Removed 1 cached image.")
                                                 : QStringLiteral("Removed %1 cached images.").arg(result.removed);
            if (result.skipped) report += result.skipped == 1 ? QStringLiteral(" Skipped 1 book.")
                                                              : QStringLiteral(" Skipped %1 books.").arg(result.skipped);
            if (result.failed) report += QStringLiteral(" Some files could not be cleared.");
            if (result.removed) {
                report += refreshBooks(library, progress)
                    ? QStringLiteral(" Covers will refresh as you browse.")
                    : QStringLiteral(" Restart Nickel to refresh covers.");
            }
            api.text(progress, report);
            progress->setEnabled(true);
        });
        QObject::connect(job, &QThread::finished, job, &QObject::deleteLater);
        job->start(QThread::LowPriority);
    });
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
            if (action->objectName() == "nfxClearEpub" || action->objectName() == "nfxRescan") return false;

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
            auto *clear = addItem(QStringLiteral("nfxClearEpub"), QStringLiteral("Clear EPUB thumbnail cache"));
            if (clear) connect(clear, &QAction::triggered, library, [=] {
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
