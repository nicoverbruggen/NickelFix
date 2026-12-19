#include "grid.h"
#include "../kepub-reader/detour.h"
#include "../../common/compat/code_signature.h"
#include "config.h"
#include "util.h"
#include <QApplication>
#include <QThread>
#include <QScopedValueRollback>
#include <dlfcn.h>

extern "C" void *nh_dlhook(void *, const char *, void *);

namespace nfx {
namespace {
// Kobo 4.46.23852. The grid builds its scrolling page before the item
// loop. Each iteration constructs a tile, assigns gestures and adds the
// tile to the page's grid. Verify the destination of each relevant call.
constexpr char grid[] = "_ZN15GridLibraryViewC1Eii";
constexpr char base[] = "_ZN24GenericVolumeLibraryViewC2Ev";
constexpr char dragon[] = "_ZN17DragonLibraryViewC2Ev";
constexpr char tile[] = "_ZN18GridViewItemWidgetC1EP7QWidget";
constexpr size_t tileCall = 0x80;
constexpr CodeReference calls[] = {
    {0x16, dragon},
    {0x56, "_ZN15GridLibraryView21resetLayoutDimensionsEv"},
    {tileCall, tile},
    {0x10c, "_ZN11QGridLayout9addWidgetEP7QWidgetii6QFlagsIN2Qt13AlignmentFlagEE"}
};
constexpr CodeSignature gridCode(360, 0, 0,
    "5a6c56c53889110287da1ec3bc0b710110d6e37ab8cf06695c9771ac793d5d14",
    calls, sizeof calls / sizeof *calls, nullptr, 0);
constexpr CodeSignature tileCode(580, 0, 0,
    "e1274dc14b337e83f76ffb0b02e838922eae8de144626b4f9b1828a5f38008c7",
    nullptr, 0, nullptr, 0);

void *(*createTile)(void *, QWidget *);
uintptr_t gridReturn;
bool verbose;

void *construct(void *self, QWidget *parent)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    if (caller == gridReturn && qApp && QThread::currentThread() == qApp->thread()) {
        // Let Nickel own construction and insertion. Starting with the
        // final parent avoids a second Qt5 style pass over the whole tile.
        if (auto *page = gridParent(parent)) {
            if (verbose && !page->layout()->count()) NTF_LOG_BUFFERED("My Books grid widgets using page parent.");
            parent = page;
        }
    }
    return createTile(self, parent);
}

// The controller allocates the grid. The first base constructor creates
// its QWidget. At that point the grid has no children to restyle yet.
constexpr CodeReference gridCall(0x1a, grid);
constexpr CodeReference baseCall(0x10, base);
constexpr CodeSignature controllerCode(186, 0, 0,
    "7677a26e4fc1c2f17e2208b0a9d374c809ec5fc8308c3da389ad9b6413c88bee",
    &gridCall, 1, nullptr, 0);
constexpr CodeSignature dragonCode(696, 0, 0,
    "4e85d6b88dc061fc8edd2399b0609cdae002d01fc76a61c77791eb7f8d02a928",
    &baseCall, 1, nullptr, 0);
constexpr CodeSignature baseCode(200, 0, 0,
    "0d2323c7d36f57e74d78502bc0a897c8844ad06ed2253cb22f9c5a863116ccf4",
    nullptr, 0, nullptr, 0);

void *(*createGrid)(void *, int, int);
void *(*createBase)(void *);
uintptr_t controllerReturn, dragonReturn;
void *building;

void *constructGrid(void *self, int rows, int columns)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    if (caller != controllerReturn || !qApp || QThread::currentThread() != qApp->thread())
        return createGrid(self, rows, columns);

    QScopedValueRollback<void *> scope(building);
    building = self;
    return createGrid(self, rows, columns);
}

void *constructBase(void *self)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    void *result = createBase(self);
    if (caller != dragonReturn || result != self || !qApp || QThread::currentThread() != qApp->thread()
        || self != building) return result;

    auto *page = static_cast<QWidget *>(self);
    if (!page->parentWidget() && page->isHidden()) {
        if (auto *stack = homeStack(QApplication::activeWindow())) {
            // Nickel still inserts the page and switches to it after binding
            // the books. Do not select or show a partially constructed page.
            page->setParent(stack);
            if (verbose) NTF_LOG_BUFFERED("My Books grid using Home stack.");
        }
    }
    return result;
}

struct Hook {
    const char *name;
    void *original;
    void *replacement;
};

bool install(void *handle)
{
    const auto symbol = [handle](const char *name) { return reinterpret_cast<uintptr_t>(dlsym(handle, name)); };
    const auto view = symbol(grid);
    const auto item = symbol(tile);
    const auto controller = symbol("_ZN28GridAndListLibraryControllerI15GridLibraryViewE8loadViewEv");
    const auto library = symbol(dragon);
    const auto widget = symbol(base);
    if (!(view & 1) || !(item & 1) || !(controller & 1) || !(library & 1) || !(widget & 1)) return false;
    const auto memory = ModuleMemory::containing(reinterpret_cast<void *>(view));
    if (!matchesCode(memory, view - 1, gridCode, symbol)
        || !matchesCode(memory, item - 1, tileCode, symbol)
        || !matchesCode(memory, controller - 1, controllerCode, symbol)
        || !matchesCode(memory, library - 1, dragonCode, symbol)
        || !matchesCode(memory, widget - 1, baseCode, symbol)) return false;

    gridReturn = view - 1 + tileCall + 4;
    controllerReturn = controller - 1 + gridCall.offset + 4;
    dragonReturn = library - 1 + baseCall.offset + 4;
    createTile = reinterpret_cast<decltype(createTile)>(item);
    createGrid = reinterpret_cast<decltype(createGrid)>(view);
    createBase = reinterpret_cast<decltype(createBase)>(widget);
    const Hook hooks[] = {
        {tile, reinterpret_cast<void *>(item), reinterpret_cast<void *>(construct)},
        {base, reinterpret_cast<void *>(widget), reinterpret_cast<void *>(constructBase)},
        {grid, reinterpret_cast<void *>(view), reinterpret_cast<void *>(constructGrid)}
    };
    for (size_t i = 0; i < sizeof hooks / sizeof *hooks; ++i) {
        const auto &hook = hooks[i];
        auto *previous = nh_dlhook(handle, hook.name, hook.replacement);
        if (previous == hook.original) continue;
        if (previous && nh_dlhook(handle, hook.name, previous) != hook.replacement)
            ntf_patch_unsafe("My Books grid hook rollback failed");
        while (i) {
            const auto &prior = hooks[--i];
            if (nh_dlhook(handle, prior.name, prior.original) != prior.replacement)
                ntf_patch_unsafe("My Books grid hook rollback failed");
        }
        return false;
    }
    return true;
}
}

void initializeBookGrid()
{
    if (sizeof(void *) != 4 || !ntf_global_config_bool("nf_enabled", true)
        || !ntf_global_config_bool("nf_book_grid", true)) return;
    verbose = ntf_global_config_bool("ntf_log", false);
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    const bool active = handle && install(handle);
    if (handle) dlclose(handle);
    NTF_LOG("My Books grid widgets %s.", active ? "active" : "inactive");
}
}
