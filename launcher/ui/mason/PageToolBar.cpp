// SPDX-License-Identifier: GPL-3.0-only
#include "PageToolBar.h"

#include <QAction>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMenu>
#include <QToolBar>
#include <QToolButton>
#include <algorithm>
#include <memory>

#include "ui/widgets/WideBar.h"

namespace {
/// Always visible. The first one found is highlighted.
const QStringList c_mainActions = { "actionDownloadItem", "actionInstall_Loader", "actionUpdateItem", "actionAddItem",
                                    "actionAdd",          "actionChange_version" };
/// Visible while something is selected.
const QStringList c_selectionActions = { "actionJoin",       "actionCopy_Image", "actionUpload",
                                         "actionRemoveItem", "actionRemove",     "actionDelete" };

/// Actions of the toolbar in order, nullptr for a separator. The separators belong to the temporary menu.
QList<QAction*> actionsOf(WideBar* bar)
{
    const std::unique_ptr<QMenu> menu(bar->createContextMenu());
    QList<QAction*> actions = menu->actions();
    for (QAction*& action : actions) {
        if (action->isSeparator()) {
            action = nullptr;
        }
    }
    return actions;
}

/// Buttons in a row. Those that do not fit are hidden and go to the "Actions" menu.
class ActionRow : public QWidget {
   public:
    using QWidget::QWidget;

    void add(QToolButton* button, QAction* action, bool needsSelection)
    {
        m_items.append({ button, action, needsSelection });
        QObject::connect(action, &QAction::changed, this, [this] { fit(); });
    }
    void setMore(QToolButton* more) { m_more = more; }

    bool isShown(const QAction* action) const
    {
        return std::ranges::any_of(m_items, [action](const Item& item) { return item.action == action && !item.button->isHidden(); });
    }

    void fit()
    {
        QList<Item*> wanted;
        int width = m_more->sizeHint().width();
        for (Item& item : m_items) {
            const bool useful = item.action->isVisible() && (!item.needsSelection || item.action->isEnabled());
            if (useful) {
                wanted.append(&item);
                width += item.button->sizeHint().width() + layout()->spacing();
            } else {
                item.button->hide();
            }
        }
        // the main button always stays, it is the first one
        while (width > this->width() && wanted.size() > 1) {
            const Item* extra = wanted.takeAt(1);
            width -= extra->button->sizeHint().width() + layout()->spacing();
            extra->button->hide();
        }
        for (const Item* item : wanted) {
            item->button->show();
        }
    }

    QSize minimumSizeHint() const override
    {
        const int first = m_items.isEmpty() ? 0 : m_items.first().button->sizeHint().width() + layout()->spacing();
        return { first + m_more->sizeHint().width(), QWidget::minimumSizeHint().height() };
    }

   protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        fit();
    }

   private:
    struct Item {
        QToolButton* button;
        QAction* action;
        bool needsSelection;
    };
    QList<Item> m_items;
    QToolButton* m_more = nullptr;
};

QToolButton* createButton(QAction* action, QWidget* parent)
{
    auto* button = new QToolButton(parent);
    button->setDefaultAction(action);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setProperty("role", "action");
    button->setPopupMode(action->menu() ? QToolButton::MenuButtonPopup : QToolButton::DelayedPopup);
    return button;
}
}  // namespace

void Mason::compactPageToolBar(QWidget* page)
{
    auto* window = qobject_cast<QMainWindow*>(page);
    auto* bar = window ? window->findChild<WideBar*>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    if (!bar) {
        return;
    }

    auto* row = new ActionRow(window);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 10);
    layout->setSpacing(6);

    QList<QAction*> shown;
    const QList<QAction*> actions = actionsOf(bar);
    const auto addButtons = [&](const QStringList& names, bool needsSelection) {
        for (const QString& name : names) {
            for (QAction* action : actions) {
                if (!action || action->objectName() != name || !action->isVisible()) {
                    continue;
                }
                auto* button = createButton(action, row);
                if (shown.isEmpty()) {
                    button->setProperty("role", "mainAction");
                }
                row->add(button, action, needsSelection);
                layout->addWidget(button);
                shown.append(action);
            }
        }
    };
    auto* more = new QToolButton(row);
    row->setMore(more);
    addButtons(c_mainActions, false);
    addButtons(c_selectionActions, true);

    auto* menu = new QMenu(row);
    QObject::connect(menu, &QMenu::aboutToShow, menu, [menu, bar, row] {
        menu->clear();
        for (QAction* action : actionsOf(bar)) {
            if (!action) {
                menu->addSeparator();
            } else if (!row->isShown(action)) {
                menu->addAction(action);
            }
        }
    });
    more->setText(QCoreApplication::translate("PageToolBar", "Actions"));
    more->setProperty("role", "action");
    more->setPopupMode(QToolButton::InstantPopup);
    more->setMenu(menu);
    layout->addWidget(more);
    layout->addStretch();

    auto* top = new QToolBar(window);
    top->setObjectName("compactToolBar");
    top->setMovable(false);
    top->setFloatable(false);
    top->setContextMenuPolicy(Qt::PreventContextMenu);
    row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    top->addWidget(row);
    window->addToolBar(Qt::TopToolBarArea, top);

    window->removeToolBar(bar);
}
