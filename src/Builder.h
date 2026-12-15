#pragma once
#include <QElapsedTimer>
#include <QList>
#include <QMap>
#include <QObject>
#include <QProcess>
#include "Dialect.h"
#include "ErrorParser.h"

struct BuildRequest {
    QString srcPath;                 // the single file (ignored when sources is non-empty)
    Dialect dialect = Dialect::Nasm;
    Target target = Target::Win64;
    QStringList sources;             // project build: every file that links into the program
    QString rootDir, name;           // project folder and output name
    QStringList cflags, libs;
};

struct Step {
    QString label;
    QString program;
    QStringList args;
    QStringList pathDirs;            // prepended to PATH for this step
    QMap<QString, QString> env;      // extra environment variables
    QString vcvarsPath;              // when set, run inside the MSVC dev environment (Windows)
};

struct Plan {
    QList<Step> steps;
    QStringList notes;
    QString error;
    QString outDir;
    QString toolDir;     // compiler runtime folder, added to PATH when running
    QString exePath;     // final artifact (exe or object)
    bool runnable = false;
    QString runNote;
};

class Builder : public QObject
{
    Q_OBJECT
public:
    enum class State { Idle, Building, Running };
    enum Kind { Out, Err, Warn, Info, Cmd, Ok, In };

    explicit Builder(QObject *parent = nullptr);

    Plan makePlan(const BuildRequest &r) const;
    void start(const BuildRequest &r, bool runAfter);
    void stop();
    void sendInput(const QString &text);
    State state() const { return state_; }

signals:
    void output(const QString &text, int kind);
    void diagnostic(const Diagnostic &d);
    void stateChanged(int state);
    void finished(bool ok);

private:
    void setState(State s);
    void runNext();
    void buildDone();
    void startRun();
    void drain(bool isErr);
    void handleLine(const QString &line, bool isErr);
    void onFinished(int code, QProcess::ExitStatus st);
    void onError(QProcess::ProcessError e);
    static QString quoteArg(const QString &a);

    QProcess *proc_;
    State state_ = State::Idle;
    Plan plan_;
    int stepIdx_ = 0;
    bool runAfter_ = false;
    bool stopping_ = false;
    QByteArray outBuf_, errBuf_;
    ErrorParser parser_;
    QElapsedTimer timer_;
};
