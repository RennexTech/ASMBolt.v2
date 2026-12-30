#include "Dialect.h"
#include <QFileInfo>
#include <QRegularExpression>

namespace DialectUtil {

QString name(Dialect d)
{
    switch (d) {
    case Dialect::Auto: return "Auto-detect";
    case Dialect::Nasm: return "NASM";
    case Dialect::Masm: return "MASM";
    case Dialect::Gas:  return "GAS";
    case Dialect::Fasm: return "FASM";
    case Dialect::Arm:  return "ARM";
    case Dialect::C:    return "C";
    case Dialect::Cpp:  return "C++";
    case Dialect::Rust: return "Rust";
    }
    return {};
}

QString targetName(Target t)
{
    switch (t) {
    case Target::Win64:   return "Windows x64";
    case Target::Win32:   return "Windows x86";
    case Target::Linux64: return "Linux x64";
    case Target::Linux32: return "Linux x86";
    }
    return {};
}

bool targetIsWindows(Target t) { return t == Target::Win64 || t == Target::Win32; }
bool targetIs64(Target t) { return t == Target::Win64 || t == Target::Linux64; }

bool hostIsWindows()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

Target hostDefault() { return hostIsWindows() ? Target::Win64 : Target::Linux64; }
bool isNativeTarget(Target t) { return targetIsWindows(t) == hostIsWindows(); }

QString defaultExtension(Dialect d)
{
    switch (d) {
    case Dialect::Gas:
    case Dialect::Arm:  return "s";
    case Dialect::Fasm: return "asm";
    case Dialect::C:    return "c";
    case Dialect::Cpp:  return "cpp";
    case Dialect::Rust: return "rs";
    default:            return "asm";
    }
}

Dialect detect(const QString &t, const QString &path)
{
    using RO = QRegularExpression;
    auto has = [&](const char *re) {
        return RO(QString::fromUtf8(re), RO::MultilineOption | RO::CaseInsensitiveOption)
            .match(t).hasMatch();
    };
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "c" || ext == "h") return Dialect::C;
    if (ext == "cpp" || ext == "cc" || ext == "cxx" || ext == "hpp" || ext == "hh" || ext == "hxx") return Dialect::Cpp;
    if (ext == "rs") return Dialect::Rust;
    int nasm = 0, masm = 0, gas = 0, fasm = 0, arm = 0;

    if (ext == "fasm") fasm += 5;
    if (ext == "nasm") nasm += 5;
    if (ext == "masm") masm += 5;
    if (ext == "s" || ext == "gas") gas += 2;

    // NASM
    if (has(R"(^\s*section\s+\.\w+)")) nasm += 3;
    if (has(R"(^\s*(global|extern|default\s+rel|bits\s+(16|32|64))\b)")) nasm += 3;
    if (has(R"(^\s*%(macro|define|include|if|ifdef|ifndef|assign)\b)")) nasm += 3;
    if (has(R"(\b(resb|resw|resd|resq)\b)")) nasm += 2;
    // MASM
    if (has(R"(^\s*\.model\b)")) masm += 5;
    if (has(R"(\b(proc|endp)\b)")) masm += 3;
    if (has(R"(^\s*(extrn|public|externdef|option\s+casemap|includelib)\b)")) masm += 3;
    if (has(R"(\b(dword|qword|byte|word)\s+ptr\b)")) masm += 2;
    if (has(R"(^\s*\.(code|const|stack)\b)")) masm += 2;
    if (has(R"(^\s*end\s*\w*\s*$)")) masm += 1;
    // GAS
    if (has(R"(^\s*\.(globl|global|text|data|section|asciz|ascii|intel_syntax|att_syntax|type|size|equ|quad|long)\b)")) gas += 3;
    if (has(R"(%(r|e)?[abcd]x\b|%[re]?[sd]il?\b|\(%)")) gas += 4;
    if (has(R"(^\s*\.intel_syntax)")) gas += 3;
    // FASM
    if (has(R"(^\s*format\s+(PE|PE64|ELF|ELF64|MZ|binary|COFF)\b)")) fasm += 7;
    if (has(R"(^\s*(section|segment)\s+'|^\s*entry\s+\w+)")) fasm += 3;
    if (has(R"(^\s*(library|import)\s+\w+\s*,)")) fasm += 3;
    if (has(R"(\b(invoke|cinvoke)\b)")) fasm += 1;
    // ARM
    if (has(R"(\b(ldr|str|stp|ldp|svc|cbz|cbnz|adrp|bl|bx|movz|movk)\s+[xwr]\d)")) arm += 5;
    if (has(R"(\b[xw](\d|[12]\d|30)\s*,\s*[#\[xw=\w])") && has(R"(\b(svc|stp|ldp|adrp|cbz|csel)\b)")) arm += 4;
    if (has(R"(^\s*\.arch\b|^\s*\.cpu\b|\.thumb\b)")) arm += 3;

    struct S { Dialect d; int s; } order[] = {
        {Dialect::Fasm, fasm}, {Dialect::Arm, arm}, {Dialect::Masm, masm},
        {Dialect::Nasm, nasm}, {Dialect::Gas, gas}
    };
    Dialect best = Dialect::Nasm; int bestScore = 0;
    for (auto &o : order)
        if (o.s > bestScore) { best = o.d; bestScore = o.s; }
    if (bestScore == 0)
        return (ext == "s") ? Dialect::Gas : Dialect::Nasm;
    return best;
}

bool isAssembly(Dialect d)
{
    return d == Dialect::Nasm || d == Dialect::Masm || d == Dialect::Gas || d == Dialect::Fasm || d == Dialect::Arm;
}

bool isSourceFile(const QString &path)
{
    static const QStringList ext = {"asm", "s", "nasm", "masm", "fasm", "gas", "c", "cpp", "cc", "cxx", "rs"};
    return ext.contains(QFileInfo(path).suffix().toLower());
}

} // namespace DialectUtil
