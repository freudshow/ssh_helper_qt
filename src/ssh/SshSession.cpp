#include "SshSession.h"
#include <QTimer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QByteArray>
#include <QDir>
#include <cerrno>
#include <cstring>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#endif

SshSession::SshSession(QObject *parent)
    : QObject(parent)
{
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(50); // Poll every 50ms
    connect(m_pollTimer, &QTimer::timeout, this, &SshSession::pollChannel);
}

SshSession::~SshSession()
{
    disconnectFromHost();
}

void SshSession::initLibssh2()
{
#ifndef NO_LIBSSH2
    static bool initialized = false;
    if (!initialized) {
        libssh2_init(0);
        initialized = true;
    }
#endif
}

void SshSession::cleanupLibssh2()
{
#ifndef NO_LIBSSH2
    if (m_sftp) {
        libssh2_sftp_shutdown(m_sftp);
        m_sftp = nullptr;
    }
    m_sftpOpen = false;

    if (m_channel) {
        libssh2_channel_free(m_channel);
        m_channel = nullptr;
    }
    m_shellOpen = false;

    if (m_session) {
        libssh2_session_disconnect(m_session, "Normal shutdown");
        libssh2_session_free(m_session);
        m_session = nullptr;
    }

    closeSocket();
#endif
}

void SshSession::closeSocket()
{
#ifdef Q_OS_WIN
    if (m_socket == INVALID_SOCKET)
        return;
#else
    if (m_socket < 0)
        return;
#endif

#ifdef Q_OS_WIN
    closesocket(m_socket);
#else
    close(m_socket);
#endif
    m_socket = invalidSocket();
}

void SshSession::failConnection(const QString &error)
{
    m_pollTimer->stop();
    setError(error);
    cleanupLibssh2();
    setState(Disconnected);
}

QString SshSession::socketErrorString() const
{
#ifdef Q_OS_WIN
    return QString("socket error %1").arg(WSAGetLastError());
#else
    return QString::fromLocal8Bit(strerror(errno));
#endif
}

#ifndef NO_LIBSSH2
QString SshSession::libssh2ErrorString(const QString &fallback) const
{
    if (!m_session)
        return fallback;

    char *message = nullptr;
    int rc = libssh2_session_last_error(m_session, &message, nullptr, 0);
    if (rc == 0 || !message)
        return fallback;

    return QString("%1: %2").arg(fallback, QString::fromUtf8(message));
}
#endif

void SshSession::setState(State state)
{
    if (m_state != state) {
        m_state = state;
        emit stateChanged(state);
    }
}

void SshSession::setError(const QString &error)
{
    m_lastError = error;
    emit errorOccurred(error);
}

void SshSession::connectToHost(const QString &host, int port, const QString &username,
                                const QString &password, const QString &keyFile)
{
    if (m_state != Disconnected) {
        disconnectFromHost();
    }

    m_host = host;
    m_port = port;
    m_username = username;
    m_password = password;
    m_keyFile = keyFile;

    setState(Connecting);
    initLibssh2();

#ifdef Q_OS_WIN
    static bool winsockInitialized = false;
    if (!winsockInitialized) {
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            failConnection("Cannot initialize WinSock");
            return;
        }
        winsockInitialized = true;
    }
#endif

#ifndef NO_LIBSSH2
    // Resolve host
    struct addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    QString portStr = QString::number(port);
    int rc = getaddrinfo(host.toUtf8().constData(), portStr.toUtf8().constData(), &hints, &res);
    if (rc != 0 || !res) {
#ifdef Q_OS_WIN
        QString error = QString::fromWCharArray(gai_strerror(rc));
#else
        QString error = QString::fromLocal8Bit(gai_strerror(rc));
#endif
        failConnection(QString("Cannot resolve host %1: %2").arg(host, error));
        return;
    }

    // Create socket
    m_socket = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
#ifdef Q_OS_WIN
    if (m_socket == INVALID_SOCKET) {
#else
    if (m_socket < 0) {
#endif
        freeaddrinfo(res);
        failConnection(QString("Cannot create socket: %1").arg(socketErrorString()));
        return;
    }

    // Connect
    rc = ::connect(m_socket, res->ai_addr, (int)res->ai_addrlen);

    if (rc != 0) {
        QString error = socketErrorString();
        freeaddrinfo(res);
        closeSocket();
        failConnection(QString("Cannot connect to %1:%2: %3").arg(host).arg(port).arg(error));
        return;
    }
    freeaddrinfo(res);

    // Create SSH session
    m_session = libssh2_session_init();
    if (!m_session) {
        failConnection("Cannot create SSH session");
        return;
    }

    // Set non-blocking
    libssh2_session_set_blocking(m_session, 1);

    // Perform handshake
    rc = libssh2_session_handshake(m_session, m_socket);
    if (rc != 0) {
        failConnection(libssh2ErrorString("SSH handshake failed"));
        return;
    }

    // Authenticate
    if (!keyFile.isEmpty()) {
        // Key-based auth
        const char *pubkey = nullptr;
        QByteArray pubKeyFile = QFile::encodeName(QDir::toNativeSeparators(keyFile + ".pub"));
        QByteArray privKeyFile = QFile::encodeName(QDir::toNativeSeparators(keyFile));

        if (QFile::exists(keyFile + ".pub")) {
            pubkey = pubKeyFile.constData();
        }

        rc = libssh2_userauth_publickey_fromfile(
            m_session,
            username.toUtf8().constData(),
            pubkey,
            privKeyFile.constData(),
            password.toUtf8().constData()
        );
    } else {
        // Password auth
        rc = libssh2_userauth_password(
            m_session,
            username.toUtf8().constData(),
            password.toUtf8().constData()
        );
    }

    if (rc != 0) {
        failConnection(libssh2ErrorString("Authentication failed"));
        return;
    }

    // Set non-blocking for channel I/O
    libssh2_session_set_blocking(m_session, 0);

    if (!openShell()) {
        failConnection(m_lastError.isEmpty() ? QString("Cannot open shell") : m_lastError);
        return;
    }

    setState(Connected);
    emit connected();
    m_pollTimer->start();
#else
    setError("libssh2 not available - build with libssh2 support");
    setState(Disconnected);
#endif
}

void SshSession::disconnectFromHost()
{
    m_pollTimer->stop();
    cleanupLibssh2();
    setState(Disconnected);
    emit disconnected();
}

bool SshSession::openShell()
{
#ifndef NO_LIBSSH2
    if (!m_session || m_shellOpen)
        return false;

    // Temporarily set blocking for channel open
    libssh2_session_set_blocking(m_session, 1);

    m_channel = libssh2_channel_open_session(m_session);
    if (!m_channel) {
        setError(libssh2ErrorString("Cannot open channel"));
        libssh2_session_set_blocking(m_session, 0);
        return false;
    }

    // Request PTY
    if (libssh2_channel_request_pty_ex(m_channel, "xterm-256color", 14,
                                        nullptr, 0, m_cols, m_rows, 0, 0) != 0) {
        setError(libssh2ErrorString("Cannot request PTY"));
        libssh2_channel_free(m_channel);
        m_channel = nullptr;
        libssh2_session_set_blocking(m_session, 0);
        return false;
    }

    // Request shell
    if (libssh2_channel_shell(m_channel) != 0) {
        setError(libssh2ErrorString("Cannot open shell"));
        libssh2_channel_free(m_channel);
        m_channel = nullptr;
        libssh2_session_set_blocking(m_session, 0);
        return false;
    }

    // Back to non-blocking
    libssh2_session_set_blocking(m_session, 0);
    m_shellOpen = true;
    return true;
#else
    return false;
#endif
}

void SshSession::closeShell()
{
#ifndef NO_LIBSSH2
    if (m_channel) {
        libssh2_channel_close(m_channel);
        libssh2_channel_free(m_channel);
        m_channel = nullptr;
    }
    m_shellOpen = false;
#endif
}

bool SshSession::writeShell(const QByteArray &data)
{
#ifndef NO_LIBSSH2
    if (!m_channel || !m_shellOpen)
        return false;

    qsizetype total = 0;
    int eagainCount = 0;
    while (total < data.size()) {
        ssize_t written = libssh2_channel_write(m_channel, data.constData() + total, data.size() - total);
        if (written == LIBSSH2_ERROR_EAGAIN) {
            if (++eagainCount > 100)
                return false;
            QThread::msleep(1);
            continue;
        }
        if (written < 0) {
            setError(libssh2ErrorString("Write failed"));
            return false;
        }
        if (written == 0)
            return false;

        eagainCount = 0;
        total += written;
    }
    return true;
#else
    return false;
#endif
}

void SshSession::resizeTerminal(int cols, int rows)
{
    m_cols = cols;
    m_rows = rows;
#ifndef NO_LIBSSH2
    if (m_channel) {
        libssh2_channel_request_pty_size(m_channel, cols, rows);
    }
#endif
}

void SshSession::pollChannel()
{
#ifndef NO_LIBSSH2
    if (!m_channel || !m_shellOpen)
        return;

    char buf[4096];
    ssize_t nread;

    do {
        nread = libssh2_channel_read(m_channel, buf, sizeof(buf));
        if (nread > 0) {
            emit dataReceived(QByteArray(buf, (int)nread));
        } else if (nread < 0 && nread != LIBSSH2_ERROR_EAGAIN) {
            QString error = libssh2ErrorString("Channel read failed");
            m_pollTimer->stop();
            closeShell();
            setError(error);
            setState(Disconnected);
            emit disconnected();
            break;
        }
    } while (nread > 0);

    // Check if channel is EOF
    if (libssh2_channel_eof(m_channel)) {
        m_pollTimer->stop();
        closeShell();
        setState(Disconnected);
        emit disconnected();
    }
#endif
}

bool SshSession::openSftp()
{
#ifndef NO_LIBSSH2
    if (!m_session || m_sftpOpen)
        return false;

    libssh2_session_set_blocking(m_session, 1);
    m_sftp = libssh2_sftp_init(m_session);
    libssh2_session_set_blocking(m_session, 0);

    if (!m_sftp) {
        setError("Cannot open SFTP session");
        return false;
    }

    m_sftpOpen = true;
    return true;
#else
    return false;
#endif
}

void SshSession::closeSftp()
{
#ifndef NO_LIBSSH2
    if (m_sftp) {
        libssh2_sftp_shutdown(m_sftp);
        m_sftp = nullptr;
    }
    m_sftpOpen = false;
#endif
}
