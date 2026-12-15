#include "Project.h"
#include "Dialect.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

static const char *kManifest = "asmbolt.project.json";

static QString readText(const QString &p)
{
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.read(2 * 1024 * 1024));
}

static QStringList strings(const QJsonValue &v)
{
    QStringList l;
    for (const auto &x : v.toArray()) l << x.toString();
    return l;
}

bool Project::contains(const QString &absPath) const
{
    if (root.isEmpty()) return false;
    const QString rel = QDir(root).relativeFilePath(absPath);
    return files.contains(rel);
}

QStringList Project::absoluteFiles() const
{
    QStringList out;
    for (const QString &f : files) {
        const QString a = QDir(root).absoluteFilePath(f);
        if (QFileInfo(a).isFile()) out << a;
    }
    return out;
}

bool Project::load(const QString &folder)
{
    *this = Project();
    QFile f(QDir(folder).filePath(kManifest));
    if (!f.open(QIODevice::ReadOnly)) return false;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const auto o = doc.object();
    root = QDir(folder).absolutePath();
    name = o["name"].toString();
    name.replace(QRegularExpression("[^\\w.-]"), "_");
    if (name.isEmpty() || name.startsWith('.')) name = "program";
    files = strings(o["files"]);
    ignored = strings(o["ignored"]);
    cflags = strings(o["cflags"]);
    libs = strings(o["libs"]);
    return true;
}

bool Project::save() const
{
    QJsonObject o;
    o["name"] = name;
    o["files"] = QJsonArray::fromStringList(files);
    o["ignored"] = QJsonArray::fromStringList(ignored);
    o["cflags"] = QJsonArray::fromStringList(cflags);
    o["libs"] = QJsonArray::fromStringList(libs);
    QSaveFile f(QDir(root).filePath(kManifest));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(o).toJson());
    return f.commit();
}

static void walk(const QDir &base, const QString &dir, int depth, QStringList &out)
{
    if (depth > 4 || out.size() >= 200) return;
    const QDir d(dir);
    for (const QFileInfo &fi : d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name)) {
        if (out.size() >= 200) return;
        if (fi.isDir()) {
            const QString n = fi.fileName().toLower();
            if (n == "build" || n == "target" || n == "node_modules" || n == "dist" || n.startsWith("build-") || n.startsWith('.')) continue;
            walk(base, fi.absoluteFilePath(), depth + 1, out);
        } else if (DialectUtil::isSourceFile(fi.fileName())) {
            out << base.relativeFilePath(fi.absoluteFilePath());
        }
    }
}

QStringList Project::scanSources(const QString &folder)
{
    QStringList out;
    walk(QDir(folder), folder, 0, out);
    return out;
}

bool Project::definesEntry(const QString &absPath)
{
    const QString t = readText(absPath);
    const Dialect d = DialectUtil::detect(t, absPath);
    using RE = QRegularExpression;
    if (d == Dialect::C || d == Dialect::Cpp)   // also "int WINAPI WinMain(" / "int APIENTRY wWinMain("
        return RE(R"(^\s*(?:static\s+)?(?:int|void)\s+(?:(?:WINAPI|APIENTRY|CALLBACK|__stdcall)\s+)?(?:main|wmain|WinMain|wWinMain)\s*\()",
                  RE::MultilineOption).match(t).hasMatch();
    if (d == Dialect::Rust)
        return RE(R"(^\s*(?:pub\s+)?fn\s+main\s*\()", RE::MultilineOption).match(t).hasMatch();
    return RE(R"(^\s*(?:main|_start|start)\s*(?::|\bproc\b))", RE::MultilineOption | RE::CaseInsensitiveOption).match(t).hasMatch();
}

QString Interop::header(const QStringList &asmFiles, const QString &guard)
{
    using RE = QRegularExpression;
    QString body;
    for (const QString &file : asmFiles) {
        const QString t = readText(file);
        const Dialect d = DialectUtil::detect(t, file);
        QStringList protos, names;

        static const RE ann(R"((?:;|#|//)\s*@c\s+([^\r\n]+?)\s*;?\s*$)", RE::MultilineOption);
        for (auto it = ann.globalMatch(t); it.hasNext();) protos << it.next().captured(1);

        // exported symbols
        static const RE exp(R"(^[ \t]*(?:global|public|\.globl|\.global)[ \t]+([^;#/\r\n]+))",
                            RE::MultilineOption | RE::CaseInsensitiveOption);
        for (auto it = exp.globalMatch(t); it.hasNext();)
            for (QString n : it.next().captured(1).split(',')) names << n.section(':', 0, 0).trimmed();
        if (d == Dialect::Masm) {   // MASM procs are public unless marked private
            static const RE proc(R"(^[ \t]*([A-Za-z_]\w*)[ \t]+proc\b(?![^\r\n]*\bprivate\b))",
                                 RE::MultilineOption | RE::CaseInsensitiveOption);
            for (auto it = proc.globalMatch(t); it.hasNext();) names << it.next().captured(1);
        }
        names.removeDuplicates();

        body += "\n/* " + QFileInfo(file).fileName() + " */\n";
        for (const QString &p : std::as_const(protos)) body += p + ";\n";
        for (const QString &n : std::as_const(names)) {
            if (n.isEmpty() || n == "main" || n == "_start" || n == "start") continue;
            const RE used("\\b" + RE::escape(n) + "\\s*\\(");
            if (protos.join('\n').contains(used)) continue;
            body += "void " + n + "(void);   /* adjust the signature, or add:  @c ... " + n + "(...)  in the .asm */\n";
        }
    }
    return "/* Generated by ASM Bolt. Regenerate after changing exports. */\n#ifndef " + guard + "\n#define " + guard +
           "\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n" + body + "\n#ifdef __cplusplus\n}\n#endif\n#endif\n";
}
