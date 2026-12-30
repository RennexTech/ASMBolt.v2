#pragma once
#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QTextBrowser;

// The "Toolchain Setup" tab: point ASM Bolt at a tool, add it to PATH, or install it.
class ToolchainPage : public QWidget
{
    Q_OBJECT
public:
    explicit ToolchainPage(QWidget *parent = nullptr);
    void reload();                        // after a scan
    void showTool(const QString &id);

signals:
    void rescanRequested();

private:
    QString currentId() const;
    void showCurrent();
    void save(const QString &path);
    void addToPath();
    void install(const QString &id, int method, bool fallThrough);
    void runScript(const QString &script, std::function<void(bool)> done);

    QListWidget *list_ = nullptr;
    QLabel *title_ = nullptr, *status_ = nullptr;
    QLineEdit *location_ = nullptr;
    QPushButton *pathBtn_ = nullptr, *autoBtn_ = nullptr, *method1_ = nullptr, *method2_ = nullptr;
    QPushButton *copy1_ = nullptr, *copy2_ = nullptr;
    QTextBrowser *guide_ = nullptr;
    QPlainTextEdit *log_ = nullptr;
    QProcess *proc_ = nullptr;
};
