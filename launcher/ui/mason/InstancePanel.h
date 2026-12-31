// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QPointer>
#include <QWidget>
#include <functional>

#include "ui/pages/BasePageContainer.h"

class BasePage;
class MinecraftInstance;
class QAction;
class QHBoxLayout;
class QLabel;
class QMenu;
class QStackedLayout;
class QStackedWidget;
class QToolButton;
class VersionBar;

/// Right side of the main window: launch button, version and all pages of the selected instance.
/// Pages are the regular instance pages, created when their tab is first opened.
class InstancePanel : public QWidget, public BasePageContainer {
    Q_OBJECT

   public:
    /// Actions of the main window that are shown in the panel.
    struct Actions {
        QAction* launch = nullptr;
        QAction* kill = nullptr;
        QAction* folder = nullptr;
        QAction* icon = nullptr;
        QAction* create = nullptr;
        /// Shown at the bottom of the "More" menu.
        QList<QAction*> more;
    };

    InstancePanel(const Actions& actions, QWidget* parent = nullptr);
    ~InstancePanel() override;

    void setInstance(MinecraftInstance* instance);
    MinecraftInstance* instance() const { return m_instance; }
    /// Update everything outside of the pages.
    void refresh();
    /// Save all opened pages. False if something needs attention of the user.
    bool saveAll();
    void retranslate();

    bool selectPage(QString pageId) override;
    BasePage* selectedPage() const override;
    BasePage* getPage(QString pageId) override;
    void refreshContainer() override;
    bool requestClose() override { return true; }

   signals:
    /// The version or the loader of the instance was changed.
    void versionChanged();

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    struct Entry {
        QString id;
        QString title;
        std::function<BasePage*()> create;
        /// Hides pages that make no sense for the instance.
        std::function<bool()> visible;
        BasePage* page = nullptr;
        QToolButton* tab = nullptr;
        QLabel* count = nullptr;
    };

    void createLayout();
    void createEntries();
    void addEntry(const QString& id, std::function<BasePage*()> create, std::function<bool()> visible = {});
    Entry* find(const QString& id);
    void clearPages();
    /// The page is also opened for the next instances
    void openPage(const QString& id);
    void selectDefaultPage();
    void updateTabs();
    void fillMoreMenu();
    void updateLaunchButton();
    /// Number of files or folders of the page, 0 if it is not counted
    int countOf(const QString& id) const;
    QWidget* createBanner();
    QWidget* createNavigation();

    Actions m_actions;
    QPointer<MinecraftInstance> m_instance;
    QList<Entry> m_entries;
    QString m_current;
    /// Chosen by the user, an instance may not have it
    QString m_wanted = QStringLiteral("mods");

    QStackedLayout* m_root;
    QToolButton* m_icon;
    QLabel* m_name;
    QLabel* m_played;
    QToolButton* m_folder;
    QToolButton* m_launch;
    VersionBar* m_versions;
    QToolButton* m_more;
    QMenu* m_moreMenu;
    QStackedWidget* m_pages;
    QLabel* m_emptyText;
    QToolButton* m_emptyButton;
};
