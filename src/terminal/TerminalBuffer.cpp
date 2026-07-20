#include "TerminalBuffer.h"

TerminalCell TerminalBuffer::s_defaultCell;

TerminalBuffer::TerminalBuffer(QObject *parent)
    : QObject(parent)
{
    m_lines.resize(m_rows);
    for (auto &line : m_lines) {
        line.resize(m_cols);
    }
}

void TerminalBuffer::resize(int cols, int rows)
{
    m_cols = qMax(cols, 1);
    m_rows = qMax(rows, 1);

    // Resize lines
    while (m_lines.size() < m_rows) {
        QVector<TerminalCell> line(m_cols);
        m_lines.append(line);
    }
    while (m_lines.size() > m_rows) {
        m_lines.removeLast();
    }
    for (auto &line : m_lines) {
        line.resize(m_cols);
    }

    // Clamp cursor
    m_cursorRow = qBound(0, m_cursorRow, m_rows - 1);
    m_cursorCol = qBound(0, m_cursorCol, m_cols - 1);
}

void TerminalBuffer::setCursor(int row, int col)
{
    m_cursorRow = qBound(0, row, m_rows - 1);
    m_cursorCol = qBound(0, col, m_cols - 1);
}

void TerminalBuffer::moveCursor(int drow, int dcol)
{
    setCursor(m_cursorRow + drow, m_cursorCol + dcol);
}

void TerminalBuffer::ensureRow(int row)
{
    while (m_lines.size() <= row) {
        QVector<TerminalCell> line(m_cols);
        m_lines.append(line);
    }
}

void TerminalBuffer::scrollUpOne()
{
    if (m_lines.isEmpty()) return;

    // Move first line to scrollback
    m_scrollback.append(m_lines.first());
    m_lines.removeFirst();

    // Add empty line at bottom
    QVector<TerminalCell> line(m_cols);
    m_lines.append(line);

    // Limit scrollback
    while (m_scrollback.size() > m_maxScrollback) {
        m_scrollback.removeFirst();
    }
}

void TerminalBuffer::writeText(const QString &text, const CharAttributes &attrs)
{
    ensureRow(m_cursorRow);

    for (const QChar &ch : text) {
        if (m_cursorCol >= m_cols) {
            // Wrap to next line
            m_cursorCol = 0;
            m_cursorRow++;
            if (m_cursorRow >= m_rows) {
                scrollUpOne();
                m_cursorRow = m_rows - 1;
            }
            ensureRow(m_cursorRow);
        }

        TerminalCell &c = m_lines[m_cursorRow][m_cursorCol];
        c.ch = ch;
        c.attrs = attrs;
        m_cursorCol++;
    }
}

void TerminalBuffer::lineFeed()
{
    m_cursorRow++;
    if (m_cursorRow >= m_rows) {
        scrollUpOne();
        m_cursorRow = m_rows - 1;
    }
    ensureRow(m_cursorRow);
}

void TerminalBuffer::carriageReturn()
{
    m_cursorCol = 0;
}

void TerminalBuffer::backspace()
{
    if (m_cursorCol > 0) {
        m_cursorCol--;
    }
}

void TerminalBuffer::tab()
{
    int nextTab = (m_cursorCol / 8 + 1) * 8;
    m_cursorCol = qMin(nextTab, m_cols - 1);
}

void TerminalBuffer::eraseDisplay(int mode)
{
    switch (mode) {
    case 0: // Below
        eraseLine(0);
        for (int r = m_cursorRow + 1; r < m_rows; ++r) {
            ensureRow(r);
            for (int c = 0; c < m_cols; ++c) {
                m_lines[r][c] = TerminalCell();
            }
        }
        break;
    case 1: // Above
        eraseLine(1);
        for (int r = 0; r < m_cursorRow; ++r) {
            ensureRow(r);
            for (int c = 0; c < m_cols; ++c) {
                m_lines[r][c] = TerminalCell();
            }
        }
        break;
    case 2: // All
        for (int r = 0; r < m_rows; ++r) {
            ensureRow(r);
            for (int c = 0; c < m_cols; ++c) {
                m_lines[r][c] = TerminalCell();
            }
        }
        break;
    case 3: // Scrollback
        m_scrollback.clear();
        break;
    }
}

void TerminalBuffer::eraseLine(int mode)
{
    ensureRow(m_cursorRow);
    switch (mode) {
    case 0: // Right
        for (int c = m_cursorCol; c < m_cols; ++c)
            m_lines[m_cursorRow][c] = TerminalCell();
        break;
    case 1: // Left
        for (int c = 0; c <= m_cursorCol && c < m_cols; ++c)
            m_lines[m_cursorRow][c] = TerminalCell();
        break;
    case 2: // All
        for (int c = 0; c < m_cols; ++c)
            m_lines[m_cursorRow][c] = TerminalCell();
        break;
    }
}

void TerminalBuffer::scrollUp(int n)
{
    for (int i = 0; i < n; ++i) {
        scrollUpOne();
    }
}

void TerminalBuffer::scrollDown(int n)
{
    for (int i = 0; i < n; ++i) {
        if (!m_lines.isEmpty()) {
            m_lines.removeLast();
        }
        QVector<TerminalCell> line(m_cols);
        m_lines.prepend(line);
    }
}

void TerminalBuffer::insertLines(int n)
{
    for (int i = 0; i < n; ++i) {
        if (m_cursorRow < m_lines.size()) {
            QVector<TerminalCell> line(m_cols);
            m_lines.insert(m_cursorRow, line);
            while (m_lines.size() > m_rows) {
                m_lines.removeLast();
            }
        }
    }
}

void TerminalBuffer::deleteLines(int n)
{
    for (int i = 0; i < n; ++i) {
        if (m_cursorRow < m_lines.size()) {
            m_lines.removeAt(m_cursorRow);
            QVector<TerminalCell> line(m_cols);
            m_lines.append(line);
        }
    }
}

void TerminalBuffer::saveCursor()
{
    m_savedCursorRow = m_cursorRow;
    m_savedCursorCol = m_cursorCol;
}

void TerminalBuffer::restoreCursor()
{
    m_cursorRow = m_savedCursorRow;
    m_cursorCol = m_savedCursorCol;
    setCursor(m_cursorRow, m_cursorCol);
}

void TerminalBuffer::setAlternateBuffer(bool enable)
{
    if (enable && !m_usingAltBuffer) {
        m_altLines = m_lines;
        m_altCursorRow = m_cursorRow;
        m_altCursorCol = m_cursorCol;
        m_usingAltBuffer = true;

        m_lines.clear();
        m_lines.resize(m_rows);
        for (auto &line : m_lines) {
            line.resize(m_cols);
        }
        m_cursorRow = 0;
        m_cursorCol = 0;
    } else if (!enable && m_usingAltBuffer) {
        m_lines = m_altLines;
        m_cursorRow = m_altCursorRow;
        m_cursorCol = m_altCursorCol;
        m_usingAltBuffer = false;
        m_altLines.clear();
    }
}

const TerminalCell& TerminalBuffer::cell(int row, int col) const
{
    static TerminalCell empty;
    if (row < 0 || row >= m_lines.size() || col < 0 || col >= m_cols)
        return empty;
    return m_lines[row][col];
}

TerminalCell& TerminalBuffer::cell(int row, int col)
{
    ensureRow(row);
    return m_lines[row][col];
}

QString TerminalBuffer::lineText(int row) const
{
    if (row < 0 || row >= m_lines.size())
        return QString();

    QString text;
    text.reserve(m_cols);
    for (int c = 0; c < m_cols; ++c) {
        text.append(m_lines[row][c].ch);
    }
    // Trim trailing spaces
    while (text.endsWith(' ')) {
        text.chop(1);
    }
    return text;
}

QString TerminalBuffer::allText() const
{
    QString text;
    // Scrollback first
    for (int r = 0; r < m_scrollback.size(); ++r) {
        for (int c = 0; c < m_scrollback[r].size(); ++c) {
            text.append(m_scrollback[r][c].ch);
        }
        text.append('\n');
    }
    // Then main buffer
    for (int r = 0; r < m_lines.size(); ++r) {
        text.append(lineText(r));
        if (r < m_lines.size() - 1)
            text.append('\n');
    }
    return text;
}

QVector<TerminalCell> TerminalBuffer::scrollbackLine(int index) const
{
    if (index >= 0 && index < m_scrollback.size())
        return m_scrollback[index];
    return QVector<TerminalCell>();
}

void TerminalBuffer::clear()
{
    m_lines.clear();
    m_lines.resize(m_rows);
    for (auto &line : m_lines) {
        line.resize(m_cols);
    }
    m_cursorRow = 0;
    m_cursorCol = 0;
}
