// SPDX-License-Identifier: GPL-3.0-only
#include "MasonTheme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>

#include "FileSystem.h"
#include "Json.h"
#include "ui/mason/PixelTiles.h"

namespace {
const QString c_pixel = QStringLiteral("mason-pixel");

QString readStyle(const QString& folder)
{
    const QString style = folder + "/style.css";
    if (!QFileInfo::exists(style)) {
        return {};
    }
    const auto data = FS::read(style);
    if (!data) {
        qWarning() << "Could not read" << style << data.error();
        return {};
    }
    return QString::fromUtf8(*data) + "\n";
}

/// Values that the theme does not have are taken from the built-in pixel theme
QJsonObject withPixelBase(QJsonObject root, const QString& pixelFolder)
{
    const auto base = Json::requireObject(pixelFolder + "/theme.json", "theme.json");
    if (!base) {
        return root;
    }
    auto colors = base->value("colors").toObject();
    const auto own = root["colors"].toObject();
    for (auto it = own.begin(); it != own.end(); ++it) {
        colors[it.key()] = it.value();
    }
    root["colors"] = colors;
    for (const auto* key : { "font", "playFont", "cardRadius", "tiles", "windowBorder", "noise" }) {
        if (!root.contains(QLatin1String(key))) {
            root[QLatin1String(key)] = base->value(QLatin1String(key));
        }
    }
    return root;
}
}  // namespace

MasonTheme::MasonTheme(const QFileInfo& themeJson)
{
    m_folder = themeJson.absolutePath();
    m_id = themeJson.absoluteDir().dirName();
    m_name = m_id;

    const auto root = Json::requireObject(themeJson.absoluteFilePath(), "theme.json");
    if (!root) {
        qWarning() << "Could not read theme" << m_id << root.error();
        m_skin.addProblem(root.error());
        return;
    }
    m_name = root->value("name").toString(m_id);
    if (const auto author = root->value("author").toString(); !author.isEmpty()) {
        m_tooltip = author;
    }
    m_resources << m_folder + "/resources";
    if (root->value("base").toString() == c_pixel) {
        Q_INIT_RESOURCE(mason);
        const QString pixel = ":/mason/" + c_pixel;
        m_resources << pixel + "/resources";
        m_extraStyle = readStyle(pixel);
        const auto complete = withPixelBase(*root, pixel);
        m_tiles = complete["tiles"].toBool();
        m_skin = ThemeSkin::fromJson(complete, m_resources);
    } else {
        m_tiles = root->value("tiles").toBool();
        m_skin = ThemeSkin::fromJson(*root, m_resources);
    }
    m_extraStyle += readStyle(m_folder);
}

bool MasonTheme::accepts(const QFileInfo& themeJson)
{
    const auto root = Json::requireObject(themeJson.absoluteFilePath(), "theme.json");
    // a broken file is accepted too, to tell the author what is wrong with it
    if (!root) {
        return true;
    }
    const QString base = root->value("base").toString();
    return base == "mason" || base == c_pixel;
}

QPalette MasonTheme::colorScheme()
{
    const QColor text = m_skin.color("text");

    QPalette palette;
    palette.setColor(QPalette::Window, m_skin.color("window"));
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, m_skin.color("window"));
    palette.setColor(QPalette::AlternateBase, m_skin.color("field"));
    palette.setColor(QPalette::ToolTipBase, m_skin.color("control"));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::PlaceholderText, m_skin.color("textMuted"));
    palette.setColor(QPalette::Button, m_skin.color("control"));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::BrightText, m_skin.color("error"));
    palette.setColor(QPalette::Link, m_skin.color("link"));
    palette.setColor(QPalette::Highlight, m_skin.color("accent"));
    palette.setColor(QPalette::HighlightedText, m_skin.color("accentText"));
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
    return m_skin.styleSheet(QString::fromUtf8(file.readAll()) + "\n" + m_extraStyle, m_fontFamily, m_playFontFamily);
}

QStringList MasonTheme::searchPaths()
{
    // a theme can replace any of the built-in small pictures, for example arrow-down.svg
    QStringList paths = m_resources;
    if (m_tiles || m_skin.noise() > 0) {
        // lives until the exit: themes are created again on every reload, but the style still needs the files
        static const QTemporaryDir s_folder;
        const QString folder = s_folder.filePath(QString::number(qHash(m_id)));
        if (QDir().mkpath(folder)) {
            if (m_tiles) {
                writePixelTiles(m_skin, folder);
            }
            writeNoise(m_skin, folder);
            paths << folder;
        }
    }
    return paths << ":/mason";
}
