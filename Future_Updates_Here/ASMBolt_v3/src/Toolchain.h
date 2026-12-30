#pragma once
#include <QList>
#include <QString>
#include <QStringList>

struct Tool {
    QString id, name, category, homepage, note, special;
    QStringList exes, versionArgs, searchDirs;
    bool found = false;
    QString path;     // full path to the executable (or vcvars for msvc)
    QString version;
    QString origin;   // how it was found, or why it was not
};

class Toolchain
{
public:
    static Toolchain &instance();

    void load();   // read the registry from the Qt resource
    void scan();   // locate every tool (PATH, known folders, ./tools, vswhere)

    const QList<Tool> &tools() const { return tools_; }
    bool has(const QString &id) const;
    QString path(const QString &id) const;
    QString dir(const QString &id) const;
    QString vcvars(bool x64) const;   // vcvars64.bat / vcvars32.bat or empty

    static void refreshPath();   // pick up PATH edits made after ASM Bolt started (Windows)
    QString savedLocation(const QString &id) const;                  // chosen by the user
    void setSavedLocation(const QString &id, const QString &path);   // empty = automatic

private:
    const Tool *find(const QString &id) const;
    void scanMsvc(Tool &t);
    QList<Tool> tools_;
    QString vcDir_;   // the folder named VC
};
