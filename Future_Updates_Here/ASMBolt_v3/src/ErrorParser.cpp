#include "ErrorParser.h"
#include <QRegularExpression>

void ErrorParser::reset()
{
    fasmLine_ = 0;
    fasmFile_.clear();
    rustMsg_.clear();
}

bool ErrorParser::parse(const QString &raw, Diagnostic &out)
{
    using RE = QRegularExpression;
    static const RE ansi("\x1b\\[[0-9;]*m");
    const QString line = QString(raw).remove(ansi).trimmed();
    if (line.isEmpty()) return false;

    // MASM / ML:  file.asm(12) : error A2008: syntax error
    static const RE masm(R"(^(.+?)\((\d+)(?:,\d+)?\)\s*:\s*(fatal error|error|warning)\s+([A-Z]+\d+)\s*:\s*(.*)$)", RE::CaseInsensitiveOption);
    // NASM / GAS / GCC / ld:  file:12: error: msg   |   file:12:5: Error: msg
    static const RE gcc(R"(^(.+?):(\d+)(?::\d+)?:\s*(fatal error|error|warning)\s*:?\s*(.*)$)", RE::CaseInsensitiveOption);
    // link.exe:  LINK : fatal error LNK1561: ...   |   x.obj : error LNK2019: ...
    static const RE lnk(R"(^(?:.*?:\s*)?(fatal error|error|warning)\s+(LNK\d+)\s*:\s*(.*)$)", RE::CaseInsensitiveOption);
    // FASM:  file.asm [12]:
    static const RE fasmLoc(R"(^(.+?)\s+\[(\d+)\]:?$)");
    static const RE fasmErr(R"(^(error|warning):\s*(.*)$)", RE::CaseInsensitiveOption);

    auto sev = [](const QString &s) { return s.compare("warning", Qt::CaseInsensitive) == 0 ? 1 : 2; };

    QRegularExpressionMatch m;
    // rustc:  "error[E0425]: message"  followed by  "  --> file:line:col"
    static const RE rustHead(R"(^(error|warning)(?:\[E\d+\])?:\s*(.*)$)");
    static const RE rustLoc(R"(^-->\s*(.+?):(\d+):\d+$)");
    if (!rustMsg_.isEmpty() && (m = rustLoc.match(line)).hasMatch()) {
        out = {m.captured(1), m.captured(2).toInt(), rustSev_, rustMsg_};
        rustMsg_.clear();
        return true;
    }
    if ((m = masm.match(line)).hasMatch()) {
        out = {m.captured(1), m.captured(2).toInt(), sev(m.captured(3)), m.captured(4) + ": " + m.captured(5)};
        return true;
    }
    if ((m = lnk.match(line)).hasMatch()) {
        out = {QString(), 0, sev(m.captured(1)), m.captured(2) + ": " + m.captured(3)};
        return true;
    }
    if ((m = gcc.match(line)).hasMatch()) {
        out = {m.captured(1), m.captured(2).toInt(), sev(m.captured(3)), m.captured(4)};
        return true;
    }
    if ((m = fasmLoc.match(line)).hasMatch()) {
        fasmFile_ = m.captured(1);
        fasmLine_ = m.captured(2).toInt();
        return false;   // location line itself is just context
    }
    if (fasmLine_ > 0 && (m = fasmErr.match(line)).hasMatch()) {
        out = {fasmFile_, fasmLine_, sev(m.captured(1)), m.captured(2)};
        fasmLine_ = 0;
        return true;
    }
    if (fasmLine_ == 0 && (m = rustHead.match(line)).hasMatch()) {
        rustSev_ = sev(m.captured(1));
        rustMsg_ = m.captured(2);
        return false;
    }
    if (line.contains("undefined reference to", Qt::CaseInsensitive)) {
        out = {QString(), 0, 2, line};
        return true;
    }
    return false;
}
