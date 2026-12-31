// SPDX-License-Identifier: GPL-3.0-only
#include "PageToolBar.h"

#include <QAction>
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
/// For pages that have nothing to add or download.
const QStringList c_folderActions = { "actionView_Folder", "actionViewFolder", "actionOpen_Folder" };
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

/// Buttons in a row. Those that do not fit are hidden, all actions are in the context menu of the page.
class ActionRow : public QWidget {
   public:
    using QWidget::QWidget;

    void add(QToolButton* button, QAction* action, bool needsSelection)
    {
        m_items.append({ button, action, needsSelection });
        QObject::connect(action, &QAction::changed, this, [this] { fit(); });
    }

    void fit()
    {
        QList<Item*> wanted;
        int width = 0;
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
        // the height does not depend on what is shown now, so the page does not jump
        QSize size;
        for (const Item& item : m_items) {
            const QSize button = item.button->sizeHint();
            size = { size.isEmpty() ? button.width() : size.width(), qMax(size.height(), button.height()) };
        }
        const auto margins = layout()->contentsMargins();
        return { size.width(), size.height() + margins.top() + margins.bottom() };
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
    addButtons(c_mainActions, false);
    addButtons(c_selectionActions, true);
    if (!std::ranges::any_of(shown, [](const QAction* action) { return c_mainActions.contains(action->objectName()); })) {
        addButtons(c_folderActions, false);
    }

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
