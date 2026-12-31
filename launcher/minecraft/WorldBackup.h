// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QFileInfoList>
#include <QString>

#include "tasks/Task.h"

class MinecraftInstance;

/// Archives worlds to "backups" in the game folder, one by one. The archives can be added back on the worlds page.
class WorldBackupTask : public Task {
    Q_OBJECT

   public:
    /// Worlds that were last opened in another version of the game. They are looked up when the task is started.
    explicit WorldBackupTask(MinecraftInstance* instance);
    /// These worlds, whatever version they are from
    WorldBackupTask(MinecraftInstance* instance, const QStringList& folders);

    static QString backupFolder(const MinecraftInstance* instance);
    /// World files name the same version differently: "1.21 Pre-Release 1" and "1.21-pre1"
    static bool isSameVersion(const QString& worldVersion, const QString& gameVersion);

    bool canAbort() const override;
    bool abort() override;

   protected:
    void executeTask() override;

   private:
    void next();
    void finishArchive(const QString& partial, const QString& archive, const QString& prefix);

    MinecraftInstance* m_instance;
    bool m_onlyOutdated;
    QStringList m_folders;
    Task::Ptr m_task;
};
