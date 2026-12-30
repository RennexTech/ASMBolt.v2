#include "Toolchain.h"
#include <algorithm>
#include <QCollator>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

Toolchain &Toolchain::instance()
{
    static Toolchain t;
    return t;
}

static QStringList jsonStrings(const QJsonValue &v)
{
    QStringList l;
    for (const auto &x : v.toArray()) l << x.toString();
    return l;
}

void Toolchain::load()
{
    tools_.clear();
    QFile f(":/toolchains.json");
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    for (const auto &v : doc.object().value("tools").toArray()) {
        const auto o = v.toObject();
        Tool t;
        t.id = o["id"].toString();
        t.name = o["name"].toString();
        t.category = o["category"].toString();
        t.homepage = o["homepage"].toString();
        t.note = o["note"].toString();
        t.special = o["special"].toString();
        t.exes = jsonStrings(o["exes"]);
        t.versionArgs = jsonStrings(o["versionArgs"]);
        t.searchDirs = jsonStrings(o["searchDirs"]);
        tools_.append(t);
    }
}

// ---- helpers ---------------------------------------------------------------

static QString expandVars(QString s)
{
    s.replace("%APPDIR%", QCoreApplication::applicationDirPath());
    if (s.startsWith("~/")) s = QDir::homePath() + s.mid(1);
    static const QRegularExpression re("%([^%]+)%");
    QRegularExpressionMatch m;
    while ((m = re.match(s)).hasMatch()) {
        const QString val = qEnvironmentVariable(m.captured(1).toUtf8().constData());
        if (val.isEmpty()) return {};   // variable missing -> pattern unusable
        s.replace(m.captured(0), QDir::fromNativeSeparators(val));
    }
    return s;
}

// Expands "*" / "?" in any path segment. Newest (reverse-sorted) match first.
static QStringList expandGlob(const QString &pattern)
{
    const QString p = QDir::fromNativeSeparators(pattern);
    const QStringList parts = p.split('/');
    if (parts.isEmpty()) return {};

    QStringList results;
    int i = 1;
    if (parts.first().isEmpty())          results << "/";
    else if (parts.first().endsWith(':')) results << parts.first() + "/";
    else { results << QString(); i = 0; }

    for (; i < parts.size(); ++i) {
        const QString &part = parts[i];
        if (part.isEmpty()) continue;
        QStringList next;
        for (const QString &base : results) {
            if (part.contains('*') || part.contains('?')) {
                const QDir d(base.isEmpty() ? "." : base);
                QStringList names = d.entryList({part}, QDir::Dirs | QDir::NoDotAndDotDot);
                // Numeric, newest first: mingw1310_64 must beat mingw900_64, 6.12.1 must beat 6.9.0.
                QCollator numeric;
                numeric.setNumericMode(true);
                std::sort(names.begin(), names.end(), [&](const QString &a, const QString &b) { return numeric.compare(a, b) > 0; });
                for (const QString &n : std::as_const(names)) next << base + n + "/";
            } else {
                const QString cand = base + part + "/";
                if (QDir(cand).exists()) next << cand;
            }
        }
        results = next;
        if (results.isEmpty()) break;
    }
    return results;
}

static QStringList expandSearchDirs(const QStringList &patterns)
{
    QStringList out;
    for (QString pat : patterns) {
        QStringList variants;
        if (pat.contains("{DRIVE}")) {
#ifdef Q_OS_WIN
            for (const char *d : {"C", "D", "E", "F", "G"}) variants << QString(pat).replace("{DRIVE}", d);
#endif
        } else {
            variants << pat;
        }
        for (const QString &v : std::as_const(variants)) {
            const QString e = expandVars(v);
            if (e.isEmpty()) continue;
            out << expandGlob(e);
        }
    }
    return out;
}

static QString runForVersion(const QString &exe, const QStringList &args)
{
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(exe, args);
    if (!p.waitForStarted(2000)) return {};
    p.closeWriteChannel();
    if (!p.waitForFinished(4000)) { p.kill(); p.waitForFinished(500); }
    const QString out = QString::fromLocal8Bit(p.readAll());
    static const QRegularExpression ver(R"((\d+\.\d+(?:\.\d+)*))");
    const auto m = ver.match(out);
    if (m.hasMatch()) return m.captured(1);
    return out.section('\n', 0, 0).trimmed().left(40);
}

// A running program keeps the PATH it was started with. Read the saved one again so that
// "edit PATH, press Rescan" works without restarting ASM Bolt (or Windows Explorer).
void Toolchain::refreshPath()
{
#ifdef Q_OS_WIN
    static const QString atStartup = qEnvironmentVariable("PATH");
    const QSettings machine("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", QSettings::NativeFormat);
    const QSettings user("HKEY_CURRENT_USER\\Environment", QSettings::NativeFormat);
    QStringList out, seen;
    const QString all = machine.value("Path").toString() + ';' + user.value("Path").toString() + ';' + atStartup;
    for (QString part : all.split(';', Qt::SkipEmptyParts)) {
        part = QDir::toNativeSeparators(expandVars(part.trimmed().remove('"')));
        if (!part.isEmpty() && !seen.contains(part.toLower())) { out << part; seen << part.toLower(); }
    }
    qputenv("PATH", out.join(';').toLocal8Bit());
#endif
}

// Breadth-first search below a folder, limited so that picking a whole drive cannot freeze the app.
static QString findBelow(const QString &root, const QStringList &exes, int maxDepth = 7)
{
    QList<QPair<QString, int>> queue{{root, 0}};
    for (int i = 0; i < queue.size() && i < 4000; ++i) {
        const auto [dir, depth] = queue.at(i);
        for (const QString &exe : exes) {
            const QString hit = QStandardPaths::findExecutable(exe, {dir});
            if (!hit.isEmpty()) return hit;
        }
        if (depth >= maxDepth) continue;
        // x64 before x86, newest version first
        const auto subs = QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &s : subs) queue.append({dir + "/" + s, depth + 1});
    }
    return {};
}

QString Toolchain::savedLocation(const QString &id) const
{
    return QSettings().value("tools/" + id).toString();
}

void Toolchain::setSavedLocation(const QString &id, const QString &path)
{
    if (path.trimmed().isEmpty()) QSettings().remove("tools/" + id);
    else QSettings().setValue("tools/" + id, QDir::fromNativeSeparators(path.trimmed().remove('"')));
}

#ifdef Q_OS_WIN
// Walks up from any file or folder inside a Visual C++ install to its "VC" folder.
static QString vcDirAbove(const QString &path)
{
    const QFileInfo fi(path);
    QDir d(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
    do {
        if (d.exists("Auxiliary/Build/vcvars64.bat")) return d.absolutePath();
        if (d.exists("VC/Auxiliary/Build/vcvars64.bat")) return d.absolutePath() + "/VC";
    } while (d.cdUp());
    return {};
}
#endif

// ---- scanning ----------------------------------------------------------------

void Toolchain::scanMsvc(Tool &t)
{
    t.found = false;
    vcDir_.clear();
#ifdef Q_OS_WIN
    QString problem;
    auto accept = [&](const QString &where, const QString &how) {
        if (where.isEmpty()) return false;
        QString vc = vcDirAbove(where);
        if (vc.isEmpty() && QFileInfo(where).isDir())   // e.g. D:/VSProfessional, which holds Pro/VC
            vc = vcDirAbove(findBelow(where, {"ml64"}, 8));
        if (vc.isEmpty()) {
            problem = "Found " + QDir::toNativeSeparators(where) + " but no VC\\Auxiliary\\Build\\vcvars64.bat belongs to it.";
            return false;
        }
        vcDir_ = vc;
        t.origin = how;
        return true;
    };

    // 1. your saved location  2. PATH  3. the Visual Studio installer's records  4. usual folders
    const QString saved = savedLocation(t.id);
    bool ok = !saved.isEmpty() && accept(QFileInfo::exists(saved) ? saved : QString(), "your saved location");
    if (!ok) ok = accept(QStandardPaths::findExecutable("ml64"), "found on PATH");
    if (!ok) ok = accept(QStandardPaths::findExecutable("ml"), "found on PATH");
    if (!ok) {
        QString vswhere = qEnvironmentVariable("ProgramFiles(x86)") + "/Microsoft Visual Studio/Installer/vswhere.exe";
        if (!QFileInfo::exists(vswhere)) vswhere = QStandardPaths::findExecutable("vswhere");
        if (!vswhere.isEmpty()) {
            QProcess p;
            p.start(vswhere, {"-latest", "-prerelease", "-products", "*", "-requires",
                              "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"});
            if (!p.waitForFinished(8000)) p.kill();
            const QString root = QString::fromLocal8Bit(p.readAll()).trimmed().section('\n', 0, 0).trimmed();
            if (!root.isEmpty()) ok = accept(root, "Visual Studio installer");
        }
    }
    if (!ok) {
        const QStringList usual = expandSearchDirs({"%ProgramFiles%/Microsoft Visual Studio/*/*/VC",
                                                    "%ProgramFiles(x86)%/Microsoft Visual Studio/*/*/VC",
                                                    "{DRIVE}:/VS*/VC", "{DRIVE}:/VS*/*/VC"});
        for (const QString &dir : usual)
            if ((ok = accept(dir, "found in a usual folder"))) break;
    }

    if (!ok) { t.origin = problem; }
    else {
        t.found = true;
        t.path = QDir::toNativeSeparators(vcDir_ + "/Auxiliary/Build/vcvars64.bat");
        QDir versions(vcDir_ + "/Tools/MSVC");
        const auto v = versions.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
        if (!v.isEmpty()) t.version = "MSVC " + v.first();
        if (expandSearchDirs({"%ProgramFiles(x86)%/Windows Kits/10/Lib/*/um/x64"}).isEmpty())
            t.origin += ". Warning: no Windows SDK seen, so linking may fail";
    }
    if (!saved.isEmpty() && t.origin != "your saved location")
        t.origin += " (your saved location no longer works)";
#else
    t.origin = "Visual Studio tools exist on Windows only. Use UASM here.";
#endif
}

void Toolchain::scan()
{
    refreshPath();
    for (Tool &t : tools_) {
        t.found = false; t.path.clear(); t.version.clear(); t.origin.clear();
        if (t.special == "msvc") { scanMsvc(t); continue; }

        QString found, origin;
        const QString saved = savedLocation(t.id);
        if (!saved.isEmpty()) {
            const QFileInfo fi(saved);
            if (fi.isDir()) found = findBelow(saved, t.exes);
            else if (fi.isFile() && fi.isExecutable()) found = fi.absoluteFilePath();
            if (!found.isEmpty()) origin = "your saved location";
        }
        const QStringList dirs = expandSearchDirs(t.searchDirs);
        const QString appTools = QCoreApplication::applicationDirPath() + "/tools";
        const QString installed = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/ASMBolt/tools/" + t.id;
        auto look = [&](const QStringList &in, const QString &how) {
            for (const QString &exe : std::as_const(t.exes)) {
                if (!found.isEmpty()) return;
                found = QStandardPaths::findExecutable(exe, in);
                if (!found.isEmpty()) origin = how;
            }
        };
        look({}, "found on PATH");                       // {} means PATH
        if (!dirs.isEmpty()) look(dirs, "found in a usual folder");
        if (QDir(appTools).exists()) look({appTools}, "beside ASM Bolt");
        if (found.isEmpty() && QDir(installed).exists()) {
            found = findBelow(installed, t.exes);
            if (!found.isEmpty()) origin = "installed by ASM Bolt";
        }
        if (!saved.isEmpty() && origin != "your saved location")
            origin += " (your saved location no longer works)";
        t.origin = origin.trimmed();
        if (!found.isEmpty()) {
            t.found = true;
            t.path = QDir::toNativeSeparators(found);
            t.version = runForVersion(found, t.versionArgs);
        }
    }
}

const Tool *Toolchain::find(const QString &id) const
{
    for (const Tool &t : tools_) if (t.id == id) return &t;
    return nullptr;
}

bool Toolchain::has(const QString &id) const
{
    const Tool *t = find(id);
    return t && t->found;
}

QString Toolchain::path(const QString &id) const
{
    const Tool *t = find(id);
    return (t && t->found) ? t->path : QString();
}

QString Toolchain::dir(const QString &id) const
{
    const QString p = path(id);
    return p.isEmpty() ? QString() : QFileInfo(p).absolutePath();
}

QString Toolchain::vcvars(bool x64) const
{
    if (vcDir_.isEmpty()) return {};
    const QString f = vcDir_ + (x64 ? "/Auxiliary/Build/vcvars64.bat" : "/Auxiliary/Build/vcvars32.bat");
    return QFileInfo::exists(f) ? QDir::toNativeSeparators(f) : QString();
}
