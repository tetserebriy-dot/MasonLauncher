// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QWidget>

class QAction;
class QLineEdit;
class QMenu;
class QToolButton;

/// Left side of the main window: search, instance list, account and launcher menu.
class InstanceSidebar : public QWidget {
    Q_OBJECT

   public:
    static constexpr int MinWidth = 220;
    static constexpr int DefaultWidth = 264;
    static constexpr int MaxWidth = 520;

    InstanceSidebar(QWidget* list, QAction* create, QAction* accounts, QMenu* launcherMenu, QWidget* parent = nullptr);

    void clearSearch();
    void retranslate();

   signals:
    void searchChanged(const QString& text);

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QLineEdit* m_search;
    QToolButton* m_create;
    QToolButton* m_account;
    QToolButton* m_menu;
};
