#include "MainWindow.h"
#include "ui/NewConnectionDialog.h"
#include "ui/SettingsDialog.h"
#include "terminal/TerminalWidget.h"
#include "ssh/SshSession.h"
#include <QMessageBox>
#include <QCloseEvent>
#include <QSettings>
#include <QLabel>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QInputDialog>
#include <QKeySequence>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("SshHelper - SSH Terminal");
    setupUi();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    setupConnections();
    restoreWindowState();
}

MainWindow::~MainWindow()
{
    saveWindowState();
}

void MainWindow::setupUi()
{
    // Central widget with splitter
    m_mainSplitter = new QSplitter(Qt::Horizontal, this);

    // Left panel: SFTP browser
    m_sftpPanel = new SftpPanel();
    m_sftpPanel->setMinimumWidth(200);
    m_sftpPanel->setMaximumWidth(400);
    m_mainSplitter->addWidget(m_sftpPanel);

    // Center: Terminal tabs
    m_tabWidget = new QTabWidget();
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);
    m_tabWidget->setMinimumWidth(400);

    // Wrap tab widget + command panel in a vertical splitter
    auto *centerSplitter = new QSplitter(Qt::Vertical);
    centerSplitter->addWidget(m_tabWidget);

    m_commandPanel = new CommandPanel();
    m_commandPanel->setMinimumHeight(100);
    m_commandPanel->setMaximumHeight(350);
    centerSplitter->addWidget(m_commandPanel);

    centerSplitter->setStretchFactor(0, 3);
    centerSplitter->setStretchFactor(1, 1);
    m_mainSplitter->addWidget(centerSplitter);

    // Right panel: Terminal list
    m_terminalListPanel = new TerminalListPanel();
    m_terminalListPanel->setMinimumWidth(150);
    m_terminalListPanel->setMaximumWidth(300);
    m_mainSplitter->addWidget(m_terminalListPanel);

    // Set splitter proportions: 1:4:1
    m_mainSplitter->setStretchFactor(0, 1);
    m_mainSplitter->setStretchFactor(1, 4);
    m_mainSplitter->setStretchFactor(2, 1);

    setCentralWidget(m_mainSplitter);

    // Session manager
    m_sessionManager = new SessionManager(m_tabWidget, this);
    m_terminalListPanel->setSessionManager(m_sessionManager);
}

void MainWindow::setupMenuBar()
{
    auto *menuBar = this->menuBar();

    // File menu
    auto *fileMenu = menuBar->addMenu("&File");
    fileMenu->addAction("&New Connection...", QKeySequence::New, this, &MainWindow::onNewConnection);
    fileMenu->addAction("&Quick Connect...", QKeySequence("Ctrl+Shift+N"), this, &MainWindow::onQuickConnect);
    fileMenu->addSeparator();
    fileMenu->addAction("E&xit", QKeySequence::Quit, this, &QWidget::close);

    // Session menu
    auto *sessionMenu = menuBar->addMenu("&Session");
    sessionMenu->addAction("Reconnect", [this]() {
        int idx = m_tabWidget->currentIndex();
        if (idx >= 0) m_sessionManager->reconnectSession(idx);
    });
    sessionMenu->addAction("Rename...", [this]() {
        int idx = m_tabWidget->currentIndex();
        if (idx >= 0) {
            bool ok;
            QString name = QInputDialog::getText(this, "Rename", "New name:",
                QLineEdit::Normal, m_tabWidget->tabText(idx), &ok);
            if (ok && !name.isEmpty()) {
                m_sessionManager->renameSession(idx, name);
            }
        }
    });
    sessionMenu->addSeparator();
    sessionMenu->addAction("Close Tab", QKeySequence::Close, [this]() {
        int idx = m_tabWidget->currentIndex();
        if (idx >= 0) m_sessionManager->closeSession(idx);
    });

    // Edit menu
    auto *editMenu = menuBar->addMenu("&Edit");
    editMenu->addAction("&Copy", QKeySequence::Copy, [this]() {
        auto *t = m_sessionManager->currentTerminal();
        if (t) t->copySelection();
    });
    editMenu->addAction("&Paste", QKeySequence::Paste, [this]() {
        auto *t = m_sessionManager->currentTerminal();
        if (t) t->pasteClipboard();
    });
    editMenu->addAction("Select &All", QKeySequence::SelectAll, [this]() {
        auto *t = m_sessionManager->currentTerminal();
        if (t) t->selectAll();
    });

    // View menu
    auto *viewMenu = menuBar->addMenu("&View");
    viewMenu->addAction("SFTP Panel", this, &MainWindow::toggleSftpPanel);
    viewMenu->addAction("Command Panel", this, &MainWindow::toggleCommandPanel);
    viewMenu->addAction("Terminal List", this, &MainWindow::toggleTerminalList);

    // Tools menu
    auto *toolsMenu = menuBar->addMenu("&Tools");
    toolsMenu->addAction("&Settings...", this, &MainWindow::onSettings);

    // Help menu
    auto *helpMenu = menuBar->addMenu("&Help");
    helpMenu->addAction("&About...", this, &MainWindow::onAbout);
}

void MainWindow::setupToolBar()
{
    m_mainToolBar = addToolBar("Main");
    m_mainToolBar->setMovable(false);
    m_mainToolBar->setIconSize(QSize(20, 20));

    m_mainToolBar->addAction("+ New", this, &MainWindow::onNewConnection);
    m_mainToolBar->addSeparator();

    auto *sftpToggle = m_mainToolBar->addAction("SFTP");
    connect(sftpToggle, &QAction::triggered, this, &MainWindow::toggleSftpPanel);

    auto *cmdToggle = m_mainToolBar->addAction("Cmds");
    connect(cmdToggle, &QAction::triggered, this, &MainWindow::toggleCommandPanel);

    auto *listToggle = m_mainToolBar->addAction("List");
    connect(listToggle, &QAction::triggered, this, &MainWindow::toggleTerminalList);

    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction("Settings", this, &MainWindow::onSettings);
}

void MainWindow::setupStatusBar()
{
    m_statusLabel = new QLabel("Ready");
    m_connectionLabel = new QLabel("Disconnected");
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_connectionLabel);
}

void MainWindow::setupConnections()
{
    // Session manager
    connect(m_sessionManager, &SessionManager::sessionCreated, this, &MainWindow::onSessionCreated);
    connect(m_sessionManager, &SessionManager::sessionClosed, this, &MainWindow::onSessionClosed);
    connect(m_sessionManager, &SessionManager::sessionActivated, [this](TerminalWidget *t) {
        // Update SFTP panel with new session
        if (t && t->isConnected()) {
            auto *ssh = t->findChild<SshSession*>();
            if (ssh) {
                m_sftpPanel->setSshSession(ssh);
            }
        }
        m_connectionLabel->setText(t && t->isConnected() ? "Connected" : "Disconnected");
    });

    // Terminal list
    connect(m_terminalListPanel, &TerminalListPanel::sessionSelected, this, &MainWindow::onSessionSelected);
    connect(m_terminalListPanel, &TerminalListPanel::newSessionRequested, this, &MainWindow::onNewConnection);
    connect(m_terminalListPanel, &TerminalListPanel::duplicateSessionRequested,
            this, &MainWindow::onDuplicateSession);
    connect(m_terminalListPanel, &TerminalListPanel::connectSessionRequested,
            this, &MainWindow::onConnectSession);
    connect(m_terminalListPanel, &TerminalListPanel::cloneSessionRequested,
            this, &MainWindow::onCloneSession);
    connect(m_terminalListPanel, &TerminalListPanel::editSessionRequested,
            this, &MainWindow::onEditSession);
    connect(m_terminalListPanel, &TerminalListPanel::removeSessionRequested,
            this, &MainWindow::onRemoveSession);
    connect(m_terminalListPanel, &TerminalListPanel::closeSessionRequested,
            this, &MainWindow::onCloseListedSession);

    // Command panel
    connect(m_commandPanel, &CommandPanel::executeCommand, this, &MainWindow::onExecuteCommand);
}

void MainWindow::onNewConnection()
{
    NewConnectionDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        SessionInfo info = dlg.sessionInfo();
        if (!info.id.isEmpty()) {
            info = CommandManager::instance()->saveSession(info);
        }
        m_sessionManager->createSession(info);
    }
}

void MainWindow::onQuickConnect()
{
    NewConnectionDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        SessionInfo info = dlg.sessionInfo();
        if (!info.id.isEmpty()) {
            info = CommandManager::instance()->saveSession(info);
        }
        m_sessionManager->createSession(info);
    }
}

void MainWindow::onSettings()
{
    SettingsDialog dlg(this);
    dlg.exec();
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, "About SshHelper",
        "SshHelper v1.0.0\n\n"
        "A modern SSH terminal client\n"
        "built with Qt 6.11\n\n"
        "Features:\n"
        "- SSH terminal with ANSI/VT100 emulation\n"
        "- SFTP file browser\n"
        "- Custom commands\n"
        "- Command history\n"
        "- Multi-session management");
}

void MainWindow::onSessionCreated(TerminalWidget *terminal)
{
    connect(terminal, &TerminalWidget::titleChanged, [this, terminal](const QString &title) {
        // Update tab title
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            if (m_tabWidget->widget(i) == terminal) {
                const SessionInfo info = terminal->sessionInfo();
                if (info.name.isEmpty() && !title.trimmed().isEmpty()) {
                    m_tabWidget->setTabText(i, title);
                } else if (info.name.isEmpty()) {
                    m_tabWidget->setTabText(i, QString("%1@%2").arg(info.username, info.host));
                }
                break;
            }
        }
    });
    connect(terminal, &TerminalWidget::connectionStateChanged, [this](bool connected) {
        m_connectionLabel->setText(connected ? "Connected" : "Disconnected");
    });
    connect(terminal, &TerminalWidget::errorOccurred, this, [this](const QString &error) {
        m_statusLabel->setText("Connection failed: " + error);
    });
    m_statusLabel->setText("Session created");
}

void MainWindow::onSessionClosed(TerminalWidget *)
{
    m_statusLabel->setText("Session closed");
}

void MainWindow::onSessionSelected(TerminalWidget *terminal)
{
    // Switch to the selected tab
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (m_tabWidget->widget(i) == terminal) {
            m_tabWidget->setCurrentIndex(i);
            break;
        }
    }
}

void MainWindow::onExecuteCommand(const QString &cmd)
{
    auto *terminal = m_sessionManager->currentTerminal();
    if (terminal && terminal->isConnected()) {
        terminal->sendCommand(cmd);
    } else {
        m_statusLabel->setText("No active session to send command to");
    }
}

void MainWindow::onDuplicateSession(TerminalWidget *terminal)
{
    if (terminal) {
        SessionInfo info = terminal->sessionInfo();
        const SessionInfo saved = CommandManager::instance()->getSessionById(info.id);
        if (!info.id.isEmpty() && saved.id == info.id) {
            info = CommandManager::instance()->cloneSession(info.id);
            if (info.id.isEmpty()) {
                return;
            }
        } else {
            info.id.clear();
        }
        m_sessionManager->createSession(info);
    }
}

void MainWindow::onConnectSession(const QString &id)
{
    const SessionInfo info = CommandManager::instance()->getSessionById(id);
    if (info.id.isEmpty()) {
        m_statusLabel->setText("Saved session not found");
        return;
    }
    if (TerminalWidget *terminal = m_sessionManager->findTerminalBySessionId(id)) {
        m_sessionManager->activateTerminal(terminal);
        return;
    }
    m_sessionManager->createSession(info);
}

void MainWindow::onCloneSession(const QString &id)
{
    const SessionInfo info = CommandManager::instance()->cloneSession(id);
    if (info.id.isEmpty()) {
        m_statusLabel->setText("Saved session not found");
        return;
    }
    m_sessionManager->createSession(info);
}

void MainWindow::onEditSession(const QString &id)
{
    const SessionInfo info = CommandManager::instance()->getSessionById(id);
    if (info.id.isEmpty()) {
        m_statusLabel->setText("Saved session not found");
        return;
    }
    NewConnectionDialog dlg(this);
    dlg.setSessionInfo(info);
    if (dlg.exec() == QDialog::Accepted) {
        const SessionInfo updated = dlg.sessionInfo();
        if (CommandManager::instance()->updateSession(id, updated)) {
            m_sessionManager->updateSessionInfo(id, updated);
        } else {
            m_statusLabel->setText("Saved session not found");
        }
    }
}

void MainWindow::onRemoveSession(const QString &id)
{
    const SessionInfo info = CommandManager::instance()->getSessionById(id);
    if (info.id.isEmpty()) {
        m_statusLabel->setText("Saved session not found");
        return;
    }
    const QString label = info.name.isEmpty()
        ? QString("%1@%2").arg(info.username, info.host) : info.name;
    if (QMessageBox::question(this, "Delete Session",
            QString("Delete saved session '%1'?").arg(label),
            QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        if (!CommandManager::instance()->removeSession(id)) {
            m_statusLabel->setText("Saved session not found");
        }
    }
}

void MainWindow::onCloseListedSession(TerminalWidget *terminal)
{
    m_sessionManager->closeSession(terminal);
}

void MainWindow::toggleSftpPanel()
{
    m_sftpPanel->setVisible(!m_sftpPanel->isVisible());
}

void MainWindow::toggleCommandPanel()
{
    m_commandPanel->setVisible(!m_commandPanel->isVisible());
}

void MainWindow::toggleTerminalList()
{
    m_terminalListPanel->setVisible(!m_terminalListPanel->isVisible());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    bool confirmClose = settings.value("behavior/confirmClose", true).toBool();

    if (confirmClose && m_sessionManager->sessionCount() > 0) {
        int ret = QMessageBox::question(this, "Confirm Exit",
            QString("Close %1 active session(s)?").arg(m_sessionManager->sessionCount()),
            QMessageBox::Yes | QMessageBox::No);
        if (ret != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    saveWindowState();
    CommandManager::instance()->save();
    event->accept();
}

void MainWindow::saveWindowState()
{
    QSettings settings;
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("window/state", saveState());
    settings.setValue("window/splitter", m_mainSplitter->saveState());
}

void MainWindow::restoreWindowState()
{
    QSettings settings;
    restoreGeometry(settings.value("window/geometry").toByteArray());
    restoreState(settings.value("window/state").toByteArray());
    QByteArray splitterState = settings.value("window/splitter").toByteArray();
    if (!splitterState.isEmpty()) {
        m_mainSplitter->restoreState(splitterState);
    }
}
