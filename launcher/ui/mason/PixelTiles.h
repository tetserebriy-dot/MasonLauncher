// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

class ThemeSkin;

/// Draws button tiles for a pixel theme from its colors: outline, light and dark edges, light noise.
/// The style sheet takes them as "theme:tile-*.png", so a theme can have own files with these names.
void writePixelTiles(const ThemeSkin& skin, const QString& folder);
