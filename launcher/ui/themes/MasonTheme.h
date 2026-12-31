// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "FusionTheme.h"
#include "ui/mason/ThemeSkin.h"

class QFileInfo;

/// Default flat dark theme and themes that change its colors, pictures and sounds.
class MasonTheme : public FusionTheme {
   public:
    MasonTheme() = default;
    /// Theme from a folder, its theme.json has "base": "mason"
    explicit MasonTheme(const QFileInfo& themeJson);
    ~MasonTheme() override = default;

    /// Whether this theme.json is made for the Mason look
    static bool accepts(const QFileInfo& themeJson);

    QString id() override { return m_id; }
    QString name() override { return m_name; }
    QString tooltip() override { return m_tooltip; }
    bool hasStyleSheet() override { return true; }
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override { return 0.5; }
    QColor fadeColor() override { return m_skin.color("window"); }
    QStringList searchPaths() override;
    ThemeSkin skin() override { return m_skin; }
    void setPlayFontFamily(const QString& family) override { m_playFontFamily = family; }

   private:
    QString m_id = "mason";
    QString m_name = "Mason";
    QString m_tooltip;
    QString m_folder;
    QStringList m_resources;
    QString m_playFontFamily;
    QString m_extraStyle;
    ThemeSkin m_skin;
};
