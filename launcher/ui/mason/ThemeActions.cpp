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

ThemeActions::ThemeActions(QWidget* parent) : QWidget(parent), m_sounds(new QCheckBox), m_problems(new QLabel)
{
    auto* install = new QPushButton(tr("Install from file..."));
    connect(install, &QPushButton::clicked, this, &ThemeActions::installTheme);
    auto* create = new QPushButton(tr("Make my own..."));
    connect(create, &QPushButton::clicked, this, &ThemeActions::createTheme);

    m_sounds->setText(tr("Sounds of the theme"));
    m_sounds->setChecked(APPLICATION->settings()->get("ThemeSounds").toBool());
    connect(m_sounds, &QCheckBox::toggled, this, [](bool on) { APPLICATION->settings()->set("ThemeSounds", on); });

    m_problems->setProperty("role", "notice");
    m_problems->setWordWrap(true);
    m_problems->setTextFormat(Qt::PlainText);

    auto* row = new QHBoxLayout;
    row->addWidget(install);
    row->addWidget(create);
    row->addSpacing(8);
    row->addWidget(m_sounds);
    row->addStretch(1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(row);
    layout->addWidget(m_problems);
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
