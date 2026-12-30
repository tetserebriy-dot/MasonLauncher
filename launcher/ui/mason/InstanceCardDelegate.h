// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDateTime>
#include <QHash>

#include "ui/instanceview/InstanceDelegate.h"

class MinecraftInstance;

/// Draws instances as cards: a row when the list has one column, a tile when it has two or three.
class InstanceCardDelegate : public ListViewDelegate {
    Q_OBJECT

   public:
    explicit InstanceCardDelegate(QObject* parent = nullptr) : ListViewDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

   private:
    struct Subtitle {
        QDateTime modified;
        QString text;
    };

    static bool isRow(const QStyleOptionViewItem& option);
    static QRect nameRect(const QStyleOptionViewItem& option);
    /// "1.21.1 · NeoForge". Reads the pack file directly, because loading a full profile for every card is slow.
    QString subtitle(const MinecraftInstance* instance) const;

    mutable QHash<QString, Subtitle> m_subtitles;
};
