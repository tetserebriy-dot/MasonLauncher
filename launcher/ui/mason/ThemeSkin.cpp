// SPDX-License-Identifier: GPL-3.0-only
#include "ThemeSkin.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>

#include <array>
#include <optional>

namespace {
constexpr int c_maxPictureSide = 4096;
constexpr int c_maxHeader = 240;
constexpr int c_maxInset = 120;

const QHash<QString, QColor>& defaultColors()
{
    static const QHash<QString, QColor> colors{
        { "window", "#1b1d1f" },       { "sidebar", "#1f2224" },        { "text", "#e6e9ea" },         { "textMuted", "#9ba3a8" },
        { "textDisabled", "#6b7479" }, { "accent", "#8fce5a" },         { "accentHover", "#9dd86a" },  { "accentPressed", "#7fbb4d" },
        { "accentText", "#12200a" },   { "control", "#292d30" },        { "controlHover", "#343a3f" }, { "field", "#232629" },
        { "border", "#3a4045" },       { "focus", "#5f7f45" },          { "hover", "#212427" },        { "selected", "#30353a" },
        { "scrollBar", "#3d4449" },    { "scrollBarHover", "#596167" }, { "stop", "#ef9a86" },         { "stopHover", "#f5ab99" },
        { "stopText", "#2a0f08" },     { "banner", "#262b2f" },         { "card", "#1f2224" },         { "controlLight", "#3d454a" },
        { "controlDark", "#17191b" },  { "accentLight", "#b4e588" },    { "accentDark", "#55852f" },   { "stopLight", "#f8bfb0" },
        { "stopDark", "#8f4836" },     { "disabled", "#24282b" },       { "disabledText", "#6b7479" }, { "textShadow", QColor(0, 0, 0, 0) },
        { "notice", "#e3c878" },       { "error", "#ffa08c" },          { "link", "#a5dc72" },
    };
    return colors;
}

const QStringList& pictureNames()
{
    static const QStringList names{ "top",    "frame", "badge",     "background",  "sidebar", "panel",
                                    "banner", "play",  "playHover", "playPressed", "stop" };
    return names;
}

QString text(const char* source)
{
    return QCoreApplication::translate("ThemeSkin", source);
}

/// One number for all sides or [left, top, right, bottom]
std::optional<QMargins> readMargins(const QJsonValue& value)
{
    if (value.isUndefined()) {
        return QMargins();
    }
    if (value.isDouble()) {
        const int all = value.toInt(-1);
        return all < 0 ? std::nullopt : std::optional(QMargins(all, all, all, all));
    }
    const auto list = value.toArray();
    if (list.size() != 4) {
        return std::nullopt;
    }
    std::array<int, 4> sides{};
    for (int i = 0; i < 4; i++) {
        sides[i] = list[i].toInt(-1);
        if (sides[i] < 0) {
            return std::nullopt;
        }
    }
    return QMargins(sides[0], sides[1], sides[2], sides[3]);
}

QString findFile(const QStringList& folders, const QString& name)
{
    for (const auto& folder : folders) {
        if (QFileInfo(folder + "/" + name).isFile()) {
            return folder + "/" + name;
        }
    }
    return folders.value(0) + "/" + name;
}

QMargins scaled(const QMargins& margins, qreal scale)
{
    return { qRound(margins.left() * scale), qRound(margins.top() * scale), qRound(margins.right() * scale),
             qRound(margins.bottom() * scale) };
}

QString buttonRule(const QString& selector, const SkinPicture& picture)
{
    const auto& cut = picture.sourceEdges;
    const auto& width = picture.edges;
    return QString(
               "%1 { background: transparent; border-image: url(\"theme:%2\") %3 %4 %5 %6 %7; border-width: %8px %9px %10px %11px; "
               "border-radius: 0; }\n")
        .arg(selector, picture.file)
        .arg(cut.top())
        .arg(cut.right())
        .arg(cut.bottom())
        .arg(cut.left())
        .arg(QLatin1String(picture.tile ? "repeat" : "stretch"))
        .arg(width.top())
        .arg(width.right())
        .arg(width.bottom())
        .arg(width.left());
}
}  // namespace

void SkinPicture::paint(QPainter& painter, const QRect& target, bool withMiddle) const
{
    if (isNull() || target.isEmpty()) {
        return;
    }
    const std::array<int, 4> sx{ 0, edges.left(), pixmap.width() - edges.right(), pixmap.width() };
    const std::array<int, 4> sy{ 0, edges.top(), pixmap.height() - edges.bottom(), pixmap.height() };
    const std::array<int, 4> tx{ target.left(), target.left() + edges.left(), target.right() + 1 - edges.right(), target.right() + 1 };
    const std::array<int, 4> ty{ target.top(), target.top() + edges.top(), target.bottom() + 1 - edges.bottom(), target.bottom() + 1 };

    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            if (row == 1 && column == 1 && !withMiddle) {
                continue;
            }
            const QRect source(QPoint(sx[column], sy[row]), QPoint(sx[column + 1] - 1, sy[row + 1] - 1));
            const QRect part(QPoint(tx[column], ty[row]), QPoint(tx[column + 1] - 1, ty[row + 1] - 1));
            if (source.isEmpty() || part.isEmpty()) {
                continue;
            }
            const bool corner = row != 1 && column != 1;
            if (tile && !corner) {
                painter.drawTiledPixmap(part, source.size() == pixmap.size() ? pixmap : pixmap.copy(source));
            } else {
                painter.drawPixmap(part, pixmap, source);
            }
        }
    }
    painter.restore();
}

ThemeSkin::ThemeSkin() : m_colors(defaultColors()) {}

ThemeSkin ThemeSkin::fromJson(const QJsonObject& root, const QStringList& resources)
{
    ThemeSkin skin;
    skin.readColors(root["colors"].toObject());
    skin.readPictures(root["images"].toObject(), resources);
    skin.m_cardRadius = qBound(0, root["cardRadius"].toInt(8), 24);
    skin.m_windowBorder = qBound(0, root["windowBorder"].toInt(0), 12);
    skin.m_noise = qBound(0, root["noise"].toInt(0), 20);
    skin.m_font = skin.readFont(root, "font", resources);
    skin.m_playFont = skin.readFont(root, "playFont", resources);
    skin.readSounds(root["sounds"].toObject(), resources);
    return skin;
}

void ThemeSkin::readColors(const QJsonObject& colors)
{
    for (auto it = colors.begin(); it != colors.end(); ++it) {
        const QColor color(it.value().toString());
        if (!m_colors.contains(it.key())) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "Unknown color: %1")).arg(it.key());
        } else if (!color.isValid()) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "Color %1 is written wrong: %2")).arg(it.key(), it.value().toString());
        } else {
            m_colors[it.key()] = color;
        }
    }
    // themes made before these colors have appeared
    if (!colors.isEmpty() && !colors.contains("banner")) {
        m_colors["banner"] = m_colors["sidebar"];
    }
    if (!colors.isEmpty() && !colors.contains("card")) {
        m_colors["card"] = m_colors["window"];
    }
}

void ThemeSkin::readPictures(const QJsonObject& pictures, const QStringList& folders)
{
    for (auto it = pictures.begin(); it != pictures.end(); ++it) {
        const QString& name = it.key();
        const auto entry = it.value().toObject();
        if (!pictureNames().contains(name)) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "Unknown picture: %1")).arg(name);
            continue;
        }

        SkinPicture picture;
        picture.file = entry["file"].toString();
        // only files of the theme itself, the name also goes to the style sheet
        static const QRegularExpression s_allowed("^[\\w][\\w .-]*$", QRegularExpression::UseUnicodePropertiesOption);
        if (!s_allowed.match(picture.file).hasMatch()) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: wrong file name \"%2\"")).arg(name, picture.file);
            continue;
        }
        QImageReader reader(findFile(folders, picture.file));
        const QSize size = reader.size();
        if (size.width() > c_maxPictureSide || size.height() > c_maxPictureSide) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: the picture is too big, %2 pixels is the limit"))
                              .arg(name)
                              .arg(c_maxPictureSide);
            continue;
        }
        const QImage image = reader.read();
        if (image.isNull()) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: could not open resources/%2 (%3)"))
                              .arg(name, picture.file, reader.errorString());
            continue;
        }

        const auto edges = readMargins(entry["edges"]);
        const auto inset = entry.contains("inset") ? readMargins(entry["inset"]) : edges;
        if (!edges || !inset) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin",
                                                 "%1: \"edges\" and \"inset\" must be one number or [left, top, right, bottom]"))
                              .arg(name);
            continue;
        }
        if (edges->left() + edges->right() > image.width() || edges->top() + edges->bottom() > image.height()) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: \"edges\" are bigger than the picture")).arg(name);
            continue;
        }
        const QString fill = entry["fill"].toString("tile");
        if (fill != "tile" && fill != "stretch") {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: \"fill\" must be tile or stretch")).arg(name);
        }

        picture.scale = entry["scale"].toDouble(1);
        if (picture.scale < 0.1 || picture.scale > 16) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: \"scale\" must be from 0.1 to 16")).arg(name);
            picture.scale = 1;
        }
        picture.tile = fill != "stretch";
        picture.smooth = entry["smooth"].toBool(false);
        picture.sourceEdges = *edges;
        picture.edges = scaled(*edges, picture.scale);
        picture.inset = scaled(*inset, picture.scale);
        picture.offset = QPoint(entry["x"].toInt(), entry["y"].toInt());

        const QSize shown = (QSizeF(image.size()) * picture.scale).toSize().expandedTo({ 1, 1 });
        if (shown.width() > c_maxPictureSide * 2 || shown.height() > c_maxPictureSide * 2) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: the picture is too big with this \"scale\"")).arg(name);
            continue;
        }
        if (name == "top" && shown.height() > c_maxHeader) {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: height in the window is %2, the limit is %3"))
                              .arg(name)
                              .arg(shown.height())
                              .arg(c_maxHeader);
            continue;
        }
        const auto& in = picture.inset;
        if (name == "frame" && qMax(qMax(in.left(), in.right()), qMax(in.top(), in.bottom())) > c_maxInset) {
            m_problems
                << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: the frame takes more than %2 pixels of a side")).arg(name).arg(c_maxInset);
            continue;
        }
        picture.pixmap = QPixmap::fromImage(
            image.scaled(shown, Qt::IgnoreAspectRatio, picture.smooth ? Qt::SmoothTransformation : Qt::FastTransformation));
        m_pictures.insert(name, picture);
    }
}

ThemeSkin::Font ThemeSkin::readFont(const QJsonObject& root, const QString& key, const QStringList& folders)
{
    const auto font = root[key].toObject();
    if (font.isEmpty()) {
        return {};
    }
    const QString path = findFile(folders, font["file"].toString());
    const int size = font["size"].toInt();
    if (!QFileInfo(path).isFile()) {
        m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: resources/%2 is not found")).arg(key, font["file"].toString());
        return {};
    }
    if (size < 8 || size > 24) {
        m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: \"size\" must be from 8 to 24")).arg(key);
        return {};
    }
    return { path, size, font["smooth"].toBool(false) };
}

void ThemeSkin::readSounds(const QJsonObject& sounds, const QStringList& folders)
{
    for (auto it = sounds.begin(); it != sounds.end(); ++it) {
        const QFileInfo file(findFile(folders, it.value().toString()));
        if (it.key() != "open" && it.key() != "play") {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "Unknown sound: %1")).arg(it.key());
        } else if (!file.isFile() || file.suffix().toLower() != "wav") {
            m_problems << text(QT_TRANSLATE_NOOP("ThemeSkin", "%1: a .wav file is needed, resources/%2 is not found"))
                              .arg(it.key(), it.value().toString());
        } else {
            m_sounds[it.key()] = file.absoluteFilePath();
        }
    }
}

void ThemeSkin::setBackground(const QPixmap& picture, int density)
{
    m_background = picture;
    m_density = qBound(0, density, 100);
}

QColor ThemeSkin::areaColor(const QString& name) const
{
    QColor color = this->color(name);
    if (!m_background.isNull()) {
        // the banner and the card lie on the window, together they must not hide the picture
        const bool inner = name == "banner" || name == "card";
        color.setAlphaF(color.alphaF() * m_density / (inner ? 200.F : 100.F));
    }
    return color;
}

QString ThemeSkin::styleSheet(QString qss, const QString& fontFamily, const QString& playFontFamily) const
{
    static const QRegularExpression s_name("@([a-zA-Z]+)");
    QString result;
    if (!fontFamily.isEmpty()) {
        // Windows gives its own fonts to these widgets, a rule is stronger
        result += QString("QHeaderView, QAbstractItemView, QMenu, QMenuBar, QToolTip { font-family: \"%1\"; font-size: %2px; }\n")
                      .arg(fontFamily)
                      .arg(m_font.size);
    }
    qsizetype last = 0;
    for (auto it = s_name.globalMatch(qss); it.hasNext();) {
        const auto match = it.next();
        result += QStringView(qss).mid(last, match.capturedStart() - last);
        const QString name = match.captured(1);
        if (name.endsWith("Area")) {
            result += areaColor(name.chopped(4)).name(QColor::HexArgb);
            last = match.capturedEnd();
            continue;
        }
        const auto color = m_colors.constFind(name);
        result += color == m_colors.constEnd() ? match.captured() : color->name(QColor::HexArgb);
        last = match.capturedEnd();
    }
    result += QStringView(qss).mid(last);

    if (m_noise > 0) {
        const QString grain = "background-image: url(\"theme:noise.png\");";
        result += QString("QDialog { background-color: %1; %2 }\n").arg(m_colors["window"].name(), grain);
        // over a picture it looks like dirt, and only dialogs are not translucent then
        if (m_background.isNull()) {
            result += "#instancePanel, #instanceSidebar, #instanceBanner, #pageCard { " + grain + " }\n";
        }
    }

    if (!playFontFamily.isEmpty()) {
        result += QString("#launchButton { font-family: \"%1\"; font-size: %2px; font-weight: normal; }\n")
                      .arg(playFontFamily)
                      .arg(m_playFont.size);
    }
    if (m_pictures.contains("play")) {
        result += buttonRule("#launchButton", m_pictures["play"]);
        result += "#launchButton::menu-button { border: none; background: transparent; }\n";
        if (m_pictures.contains("playHover")) {
            result += buttonRule("#launchButton:hover", m_pictures["playHover"]);
        }
        if (m_pictures.contains("playPressed")) {
            result += buttonRule("#launchButton:pressed", m_pictures["playPressed"]);
        }
        const auto& stop = m_pictures.contains("stop") ? m_pictures["stop"] : m_pictures["play"];
        result += buttonRule("#launchButton[running=\"true\"]", stop);
        result += buttonRule("#launchButton[running=\"true\"]:hover", stop);
    }
    return result;
}
