#include "NewConnectionDialog.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QGroupBox>
#include <QFileDialog>
#include <QLabel>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QDir>
#include <QStandardPaths>

NewConnectionDialog::NewConnectionDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("New Connection");
    setMinimumWidth(420);
    setupUi();
}

void NewConnectionDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);

    // Saved sessions dropdown
    auto *savedLayout = new QHBoxLayout();
    savedLayout->addWidget(new QLabel("Saved:"));
    m_savedSessions = new QComboBox();
    m_savedSessions->addItem("-- Select saved session --");
    auto sessions = CommandManager::instance()->getSessions();
    for (const auto &s : sessions) {
        const QString label = s.name.isEmpty()
            ? QString("%1@%2").arg(s.username, s.host)
            : s.name;
        m_savedSessions->addItem(label, s.id);
    }
    savedLayout->addWidget(m_savedSessions);
    mainLayout->addLayout(savedLayout);

    // Connection info
    auto *connGroup = new QGroupBox("Connection");
    auto *connLayout = new QFormLayout(connGroup);

    m_nameEdit = new QLineEdit();
    m_nameEdit->setPlaceholderText("My Server");
    connLayout->addRow("Session Name:", m_nameEdit);

    m_hostEdit = new QLineEdit();
    m_hostEdit->setPlaceholderText("192.168.1.100");
    connLayout->addRow("Host:", m_hostEdit);

    m_portSpin = new QSpinBox();
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(22);
    connLayout->addRow("Port:", m_portSpin);

    connGroup->setLayout(connLayout);
    mainLayout->addWidget(connGroup);

    // Authentication
    auto *authGroup = new QGroupBox("Authentication");
    auto *authLayout = new QFormLayout(authGroup);

    m_userEdit = new QLineEdit();
    m_userEdit->setPlaceholderText("root");
    authLayout->addRow("Username:", m_userEdit);

    m_passEdit = new QLineEdit();
    m_passEdit->setEchoMode(QLineEdit::Password);
    authLayout->addRow("Password:", m_passEdit);

    // Key auth
    auto *keyLayout = new QHBoxLayout();
    m_keyAuthCheck = new QCheckBox("Use Key File");
    keyLayout->addWidget(m_keyAuthCheck);
    keyLayout->addStretch();
    authLayout->addRow(keyLayout);

    auto *keyFileLayout = new QHBoxLayout();
    m_keyFileEdit = new QLineEdit();
    m_keyFileEdit->setPlaceholderText("Path to private key...");
    m_keyFileEdit->setEnabled(false);
    keyFileLayout->addWidget(m_keyFileEdit);

    m_browseKeyBtn = new QPushButton("...");
    m_browseKeyBtn->setFixedSize(28, 24);
    m_browseKeyBtn->setEnabled(false);
    keyFileLayout->addWidget(m_browseKeyBtn);
    authLayout->addRow("Key File:", keyFileLayout);

    authGroup->setLayout(authLayout);
    mainLayout->addWidget(authGroup);

    // Buttons
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Connect");

    auto *saveBtn = buttons->addButton("Save Session", QDialogButtonBox::ActionRole);

    connect(buttons, &QDialogButtonBox::accepted, [this]() {
        if (m_hostEdit->text().isEmpty()) {
            QMessageBox::warning(this, "Error", "Host is required");
            return;
        }
        if (m_userEdit->text().isEmpty()) {
            QMessageBox::warning(this, "Error", "Username is required");
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(saveBtn, &QPushButton::clicked, [this]() {
        if (m_hostEdit->text().isEmpty() || m_userEdit->text().isEmpty()) {
            QMessageBox::warning(this, "Error", "Host and Username are required");
            return;
        }
        SessionInfo info = sessionInfo();
        SessionInfo saved = CommandManager::instance()->saveSession(info);
        setSessionInfo(saved);
        QMessageBox::information(this, "Saved", "Session saved successfully");
    });
    mainLayout->addWidget(buttons);

    // Connections
    connect(m_keyAuthCheck, &QCheckBox::toggled, [this](bool checked) {
        m_keyFileEdit->setEnabled(checked);
        m_browseKeyBtn->setEnabled(checked);
        m_passEdit->setEnabled(!checked);
    });
    connect(m_browseKeyBtn, &QPushButton::clicked, this, &NewConnectionDialog::onBrowseKey);
    connect(m_savedSessions, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int idx) {
        if (idx > 0) {
            const QString id = m_savedSessions->itemData(idx).toString();
            setSessionInfo(CommandManager::instance()->getSessionById(id));
        }
    });

    setLayout(mainLayout);
}

SessionInfo NewConnectionDialog::sessionInfo() const
{
    SessionInfo info = m_originalInfo;
    info.id = m_sessionId;
    info.name = m_nameEdit->text();
    info.host = m_hostEdit->text();
    info.port = m_portSpin->value();
    info.username = m_userEdit->text();
    info.password = m_passEdit->text();
    info.keyFile = m_keyFileEdit->text();
    info.useKeyAuth = m_keyAuthCheck->isChecked();
    return info;
}

void NewConnectionDialog::setSessionInfo(const SessionInfo &info)
{
    m_sessionId = info.id;
    m_originalInfo = info;
    m_nameEdit->setText(info.name);
    m_hostEdit->setText(info.host);
    m_portSpin->setValue(info.port);
    m_userEdit->setText(info.username);
    m_passEdit->setText(info.password);
    m_keyFileEdit->setText(info.keyFile);
    m_keyAuthCheck->setChecked(info.useKeyAuth);
}

void NewConnectionDialog::onBrowseKey()
{
    QString sshDir = QDir(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)).filePath(".ssh");
    QString path = QFileDialog::getOpenFileName(this, "Select Private Key",
        sshDir, "All Files (*)");
    if (!path.isEmpty()) {
        m_keyFileEdit->setText(path);
    }
}
