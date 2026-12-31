// SPDX-License-Identifier: GPL-3.0-only
#include "InstanceSidebar.h"

#include <QAction>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>

#include "SkinFrame.h"

InstanceSidebar::InstanceSidebar(QWidget* list, QAction* create, QAction* accounts, QMenu* launcherMenu, QWidget* parent)
    : QWidget(parent)
    , m_search(new QLineEdit(this))
    , m_create(new QToolButton(this))
    , m_account(new QToolButton(this))
    , m_menu(new QToolButton(this))
{
    setObjectName("instanceSidebar");
    setAttribute(Qt::WA_StyledBackground);
    setMinimumWidth(MinWidth);
    setMaximumWidth(MaxWidth);

    m_search->setObjectName("instanceSearch");
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, &InstanceSidebar::searchChanged);

    m_create->setIcon(QIcon::fromTheme("new"));
    m_create->setIconSize({ 16, 16 });
    m_create->setFixedSize(32, 32);
    connect(m_create, &QToolButton::clicked, create, &QAction::trigger);

    m_account->setObjectName("accountButton");
    m_account->setDefaultAction(accounts);
    m_account->setPopupMode(QToolButton::InstantPopup);
    m_account->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_account->setIconSize({ 20, 20 });
    m_account->setFixedHeight(32);
    // a long name must not limit how narrow the list can be
    m_account->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);

    m_menu->setIcon(QIcon::fromTheme("settings"));
    m_menu->setIconSize({ 16, 16 });
    m_menu->setFixedSize(32, 32);
    m_menu->setPopupMode(QToolButton::InstantPopup);
    m_menu->setMenu(launcherMenu);

    auto* top = new QHBoxLayout;
    top->setContentsMargins(14, 20, 12, 12);
    top->setSpacing(6);
    top->addWidget(m_search, 1);
    top->addWidget(m_create);

    auto* bottom = new QHBoxLayout;
    bottom->setContentsMargins(10, 8, 12, 14);
    bottom->setSpacing(6);
    bottom->addWidget(m_account, 1);
    bottom->addWidget(m_menu);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(top);
    layout->addWidget(list, 1);
    layout->addLayout(bottom);

    retranslate();
}

void InstanceSidebar::clearSearch()
{
    m_search->clear();
}

void InstanceSidebar::retranslate()
{
    m_search->setPlaceholderText(tr("Find instance"));
    m_create->setToolTip(tr("New instance"));
    m_menu->setToolTip(tr("Settings and help"));
}

void InstanceSidebar::paintEvent(QPaintEvent* /*event*/)
{
    SkinFrame::paintBackground(this, "sidebar");
}
