// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QString>

class QMenu;
class QTreeView;

/// Width and order of table columns. Columns fit their content until the user allows to change them in the menu of the header.
/// The layout is common for all instances.
class TableColumns : public QObject {
    Q_OBJECT

   public:
    /// @param id name for the settings
    /// @param stretched the column that takes the free space
    /// @param fixed how many first columns can not be moved
    TableColumns(QTreeView* table, const QString& id, int stretched, int fixed = 0);

    void addActions(QMenu* menu);
    /// For tables without their own header menu
    void showMenuOnHeader();

   private:
    void apply();
    void save();
    void reset();
    /// In a narrow window the main column keeps a readable width and the rest is scrolled
    void fitStretched();
    bool eventFilter(QObject* watched, QEvent* event) override;

    QTreeView* m_table;
    QString m_setting;
    int m_stretched;
    int m_fixed;
    bool m_unlocked = false;
    bool m_applying = false;
};
