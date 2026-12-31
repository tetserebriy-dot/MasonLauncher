// SPDX-License-Identifier: GPL-3.0-only
#include "GameVersion.h"

#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>
#include <QPushButton>
#include <algorithm>

#include "Application.h"
#include "LoaderNames.h"
#include "Version.h"
#include "meta/Index.h"
#include "minecraft/Component.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/dialogs/ProgressDialog.h"

namespace Mason {

QString currentLoader(PackProfile* profile)
{
    for (const auto& loader : loaders()) {
        const auto component = profile->getComponent(loader.uid);
        if (component && component->isEnabled()) {
            return loader.uid;
        }
    }
    return {};
}

bool isBoundToMinecraft(const Meta::VersionList& loaderVersions)
{
    const auto versions = loaderVersions.versions();
    return !versions.isEmpty() &&
           std::ranges::any_of(versions.first()->requiredSet(), [](const Meta::Require& require) { return require.uid == MinecraftUid; });
}

QString findLoaderBuild(Meta::VersionList& loaderVersions, const QString& minecraft)
{
    if (loaderVersions.count() == 0) {
        return {};
    }
    if (isBoundToMinecraft(loaderVersions)) {
        auto match = loaderVersions.getRecommendedForParent(MinecraftUid, minecraft);
        if (!match) {
            match = loaderVersions.getLatestForParent(MinecraftUid, minecraft);
        }
        return match ? match->descriptor() : QString();
    }
    if (minecraft.startsWith("1.") && Version(minecraft) < Version("1.14")) {
        return {};
    }
    const auto recommended = loaderVersions.getRecommended();
    return recommended ? recommended->descriptor() : loaderVersions.versions().first()->descriptor();
}

QString findNewestMinecraft(const QString& loaderUid, bool onlyRelease)
{
    const auto game = APPLICATION->metadataIndex()->get(MinecraftUid);
    if (!game->isLoaded()) {
        return {};
    }
    auto versions = game->versions();
    std::ranges::stable_sort(versions, [](const auto& a, const auto& b) { return a->rawTime() > b->rawTime(); });
    const auto loader = loaderUid.isEmpty() ? nullptr : APPLICATION->metadataIndex()->get(loaderUid);
    if (loader && !loader->isLoaded()) {
        return {};
    }
    for (const auto& version : versions) {
        const bool suitable = version->type() == "release" || (!onlyRelease && version->type() == "snapshot");
        if (suitable && (!loader || !findLoaderBuild(*loader, version->descriptor()).isEmpty())) {
            return version->descriptor();
        }
    }
    return {};
}

bool loadVersionList(const QString& uid, QWidget* parent, bool refresh)
{
    const auto list = APPLICATION->metadataIndex()->get(uid);
    if (refresh || !list->isLoaded()) {
        ProgressDialog progress(parent);
        const auto task = list->getLoadTask();
        progress.execWithTask(task.get());
    }
    return list->isLoaded() && list->count() > 0;
}

bool hasMods(const MinecraftInstance* instance)
{
    return !QDir(instance->modsRoot()).entryList({ "*.jar", "*.zip", "*.disabled" }, QDir::Files).isEmpty();
}

void setMinecraftVersion(MinecraftInstance* instance, const QString& version)
{
    auto* settings = instance->settings();
    if (APPLICATION->settings()->get("AutomaticJavaSwitch").toBool() && settings->get("AutomaticJava").toBool() &&
        settings->get("OverrideJavaLocation").toBool()) {
        settings->set("OverrideJavaLocation", false);
        settings->set("JavaPath", "");
    }
    instance->getPackProfile()->setComponentVersion(MinecraftUid, version, true);
}

void updateToLatest(MinecraftInstance* instance, QWidget* parent)
{
    auto* settings = instance->settings();
    if (!settings->get("UseLatestMinecraftVersion").toBool()) {
        return;
    }
    auto* profile = instance->getPackProfile();
    if (const auto result = profile->reload(Net::Mode::Offline); !result) {
        qWarning() << "Not updating" << instance->name() << result.error();
        return;
    }

    const QString loader = currentLoader(profile);
    if (!loadVersionList(MinecraftUid, parent, true) || (!loader.isEmpty() && !loadVersionList(loader, parent, true))) {
        return;  // no network, play what is installed
    }
    const QString current = profile->getComponentVersion(MinecraftUid);
    const QString newest = findNewestMinecraft(loader, settings->get("UseLatestMinecraftVersionType").toString() == "release");
    if (newest.isEmpty() || newest == current || newest == settings->get("SkippedMinecraftVersion").toString()) {
        return;
    }

    if (hasMods(instance)) {
        QMessageBox question(parent);
        question.setIcon(QMessageBox::Question);
        question.setWindowTitle(QCoreApplication::translate("GameVersion", "Minecraft %1 is out").arg(newest));
        question.setText(QCoreApplication::translate("GameVersion",
                                                     "This instance has mods for %1. They may not work with %2 until you update them too.")
                             .arg(current, newest));
        const auto* update = question.addButton(QCoreApplication::translate("GameVersion", "Update"), QMessageBox::AcceptRole);
        auto* stay = question.addButton(QCoreApplication::translate("GameVersion", "Stay on %1").arg(current), QMessageBox::RejectRole);
        question.setDefaultButton(stay);
        question.setEscapeButton(stay);
        question.exec();
        if (question.clickedButton() != update) {
            settings->set("SkippedMinecraftVersion", newest);
            return;
        }
    }

    setMinecraftVersion(instance, newest);
    if (!loader.isEmpty()) {
        profile->setComponentVersion(loader, findLoaderBuild(*APPLICATION->metadataIndex()->get(loader), newest));
    }
    profile->saveNow();
}

}  // namespace Mason
