// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

#include "meta/VersionList.h"

class MinecraftInstance;
class PackProfile;
class QWidget;

/// Changes of the Minecraft version that keep the mod loader usable.
namespace Mason {

inline const QString MinecraftUid = QStringLiteral("net.minecraft");

/// The enabled loader of the instance or an empty string
QString currentLoader(PackProfile* profile);

/// Whether builds of this loader are made for one version of the game (Forge, NeoForge) or for any (Fabric, Quilt)
bool isBoundToMinecraft(const Meta::VersionList& loaderVersions);

/// Best build of the loader for this version of the game, empty if there is none
QString findLoaderBuild(Meta::VersionList& loaderVersions, const QString& minecraft);

/// Newest version of the game. With a loader, the newest one that the loader supports. Lists must be loaded.
QString findNewestMinecraft(const QString& loaderUid, bool onlyRelease);

/// Load the list of versions with a progress window. With refresh it is checked for updates even if it is loaded.
bool loadVersionList(const QString& uid, QWidget* parent, bool refresh = false);

bool hasMods(const MinecraftInstance* instance);

/// Also drops Java that was picked for the old version
void setMinecraftVersion(MinecraftInstance* instance, const QString& version);

/// For instances that use the latest version: change the game and the loader before a launch.
/// Asks first if there are mods.
void updateToLatest(MinecraftInstance* instance, QWidget* parent);

}  // namespace Mason
