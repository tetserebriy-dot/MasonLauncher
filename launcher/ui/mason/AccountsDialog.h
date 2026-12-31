// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDialog>

#include "minecraft/auth/MinecraftAccount.h"

class AccountList;
class QLabel;
class QTreeWidget;

/// Small window with profiles: a click selects, everything else is in the context menu.
class AccountsDialog : public QDialog {
    Q_OBJECT

   public:
    explicit AccountsDialog(QWidget* parent = nullptr);

    /// Select the profile that is marked to be used when the launcher starts
    static void applyStartupAccount();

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
