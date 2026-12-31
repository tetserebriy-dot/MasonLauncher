// SPDX-License-Identifier: GPL-3.0-only
#include "InstancePanel.h"

#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "Application.h"
#include "FileSystem.h"
#include "MMCTime.h"
#include "PageToolBar.h"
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

namespace {
constexpr int c_maxContentWidth = 1040;
/// Pages with their own tab, the rest is in the "More" menu.
const QStringList c_tabs = { "mods", "worlds", "servers", "resourcepacks", "shaderpacks", "screenshots" };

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
    , m_tabs(new QHBoxLayout)
    , m_more(new QToolButton)
    , m_moreMenu(new QMenu(this))
    , m_pages(new QStackedWidget)
    , m_emptyText(new QLabel)
    , m_emptyButton(new QToolButton)
{
    setObjectName("instancePanel");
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
    addEntry("mods", [this]() -> BasePage* {
        auto* page = new ModFolderPage(m_instance, m_instance->loaderModList());
        page->setFilter("%1 (*.zip *.jar *.litemod *.nilmod)");
        return page;
    });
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

void InstancePanel::createLayout()
{
    m_icon->setObjectName("instanceIcon");
    m_icon->setIconSize({ 48, 48 });
    m_name->setObjectName("instanceName");
    m_name->setTextFormat(Qt::PlainText);
    m_name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_played->setProperty("role", "hint");

    m_folder->setObjectName("folderButton");
    m_folder->setIcon(QIcon::fromTheme("viewfolder"));
    m_folder->setIconSize({ 18, 18 });
    m_folder->setFixedSize(38, 38);

    m_launch->setObjectName("launchButton");
    m_launch->setFixedSize(150, 38);
    m_launch->setPopupMode(QToolButton::MenuButtonPopup);

    auto* title = new QVBoxLayout;
    title->setSpacing(2);
    title->addStretch();
    title->addWidget(m_name);
    title->addWidget(m_played);
    title->addStretch();

    auto* header = new QHBoxLayout;
    header->setSpacing(14);
    header->addWidget(m_icon);
    header->addLayout(title, 1);
    header->addWidget(m_folder);
    header->addWidget(m_launch);

    m_tabs->setSpacing(22);
    for (Entry& entry : m_entries) {
        if (!c_tabs.contains(entry.id)) {
            continue;
        }
        entry.tab = new QToolButton;
        entry.tab->setCheckable(true);
        entry.tab->setProperty("role", "tab");
        connect(entry.tab, &QToolButton::clicked, this, [this, id = entry.id] { selectPage(id); });
        m_tabs->addWidget(entry.tab);
    }
    m_more->setProperty("role", "tab");
    m_more->setCheckable(true);
    m_more->setPopupMode(QToolButton::InstantPopup);
    m_more->setMenu(m_moreMenu);
    m_tabs->addWidget(m_more);
    m_tabs->addStretch();

    auto* content = new QWidget;
    content->setMaximumWidth(c_maxContentWidth);
    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(32, 28, 32, 16);
    column->setSpacing(0);
    column->addLayout(header);
    column->addSpacing(24);
    column->addWidget(m_versions);
    column->addSpacing(26);
    column->addLayout(m_tabs);
    column->addSpacing(14);
    column->addWidget(m_pages, 1);

    auto* centered = new QWidget;
    auto* row = new QHBoxLayout(centered);
    row->setContentsMargins(0, 0, 0, 0);
    row->addStretch(1);
    row->addWidget(content, 1000);
    row->addStretch(1);

    auto* empty = new QWidget;
    auto* emptyLayout = new QVBoxLayout(empty);
    m_emptyText->setAlignment(Qt::AlignCenter);
    m_emptyText->setProperty("role", "hint");
    m_emptyButton->setObjectName("launchButton");
    m_emptyButton->setFixedHeight(38);
    emptyLayout->addStretch();
    emptyLayout->addWidget(m_emptyText);
    emptyLayout->addSpacing(12);
    emptyLayout->addWidget(m_emptyButton, 0, Qt::AlignCenter);
    emptyLayout->addStretch();

    m_root->addWidget(centered);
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
        { "settings", tr("Java and memory") },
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
    const QString wanted = m_current == "console" && !(instance && instance->isRunning()) ? QStringLiteral("mods") : m_current;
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
            selectPage("mods");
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
    }
    updateTabs();
    return true;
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
    if (entry && entry->visible && !entry->visible()) {
        selectPage("mods");
    }
    updateTabs();
}

int InstancePanel::modCount() const
{
    return static_cast<int>(QDir(m_instance->modsRoot()).entryList({ "*.jar", "*.zip", "*.litemod", "*.disabled" }, QDir::Files).size());
}

void InstancePanel::updateTabs()
{
    bool inMenu = false;
    for (const Entry& entry : m_entries) {
        const bool current = entry.id == m_current;
        if (!entry.tab) {
            inMenu |= current;
            if (current) {
                m_more->setText(entry.title);
            }
            continue;
        }
        QString title = entry.title;
        if (entry.id == "mods" && m_instance) {
            if (const int count = modCount(); count > 0) {
                title += QStringLiteral(" %1").arg(count);
            }
        }
        entry.tab->setText(title);
        entry.tab->setChecked(current);
    }
    if (!inMenu) {
        m_more->setText(tr("More"));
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
        m_moreMenu->addAction(entry.title, this, [this, id = entry.id] { selectPage(id); });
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

    if (m_instance->lastLaunch() > 0) {
        const auto date = QDateTime::fromMSecsSinceEpoch(m_instance->lastLaunch()).date();
        const QString duration =
            Time::prettifyDuration(m_instance->totalTimePlayed(), APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool());
        m_played->setText(tr("Played on %1, %2 in total").arg(QLocale().toString(date, QLocale::ShortFormat), duration));
    } else {
        m_played->setText(tr("Not launched yet"));
    }
    updateLaunchButton();
    updateTabs();
    m_versions->refresh();
}

void InstancePanel::paintEvent(QPaintEvent* /*event*/)
{
    SkinFrame::paintBackground(this, "panel");
}
