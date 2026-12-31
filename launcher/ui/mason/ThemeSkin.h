// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QColor>
#include <QHash>
#include <QMargins>
#include <QPixmap>
#include <QString>
#include <QStringList>

class QJsonObject;
class QPainter;

/// A picture that is cut into nine parts: corners keep their size, sides and the middle fill the rest.
struct SkinPicture {
    QString file;
    QPixmap pixmap;  ///< already scaled
    QMargins edges;  ///< already scaled
    QMargins inset;  ///< already scaled, how far the content is from the border of the window
    QMargins sourceEdges;
    qreal scale = 1;
    bool tile = true;
    bool smooth = false;
    QPoint offset;

    bool isNull() const { return pixmap.isNull(); }
    void paint(QPainter& painter, const QRect& target, bool withMiddle = true) const;
};

/// Everything a theme can change in the Mason look. Values that are not in the theme stay default.
class ThemeSkin {
   public:
    ThemeSkin();

    /// Read "colors", "images" and "sounds" of theme.json. Mistakes are collected in problems().
    static ThemeSkin fromJson(const QJsonObject& root, const QString& themeFolder);

    QColor color(const QString& name) const { return m_colors.value(name); }
    /// Null picture if the theme does not have it
    SkinPicture picture(const QString& name) const { return m_pictures.value(name); }
    /// Absolute path or an empty string
    QString sound(const QString& name) const { return m_sounds.value(name); }
    void addProblem(const QString& problem) { m_problems << problem; }
    /// Font of the theme or nothing. The file has to be registered in the font database.
    struct Font {
        QString path;
        int size = 0;
        bool smooth = false;
    };
    /// Rounding of the selected instance
    int cardRadius() const { return m_cardRadius; }
    const Font& font() const { return m_font; }
    const QStringList& problems() const { return m_problems; }

    /// Replace @name with colors and add rules for pictures of buttons
    QString styleSheet(QString qss) const;

   private:
    void readColors(const QJsonObject& colors);
    void readPictures(const QJsonObject& pictures, const QString& folder);
    void readFont(const QJsonObject& font, const QString& folder);
    void readSounds(const QJsonObject& sounds, const QString& folder);

    QHash<QString, QColor> m_colors;
    QHash<QString, SkinPicture> m_pictures;
    QHash<QString, QString> m_sounds;
    Font m_font;
    int m_cardRadius = 8;
    QStringList m_problems;
};
