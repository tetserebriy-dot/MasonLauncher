// SPDX-License-Identifier: GPL-3.0-only
#include "WorldBackup.h"

#include <QDateTime>
#include <QDir>
#include <QRegularExpression>

#include "Application.h"
#include "FileSystem.h"
#include "MMCZip.h"
#include "archive/ExportToZipTask.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/World.h"
#include "settings/SettingsObject.h"

namespace {
/// Automatic copies of one world that are kept
constexpr int c_keep = 5;

QString simplified(QString version)
{
    static const QRegularExpression s_junk("[^a-z0-9.]");
    return version.toLower().replace("pre-release", "pre").replace("release candidate", "rc").remove(s_junk);
}
}  // namespace

WorldBackupTask::WorldBackupTask(MinecraftInstance* instance) : m_instance(instance), m_onlyOutdated(true) {}

WorldBackupTask::WorldBackupTask(MinecraftInstance* instance, const QStringList& folders)
    : m_instance(instance), m_onlyOutdated(false), m_folders(folders)
{}

QString WorldBackupTask::backupFolder(const MinecraftInstance* instance)
{
    return FS::PathCombine(instance->gameRoot(), "backups");
}

bool WorldBackupTask::isSameVersion(const QString& worldVersion, const QString& gameVersion)
{
    return simplified(worldVersion) == simplified(gameVersion);
}

void WorldBackupTask::executeTask()
{
    if (m_onlyOutdated && APPLICATION->settings()->get("BackupWorlds").toBool()) {
        const QString version = m_instance->getPackProfile()->getComponentVersion("net.minecraft");
        const auto folders = QDir(m_instance->worldDir()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& folder : folders) {
            World world(folder);
            world.loadMetadata();
            if (world.isValid() && !isSameVersion(world.gameVersion(), version)) {
                m_folders << folder.absoluteFilePath();
            }
        }
    }
    next();
}

void WorldBackupTask::next()
{
    if (m_folders.isEmpty()) {
        emitSucceeded();
        return;
    }
    const QFileInfo folder(m_folders.takeFirst());
    World world(folder);
    world.loadMetadata();
    const QString name = world.name().isEmpty() ? folder.fileName() : world.name();

    const QString target = backupFolder(m_instance);
    QFileInfoList files;
    if (!FS::ensureFolderPathExists(target) ||
        !MMCZip::collectFileListRecursively(folder.absoluteFilePath(), nullptr, &files,
                                            [](const QFileInfo& file) { return file.fileName() == "session.lock"; })) {
        emitFailed(tr("Could not read the world \"%1\" to make its copy.").arg(name));
        return;
    }

    // the folder name is unique, unlike the name of the world
    const QString prefix = folder.fileName() + " (";
    const QString version = world.gameVersion().isEmpty() ? tr("old version") : world.gameVersion();
    const QString archive = FS::PathCombine(
        target, FS::RemoveInvalidFilenameChars(
                    QString("%1%2) %3.zip").arg(prefix, version, QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss"))));
    const QString partial = archive + ".part";

    setStatus(tr("Making a copy of the world \"%1\"").arg(name));
    m_task = makeShared<MMCZip::ExportToZipTask>(partial, folder.absolutePath(), files);
    connect(m_task.get(), &Task::progress, this, &Task::setProgress);
    connect(m_task.get(), &Task::aborted, this, &WorldBackupTask::emitAborted);
    connect(m_task.get(), &Task::failed, this, [this, name](const QString& reason) {
        emitFailed(
            tr("Could not make a copy of the world \"%1\": %2\nThe world was not changed. Copies can be turned off on the worlds page.")
                .arg(name, reason));
    });
    connect(m_task.get(), &Task::succeeded, this, [this, partial, archive, prefix] { finishArchive(partial, archive, prefix); });
    m_task->start();
}

void WorldBackupTask::finishArchive(const QString& partial, const QString& archive, const QString& prefix)
{
    if (!QFile::rename(partial, archive)) {
        FS::deletePath(partial);
        emitFailed(tr("Could not save %1").arg(archive));
        return;
    }
    if (m_onlyOutdated) {
        // name of our own file: "folder (version) date.zip"
        const QRegularExpression own("^" + QRegularExpression::escape(prefix) +
                                     "[^)]*\\) \\d{4}-\\d\\d-\\d\\d \\d\\d-\\d\\d-\\d\\d\\.zip$");
        int kept = 0;
        const auto archives = QDir(backupFolder(m_instance)).entryInfoList({ "*.zip" }, QDir::Files, QDir::Time);
        for (const auto& file : archives) {
            if (own.match(file.fileName()).hasMatch() && ++kept > c_keep) {
                FS::deletePath(file.absoluteFilePath());
            }
        }
    }
    // the finished task is still on the stack
    QMetaObject::invokeMethod(this, &WorldBackupTask::next, Qt::QueuedConnection);
}

bool WorldBackupTask::canAbort() const
{
    return m_task && m_task->canAbort();
}

bool WorldBackupTask::abort()
{
    return m_task && m_task->abort();
}
