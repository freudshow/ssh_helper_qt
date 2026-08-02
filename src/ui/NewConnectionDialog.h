#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QPushButton>
#include "core/CommandManager.h"

class NewConnectionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NewConnectionDialog(QWidget *parent = nullptr);

    SessionInfo sessionInfo() const;
    void setSessionInfo(const SessionInfo &info);

private:
    void setupUi();
    void onBrowseKey();
    void onTestConnection();

    QLineEdit *m_nameEdit;
    QLineEdit *m_hostEdit;
    QSpinBox *m_portSpin;
    QLineEdit *m_userEdit;
    QLineEdit *m_passEdit;
    QCheckBox *m_keyAuthCheck;
    QLineEdit *m_keyFileEdit;
    QPushButton *m_browseKeyBtn;
    QComboBox *m_savedSessions;
    QString m_sessionId;
    SessionInfo m_originalInfo;
};
