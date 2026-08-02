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
    void connectSessionRequested(const QString &id);
    void cloneSessionRequested(const QString &id);
    void editSessionRequested(const QString &id);
    void removeSessionRequested(const QString &id);
    void closeSessionRequested(TerminalWidget *terminal);

private slots:
    void onItemClicked(QListWidgetItem *item);
    void onItemDoubleClicked(QListWidgetItem *item);
    void onNewSession();
    void onContextMenu(const QPoint &pos);

private:
    void setupUi();
    void updateList();
    TerminalWidget *terminalForItem(QListWidgetItem *item) const;
    QString sessionIdForItem(QListWidgetItem *item) const;
    bool isSavedItem(QListWidgetItem *item) const;

    QLabel *m_titleLabel;
    QListWidget *m_list;
    QPushButton *m_newBtn;
    QPushButton *m_reconnectBtn;
    QPushButton *m_duplicateBtn;

    SessionManager *m_sessionManager = nullptr;
};
