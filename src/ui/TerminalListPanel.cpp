#include "TerminalListPanel.h"
#include <QHBoxLayout>
#include <QMenu>
#include <QColor>
#include <QSet>

TerminalListPanel::TerminalListPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void TerminalListPanel::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    m_titleLabel = new QLabel("Sessions");
    m_titleLabel->setStyleSheet("font-weight: bold; padding: 4px; color: #ccc;");
    mainLayout->addWidget(m_titleLabel);

    m_list = new QListWidget();
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    mainLayout->addWidget(m_list);

    // Buttons
    auto *btnLayout = new QHBoxLayout();
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->setSpacing(4);

    m_newBtn = new QPushButton("+ New");
    m_newBtn->setToolTip("New Session");
    btnLayout->addWidget(m_newBtn);

    m_duplicateBtn = new QPushButton("Clone");
    m_duplicateBtn->setToolTip("Duplicate Session");
    btnLayout->addWidget(m_duplicateBtn);

    m_reconnectBtn = new QPushButton("Re");
    m_reconnectBtn->setToolTip("Reconnect");
    btnLayout->addWidget(m_reconnectBtn);

    mainLayout->addLayout(btnLayout);
    setLayout(mainLayout);

    // Connections
    connect(m_list, &QListWidget::itemClicked, this, &TerminalListPanel::onItemClicked);
    connect(m_list, &QListWidget::itemDoubleClicked, this, &TerminalListPanel::onItemDoubleClicked);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &TerminalListPanel::onContextMenu);
    connect(m_newBtn, &QPushButton::clicked, this, &TerminalListPanel::onNewSession);
    connect(m_duplicateBtn, &QPushButton::clicked, [this]() {
        auto *item = m_list->currentItem();
        if (item) {
            if (isSavedItem(item)) {
                emit cloneSessionRequested(sessionIdForItem(item));
            } else {
                emit duplicateSessionRequested(terminalForItem(item));
            }
        }
    });
    connect(m_reconnectBtn, &QPushButton::clicked, [this]() {
        auto *item = m_list->currentItem();
        if (!item) {
            return;
        }
        if (isSavedItem(item)) {
            if (TerminalWidget *terminal = terminalForItem(item)) {
                if (m_sessionManager) {
                    m_sessionManager->reconnectSession(terminal);
                }
            } else {
                emit connectSessionRequested(sessionIdForItem(item));
            }
        } else if (TerminalWidget *terminal = terminalForItem(item)) {
            if (m_sessionManager) {
                m_sessionManager->reconnectSession(terminal);
            }
        }
    });
}

void TerminalListPanel::setSessionManager(SessionManager *mgr)
{
    if (m_sessionManager == mgr) {
        return;
    }
    m_sessionManager = mgr;
    if (mgr) {
        connect(mgr, &SessionManager::sessionListChanged, this, &TerminalListPanel::updateList);
        connect(CommandManager::instance(), &CommandManager::sessionsChanged,
                this, &TerminalListPanel::updateList);
        connect(mgr, &SessionManager::sessionCreated, this, [this](TerminalWidget *terminal) {
            connect(terminal, &TerminalWidget::connectionStateChanged,
                    this, &TerminalListPanel::updateList, Qt::UniqueConnection);
            updateList();
        });
        for (TerminalWidget *terminal : mgr->allTerminals()) {
            connect(terminal, &TerminalWidget::connectionStateChanged,
                    this, &TerminalListPanel::updateList, Qt::UniqueConnection);
        }
        updateList();
    }
}

void TerminalListPanel::refresh()
{
    updateList();
}

void TerminalListPanel::updateList()
{
    m_list->clear();
    if (!m_sessionManager) return;

    const auto terminals = m_sessionManager->allTerminals();
    const auto savedSessions = CommandManager::instance()->getSessions();
    QSet<QString> savedIds;
    for (const auto &session : savedSessions) {
        savedIds.insert(session.id);
        TerminalWidget *terminal = m_sessionManager->findTerminalBySessionId(session.id);
        auto *item = new QListWidgetItem(m_list);
        const QString label = session.name.isEmpty()
            ? QString("%1@%2").arg(session.username, session.host)
            : session.name;

        const QString statusIcon = terminal && terminal->isConnected() ? "● " : "○ ";
        item->setText(statusIcon + label);
        item->setData(Qt::UserRole, session.id);
        item->setData(Qt::UserRole + 1, QVariant::fromValue(static_cast<void *>(terminal)));
        item->setData(Qt::UserRole + 2, true);
        item->setToolTip(QString("Host: %1:%2\nUser: %3\nStatus: %4")
            .arg(session.host).arg(session.port).arg(session.username)
            .arg(terminal && terminal->isConnected() ? "Connected" : "Disconnected"));

        if (terminal && terminal->isConnected()) {
            item->setForeground(QColor(100, 200, 100));
        } else {
            item->setForeground(QColor(180, 180, 180));
        }
    }

    for (TerminalWidget *terminal : terminals) {
        const SessionInfo info = terminal->sessionInfo();
        if (!info.id.isEmpty() && savedIds.contains(info.id)) {
            continue;
        }
        auto *item = new QListWidgetItem(m_list);
        const QString label = info.name.isEmpty()
            ? QString("%1@%2").arg(info.username, info.host)
            : info.name;
        item->setText((terminal->isConnected() ? "● " : "○ ") + label);
        item->setData(Qt::UserRole, info.id);
        item->setData(Qt::UserRole + 1, QVariant::fromValue(static_cast<void *>(terminal)));
        item->setData(Qt::UserRole + 2, false);
        item->setToolTip(QString("Temporary session\nHost: %1:%2\nUser: %3\nStatus: %4")
            .arg(info.host).arg(info.port).arg(info.username)
            .arg(terminal->isConnected() ? "Connected" : "Disconnected"));
        item->setForeground(terminal->isConnected()
            ? QColor(100, 200, 100) : QColor(180, 180, 180));
    }
    m_titleLabel->setText(QString("Sessions (%1)").arg(m_list->count()));
}

void TerminalListPanel::onItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    if (TerminalWidget *terminal = terminalForItem(item)) {
        emit sessionSelected(terminal);
    }
}

void TerminalListPanel::onItemDoubleClicked(QListWidgetItem *item)
{
    if (!item) return;
    if (TerminalWidget *terminal = terminalForItem(item)) {
        emit sessionSelected(terminal);
        if (m_sessionManager) m_sessionManager->activateTerminal(terminal);
    } else if (isSavedItem(item)) {
        emit connectSessionRequested(sessionIdForItem(item));
    }
}

TerminalWidget *TerminalListPanel::terminalForItem(QListWidgetItem *item) const
{
    return item ? static_cast<TerminalWidget *>(item->data(Qt::UserRole + 1).value<void *>()) : nullptr;
}

QString TerminalListPanel::sessionIdForItem(QListWidgetItem *item) const
{
    return item ? item->data(Qt::UserRole).toString() : QString();
}

bool TerminalListPanel::isSavedItem(QListWidgetItem *item) const
{
    return item && item->data(Qt::UserRole + 2).toBool();
}

void TerminalListPanel::onContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_list->itemAt(pos);
    QMenu menu(this);
    if (!item) {
        menu.addAction("New Session", this, &TerminalListPanel::onNewSession);
    } else if (isSavedItem(item)) {
        const QString id = sessionIdForItem(item);
        if (terminalForItem(item)) {
            menu.addAction("Activate", [this, item]() { emit sessionSelected(terminalForItem(item)); });
        } else {
            menu.addAction("Connect", [this, id]() { emit connectSessionRequested(id); });
        }
        menu.addAction("Clone", [this, id]() { emit cloneSessionRequested(id); });
        menu.addAction("Edit", [this, id]() { emit editSessionRequested(id); });
        menu.addAction("Delete", [this, id]() { emit removeSessionRequested(id); });
        if (terminalForItem(item)) {
            menu.addSeparator();
            menu.addAction("Duplicate", [this, item]() { emit duplicateSessionRequested(terminalForItem(item)); });
            menu.addAction("Close Tab", [this, item]() { emit closeSessionRequested(terminalForItem(item)); });
        }
    } else {
        menu.addAction("Duplicate", [this, item]() { emit duplicateSessionRequested(terminalForItem(item)); });
        menu.addAction("Close Tab", [this, item]() { emit closeSessionRequested(terminalForItem(item)); });
    }
    menu.exec(m_list->viewport()->mapToGlobal(pos));
}

void TerminalListPanel::onNewSession()
{
    emit newSessionRequested();
}
