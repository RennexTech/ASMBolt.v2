#pragma once
#include <QPlainTextEdit>
#include <QMap>
#include <QFont>
#include "Dialect.h"

class Highlighter;

class CodeEditor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit CodeEditor(QWidget *parent = nullptr);

    // Per-tab document state
    QString path;                       // empty = untitled
    QString untitledName;
    Highlighter *highlighter = nullptr;
    Dialect forced = Dialect::Auto;     // user's language override for this tab
    Dialect detected = Dialect::Nasm;
    bool crlf = false, bom = false;     // preserved on save

    Dialect dialect() const { return forced == Dialect::Auto ? detected : forced; }
    void toggleComment();

    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);

    // line -> severity (1 = warning, 2 = error)
    void setDiagnostics(const QMap<int, int> &lines);
    void clearDiagnostics();
    void goToLine(int line);
    void setIndentationDiagnostics(const QMap<int, int> &lines);
    void setIndentWidth(int columns);
    void setAutoIndent(bool enabled);
    void setEditorFont(const QFont &font);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void refreshSelections();

private:
    QWidget *gutter_;
    QMap<int, int> diag_;
    QMap<int, int> indentDiag_;
    int indentWidth_ = 4;
    bool autoIndent_ = true;
};
