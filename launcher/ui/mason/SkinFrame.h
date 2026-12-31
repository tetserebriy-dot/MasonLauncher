// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QFrame>
#include <QPixmap>
#include <QWidget>

/// Widget with a picture of the theme behind the content
class SkinBackground : public QFrame {
    Q_OBJECT

   public:
    explicit SkinBackground(const QString& picture, QWidget* parent = nullptr) : QFrame(parent), m_picture(picture) {}

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QString m_picture;
};

/// Draws the header, the frame and the badge of the theme around the main window content.
class SkinFrame : public QWidget {
    Q_OBJECT

   public:
    explicit SkinFrame(QWidget* content, QWidget* parent = nullptr);

    /// Fill the widget with a picture of the theme, if it has one
    static void paintBackground(QWidget* widget, const QString& picture);

   protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    void updateMargins();
    void paintWindowBackground(QPainter& painter);

    /// Picture behind the window, scaled to its size
    QPixmap m_scaled;
    qint64 m_scaledFrom = 0;
};
