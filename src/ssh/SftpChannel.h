#pragma once

#include <QObject>
#include <QList>
#include <QDateTime>

#ifndef NO_LIBSSH2
#include <libssh2_sftp.h>
#endif

class SshSession;

struct SftpFileInfo {
    QString name;
    bool isDir = false;
    qint64 size = 0;
    QDateTime modified;
    int permissions = 0;
};

class SftpChannel : public QObject
{
    Q_OBJECT

public:
    explicit SftpChannel(SshSession *session, QObject *parent = nullptr);
    ~SftpChannel();

    QList<SftpFileInfo> listDir(const QString &path);
    bool downloadFile(const QString &remotePath, const QString &localPath);
    bool uploadFile(const QString &localPath, const QString &remotePath);
    bool deleteFile(const QString &remotePath);
    bool deleteDir(const QString &remotePath);
    bool mkdir(const QString &remotePath);
    bool rename(const QString &oldPath, const QString &newPath);
    QString readFile(const QString &remotePath);

signals:
    void transferProgress(qint64 transferred, qint64 total);
    void errorOccurred(const QString &error);

private:
    SshSession *m_session;
};
