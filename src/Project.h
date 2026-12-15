#pragma once
#include <QString>
#include <QStringList>

// A set of source files that link into one program, stored as asmbolt.project.json in the folder.
struct Project {
    QString root;          // absolute folder
    QString name;          // output name
    QStringList files;     // relative to root
    QStringList ignored;   // files the user chose to leave out (so we don't ask again)
    QStringList cflags;    // extra C/C++ compiler flags
    QStringList libs;      // extra libraries, e.g. "user32" / "m"

    bool valid() const { return !root.isEmpty() && !files.isEmpty(); }
    bool contains(const QString &absPath) const;
    QStringList absoluteFiles() const;   // only files that still exist
    bool load(const QString &folder);
    bool save() const;

    static QStringList scanSources(const QString &folder);   // relative paths
    static bool definesEntry(const QString &absPath);        // main / _start
};

namespace Interop {
// C header declaring every label the given assembly files export.
// A comment  "@c int add(int a, int b)"  in the assembly supplies the exact prototype.
QString header(const QStringList &asmFiles, const QString &guard);
}
