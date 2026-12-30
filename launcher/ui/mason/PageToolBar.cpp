// SPDX-License-Identifier: GPL-3.0-only
#include "PageToolBar.h"

#include <QAction>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMenu>
#include <QToolBar>
#include <QToolButton>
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

    auto* row = new QWidget(window);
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
                if (needsSelection) {
                    const auto update = [button, action] { button->setVisible(action->isEnabled() && action->isVisible()); };
                    QObject::connect(action, &QAction::changed, button, update);
                    update();
                }
                layout->addWidget(button);
                shown.append(action);
            }
        }
    };
    addButtons(c_mainActions, false);
    addButtons(c_selectionActions, true);

    auto* menu = new QMenu(row);
    QObject::connect(menu, &QMenu::aboutToShow, menu, [menu, bar, shown] {
        menu->clear();
        for (QAction* action : actionsOf(bar)) {
            if (!action) {
                menu->addSeparator();
            } else if (!shown.contains(action)) {
                menu->addAction(action);
            }
        }
    });
    auto* more = new QToolButton(row);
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
