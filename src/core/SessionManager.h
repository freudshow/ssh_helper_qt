#pragma once

#include <QObject>
#include <QTabWidget>
#include "core/CommandManager.h"

class TerminalWidget;
class SftpPanel;

// Manages open terminal tabs/sessions
class SessionManager : public QObject
{
    Q_OBJECT

public:
    explicit SessionManager(QTabWidget *tabWidget, QObject *parent = nullptr);

    TerminalWidget* createSession(const SessionInfo &info);
    void closeSession(int tabIndex);
    void closeSession(TerminalWidget *terminal);
    TerminalWidget* currentTerminal() const;
    QList<TerminalWidget*> allTerminals() const;
    TerminalWidget* findTerminalBySessionId(const QString &id) const;
    int sessionCount() const;

    void reconnectSession(int tabIndex);
    void reconnectSession(TerminalWidget *terminal);
    void renameSession(int tabIndex, const QString &name);
    bool updateSessionInfo(const QString &id, const SessionInfo &info);
    void activateTerminal(TerminalWidget *terminal);

signals:
    void sessionCreated(TerminalWidget *terminal);
    void sessionClosed(TerminalWidget *terminal);
    void sessionActivated(TerminalWidget *terminal);
    void sessionListChanged();

private slots:
    void onTabChanged(int index);
    void onTabCloseRequested(int index);

private:
    QTabWidget *m_tabWidget;
};
