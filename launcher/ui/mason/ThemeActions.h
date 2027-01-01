// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QWidget>

class QLabel;

/// What can be done with themes: install from a file, make an own one, sounds, the frame and mistakes of the current theme.
class ThemeActions : public QWidget {
    Q_OBJECT

   public:
    explicit ThemeActions(QWidget* parent = nullptr);

    void showProblems();

   signals:
    void themeAdded(const QString& id);
    void reloadRequested();

   private:
    void installTheme();
    void createTheme();

    QLabel* m_problems;
};
