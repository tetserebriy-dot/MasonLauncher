// SPDX-License-Identifier: GPL-3.0-only
#include "VersionBar.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QLabel>
#include <QStylePainter>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>

#include "Application.h"
#include "GameVersion.h"
#include "LoaderNames.h"
#include "meta/Index.h"
#include "meta/VersionList.h"
#include "minecraft/Component.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/InstallLoaderDialog.h"
#include "ui/dialogs/VersionSelectDialog.h"

namespace {
const QString& c_minecraft = Mason::MinecraftUid;
const QString c_latestRelease = QStringLiteral("latest:release");
const QString c_latestAny = QStringLiteral("latest:any");
const QString c_other = QStringLiteral("other");

/// Scrolling over the window must never change the version of an instance.
class CalmComboBox : public QComboBox {
   public:
    using QComboBox::QComboBox;

    /// Text of the closed list, if the selected item is too long for it
    void setShortText(const QString& text)
    {
        m_shortText = text;
        update();
    }

   protected:
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QStylePainter painter(this);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        if (!m_shortText.isEmpty()) {
            option.currentText = m_shortText;
        }
        const auto area = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
        option.currentText = option.fontMetrics.elidedText(option.currentText, Qt::ElideRight, area.width() - 4);
        painter.drawComplexControl(QStyle::CC_ComboBox, option);
        painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    }

   private:
    QString m_shortText;
};

CalmComboBox* createCombo(QWidget* parent)
{
    auto* combo = new CalmComboBox(parent);
    // versions can be long, they must not widen the column
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(8);
    combo->setMaxVisibleItems(16);
    return combo;
}
}  // namespace

VersionBar::VersionBar(QWidget* parent)
    : QWidget(parent)
    , m_versionLabel(new QLabel(this))
    , m_loaderLabel(new QLabel(this))
    , m_version(createCombo(this))
    , m_loader(createCombo(this))
    , m_notice(new QLabel(this))
{
    m_versionLabel->setProperty("role", "hint");
    m_loaderLabel->setProperty("role", "hint");
    m_versionLabel->setBuddy(m_version);
    m_loaderLabel->setBuddy(m_loader);
    m_version->view()->setMinimumWidth(290);
    m_loader->view()->setMinimumWidth(200);
    m_notice->setProperty("role", "notice");
    m_notice->setWordWrap(true);
    m_notice->hide();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(5);
    layout->addWidget(m_versionLabel);
    layout->addWidget(m_version);
    layout->addSpacing(8);
    layout->addWidget(m_loaderLabel);
    layout->addWidget(m_loader);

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
    state.loaderUid = Mason::currentLoader(profile());
    if (!state.loaderUid.isEmpty()) {
        state.loaderVersion = profile()->getComponentVersion(state.loaderUid);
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
        // the selected one shows what is installed, it can be behind the newest version because of the loader or mods
        const bool selected = state.latest && onlyRelease == (state.latestType == "release");
        const QString version = selected ? state.minecraft : Mason::findNewestMinecraft(state.loaderUid, onlyRelease);
        m_version->addItem(version.isEmpty() ? title : QStringLiteral("%1 (%2)").arg(title, version), id);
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
    static_cast<CalmComboBox*>(m_version)->setShortText(state.latest ? tr("%1 (auto)").arg(state.minecraft) : QString());

    QString hint = m_version->currentText();
    if (state.latest && !state.loaderUid.isEmpty()) {
        hint += "\n" +
                tr("The game updates itself on launch as soon as %1 supports the new version. If there are mods, you will be asked first.")
                    .arg(Mason::loaderName(state.loaderUid));
    }
    m_version->setToolTip(hint);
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
    QString text;
    if (m_previous) {
        text = tr("Installed mods may not work with this version.") +
               QStringLiteral(" &nbsp;<a href=\"revert\">%1</a> &nbsp; <a href=\"hide\">%2</a>").arg(tr("Undo"), tr("Hide"));
    }
    m_notice->setText(text);
    m_notice->setVisible(!text.isEmpty());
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
    if (Mason::hasMods(m_instance) && (before.minecraft != after.minecraft || before.loaderUid != after.loaderUid)) {
        m_previous = before;
    }
    refresh();
    emit changed();
}

void VersionBar::versionPicked(int index)
{
    const QString picked = m_version->itemData(index).toString();
    const State before = currentState();
    const auto list = APPLICATION->metadataIndex()->get(c_minecraft);

    const bool latest = picked == c_latestRelease || picked == c_latestAny;
    QString version = picked;
    if (latest) {
        // without a loaded list the version is updated on the next launch
        if (!before.loaderUid.isEmpty()) {
            Mason::loadVersionList(before.loaderUid, this);
        }
        const QString newest = Mason::findNewestMinecraft(before.loaderUid, picked == c_latestRelease);
        version = newest.isEmpty() ? before.minecraft : newest;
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
        m_instance->settings()->set("SkippedMinecraftVersion", "");
    }
    if (version != before.minecraft) {
        Mason::setMinecraftVersion(m_instance, version);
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
        Mason::setMinecraftVersion(m_instance, state.minecraft);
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
    if (installed && !Mason::isBoundToMinecraft(*list)) {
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
    if (!Mason::loadVersionList(uid, this)) {
        CustomMessageBox::selectable(this, name, tr("Could not get the list of %1 versions. Check your internet connection.").arg(name),
                                     QMessageBox::Warning)
            ->exec();
        return false;
    }

    const QString minecraft = profile()->getComponentVersion(c_minecraft);
    const QString version = Mason::findLoaderBuild(*list, minecraft);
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
