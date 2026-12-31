// SPDX-License-Identifier: GPL-3.0-only
#include "TableColumns.h"

#include <QEvent>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QTimer>
#include <QTreeView>

#include "Application.h"
#include "settings/SettingsObject.h"

namespace {
constexpr int c_minimumStretched = 190;
}  // namespace

TableColumns::TableColumns(QTreeView* table, const QString& id, int stretched, int fixed)
    : QObject(table), m_table(table), m_setting(QStringLiteral("UI/%1/TableLayout").arg(id)), m_stretched(stretched), m_fixed(fixed)
{
    APPLICATION->settings()->getOrRegisterSetting(m_setting, "");
    auto* header = m_table->header();
    header->setStretchLastSection(false);
    header->setResizeContentsPrecision(200);
    m_table->viewport()->installEventFilter(this);
    connect(header, &QHeaderView::sectionResized, this, [this](int logical) {
        if (logical != m_stretched) {
            fitStretched();
        }
        save();
    });
    connect(header, &QHeaderView::sectionMoved, this, [this, header](int /*logical*/, int from, int to) {
        if (!m_applying && (from < m_fixed || to < m_fixed)) {
            m_applying = true;
            header->moveSection(to, from);
            m_applying = false;
        }
        save();
    });
    apply();
}

void TableColumns::apply()
{
    m_applying = true;
    auto* header = m_table->header();
    const auto layout = QJsonDocument::fromJson(APPLICATION->settings()->get(m_setting).toString().toUtf8()).object();
    m_unlocked = layout["unlocked"].toBool();
    const auto order = layout["order"].toArray();
    const auto widths = layout["widths"].toArray();
    const bool known = order.size() == header->count() && widths.size() == header->count();

    header->setSectionsMovable(m_unlocked);
    for (int i = 0; i < header->count(); i++) {
        const int width = known ? widths[i].toInt() : 0;
        if (i == m_stretched) {
            header->setSectionResizeMode(i, QHeaderView::Stretch);
        } else if (i < m_fixed || (width <= 0 && !m_unlocked)) {
            header->setSectionResizeMode(i, QHeaderView::ResizeToContents);
        } else {
            if (width <= 0) {
                m_table->resizeColumnToContents(i);
            }
            header->setSectionResizeMode(i, m_unlocked ? QHeaderView::Interactive : QHeaderView::Fixed);
            if (width > 0) {
                header->resizeSection(i, width);
            }
        }
        header->moveSection(header->visualIndex(known ? order[i].toInt() : i), i);
    }
    m_applying = false;
    fitStretched();
}

void TableColumns::fitStretched()
{
    if (m_applying) {
        return;
    }
    auto* header = m_table->header();
    int others = 0;
    for (int i = 0; i < header->count(); i++) {
        if (i != m_stretched && !header->isSectionHidden(i)) {
            others += header->sectionSize(i);
        }
    }
    const bool narrow = m_table->viewport()->width() - others < c_minimumStretched;
    m_applying = true;
    if (narrow) {
        header->setSectionResizeMode(m_stretched, QHeaderView::Fixed);
        header->resizeSection(m_stretched, c_minimumStretched);
    } else {
        header->setSectionResizeMode(m_stretched, QHeaderView::Stretch);
    }
    m_applying = false;
}

bool TableColumns::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Resize) {
        fitStretched();
    }
    return QObject::eventFilter(watched, event);
}

void TableColumns::save()
{
    if (m_applying || !m_unlocked) {
        return;
    }
    const auto* header = m_table->header();
    const auto old = QJsonDocument::fromJson(APPLICATION->settings()->get(m_setting).toString().toUtf8()).object()["widths"].toArray();
    QJsonArray order;
    QJsonArray widths;
    for (int i = 0; i < header->count(); i++) {
        order.append(header->logicalIndex(i));
        // a hidden column has no width, keep the one that it had
        widths.append(header->isSectionHidden(i) ? old.at(i).toInt() : header->sectionSize(i));
    }
    const QJsonObject layout{ { "unlocked", m_unlocked }, { "order", order }, { "widths", widths } };
    APPLICATION->settings()->set(m_setting, QString::fromUtf8(QJsonDocument(layout).toJson(QJsonDocument::Compact)));
}

void TableColumns::reset()
{
    const QJsonObject layout{ { "unlocked", m_unlocked } };
    APPLICATION->settings()->set(m_setting, QString::fromUtf8(QJsonDocument(layout).toJson(QJsonDocument::Compact)));
    apply();
}

void TableColumns::addActions(QMenu* menu)
{
    auto* unlock = menu->addAction(tr("Change width and order with the mouse"));
    unlock->setCheckable(true);
    unlock->setChecked(m_unlocked);
    connect(unlock, &QAction::toggled, this, [this](bool on) {
        auto layout = QJsonDocument::fromJson(APPLICATION->settings()->get(m_setting).toString().toUtf8()).object();
        layout["unlocked"] = on;
        APPLICATION->settings()->set(m_setting, QString::fromUtf8(QJsonDocument(layout).toJson(QJsonDocument::Compact)));
        apply();
    });
    menu->addAction(tr("Reset width and order"), this, &TableColumns::reset);
}

void TableColumns::showMenuOnHeader()
{
    auto* header = m_table->header();
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QWidget::customContextMenuRequested, this, [this, header](const QPoint& position) {
        QMenu menu(m_table);
        addActions(&menu);
        menu.exec(header->mapToGlobal(position));
    });
}
