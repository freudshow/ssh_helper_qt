#include "TerminalWidget.h"
#include <QPainter>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QClipboard>
#include <QApplication>
#include <QInputMethod>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QVBoxLayout>

TerminalWidget::TerminalWidget(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled, true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setMouseTracking(true);

    // Default font
    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_font.setStyleHint(QFont::Monospace);
    m_font.setFixedPitch(true);

    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance('M');
    m_charHeight = fm.height();

    // Create components
    m_sshSession = new SshSession(this);
    m_parser = new AnsiParser(this);
    m_buffer = new TerminalBuffer(this);

    // Scrollbar
    m_scrollBar = new QScrollBar(Qt::Vertical, this);
    m_scrollBar->setRange(0, 0);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addStretch(1);
    layout->addWidget(m_scrollBar);
    setLayout(layout);

    // Cursor blink timer
    m_cursorTimer = new QTimer(this);
    m_cursorTimer->setInterval(500);
    connect(m_cursorTimer, &QTimer::timeout, this, &TerminalWidget::onCursorBlink);
    m_cursorTimer->start();

    // Context menu
    m_contextMenu = new QMenu(this);
    m_contextMenu->addAction("Copy", this, &TerminalWidget::copySelection);
    m_contextMenu->addAction("Paste", this, &TerminalWidget::pasteClipboard);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction("Select All", this, &TerminalWidget::selectAll);
    m_contextMenu->addSeparator();
    m_contextMenu->addAction("Clear Scrollback", [this]() {
        m_buffer->setAlternateBuffer(false);
        m_buffer->clear();
        update();
    });

    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, &TerminalWidget::onContextMenu);

    // Connect SSH signals
    connect(m_sshSession, &SshSession::dataReceived, this, &TerminalWidget::onDataReceived);
    connect(m_sshSession, &SshSession::connected, [this]() { onConnectionChanged(true); });
    connect(m_sshSession, &SshSession::disconnected, [this]() { onConnectionChanged(false); });
    connect(m_sshSession, &SshSession::errorOccurred, [this](const QString &err) {
        // Display error in terminal
        QByteArray errData = QString("\r\n\x1b[31m[Error] %1\x1b[0m\r\n").arg(err).toUtf8();
        onDataReceived(errData);
        emit errorOccurred(err);
    });

    // Connect parser signals
    setupConnections();

    // Set palette
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(30, 30, 30));
    setPalette(pal);
}

TerminalWidget::~TerminalWidget()
{
    disconnectFromHost();
}

void TerminalWidget::setupConnections()
{
    connect(m_parser, &AnsiParser::charactersReady, this, &TerminalWidget::onCharactersReady);
    connect(m_parser, &AnsiParser::cursorUp, [this](int n) { m_buffer->moveCursor(-n, 0); update(); });
    connect(m_parser, &AnsiParser::cursorDown, [this](int n) { m_buffer->moveCursor(n, 0); update(); });
    connect(m_parser, &AnsiParser::cursorForward, [this](int n) { m_buffer->moveCursor(0, n); update(); });
    connect(m_parser, &AnsiParser::cursorBack, [this](int n) { m_buffer->moveCursor(0, -n); update(); });
    connect(m_parser, &AnsiParser::cursorPosition, this, &TerminalWidget::onCursorPosition);
    connect(m_parser, &AnsiParser::eraseDisplay, this, &TerminalWidget::onEraseDisplay);
    connect(m_parser, &AnsiParser::eraseLine, this, &TerminalWidget::onEraseLine);
    connect(m_parser, &AnsiParser::scrollUp, [this](int n) { m_buffer->scrollUp(n); update(); });
    connect(m_parser, &AnsiParser::scrollDown, [this](int n) { m_buffer->scrollDown(n); update(); });
    connect(m_parser, &AnsiParser::setAttribute, this, &TerminalWidget::onSetAttribute);
    connect(m_parser, &AnsiParser::setTitle, this, &TerminalWidget::onSetTitle);
    connect(m_parser, &AnsiParser::insertLines, [this](int n) { m_buffer->insertLines(n); update(); });
    connect(m_parser, &AnsiParser::deleteLines, [this](int n) { m_buffer->deleteLines(n); update(); });
    connect(m_parser, &AnsiParser::lineFeed, [this]() {
        m_buffer->lineFeed();
        scrollToBottom();
        update();
    });
    connect(m_parser, &AnsiParser::carriageReturn, [this]() {
        m_buffer->carriageReturn();
        update();
    });
    connect(m_parser, &AnsiParser::backspace, [this]() { m_buffer->backspace(); update(); });
    connect(m_parser, &AnsiParser::tab, [this]() { m_buffer->tab(); update(); });
    connect(m_parser, &AnsiParser::bell, [this]() { QApplication::beep(); });
    connect(m_parser, &AnsiParser::saveCursor, [this]() { m_buffer->saveCursor(); });
    connect(m_parser, &AnsiParser::restoreCursor, [this]() { m_buffer->restoreCursor(); update(); });
    connect(m_parser, &AnsiParser::alternateScreenBuffer, [this](bool enable) {
        m_buffer->setAlternateBuffer(enable);
        update();
    });
    connect(m_parser, &AnsiParser::setMode, [](int, bool) { /* Mode changes */ });
}

void TerminalWidget::setSessionInfo(const SessionInfo &info)
{
    m_sessionInfo = info;
    if (!info.fontFamily.isEmpty()) {
        m_font = QFont(info.fontFamily, info.fontSize);
        m_font.setStyleHint(QFont::Monospace);
        m_font.setFixedPitch(true);
    } else {
        m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        m_font.setPointSize(info.fontSize);
        m_font.setStyleHint(QFont::Monospace);
        m_font.setFixedPitch(true);
    }

    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance('M');
    m_charHeight = fm.height();
    recalcSize();
}

void TerminalWidget::connectToHost()
{
    if (m_sessionInfo.host.isEmpty()) {
        onDataReceived("\r\n[No host configured]\r\n");
        return;
    }
    m_buffer->clear();
    m_sshSession->resizeTerminal(m_cols, m_rows);
    m_sshSession->connectToHost(m_sessionInfo.host, m_sessionInfo.port,
        m_sessionInfo.username, m_sessionInfo.password, m_sessionInfo.keyFile);
}

void TerminalWidget::disconnectFromHost()
{
    m_sshSession->disconnectFromHost();
}

bool TerminalWidget::isConnected() const
{
    return m_sshSession->state() == SshSession::Connected;
}

void TerminalWidget::setFont(const QFont &font)
{
    m_font = font;
    QFontMetrics fm(m_font);
    m_charWidth = fm.horizontalAdvance('M');
    m_charHeight = fm.height();
    recalcSize();
    update();
}

void TerminalWidget::sendCommand(const QString &cmd)
{
    const QString command = cmd.trimmed();
    if (command.isEmpty() || !m_sshSession->isShellOpen()) {
        return;
    }

    recordCommand(command);
    m_inputLine.clear();
    sendData((command + "\n").toUtf8());
}

void TerminalWidget::sendData(const QByteArray &data)
{
    if (m_sshSession->isShellOpen()) {
        m_sshSession->writeShell(data);
    }
}

void TerminalWidget::onDataReceived(const QByteArray &data)
{
    m_scrollOffset = 0;
    m_parser->process(data);
    scrollToBottom();
}

void TerminalWidget::onConnectionChanged(bool connected)
{
    emit connectionStateChanged(connected);
    update();
}

void TerminalWidget::onCharactersReady(const QString &text, const CharAttributes &attrs)
{
    m_buffer->writeText(text, attrs);
    update();
}

void TerminalWidget::onCursorPosition(int row, int col)
{
    m_buffer->setCursor(row, col);
    update();
}

void TerminalWidget::onEraseDisplay(int mode)
{
    m_buffer->eraseDisplay(mode);
    update();
}

void TerminalWidget::onEraseLine(int mode)
{
    m_buffer->eraseLine(mode);
    update();
}

void TerminalWidget::onSetAttribute(const QVector<int> &params)
{
    CharAttributes &attrs = m_parser->currentAttributes();

    if (params.isEmpty()) {
        attrs = CharAttributes();
        return;
    }

    for (int i = 0; i < params.size(); ++i) {
        int p = params[i];
        switch (p) {
        case 0: attrs = CharAttributes(); break;
        case 1: attrs.bold = true; break;
        case 2: attrs.dim = true; break;
        case 3: attrs.italic = true; break;
        case 4: attrs.underline = true; break;
        case 5: attrs.blink = true; break;
        case 7: attrs.inverse = true; break;
        case 9: attrs.strikethrough = true; break;
        case 22: attrs.bold = false; attrs.dim = false; break;
        case 23: attrs.italic = false; break;
        case 24: attrs.underline = false; break;
        case 25: attrs.blink = false; break;
        case 27: attrs.inverse = false; break;
        case 29: attrs.strikethrough = false; break;
        // Foreground colors
        case 30: attrs.fg = Black; break;
        case 31: attrs.fg = Red; break;
        case 32: attrs.fg = Green; break;
        case 33: attrs.fg = Yellow; break;
        case 34: attrs.fg = Blue; break;
        case 35: attrs.fg = Magenta; break;
        case 36: attrs.fg = Cyan; break;
        case 37: attrs.fg = White; break;
        case 38: // Extended fg
            if (i + 1 < params.size() && params[i + 1] == 5 && i + 2 < params.size()) {
                // 256 color - map to 16 colors approx
                attrs.fg = (AnsiColor)(params[i + 2] % 16);
                i += 2;
            }
            break;
        case 39: attrs.fg = Default; break;
        // Background colors
        case 40: attrs.bg = Black; break;
        case 41: attrs.bg = Red; break;
        case 42: attrs.bg = Green; break;
        case 43: attrs.bg = Yellow; break;
        case 44: attrs.bg = Blue; break;
        case 45: attrs.bg = Magenta; break;
        case 46: attrs.bg = Cyan; break;
        case 47: attrs.bg = White; break;
        case 48: // Extended bg
            if (i + 1 < params.size() && params[i + 1] == 5 && i + 2 < params.size()) {
                attrs.bg = (AnsiColor)(params[i + 2] % 16);
                i += 2;
            }
            break;
        case 49: attrs.bg = Default; break;
        // Bright foreground
        case 90: attrs.fg = BrightBlack; break;
        case 91: attrs.fg = BrightRed; break;
        case 92: attrs.fg = BrightGreen; break;
        case 93: attrs.fg = BrightYellow; break;
        case 94: attrs.fg = BrightBlue; break;
        case 95: attrs.fg = BrightMagenta; break;
        case 96: attrs.fg = BrightCyan; break;
        case 97: attrs.fg = BrightWhite; break;
        // Bright background
        case 100: attrs.bg = BrightBlack; break;
        case 101: attrs.bg = BrightRed; break;
        case 102: attrs.bg = BrightGreen; break;
        case 103: attrs.bg = BrightYellow; break;
        case 104: attrs.bg = BrightBlue; break;
        case 105: attrs.bg = BrightMagenta; break;
        case 106: attrs.bg = BrightCyan; break;
        case 107: attrs.bg = BrightWhite; break;
        }
    }
}

void TerminalWidget::onSetTitle(const QString &title)
{
    emit titleChanged(title);
}

void TerminalWidget::onCursorBlink()
{
    if (hasFocus()) {
        m_cursorVisible = !m_cursorVisible;
        update();
    }
}

void TerminalWidget::recordCommand(const QString &cmd)
{
    const QString command = cmd.trimmed();
    if (command.isEmpty()) {
        return;
    }

    CommandManager::instance()->addToHistory(command);
    emit commandEntered(command);
}

void TerminalWidget::appendLocalInput(const QString &text)
{
    if (text.isEmpty()) {
        return;
    }

    for (const QChar ch : text) {
        if (ch == '\r' || ch == '\n') {
            submitLocalInput();
        } else {
            m_inputLine.append(ch);
        }
    }
}

void TerminalWidget::submitLocalInput()
{
    if (m_sshSession->isShellOpen()) {
        recordCommand(m_inputLine);
    }
    m_inputLine.clear();
}

void TerminalWidget::recalcSize()
{
    int availW = width() - m_scrollBar->width();
    int availH = height();
    int newCols = qMax(availW / m_charWidth, 10);
    int newRows = qMax(availH / m_charHeight, 4);

    if (newCols != m_cols || newRows != m_rows) {
        m_cols = newCols;
        m_rows = newRows;
        m_buffer->resize(m_cols, m_rows);
        if (m_sshSession->state() == SshSession::Connected) {
            m_sshSession->resizeTerminal(m_cols, m_rows);
        }
    }

    m_scrollBar->setPageStep(m_rows);
}

void TerminalWidget::scrollToBottom()
{
    m_scrollOffset = 0;
    m_scrollBar->setValue(m_scrollBar->maximum());
}

QColor TerminalWidget::ansiColorToQColor(AnsiColor color, bool bg) const
{
    // Dark theme colors (WindTerm-like)
    static const QColor fgColors[] = {
        QColor(0, 0, 0),        // Black
        QColor(205, 49, 49),    // Red
        QColor(13, 188, 121),   // Green
        QColor(229, 229, 16),   // Yellow
        QColor(36, 114, 200),   // Blue
        QColor(188, 63, 188),   // Magenta
        QColor(17, 168, 205),   // Cyan
        QColor(229, 229, 229),  // White
        QColor(204, 204, 204),  // Default
        QColor(102, 102, 102),  // BrightBlack
        QColor(241, 76, 76),    // BrightRed
        QColor(35, 209, 139),   // BrightGreen
        QColor(245, 245, 67),   // BrightYellow
        QColor(59, 142, 234),   // BrightBlue
        QColor(214, 112, 214),  // BrightMagenta
        QColor(41, 184, 219),   // BrightCyan
        QColor(255, 255, 255)   // BrightWhite
    };

    static const QColor bgColors[] = {
        QColor(0, 0, 0),        // Black
        QColor(153, 0, 0),      // Red
        QColor(0, 102, 0),      // Green
        QColor(102, 102, 0),    // Yellow
        QColor(0, 0, 153),      // Blue
        QColor(102, 0, 102),    // Magenta
        QColor(0, 102, 102),    // Cyan
        QColor(192, 192, 192),  // White
        QColor(30, 30, 30),     // Default (terminal bg)
        QColor(76, 76, 76),     // BrightBlack
        QColor(204, 0, 0),      // BrightRed
        QColor(0, 153, 0),      // BrightGreen
        QColor(153, 153, 0),    // BrightYellow
        QColor(0, 0, 204),      // BrightBlue
        QColor(153, 0, 153),    // BrightMagenta
        QColor(0, 153, 153),    // BrightCyan
        QColor(255, 255, 255)   // BrightWhite
    };

    int idx = (int)color;
    if (idx < 0 || idx > 16) idx = 8; // Default
    return bg ? bgColors[idx] : fgColors[idx];
}

void TerminalWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setFont(m_font);

    int paintW = width() - m_scrollBar->width();

    // Background
    p.fillRect(0, 0, paintW, height(), QColor(30, 30, 30));

    QFontMetrics fm(m_font);
    int ascent = fm.ascent();

    // Draw cells
    for (int r = 0; r < m_rows && r < m_buffer->rows(); ++r) {
        int y = r * m_charHeight;
        if (y > height()) break;

        for (int c = 0; c < m_cols && c < m_buffer->cols(); ++c) {
            const TerminalCell &cell = m_buffer->cell(r, c);
            int x = c * m_charWidth;

            // Determine colors
            QColor fg = ansiColorToQColor(cell.attrs.fg, false);
            QColor bg = ansiColorToQColor(cell.attrs.bg, true);

            if (cell.attrs.inverse) {
                std::swap(fg, bg);
            }
            if (cell.attrs.bold) {
                // Make bold colors brighter
                if (cell.attrs.fg < BrightBlack) {
                    fg = ansiColorToQColor((AnsiColor)(cell.attrs.fg + 8), false);
                }
            }
            if (cell.attrs.dim) {
                fg = fg.darker(150);
            }

            // Background
            if (cell.attrs.bg != Default || cell.attrs.inverse) {
                p.fillRect(x, y, m_charWidth, m_charHeight, bg);
            }

            // Character
            if (cell.ch != ' ' && cell.ch.unicode() != 0) {
                p.setPen(fg);
                if (cell.attrs.bold) {
                    QFont f = p.font();
                    f.setBold(true);
                    p.setFont(f);
                }
                if (cell.attrs.italic) {
                    QFont f = p.font();
                    f.setItalic(true);
                    p.setFont(f);
                }

                p.drawText(x, y + ascent, QString(cell.ch));

                if (cell.attrs.bold || cell.attrs.italic) {
                    p.setFont(m_font);
                }

                // Underline
                if (cell.attrs.underline) {
                    p.setPen(fg);
                    p.drawLine(x, y + m_charHeight - 1, x + m_charWidth, y + m_charHeight - 1);
                }
                // Strikethrough
                if (cell.attrs.strikethrough) {
                    p.setPen(fg);
                    int strikeY = y + m_charHeight / 2;
                    p.drawLine(x, strikeY, x + m_charWidth, strikeY);
                }
            }

            // Selection highlight
            if (m_selStartRow >= 0) {
                bool inSel = false;
                if (r > m_selStartRow && r < m_selEndRow) inSel = true;
                else if (r == m_selStartRow && r == m_selEndRow && c >= m_selStartCol && c <= m_selEndCol) inSel = true;
                else if (r == m_selStartRow && c >= m_selStartCol) inSel = true;
                else if (r == m_selEndRow && c <= m_selEndCol) inSel = true;

                if (inSel) {
                    p.fillRect(x, y, m_charWidth, m_charHeight, QColor(51, 153, 255, 80));
                }
            }
        }
    }

    // Draw cursor
    if (hasFocus() && m_cursorVisible) {
        int cx = m_buffer->cursorCol() * m_charWidth;
        int cy = m_buffer->cursorRow() * m_charHeight;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(200, 200, 200, 180));
        p.drawRect(cx, cy, m_charWidth, m_charHeight);
    }
}

void TerminalWidget::resizeEvent(QResizeEvent *)
{
    recalcSize();
    m_sshSession->resizeTerminal(m_cols, m_rows);
    m_scrollBar->setGeometry(width() - m_scrollBar->sizeHint().width(), 0,
                             m_scrollBar->sizeHint().width(), height());
}

void TerminalWidget::keyPressEvent(QKeyEvent *event)
{
    m_cursorVisible = true;
    m_cursorTimer->start();

    QByteArray data;

    // Handle modifiers
    bool ctrl = event->modifiers() & Qt::ControlModifier;
    if (ctrl && event->key() == Qt::Key_C) {
        m_inputLine.clear();
        sendData("\x03");
        return;
    }
    if (ctrl && event->key() == Qt::Key_V) {
        pasteClipboard();
        return;
    }
    if (ctrl && event->key() == Qt::Key_A) {
        selectAll();
        return;
    }

    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        submitLocalInput();
        data = "\r";
        break;
    case Qt::Key_Backspace:
        if (!m_inputLine.isEmpty()) {
            m_inputLine.chop(1);
        }
        data = "\x7f";
        break;
    case Qt::Key_Tab:
        data = "\t";
        break;
    case Qt::Key_Escape:
        data = "\033";
        break;
    case Qt::Key_Up:
        data = "\033[A";
        break;
    case Qt::Key_Down:
        data = "\033[B";
        break;
    case Qt::Key_Right:
        data = "\033[C";
        break;
    case Qt::Key_Left:
        data = "\033[D";
        break;
    case Qt::Key_Home:
        data = "\033[H";
        break;
    case Qt::Key_End:
        data = "\033[F";
        break;
    case Qt::Key_Delete:
        data = "\033[3~";
        break;
    case Qt::Key_Insert:
        data = "\033[2~";
        break;
    case Qt::Key_PageUp:
        data = "\033[5~";
        break;
    case Qt::Key_PageDown:
        data = "\033[6~";
        break;
    case Qt::Key_F1:
        data = "\033OP"; break;
    case Qt::Key_F2:
        data = "\033OQ"; break;
    case Qt::Key_F3:
        data = "\033OR"; break;
    case Qt::Key_F4:
        data = "\033OS"; break;
    case Qt::Key_F5:
        data = "\033[15~"; break;
    case Qt::Key_F6:
        data = "\033[17~"; break;
    case Qt::Key_F7:
        data = "\033[18~"; break;
    case Qt::Key_F8:
        data = "\033[19~"; break;
    case Qt::Key_F9:
        data = "\033[20~"; break;
    case Qt::Key_F10:
        data = "\033[21~"; break;
    case Qt::Key_F11:
        data = "\033[23~"; break;
    case Qt::Key_F12:
        data = "\033[24~"; break;
    default:
        if (ctrl) {
            int key = event->key();
            if (key == Qt::Key_U) {
                m_inputLine.clear();
            }
            if (key >= Qt::Key_A && key <= Qt::Key_Z) {
                char c = (char)(key - Qt::Key_A + 1);
                data = QByteArray(1, c);
            }
        } else {
            QString text = event->text();
            if (!text.isEmpty()) {
                QString printableText;
                for (const QChar ch : text) {
                    if (ch.isPrint()) {
                        printableText.append(ch);
                    }
                }
                appendLocalInput(printableText);
                data = text.toUtf8();
            }
        }
        break;
    }

    if (!data.isEmpty()) {
        sendData(data);
        m_scrollOffset = 0;
    }
}

void TerminalWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_selecting = true;
        m_selStartRow = rowFromY(event->pos().y());
        m_selStartCol = colFromX(event->pos().x());
        m_selEndRow = m_selStartRow;
        m_selEndCol = m_selStartCol;
        update();
    } else if (event->button() == Qt::MiddleButton) {
        // Middle-click paste from selection
        QString text = QApplication::clipboard()->supportsSelection()
            ? QApplication::clipboard()->text(QClipboard::Selection)
            : QApplication::clipboard()->text();
        if (!text.isEmpty()) {
            appendLocalInput(text);
            sendData(text.toUtf8());
        }
    }
}

void TerminalWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_selecting) {
        m_selEndRow = rowFromY(event->pos().y());
        m_selEndCol = colFromX(event->pos().x());

        // Ensure start <= end
        if (m_selStartRow > m_selEndRow ||
            (m_selStartRow == m_selEndRow && m_selStartCol > m_selEndCol)) {
            std::swap(m_selStartRow, m_selEndRow);
            std::swap(m_selStartCol, m_selEndCol);
        }
        update();
    }
}

void TerminalWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_selecting = false;
        // Copy selection to clipboard
        QString text = selectedText();
        if (!text.isEmpty()) {
            QApplication::clipboard()->setText(text);
            if (QApplication::clipboard()->supportsSelection()) {
                QApplication::clipboard()->setText(text, QClipboard::Selection);
            }
        }
    }
}

void TerminalWidget::wheelEvent(QWheelEvent *event)
{
    int delta = event->angleDelta().y();
    int lines = delta / 120 * 3;
    m_scrollOffset = qBound(0, m_scrollOffset - lines, m_buffer->scrollbackLines());
    m_scrollBar->setValue(m_scrollBar->maximum() - m_scrollOffset);
    update();
}

void TerminalWidget::focusInEvent(QFocusEvent *)
{
    m_cursorVisible = true;
    m_cursorTimer->start();
    update();
}

void TerminalWidget::focusOutEvent(QFocusEvent *)
{
    m_cursorTimer->stop();
    m_cursorVisible = true;
    update();
}

void TerminalWidget::inputMethodEvent(QInputMethodEvent *event)
{
    if (!event->commitString().isEmpty()) {
        appendLocalInput(event->commitString());
        sendData(event->commitString().toUtf8());
    }
}

QVariant TerminalWidget::inputMethodQuery(Qt::InputMethodQuery query) const
{
    if (query == Qt::ImCursorRectangle) {
        int cx = m_buffer->cursorCol() * m_charWidth;
        int cy = m_buffer->cursorRow() * m_charHeight;
        return QRect(cx, cy, m_charWidth, m_charHeight);
    }
    return QWidget::inputMethodQuery(query);
}

bool TerminalWidget::event(QEvent *event)
{
    return QWidget::event(event);
}

QSize TerminalWidget::sizeHint() const
{
    return QSize(m_cols * m_charWidth + m_scrollBar->sizeHint().width(),
                 m_rows * m_charHeight);
}

int TerminalWidget::colFromX(int x) const
{
    return qBound(0, x / m_charWidth, m_cols - 1);
}

int TerminalWidget::rowFromY(int y) const
{
    return qBound(0, y / m_charHeight, m_rows - 1);
}

void TerminalWidget::copySelection()
{
    QString text = selectedText();
    if (!text.isEmpty()) {
        QApplication::clipboard()->setText(text);
    }
}

void TerminalWidget::pasteClipboard()
{
    QString text = QApplication::clipboard()->text();
    if (!text.isEmpty()) {
        appendLocalInput(text);
        sendData(text.toUtf8());
    }
}

void TerminalWidget::selectAll()
{
    m_selStartRow = 0;
    m_selStartCol = 0;
    m_selEndRow = m_buffer->rows() - 1;
    m_selEndCol = m_buffer->cols() - 1;
    update();
}

QString TerminalWidget::selectedText() const
{
    if (m_selStartRow < 0) return QString();

    QString text;
    for (int r = m_selStartRow; r <= m_selEndRow && r < m_buffer->rows(); ++r) {
        int startCol = (r == m_selStartRow) ? m_selStartCol : 0;
        int endCol = (r == m_selEndRow) ? m_selEndCol : m_buffer->cols() - 1;
        for (int c = startCol; c <= endCol && c < m_buffer->cols(); ++c) {
            text.append(m_buffer->cell(r, c).ch);
        }
        if (r < m_selEndRow) text.append('\n');
    }
    return text;
}

QString TerminalWidget::allText() const
{
    return m_buffer->allText();
}

void TerminalWidget::onContextMenu(const QPoint &pos)
{
    m_contextMenu->exec(mapToGlobal(pos));
}
