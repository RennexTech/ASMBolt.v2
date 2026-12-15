#include "Builder.h"
#include "Toolchain.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

static QString N(const QString &p) { return QDir::toNativeSeparators(p); }

Builder::Builder(QObject *parent) : QObject(parent), proc_(new QProcess(this))
{
    connect(proc_, &QProcess::readyReadStandardOutput, this, [this] { drain(false); });
    connect(proc_, &QProcess::readyReadStandardError, this, [this] { drain(true); });
    connect(proc_, &QProcess::finished, this, &Builder::onFinished);
    connect(proc_, &QProcess::errorOccurred, this, &Builder::onError);
}

QString Builder::quoteArg(const QString &a)
{
    static const QRegularExpression special(R"([ "&()^|<>])");   // also cmd.exe metacharacters
    if (a.isEmpty() || a.contains(special)) {
        QString e = a;
        e.replace('"', "\\\"");
        return "\"" + e + "\"";
    }
    return a;
}

// ---------------------------------------------------------------------------
//  Planning: turns (sources, target) into a list of tool invocations.
//  Output always goes to  build/<file name>/  or  build/<project name>/.
// ---------------------------------------------------------------------------
namespace {

struct Unit {
    QString path, text, obj;
    Dialect d = Dialect::Nasm;
};

QString readSource(const QString &p)
{
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll());
}

bool rustTargetsMsvc(const QString &rustc)
{
    QProcess p;
    p.start(rustc, {"-vV"});
    return p.waitForFinished(5000) && p.readAllStandardOutput().contains("-msvc");
}

} // namespace

Plan Builder::makePlan(const BuildRequest &r) const
{
    using namespace DialectUtil;
    using RE = QRegularExpression;
    Plan p;
    Toolchain &T = Toolchain::instance();

    const bool project = !r.sources.isEmpty();
    const QStringList files = project ? r.sources : QStringList{r.srcPath};
    const QString root = project ? r.rootDir : QFileInfo(r.srcPath).absolutePath();
    const QString outName = project ? r.name : QFileInfo(r.srcPath).completeBaseName();
    p.outDir = root + "/build/" + (project ? r.name : QFileInfo(r.srcPath).fileName());
    if (!QDir().mkpath(p.outDir)) { p.error = "Could not create the output folder " + N(p.outDir); return p; }

    const bool win = targetIsWindows(r.target);
    const bool b64 = targetIs64(r.target);
    const bool native = isNativeTarget(r.target);

    QList<Unit> units;
    bool hasC = false, hasCpp = false, hasRust = false, hasAsm = false, hasMasm = false, hasGas = false, hasStart = false;
    bool windowsGui = false, unicodeGui = false;
    QSet<QString> autoWinLibs;
    QList<Unit> rust;
    for (const QString &file : files) {
        Unit u;
        u.path = file;
        u.text = readSource(file);
        u.d = project ? detect(u.text, file) : r.dialect;
        QString stem = project ? QDir(root).relativeFilePath(file) : QFileInfo(file).completeBaseName();
        stem.replace(RE(R"([\\/: ])"), "_").replace("..", "_");
        u.obj = p.outDir + "/" + stem + (win ? ".obj" : ".o");
        hasC |= u.d == Dialect::C;
        hasCpp |= u.d == Dialect::Cpp;
        hasMasm |= u.d == Dialect::Masm;
        hasGas |= u.d == Dialect::Gas;
        hasAsm |= isAssembly(u.d);
        if (isAssembly(u.d)) hasStart |= RE(R"(\b_start\b)").match(u.text).hasMatch();
        if (u.d == Dialect::C || u.d == Dialect::Cpp) {
            windowsGui |= RE(R"(\bWinMain\s*\()", RE::CaseInsensitiveOption).match(u.text).hasMatch();
            unicodeGui |= RE(R"(\bwWinMain\s*\()", RE::CaseInsensitiveOption).match(u.text).hasMatch();
            windowsGui |= unicodeGui;
            const auto uses = [&](const QString &pattern) { return RE(pattern).match(u.text).hasMatch(); };
            if (uses(R"(\b(?:TextOut|BitBlt|StretchBlt|CreateFont|CreatePen|CreateSolidBrush|SelectObject|DeleteObject|BeginPaint|EndPaint|GetStockObject|Rectangle|Ellipse|DrawText|GetTextMetrics)\w*\s*\()")) autoWinLibs.insert("gdi32");
            if (uses(R"(\b(?:CreateWindow|RegisterClass|DefWindowProc|DispatchMessage|GetMessage|SetWindowText|MessageBox|LoadCursor|LoadIcon)\w*\s*\()")) autoWinLibs.insert("user32");
            if (uses(R"(\b(?:ShellExecute|ShellExecuteEx)\w*\s*\()")) autoWinLibs.insert("shell32");
            if (uses(R"(\b(?:GetOpenFileName|GetSaveFileName)\w*\s*\()")) autoWinLibs.insert("comdlg32");
            if (uses(R"(\b(?:RegOpenKey|RegQueryValue|RegSetValue)\w*\s*\()")) autoWinLibs.insert("advapi32");
            if (uses(R"(\b(?:socket|WSAStartup|closesocket|connect|send|recv)\s*\()")) autoWinLibs.insert("ws2_32");
            if (uses(R"(\bCoInitialize(?:Ex)?\s*\()")) autoWinLibs.insert("ole32");
        }
        if (u.d == Dialect::Rust) { hasRust = true; rust << u; }
        else units << u;
    }
    const bool compiled = hasC || hasCpp || hasRust;   // a high-level language brings the C runtime
    if (project && files.size() > 1)
        for (const Unit &u : std::as_const(units))
            if (u.d == Dialect::Arm) { p.error = "ARM sources can only be assembled one file at a time for now."; return p; }

    if (win && windowsGui) {
        QStringList detected = autoWinLibs.values();
        detected.sort();
        p.notes << QString("Detected Windows GUI entry point (%1); selecting the Windows subsystem.")
                       .arg(unicodeGui ? "wWinMain" : "WinMain");
        if (!detected.isEmpty())
            p.notes << "Automatically resolved Windows libraries: " + detected.join(", ");
    }

    p.runnable = native;
    if (!native)
        p.runNote = QString("Target is %1 but this machine runs %2: producing the file only, not running it.")
                        .arg(targetName(r.target), hostIsWindows() ? "Windows" : "Linux");
    if (compiled && !native) { p.error = "C, C++ and Rust can only be built for this machine's OS. Change the target."; return p; }

    // ---- toolchain family: one linker and one C runtime for the whole program ----
    const bool msvcOk = win && T.has("msvc") && !T.vcvars(b64).isEmpty();
    const bool gccOk = T.has("gcc") && (!hasCpp || T.has("gpp"));
    bool msvc = msvcOk && (!gccOk || (hasMasm && !hasGas));
    QString rustRoot;
    if (hasRust) {
        if (!T.has("rustc")) { p.error = "rustc was not found. Install Rust from rustup.rs, then press Rescan."; return p; }
        if (win && !b64) { p.error = "Rust builds are supported for 64-bit targets only."; return p; }
        for (const Unit &u : std::as_const(rust))
            if (rust.size() == 1 || QFileInfo(u.path).fileName() == "main.rs") rustRoot = u.path;
        if (rustRoot.isEmpty()) { p.error = "Several .rs files but no main.rs. Name the crate root main.rs."; return p; }
        msvc = win && rustTargetsMsvc(T.path("rustc"));
        if (msvc && !msvcOk && (hasC || hasCpp || hasAsm)) { p.error = "This Rust install uses the MSVC ABI, so Visual Studio Build Tools are required."; return p; }
    }

    const QString exe = p.outDir + "/" + outName + (win ? ".exe" : "");
    QStringList objs;
    bool fasmExe = false;

    // ---- compile / assemble every unit ----
    for (const Unit &u : std::as_const(units)) {
        const QString file = QFileInfo(u.path).fileName();
        const QString inc = QFileInfo(u.path).absolutePath();
        Step s;
        switch (u.d) {
        case Dialect::C:
        case Dialect::Cpp: {
            const bool cpp = u.d == Dialect::Cpp;
            s.label = "Compile " + file;
            if (msvc) {
                s.program = "cl";
                s.vcvarsPath = T.vcvars(b64);
                s.args << "/nologo" << "/c" << "/W3" << "/MD" << (cpp ? "/TP" : "/TC");
                if (cpp) s.args << "/EHsc" << "/std:c++17";
                s.args << ("/I" + N(root)) << r.cflags << ("/Fo" + N(u.obj)) << N(u.path);
            } else {
                const QString id = cpp ? "gpp" : "gcc";
                if (!T.has(id)) { p.error = cpp ? "No C++ compiler (g++ or MSVC) was found." : "No C compiler (gcc or MSVC) was found."; return p; }
                s.program = T.path(id);
                s.pathDirs << T.dir(id);
                s.args << "-c" << "-Wall" << (b64 ? "-m64" : "-m32");
                if (cpp) s.args << "-std=c++17";
                s.args << ("-I" + root) << r.cflags << N(u.path) << "-o" << N(u.obj);
            }
            break;
        }
        case Dialect::Nasm: {
            if (!T.has("nasm")) { p.error = "NASM was not found. Open the Toolchains panel to get it, then press Rescan."; return p; }
            const QString fmt = win ? (b64 ? "win64" : "win32") : (b64 ? "elf64" : "elf32");
            s.label = "Assemble " + file + " (NASM, " + fmt + ")";
            s.program = T.path("nasm");
            s.args << "-f" << fmt << "-I" << (inc + "/");
            if (compiled && win && !b64) s.args << "--gprefix" << "_";   // match 32-bit C symbol names
            s.args << "-o" << N(u.obj) << N(u.path);
            break;
        }
        case Dialect::Masm: {
            const bool useMl = msvcOk && (msvc || !project);
            if (useMl) {
                s.vcvarsPath = T.vcvars(b64);
                s.program = b64 ? "ml64" : "ml";
                s.label = "Assemble " + file + (b64 ? " (MASM ml64)" : " (MASM ml)");
                s.args << "/nologo" << "/c";
                if (!b64) s.args << "/coff";
                s.args << ("/Fo" + N(u.obj)) << N(u.path);
            } else if (T.has("uasm")) {
                s.label = "Assemble " + file + " (UASM, MASM syntax)";
                s.program = T.path("uasm");
                s.args << "-nologo" << (win ? (b64 ? "-win64" : "-coff") : (b64 ? "-elf64" : "-elf")) << ("-Fo" + N(u.obj)) << N(u.path);
            } else {
                p.error = win && hostIsWindows()
                    ? "MASM needs Visual Studio Build Tools (ml64 + link). Install them, or get UASM, then press Rescan."
                    : "MASM is Windows-only. Install UASM (MASM-compatible) to build MASM sources here, then press Rescan.";
                return p;
            }
            break;
        }
        case Dialect::Gas: {
            if (!native) { p.error = "GNU as emits this machine's object format, so it can't build for " + targetName(r.target) + " here."; return p; }
            if (!T.has("as")) { p.error = "GNU as was not found (Qt's MinGW has it in Qt/Tools/mingw*/bin). Check the Toolchains panel."; return p; }
            s.label = "Assemble " + file + " (GNU as)";
            s.program = T.path("as");
            s.pathDirs << T.dir("as");
            s.args << (b64 ? "--64" : "--32") << "-I" << inc << "-o" << N(u.obj) << N(u.path);
            break;
        }
        case Dialect::Fasm: {
            if (!T.has("fasm")) { p.error = "FASM was not found. Open the Toolchains panel to get it, then press Rescan."; return p; }
            static const RE fmtRe(R"(^\s*format\s+([^\r\n;]+))", RE::CaseInsensitiveOption | RE::MultilineOption);
            const auto m = fmtRe.match(u.text);
            const QString fmt = m.hasMatch() ? m.captured(1).trimmed().toUpper() : QString();
            const bool object = fmt.startsWith("MS COFF") || fmt.startsWith("MS64 COFF") || fmt == "ELF" || fmt == "ELF64" || fmt.startsWith("COFF");
            s.label = "Assemble " + file + " (FASM" + (fmt.isEmpty() ? QString() : ", " + fmt) + ")";
            s.program = T.path("fasm");
            s.env["INCLUDE"] = N(T.dir("fasm") + "/INCLUDE");
            if (object) {
                s.args << N(u.path) << N(u.obj);
            } else {
                if (project && files.size() > 1) {
                    p.error = file + ": to link FASM with other files use 'format MS64 COFF' (Windows) or 'format ELF64' (Linux).";
                    return p;
                }
                // FASM writes the finished program itself
                const bool fmtWin = fmt.isEmpty() ? win : fmt.startsWith("PE");
                const bool fmtElf = fmt.startsWith("ELF");
                p.exePath = p.outDir + "/" + outName + (fmtWin ? ".exe" : "");
                s.args << N(u.path) << N(p.exePath);
                p.runnable = (fmtWin && hostIsWindows()) || (fmtElf && !hostIsWindows());
                p.runNote = p.runnable ? QString() : QString("This binary format (%1) can't run on this OS.").arg(fmt.isEmpty() ? "flat" : fmt);
                p.notes << "FASM's output format comes from the 'format' line in your source.";
                fasmExe = true;
            }
            break;
        }
        case Dialect::Arm: {
            static const RE a64(R"(\b[xw](?:\d|[12]\d|30|zr)\b)", RE::CaseInsensitiveOption);
            const bool is64 = a64.match(u.text).hasMatch();
            const QString armObj = p.outDir + "/" + outName + ".o";
            const QString id = is64 ? "arm64as" : "arm32as";
            if (T.has(id)) {
                s.label = is64 ? "Assemble (AArch64 as)" : "Assemble (ARM32 as)";
                s.program = T.path(id);
                s.pathDirs << T.dir(id);
                s.args << "-o" << N(armObj) << N(u.path);
            } else if (T.has("clang")) {
                s.label = "Assemble (clang)";
                s.program = T.path("clang");
                s.args << (is64 ? "--target=aarch64-linux-gnu" : "--target=arm-linux-gnueabihf") << "-c" << "-o" << N(armObj) << N(u.path);
            } else {
                p.error = QString("No %1 assembler found. Install the Arm GNU Toolchain or clang, then press Rescan.").arg(is64 ? "AArch64" : "ARM32");
                return p;
            }
            p.steps << s;
            p.exePath = armObj;
            p.runnable = false;
            p.runNote = "ARM output is assemble-only for now (QEMU runner is planned).";
            return p;
        }
        default:
            p.error = "Internal: dialect was not resolved.";
            return p;
        }
        p.steps << s;
        objs << u.obj;
    }
    if (fasmExe) return p;

    // ---- link ----
    if (hasRust) {
        Step s;
        s.label = "Compile + link " + QFileInfo(rustRoot).fileName() + " (rustc)";
        s.program = T.path("rustc");
        s.args << "--edition" << "2021" << N(rustRoot) << "-o" << N(exe);
        for (const QString &o : std::as_const(objs)) s.args << "-C" << ("link-arg=" + N(o));
        for (const QString &l : r.libs) s.args << "-l" << l;
        if (!msvc && T.has("gcc")) s.pathDirs << T.dir("gcc");
        p.steps << s;
        p.exePath = exe;
        return p;
    }
    if (!native) {
        p.notes << "Linking skipped: foreign target, object file only.";
        p.exePath = objs.value(0);
        return p;
    }
    p.exePath = exe;

    static const RE endRe(R"(^\s*end[ \t]+(\w+)[ \t]*(?:;.*)?$)", RE::CaseInsensitiveOption | RE::MultilineOption);
    QString entry;
    if (!compiled) {
        for (const Unit &u : std::as_const(units))
            if (u.d == Dialect::Masm) {
                const auto m = endRe.match(u.text);
                if (m.hasMatch()) entry = m.captured(1);
            }
        if (entry.isEmpty() && hasStart) entry = "_start";
    }

    Step s;
    if (msvc || (win && !compiled && msvcOk && !gccOk)) {
        s.label = "Link (MSVC link.exe)";
        s.program = "link";
        s.vcvarsPath = T.vcvars(b64);
        s.args << "/nologo" << (windowsGui ? "/subsystem:windows" : "/subsystem:console");
        // With no custom entry point the C runtime starts up and calls main.
        if (!entry.isEmpty() && entry != "main") s.args << ("/entry:" + entry);
        for (const QString &o : std::as_const(objs)) s.args << N(o);
        // C runtime libraries, so that puts / printf resolve from plain assembly too.
        s.args << "msvcrt.lib" << "ucrt.lib" << "vcruntime.lib" << "legacy_stdio_definitions.lib";
        if (hasCpp) s.args << "msvcprt.lib";
        s.args << "kernel32.lib" << "user32.lib";
        for (const QString &l : std::as_const(autoWinLibs))
            if (l != "user32") s.args << (l + ".lib");
        for (const QString &l : r.libs) s.args << (l.endsWith(".lib") ? l : l + ".lib");
        if (!b64) s.args << "/machine:x86";
        s.args << ("/out:" + N(exe));
    } else if (!win && hasStart && !compiled && T.has("ld")) {
        s.label = "Link (ld)";
        s.program = T.path("ld");
        if (!b64) s.args << "-m" << "elf_i386";
        s.args << objs << "-o" << exe;
        for (const QString &l : r.libs) s.args << ("-l" + l);
    } else {
        const QString id = hasCpp ? "gpp" : "gcc";
        if (!T.has(id)) {
            p.error = win ? "No linker found. Install MinGW-w64 (Qt ships one in Qt/Tools/mingw*) or Visual Studio Build Tools, then press Rescan."
                          : "No linker found. Install gcc and binutils (e.g. sudo apt install build-essential), then press Rescan.";
            return p;
        }
        s.label = hasCpp ? "Link (g++)" : "Link (gcc)";
        s.program = T.path(id);
        s.pathDirs << T.dir(id);
        if (!b64) s.args << "-m32";
        if (!entry.isEmpty() && entry != "main") s.args << "-nostartfiles" << ("-Wl,-e," + entry);
        if (!win) s.args << "-no-pie" << "-Wl,-z,noexecstack";
        if (win && hasCpp) s.args << "-static";   // so the .exe runs without MinGW DLLs
        if (win && windowsGui) {
            s.args << "-mwindows";
            if (unicodeGui) s.args << "-municode";
        }
        s.args << objs << "-o" << N(exe);
        for (const QString &l : std::as_const(autoWinLibs)) s.args << ("-l" + l);
        for (const QString &l : r.libs) s.args << ("-l" + l);
        p.toolDir = T.dir(id);
    }
    p.steps << s;
    return p;
}

// ---------------------------------------------------------------------------
//  Execution
// ---------------------------------------------------------------------------
void Builder::setState(State s)
{
    state_ = s;
    emit stateChanged(int(s));
}

void Builder::start(const BuildRequest &r, bool runAfter)
{
    if (state_ != State::Idle) return;
    parser_.reset();
    runAfter_ = runAfter;
    stopping_ = false;
    plan_ = makePlan(r);

    emit output(QString("⚡ %1  →  %2   (%3)\n")
                    .arg(r.sources.isEmpty() ? DialectUtil::name(r.dialect) : QString("Project"), DialectUtil::targetName(r.target),
                         r.sources.isEmpty() ? QFileInfo(r.srcPath).fileName() : QString("%1, %2 files").arg(r.name).arg(r.sources.size())),
                Info);
    if (plan_.error.isEmpty() && !plan_.exePath.isEmpty()) QFile::remove(plan_.exePath);   // never report a stale binary
    for (const QString &n : std::as_const(plan_.notes)) emit output("  note: " + n + "\n", Cmd);

    if (!plan_.error.isEmpty()) {
        emit output("✖ " + plan_.error + "\n", Err);
        emit finished(false);
        return;
    }
    stepIdx_ = 0;
    timer_.start();
    setState(State::Building);
    runNext();
}

void Builder::runNext()
{
    if (stepIdx_ >= plan_.steps.size()) { buildDone(); return; }
    const Step &s = plan_.steps[stepIdx_];

    QStringList shown;
    for (const QString &a : s.args) shown << quoteArg(a);
    const QString cmdline = QFileInfo(s.program).fileName() == s.program
                                ? s.program + " " + shown.join(' ')
                                : quoteArg(s.program) + " " + shown.join(' ');
    emit output("▸ " + s.label + "\n", Info);
    emit output("  " + cmdline + "\n", Cmd);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!s.pathDirs.isEmpty()) {
        QStringList dirs;
        for (const QString &d : s.pathDirs) dirs << N(d);
        env.insert("PATH", dirs.join(QDir::listSeparator()) + QDir::listSeparator() + env.value("PATH"));
    }
    for (auto it = s.env.constBegin(); it != s.env.constEnd(); ++it) env.insert(it.key(), it.value());

    proc_->setProcessEnvironment(env);
    proc_->setWorkingDirectory(plan_.outDir);
    outBuf_.clear();
    errBuf_.clear();

#ifdef Q_OS_WIN
    if (!s.vcvarsPath.isEmpty()) {
        QStringList parts;
        for (const QString &a : s.args) parts << quoteArg(a);
        const QString inner = QString("\"%1\" >nul 2>&1 && %2 %3").arg(s.vcvarsPath, s.program, parts.join(' '));
        proc_->setProgram("cmd.exe");
        proc_->setArguments({});
        proc_->setNativeArguments("/d /s /c \"" + inner + "\"");
        proc_->start();
        return;
    }
    proc_->setNativeArguments(QString());
#endif
    proc_->setProgram(s.program);
    proc_->setArguments(s.args);
    proc_->start();
}

void Builder::buildDone()
{
    if (!plan_.exePath.isEmpty() && !QFileInfo::exists(plan_.exePath)) {
        emit output("✖ The tools finished but the expected output was not created:\n  " + N(plan_.exePath) + "\n", Err);
        setState(State::Idle);
        emit finished(false);
        return;
    }
#ifndef Q_OS_WIN
    if (plan_.runnable)      // FASM writes its ELF without the execute bit
        QFile::setPermissions(plan_.exePath, QFile::permissions(plan_.exePath) | QFileDevice::ExeOwner);
#endif
    emit output(QString("✔ Build succeeded in %1 ms  →  %2\n").arg(timer_.elapsed()).arg(N(plan_.exePath)), Ok);

    if (runAfter_ && plan_.runnable) {
        startRun();
        return;
    }
    if (runAfter_ && !plan_.runNote.isEmpty()) emit output("  " + plan_.runNote + "\n", Cmd);
    setState(State::Idle);
    emit finished(true);
}

void Builder::startRun()
{
    setState(State::Running);
    emit output("\n▶ Running " + QFileInfo(plan_.exePath).fileName() + "\n\n", Info);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!plan_.toolDir.isEmpty())
        env.insert("PATH", env.value("PATH") + QDir::listSeparator() + N(plan_.toolDir));
    proc_->setProcessEnvironment(env);
    proc_->setWorkingDirectory(plan_.outDir);
#ifdef Q_OS_WIN
    proc_->setNativeArguments(QString());
#endif
    proc_->setProgram(plan_.exePath);
    proc_->setArguments({});
    timer_.restart();
    proc_->start();
}

void Builder::stop()
{
    if (state_ == State::Idle) return;
    stopping_ = true;
    if (proc_->state() != QProcess::NotRunning) proc_->kill();
}

void Builder::sendInput(const QString &text)
{
    if (state_ != State::Running) return;
    proc_->write(text.toLocal8Bit());
    emit output(text, In);
}

void Builder::drain(bool isErr)
{
    const QByteArray data = isErr ? proc_->readAllStandardError() : proc_->readAllStandardOutput();
    if (state_ == State::Running) {
        QString s = QString::fromLocal8Bit(data);
        s.replace("\r\n", "\n");
        s.remove('\r');
        emit output(s, isErr ? Err : Out);
        return;
    }
    QByteArray &buf = isErr ? errBuf_ : outBuf_;
    buf += data;
    int nl;
    while ((nl = buf.indexOf('\n')) >= 0) {
        const QString line = QString::fromLocal8Bit(buf.left(nl));
        buf.remove(0, nl + 1);
        handleLine(line, isErr);
    }
}

void Builder::handleLine(const QString &rawLine, bool isErr)
{
    QString line = rawLine;
    while (line.endsWith('\r')) line.chop(1);
    Diagnostic d;
    int kind = isErr ? Err : Out;
    if (parser_.parse(line, d)) {
        kind = d.severity >= 2 ? Err : Warn;
        emit diagnostic(d);
    }
    emit output(line + "\n", kind);
}

void Builder::onFinished(int code, QProcess::ExitStatus st)
{
    if (state_ == State::Building) {
        drain(false);
        drain(true);
        if (!outBuf_.isEmpty()) { handleLine(QString::fromLocal8Bit(outBuf_), false); outBuf_.clear(); }
        if (!errBuf_.isEmpty()) { handleLine(QString::fromLocal8Bit(errBuf_), true); errBuf_.clear(); }

        if (stopping_) {
            emit output("■ Stopped.\n", Warn);
            setState(State::Idle);
            emit finished(false);
        } else if (st != QProcess::NormalExit || code != 0) {
            emit output(QString("✖ Step failed (exit code %1)\n").arg(code), Err);
            setState(State::Idle);
            emit finished(false);
        } else {
            ++stepIdx_;
            runNext();
        }
    } else if (state_ == State::Running) {
        emit output(QString("\n■ Process exited with code %1  (%2 ms)\n").arg(code).arg(timer_.elapsed()),
                    code == 0 ? Ok : Warn);
        setState(State::Idle);
        emit finished(true);
    }
}

void Builder::onError(QProcess::ProcessError e)
{
    if (e != QProcess::FailedToStart || state_ == State::Idle) return;
    emit output("✖ Could not start: " + N(proc_->program()) + "\n", Err);
    setState(State::Idle);
    emit finished(false);
}
