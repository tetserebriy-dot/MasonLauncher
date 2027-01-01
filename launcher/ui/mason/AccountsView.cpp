// SPDX-License-Identifier: GPL-3.0-only
#include "AccountsView.h"

#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "minecraft/auth/AccountIdentifier.h"
#include "minecraft/auth/AccountList.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/ChooseOfflineNameDialog.h"
#include "ui/dialogs/CustomLoginDialog.h"
#include "ui/dialogs/ElybyLoginDialog.h"
#include "ui/dialogs/MSALoginDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"

namespace {
constexpr int c_startupColumn = 2;
const QString c_startup = QStringLiteral("StartupAccount");

/// Same format as in the settings of an instance
QString identifier(const MinecraftAccountPtr& account)
{
    QString id = QStringLiteral("%1:%2").arg(account->profileId(), account->typeString());
    if (account->accountType() == AccountType::Custom) {
        id += ":" + account->accountData()->authUrl;
    }
    return id;
}

bool isStartup(const MinecraftAccountPtr& account)
{
    return identifier(account) == APPLICATION->settings()->get(c_startup).toString();
}
}  // namespace

AccountsView::AccountsView(QWidget* parent)
    : QWidget(parent), m_accounts(APPLICATION->accounts()), m_list(new QTreeWidget(this)), m_empty(new QLabel(this))
{
    m_list->setColumnCount(3);
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->setIconSize({ 24, 24 });
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setMinimumSectionSize(24);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(c_startupColumn, QHeaderView::ResizeToContents);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this, &AccountsView::showMenu);
    connect(m_list, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int column) {
        if (column != c_startupColumn) {
            m_accounts->setDefaultAccount(m_accounts->at(m_list->indexOfTopLevelItem(item)));
        }
    });
    connect(m_list, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
        if (column == c_startupColumn) {
            const auto account = m_accounts->at(m_list->indexOfTopLevelItem(item));
            APPLICATION->settings()->set(c_startup, item->checkState(column) == Qt::Checked ? identifier(account) : QString());
            // only one profile can be marked, the list is still in use here
            QMetaObject::invokeMethod(this, &AccountsView::fill, Qt::QueuedConnection);
        }
    });

    m_empty->setText(tr("There are no profiles yet"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setProperty("role", "hint");

    auto* kinds = new QMenu(this);
    kinds->addAction("Ely.by", this, [this] { add(ElybyLoginDialog::newAccount(this)); });
    if (APPLICATION->capabilities() & Application::SupportsMSA) {
        kinds->addAction("Microsoft", this, [this] { add(MSALoginDialog::newAccount(this)); });
    }
    kinds->addAction(tr("Offline"), this, &AccountsView::addOffline);
    kinds->addAction(tr("Other auth server..."), this, [this] { add(CustomLoginDialog::newAccount(this)); });
    auto* create = new QPushButton(tr("Add profile"), this);
    create->setAutoDefault(false);
    create->setMenu(kinds);
    create->setProperty("role", "menu");

    auto* bottom = new QHBoxLayout;
    bottom->addWidget(create);
    bottom->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    layout->addWidget(m_list, 1);
    layout->addWidget(m_empty, 1);
    layout->addLayout(bottom);

    // queued, because the list can be changed from a click on it
    connect(m_accounts, &AccountList::listChanged, this, &AccountsView::fill, Qt::QueuedConnection);
    connect(m_accounts, &AccountList::listActivityChanged, this, &AccountsView::fill, Qt::QueuedConnection);
    connect(m_accounts, &AccountList::defaultAccountChanged, this, &AccountsView::fill, Qt::QueuedConnection);
    fill();
}

void AccountsView::applyStartupAccount()
{
    const QString id = APPLICATION->settings()->get(c_startup).toString();
    auto* accounts = APPLICATION->accounts();
    if (const auto found = accounts->findAccountById(AccountIdentifier{ id }); !id.isEmpty() && found.found()) {
        accounts->setDefaultAccount(accounts->at(found.index));
    } else if (!accounts->defaultAccount() && accounts->count() > 0) {
        accounts->setDefaultAccount(accounts->at(0));
    }
}

void AccountsView::showHeader()
{
    m_list->setHeaderLabels({ tr("Profile"), tr("Type"), tr("On start") });
    m_list->setHeaderHidden(false);
}

void AccountsView::fill()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    for (int i = 0; i < m_accounts->count(); i++) {
        const auto account = m_accounts->at(i);
        auto* item = new QTreeWidgetItem(m_list);
        const QPixmap face = account->getFace(24, 24);
        item->setIcon(0, face.isNull() ? QIcon::fromTheme("noaccount") : QIcon(face));
        item->setText(0, account->profileName());

        const auto cell = [this, i](int column) { return m_accounts->data(m_accounts->index(i, column), Qt::DisplayRole).toString(); };
        const auto state = account->accountState();
        const bool broken = state == AccountState::Errored || state == AccountState::Expired || state == AccountState::Disabled ||
                            state == AccountState::Gone;
        const QString type = account->accountType() == AccountType::MSA ? QStringLiteral("Microsoft") : cell(AccountList::TypeColumn);
        item->setText(1, broken ? type + " · " + cell(AccountList::StatusColumn) : type);
        item->setCheckState(c_startupColumn, isStartup(account) ? Qt::Checked : Qt::Unchecked);
        item->setToolTip(c_startupColumn, tr("Use when the launcher starts"));
        item->setForeground(1, palette().placeholderText());
        if (account == m_accounts->defaultAccount()) {
            m_list->setCurrentItem(item);
        }
    }
    m_list->setVisible(m_accounts->count() > 0);
    m_empty->setVisible(m_accounts->count() == 0);
}

void AccountsView::showMenu(const QPoint& position)
{
    auto* item = m_list->itemAt(position);
    if (!item) {
        return;
    }
    const int row = m_list->indexOfTopLevelItem(item);
    const auto account = m_accounts->at(row);
    const bool busy = account->isActive();

    QMenu menu(this);
    menu.addAction(tr("Use now"), this, [this, account] { m_accounts->setDefaultAccount(account); })
        ->setEnabled(account != m_accounts->defaultAccount());
    auto* startup = menu.addAction(tr("Use when the launcher starts"));
    startup->setCheckable(true);
    startup->setChecked(isStartup(account));
    connect(startup, &QAction::toggled, this, [this, account](bool on) {
        APPLICATION->settings()->set(c_startup, on ? identifier(account) : QString());
        fill();
    });
    menu.addSeparator();
    const auto type = account->accountType();
    menu.addAction(tr("Change skin..."), this, [this, account] { changeSkin(account); })
        ->setEnabled(!busy && (type == AccountType::MSA || type == AccountType::Elyby));
    if (type != AccountType::Offline) {
        menu.addAction(tr("Refresh"), this, [this, account] { m_accounts->requestRefresh(account->internalId()); })->setEnabled(!busy);
    }
    menu.addSeparator();
    menu.addAction(tr("Move up"), this, [this, row] { move(row, -1); })->setEnabled(row > 0);
    menu.addAction(tr("Move down"), this, [this, row] { move(row, 1); })->setEnabled(row < m_accounts->count() - 1);
    menu.addSeparator();
    menu.addAction(tr("Delete"), this, [this, row] { remove(row); })->setEnabled(!busy);
    menu.exec(m_list->viewport()->mapToGlobal(position));
}

void AccountsView::add(const MinecraftAccountPtr& account)
{
    if (!account) {
        return;
    }
    m_accounts->addAccount(account);
    // the new profile was added to be used
    m_accounts->setDefaultAccount(account);
}

void AccountsView::addOffline()
{
    ChooseOfflineNameDialog dialog(tr("Player name"), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    if (const auto account = MinecraftAccount::createOffline(dialog.getUsername())) {
        account->login()->start();  // completes here
        add(account);
    }
}

void AccountsView::remove(int row)
{
    const auto account = m_accounts->at(row);
    if (QMessageBox::question(this, tr("Delete profile"), tr("Delete the profile %1 from the launcher?").arg(account->profileName()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    if (isStartup(account)) {
        APPLICATION->settings()->set(c_startup, QString());
    }
    m_accounts->removeAccount(m_accounts->index(row));
    if (!m_accounts->defaultAccount() && m_accounts->count() > 0) {
        m_accounts->setDefaultAccount(m_accounts->at(0));
    }
}

void AccountsView::move(int row, int delta)
{
    m_accounts->moveAccount(m_accounts->index(row), delta);
    fill();
}

void AccountsView::changeSkin(const MinecraftAccountPtr& account)
{
    if (account->accountType() == AccountType::MSA) {
        SkinManageDialog(this, account).exec();
    } else {
        DesktopServices::openUrl(QUrl("https://ely.by/skins"));
    }
}
