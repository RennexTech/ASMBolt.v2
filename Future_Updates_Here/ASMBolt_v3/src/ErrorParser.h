#pragma once
#include <QString>

struct Diagnostic {
    QString file;
    int line = 0;
    int severity = 2;   // 1 = warning, 2 = error
    QString message;
};

class ErrorParser
{
public:
    void reset();
    // Returns true when `line` is a diagnostic (and fills `out`).
    bool parse(const QString &line, Diagnostic &out);

private:
    int fasmLine_ = 0;
    QString fasmFile_;
    QString rustMsg_;
    int rustSev_ = 2;
};
