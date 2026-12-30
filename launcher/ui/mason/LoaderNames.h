// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QString>

namespace Mason {

struct Loader {
    QString uid;
    QString name;
};

/// Mod loaders offered in the main window, in display order.
inline const QList<Loader>& loaders()
{
    static const QList<Loader> list = {
        { "net.fabricmc.fabric-loader", "Fabric" },
        { "net.neoforged", "NeoForge" },
        { "net.minecraftforge", "Forge" },
        { "org.quiltmc.quilt-loader", "Quilt" },
    };
    return list;
}

inline QString loaderName(const QString& uid)
{
    for (const auto& loader : loaders()) {
        if (loader.uid == uid) {
            return loader.name;
        }
    }
    return {};
}

}  // namespace Mason
