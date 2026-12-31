// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "HintOverrideProxyStyle.h"

#include <QPainter>

HintOverrideProxyStyle::HintOverrideProxyStyle(QStyle* style) : QProxyStyle(style)
{
    setObjectName(baseStyle()->objectName());
}

int HintOverrideProxyStyle::styleHint(QStyle::StyleHint hint,
                                      const QStyleOption* option,
                                      const QWidget* widget,
                                      QStyleHintReturn* returnData) const
{
    // Prevent instances from being activated on single click
    if (hint == QStyle::SH_ItemView_ActivateItemOnSingleClick)
        return 0;

    // Make clicks on sliders directly set absolute position
    if (hint == QStyle::SH_Slider_AbsoluteSetButtons)
        return Qt::LeftButton | Qt::MiddleButton;
    if (hint == QStyle::SH_Slider_PageSetButtons)
        return Qt::RightButton;

    // Disable popups, they ignore QComboBox#maxVisibleItems
    if (hint == QStyle::SH_ComboBox_Popup)
        return 0;

    return QProxyStyle::styleHint(hint, option, widget, returnData);
}

void HintOverrideProxyStyle::drawItemText(QPainter* painter,
                                          const QRect& rect,
                                          int flags,
                                          const QPalette& palette,
                                          bool enabled,
                                          const QString& text,
                                          QPalette::ColorRole textRole) const
{
    if (enabled && textRole == QPalette::ButtonText && m_textShadow.alpha() > 0) {
        // one point of the pixel font
        const int offset = painter->fontInfo().pixelSize() >= 16 ? 2 : 1;
        painter->save();
        painter->setPen(m_textShadow);
        QProxyStyle::drawItemText(painter, rect.translated(offset, offset), flags, palette, enabled, text, QPalette::NoRole);
        painter->restore();
    }
    QProxyStyle::drawItemText(painter, rect, flags, palette, enabled, text, textRole);
}
