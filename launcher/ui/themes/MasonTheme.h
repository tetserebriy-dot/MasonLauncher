// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "FusionTheme.h"

/// Default flat dark theme.
class MasonTheme : public FusionTheme {
   public:
    ~MasonTheme() override = default;

    QString id() override { return "mason"; }
    QString name() override { return "Mason"; }
    QString tooltip() override { return {}; }
    bool hasStyleSheet() override { return true; }
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override { return 0.5; }
    QColor fadeColor() override { return { 0x1b, 0x1d, 0x1f }; }
};
