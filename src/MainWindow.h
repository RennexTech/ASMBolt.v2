#pragma once
#include <QMainWindow>
#include <QMap>
#include <QSet>
#include <memory>
#include "Builder.h"
#include "Dialect.h"
#include "Project.h"

class CodeEditor;
class QCheckBox;
class QComboBox;
class QFileSystemModel;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QDockWidget;
class QTabWidget;
class QTemporaryDir;
class QTimer;
class QTreeView;
class QVBoxLayout;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    bool openFile(const QString &path);
    void setWorkspace(const QString &dir, bool askProject);
    void restoreSession(bool createIfEmpty = true);
    void setSessionId(const QString &id) { sessionKey_ = id.isEmpty() ? QStringLiteral("session") : QStringLiteral("session/windows/") + id; }
    bool isPrimarySession() const { return sessionKey_ == QLatin1String("session"); }

protected:
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    void buildUi();
    QWidget *buildFindBar();
    void buildMenusAndShortcuts();
    void buildExplorer();

    // tabs
    CodeEditor *editor() const;
    CodeEditor *editorAt(int i) const;
    int tabFor(const QString &path) const;
    CodeEditor *addTab();
    void newFile(Dialect d = Dialect::Auto);
    void openDialog();
    bool closeTab(int i);
    void closeOthers(int keep);
    void currentTabChanged();
    bool save(CodeEditor *e = nullptr);
    bool saveAs(CodeEditor *e);
    bool saveAll();
    bool maybeDiscard(CodeEditor *e);
    void updateTitle();
    void refreshDialect();
    void find(bool backwards);
    void replaceOne();
    void replaceAll();

    // explorer
    void explorerMenu(const QPoint &pos);
    QStringList selectedPaths() const;
    void createInTree(const QString &dir, bool folder);
    void renamePath(const QString &path);
    void deletePaths(const QStringList &paths);
    void revealPath(const QString &path);

    // projects
    void openWorkspace();
    void offerProject();
    bool chooseProjectFiles(const QStringList &candidates, const QStringList &checked, const QString &question);
    void offerNewFiles();
    void editProject();
    void buildFiles(const QStringList &absFiles, bool run);
    void generateHeader(const QStringList &asmFiles);

    // build
    void startBuild(bool run, bool singleFileOnly = false);
    void resetOutput();
    void checkSyntax();
    void onBuilderState(int state);
    void writeConsole(const QString &text, int kind);
    void addProblem(const Diagnostic &d);
    void paintDiagnostics(CodeEditor *e);
    void openProblem(int row);

    void rescanTools();
    void rebuildToolPanel();
    void openSettings();
    void applyEditorSettings(CodeEditor *e = nullptr);
    void checkIndentation();
    void installWithWinget(const QString &packageId, const QString &toolName);
    Target currentTarget() const;

    QTabWidget *tabs_ = nullptr;
    QPlainTextEdit *console_ = nullptr;
    QListWidget *problems_ = nullptr;
    QLineEdit *input_ = nullptr;
    QTabWidget *bottomTabs_ = nullptr;
    QComboBox *dialectBox_ = nullptr;
    QComboBox *targetBox_ = nullptr;
    QPushButton *buildBtn_ = nullptr;
    QPushButton *runBtn_ = nullptr;
    QPushButton *stopBtn_ = nullptr;
    QLabel *badge_ = nullptr;
    QLabel *posLabel_ = nullptr;
    QLabel *toolSummary_ = nullptr;
    QVBoxLayout *toolList_ = nullptr;
    QDockWidget *toolDock_ = nullptr;
    QDockWidget *explorerDock_ = nullptr;
    QFileSystemModel *fileModel_ = nullptr;
    QTreeView *fileTree_ = nullptr;
    QFrame *findBar_ = nullptr;
    QLineEdit *findEdit_ = nullptr;
    QLineEdit *replaceEdit_ = nullptr;
    QCheckBox *caseBox_ = nullptr;
    QTimer *indentTimer_ = nullptr;
    QTimer *detectTimer_ = nullptr;
    QProgressBar *installProgress_ = nullptr;
    QProcess *syntaxProcess_ = nullptr;
    std::unique_ptr<QTemporaryDir> syntaxTemp_;
    QString syntaxOutput_;

    Builder builder_;
    Project project_;
    QString workspacePath_;
    QString sessionKey_ = QStringLiteral("session");
    QString buildSourceDir_;                                  // resolves relative paths in diagnostics
    QString buildSingleFile_;                                 // diagnostics without a file belong here
    QMap<QString, QMap<int, int>> diags_;                     // file -> line -> severity
    int problemCount_ = 0;
    int untitledCount_ = 0;
};
