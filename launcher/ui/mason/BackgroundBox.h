// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QGroupBox>

class QLabel;
class QPushButton;
class QSlider;

/// Settings of the picture behind the window.
class BackgroundBox : public QGroupBox {
    Q_OBJECT

   public:
    explicit BackgroundBox(QWidget* parent = nullptr);

    /// The theme or the picture has changed
    void refresh();

   signals:
    void changed();

   private:
    void choose();
    void setPicture(const QString& file);
    void applyDensity();

    QLabel* m_name;
    QPushButton* m_remove;
    QWidget* m_densityRow;
    QLabel* m_densityLabel;
    QSlider* m_density;
};
