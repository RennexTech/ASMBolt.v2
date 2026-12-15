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

// ---- scanning ----------------------------------------------------------------

void Toolchain::scanMsvc(Tool &t)
{
    t.found = false;
    vsRoot_.clear();
#ifdef Q_OS_WIN
    QString vswhere = QStandardPaths::findExecutable("vswhere");
    if (vswhere.isEmpty()) {
        const QString pf = qEnvironmentVariable("ProgramFiles(x86)");
        if (!pf.isEmpty()) {
            const QString cand = pf + "/Microsoft Visual Studio/Installer/vswhere.exe";
            if (QFileInfo::exists(cand)) vswhere = cand;
        }
    }
    if (vswhere.isEmpty()) return;

    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(vswhere, {"-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                      "-property", "installationPath"});
    if (!p.waitForFinished(8000)) { p.kill(); return; }
    const QString root = QString::fromLocal8Bit(p.readAll()).trimmed().section('\n', 0, 0).trimmed();
    if (root.isEmpty()) return;
    const QString v64 = root + "/VC/Auxiliary/Build/vcvars64.bat";
    if (!QFileInfo::exists(v64)) return;
    vsRoot_ = root;
    t.found = true;
    t.path = QDir::toNativeSeparators(v64);

    QProcess p2;
    p2.setProcessChannelMode(QProcess::MergedChannels);
    p2.start(vswhere, {"-latest", "-products", "*", "-property", "catalog_productDisplayVersion"});
    if (p2.waitForFinished(5000))
        t.version = "VS " + QString::fromLocal8Bit(p2.readAll()).trimmed().section('\n', 0, 0);
#else
    Q_UNUSED(t)
#endif
}

void Toolchain::scan()
{
    for (Tool &t : tools_) {
        t.found = false; t.path.clear(); t.version.clear();
        if (t.special == "msvc") { scanMsvc(t); continue; }

        QString found;
        const QStringList dirs = expandSearchDirs(t.searchDirs);
        const QString appTools = QCoreApplication::applicationDirPath() + "/tools";
        for (const QString &exe : std::as_const(t.exes)) {
            found = QStandardPaths::findExecutable(exe);              // PATH
            if (found.isEmpty() && !dirs.isEmpty())
                found = QStandardPaths::findExecutable(exe, dirs);    // known folders
            if (found.isEmpty() && QDir(appTools).exists())
                found = QStandardPaths::findExecutable(exe, {appTools});
            if (!found.isEmpty()) break;
        }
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
    if (vsRoot_.isEmpty()) return {};
    const QString f = vsRoot_ + (x64 ? "/VC/Auxiliary/Build/vcvars64.bat" : "/VC/Auxiliary/Build/vcvars32.bat");
    return QFileInfo::exists(f) ? QDir::toNativeSeparators(f) : QString();
}
