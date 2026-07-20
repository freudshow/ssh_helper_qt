#pragma once

#include <QObject>
#include <QVector>
#include <QSize>
#include "AnsiParser.h"

// Terminal scroll-back buffer
class TerminalBuffer : public QObject
{
    Q_OBJECT

public:
    explicit TerminalBuffer(QObject *parent = nullptr);

    // Buffer dimensions
    int cols() const { return m_cols; }
    int rows() const { return m_rows; }
    void resize(int cols, int rows);

    // Cursor
    int cursorRow() const { return m_cursorRow; }
    int cursorCol() const { return m_cursorCol; }
    void setCursor(int row, int col);
    void moveCursor(int drow, int dcol);

    // Write text at cursor position
    void writeText(const QString &text, const CharAttributes &attrs);

    // Line operations
    void lineFeed();
    void carriageReturn();
    void backspace();
    void tab();

    // Erase operations
    void eraseDisplay(int mode); // 0=below, 1=above, 2=all, 3=scrollback
    void eraseLine(int mode);    // 0=right, 1=left, 2=all

    // Scroll operations
    void scrollUp(int n);
    void scrollDown(int n);
    void insertLines(int n);
    void deleteLines(int n);

    // Cursor save/restore
    void saveCursor();
    void restoreCursor();

    // Alternate screen buffer
    void setAlternateBuffer(bool enable);

    // Access cells
    const TerminalCell& cell(int row, int col) const;
    TerminalCell& cell(int row, int col);

    // Get text for a row
    QString lineText(int row) const;
    QString allText() const;

    // Scrollback
    int scrollbackLines() const { return m_scrollback.size(); }
    QVector<TerminalCell> scrollbackLine(int index) const;

    // Clear
    void clear();

private:
    void ensureRow(int row);
    void scrollUpOne();

    int m_cols = 80;
    int m_rows = 24;
    int m_cursorRow = 0;
    int m_cursorCol = 0;
    int m_savedCursorRow = 0;
    int m_savedCursorCol = 0;
    CharAttributes m_savedAttrs;

    // Main screen buffer (rows x cols)
    QVector<QVector<TerminalCell>> m_lines;

    // Scrollback buffer
    QVector<QVector<TerminalCell>> m_scrollback;
    int m_maxScrollback = 10000;

    // Alternate buffer
    QVector<QVector<TerminalCell>> m_altLines;
    int m_altCursorRow = 0;
    int m_altCursorCol = 0;
    bool m_usingAltBuffer = false;

    static TerminalCell s_defaultCell;
};
