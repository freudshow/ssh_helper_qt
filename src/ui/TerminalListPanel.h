#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include "terminal/TerminalWidget.h"
#include "core/SessionManager.h"

class TerminalListPanel : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalListPanel(QWidget *parent = nullptr);

    void setSessionManager(SessionManager *mgr);
    void refresh();

signals:
    void sessionSelected(TerminalWidget *terminal);
    void newSessionRequested();
    void duplicateSessionRequested(TerminalWidget *terminal);

private slots:
    void onItemClicked(QListWidgetItem *item);
    void onItemDoubleClicked(QListWidgetItem *item);
    void onNewSession();

private:
    void setupUi();
    void updateList();

    QLabel *m_titleLabel;
    QListWidget *m_list;
    QPushButton *m_newBtn;
    QPushButton *m_reconnectBtn;
    QPushButton *m_duplicateBtn;

    SessionManager *m_sessionManager = nullptr;
};
