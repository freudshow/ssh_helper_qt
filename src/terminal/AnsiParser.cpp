#include "AnsiParser.h"

AnsiParser::AnsiParser(QObject *parent)
    : QObject(parent)
{
}

void AnsiParser::reset()
{
    m_state = Normal;
    m_paramBuf.clear();
    m_oscBuf.clear();
    m_currentAttrs = CharAttributes();
    m_currentText.clear();
}

void AnsiParser::process(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    for (const QChar &ch : text) {
        processChar(ch);
    }
    // Emit any remaining text
    emitCurrentText();
}

void AnsiParser::emitCurrentText()
{
    if (!m_currentText.isEmpty()) {
        emit charactersReady(m_currentText, m_textAttrs);
        m_currentText.clear();
    }
}

void AnsiParser::processChar(QChar ch)
{
    switch (m_state) {
    case Normal:
        if (ch == '\033') {
            emitCurrentText();
            m_state = EscapeReceived;
        } else if (ch == '\r') {
            emitCurrentText();
            emit carriageReturn();
        } else if (ch == '\n') {
            emitCurrentText();
            emit lineFeed();
        } else if (ch == '\b') {
            emitCurrentText();
            emit backspace();
        } else if (ch == '\t') {
            emitCurrentText();
            emit tab();
        } else if (ch == '\a') {
            emitCurrentText();
            emit bell();
        } else if (ch.unicode() >= 32 || ch == '\0') {
            // Printable character
            if (m_currentText.isEmpty()) {
                m_textAttrs = m_currentAttrs;
            }
            m_currentText.append(ch);
        }
        break;

    case EscapeReceived:
        if (ch == '[') {
            m_state = CsiEntry;
            m_paramBuf.clear();
        } else if (ch == ']') {
            m_state = OscEntry;
            m_oscBuf.clear();
        } else {
            handleEscapeSequence(ch);
            m_state = Normal;
        }
        break;

    case CsiEntry:
        if ((ch >= '0' && ch <= '9') || ch == ';' || ch == '?' || ch == '!') {
            m_paramBuf.append(ch);
        } else {
            // Final byte - handle sequence
            Q_UNUSED(ch)
            // Re-process with final byte
            m_paramBuf.append(ch);
            handleCsiSequence();
            m_state = Normal;
        }
        break;

    case OscEntry:
        if (ch == '\033') {
            m_state = OscEscape;
        } else if (ch == '\a') {
            handleOscSequence();
            m_state = Normal;
        } else {
            m_oscBuf.append(ch);
        }
        break;

    case OscEscape:
        if (ch == '\\') {
            handleOscSequence();
        }
        m_state = Normal;
        break;
    }
}

void AnsiParser::handleCsiSequence()
{
    if (m_paramBuf.isEmpty()) {
        m_paramBuf = "0";
    }

    // Extract the final character (the command)
    QChar cmd = m_paramBuf.back();
    m_paramBuf.chop(1);

    // Remove ? and ! prefixes
    bool privateMode = m_paramBuf.startsWith('?');
    m_paramBuf.remove('?');
    m_paramBuf.remove('!');

    // Parse parameters
    QVector<int> params;
    QStringList parts = m_paramBuf.split(';', Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        bool ok;
        int val = p.toInt(&ok);
        params.append(ok ? val : 0);
    }

    int p1 = params.size() > 0 ? params[0] : 0;
    int p2 = params.size() > 1 ? params[1] : 0;
    if (p1 == 0 && cmd != 'H') p1 = 1;

    switch (cmd.unicode()) {
    case 'A': emit cursorUp(qMax(p1, 1)); break;
    case 'B': emit cursorDown(qMax(p1, 1)); break;
    case 'C': emit cursorForward(qMax(p1, 1)); break;
    case 'D': emit cursorBack(qMax(p1, 1)); break;
    case 'H': case 'f':
        emit cursorPosition(qMax(p1, 1) - 1, qMax(p2, 1) - 1);
        break;
    case 'J': emit eraseDisplay(p1); break;
    case 'K': emit eraseLine(p1); break;
    case 'S': emit scrollUp(qMax(p1, 1)); break;
    case 'T': emit scrollDown(qMax(p1, 1)); break;
    case 'm': emit setAttribute(params); break;
    case 'L': emit insertLines(qMax(p1, 1)); break;
    case 'M': emit deleteLines(qMax(p1, 1)); break;
    case 'h':
        if (privateMode && p1 == 1049) emit alternateScreenBuffer(true);
        else emit setMode(p1, true);
        break;
    case 'l':
        if (privateMode && p1 == 1049) emit alternateScreenBuffer(false);
        else emit setMode(p1, false);
        break;
    case 's': emit saveCursor(); break;
    case 'u': emit restoreCursor(); break;
    }
}

void AnsiParser::handleOscSequence()
{
    // OSC format: Ps ; Pt
    int sep = m_oscBuf.indexOf(';');
    if (sep > 0) {
        int code = m_oscBuf.left(sep).toInt();
        QString text = m_oscBuf.mid(sep + 1);
        if (code == 0 || code == 2) {
            emit setTitle(text);
        }
    }
    m_oscBuf.clear();
}

void AnsiParser::handleEscapeSequence(QChar ch)
{
    switch (ch.unicode()) {
    case '7': emit saveCursor(); break;
    case '8': emit restoreCursor(); break;
    case 'M': emit scrollDown(1); break;
    case 'D': emit lineFeed(); break;
    case 'E': emit carriageReturn(); emit lineFeed(); break;
    case 'c': reset(); break; // Reset
    }
}
