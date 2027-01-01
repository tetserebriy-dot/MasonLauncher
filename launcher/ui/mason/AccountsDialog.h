// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDialog>

/// Small window with profiles.
class AccountsDialog : public QDialog {
    Q_OBJECT

   public:
    explicit AccountsDialog(QWidget* parent = nullptr);
};
