#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QTabWidget>
#include <QListWidget>
#include "core/CommandManager.h"

class CommandPanel : public QWidget
{
    Q_OBJECT

public:
    explicit CommandPanel(QWidget *parent = nullptr);

signals:
    void executeCommand(const QString &cmd);
    void editCommand(int index);

private slots:
    void onAddCommand();
    void onEditCommand();
    void onRemoveCommand();
    void onRunCommand();
    void onHistoryItemClicked(QListWidgetItem *item);
    void onFilterChanged(const QString &text);
    void refreshCustomCommands();
    void refreshHistory();

private:
    void setupUi();

    QTabWidget *m_tabs;

    // Custom commands tab
    QTreeWidget *m_cmdTree;
    QPushButton *m_addBtn;
    QPushButton *m_editBtn;
    QPushButton *m_removeBtn;
    QPushButton *m_runBtn;

    // History tab
    QListWidget *m_historyList;
    QLineEdit *m_filterEdit;
    QPushButton *m_clearHistoryBtn;
    QLabel *m_historyCountLabel;
};
