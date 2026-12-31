// SPDX-License-Identifier: GPL-3.0-only
#include "InstanceCardDelegate.h"

#include <QAbstractItemView>
#include <QCursor>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QTextEdit>

#include "Application.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "LoaderNames.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/themes/ThemeManager.h"

namespace {
constexpr int c_iconSize = 32;
constexpr int c_rowPadding = 8;
constexpr int c_tilePadding = 12;
constexpr int c_gap = 10;

QFont subtitleFont(QFont font)
{
    if (font.pixelSize() > 0) {
        return font;  // a pixel font of the theme looks right in one size only
    }
    font.setPointSizeF(qMax(7.0, font.pointSizeF() - 1));
    return font;
}

int textHeight(const QFont& font)
{
    return QFontMetrics(font).height() + QFontMetrics(subtitleFont(font)).height() + 1;
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}
}  // namespace

bool InstanceCardDelegate::isRow(const QStyleOptionViewItem& option)
{
    const auto* view = qobject_cast<const InstanceView*>(option.widget);
    return !view || view->columns() <= 1;
}

QRect InstanceCardDelegate::nameRect(const QStyleOptionViewItem& option)
{
    const int nameHeight = QFontMetrics(option.font).height();
    if (isRow(option)) {
        const int left = c_rowPadding + c_iconSize + c_gap;
        const int top = (option.rect.height() - textHeight(option.font)) / 2;
        return { option.rect.left() + left, option.rect.top() + top, option.rect.width() - left - c_rowPadding, nameHeight };
    }
    return { option.rect.left() + c_tilePadding, option.rect.top() + c_tilePadding + c_iconSize + c_gap,
             option.rect.width() - 2 * c_tilePadding, nameHeight };
}

QString InstanceCardDelegate::subtitle(const MinecraftInstance* instance) const
{
    const QString path = FS::PathCombine(instance->instanceRoot(), "mmc-pack.json");
    const QDateTime modified = QFileInfo(path).lastModified();

    Subtitle& cached = m_subtitles[instance->id()];
    if (cached.modified == modified && !cached.text.isNull()) {
        return cached.text;
    }

    QString version;
    QString loader;
    if (QFile file(path); file.open(QIODevice::ReadOnly)) {
        const QJsonArray components = QJsonDocument::fromJson(file.readAll()).object()["components"].toArray();
        for (const QJsonValue& value : components) {
            const QJsonObject component = value.toObject();
            const QString uid = component["uid"].toString();
            if (uid == "net.minecraft") {
                version = component["version"].toString();
            } else if (const QString name = Mason::loaderName(uid); !name.isEmpty() && !component["disabled"].toBool()) {
                loader = name;
            }
        }
    }

    cached.modified = modified;
    cached.text = loader.isEmpty() ? version : QStringLiteral("%1 · %2").arg(version, loader);
    if (cached.text.isNull()) {
        cached.text = QString("");
    }
    return cached.text;
}

void InstanceCardDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    const auto* instance = static_cast<MinecraftInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());

    const bool selected = opt.state & QStyle::State_Selected;
    bool hovered = false;
    if (const auto* view = qobject_cast<const QAbstractItemView*>(opt.widget)) {
        hovered = view->viewport()->underMouse() && opt.rect.contains(view->viewport()->mapFromGlobal(QCursor::pos()));
    }

    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    const QColor text = opt.palette.color(QPalette::Text);
    if (selected || hovered) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(withAlpha(text, selected ? 26 : 13));
        painter->drawRoundedRect(opt.rect, APPLICATION->themeManager()->skin().cardRadius(),
                                 APPLICATION->themeManager()->skin().cardRadius());
    }

    const bool row = isRow(opt);
    const QPoint iconPos = row ? QPoint(c_rowPadding, (opt.rect.height() - c_iconSize) / 2) : QPoint(c_tilePadding, c_tilePadding);
    opt.icon.paint(painter, QRect(opt.rect.topLeft() + iconPos, QSize(c_iconSize, c_iconSize)));

    const QRect name = nameRect(opt);
    painter->setFont(opt.font);
    painter->setPen(text);
    painter->drawText(name, Qt::AlignLeft | Qt::AlignVCenter,
                      QFontMetrics(opt.font).elidedText(index.data().toString(), Qt::ElideRight, name.width()));

    if (instance) {
        QString sub = subtitle(instance);
        QColor color = withAlpha(text, 150);
        if (instance->isRunning()) {
            sub = tr("Running");
            color = opt.palette.color(QPalette::Highlight);
        } else if (instance->hasCrashed()) {
            sub = tr("Crashed");
            color = opt.palette.color(QPalette::BrightText);
        }
        const QFont font = subtitleFont(opt.font);
        const QFontMetrics metrics(font);
        const QRect rect(name.left(), name.bottom() + 2, name.width(), metrics.height());
        painter->setFont(font);
        painter->setPen(color);
        painter->drawText(rect, Qt::AlignLeft | Qt::AlignVCenter, metrics.elidedText(sub, Qt::ElideRight, rect.width()));
    }
    painter->restore();
}

QSize InstanceCardDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const
{
    // the width comes from the view, which splits the available space between its columns
    if (isRow(option)) {
        return { 100, qMax(c_iconSize, textHeight(option.font)) + 2 * c_rowPadding };
    }
    return { 100, 2 * c_tilePadding + c_iconSize + c_gap + textHeight(option.font) };
}

void InstanceCardDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    ListViewDelegate::setEditorData(editor, index);
    if (auto* edit = qobject_cast<QTextEdit*>(editor)) {
        edit->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    }
}

void InstanceCardDelegate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const
{
    editor->setGeometry(nameRect(option).adjusted(-4, -6, 4, 6));
}
