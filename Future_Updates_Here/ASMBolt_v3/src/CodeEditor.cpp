#include "CodeEditor.h"
#include "Theme.h"
#include <QPainter>
#include <QTextBlock>
#include <QKeyEvent>
#include <QFontMetrics>

class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(CodeEditor *e) : QWidget(e), editor_(e) {}
    QSize sizeHint() const override { return QSize(editor_->lineNumberAreaWidth(), 0); }
protected:
    void paintEvent(QPaintEvent *ev) override { editor_->lineNumberAreaPaintEvent(ev); }
private:
    CodeEditor *editor_;
};

CodeEditor::CodeEditor(QWidget *parent) : QPlainTextEdit(parent)
{
    gutter_ = new LineNumberArea(this);

    QFont f;
    f.setFamilies({"JetBrains Mono", "Cascadia Code", "Cascadia Mono", "Consolas", "DejaVu Sans Mono", "monospace"});
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(11);
    setFont(f);
    setTabStopDistance(4 * QFontMetricsF(f).horizontalAdvance(' '));
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFrameShape(QFrame::NoFrame);

    connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditor::refreshSelections);
    updateLineNumberAreaWidth();
    refreshSelections();
}

int CodeEditor::lineNumberAreaWidth() const
{
    int digits = 1;
    int mx = qMax(1, blockCount());
    while (mx >= 10) { mx /= 10; ++digits; }
    digits = qMax(digits, 3);
    return 30 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void CodeEditor::updateLineNumberAreaWidth()
{
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void CodeEditor::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy) gutter_->scroll(0, dy);
    else gutter_->update(0, rect.y(), gutter_->width(), rect.height());
    if (rect.contains(viewport()->rect())) updateLineNumberAreaWidth();
}

void CodeEditor::paintEvent(QPaintEvent *e)
{
    QPlainTextEdit::paintEvent(e);
    QPainter p(viewport());
    p.setPen(QPen(QColor(92, 100, 130, 38), 1, Qt::DotLine));
    const int step = qMax(1, qRound(QFontMetricsF(font()).horizontalAdvance(' ') * indentWidth_));
    for (int x = step; x < viewport()->width(); x += step) p.drawLine(x, 0, x, viewport()->height());
}

void CodeEditor::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    const QRect cr = contentsRect();
    gutter_->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
}

void CodeEditor::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter p(gutter_);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(event->rect(), Theme::panel);
    p.setPen(Theme::border);
    p.drawLine(gutter_->width() - 1, event->rect().top(), gutter_->width() - 1, event->rect().bottom());

    QTextBlock block = firstVisibleBlock();
    int number = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());
    const int curLine = textCursor().blockNumber();

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const int line = number + 1;
            const int h = fontMetrics().height();
            p.setPen(number == curLine ? Theme::text : Theme::comment);
            p.drawText(0, top, gutter_->width() - 12, h, Qt::AlignRight | Qt::AlignVCenter, QString::number(line));
            if (diag_.contains(line) || indentDiag_.contains(line)) {
                p.setPen(Qt::NoPen);
                const int severity = qMax(diag_.value(line, 0), indentDiag_.value(line, 0));
                p.setBrush(severity >= 2 ? Theme::red : Theme::orange);
                p.drawEllipse(QPointF(11, top + h / 2.0), 4.0, 4.0);
            }
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++number;
    }
}

void CodeEditor::setDiagnostics(const QMap<int, int> &lines)
{
    diag_ = lines;
    refreshSelections();
    gutter_->update();
}

void CodeEditor::clearDiagnostics() { diag_.clear(); refreshSelections(); }

void CodeEditor::setIndentationDiagnostics(const QMap<int, int> &lines)
{ indentDiag_ = lines; refreshSelections(); }

void CodeEditor::setIndentWidth(int columns)
{ indentWidth_ = qBound(2, columns, 8); setTabStopDistance(indentWidth_ * QFontMetricsF(font()).horizontalAdvance(' ')); viewport()->update(); }

void CodeEditor::setAutoIndent(bool enabled) { autoIndent_ = enabled; }

void CodeEditor::setEditorFont(const QFont &font)
{ setFont(font); setTabStopDistance(indentWidth_ * QFontMetricsF(font).horizontalAdvance(' ')); updateLineNumberAreaWidth(); gutter_->update(); viewport()->update(); }

void CodeEditor::goToLine(int line)
{
    QTextBlock b = document()->findBlockByNumber(qMax(0, line - 1));
    if (!b.isValid()) return;
    QTextCursor c(b);
    setTextCursor(c);
    centerCursor();
    setFocus();
}

void CodeEditor::toggleComment()
{
    const Dialect d = dialect();
    const QString mark = d == Dialect::Gas ? "#" : (d == Dialect::C || d == Dialect::Cpp || d == Dialect::Rust || d == Dialect::Arm) ? "//" : ";";
    QTextCursor c = textCursor();
    QTextBlock first = document()->findBlock(c.selectionStart());
    QTextBlock last = document()->findBlock(qMax(c.selectionStart(), c.selectionEnd() - (c.hasSelection() ? 1 : 0)));
    bool all = true;
    for (QTextBlock b = first; b.isValid() && b.blockNumber() <= last.blockNumber(); b = b.next())
        if (!b.text().trimmed().isEmpty() && !b.text().trimmed().startsWith(mark)) all = false;
    c.beginEditBlock();
    for (QTextBlock b = first; b.isValid() && b.blockNumber() <= last.blockNumber(); b = b.next()) {
        const QString t = b.text();
        if (t.trimmed().isEmpty()) continue;
        int lead = 0;
        while (lead < t.size() && t[lead].isSpace()) ++lead;
        QTextCursor e(b);
        e.setPosition(b.position() + lead);
        if (all) {
            int n = mark.size();
            if (t.mid(lead + n).startsWith(' ')) ++n;
            e.setPosition(b.position() + lead + n, QTextCursor::KeepAnchor);
            e.removeSelectedText();
        } else {
            e.insertText(mark + " ");
        }
    }
    c.endEditBlock();
}

void CodeEditor::refreshSelections()
{
    QList<QTextEdit::ExtraSelection> sels;

    for (auto it = diag_.constBegin(); it != diag_.constEnd(); ++it) {
        QTextBlock b = document()->findBlockByNumber(it.key() - 1);
        if (!b.isValid()) continue;
        QTextEdit::ExtraSelection s;
        QColor c = it.value() >= 2 ? Theme::red : Theme::orange;
        c.setAlpha(36);
        s.format.setBackground(c);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = QTextCursor(b);
        sels.append(s);
    }
    for (auto it = indentDiag_.constBegin(); it != indentDiag_.constEnd(); ++it) {
        if (diag_.contains(it.key())) continue;
        QTextBlock b = document()->findBlockByNumber(it.key() - 1);
        if (!b.isValid()) continue;
        QTextEdit::ExtraSelection s;
        QColor c = it.value() >= 2 ? Theme::red : Theme::orange;
        c.setAlpha(24);
        s.format.setBackground(c);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = QTextCursor(b);
        sels.append(s);
    }

    if (!isReadOnly()) {
        QTextEdit::ExtraSelection s;
        QColor c = Theme::panel2;
        c.setAlpha(190);
        s.format.setBackground(c);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = textCursor();
        s.cursor.clearSelection();
        sels.append(s);
    }
    setExtraSelections(sels);
    gutter_->update();
}

void CodeEditor::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Tab && !(e->modifiers() & Qt::ControlModifier)) {
        QTextCursor c = textCursor();
        if (e->modifiers() & Qt::ShiftModifier) {
            const QString line = c.block().text();
            int leading = 0; while (leading < line.size() && (line[leading] == ' ' || line[leading] == '\t')) ++leading;
            if (c.positionInBlock() <= leading && leading > 0) {
                const int remove = line.startsWith('\t') ? 1 : qMin(indentWidth_, c.positionInBlock());
                c.setPosition(c.position() - remove); c.setPosition(c.position() + remove, QTextCursor::KeepAnchor); c.removeSelectedText(); setTextCursor(c);
            }
        } else if (c.hasSelection()) {
            const int from = document()->findBlock(c.selectionStart()).blockNumber();
            const int to = document()->findBlock(c.selectionEnd() - 1).blockNumber();
            c.beginEditBlock();
            for (int i = from; i <= to; ++i) QTextCursor(document()->findBlockByNumber(i)).insertText(QString(indentWidth_, ' '));
            c.endEditBlock();
        } else {
            insertPlainText(QString(indentWidth_, ' '));
        }
        return;
    }
    if (e->key() == Qt::Key_Backspace && !textCursor().hasSelection()) {
        QTextCursor c = textCursor(); const QString line = c.block().text();
        int leading = 0; while (leading < line.size() && (line[leading] == ' ' || line[leading] == '\t')) ++leading;
        if (c.positionInBlock() > 0 && c.positionInBlock() <= leading) {
            const int remove = line.left(c.positionInBlock()).endsWith('\t') ? 1 : qMin(indentWidth_, c.positionInBlock());
            c.setPosition(c.position() - remove); c.setPosition(c.position() + remove, QTextCursor::KeepAnchor); c.removeSelectedText(); setTextCursor(c); return;
        }
    }
    if (autoIndent_ && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)) {
        const QString line = textCursor().block().text();
        int n = 0;
        while (n < line.size() && (line[n] == ' ' || line[n] == '\t')) ++n;
        const Dialect d = dialect();
        const bool brace = (d == Dialect::C || d == Dialect::Cpp || d == Dialect::Rust) &&
                           line.left(textCursor().positionInBlock()).trimmed().endsWith('{');
        QPlainTextEdit::keyPressEvent(e);
        insertPlainText(line.left(n) + QString(brace ? indentWidth_ : 0, ' '));
        return;
    }
    QPlainTextEdit::keyPressEvent(e);
}
