// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;

/// Row under the list of themes: install from a file, make an own theme, sounds and mistakes of the current theme.
class ThemeActions : public QWidget {
    Q_OBJECT

   public:
    explicit ThemeActions(QWidget* parent = nullptr);

    void showProblems();

   signals:
    void themeAdded(const QString& id);

   private:
    void installTheme();
    void createTheme();

    QCheckBox* m_sounds;
    QLabel* m_problems;
};
