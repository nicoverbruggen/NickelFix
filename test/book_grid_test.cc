#include "../src/nickel-qt5/library/grid.h"
#include <QApplication>
#include <QVBoxLayout>

class MainWindowView : public QWidget {
    Q_OBJECT
};
class HomePageView : public QWidget {
    Q_OBJECT
};
class DragonLibraryView : public QWidget {
    Q_OBJECT
};
class ScrollableContentWidgetBase : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};
class GestureReceivingContainer : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    MainWindowView window;
    QStackedWidget stack(&window);
    HomePageView home;
    stack.addWidget(&home);
    if (nfx::homeStack(&window)) qFatal("Selected a hidden Home");
    window.show();
    if (nfx::homeStack(&window) != &stack) qFatal("Missing Home stack");
    {
        QStackedWidget duplicate(&window);
        HomePageView other;
        duplicate.addWidget(&other);
        duplicate.show();
        if (nfx::homeStack(&window)) qFatal("Selected an ambiguous Home stack");
    }
    {
        QWidget library(nfx::homeStack(&window));
        if (!library.isHidden() || stack.count() != 1 || stack.currentWidget() != &home)
            qFatal("Parenting changed the current page");
        stack.addWidget(&library);
        if (library.parentWidget() != &stack || nfx::homeStack(&window))
            qFatal("Unexpected parent or selected a populated stack");
        stack.setCurrentWidget(&library);
        if (!library.isVisible() || home.isVisible()) qFatal("Page switch failed");
    }
    if (nfx::homeStack(&window) != &stack) qFatal("Home did not recover");
    DragonLibraryView view;
    view.setObjectName("DragonLibraryView");
    ScrollableContentWidgetBase scroll(&view);
    scroll.setObjectName("scrollContainer");
    GestureReceivingContainer gesture(&scroll);
    QWidget page(&gesture);
    page.setObjectName("scrollableContentContainer");

    if (nfx::gridParent(nullptr) || nfx::gridParent(&view))
        qFatal("Selected a missing view or a page without a layout");
    {
        QVBoxLayout list(&page);
        if (nfx::gridParent(&view)) qFatal("Selected a list");
    }
    QGridLayout grid(&page);
    for (int i = 0; i < 8; ++i) {
        auto *parent = nfx::gridParent(&view);
        if (parent != &page) qFatal("Missing grid page");
        auto *tile = new QWidget(parent);
        grid.addWidget(tile, i / 4, i % 4);
        if (tile->parentWidget() != parent) qFatal("Layout reparented a tile");
    }
    {
        QWidget duplicate(&gesture);
        duplicate.setObjectName(page.objectName());
        if (nfx::gridParent(&view)) qFatal("Selected an ambiguous page");
    }
    page.setParent(&scroll);
    if (nfx::gridParent(&view)) qFatal("Missing gesture container");
    page.setParent(&gesture);
    scroll.setObjectName("other");
    if (nfx::gridParent(&view)) qFatal("Selected another scroll container");
    scroll.setObjectName("scrollContainer");
    if (nfx::gridParent(&view) != &page) qFatal("Did not recover after a tree change");
}

#include "book_grid_test.moc"
