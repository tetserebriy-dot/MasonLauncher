// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 Tayou <git@tayou.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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
#include "ThemeManager.h"

#include <QApplication>
#include <QDir>
#include <QDirListing>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QIcon>
#include <QImageReader>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <utility>
#include "Result.h"
#include "ui/themes/BrightTheme.h"
#include "ui/themes/CatPack.h"
#include "ui/themes/CustomTheme.h"
#include "ui/themes/DarkTheme.h"
#include "ui/themes/FreesmLightTheme.h"
#include "ui/themes/FreesmTheme.h"
#include "ui/themes/GruvboxTheme.h"
#include "ui/themes/MasonTheme.h"
#include "ui/themes/SystemTheme.h"

#include "Application.h"
#include "settings/SettingsObject.h"

ThemeManager::ThemeManager()
{
    QIcon::setFallbackThemeName(QIcon::themeName());
    auto searchPaths = QIcon::themeSearchPaths();
    searchPaths.removeOne(":/icons");
    searchPaths.prepend(m_iconThemeFolder.path());
    searchPaths.prepend(":/icons");
    QIcon::setThemeSearchPaths(searchPaths);

    themeDebugLog() << "Determining System Widget Theme...";
    const auto& style = QApplication::style();
    m_defaultStyle = style->objectName();
    themeDebugLog() << "System theme seems to be:" << m_defaultStyle;

    m_defaultPalette = QApplication::palette();
    m_defaultFont = QApplication::font();
    qApp->installEventFilter(this);

    initializeThemes();
    initializeCatPacks();
}

ThemeManager::~ThemeManager()
{
    stopSettingNewWindowColorsOnMac();
}

/// @brief Adds the Theme to the list of themes
/// @param theme The Theme to add
/// @return Theme ID
QString ThemeManager::addTheme(std::unique_ptr<ITheme> theme)
{
    QString id = theme->id();
    if (!m_themes.contains(id)) {
        m_themes.emplace(id, std::move(theme));
    } else {
        themeWarningLog() << "Theme(" << id << ") not added to prevent id duplication";
    }
    return id;
}

/// @brief Gets the Theme from the List via ID
/// @param themeId Theme ID of theme to fetch
/// @return Theme at themeId
ITheme* ThemeManager::getTheme(const QString& themeId)
{
    return m_themes[themeId].get();
}

QString ThemeManager::addIconTheme(IconTheme theme)
{
    QString id = theme.id();
    if (!m_icons.contains(id)) {
        m_icons.emplace(id, std::move(theme));
    } else {
        themeWarningLog() << "IconTheme(" << id << ") not added to prevent id duplication";
    }
    return id;
}

void ThemeManager::initializeThemes()
{
    // Icon themes
    initializeIcons();

    // Initialize widget themes
    initializeWidgets();
}

void ThemeManager::initializeIcons()
{
    // TODO: icon themes and instance icons do not mesh well together. Rearrange and fix discrepancies!
    // set icon theme search path!
    themeDebugLog() << "<> Initializing Icon Themes";

    for (const QString& id : s_builtinIcons) {
        IconTheme theme(id, QString(":/icons/%1").arg(id));
        if (!theme.load()) {
            themeWarningLog() << "Couldn't load built-in icon theme" << id;
            continue;
        }

        addIconTheme(std::move(theme));
        themeDebugLog() << "Loaded Built-In Icon Theme" << id;
    }

    if (!m_iconThemeFolder.mkpath(".")) {
        themeWarningLog() << "Couldn't create icon theme folder";
    }
    themeDebugLog() << "Icon Theme Folder Path:" << m_iconThemeFolder.absolutePath();

    for (const auto& entry :
         QDirListing(m_iconThemeFolder.path(), QDirListing::IteratorFlag::DirsOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
        QDir dir(entry.filePath());
        IconTheme theme(dir.dirName(), dir.path());
        if (!theme.load()) {
            continue;
        }

        addIconTheme(std::move(theme));
        themeDebugLog() << "Loaded Custom Icon Theme from" << dir.path();
    }

    themeDebugLog() << "<> Icon themes initialized.";
}

void ThemeManager::initializeWidgets()
{
    themeDebugLog() << "<> Initializing Widget Themes";
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<SystemTheme>(m_defaultStyle, m_defaultPalette, true));
    auto darkThemeId = addTheme(std::make_unique<DarkTheme>());
    themeDebugLog() << "Loading Built-in Theme:" << darkThemeId;
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<BrightTheme>());
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<MasonTheme>());
    Q_INIT_RESOURCE(mason);
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<MasonTheme>(QFileInfo(":/mason/mason-pixel/theme.json")));
    themeDebugLog() << "Loading Built-in Theme:"
                    << addTheme(std::make_unique<MasonTheme>(QFileInfo(":/mason/mason-pixel-moss/theme.json")));
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<FreesmTheme>());
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<GruvboxTheme>());
    themeDebugLog() << "Loading Built-in Theme:" << addTheme(std::make_unique<FreesmLightTheme>());

    themeDebugLog() << "<> Initializing System Widget Themes";
    QStringList styles = QStyleFactory::keys();
    for (auto& st : styles) {
#ifdef Q_OS_WINDOWS
        if (QSysInfo::productVersion() != "11" && st == "windows11") {
            continue;
        }
#endif
        themeDebugLog() << "Loading System Theme:" << addTheme(std::make_unique<SystemTheme>(st, m_defaultPalette, false));
    }

    // TODO: need some way to differentiate same name themes in different subdirectories
    //  (maybe smaller grey text next to theme name in dropdown?)

    if (!m_applicationThemeFolder.mkpath(".")) {
        themeWarningLog() << "Couldn't create theme folder";
    }
    themeDebugLog() << "Theme Folder Path:" << m_applicationThemeFolder.absolutePath();

    for (const auto& directoryEntry :
         QDirListing(m_applicationThemeFolder.path(), QDirListing::IteratorFlag::DirsOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
        QDir dir(directoryEntry.filePath());
        QFileInfo themeJson(dir.absoluteFilePath("theme.json"));
        if (themeJson.exists()) {
            // Load "theme.json" based themes
            themeDebugLog() << "Loading JSON Theme from:" << themeJson.absoluteFilePath();
            if (MasonTheme::accepts(themeJson)) {
                addTheme(std::make_unique<MasonTheme>(themeJson));
            } else {
                addTheme(std::make_unique<CustomTheme>(getTheme(darkThemeId), themeJson, true));
            }
        } else {
            // Load pure QSS Themes
            for (const auto& stylesheetEntry :
                 QDirListing(dir.absoluteFilePath(""), { "*.qss", "*.css" },
                             QDirListing::IteratorFlag::FilesOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
                QFile customThemeFile(stylesheetEntry.absoluteFilePath());
                QFileInfo customThemeFileInfo(customThemeFile);
                themeDebugLog() << "Loading QSS Theme from:" << customThemeFileInfo.absoluteFilePath();
                addTheme(std::make_unique<CustomTheme>(getTheme(darkThemeId), customThemeFileInfo, false));
            }
        }
    }

    themeDebugLog() << "<> Widget themes initialized.";
}

#ifndef Q_OS_MACOS
void ThemeManager::setTitlebarColorOnMac(WId windowId, const QColor& color) {}
void ThemeManager::setTitlebarColorOfAllWindowsOnMac(const QColor& color) {}
void ThemeManager::stopSettingNewWindowColorsOnMac() {}
#endif

QList<IconTheme*> ThemeManager::getValidIconThemes()
{
    QList<IconTheme*> ret;
    ret.reserve(static_cast<qsizetype>(m_icons.size()));
    for (auto&& [id, theme] : m_icons) {
        ret.append(&theme);
    }
    return ret;
}

QList<ITheme*> ThemeManager::getValidApplicationThemes()
{
    QList<ITheme*> ret;
    ret.reserve(static_cast<qsizetype>(m_themes.size()));
    for (auto&& [id, theme] : m_themes) {
        ret.append(theme.get());
    }
    return ret;
}

QList<CatPack*> ThemeManager::getValidCatPacks()
{
    QList<CatPack*> ret;
    ret.reserve(static_cast<qsizetype>(m_catPacks.size()));
    for (auto&& [id, theme] : m_catPacks) {
        ret.append(theme.get());
    }
    return ret;
}

bool ThemeManager::isValidIconTheme(const QString& id)
{
    return !id.isEmpty() && m_icons.contains(id);
}

bool ThemeManager::isValidApplicationTheme(const QString& id)
{
    return !id.isEmpty() && m_themes.contains(id);
}

QDir ThemeManager::getIconThemesFolder()
{
    return m_iconThemeFolder;
}

QDir ThemeManager::getApplicationThemesFolder()
{
    return m_applicationThemeFolder;
}

QDir ThemeManager::getCatPacksFolder()
{
    return m_catPacksFolder;
}

void ThemeManager::setIconTheme(const QString& name)
{
    if (!m_icons.contains(name)) {
        themeWarningLog() << "Tried to set invalid icon theme:" << name;
        return;
    }

    QIcon::setThemeName(name);
}

void ThemeManager::setApplicationTheme(const QString& name, bool initial)
{
    auto systemPalette = qApp->palette();
    auto themeIter = m_themes.find(name);
    if (themeIter != m_themes.end()) {
        auto& theme = themeIter->second;
        themeDebugLog() << "applying theme" << theme->name();
        const bool ownBackground = applyBackground(theme.get());
        // widgets ask for it as soon as the style is changed
        m_skin = theme->skin();
        if (!ownBackground) {
            m_skin.addProblem(QObject::tr("The background picture could not be shown"));
        }
        applyThemeFont(theme.get());
        theme->apply(initial);
        setTitlebarColorOfAllWindowsOnMac(qApp->palette().window().color());

        m_logColors = theme->logColorScheme();
    } else {
        themeWarningLog() << "Tried to set invalid theme:" << name;
    }
}

bool ThemeManager::applyBackground(ITheme* theme)
{
    constexpr int maxSide = 3840;
    QPixmap picture = theme->skin().picture("background").pixmap;
    const QString file = APPLICATION->settings()->get("BackgroundImage").toString();
    bool shown = true;
    if (!file.isEmpty()) {
        QImageReader reader(file);
        reader.setAutoTransform(true);
        if (const QSize size = reader.size(); qMax(size.width(), size.height()) > maxSide) {
            reader.setScaledSize(size.scaled(maxSide, maxSide, Qt::KeepAspectRatio));
        }
        const QImage image = reader.read();
        shown = !image.isNull();
        if (shown) {
            picture = QPixmap::fromImage(image);
        }
    }
    theme->setBackground(picture, APPLICATION->settings()->get("BackgroundDensity").toInt());
    // themes that are not made for this window have nothing to draw it with
    return shown && (picture.isNull() || !theme->skin().background().isNull());
}

QString ThemeManager::loadFont(const ThemeSkin::Font& font)
{
    if (font.path.isEmpty()) {
        return {};
    }
    // from memory, so that the author of the theme can replace the file
    QFile file(font.path);
    const int id = file.open(QIODevice::ReadOnly) ? QFontDatabase::addApplicationFontFromData(file.readAll()) : -1;
    const auto families = QFontDatabase::applicationFontFamilies(id);
    if (families.isEmpty()) {
        m_skin.addProblem(QObject::tr("The font of the theme could not be opened"));
        return {};
    }
    m_themeFonts << id;
    return families.first();
}

void ThemeManager::applyThemeFont(ITheme* theme)
{
    const auto previous = std::exchange(m_themeFonts, {});

    m_font = m_defaultFont;
    const QString family = loadFont(m_skin.font());
    if (!family.isEmpty()) {
        m_font = QFont(family);
        m_font.setPixelSize(m_skin.font().size);
        // pixels of the letters are uneven with 125% or 150% scale of the screen, smoothing hides it
        const qreal ratio = qApp->devicePixelRatio();
        if (!m_skin.font().smooth && qFuzzyCompare(ratio, qRound(ratio))) {
            m_font.setStyleStrategy(QFont::NoAntialias);
            m_font.setHintingPreference(QFont::PreferNoHinting);
        }
    }
    theme->setFontFamilies(family, loadFont(m_skin.playFont()));
    setWidgetFonts();
    for (const int id : previous) {
        QFontDatabase::removeApplicationFont(id);
    }
}

namespace {
/// Windows gives own fonts to these, and smooth letters with colored edges come with them
bool hasSystemFont(const QWidget* widget)
{
    return widget->inherits("QAbstractItemView") || widget->inherits("QMenu") || widget->inherits("QMenuBar");
}

/// Only the way of drawing, the family and the size are set by the style sheet
void setSharpFont(QWidget* widget, const QFont& font)
{
    constexpr auto mark = "sharpFont";
    const bool sharp = font.styleStrategy() == QFont::NoAntialias;
    if (sharp == widget->property(mark).toBool()) {
        return;
    }
    widget->setProperty(mark, sharp);
    QFont own;
    if (sharp) {
        own.setStyleStrategy(QFont::NoAntialias);
        own.setHintingPreference(QFont::PreferNoHinting);
    }
    widget->setFont(own);
}
}  // namespace

void ThemeManager::setWidgetFonts()
{
    QApplication::setFont(m_font);
    const auto widgets = QApplication::allWidgets();
    for (auto* widget : widgets) {
        if (hasSystemFont(widget)) {
            setSharpFont(widget, m_font);
        }
    }
}

bool ThemeManager::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Polish && watched->isWidgetType()) {
        auto* widget = static_cast<QWidget*>(watched);
        if (hasSystemFont(widget)) {
            setSharpFont(widget, m_font);
        }
    }
    // the system fonts are set again when Windows or the title bar changes its look
    if (event->type() == QEvent::ThemeChange && !m_skin.font().path.isEmpty() && !m_fontUpdatePending) {
        m_fontUpdatePending = true;
        QTimer::singleShot(0, this, [this] {
            m_fontUpdatePending = false;
            setWidgetFonts();
        });
    }
    return QObject::eventFilter(watched, event);
}

void ThemeManager::applyCurrentlySelectedTheme(bool initial)
{
    auto* settings = APPLICATION->settings();
    setIconTheme(settings->get("IconTheme").toString());
    themeDebugLog() << "<> Icon theme set.";
    auto applicationTheme = settings->get("ApplicationTheme").toString();
    if (applicationTheme == "") {
        applicationTheme = m_defaultStyle;
    } else if (!isValidApplicationTheme(applicationTheme)) {
        themeWarningLog() << "Theme" << applicationTheme << "is gone, using the default one";
        applicationTheme = "mason-pixel-moss";
    }
    setApplicationTheme(applicationTheme, initial);
    themeDebugLog() << "<> Application theme set.";
}

QString ThemeManager::getCatPack(const QString& catName)
{
    auto catIter = m_catPacks.find(!catName.isEmpty() ? catName : APPLICATION->settings()->get("BackgroundCat").toString());
    if (catIter != m_catPacks.end()) {
        auto& catPack = catIter->second;
        themeDebugLog() << "applying catpack" << catPack->id();
        return catPack->path();
    }
    themeWarningLog() << "Tried to get invalid catPack:" << catName;

    return m_catPacks.begin()->second->path();
}

QString ThemeManager::addCatPack(std::unique_ptr<CatPack> catPack)
{
    QString id = catPack->id();
    if (!m_catPacks.contains(id)) {
        m_catPacks.emplace(id, std::move(catPack));
    } else {
        themeWarningLog() << "CatPack(" << id << ") not added to prevent id duplication";
    }
    return id;
}

void ThemeManager::initializeCatPacks()
{
    QList<std::pair<QString, QString>> defaultCats{ { "kitteh", QObject::tr("Background Cat (from MultiMC)") },
                                                    { "rory", QObject::tr("Rory ID 11 (drawn by Ashtaka)") },
                                                    { "rory-flat", QObject::tr("Rory ID 11 (flat edition, drawn by Ashtaka)") },
                                                    { "teawie", QObject::tr("Teawie (drawn by SympathyTea)") } };
    for (const auto& [id, name] : defaultCats) {
        addCatPack(std::unique_ptr<CatPack>(new BasicCatPack(id, name)));
    }

    QList<std::pair<QString, QString>> freesmCats{ { "typescript", QObject::tr("You should have used Typescript") },
                                                   { "miside-screenshot", QObject::tr("MiSide Screenshot") },
                                                   { "maxwell-christmas-gif", QObject::tr("Maxwell Christmas Cat") },
                                                   { "konata-gif", QObject::tr("Low-poly Konata") },
                                                   { "cucumbers", QObject::tr("Cucumbers") } };
    for (const auto& [id, name] : freesmCats) {
        addCatPack(std::make_unique<FreesmCatPack>(id, name));
    }

    if (!m_catPacksFolder.mkpath(".")) {
        themeWarningLog() << "Couldn't create catpacks folder";
    }
    themeDebugLog() << "CatPacks Folder Path:" << m_catPacksFolder.absolutePath();

    QStringList supportedImageFormats;
    for (const auto& format : QImageReader::supportedImageFormats()) {
        supportedImageFormats.append("*." + format);
    }
    auto loadFiles = [this, supportedImageFormats](const QDir& dir) {
        // Load image files directly
        for (const auto& entry : QDirListing(dir.absoluteFilePath(""), supportedImageFormats,
                                             QDirListing::IteratorFlag::FilesOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
            QFile customCatFile(entry.absoluteFilePath());
            QFileInfo customCatFileInfo(customCatFile);
            themeDebugLog() << "Loading CatPack from:" << customCatFileInfo.absoluteFilePath();
            addCatPack(std::unique_ptr<CatPack>(new FileCatPack(customCatFileInfo)));
        }
    };

    loadFiles(m_catPacksFolder);

    for (const auto& dirEntry :
         QDirListing(m_catPacksFolder.path(), QDirListing::IteratorFlag::DirsOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
        QDir dir(dirEntry.filePath());
        QFileInfo manifest(dir.absoluteFilePath("catpack.json"));
        if (manifest.isFile()) {
            // Load background manifest
            themeDebugLog() << "Loading background manifest from:" << manifest.absoluteFilePath();
            auto catPack = JsonCatPack::create(manifest);
            if (!catPack) {
                themeWarningLog() << "Couldn't load catpack json:" << catPack.error();
            } else {
                addCatPack(std::move(*catPack));
            }
        } else {
            loadFiles(dir);
        }
    }
}

void ThemeManager::refresh()
{
    m_themes.clear();
    m_icons.clear();
    m_catPacks.clear();

    initializeThemes();
    initializeCatPacks();
}
