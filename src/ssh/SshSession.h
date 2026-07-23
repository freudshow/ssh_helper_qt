#pragma once

#include <QObject>
#include <QThread>
#include <QMutex>
#include <QTimer>
#include <QFile>

#ifdef Q_OS_WIN
#include <winsock2.h>
#endif

#ifndef NO_LIBSSH2
#include <libssh2.h>
#include <libssh2_sftp.h>
#endif

class SshSession : public QObject
{
    Q_OBJECT

public:
    enum State { Disconnected, Connecting, Connected };

    explicit SshSession(QObject *parent = nullptr);
    ~SshSession();

    void connectToHost(const QString &host, int port, const QString &username,
                       const QString &password = QString(), const QString &keyFile = QString());
    void disconnectFromHost();

    State state() const { return m_state; }
    bool isConnected() const { return m_state == Connected; }
    QString lastError() const { return m_lastError; }

    // Shell channel
    bool openShell();
    void closeShell();
    bool writeShell(const QByteArray &data);
    bool isShellOpen() const { return m_shellOpen; }

    // Terminal size
    void resizeTerminal(int cols, int rows);

#ifndef NO_LIBSSH2
    LIBSSH2_SESSION* session() const { return m_session; }
    LIBSSH2_CHANNEL* channel() const { return m_channel; }
#endif

    // SFTP
    bool openSftp();
    void closeSftp();
    bool isSftpOpen() const { return m_sftpOpen; }

#ifndef NO_LIBSSH2
    LIBSSH2_SFTP* sftpSession() const { return m_sftp; }
#endif

signals:
    void stateChanged(SshSession::State state);
    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &error);
    void connected();
    void disconnected();

public slots:
    void pollChannel();

private:
    void setState(State state);
    void setError(const QString &error);
    void initLibssh2();
    void cleanupLibssh2();
    void closeSocket();
    void failConnection(const QString &error);
    QString socketErrorString() const;

#ifndef NO_LIBSSH2
    QString libssh2ErrorString(const QString &fallback) const;
#endif

    State m_state = Disconnected;
    QString m_lastError;
    bool m_shellOpen = false;
    bool m_sftpOpen = false;

    QString m_host;
    int m_port = 22;
    QString m_username;
    QString m_password;
    QString m_keyFile;
    int m_cols = 80;
    int m_rows = 24;

    using SocketType =
#ifdef Q_OS_WIN
        SOCKET;
#else
        int;
#endif

    static constexpr SocketType invalidSocket() noexcept
    {
#ifdef Q_OS_WIN
        return INVALID_SOCKET;
#else
        return -1;
#endif
    }

    SocketType m_socket = invalidSocket();

#ifndef NO_LIBSSH2
    LIBSSH2_SESSION *m_session = nullptr;
    LIBSSH2_CHANNEL *m_channel = nullptr;
    LIBSSH2_SFTP *m_sftp = nullptr;
#endif

    QThread *m_pollThread = nullptr;
    QTimer *m_pollTimer = nullptr;
};
