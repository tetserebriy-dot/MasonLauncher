// SPDX-License-Identifier: GPL-3.0-only
#include "BackgroundBox.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>

#include "Application.h"
#include "settings/SettingsObject.h"
#include "ui/themes/ThemeManager.h"

BackgroundBox::BackgroundBox(QWidget* parent)
    : QGroupBox(parent)
    , m_name(new QLabel(this))
    , m_remove(new QPushButton(tr("Remove"), this))
    , m_densityRow(new QWidget(this))
    , m_densityLabel(new QLabel(tr("Menu over the picture:"), this))
    , m_density(new QSlider(Qt::Horizontal))
{
    setTitle(tr("Background of the window"));

    auto* choose = new QPushButton(tr("Choose a picture..."), this);
    for (auto* button : { choose, m_remove }) {
        button->setAutoDefault(false);
    }
    connect(choose, &QPushButton::clicked, this, &BackgroundBox::choose);
    connect(m_remove, &QPushButton::clicked, this, [this] { setPicture({}); });

    m_name->setTextFormat(Qt::PlainText);
    m_name->setProperty("role", "hint");
    // a long name must not widen the window
    m_name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_density->setRange(20, 95);
    m_density->setValue(APPLICATION->settings()->get("BackgroundDensity").toInt());
    // applying is slow, so only when the slider is released
    connect(m_density, &QSlider::valueChanged, this, &BackgroundBox::applyDensity);
    connect(m_density, &QSlider::sliderReleased, this, &BackgroundBox::applyDensity);

    auto* density = new QHBoxLayout(m_densityRow);
    density->setContentsMargins(0, 0, 0, 0);
    density->setSpacing(10);
    density->addWidget(new QLabel(tr("transparent")));
    density->addWidget(m_density, 1);
    density->addWidget(new QLabel(tr("solid")));

    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);
    grid->setVerticalSpacing(10);
    grid->setHorizontalSpacing(10);
    grid->addWidget(new QLabel(tr("Picture:")), 0, 0);
    grid->addWidget(m_name, 0, 1);
    // the place of a hidden button must stay empty, without spacing of the grid
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(choose);
    buttons->addWidget(m_remove);
    grid->addLayout(buttons, 0, 2);
    grid->addWidget(m_densityLabel, 1, 0);
    grid->addWidget(m_densityRow, 1, 1, 1, 2);
    refresh();
}

void BackgroundBox::refresh()
{
    const QString file = APPLICATION->settings()->get("BackgroundImage").toString();
    m_name->setText(file.isEmpty() ? tr("not chosen") : QFileInfo(file).fileName());
    m_name->setToolTip(file);
    m_remove->setVisible(!file.isEmpty());
    // a theme can have its own picture too
    const bool shown = !APPLICATION->themeManager()->skin().background().isNull();
    m_densityLabel->setVisible(shown);
    m_densityRow->setVisible(shown);
}

void BackgroundBox::choose()
{
    const QString file =
        QFileDialog::getOpenFileName(this, tr("Background of the window"), APPLICATION->settings()->get("BackgroundImage").toString(),
                                     tr("Pictures (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (!file.isEmpty()) {
        setPicture(file);
    }
}

void BackgroundBox::setPicture(const QString& file)
{
    APPLICATION->settings()->set("BackgroundImage", file);
    APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    refresh();
    emit changed();
}

void BackgroundBox::applyDensity()
{
    if (!m_density->isSliderDown()) {
        APPLICATION->settings()->set("BackgroundDensity", m_density->value());
        APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    }
}
