#include "TerminalListPanel.h"
#include <QHBoxLayout>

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
    connect(m_newBtn, &QPushButton::clicked, this, &TerminalListPanel::onNewSession);
    connect(m_duplicateBtn, &QPushButton::clicked, [this]() {
        auto *item = m_list->currentItem();
        if (item) {
            auto *terminal = (TerminalWidget*)item->data(Qt::UserRole).value<void*>();
            emit duplicateSessionRequested(terminal);
        }
    });
    connect(m_reconnectBtn, &QPushButton::clicked, [this]() {
        if (m_sessionManager) {
            auto *item = m_list->currentItem();
            if (item) {
                int idx = m_list->row(item);
                m_sessionManager->reconnectSession(idx);
            }
        }
    });
}

void TerminalListPanel::setSessionManager(SessionManager *mgr)
{
    m_sessionManager = mgr;
    if (mgr) {
        connect(mgr, &SessionManager::sessionListChanged, this, &TerminalListPanel::updateList);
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

    auto terminals = m_sessionManager->allTerminals();
    for (auto *terminal : terminals) {
        auto *item = new QListWidgetItem(m_list);
        auto info = terminal->sessionInfo();
        QString label = info.name.isEmpty()
            ? QString("%1@%2").arg(info.username, info.host)
            : info.name;

        // Connection status indicator
        QString statusIcon = terminal->isConnected() ? "\u25cf " : "\u25cb ";
        item->setText(statusIcon + label);
        item->setData(Qt::UserRole, QVariant::fromValue((void*)terminal));
        item->setToolTip(QString("Host: %1:%2\nUser: %3\nStatus: %4")
            .arg(info.host).arg(info.port).arg(info.username)
            .arg(terminal->isConnected() ? "Connected" : "Disconnected"));

        // Color coding
        if (terminal->isConnected()) {
            item->setForeground(QColor(100, 200, 100));
        } else {
            item->setForeground(QColor(200, 100, 100));
        }

        m_list->addItem(item);
    }

    m_titleLabel->setText(QString("Sessions (%1)").arg(terminals.size()));
}

void TerminalListPanel::onItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    auto *terminal = (TerminalWidget*)item->data(Qt::UserRole).value<void*>();
    emit sessionSelected(terminal);
}

void TerminalListPanel::onItemDoubleClicked(QListWidgetItem *item)
{
    onItemClicked(item);
}

void TerminalListPanel::onNewSession()
{
    emit newSessionRequested();
}
