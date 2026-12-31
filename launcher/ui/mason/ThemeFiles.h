// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDir>
#include <QString>
#include <memory>

#include "Result.h"

class QTemporaryDir;

/// A theme that is unpacked to a temporary folder and checked, but not installed yet.
struct UnpackedTheme {
    std::shared_ptr<QTemporaryDir> storage;
    QString folder;
    QString id;    ///< name of the folder in "themes"
    QString name;  ///< name to show

    static Result<UnpackedTheme> fromArchive(const QString& archive);
    /// Replaces the theme with the same id
    Result<> install(const QDir& themes) const;
};

/// Copy the sample theme to a new folder. Returns its id.
Result<QString> createSampleTheme(const QDir& themes, const QString& name);
