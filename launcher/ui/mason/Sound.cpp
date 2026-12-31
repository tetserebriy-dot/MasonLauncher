// SPDX-License-Identifier: GPL-3.0-only
#include "Sound.h"

#include <QDir>
#include <QProcess>

#include "Application.h"
#include "settings/SettingsObject.h"
#include "ui/themes/ThemeManager.h"

#ifdef Q_OS_WIN
#include <windows.h>

#include <mmsystem.h>
#endif

void playThemeSound(const QString& name)
{
    const QString file = APPLICATION->themeManager()->skin().sound(name);
    if (file.isEmpty() || !APPLICATION->settings()->get("ThemeSounds").toBool()) {
        return;
    }
#if defined(Q_OS_WIN)
    PlaySoundW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(file).utf16()), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
#elif defined(Q_OS_MACOS)
    QProcess::startDetached("afplay", { file });
#else
    QProcess::startDetached("paplay", { file });
#endif
}
