// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QIcon>
#include <QVBoxLayout>
#include <QWidget>

#include "AccountsView.h"
#include "ui/pages/BasePage.h"

/// The list of profiles in the settings
class AccountsPage : public QWidget, public BasePage {
    Q_OBJECT

   public:
    explicit AccountsPage(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* view = new AccountsView(this);
        view->showHeader();
        auto* layout = new QVBoxLayout(this);
        layout->addWidget(view);
    }

    QString displayName() const override { return tr("Profiles"); }
    QIcon icon() const override { return QIcon::fromTheme("accounts", QIcon::fromTheme("noaccount")); }
    QString id() const override { return "accounts"; }
};
