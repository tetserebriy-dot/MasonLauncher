// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QWidget>

#include "minecraft/auth/MinecraftAccount.h"

class AccountList;
class QLabel;
class QTreeWidget;

/// List of profiles: a click selects, everything else is in the context menu.
class AccountsView : public QWidget {
    Q_OBJECT

   public:
    explicit AccountsView(QWidget* parent = nullptr);

    /// Select the profile that is marked to be used when the launcher starts
    static void applyStartupAccount();

    /// Names of the columns, when there is enough place for them
    void showHeader();

   private:
    void fill();
    void showMenu(const QPoint& position);
    void add(const MinecraftAccountPtr& account);
    void addOffline();
    void remove(int row);
    void move(int row, int delta);
    void changeSkin(const MinecraftAccountPtr& account);

    AccountList* m_accounts;
    QTreeWidget* m_list;
    QLabel* m_empty;
};
