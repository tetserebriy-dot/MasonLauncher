// SPDX-License-Identifier: GPL-3.0-only
#include "ThemeFiles.h"

#include <QCoreApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>

#include "FileSystem.h"
#include "Json.h"
#include "MMCZip.h"

namespace {
QString text(const char* source)
{
    return QCoreApplication::translate("ThemeFiles", source);
}
}  // namespace

Result<UnpackedTheme> UnpackedTheme::fromArchive(const QString& archive)
{
    UnpackedTheme theme;
    theme.storage = std::make_shared<QTemporaryDir>();
    if (!theme.storage->isValid()) {
        return std::unexpected{ theme.storage->errorString() };
    }
    TRY(MMCZip::extractDir(archive, theme.storage->path()))

    // the theme is either in the root of the archive or in its only folder
    theme.folder = theme.storage->path();
    theme.id = QFileInfo(archive).completeBaseName();
    if (!QFileInfo::exists(theme.folder + "/theme.json")) {
        QStringList found;
        const auto folders = QDir(theme.folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& folder : folders) {
            if (QFileInfo::exists(theme.folder + "/" + folder + "/theme.json")) {
                found << folder;
            }
        }
        if (found.size() != 1) {
            return std::unexpected{ text(QT_TRANSLATE_NOOP("ThemeFiles", "There is no theme.json in this archive.")) };
        }
        theme.id = found.first();
        theme.folder += "/" + theme.id;
    }
    theme.id = FS::RemoveInvalidFilenameChars(theme.id).trimmed();
    if (theme.id.isEmpty() || theme.id.startsWith('.')) {
        theme.id = "theme";
    }

    TRY_INTO(const auto root, Json::requireObject(theme.folder + "/theme.json", "theme.json"))
    TRY_INTO(theme.name, Json::requireString(root, "name", "theme.json"))
    return theme;
}

Result<> UnpackedTheme::install(const QDir& themes) const
{
    const QString target = themes.absoluteFilePath(id);
    // copy first, so that a failure does not leave the user without the old version
    const QString fresh = target + ".new";
    FS::deletePath(fresh);
    if (!FS::copy(folder, fresh)()) {
        FS::deletePath(fresh);
        return std::unexpected{ text(QT_TRANSLATE_NOOP("ThemeFiles", "Could not copy files to the themes folder.")) };
    }
    if ((QFileInfo::exists(target) && !FS::deletePath(target)) || !QDir().rename(fresh, target)) {
        FS::deletePath(fresh);
        return std::unexpected{ text(QT_TRANSLATE_NOOP("ThemeFiles", "Could not replace the theme folder. Close programs that use it.")) };
    }
    return {};
}

Result<QString> createSampleTheme(const QDir& themes, const QString& name)
{
    const QString id = FS::DirNameFromString(name, { themes.absolutePath() });
    const QDir target(themes.absoluteFilePath(id));
    const QDir source(":/mason/sample");

    for (QDirIterator it(source.path(), QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
        const QString from = it.next();
        const QString to = target.absoluteFilePath(source.relativeFilePath(from));
        if (!FS::ensureFilePathExists(to)) {
            return std::unexpected{ text(QT_TRANSLATE_NOOP("ThemeFiles", "Could not copy files to the themes folder.")) };
        }
        TRY_INTO(QByteArray data, FS::read(from))
        if (from.endsWith("/theme.json")) {
            QString escaped = name;
            escaped.replace('\\', "\\\\").replace('"', "\\\"");
            data.replace("THEME_NAME", escaped.toUtf8());
        }
        TRY(FS::write(to, data))
    }
    return id;
}
