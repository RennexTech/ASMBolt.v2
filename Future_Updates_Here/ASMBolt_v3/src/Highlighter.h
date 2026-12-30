#pragma once
#include <QSyntaxHighlighter>
#include <QRegularExpression>
#include <QTextCharFormat>
#include <QVector>
#include "Dialect.h"

class Highlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit Highlighter(QTextDocument *doc);
    void setDialect(Dialect d);
    Dialect dialect() const { return dialect_; }

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule { QRegularExpression re; QTextCharFormat fmt; int group = 0; };
    void rebuild();
    void addRule(const QString &pattern, const QColor &c, bool bold = false, bool italic = false, int group = 0);

    QVector<Rule> rules_;
    QStringList commentMarks_;
    QTextCharFormat strFmt_, cmtFmt_;
    Dialect dialect_ = Dialect::Nasm;
};
