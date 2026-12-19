#pragma once

#include <QGridLayout>
#include <QStackedWidget>
#include <QWidget>

namespace nfx {
void initializeBookGrid();

// Only the stack displaying Home is known to receive the new library
// page. Home itself contains other stacks for its recommendations.
inline QStackedWidget *homeStack(QWidget *window)
{
    if (!window || !window->inherits("MainWindowView")) return nullptr;
    QStackedWidget *result = nullptr;
    for (auto *stack : window->findChildren<QStackedWidget *>()) {
        auto *current = stack->currentWidget();
        if (!current || !current->isVisible() || !current->inherits("HomePageView")) continue;
        if (result || stack->window() != window || stack->count() != 1) return nullptr;
        result = stack;
    }
    return result;
}

// Nickel owns the view and all its children. Resolve the page at the
// point of construction, and leave an ambiguous or changed tree alone.
inline QWidget *gridParent(QWidget *view)
{
    if (!view || !view->inherits("DragonLibraryView") || view->objectName() != QStringLiteral("DragonLibraryView"))
        return nullptr;
    const auto pages = view->findChildren<QWidget *>(QStringLiteral("scrollableContentContainer"));
    if (pages.size() != 1) return nullptr;
    auto *page = pages.first();
    if (!qobject_cast<QGridLayout *>(page->layout())) return nullptr;
    auto *gesture = page->parentWidget();
    if (!gesture || !gesture->inherits("GestureReceivingContainer")) return nullptr;
    auto *scroll = gesture->parentWidget();
    if (!scroll || !scroll->inherits("ScrollableContentWidgetBase")
        || scroll->objectName() != QStringLiteral("scrollContainer")) return nullptr;
    return page;
}
}
