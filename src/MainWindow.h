#pragma once

#include <QMainWindow>
#include <QSplitter>
#include <QTabWidget>
#include <QToolBar>
#include <QStatusBar>
#include <QMenuBar>
#include "core/SessionManager.h"
#include "ui/SftpPanel.h"
#include "ui/TerminalListPanel.h"
#include "ui/CommandPanel.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onNewConnection();
    void onQuickConnect();
    void onSettings();
    void onAbout();
    void onSessionCreated(TerminalWidget *terminal);
    void onSessionClosed(TerminalWidget *terminal);
    void onSessionSelected(TerminalWidget *terminal);
    void onExecuteCommand(const QString &cmd);
    void onDuplicateSession(TerminalWidget *terminal);
    void onConnectSession(const QString &id);
    void onCloneSession(const QString &id);
    void onEditSession(const QString &id);
    void onRemoveSession(const QString &id);
    void onCloseListedSession(TerminalWidget *terminal);
    void toggleSftpPanel();
    void toggleCommandPanel();
    void toggleTerminalList();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void setupUi();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void setupConnections();
    void saveWindowState();
    void restoreWindowState();

    // Central layout
    QSplitter *m_mainSplitter;
    QTabWidget *m_tabWidget;

    // Panels
    SftpPanel *m_sftpPanel;
    TerminalListPanel *m_terminalListPanel;
    CommandPanel *m_commandPanel;

    // Session manager
    SessionManager *m_sessionManager;

    // Toolbars
    QToolBar *m_mainToolBar;

    // Status
    QLabel *m_statusLabel;
    QLabel *m_connectionLabel;
};
