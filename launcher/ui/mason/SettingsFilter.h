// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

/// Settings that are rarely needed are hidden until the user asks for them. Their values keep working.
namespace Mason {

bool showsAdvancedSettings();

/// Hides or shows rare settings of a page. Pages are regular ones, so the settings are found by name.
void filterSettings(QWidget* page);

}  // namespace Mason
