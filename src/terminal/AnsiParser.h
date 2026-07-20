#pragma once

#include <QObject>
#include <QString>
#include <QVector>

// ANSI color codes
enum AnsiColor {
    Black = 0, Red, Green, Yellow, Blue, Magenta, Cyan, White,
    Default, BrightBlack, BrightRed, BrightGreen, BrightYellow,
    BrightBlue, BrightMagenta, BrightCyan, BrightWhite
};

struct CharAttributes {
    AnsiColor fg = Default;
    AnsiColor bg = Default;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool inverse = false;
    bool dim = false;
    bool blink = false;
    bool strikethrough = false;
};

struct TerminalCell {
    QChar ch = ' ';
    CharAttributes attrs;
};

enum AnsiState {
    Normal,
    EscapeReceived,
    CsiEntry,
    OscEntry,
    OscEscape
};

class AnsiParser : public QObject
{
    Q_OBJECT

public:
    explicit AnsiParser(QObject *parent = nullptr);

    // Process incoming data, emit parsed output
    void process(const QByteArray &data);

    // Current attributes
    CharAttributes &currentAttributes() { return m_currentAttrs; }
    CharAttributes currentAttributes() const { return m_currentAttrs; }

    // Reset parser state
    void reset();

signals:
    // Parsed characters to display
    void charactersReady(const QString &text, const CharAttributes &attrs);

    // Control sequences
    void cursorUp(int n);
    void cursorDown(int n);
    void cursorForward(int n);
    void cursorBack(int n);
    void cursorPosition(int row, int col);
    void eraseDisplay(int mode);
    void eraseLine(int mode);
    void scrollUp(int n);
    void scrollDown(int n);
    void setAttribute(const QVector<int> &params);
    void setTitle(const QString &title);
    void insertLines(int n);
    void deleteLines(int n);
    void lineFeed();
    void carriageReturn();
    void backspace();
    void tab();
    void bell();
    void saveCursor();
    void restoreCursor();
    void setMode(int mode, bool enable);
    void alternateScreenBuffer(bool enable);

private:
    void processChar(QChar ch);
    void handleCsiSequence();
    void handleOscSequence();
    void handleEscapeSequence(QChar ch);
    void emitCurrentText();

    AnsiState m_state = Normal;
    QString m_paramBuf;
    QString m_oscBuf;
    CharAttributes m_currentAttrs;
    QString m_currentText;
    CharAttributes m_textAttrs;
};
