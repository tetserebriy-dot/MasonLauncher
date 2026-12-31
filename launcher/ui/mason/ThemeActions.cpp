// SPDX-License-Identifier: GPL-3.0-only
#include "ThemeActions.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "ThemeFiles.h"
#include "settings/SettingsObject.h"
#include "ui/themes/ThemeManager.h"

ThemeActions::ThemeActions(QWidget* parent)
    : QWidget(parent)
    , m_sounds(new QCheckBox)
    , m_problems(new QLabel)
    , m_backgroundName(new QLabel)
    , m_removeBackground(new QPushButton)
    , m_density(new QSlider(Qt::Horizontal))
{
    auto* install = new QPushButton(tr("Install from file..."));
    connect(install, &QPushButton::clicked, this, &ThemeActions::installTheme);
    auto* create = new QPushButton(tr("Make my own..."));
    connect(create, &QPushButton::clicked, this, &ThemeActions::createTheme);

    m_sounds->setText(tr("Sounds of the theme"));
    m_sounds->setChecked(APPLICATION->settings()->get("ThemeSounds").toBool());
    connect(m_sounds, &QCheckBox::toggled, this, [](bool on) { APPLICATION->settings()->set("ThemeSounds", on); });

    auto* frame = new QCheckBox(tr("Window frame of the theme"));
    frame->setToolTip(tr("Takes effect after a restart"));
    frame->setChecked(APPLICATION->settings()->get("ThemedWindowFrame").toBool());
    connect(frame, &QCheckBox::toggled, this, [frame](bool on) {
        APPLICATION->settings()->set("ThemedWindowFrame", on);
        frame->setText(tr("Window frame of the theme") + " (" + tr("after a restart") + ")");
    });

    m_problems->setProperty("role", "notice");
    m_problems->setWordWrap(true);
    m_problems->setTextFormat(Qt::PlainText);

    auto* row = new QHBoxLayout;
    row->addWidget(install);
    row->addWidget(create);
    row->addSpacing(8);
    row->addWidget(m_sounds);
    row->addWidget(frame);
#ifndef Q_OS_WIN
    frame->hide();  // other systems resize windows only by their own frame
#endif
    row->addStretch(1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(row);
    layout->addLayout(createBackgroundRow());
    layout->addWidget(m_problems);
    showProblems();
}

QLayout* ThemeActions::createBackgroundRow()
{
    auto* choose = new QPushButton(tr("Background picture..."));
    connect(choose, &QPushButton::clicked, this, &ThemeActions::chooseBackground);
    m_removeBackground->setText(tr("Remove"));
    connect(m_removeBackground, &QPushButton::clicked, this, [this] { setBackground({}); });

    m_backgroundName->setTextFormat(Qt::PlainText);
    m_backgroundName->setProperty("role", "hint");
    // a long name must not widen the window
    m_backgroundName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_density->setRange(20, 95);
    m_density->setFixedWidth(140);
    m_density->setValue(APPLICATION->settings()->get("BackgroundDensity").toInt());
    const auto applyDensity = [this] {
        if (!m_density->isSliderDown()) {
            APPLICATION->settings()->set("BackgroundDensity", m_density->value());
            APPLICATION->themeManager()->applyCurrentlySelectedTheme();
        }
    };
    // applying is slow, so only when the slider is released
    connect(m_density, &QSlider::valueChanged, this, applyDensity);
    connect(m_density, &QSlider::sliderReleased, this, applyDensity);

    auto* row = new QHBoxLayout;
    row->addWidget(choose);
    row->addWidget(m_removeBackground);
    row->addWidget(m_backgroundName, 1);
    row->addWidget(new QLabel(tr("Menu density:")));
    row->addWidget(m_density);
    return row;
}

void ThemeActions::chooseBackground()
{
    const QString file =
        QFileDialog::getOpenFileName(this, tr("Background picture"), APPLICATION->settings()->get("BackgroundImage").toString(),
                                     tr("Pictures (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (!file.isEmpty()) {
        setBackground(file);
    }
}

void ThemeActions::setBackground(const QString& file)
{
    APPLICATION->settings()->set("BackgroundImage", file);
    APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    showProblems();
}

void ThemeActions::showProblems()
{
    const QString background = APPLICATION->settings()->get("BackgroundImage").toString();
    m_backgroundName->setText(QFileInfo(background).fileName());
    m_backgroundName->setToolTip(background);
    m_removeBackground->setVisible(!background.isEmpty());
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
