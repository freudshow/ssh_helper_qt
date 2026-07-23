#include "SessionManager.h"
#include "terminal/TerminalWidget.h"
#include "ssh/SshSession.h"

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
    m_tabWidget->setCurrentIndex(idx);

    // Connect SSH
    terminal->connectToHost();

    emit sessionCreated(terminal);
    emit sessionListChanged();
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
    auto *terminal = qobject_cast<TerminalWidget*>(m_tabWidget->widget(tabIndex));
    if (terminal) {
        terminal->disconnectFromHost();
        terminal->connectToHost();
    }
}

void SessionManager::renameSession(int tabIndex, const QString &name)
{
    if (tabIndex >= 0 && tabIndex < m_tabWidget->count()) {
        m_tabWidget->setTabText(tabIndex, name);
        emit sessionListChanged();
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
