// SPDX-License-Identifier: GPL-3.0-only
#include "ThemeActions.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "ThemeFiles.h"
#include "settings/SettingsObject.h"
#include "ui/themes/ThemeManager.h"

ThemeActions::ThemeActions(QWidget* parent) : QWidget(parent), m_problems(new QLabel)
{
    auto* buttons = new QHBoxLayout;
    const auto addButton = [this, buttons](const QString& text, auto slot) {
        auto* button = new QPushButton(text, this);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, slot);
        buttons->addWidget(button);
        return button;
    };
    addButton(tr("Install from file..."), &ThemeActions::installTheme);
    addButton(tr("Make my own..."), &ThemeActions::createTheme);
    addButton(tr("Folder of themes"), [] { DesktopServices::openPath(APPLICATION->themeManager()->getApplicationThemesFolder().path()); });
    addButton(tr("Read again"), &ThemeActions::reloadRequested)->setObjectName("reloadThemesButton");
    buttons->addStretch(1);

    auto* sounds = new QCheckBox(tr("Play sounds of the theme"));
    sounds->setChecked(APPLICATION->settings()->get("ThemeSounds").toBool());
    connect(sounds, &QCheckBox::toggled, this, [](bool on) { APPLICATION->settings()->set("ThemeSounds", on); });

    auto* frame = new QCheckBox(tr("Window frame in the style of the theme (after a restart)"));
    frame->setChecked(APPLICATION->settings()->get("ThemedWindowFrame").toBool());
    connect(frame, &QCheckBox::toggled, this, [](bool on) { APPLICATION->settings()->set("ThemedWindowFrame", on); });

    m_problems->setProperty("role", "notice");
    m_problems->setWordWrap(true);
    m_problems->setTextFormat(Qt::PlainText);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    layout->addWidget(m_problems);
    layout->addLayout(buttons);
    layout->addWidget(sounds);
    layout->addWidget(frame);
#ifndef Q_OS_WIN
    frame->hide();  // other systems resize windows only by their own frame
#endif
    showProblems();
}

void ThemeActions::showProblems()
{
    const auto problems = APPLICATION->themeManager()->skin().problems();
    m_problems->setText(problems.join('\n'));
    m_problems->setVisible(!problems.isEmpty());
}

void ThemeActions::installTheme()
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Theme file"), {}, tr("Theme (*.zip)"));
    if (file.isEmpty()) {
        return;
    }
    const auto theme = UnpackedTheme::fromArchive(file);
    if (!theme) {
        QMessageBox::warning(this, tr("Theme is not installed"), theme.error());
        return;
    }

    const QDir themes = APPLICATION->themeManager()->getApplicationThemesFolder();
    if (themes.exists(theme->id) &&
        QMessageBox::question(this, tr("Theme already exists"),
                              tr("Theme \"%1\" is already installed. Replace it? Changes in its folder will be lost.").arg(theme->id)) !=
            QMessageBox::Yes) {
        return;
    }
    if (const auto result = theme->install(themes); !result) {
        QMessageBox::warning(this, tr("Theme is not installed"), result.error());
        return;
    }
    emit themeAdded(theme->id);
}

void ThemeActions::createTheme()
{
    bool accepted = false;
    const QString name =
        QInputDialog::getText(this, tr("My own theme"), tr("Theme name:"), QLineEdit::Normal, tr("My theme"), &accepted).trimmed();
    if (!accepted || name.isEmpty()) {
        return;
    }
    const QDir themes = APPLICATION->themeManager()->getApplicationThemesFolder();
    const auto id = createSampleTheme(themes, name);
    if (!id) {
        QMessageBox::warning(this, tr("Theme is not created"), id.error());
        return;
    }
    emit themeAdded(*id);
    DesktopServices::openPath(themes.absoluteFilePath(*id));
}
