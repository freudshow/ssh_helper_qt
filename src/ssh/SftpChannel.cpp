#include "SftpChannel.h"
#include "SshSession.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>

#ifndef NO_LIBSSH2
#include <libssh2.h>
#endif

SftpChannel::SftpChannel(SshSession *session, QObject *parent)
    : QObject(parent), m_session(session)
{
}

SftpChannel::~SftpChannel()
{
}

QList<SftpFileInfo> SftpChannel::listDir(const QString &path)
{
    QList<SftpFileInfo> result;

#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return result;

    auto *sftp = m_session->sftpSession();
    if (!sftp) return result;

    auto *handle = libssh2_sftp_opendir(sftp, path.toUtf8().constData());
    if (!handle) {
        emit errorOccurred("Cannot open directory: " + path);
        return result;
    }

    char buf[512];
    LIBSSH2_SFTP_ATTRIBUTES attrs;

    while (libssh2_sftp_readdir_ex(handle, buf, sizeof(buf), nullptr, 0, &attrs) > 0) {
        QString name = QString::fromUtf8(buf);
        if (name == "." || name == "..")
            continue;

        SftpFileInfo info;
        info.name = name;
        info.isDir = LIBSSH2_SFTP_S_ISDIR(attrs.permissions);
        info.size = attrs.filesize;
        info.permissions = attrs.permissions;
        if (attrs.flags & LIBSSH2_SFTP_ATTR_ACMODTIME) {
            info.modified = QDateTime::fromSecsSinceEpoch(attrs.mtime);
        }
        result.append(info);
    }

    libssh2_sftp_closedir(handle);
#endif

    return result;
}

bool SftpChannel::downloadFile(const QString &remotePath, const QString &localPath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;

    auto *sftp = m_session->sftpSession();
    auto *handle = libssh2_sftp_open(sftp, remotePath.toUtf8().constData(), LIBSSH2_FXF_READ, 0);
    if (!handle) {
        emit errorOccurred("Cannot open remote file: " + remotePath);
        return false;
    }

    QFile localFile(localPath);
    if (!localFile.open(QFile::WriteOnly)) {
        libssh2_sftp_close(handle);
        emit errorOccurred("Cannot create local file: " + localPath);
        return false;
    }

    char buf[32768];
    ssize_t nread;
    qint64 total = 0;

    while (true) {
        nread = libssh2_sftp_read(handle, buf, sizeof(buf));
        if (nread == LIBSSH2_ERROR_EAGAIN)
            continue;
        if (nread <= 0)
            break;
        localFile.write(buf, nread);
        total += nread;
        emit transferProgress(total, -1);
    }

    localFile.close();
    libssh2_sftp_close(handle);
    return true;
#else
    return false;
#endif
}

bool SftpChannel::uploadFile(const QString &localPath, const QString &remotePath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;

    QFile localFile(localPath);
    if (!localFile.open(QFile::ReadOnly)) {
        emit errorOccurred("Cannot open local file: " + localPath);
        return false;
    }

    qint64 fileSize = localFile.size();
    auto *sftp = m_session->sftpSession();
    auto *handle = libssh2_sftp_open(sftp, remotePath.toUtf8().constData(),
        LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_TRUNC,
        LIBSSH2_SFTP_S_IRUSR | LIBSSH2_SFTP_S_IWUSR | LIBSSH2_SFTP_S_IRGRP | LIBSSH2_SFTP_S_IROTH);

    if (!handle) {
        emit errorOccurred("Cannot create remote file: " + remotePath);
        return false;
    }

    char buf[32768];
    qint64 nread;
    qint64 total = 0;

    while ((nread = localFile.read(buf, sizeof(buf))) > 0) {
        ssize_t nwritten = 0;
        while (nwritten < nread) {
            ssize_t rc = libssh2_sftp_write(handle, buf + nwritten, nread - nwritten);
            if (rc == LIBSSH2_ERROR_EAGAIN)
                continue;
            if (rc < 0) {
                libssh2_sftp_close(handle);
                emit errorOccurred("Write failed");
                return false;
            }
            nwritten += rc;
        }
        total += nread;
        emit transferProgress(total, fileSize);
    }

    localFile.close();
    libssh2_sftp_close(handle);
    return true;
#else
    return false;
#endif
}

bool SftpChannel::deleteFile(const QString &remotePath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;
    int rc = libssh2_sftp_unlink(m_session->sftpSession(), remotePath.toUtf8().constData());
    if (rc != 0) {
        emit errorOccurred("Cannot delete file: " + remotePath);
        return false;
    }
    return true;
#else
    return false;
#endif
}

bool SftpChannel::deleteDir(const QString &remotePath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;
    int rc = libssh2_sftp_rmdir(m_session->sftpSession(), remotePath.toUtf8().constData());
    if (rc != 0) {
        emit errorOccurred("Cannot delete directory: " + remotePath);
        return false;
    }
    return true;
#else
    return false;
#endif
}

bool SftpChannel::mkdir(const QString &remotePath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;
    int rc = libssh2_sftp_mkdir(m_session->sftpSession(), remotePath.toUtf8().constData(),
        LIBSSH2_SFTP_S_IRWXU | LIBSSH2_SFTP_S_IRGRP | LIBSSH2_SFTP_S_IXGRP |
        LIBSSH2_SFTP_S_IROTH | LIBSSH2_SFTP_S_IXOTH);
    if (rc != 0) {
        emit errorOccurred("Cannot create directory: " + remotePath);
        return false;
    }
    return true;
#else
    return false;
#endif
}

bool SftpChannel::rename(const QString &oldPath, const QString &newPath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return false;
    int rc = libssh2_sftp_rename(m_session->sftpSession(),
        oldPath.toUtf8().constData(), newPath.toUtf8().constData());
    if (rc != 0) {
        emit errorOccurred("Cannot rename");
        return false;
    }
    return true;
#else
    return false;
#endif
}

QString SftpChannel::readFile(const QString &remotePath)
{
#ifndef NO_LIBSSH2
    if (!m_session || !m_session->isSftpOpen())
        return QString();

    auto *handle = libssh2_sftp_open(m_session->sftpSession(),
        remotePath.toUtf8().constData(), LIBSSH2_FXF_READ, 0);
    if (!handle) return QString();

    QByteArray data;
    char buf[32768];
    ssize_t nread;

    while (true) {
        nread = libssh2_sftp_read(handle, buf, sizeof(buf));
        if (nread == LIBSSH2_ERROR_EAGAIN)
            continue;
        if (nread <= 0)
            break;
        data.append(buf, (int)nread);
    }

    libssh2_sftp_close(handle);
    return QString::fromUtf8(data);
#else
    return QString();
#endif
}
