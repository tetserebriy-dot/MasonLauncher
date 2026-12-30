// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QPointer>
#include <QWidget>
#include <optional>

#include "tasks/Task.h"

class MinecraftInstance;
class PackProfile;
class QComboBox;
class QLabel;

/// Minecraft version and mod loader selectors of the main window.
class VersionBar : public QWidget {
    Q_OBJECT

   public:
    explicit VersionBar(QWidget* parent = nullptr);

    void setInstance(MinecraftInstance* instance);
    /// Re-read the state of the instance: versions, loader, whether the game is running.
    void refresh();
    void retranslate();

   signals:
    /// The version or the loader was changed from here.
    void changed();

   private:
    /// Everything that can be changed from here, to be able to go back.
    struct State {
        QString minecraft;
        QString loaderUid;
        QString loaderVersion;
        bool latest = false;
        QString latestType;
    };

    State currentState() const;
    PackProfile* profile() const;

    void loadVersions();
    void fillVersions();
    void fillLoaders();
    void updateNotice();

    void versionPicked(int index);
    void loaderPicked(int index);
    void revert();

    void setMinecraftVersion(const QString& version);
    /// Installs the best version of the loader for the current Minecraft version. Empty uid removes the loader.
    bool installLoader(const QString& uid);
    /// Keeps the loader usable after Minecraft was changed.
    bool matchLoader();
    void removeLoaders(const QString& exceptUid = {});
    /// Save the changes and download what they need. The selectors are locked until it is done.
    void applyChanges();
    void finishChange(const State& before);
    bool hasMods() const;

    QPointer<MinecraftInstance> m_instance;
    std::optional<State> m_previous;
    Task::Ptr m_loadTask;
    bool m_busy = false;

    QLabel* m_versionLabel;
    QLabel* m_loaderLabel;
    QComboBox* m_version;
    QComboBox* m_loader;
    QLabel* m_notice;
};
