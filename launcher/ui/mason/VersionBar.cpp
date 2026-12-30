// SPDX-License-Identifier: GPL-3.0-only
#include "VersionBar.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDir>
#include <QGridLayout>
#include <QLabel>
#include <QWheelEvent>
#include <algorithm>

#include "Application.h"
#include "LoaderNames.h"
#include "Version.h"
#include "meta/Index.h"
#include "meta/VersionList.h"
#include "minecraft/Component.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/InstallLoaderDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/VersionSelectDialog.h"

namespace {
const QString c_minecraft = QStringLiteral("net.minecraft");
const QString c_latestRelease = QStringLiteral("latest:release");
const QString c_latestAny = QStringLiteral("latest:any");
const QString c_other = QStringLiteral("other");

/// Scrolling over the window must never change the version of an instance.
class CalmComboBox : public QComboBox {
   public:
    using QComboBox::QComboBox;

   protected:
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

QComboBox* createCombo(int width, QWidget* parent)
{
    auto* combo = new CalmComboBox(parent);
    combo->setFixedWidth(width);
    combo->setMaxVisibleItems(16);
    return combo;
}

bool requiresMinecraft(const Meta::Version::Ptr& version)
{
    return std::ranges::any_of(version->requiredSet(), [](const Meta::Require& req) { return req.uid == c_minecraft; });
}
}  // namespace

VersionBar::VersionBar(QWidget* parent)
    : QWidget(parent)
    , m_versionLabel(new QLabel(this))
    , m_loaderLabel(new QLabel(this))
    , m_version(createCombo(230, this))
    , m_loader(createCombo(170, this))
    , m_notice(new QLabel(this))
{
    m_versionLabel->setProperty("role", "hint");
    m_loaderLabel->setProperty("role", "hint");
    m_versionLabel->setBuddy(m_version);
    m_loaderLabel->setBuddy(m_loader);
    m_version->view()->setMinimumWidth(290);
    m_notice->setProperty("role", "notice");
    m_notice->setWordWrap(true);
    m_notice->hide();

    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(20);
    layout->setVerticalSpacing(6);
    layout->addWidget(m_versionLabel, 0, 0);
    layout->addWidget(m_loaderLabel, 0, 1);
    layout->addWidget(m_version, 1, 0);
    layout->addWidget(m_loader, 1, 1);
    layout->addWidget(m_notice, 2, 0, 1, 3);
    layout->setColumnStretch(2, 1);

    connect(m_version, &QComboBox::activated, this, &VersionBar::versionPicked);
    connect(m_loader, &QComboBox::activated, this, &VersionBar::loaderPicked);
    connect(m_notice, &QLabel::linkActivated, this, [this](const QString& link) {
        if (link == "revert") {
            revert();
        } else {
            m_previous.reset();
            updateNotice();
        }
    });
    retranslate();
}

void VersionBar::retranslate()
{
    m_versionLabel->setText(tr("Version"));
    m_loaderLabel->setText(tr("Mod loader"));
    refresh();
}

void VersionBar::setInstance(MinecraftInstance* instance)
{
    if (m_instance != instance) {
        m_instance = instance;
        m_previous.reset();
        m_busy = false;
    }
    refresh();
    loadVersions();
}

PackProfile* VersionBar::profile() const
{
    return m_instance->getPackProfile();
}

VersionBar::State VersionBar::currentState() const
{
    State state;
    state.minecraft = profile()->getComponentVersion(c_minecraft);
    for (const auto& loader : Mason::loaders()) {
        const auto component = profile()->getComponent(loader.uid);
        if (component && component->isEnabled()) {
            state.loaderUid = loader.uid;
            state.loaderVersion = profile()->getComponentVersion(loader.uid);
            break;
        }
    }
    state.latest = m_instance->settings()->get("UseLatestMinecraftVersion").toBool();
    state.latestType = m_instance->settings()->get("UseLatestMinecraftVersionType").toString();
    return state;
}

void VersionBar::refresh()
{
    const bool editable = m_instance && !m_instance->isRunning() && !m_busy;
    m_version->setEnabled(editable);
    m_loader->setEnabled(editable);
    if (!m_instance) {
        m_version->clear();
        m_loader->clear();
        m_notice->hide();
        return;
    }
    fillVersions();
    fillLoaders();
    updateNotice();
}

void VersionBar::loadVersions()
{
    const auto list = APPLICATION->metadataIndex()->get(c_minecraft);
    if (!m_instance || !list || list->isLoaded() || (m_loadTask && m_loadTask->isRunning())) {
        return;
    }
    m_loadTask = list->getLoadTask();
    if (!m_loadTask) {
        return;
    }
    connect(m_loadTask.get(), &Task::succeeded, this, [this] {
        if (m_instance) {
            fillVersions();
        }
    });
    if (!m_loadTask->isRunning()) {
        m_loadTask->start();
    }
}

void VersionBar::fillVersions()
{
    const State state = currentState();
    m_version->clear();

    const auto list = APPLICATION->metadataIndex()->get(c_minecraft);
    const bool loaded = list && list->isLoaded();
    const auto addLatest = [&](const QString& title, const QString& id, bool onlyRelease) {
        const auto latest = loaded ? list->getLatest(onlyRelease) : nullptr;
        m_version->addItem(latest ? QStringLiteral("%1 (%2)").arg(title, latest->descriptor()) : title, id);
    };
    addLatest(tr("Latest release"), c_latestRelease, true);
    addLatest(tr("Latest with snapshots"), c_latestAny, false);
    m_version->insertSeparator(m_version->count());

    bool currentListed = false;
    if (loaded) {
        // versions used by instances are loaded first and break the order of the list
        auto versions = list->versions();
        std::ranges::stable_sort(versions, [](const auto& a, const auto& b) { return a->rawTime() > b->rawTime(); });
        for (const auto& version : versions) {
            const bool current = version->descriptor() == state.minecraft;
            if (current || version->type() == "release") {
                m_version->addItem(version->descriptor(), version->descriptor());
                currentListed |= current;
            }
        }
    }
    if (!currentListed && !state.minecraft.isEmpty()) {
        m_version->insertItem(3, state.minecraft, state.minecraft);
    }
    m_version->insertSeparator(m_version->count());
    m_version->addItem(tr("Snapshots and older..."), c_other);

    QString current = state.minecraft;
    if (state.latest) {
        current = state.latestType == "release" ? c_latestRelease : c_latestAny;
    }
    m_version->setCurrentIndex(m_version->findData(current));
}

void VersionBar::fillLoaders()
{
    const State state = currentState();
    m_loader->clear();
    m_loader->addItem(tr("No mods"), QString());
    for (const auto& loader : Mason::loaders()) {
        m_loader->addItem(loader.name, loader.uid);
        if (loader.uid == state.loaderUid) {
            m_loader->setItemText(m_loader->count() - 1, QStringLiteral("%1 %2").arg(loader.name, state.loaderVersion));
        }
    }
    m_loader->insertSeparator(m_loader->count());
    m_loader->addItem(tr("Choose build..."), c_other);
    m_loader->setCurrentIndex(m_loader->findData(state.loaderUid));
}

void VersionBar::updateNotice()
{
    const State state = currentState();
    QString text;
    if (m_previous) {
        text = tr("Installed mods may not work with this version.") +
               QStringLiteral(" &nbsp;<a href=\"revert\">%1</a> &nbsp; <a href=\"hide\">%2</a>").arg(tr("Undo"), tr("Hide"));
    } else if (state.latest && !state.loaderUid.isEmpty()) {
        text = tr("The game updates itself on launch, but %1 and mods do not. They may stop working after an update.")
                   .arg(Mason::loaderName(state.loaderUid));
    }
    m_notice->setText(text);
    m_notice->setVisible(!text.isEmpty());
}

bool VersionBar::hasMods() const
{
    return !QDir(m_instance->modsRoot()).entryList({ "*.jar", "*.zip", "*.disabled" }, QDir::Files).isEmpty();
}

void VersionBar::applyChanges()
{
    profile()->saveNow();
    profile()->resolve(Net::Mode::Online);

    const auto task = profile()->getCurrentTask();
    m_busy = task && task->isRunning();
    if (m_busy) {
        // components report their old versions until the task is finished
        connect(
            task.get(), &Task::finished, this,
            [this, instance = m_instance] {
                if (instance && instance == m_instance) {
                    m_busy = false;
                    refresh();
                    emit changed();
                }
            },
            Qt::QueuedConnection);
    }
}

void VersionBar::finishChange(const State& before)
{
    const State after = currentState();
    applyChanges();
    if (hasMods() && (before.minecraft != after.minecraft || before.loaderUid != after.loaderUid)) {
        m_previous = before;
    }
    refresh();
    emit changed();
}

void VersionBar::setMinecraftVersion(const QString& version)
{
    // a Java that was picked for the old version may not suit the new one
    auto* settings = m_instance->settings();
    if (APPLICATION->settings()->get("AutomaticJavaSwitch").toBool() && settings->get("AutomaticJava").toBool() &&
        settings->get("OverrideJavaLocation").toBool()) {
        settings->set("OverrideJavaLocation", false);
        settings->set("JavaPath", "");
    }
    profile()->setComponentVersion(c_minecraft, version, true);
}

void VersionBar::versionPicked(int index)
{
    const QString picked = m_version->itemData(index).toString();
    const State before = currentState();
    const auto list = APPLICATION->metadataIndex()->get(c_minecraft);

    const bool latest = picked == c_latestRelease || picked == c_latestAny;
    QString version = picked;
    if (latest) {
        // without the list the version is updated on the next launch
        const auto newest = list->isLoaded() ? list->getLatest(picked == c_latestRelease) : nullptr;
        version = newest ? newest->descriptor() : before.minecraft;
    } else if (picked == c_other) {
        VersionSelectDialog dialog(list.get(), tr("Minecraft version"), this);
        dialog.setCurrentVersion(before.minecraft);
        if (dialog.exec() != QDialog::Accepted || !dialog.selectedVersion()) {
            refresh();
            return;
        }
        version = dialog.selectedVersion()->descriptor();
    }

    m_instance->settings()->set("UseLatestMinecraftVersion", latest);
    if (latest) {
        m_instance->settings()->set("UseLatestMinecraftVersionType", picked == c_latestRelease ? "release" : "any");
    }
    if (version != before.minecraft) {
        setMinecraftVersion(version);
        if (!matchLoader()) {
            m_previous = before;
            revert();
            return;
        }
    }
    finishChange(before);
}

void VersionBar::loaderPicked(int index)
{
    const QString picked = m_loader->itemData(index).toString();
    const State before = currentState();

    if (picked == c_other) {
        InstallLoaderDialog dialog(profile(), before.loaderUid, this);
        dialog.exec();
    } else if (picked == before.loaderUid) {
        return;
    } else if (!installLoader(picked)) {
        refresh();
        return;
    }
    finishChange(before);
}

void VersionBar::revert()
{
    if (!m_previous) {
        return;
    }
    const State state = *m_previous;
    m_previous.reset();

    m_instance->settings()->set("UseLatestMinecraftVersion", state.latest);
    m_instance->settings()->set("UseLatestMinecraftVersionType", state.latestType);
    if (state.minecraft != currentState().minecraft) {
        setMinecraftVersion(state.minecraft);
    }
    removeLoaders(state.loaderUid);
    if (!state.loaderUid.isEmpty()) {
        profile()->setComponentVersion(state.loaderUid, state.loaderVersion);
    }
    applyChanges();
    refresh();
    emit changed();
}

void VersionBar::removeLoaders(const QString& exceptUid)
{
    for (const auto& loader : Mason::loaders()) {
        if (loader.uid != exceptUid && profile()->getComponent(loader.uid)) {
            profile()->remove(loader.uid);
        }
    }
}

bool VersionBar::matchLoader()
{
    const State state = currentState();
    if (state.loaderUid.isEmpty()) {
        return true;
    }
    const auto list = APPLICATION->metadataIndex()->get(state.loaderUid);
    const auto installed = list && list->isLoaded() ? list->getVersion(state.loaderVersion) : nullptr;
    if (installed && !requiresMinecraft(installed)) {
        return true;  // Fabric and Quilt loaders do not depend on the game version
    }
    return installLoader(state.loaderUid);
}

bool VersionBar::installLoader(const QString& uid)
{
    if (uid.isEmpty()) {
        removeLoaders();
        return true;
    }

    const QString name = Mason::loaderName(uid);
    const auto list = APPLICATION->metadataIndex()->get(uid);
    if (!list->isLoaded()) {
        ProgressDialog progress(this);
        const auto task = list->getLoadTask();
        progress.execWithTask(task.get());
    }
    if (!list->isLoaded() || list->count() == 0) {
        CustomMessageBox::selectable(this, name, tr("Could not get the list of %1 versions. Check your internet connection.").arg(name),
                                     QMessageBox::Warning)
            ->exec();
        return false;
    }

    const QString minecraft = profile()->getComponentVersion(c_minecraft);
    QString version;
    if (requiresMinecraft(list->versions().first())) {
        auto match = list->getRecommendedForParent(c_minecraft, minecraft);
        if (!match) {
            match = list->getLatestForParent(c_minecraft, minecraft);
        }
        version = match ? match->descriptor() : QString();
    } else if (!minecraft.startsWith("1.") || Version(minecraft) >= Version("1.14")) {
        const auto recommended = list->getRecommended();
        version = recommended ? recommended->descriptor() : list->versions().first()->descriptor();
    }
    if (version.isEmpty()) {
        CustomMessageBox::selectable(this, name, tr("There is no %1 for Minecraft %2. Nothing was changed.").arg(name, minecraft),
                                     QMessageBox::Information)
            ->exec();
        return false;
    }

    removeLoaders(uid);
    profile()->setComponentVersion(uid, version);
    if (const auto component = profile()->getComponent(uid)) {
        component->setEnabled(true);
    }
    return true;
}
