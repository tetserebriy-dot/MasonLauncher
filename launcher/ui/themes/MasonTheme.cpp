// SPDX-License-Identifier: GPL-3.0-only
#include "MasonTheme.h"

#include <QFile>

QPalette MasonTheme::colorScheme()
{
    const QColor window(0x1b, 0x1d, 0x1f);
    const QColor text(0xe6, 0xe9, 0xea);
    const QColor accent(0x8f, 0xce, 0x5a);

    QPalette palette;
    palette.setColor(QPalette::Window, window);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, window);
    palette.setColor(QPalette::AlternateBase, QColor(0x20, 0x23, 0x25));
    palette.setColor(QPalette::ToolTipBase, QColor(0x29, 0x2d, 0x30));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::PlaceholderText, QColor(0x9b, 0xa3, 0xa8));
    palette.setColor(QPalette::Button, QColor(0x29, 0x2d, 0x30));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::BrightText, QColor(0xff, 0xa0, 0x8c));
    palette.setColor(QPalette::Link, QColor(0xa5, 0xdc, 0x72));
    palette.setColor(QPalette::Highlight, accent);
    palette.setColor(QPalette::HighlightedText, QColor(0x12, 0x20, 0x0a));
    return fadeInactive(palette, fadeAmount(), fadeColor());
}

QString MasonTheme::appStyleSheet()
{
    // the theme is applied before main() gets to register the resources
    Q_INIT_RESOURCE(mason);
    QFile file(":/mason/theme.qss");
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Mason theme style is missing:" << file.errorString();
        return {};
    }
    return QString::fromUtf8(file.readAll());
}
