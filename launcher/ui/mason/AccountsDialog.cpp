// SPDX-License-Identifier: GPL-3.0-only
#include "AccountsDialog.h"

#include <QVBoxLayout>

#include "AccountsView.h"

AccountsDialog::AccountsDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Profiles"));
    resize(380, 320);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addWidget(new AccountsView(this));
}
