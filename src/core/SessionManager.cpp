#include "SessionManager.h"
#include "terminal/TerminalWidget.h"
#include "ssh/SshSession.h"
#include <QTabBar>
#include <QToolButton>

SessionManager::SessionManager(QTabWidget *tabWidget, QObject *parent)
    : QObject(parent), m_tabWidget(tabWidget)
{
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);
    connect(m_tabWidget, &QTabWidget::currentChanged, this, &SessionManager::onTabChanged);
    connect(m_tabWidget, &QTabWidget::tabCloseRequested, this, &SessionManager::onTabCloseRequested);
}

TerminalWidget* SessionManager::createSession(const SessionInfo &info)
{
    auto *terminal = new TerminalWidget(m_tabWidget);
    terminal->setSessionInfo(info);

    QString label = info.name.isEmpty()
        ? QString("%1@%2").arg(info.username, info.host)
        : info.name;

    int idx = m_tabWidget->addTab(terminal, label);
    auto *closeButton = new QToolButton(m_tabWidget->tabBar());
    closeButton->setText("x");
    closeButton->setAutoRaise(true);
    closeButton->setFixedSize(18, 18);
    connect(closeButton, &QToolButton::clicked, this, [this, terminal]() {
        closeSession(terminal);
    });
    m_tabWidget->tabBar()->setTabButton(idx, QTabBar::RightSide, closeButton);
    m_tabWidget->setCurrentIndex(idx);

    emit sessionCreated(terminal);
    emit sessionListChanged();

    // Connect after listeners have been attached to the new terminal.
    terminal->connectToHost();
    return terminal;
}

void SessionManager::closeSession(int tabIndex)
{
    if (tabIndex < 0 || tabIndex >= m_tabWidget->count())
        return;

    auto *terminal = qobject_cast<TerminalWidget*>(m_tabWidget->widget(tabIndex));
    if (terminal) {
        terminal->disconnectFromHost();
        m_tabWidget->removeTab(tabIndex);
        emit sessionClosed(terminal);
        terminal->deleteLater();
        emit sessionListChanged();
    }
}

void SessionManager::closeSession(TerminalWidget *terminal)
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (m_tabWidget->widget(i) == terminal) {
            closeSession(i);
            return;
        }
    }
}

TerminalWidget* SessionManager::currentTerminal() const
{
    return qobject_cast<TerminalWidget*>(m_tabWidget->currentWidget());
}

TerminalWidget* SessionManager::findTerminalBySessionId(const QString &id) const
{
    if (id.isEmpty()) {
        return nullptr;
    }
    for (TerminalWidget *terminal : allTerminals()) {
        if (terminal->sessionInfo().id == id) {
            return terminal;
        }
    }
    return nullptr;
}

QList<TerminalWidget*> SessionManager::allTerminals() const
{
    QList<TerminalWidget*> list;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        auto *t = qobject_cast<TerminalWidget*>(m_tabWidget->widget(i));
        if (t) list.append(t);
    }
    return list;
}

int SessionManager::sessionCount() const
{
    return m_tabWidget->count();
}

void SessionManager::reconnectSession(int tabIndex)
{
    if (tabIndex < 0 || tabIndex >= m_tabWidget->count()) {
        return;
    }
    auto *terminal = qobject_cast<TerminalWidget*>(m_tabWidget->widget(tabIndex));
    reconnectSession(terminal);
}

void SessionManager::reconnectSession(TerminalWidget *terminal)
{
    if (!terminal || m_tabWidget->indexOf(terminal) < 0) {
        return;
    }
    terminal->disconnectFromHost();
    terminal->connectToHost();
}

void SessionManager::renameSession(int tabIndex, const QString &name)
{
    if (tabIndex >= 0 && tabIndex < m_tabWidget->count()) {
        m_tabWidget->setTabText(tabIndex, name);
        emit sessionListChanged();
    }
}

bool SessionManager::updateSessionInfo(const QString &id, const SessionInfo &info)
{
    TerminalWidget *terminal = findTerminalBySessionId(id);
    if (!terminal) {
        return false;
    }

    SessionInfo updated = info;
    updated.id = id;
    if (terminal->sessionInfo().name == updated.name &&
        terminal->sessionInfo().host == updated.host &&
        terminal->sessionInfo().port == updated.port &&
        terminal->sessionInfo().username == updated.username &&
        terminal->sessionInfo().password == updated.password &&
        terminal->sessionInfo().keyFile == updated.keyFile &&
        terminal->sessionInfo().useKeyAuth == updated.useKeyAuth &&
        terminal->sessionInfo().startupCommands == updated.startupCommands &&
        terminal->sessionInfo().fontSize == updated.fontSize &&
        terminal->sessionInfo().fontFamily == updated.fontFamily) {
        return false;
    }

    terminal->setSessionInfo(updated);
    const int index = m_tabWidget->indexOf(terminal);
    if (index >= 0) {
        const QString label = updated.name.isEmpty()
            ? QString("%1@%2").arg(updated.username, updated.host)
            : updated.name;
        m_tabWidget->setTabText(index, label);
    }
    emit sessionListChanged();
    return true;
}

void SessionManager::activateTerminal(TerminalWidget *terminal)
{
    if (!terminal) {
        return;
    }
    const int index = m_tabWidget->indexOf(terminal);
    if (index >= 0) {
        m_tabWidget->setCurrentIndex(index);
    }
}

void SessionManager::onTabChanged(int index)
{
    auto *terminal = qobject_cast<TerminalWidget*>(m_tabWidget->widget(index));
    if (terminal) {
        emit sessionActivated(terminal);
    }
}

void SessionManager::onTabCloseRequested(int index)
{
    closeSession(index);
}
