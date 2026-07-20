#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QToolButton>
#include <QVBoxLayout>
#include <QLabel>
#include "ssh/SftpChannel.h"
#include "ssh/SshSession.h"

class SftpPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SftpPanel(QWidget *parent = nullptr);

    void setSshSession(SshSession *session);
    void navigateTo(const QString &path);
    void refresh();
    QString currentPath() const { return m_currentPath; }

signals:
    void pathChanged(const QString &path);
    void fileDoubleClicked(const QString &remotePath);

private slots:
    void onItemDoubleClicked(QTreeWidgetItem *item, int column);
    void onPathEntered();
    void onGoUp();
    void onRefresh();
    void onDownload();
    void onUpload();
    void onMkdir();
    void onDelete();

private:
    void setupUi();
    void loadDir(const QString &path);
    void addFileItems(const QList<SftpFileInfo> &files);

    QLineEdit *m_pathEdit;
    QTreeWidget *m_tree;
    QToolButton *m_upBtn;
    QToolButton *m_refreshBtn;
    QToolButton *m_downloadBtn;
    QToolButton *m_uploadBtn;
    QToolButton *m_mkdirBtn;
    QToolButton *m_deleteBtn;

    SshSession *m_sshSession = nullptr;
    SftpChannel *m_sftpChannel = nullptr;
    QString m_currentPath = "/";
};
