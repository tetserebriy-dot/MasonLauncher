// SPDX-License-Identifier: GPL-3.0-only
#include "SkinFrame.h"

#include <QEvent>
#include <QPainter>
#include <QVBoxLayout>

#include "Application.h"
#include "ui/themes/ThemeManager.h"

SkinFrame::SkinFrame(QWidget* content, QWidget* parent) : QWidget(parent)
{
    setObjectName("skinFrame");
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(0);
    layout->addWidget(content);
    updateMargins();
}

void SkinFrame::paintBackground(QWidget* widget, const QString& picture)
{
    const auto background = APPLICATION->themeManager()->skin().picture(picture);
    if (!background.isNull()) {
        QPainter painter(widget);
        background.paint(painter, widget->rect());
    }
}

void SkinFrame::paintEvent(QPaintEvent* /*event*/)
{
    const auto& skin = APPLICATION->themeManager()->skin();
    const auto top = skin.picture("top");
    const auto frame = skin.picture("frame");
    const auto badge = skin.picture("badge");

    QPainter painter(this);
    paintWindowBackground(painter);
    const int header = top.pixmap.height();
    frame.paint(painter, rect().adjusted(0, header, 0, 0), false);
    top.paint(painter, QRect(0, 0, width(), header));
    if (!badge.isNull()) {
        // x is counted from the middle of the window, y from its top
        painter.drawPixmap(QPoint((width() - badge.pixmap.width()) / 2, 0) + badge.offset, badge.pixmap);
    }
}

void SkinFrame::paintWindowBackground(QPainter& painter)
{
    const auto& picture = APPLICATION->themeManager()->skin().background();
    if (picture.isNull()) {
        m_scaled = {};
        return;
    }
    const QSize needed = size() * devicePixelRatio();
    if (m_scaled.size() != needed || m_scaledFrom != picture.cacheKey()) {
        // fill the window and cut what is outside
        const QPixmap whole = picture.scaled(needed, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        m_scaled = whole.copy(QRect(QPoint((whole.width() - needed.width()) / 2, (whole.height() - needed.height()) / 2), needed));
        m_scaledFrom = picture.cacheKey();
    }
    painter.drawPixmap(rect(), m_scaled);
}

void SkinFrame::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::StyleChange) {
        updateMargins();
        update();
    }
}

void SkinFrame::updateMargins()
{
    const auto& skin = APPLICATION->themeManager()->skin();
    layout()->setContentsMargins(skin.picture("frame").inset + QMargins(0, skin.picture("top").pixmap.height(), 0, 0));
}

void SkinBackground::paintEvent(QPaintEvent* event)
{
    QFrame::paintEvent(event);
    SkinFrame::paintBackground(this, m_picture);
}
