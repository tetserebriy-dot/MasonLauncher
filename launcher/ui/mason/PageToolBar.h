// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

namespace Mason {

/// Replaces the long side toolbar of an instance page with a row above the list:
/// the main actions are visible, the rest is only in the context menu of the page.
/// Pages without such a toolbar are left as they are.
void compactPageToolBar(QWidget* page);

}  // namespace Mason
