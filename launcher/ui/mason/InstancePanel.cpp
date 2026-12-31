// SPDX-License-Identifier: GPL-3.0-only
#include "InstancePanel.h"

#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "Application.h"
#include "FileSystem.h"
#include "GameVersion.h"
#include "MMCTime.h"
#include "PageToolBar.h"
#include "SettingsFilter.h"
#include "SkinFrame.h"
#include "VersionBar.h"
#include "icons/IconList.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/pages/instance/DataPackPage.h"
#include "ui/pages/instance/InstanceSettingsPage.h"
#include "ui/pages/instance/LogPage.h"
#include "ui/pages/instance/ManagedPackPage.h"
#include "ui/pages/instance/ModFolderPage.h"
#include "ui/pages/instance/NotesPage.h"
#include "ui/pages/instance/OtherLogsPage.h"
#include "ui/pages/instance/ResourcePackPage.h"
#include "ui/pages/instance/ScreenshotsPage.h"
#include "ui/pages/instance/ServersPage.h"
#include "ui/pages/instance/ShaderPackPage.h"
#include "ui/pages/instance/TexturePackPage.h"
#include "ui/pages/instance/VersionPage.h"
#include "ui/pages/instance/WorldListPage.h"
#include "ui/themes/ThemeManager.h"

namespace {
constexpr int c_maxContentWidth = 1320;
constexpr int c_navigationWidth = 204;
constexpr int c_margin = 20;
/// The gap between the icon and the text of a button can not be set
const QString c_iconGap = QStringLiteral("  ");

/// Pages that are always in the navigation, the rest is in the "More" menu. An empty line is a gap.
const QStringList c_navigation = { "mods", "worlds", "servers", "resourcepacks", "shaderpacks", "screenshots", "", "settings", "console" };
const QHash<QString, QString> c_icons = {
    { "mods", "loadermods" },
    { "worlds", "proxy" },
    { "servers", "server" },
    { "resourcepacks", "resourcepacks" },
    { "shaderpacks", "shaderpacks" },
    { "screenshots", "screenshots" },
    { "settings", "instance-settings" },
    { "console", "log" },
};

/// Keeps the content readable on wide screens
QWidget* centered(QWidget* content)
{
    content->setMaximumWidth(c_maxContentWidth);
    auto* holder = new QWidget;
    auto* row = new QHBoxLayout(holder);
    row->setContentsMargins(0, 0, 0, 0);
    row->addStretch(1);
    row->addWidget(content, 1000);
    row->addStretch(1);
    return holder;
}

QWidget* asWidget(BasePage* page)
{
    return dynamic_cast<QWidget*>(page);
}

void restyle(QWidget* widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}
}  // namespace

InstancePanel::InstancePanel(const Actions& actions, QWidget* parent)
    : QWidget(parent)
    , m_actions(actions)
    , m_root(new QStackedLayout(this))
    , m_icon(new QToolButton)
    , m_name(new QLabel)
    , m_played(new QLabel)
    , m_folder(new QToolButton)
    , m_launch(new QToolButton)
    , m_versions(new VersionBar)
    , m_more(new QToolButton)
    , m_moreMenu(new QMenu(this))
    , m_pages(new QStackedWidget)
    , m_emptyText(new QLabel)
    , m_emptyButton(new QToolButton)
{
    setObjectName("instancePanel");
    setAttribute(Qt::WA_StyledBackground);
    createEntries();
    createLayout();
    retranslate();

    connect(m_folder, &QToolButton::clicked, m_actions.folder, &QAction::trigger);
    connect(m_icon, &QToolButton::clicked, m_actions.icon, &QAction::trigger);
    connect(m_emptyButton, &QToolButton::clicked, m_actions.create, &QAction::trigger);
    connect(m_moreMenu, &QMenu::aboutToShow, this, &InstancePanel::fillMoreMenu);
    connect(m_launch, &QToolButton::clicked, this, [this] {
        if (m_instance) {
            (m_instance->isRunning() ? m_actions.kill : m_actions.launch)->trigger();
        }
    });
    connect(m_versions, &VersionBar::changed, this, [this] {
        refresh();
        refreshContainer();
        emit versionChanged();
    });
}

InstancePanel::~InstancePanel()
{
    clearPages();
}

void InstancePanel::createEntries()
{
    addEntry(
        "mods",
        [this]() -> BasePage* {
            auto* page = new ModFolderPage(m_instance, m_instance->loaderModList());
            page->setFilter("%1 (*.zip *.jar *.litemod *.nilmod)");
            return page;
        },
        [this] { return !Mason::currentLoader(m_instance->getPackProfile()).isEmpty(); });
    addEntry("worlds", [this]() -> BasePage* { return new WorldListPage(m_instance, m_instance->worldList()); });
    addEntry("servers", [this]() -> BasePage* { return new ServersPage(m_instance); });
    addEntry("resourcepacks", [this]() -> BasePage* { return new ResourcePackPage(m_instance, m_instance->resourcePackList()); });
    addEntry("shaderpacks", [this]() -> BasePage* { return new ShaderPackPage(m_instance, m_instance->shaderPackList()); });
    addEntry("screenshots", [this]() -> BasePage* { return new ScreenshotsPage(FS::PathCombine(m_instance->gameRoot(), "screenshots")); });

    addEntry("settings", [this]() -> BasePage* { return new InstanceSettingsPage(m_instance); });
    addEntry("version", [this]() -> BasePage* { return new VersionPage(m_instance); });
    addEntry(
        "managed_pack", [this]() -> BasePage* { return ManagedPackPage::createPage(m_instance); },
        [this] { return m_instance->isManagedPack(); });
    addEntry(
        "texturepacks", [this]() -> BasePage* { return new TexturePackPage(m_instance, m_instance->texturePackList()); },
        [this] { return m_instance->traits().contains("texturepacks"); });
    addEntry(
        "datapacks", [this]() -> BasePage* { return new GlobalDataPackPage(m_instance); },
        [this] { return m_instance->settings()->get("GlobalDataPacksEnabled").toBool(); });
    addEntry("notes", [this]() -> BasePage* { return new NotesPage(m_instance); });
    addEntry("console", [this]() -> BasePage* { return new LogPage(m_instance); });
    addEntry("logs", [this]() -> BasePage* { return new OtherLogsPage("logs", tr("Log files"), "Other-Logs", m_instance); });
}

void InstancePanel::addEntry(const QString& id, std::function<BasePage*()> create, std::function<bool()> visible)
{
    Entry entry;
    entry.id = id;
    entry.create = std::move(create);
    entry.visible = std::move(visible);
    m_entries.append(entry);
}

QWidget* InstancePanel::createBanner()
{
    m_icon->setObjectName("instanceIcon");
    m_icon->setIconSize({ 64, 64 });
    m_name->setObjectName("instanceName");
    m_name->setTextFormat(Qt::PlainText);
    m_name->setForegroundRole(QPalette::ButtonText);
    m_name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_played->setObjectName("instanceStatus");

    m_folder->setObjectName("folderButton");
    m_folder->setIcon(QIcon::fromTheme("viewfolder"));
    m_folder->setIconSize({ 20, 20 });
    m_folder->setFixedSize(46, 46);

    m_launch->setObjectName("launchButton");
    m_launch->setFixedSize(204, 46);
    m_launch->setPopupMode(QToolButton::MenuButtonPopup);

    auto* title = new QVBoxLayout;
    title->setSpacing(4);
    title->addStretch();
    title->addWidget(m_name);
    title->addWidget(m_played);
    title->addStretch();

    auto* content = new QWidget;
    auto* row = new QHBoxLayout(content);
    row->setContentsMargins(c_margin, 18, c_margin, 18);
    row->setSpacing(16);
    row->addWidget(m_icon);
    row->addLayout(title, 1);
    row->addWidget(m_folder);
    row->addWidget(m_launch);

    auto* banner = new SkinBackground("banner");
    banner->setObjectName("instanceBanner");
    auto* layout = new QVBoxLayout(banner);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(centered(content));
    return banner;
}

QWidget* InstancePanel::createNavigation()
{
    auto* navigation = new QWidget;
    navigation->setFixedWidth(c_navigationWidth);
    auto* column = new QVBoxLayout(navigation);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(2);
    column->addWidget(m_versions);
    column->addSpacing(18);

    const auto setUp = [](QToolButton* button, const QString& icon) {
        button->setProperty("role", "nav");
        button->setCheckable(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIcon(QIcon::fromTheme(icon));
        button->setIconSize({ 18, 18 });
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    };
    for (const QString& id : c_navigation) {
        Entry* entry = find(id);
        if (!entry) {
            column->addSpacing(14);
            continue;
        }
        entry->tab = new QToolButton;
        setUp(entry->tab, c_icons.value(id));
        connect(entry->tab, &QToolButton::clicked, this, [this, id] { openPage(id); });

        entry->count = new QLabel(entry->tab);
        entry->count->setProperty("role", "count");
        entry->count->setForegroundRole(QPalette::ButtonText);
        entry->count->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* inside = new QHBoxLayout(entry->tab);
        inside->setContentsMargins(0, 0, 10, 0);
        inside->addStretch();
        inside->addWidget(entry->count);
        column->addWidget(entry->tab);
    }
    setUp(m_more, "externaltools");
    m_more->setPopupMode(QToolButton::InstantPopup);
    m_more->setMenu(m_moreMenu);
    column->addWidget(m_more);
    column->addStretch();
    return navigation;
}

void InstancePanel::createLayout()
{
    QWidget* banner = createBanner();
    QWidget* navigation = createNavigation();

    auto* card = new QFrame;
    card->setObjectName("pageCard");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(14, 14, 14, 12);
    cardLayout->addWidget(m_pages);

    auto* left = new QVBoxLayout;
    left->setSpacing(10);
    left->addWidget(m_versions->notice());
    left->addWidget(card, 1);

    auto* content = new QWidget;
    auto* body = new QHBoxLayout(content);
    body->setContentsMargins(c_margin, c_margin, c_margin, c_margin);
    body->setSpacing(c_margin);
    body->addLayout(left, 1);
    body->addWidget(navigation);

    auto* page = new QWidget;
    auto* rows = new QVBoxLayout(page);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(0);
    rows->addWidget(banner);
    rows->addWidget(centered(content), 1);

    auto* empty = new QWidget;
    auto* emptyLayout = new QVBoxLayout(empty);
    m_emptyText->setAlignment(Qt::AlignCenter);
    m_emptyText->setProperty("role", "hint");
    m_emptyButton->setObjectName("launchButton");
    m_emptyButton->setFixedHeight(46);
    emptyLayout->addStretch();
    emptyLayout->addWidget(m_emptyText);
    emptyLayout->addSpacing(12);
    emptyLayout->addWidget(m_emptyButton, 0, Qt::AlignCenter);
    emptyLayout->addStretch();

    m_root->addWidget(page);
    m_root->addWidget(empty);
    m_root->setCurrentIndex(1);
}

void InstancePanel::retranslate()
{
    const QHash<QString, QString> titles = {
        { "mods", tr("Mods") },
        { "worlds", tr("Worlds") },
        { "servers", tr("Servers") },
        { "resourcepacks", tr("Resource packs") },
        { "shaderpacks", tr("Shaders") },
        { "settings", tr("Settings") },
        { "version", tr("Version components") },
        { "managed_pack", tr("Modpack") },
        { "texturepacks", tr("Texture packs") },
        { "datapacks", tr("Data packs") },
        { "screenshots", tr("Screenshots") },
        { "notes", tr("Notes") },
        { "console", tr("Game log") },
        { "logs", tr("Log files") },
    };
    for (Entry& entry : m_entries) {
        entry.title = titles.value(entry.id);
        if (entry.page) {
            entry.page->retranslate();
        }
    }
    m_folder->setToolTip(tr("Open the instance folder"));
    m_icon->setToolTip(tr("Change icon"));
    m_emptyText->setText(tr("There are no instances yet"));
    m_emptyButton->setText(tr("Create instance"));
    m_versions->retranslate();
    refresh();
}

void InstancePanel::setInstance(MinecraftInstance* instance)
{
    if (m_instance == instance) {
        refresh();
        return;
    }
    if (m_instance) {
        // the folder is already gone when the instance was deleted, saving would bring a part of it back
        if (QDir(m_instance->instanceRoot()).exists()) {
            saveAll();
        }
        disconnect(m_instance, nullptr, this, nullptr);
    }
    // an empty log is of no use, it is opened again when the game is started
    const QString wanted = m_wanted == "console" && !(instance && instance->isRunning()) ? QStringLiteral("mods") : m_wanted;
    clearPages();
    m_instance = instance;
    m_versions->setInstance(instance);

    if (instance) {
        connect(instance, &BaseInstance::statusChanged, this, [this](BaseInstance::Status, BaseInstance::Status now) {
            if (now == BaseInstance::Status::Gone) {
                setInstance(nullptr);
            }
        });
        connect(instance, &BaseInstance::runningStatusChanged, this, [this](bool running) {
            refresh();
            refreshContainer();
            if (running && m_instance->settings()->get("ShowConsole").toBool()) {
                selectPage("console");
            }
        });
        connect(instance, &BaseInstance::propertiesChanged, this, &InstancePanel::refresh);
        if (!selectPage(wanted)) {
            selectDefaultPage();
        }
    }
    refresh();
}

void InstancePanel::clearPages()
{
    if (BasePage* page = selectedPage()) {
        page->closed();
    }
    m_current.clear();
    for (Entry& entry : m_entries) {
        delete asWidget(entry.page);
        entry.page = nullptr;
    }
}

bool InstancePanel::saveAll()
{
    for (const Entry& entry : m_entries) {
        if (entry.page && !entry.page->apply()) {
            return false;
        }
    }
    return true;
}

InstancePanel::Entry* InstancePanel::find(const QString& id)
{
    for (Entry& entry : m_entries) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

bool InstancePanel::selectPage(QString pageId)
{
    Entry* entry = find(pageId);
    if (!m_instance || !entry || (entry->visible && !entry->visible())) {
        updateTabs();
        return false;
    }
    if (m_current != pageId) {
        if (BasePage* previous = selectedPage()) {
            previous->closed();
        }
        if (!entry->page) {
            entry->page = entry->create();
            entry->page->setParentContainer(this);
            entry->page->updateExtraInfo = [this](const QString&, const QString&) { updateTabs(); };
            Mason::compactPageToolBar(asWidget(entry->page));
            m_pages->addWidget(asWidget(entry->page));
        }
        m_current = pageId;
        m_pages->setCurrentWidget(asWidget(entry->page));
        entry->page->opened();
        if (pageId == "settings") {
            Mason::filterSettings(asWidget(entry->page));
        }
    }
    updateTabs();
    return true;
}

void InstancePanel::openPage(const QString& id)
{
    m_wanted = id;
    selectPage(id);
}

void InstancePanel::selectDefaultPage()
{
    if (!selectPage("mods")) {
        selectPage("worlds");
    }
}

BasePage* InstancePanel::selectedPage() const
{
    for (const Entry& entry : m_entries) {
        if (entry.id == m_current) {
            return entry.page;
        }
    }
    return nullptr;
}

BasePage* InstancePanel::getPage(QString pageId)
{
    const Entry* entry = find(pageId);
    return entry ? entry->page : nullptr;
}

void InstancePanel::refreshContainer()
{
    m_versions->refresh();
    const Entry* entry = find(m_current);
    if (m_instance && entry && entry->visible && !entry->visible()) {
        selectDefaultPage();
    }
    updateTabs();
}

int InstancePanel::countOf(const QString& id) const
{
    const auto files = [](const QString& folder, const QStringList& names, QDir::Filters filters) {
        return static_cast<int>(QDir(folder).entryList(names, filters | QDir::NoDotAndDotDot).size());
    };
    if (id == "mods") {
        return files(m_instance->modsRoot(), { "*.jar", "*.zip", "*.litemod", "*.disabled" }, QDir::Files);
    }
    if (id == "worlds") {
        return files(m_instance->worldDir(), {}, QDir::Dirs);
    }
    if (id == "screenshots") {
        return files(FS::PathCombine(m_instance->gameRoot(), "screenshots"), { "*.png" }, QDir::Files);
    }
    return 0;
}

void InstancePanel::updateTabs()
{
    bool inMenu = false;
    for (const Entry& entry : m_entries) {
        const bool current = entry.id == m_current;
        if (!entry.tab) {
            inMenu |= current;
            if (current) {
                m_more->setText(c_iconGap + entry.title);
            }
            continue;
        }
        entry.tab->setVisible(!m_instance || !entry.visible || entry.visible());
        const int count = m_instance ? countOf(entry.id) : 0;
        entry.tab->setText(c_iconGap + entry.title);
        entry.count->setText(count > 0 ? QString::number(count) : QString());
        entry.tab->setChecked(current);
    }
    if (!inMenu) {
        m_more->setText(c_iconGap + tr("More"));
    }
    m_more->setChecked(inMenu);
}

void InstancePanel::fillMoreMenu()
{
    m_moreMenu->clear();
    for (const Entry& entry : m_entries) {
        if (entry.tab || (entry.visible && !entry.visible())) {
            continue;
        }
        m_moreMenu->addAction(entry.title, this, [this, id = entry.id] { openPage(id); });
    }
    m_moreMenu->addSeparator();
    m_moreMenu->addActions(m_actions.more);
    // the button is only checked while one of its pages is open
    updateTabs();
}

void InstancePanel::updateLaunchButton()
{
    const bool running = m_instance->isRunning();
    m_launch->setText(running ? tr("Stop") : tr("Play"));
    m_launch->setEnabled(running || m_instance->canLaunch());
    m_launch->setMenu(running ? nullptr : m_actions.launch->menu());
    m_launch->setPopupMode(running ? QToolButton::DelayedPopup : QToolButton::MenuButtonPopup);
    if (m_launch->property("running").toBool() != running) {
        m_launch->setProperty("running", running);
        restyle(m_launch);
    }
}

void InstancePanel::refresh()
{
    m_root->setCurrentIndex(m_instance ? 0 : 1);
    if (!m_instance) {
        return;
    }
    m_icon->setIcon(APPLICATION->icons()->getIcon(m_instance->iconKey()));
    m_name->setText(m_instance->name());
    m_name->setToolTip(m_instance->name());

    if (m_instance->isRunning()) {
        m_played->setText(tr("The game is running"));
    } else if (m_instance->lastLaunch() > 0) {
        m_played->setText(
            tr("Played on %1")
                .arg(QLocale().toString(QDateTime::fromMSecsSinceEpoch(m_instance->lastLaunch()).date(), QLocale::ShortFormat)));
        // seconds of a failed launch say nothing
        if (m_instance->totalTimePlayed() >= 60) {
            m_played->setText(m_played->text() + " · " +
                              tr("%1 in total")
                                  .arg(Time::prettifyDuration(m_instance->totalTimePlayed(),
                                                              APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())));
        }
    } else {
        m_played->setText(tr("Not launched yet"));
    }
    if (auto* settings = asWidget(getPage("settings"))) {
        Mason::filterSettings(settings);
    }
    updateLaunchButton();
    updateTabs();
    m_versions->refresh();
}

void InstancePanel::paintEvent(QPaintEvent* /*event*/)
{
    if (const auto& skin = APPLICATION->themeManager()->skin(); !skin.background().isNull()) {
        QPainter(this).fillRect(rect(), skin.areaColor("window"));
    }
    SkinFrame::paintBackground(this, "panel");
}
