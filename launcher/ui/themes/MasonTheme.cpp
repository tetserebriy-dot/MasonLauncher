// SPDX-License-Identifier: GPL-3.0-only
#include "MasonTheme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>

#include "FileSystem.h"
#include "Json.h"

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
    m_skin = ThemeSkin::fromJson(*root, m_folder);

    if (const QString style = m_folder + "/style.css"; QFileInfo::exists(style)) {
        if (const auto data = FS::read(style)) {
            m_extraStyle = QString::fromUtf8(*data);
        } else {
            qWarning() << "Could not read" << style << data.error();
        }
    }
}

bool MasonTheme::accepts(const QFileInfo& themeJson)
{
    const auto root = Json::requireObject(themeJson.absoluteFilePath(), "theme.json");
    // a broken file is accepted too, to tell the author what is wrong with it
    return !root || root->value("base").toString() == "mason";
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
    return m_skin.styleSheet(QString::fromUtf8(file.readAll()) + "\n" + m_extraStyle);
}

QStringList MasonTheme::searchPaths()
{
    // a theme can replace any of the built-in small pictures, for example arrow-down.svg
    QStringList paths;
    if (!m_folder.isEmpty()) {
        paths << m_folder + "/resources";
    }
    return paths << ":/mason";
}
