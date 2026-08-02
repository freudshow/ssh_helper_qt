#pragma once

#include <QWidget>
#include <QTimer>
#include <QScrollBar>
#include <QFont>
#include <QMenu>
#include "terminal/AnsiParser.h"
#include "terminal/TerminalBuffer.h"
#include "ssh/SshSession.h"
#include "core/CommandManager.h"

class QPaintEvent;
class QResizeEvent;
class QKeyEvent;
class QMouseEvent;
class QWheelEvent;
class QInputMethodEvent;
class QClipboard;

class TerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);
    ~TerminalWidget();

    // Session management
    void setSessionInfo(const SessionInfo &info);
    SessionInfo sessionInfo() const { return m_sessionInfo; }
    void connectToHost();
    void disconnectFromHost();
    bool isConnected() const;

    // Terminal properties
    void setFont(const QFont &font);
    QFont font() const { return m_font; }

    // Send command
    void sendCommand(const QString &cmd);
    void sendData(const QByteArray &data);

    // Copy/Paste
    void copySelection();
    void pasteClipboard();
    void selectAll();

    // Get terminal text
    QString selectedText() const;
    QString allText() const;

    // Scrollback
    int scrollbackPosition() const { return m_scrollOffset; }

signals:
    void titleChanged(const QString &title);
    void connectionStateChanged(bool connected);
    void errorOccurred(const QString &error);
    void commandEntered(const QString &cmd);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    bool event(QEvent *event) override;

    QSize sizeHint() const override;

private slots:
    void onDataReceived(const QByteArray &data);
    void onConnectionChanged(bool connected);
    void onCursorBlink();
    void onContextMenu(const QPoint &pos);

    // ANSI parser signals
    void onCharactersReady(const QString &text, const CharAttributes &attrs);
    void onCursorPosition(int row, int col);
    void onEraseDisplay(int mode);
    void onEraseLine(int mode);
    void onSetAttribute(const QVector<int> &params);
    void onSetTitle(const QString &title);

private:
    void setupConnections();
    void recalcSize();
    QColor ansiColorToQColor(AnsiColor color, bool bg = false) const;
    int colFromX(int x) const;
    int rowFromY(int y) const;
    void updateSelection();
    void scrollToBottom();
    void recordCommand(const QString &cmd);
    void appendLocalInput(const QString &text);
    void submitLocalInput();

    // Font metrics
    QFont m_font;
    int m_charWidth = 8;
    int m_charHeight = 16;
    int m_cols = 80;
    int m_rows = 24;

    // Scroll
    QScrollBar *m_scrollBar = nullptr;
    int m_scrollOffset = 0;

    // Cursor blink
    QTimer *m_cursorTimer;
    bool m_cursorVisible = true;

    // Selection
    bool m_selecting = false;
    int m_selStartRow = -1, m_selStartCol = -1;
    int m_selEndRow = -1, m_selEndCol = -1;

    // SSH
    SshSession *m_sshSession;
    SessionInfo m_sessionInfo;

    // Parser and buffer
    AnsiParser *m_parser;
    TerminalBuffer *m_buffer;

    // Local command input tracking
    QString m_inputLine;

    // Context menu
    QMenu *m_contextMenu;
};
