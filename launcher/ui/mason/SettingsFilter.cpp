// SPDX-License-Identifier: GPL-3.0-only
#include "SettingsFilter.h"

#include <QStringList>
#include <QTabBar>
#include <QTabWidget>
#include <QWidget>

#include "Application.h"
#include "settings/SettingsObject.h"

namespace {
/// Have no effect in this window or are set in another place of it
const QStringList c_removed = {
    // launcher
    "preferMenuBarCheckBox",
    "editInstanceOnDoubleClick",
    // appearance
    "catPackLabel",
    "catPackComboBox",
    "catPackFolder",
    "snowCheckBox",
    "enableCatCheckBox",
    "catSettingsBox",
    "catPreview",
    // instance: the version is chosen at the right side of the window
    "latestMCVersionGroupBox",
};

const QStringList c_advanced = {
    // launcher
    "renamingBehaviorLabel",
    "askToRenameDirBtn",
    "alwaysRenameDirBtn",
    "neverRenameDirBtn",
    "discordBox",
    "labelModsDir",
    "modsDirTextBox",
    "modsDirBrowseBtn",
    "labelIconsDir",
    "iconsDirTextBox",
    "iconsDirBrowseBtn",
    "labelSkinsDir",
    "skinsDirTextBox",
    "skinsDirBrowseBtn",
    "labelJavaDir",
    "javaDirTextBox",
    "javaDirBrowseBtn",
    "labelTemplateDir",
    "templateDirTextBox",
    "templateDirBrowseBtn",
    "additionalInstDirsGroupBox",
    "downloadsDirWatchRecursiveCheckBox",
    "downloadsDirMoveCheckBox",
    "metadataEnableBtn",
    "showModIncompatCheckBox",
    "modpackUpdatePromptBtn",
    "modpackCacheBtn",
    "instanceBox",
    "groupBox_2",
    "tasksBox",
    // appearance
    "settingsBox",
    "previewBox",
    "reloadThemesButton",
    // the game
    "copyIngameScreenshotsCheck",
    "globalDataPacksGroupBox",
    "gameTimeGroupBox",
    "loaderGroup",
    "authGroupBox",
    "discordGroupBox",
    // Java
    "skipWizardCheckBox",
    "skipCompatibilityCheckBox",
    "pinnedJavaGroupBox",
    "labelMinMem",
    "minMemSpinBox",
    "minMemArgLabel",
    "labelPermGen",
    "permGenSpinBox",
    "permGenArgLabel",
    "lowMemWarningCheckBox",
    "javaArgumentsGroupBox",
};

const QStringList c_advancedTabs = { "tweaksPage", "customCommandsPage", "environmentVariablesPage" };
}  // namespace

bool Mason::showsAdvancedSettings()
{
    return APPLICATION->settings()->get("ShowAdvancedSettings").toBool();
}

void Mason::filterSettings(QWidget* page)
{
    constexpr auto mark = "hiddenAsAdvanced";
    const bool advanced = showsAdvancedSettings();
    const auto widgets = page->findChildren<QWidget*>();
    for (auto* widget : widgets) {
        const QString name = widget->objectName();
        if (name.isEmpty()) {
            continue;
        }
        if (c_removed.contains(name)) {
            widget->hide();
        } else if (c_advanced.contains(name)) {
            // pages hide some of these themselves, they must stay hidden
            if (!advanced && !widget->isHidden()) {
                widget->setProperty(mark, true);
                widget->hide();
            } else if (advanced && widget->property(mark).toBool()) {
                widget->setProperty(mark, false);
                widget->show();
            }
        }
    }
    if (auto* tabs = page->findChild<QTabWidget*>("settingsTabs")) {
        for (const QString& name : c_advancedTabs) {
            if (const int index = tabs->indexOf(page->findChild<QWidget*>(name)); index >= 0) {
                tabs->setTabVisible(index, advanced);
            }
        }
        int visible = 0;
        for (int index = 0; index < tabs->count(); index++) {
            visible += tabs->isTabVisible(index) ? 1 : 0;
        }
        tabs->tabBar()->setVisible(visible > 1);
    }
}
