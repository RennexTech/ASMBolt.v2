#include "MainWindow.h"
#include "CodeEditor.h"
#include "Highlighter.h"
#include "Templates.h"
#include "Theme.h"
#include "Toolchain.h"

#include <QtWidgets>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setAcceptDrops(true);
    Toolchain::instance().load();
    buildUi();

    connect(&builder_, &Builder::output, this, &MainWindow::writeConsole);
    connect(&builder_, &Builder::diagnostic, this, &MainWindow::addProblem);
    connect(&builder_, &Builder::stateChanged, this, &MainWindow::onBuilderState);
    connect(&builder_, &Builder::finished, this, [this](bool ok) {
        if (!ok && problemCount_ > 0) bottomTabs_->setCurrentIndex(1);
    });

    rebuildToolPanel();                          // initial toolchain state
    QTimer::singleShot(50, this, [this] { rescanTools(); });
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------------------
void MainWindow::buildUi()
{
    auto *tb = new QToolBar("Main", this);
    tb->setObjectName("mainBar");
    tb->setMovable(false);
    tb->setFloatable(false);
    tb->setContextMenuPolicy(Qt::PreventContextMenu);
    addToolBar(Qt::TopToolBarArea, tb);

    auto *logo = new QLabel("ASM<span style='color:#ffc857'>⚡</span>BOLT");
    logo->setObjectName("logo");
    logo->setTextFormat(Qt::RichText);
    logo->setContentsMargins(2, 0, 14, 0);
    tb->addWidget(logo);

    auto addAct = [&](const QString &text, const QKeySequence &ks, auto slot) {
        QAction *a = tb->addAction(text);
        a->setShortcut(ks);
        const QString name = text == "⚙" ? "Settings" : text == "Folder" ? "Open folder" : text == "Check" ? "Check syntax" : text;
        a->setToolTip(name + "  (" + ks.toString(QKeySequence::NativeText) + ")");
        connect(a, &QAction::triggered, this, slot);
    };
    addAct("New", QKeySequence::New, [this] { newFile(); });
    addAct("Open", QKeySequence::Open, [this] { openDialog(); });
    addAct("Save", QKeySequence::Save, [this] { save(); });
    addAct("Folder", QKeySequence("Ctrl+K, Ctrl+O"), [this] { openWorkspace(); });
    addAct("Project", QKeySequence("Ctrl+Shift+P"), [this] { editProject(); });
    addAct("Check", QKeySequence("Ctrl+Shift+B"), [this] { checkSyntax(); });
    addAct("⚙", QKeySequence("Ctrl+,"), [this] { openSettings(); });
    tb->addSeparator();

    dialectBox_ = new QComboBox;
    for (Dialect d : {Dialect::Auto, Dialect::Nasm, Dialect::Masm, Dialect::Gas, Dialect::Fasm, Dialect::Arm,
                      Dialect::C, Dialect::Cpp, Dialect::Rust})
        dialectBox_->addItem(DialectUtil::name(d), int(d));
    dialectBox_->setToolTip("Language of the current tab");
    tb->addWidget(dialectBox_);

    targetBox_ = new QComboBox;
    for (Target t : {Target::Win64, Target::Win32, Target::Linux64, Target::Linux32})
        targetBox_->addItem(DialectUtil::targetName(t), int(t));
    targetBox_->setCurrentIndex(targetBox_->findData(int(DialectUtil::hostDefault())));
    targetBox_->setToolTip("Output target");
    tb->addWidget(targetBox_);

    auto *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);

    buildBtn_ = new QPushButton("Build");
    buildBtn_->setToolTip("Build (F7)  •  current file only: Ctrl+F7");
    runBtn_ = new QPushButton("▶  Build && Run");
    runBtn_->setObjectName("accent");
    runBtn_->setToolTip("Build and run (F5)  •  current file only: Ctrl+F5");
    stopBtn_ = new QPushButton("■  Stop");
    stopBtn_->setObjectName("danger");
    stopBtn_->setToolTip("Stop (Shift+F5)");
    stopBtn_->setEnabled(false);
    tb->addWidget(buildBtn_);
    tb->addWidget(runBtn_);
    tb->addWidget(stopBtn_);

    auto *toggleTools = tb->addAction("Toolchains");
    toggleTools->setCheckable(true);
    toggleTools->setChecked(true);

    // ---- tabbed editor ----------------------------------------------------
    tabs_ = new QTabWidget;
    tabs_->setObjectName("editorTabs");
    tabs_->setTabsClosable(true);
    tabs_->setMovable(true);
    tabs_->setDocumentMode(true);
    tabs_->setElideMode(Qt::ElideNone);
    tabs_->setUsesScrollButtons(true);
    badge_ = new QLabel;
    badge_->setObjectName("badge");
    tabs_->tabBar()->setDrawBase(false);
    tabs_->tabBar()->setExpanding(false);
    tabs_->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    tabs_->tabBar()->installEventFilter(this);
    connect(tabs_, &QTabWidget::tabCloseRequested, this, [this](int i) { closeTab(i); });
    connect(tabs_, &QTabWidget::currentChanged, this, [this] { currentTabChanged(); });
    connect(tabs_->tabBar(), &QTabBar::customContextMenuRequested, this, [this](const QPoint &pos) {
        const int i = tabs_->tabBar()->tabAt(pos);
        if (i < 0) return;
        CodeEditor *e = editorAt(i);
        const QString path = e->path;
        QMenu m(this);
        m.addAction("Close\tCtrl+W", this, [this, i] { closeTab(i); });
        m.addAction("Close others", this, [this, i] { closeOthers(i); });
        m.addAction("Close all", this, [this] { closeOthers(-1); });
        m.addSeparator();
        m.addAction("Save", this, [this, e] { save(e); });
        m.addAction("Save as…", this, [this, e] { saveAs(e); });
        m.addAction("Save all\tCtrl+Alt+S", this, [this] { saveAll(); });
        if (!path.isEmpty()) {
            m.addSeparator();
            m.addAction("Copy path", this, [path] { QApplication::clipboard()->setText(QDir::toNativeSeparators(path)); });
            m.addAction("Reveal in file manager", this, [this, path] { revealPath(path); });
        }
        m.exec(tabs_->tabBar()->mapToGlobal(pos));
    });

    auto *editorWrap = new QWidget;
    auto *ev = new QVBoxLayout(editorWrap);
    ev->setContentsMargins(0, 0, 0, 0);
    ev->setSpacing(0);
    ev->addWidget(tabs_, 1);
    ev->addWidget(buildFindBar());

    // ---- bottom panel ----------------------------------------------------
    console_ = new QPlainTextEdit;
    console_->setObjectName("console");
    console_->setReadOnly(true);
    console_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(10);
    console_->setFont(mono);

    input_ = new QLineEdit;
    input_->setPlaceholderText("Program input (while running)  —  type and press Enter");
    input_->setEnabled(false);

    auto *outPage = new QWidget;
    auto *ol = new QVBoxLayout(outPage);
    ol->setContentsMargins(0, 0, 0, 8);
    ol->setSpacing(6);
    ol->addWidget(console_, 1);
    auto *inRow = new QHBoxLayout;
    inRow->setContentsMargins(10, 0, 10, 0);
    inRow->addWidget(input_);
    ol->addLayout(inRow);

    problems_ = new QListWidget;
    bottomTabs_ = new QTabWidget;
    bottomTabs_->addTab(outPage, "Output");
    bottomTabs_->addTab(problems_, "Problems");

    auto *split = new QSplitter(Qt::Vertical);
    split->addWidget(editorWrap);
    split->addWidget(bottomTabs_);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    split->setSizes({560, 240});
    split->setChildrenCollapsible(false);
    setCentralWidget(split);

    buildExplorer();

    // ---- toolchain dock --------------------------------------------------
    toolDock_ = new QDockWidget("Toolchains", this);
    toolDock_->setObjectName("toolDock");
    toolDock_->setFeatures(QDockWidget::NoDockWidgetFeatures);
    auto *panel = new QWidget;
    panel->setObjectName("toolPanel");
    auto *pl = new QVBoxLayout(panel);
    pl->setContentsMargins(12, 12, 12, 12);
    pl->setSpacing(8);

    auto *head = new QHBoxLayout;
    toolSummary_ = new QLabel;
    toolSummary_->setObjectName("sub");
    auto *rescan = new QPushButton("Rescan");
    rescan->setObjectName("link");
    head->addWidget(toolSummary_, 1);
    head->addWidget(rescan);
    installProgress_ = new QProgressBar; installProgress_->setRange(0, 0); installProgress_->setTextVisible(false); installProgress_->setMaximumHeight(5); installProgress_->hide();
    pl->addWidget(installProgress_);
    pl->addLayout(head);

    auto *listHost = new QWidget;
    listHost->setObjectName("toolPanel");
    toolList_ = new QVBoxLayout(listHost);
    toolList_->setContentsMargins(0, 0, 0, 0);
    toolList_->setSpacing(8);
    toolList_->setAlignment(Qt::AlignTop);
    auto *scroll = new QScrollArea;          // the list is taller than small screens
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(listHost);
    pl->addWidget(scroll, 1);
    toolDock_->setWidget(panel);
    toolDock_->setMinimumWidth(250);
    addDockWidget(Qt::LeftDockWidgetArea, toolDock_);
    splitDockWidget(explorerDock_, toolDock_, Qt::Horizontal);
    resizeDocks({explorerDock_, toolDock_}, {220, 260}, Qt::Horizontal);
    const bool showTools = QSettings().value("ui/showTools", true).toBool();
    toggleTools->setChecked(showTools);
    toolDock_->setVisible(showTools);

    posLabel_ = new QLabel("Ln 1, Col 1");
    statusBar()->addPermanentWidget(badge_);
    statusBar()->addPermanentWidget(posLabel_);
    statusBar()->showMessage(QString("Ready  •  host: %1").arg(DialectUtil::hostIsWindows() ? "Windows" : "Linux"));

    // ---- wiring ------------------------------------------------------------
    connect(toggleTools, &QAction::triggered, this, [this](bool on) {
        toolDock_->setVisible(on);
        QSettings().setValue("ui/showTools", on);
    });
    connect(rescan, &QPushButton::clicked, this, &MainWindow::rescanTools);
    connect(buildBtn_, &QPushButton::clicked, this, [this] { startBuild(false); });
    connect(runBtn_, &QPushButton::clicked, this, [this] { startBuild(true); });
    connect(stopBtn_, &QPushButton::clicked, &builder_, &Builder::stop);
    connect(input_, &QLineEdit::returnPressed, this, [this] {
        builder_.sendInput(input_->text() + "\n");
        input_->clear();
    });
    connect(problems_, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) { openProblem(problems_->row(it)); });
    connect(problems_, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) { openProblem(problems_->row(it)); });

    detectTimer_ = new QTimer(this);
    detectTimer_->setSingleShot(true);
    detectTimer_->setInterval(450);
    connect(detectTimer_, &QTimer::timeout, this, &MainWindow::refreshDialect);
    indentTimer_ = new QTimer(this);
    indentTimer_->setSingleShot(true);
    indentTimer_->setInterval(700);
    connect(indentTimer_, &QTimer::timeout, this, &MainWindow::checkIndentation);
    connect(dialectBox_, &QComboBox::activated, this, [this] {
        if (auto *e = editor()) e->forced = Dialect(dialectBox_->currentData().toInt());
        refreshDialect();
    });

    buildMenusAndShortcuts();
}

QWidget *MainWindow::buildFindBar()
{
    findBar_ = new QFrame;
    findBar_->setObjectName("fileBar");
    auto *h = new QHBoxLayout(findBar_);
    h->setContentsMargins(10, 6, 10, 6);
    findEdit_ = new QLineEdit; findEdit_->setPlaceholderText("Find");
    replaceEdit_ = new QLineEdit; replaceEdit_->setPlaceholderText("Replace");
    caseBox_ = new QCheckBox("Aa");
    h->addWidget(findEdit_, 1);
    h->addWidget(replaceEdit_, 1);
    h->addWidget(caseBox_);
    auto button = [&](const QString &t, auto slot) {
        auto *b = new QPushButton(t);
        b->setObjectName("link");
        connect(b, &QPushButton::clicked, this, slot);
        h->addWidget(b);
    };
    button("Previous", [this] { find(true); });
    button("Next", [this] { find(false); });
    button("Replace", [this] { replaceOne(); });
    button("All", [this] { replaceAll(); });
    button("✕", [this] { findBar_->hide(); if (editor()) editor()->setFocus(); });
    connect(findEdit_, &QLineEdit::returnPressed, this, [this] { find(false); });
    findBar_->hide();
    return findBar_;
}

void MainWindow::buildMenusAndShortcuts()
{
    auto key = [this](const QKeySequence &ks, auto slot) { new QShortcut(ks, this, slot); };
    key(Qt::Key_F5, [this] { startBuild(true); });
    key(Qt::Key_F7, [this] { startBuild(false); });
    key(Qt::CTRL | Qt::Key_F5, [this] { startBuild(true, true); });
    key(Qt::CTRL | Qt::Key_F7, [this] { startBuild(false, true); });
    key(Qt::SHIFT | Qt::Key_F5, [this] { builder_.stop(); });
    key(Qt::CTRL | Qt::Key_W, [this] { closeTab(tabs_->currentIndex()); });
    key(Qt::CTRL | Qt::ALT | Qt::Key_S, [this] { saveAll(); });
    key(Qt::CTRL | Qt::SHIFT | Qt::Key_S, [this] { if (editor()) saveAs(editor()); });
    auto cycle = [this](int step) { if (tabs_->count()) tabs_->setCurrentIndex((tabs_->currentIndex() + step + tabs_->count()) % tabs_->count()); };
    key(Qt::CTRL | Qt::Key_Tab, [cycle] { cycle(1); });
    key(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab, [cycle] { cycle(-1); });
    key(Qt::CTRL | Qt::Key_Slash, [this] { if (editor()) editor()->toggleComment(); });
    key(Qt::CTRL | Qt::Key_G, [this] {
        if (!editor()) return;
        bool ok = false;
        const int line = QInputDialog::getInt(this, "Go to line", "Line:", 1, 1, editor()->blockCount(), 1, &ok);
        if (ok) editor()->goToLine(line);
    });
    auto showFind = [this] {
        if (!editor()) return;
        const QString sel = editor()->textCursor().selectedText();
        if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator)) findEdit_->setText(sel);
        findBar_->show();
        findEdit_->setFocus();
        findEdit_->selectAll();
    };
    key(QKeySequence::Find, showFind);
    key(Qt::CTRL | Qt::Key_H, showFind);
    key(Qt::Key_F3, [this] { find(false); });
    key(Qt::SHIFT | Qt::Key_F3, [this] { find(true); });
    auto *esc = new QShortcut(Qt::Key_Escape, findBar_, [this] { findBar_->hide(); if (editor()) editor()->setFocus(); });
    esc->setContext(Qt::WidgetWithChildrenShortcut);
}

// ---- find / replace -------------------------------------------------------
void MainWindow::find(bool backwards)
{
    CodeEditor *e = editor();
    if (!e || findEdit_->text().isEmpty()) return;
    QTextDocument::FindFlags f;
    if (backwards) f |= QTextDocument::FindBackward;
    if (caseBox_->isChecked()) f |= QTextDocument::FindCaseSensitively;
    if (e->find(findEdit_->text(), f)) return;
    const QTextCursor old = e->textCursor();       // wrap around
    e->moveCursor(backwards ? QTextCursor::End : QTextCursor::Start);
    if (!e->find(findEdit_->text(), f)) { e->setTextCursor(old); statusBar()->showMessage("Not found", 2000); }
}

void MainWindow::replaceOne()
{
    CodeEditor *e = editor();
    if (!e) return;
    QTextCursor c = e->textCursor();
    if (c.selectedText().compare(findEdit_->text(), caseBox_->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive) == 0 && c.hasSelection())
        c.insertText(replaceEdit_->text());
    find(false);
}

void MainWindow::replaceAll()
{
    CodeEditor *e = editor();
    if (!e || findEdit_->text().isEmpty()) return;
    const QTextDocument::FindFlags f = caseBox_->isChecked() ? QTextDocument::FindCaseSensitively : QTextDocument::FindFlags();
    QTextCursor block(e->document());
    block.beginEditBlock();
    int n = 0;
    for (QTextCursor c = e->document()->find(findEdit_->text(), 0, f); !c.isNull(); c = e->document()->find(findEdit_->text(), c, f)) {
        c.insertText(replaceEdit_->text());
        ++n;
    }
    block.endEditBlock();
    statusBar()->showMessage(QString("Replaced %1").arg(n), 3000);
}

// ---- tabs -----------------------------------------------------------------
CodeEditor *MainWindow::editorAt(int i) const { return qobject_cast<CodeEditor *>(tabs_->widget(i)); }
CodeEditor *MainWindow::editor() const { return editorAt(tabs_->currentIndex()); }

int MainWindow::tabFor(const QString &path) const
{
    const QFileInfo want(path);
    for (int i = 0; i < tabs_->count(); ++i)
        if (!editorAt(i)->path.isEmpty() && QFileInfo(editorAt(i)->path) == want) return i;
    return -1;
}

CodeEditor *MainWindow::addTab()
{
    auto *e = new CodeEditor;
    e->highlighter = new Highlighter(e->document());
    applyEditorSettings(e);
    connect(e, &QPlainTextEdit::textChanged, detectTimer_, qOverload<>(&QTimer::start));
    connect(e, &QPlainTextEdit::textChanged, indentTimer_, qOverload<>(&QTimer::start));
    connect(e, &QPlainTextEdit::cursorPositionChanged, this, [this, e] {
        const QTextCursor c = e->textCursor();
        posLabel_->setText(QString("Ln %1, Col %2").arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
    });
    connect(e->document(), &QTextDocument::modificationChanged, this, [this] { updateTitle(); });
    return e;
}

void MainWindow::newFile(Dialect d)
{
    const Dialect forced = d;
    if (d == Dialect::Auto) d = Dialect(dialectBox_->currentData().toInt());
    if (d == Dialect::Auto) d = Dialect::Nasm;
    CodeEditor *e = addTab();
    ++untitledCount_;
    e->untitledName = QString("untitled%1.%2").arg(untitledCount_).arg(DialectUtil::defaultExtension(d));
    e->forced = forced;
    e->detected = d;
    e->setPlainText(Templates::hello(d, currentTarget()));
    e->document()->setModified(false);
    tabs_->setCurrentIndex(tabs_->addTab(e, e->untitledName));
    currentTabChanged();
}

bool MainWindow::openFile(const QString &p)
{
    const QString path = QFileInfo(p).absoluteFilePath();
    const int existing = tabFor(path);
    if (existing >= 0) { tabs_->setCurrentIndex(existing); return true; }

    QFile f(path);
    if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Open failed", "Could not read:\n" + path);
        return false;
    }
    if (f.size() > 8 * 1024 * 1024 || f.peek(8192).contains('\0')) {
        statusBar()->showMessage("Not a text file (or larger than 8 MB): " + QFileInfo(path).fileName(), 5000);
        return false;       // saving a binary through a text editor would corrupt it
    }
    QByteArray data = f.readAll();
    CodeEditor *e = addTab();
    e->path = path;
    e->bom = data.startsWith("\xEF\xBB\xBF");
    if (e->bom) data.remove(0, 3);
    e->crlf = data.contains("\r\n");
    data.replace("\r\n", "\n");
    const QString text = QString::fromUtf8(data);
    e->detected = DialectUtil::detect(text, path);
    e->setPlainText(text);
    e->document()->setModified(false);

    // Replace a pristine untitled tab rather than piling them up.
    CodeEditor *cur = editor();
    if (tabs_->count() == 1 && cur && cur->path.isEmpty() && !cur->document()->isModified()) {
        tabs_->removeTab(0);
        cur->deleteLater();
    }
    tabs_->setCurrentIndex(tabs_->addTab(e, QFileInfo(path).fileName()));
    paintDiagnostics(e);
    currentTabChanged();
    return true;
}

void MainWindow::openDialog()
{
    const QString dir = editor() && !editor()->path.isEmpty() ? QFileInfo(editor()->path).absolutePath() : workspacePath_;
    const QStringList files = QFileDialog::getOpenFileNames(this, "Open files", dir,
        "Source (*.asm *.s *.S *.inc *.nasm *.masm *.fasm *.gas *.c *.h *.cpp *.hpp *.cc *.cxx *.rs);;All files (*)");
    for (const QString &p : files) openFile(p);
}

bool MainWindow::maybeDiscard(CodeEditor *e)
{
    if (!e->document()->isModified()) return true;
    tabs_->setCurrentWidget(e);
    const QString name = e->path.isEmpty() ? e->untitledName : QFileInfo(e->path).fileName();
    const auto r = QMessageBox::question(this, "Unsaved changes", "Save changes to " + name + "?",
                                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Save) return save(e);
    return r == QMessageBox::Discard;
}

bool MainWindow::closeTab(int i)
{
    CodeEditor *e = editorAt(i);
    if (!e || !maybeDiscard(e)) return false;
    tabs_->removeTab(tabs_->indexOf(e));
    e->deleteLater();
    currentTabChanged();
    return true;
}

void MainWindow::closeOthers(int keep)
{
    QWidget *k = keep >= 0 ? tabs_->widget(keep) : nullptr;
    for (int i = tabs_->count() - 1; i >= 0; --i)
        if (tabs_->widget(i) != k && !closeTab(i)) return;
}

bool MainWindow::eventFilter(QObject *o, QEvent *e)
{
    if (tabs_ && o == tabs_->tabBar() && e->type() == QEvent::MouseButtonRelease) {
        auto *m = static_cast<QMouseEvent *>(e);
        if (m->button() == Qt::MiddleButton) {          // middle click closes, as in VS Code
            const int i = tabs_->tabBar()->tabAt(m->position().toPoint());
            if (i >= 0) closeTab(i);
            return true;
        }
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::currentTabChanged()
{
    CodeEditor *e = editor();
    if (e) {
        dialectBox_->setCurrentIndex(dialectBox_->findData(int(e->forced)));
        e->setFocus();
    }
    refreshDialect();
    updateTitle();
    checkIndentation();
}

bool MainWindow::save(CodeEditor *e)
{
    if (!e) e = editor();
    if (!e) return false;
    if (e->path.isEmpty()) return saveAs(e);
    QByteArray data = e->toPlainText().toUtf8();
    if (e->crlf) data.replace("\n", "\r\n");
    if (e->bom) data.prepend("\xEF\xBB\xBF");
    QSaveFile f(e->path);       // atomic: a failed write never truncates the source
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        QMessageBox::warning(this, "Save failed", "Could not write:\n" + e->path);
        return false;
    }
    e->document()->setModified(false);
    updateTitle();
    return true;
}

bool MainWindow::saveAs(CodeEditor *e)
{
    const QString start = e->path.isEmpty() ? QDir(workspacePath_).filePath(e->untitledName) : e->path;
    const QString p = QFileDialog::getSaveFileName(this, "Save file", start,
        "Source (*.asm *.s *.S *.inc *.c *.h *.cpp *.hpp *.rs);;All files (*)");
    if (p.isEmpty()) return false;
    e->path = QFileInfo(p).absoluteFilePath();
    if (!save(e)) return false;
    refreshDialect();
    offerNewFiles();
    return true;
}

bool MainWindow::saveAll()
{
    for (int i = 0; i < tabs_->count(); ++i)
        if (editorAt(i)->document()->isModified() && !save(editorAt(i))) return false;
    return true;
}

void MainWindow::updateTitle()
{
    for (int i = 0; i < tabs_->count(); ++i) {
        CodeEditor *e = editorAt(i);
        const QString name = e->path.isEmpty() ? e->untitledName : QFileInfo(e->path).fileName();
        tabs_->setTabText(i, name + (e->document()->isModified() ? "  ●" : ""));
        tabs_->setTabToolTip(i, QDir::toNativeSeparators(e->path));
    }
    CodeEditor *e = editor();
    if (!e) { setWindowTitle("ASM⚡BOLT"); return; }
    const QString name = e->path.isEmpty() ? e->untitledName : QFileInfo(e->path).fileName();
    setWindowTitle(QString("%1%2 — ASM⚡BOLT").arg(name, e->document()->isModified() ? "*" : ""));
}

void MainWindow::refreshDialect()
{
    CodeEditor *e = editor();
    if (!e) { badge_->clear(); return; }
    if (!e->path.isEmpty() || e->forced == Dialect::Auto)
        e->detected = DialectUtil::detect(e->toPlainText(), e->path.isEmpty() ? e->untitledName : e->path);
    const Dialect d = e->dialect();
    e->highlighter->setDialect(d);
    QString text = DialectUtil::name(d) + (e->forced == Dialect::Auto ? "  ·  auto" : "");
    if (project_.valid() && project_.contains(e->path)) text += "  ·  project " + project_.name;
    badge_->setText(text);
}

Target MainWindow::currentTarget() const { return Target(targetBox_->currentData().toInt()); }

void MainWindow::applyEditorSettings(CodeEditor *e)
{
    if (!e) return;
    QSettings s;
    const QString family = s.value("editor/fontFamily", "Lilex").toString();
    const int size = s.value("editor/fontSize", 12).toInt();
    QFont f(family);
    if (!QFontInfo(f).exactMatch() && family == "Lilex") f.setFamily("Consolas");
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(qBound(8, size, 28));
    // The application style sheet sets a font on every widget, so override it here.
    e->setStyleSheet(QString("QPlainTextEdit { font-family: \"%1\"; font-size: %2pt; }").arg(QFontInfo(f).family()).arg(f.pointSize()));
    e->setEditorFont(f);
    e->setIndentWidth(s.value("editor/indentWidth", 4).toInt());
    e->setAutoIndent(s.value("editor/autoIndent", true).toBool());
}

void MainWindow::checkIndentation()
{
    CodeEditor *e = editor();
    if (!e) return;
    QMap<int, int> issues;
    const Dialect d = e->dialect();
    const bool cLike = d == Dialect::C || d == Dialect::Cpp || d == Dialect::Rust;   // continuation lines are normal there
    const QStringList lines = e->toPlainText().split('\n');
    const int width = QSettings().value("editor/indentWidth", 4).toInt();
    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines[i];
        if (line.trimmed().isEmpty()) continue;
        int n = 0; bool tabs = false, spaces = false;
        while (n < line.size() && (line[n] == ' ' || line[n] == '\t')) { tabs |= line[n] == '\t'; spaces |= line[n] == ' '; ++n; }
        if (tabs && spaces) issues[i + 1] = 2;
        else if (!cLike && spaces && (n % width) != 0 && !line.mid(n).startsWith(';')) issues[i + 1] = 1;
    }
    e->setIndentationDiagnostics(issues);
}

// ---- close / drag & drop / session ------------------------------------------
void MainWindow::closeEvent(QCloseEvent *ev)
{
    for (int i = 0; i < tabs_->count(); ++i)
        if (!maybeDiscard(editorAt(i))) { ev->ignore(); return; }
    if (builder_.state() != Builder::State::Idle) builder_.stop();
    QStringList open;
    for (int i = 0; i < tabs_->count(); ++i)
        if (!editorAt(i)->path.isEmpty()) open << editorAt(i)->path;
    QSettings s;
    if (isPrimarySession()) {
        s.setValue(sessionKey_ + "/files", open);
        s.setValue(sessionKey_ + "/current", editor() ? editor()->path : QString());
    } else {
        // A spawned workspace window has a one-off id that is never reused, so keeping
        // its record would only pile up stale keys in the settings store.
        s.remove(sessionKey_);
    }
    ev->accept();
}

void MainWindow::restoreSession(bool createIfEmpty)
{
    QSettings s;
    const QString current = s.value(sessionKey_ + "/current").toString();
    for (const QString &p : s.value(sessionKey_ + "/files").toStringList())
        if (QFileInfo(p).isFile()) openFile(p);
    if (tabFor(current) >= 0) tabs_->setCurrentIndex(tabFor(current));
    if (createIfEmpty && tabs_->count() == 0) newFile();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    for (const QUrl &u : e->mimeData()->urls()) {
        if (!u.isLocalFile()) continue;
        const QString p = u.toLocalFile();
        if (QFileInfo(p).isDir()) setWorkspace(p, true);
        else openFile(p);
    }
}

// ---- build ------------------------------------------------------------------
void MainWindow::resetOutput()
{
    console_->clear();
    problems_->clear();
    problemCount_ = 0;
    diags_.clear();
    for (int i = 0; i < tabs_->count(); ++i) editorAt(i)->clearDiagnostics();
    bottomTabs_->setTabText(1, "Problems");
    bottomTabs_->setCurrentIndex(0);
}

void MainWindow::startBuild(bool run, bool singleFileOnly)
{
    if (builder_.state() != Builder::State::Idle) return;
    CodeEditor *e = editor();
    if (!e) return;
    refreshDialect();

    // F5 on a project file (or a header inside the project folder) builds the whole project.
    const bool inFolder = project_.valid() && !e->path.isEmpty() && e->path.startsWith(project_.root + "/");
    const QString suffix = QFileInfo(e->path).suffix().toLower();
    const bool header = QStringList{"h", "hpp", "hh", "hxx", "inc"}.contains(suffix);
    if (!singleFileOnly && inFolder && (project_.contains(e->path) || header)) {
        offerNewFiles();
        buildFiles({}, run);
        return;
    }
    if (header) { statusBar()->showMessage("Headers aren't built on their own. Open a source file or set up a project.", 5000); return; }
    if ((e->path.isEmpty() || e->document()->isModified()) && !save(e)) return;

    resetOutput();
    BuildRequest r;
    r.srcPath = e->path;
    r.dialect = e->dialect();
    r.target = currentTarget();
    buildSourceDir_ = QFileInfo(e->path).absolutePath();
    buildSingleFile_ = e->path;
    builder_.start(r, run);
}

// absFiles empty = the current project
void MainWindow::buildFiles(const QStringList &absFiles, bool run)
{
    if (builder_.state() != Builder::State::Idle) return;
    // Save edited files that exist on disk. An untitled scratch tab is not part of the
    // build, so it must not pop up a Save As dialog (or cancel the build).
    for (int i = 0; i < tabs_->count(); ++i) {
        CodeEditor *e = editorAt(i);
        if (!e->path.isEmpty() && e->document()->isModified() && !save(e)) return;
    }
    BuildRequest r;
    r.target = currentTarget();
    if (absFiles.isEmpty()) {
        r.sources = project_.absoluteFiles();
        r.rootDir = project_.root;
        r.name = project_.name;
        r.cflags = project_.cflags;
        r.libs = project_.libs;
    } else {
        r.sources = absFiles;
        r.rootDir = workspacePath_;
        r.name = QFileInfo(absFiles.first()).completeBaseName() + "_group";
    }
    if (r.sources.isEmpty()) return;
    resetOutput();
    buildSourceDir_ = r.rootDir;
    buildSingleFile_.clear();
    builder_.start(r, run);
}

void MainWindow::onBuilderState(int s)
{
    const bool idle = (Builder::State(s) == Builder::State::Idle);
    buildBtn_->setEnabled(idle);
    runBtn_->setEnabled(idle);
    stopBtn_->setEnabled(!idle);
    input_->setEnabled(Builder::State(s) == Builder::State::Running);
    if (Builder::State(s) == Builder::State::Running) input_->setFocus();
    statusBar()->showMessage(idle ? "Ready" : (Builder::State(s) == Builder::State::Building ? "Building…" : "Running…"));
}

void MainWindow::writeConsole(const QString &text, int kind)
{
    QColor c = Theme::text;
    switch (kind) {
    case Builder::Err:  c = Theme::red; break;
    case Builder::Warn: c = Theme::orange; break;
    case Builder::Info: c = Theme::cyan; break;
    case Builder::Cmd:  c = Theme::dim; break;
    case Builder::Ok:   c = Theme::green; break;
    case Builder::In:   c = Theme::violet; break;
    default: break;
    }
    QTextCharFormat f;
    f.setForeground(c);
    QTextCursor cur(console_->document());
    cur.movePosition(QTextCursor::End);
    cur.insertText(text, f);
    console_->verticalScrollBar()->setValue(console_->verticalScrollBar()->maximum());
}

void MainWindow::addProblem(const Diagnostic &d)
{
    ++problemCount_;
    const bool err = d.severity >= 2;
    QString file = d.file.trimmed();
    if (file.isEmpty()) file = d.line > 0 ? buildSingleFile_ : QString();
    else if (QFileInfo(file).isRelative()) file = QDir(buildSourceDir_).absoluteFilePath(file);
    if (!file.isEmpty()) file = QDir::cleanPath(QDir::fromNativeSeparators(file));

    QString where = file.isEmpty() ? QString() : QFileInfo(file).fileName();
    if (d.line > 0) where += (where.isEmpty() ? "line " : ":") + QString::number(d.line);
    auto *it = new QListWidgetItem(QString("%1  %2%3").arg(err ? "✖" : "⚠", where.isEmpty() ? QString() : where + "  —  ", d.message), problems_);
    it->setForeground(err ? Theme::red : Theme::orange);
    it->setData(Qt::UserRole, d.line);
    it->setData(Qt::UserRole + 1, file);
    if (d.line > 0 && !file.isEmpty()) {
        diags_[file][d.line] = qMax(diags_[file].value(d.line, 0), d.severity);
        const int i = tabFor(file);
        if (i >= 0) paintDiagnostics(editorAt(i));
    }
    bottomTabs_->setTabText(1, QString("Problems (%1)").arg(problemCount_));
}

void MainWindow::paintDiagnostics(CodeEditor *e)
{
    for (auto it = diags_.constBegin(); it != diags_.constEnd(); ++it)
        if (QFileInfo(it.key()) == QFileInfo(e->path)) { e->setDiagnostics(it.value()); return; }
}

void MainWindow::openProblem(int row)
{
    auto *it = problems_->item(row);
    if (!it) return;
    const int line = it->data(Qt::UserRole).toInt();
    const QString file = it->data(Qt::UserRole + 1).toString();
    if (line <= 0) return;
    if (!file.isEmpty() && QFileInfo(file).isFile() && !openFile(file)) return;
    if (editor()) editor()->goToLine(line);
}

void MainWindow::checkSyntax()
{
    if (syntaxProcess_ && syntaxProcess_->state() != QProcess::NotRunning) {
        statusBar()->showMessage("A syntax check is already running.", 2500);
        return;
    }
    CodeEditor *e = editor();
    if (!e || builder_.state() != Builder::State::Idle) return;
    if ((e->path.isEmpty() || e->document()->isModified()) && !save(e)) return;
    refreshDialect();
    const Dialect d = e->dialect();
    const QString path = e->path;
    const auto &T = Toolchain::instance();
    QString program, native; QStringList args;
    syntaxTemp_ = std::make_unique<QTemporaryDir>();
    if (!syntaxTemp_->isValid()) { syntaxTemp_.reset(); return; }
    const bool win = DialectUtil::targetIsWindows(currentTarget());
    const bool b64 = DialectUtil::targetIs64(currentTarget());
    const QString out = syntaxTemp_->path() + (win ? "/check.obj" : "/check.o");
    const bool msvc = T.has("msvc") && !T.vcvars(b64).isEmpty();
    auto viaMsvc = [&](const QString &cmd) {
        program = "cmd.exe";
        native = QString("/d /s /c \"\"%1\" >nul && %2 \"%3\"\"").arg(T.vcvars(b64), cmd, QDir::toNativeSeparators(path));
    };
    if (d == Dialect::Nasm && T.has("nasm")) { program = T.path("nasm"); args << "-f" << (win ? (b64 ? "win64" : "win32") : (b64 ? "elf64" : "elf32")) << "-I" << (QFileInfo(path).absolutePath() + "/") << "-o" << out << path; }
    else if (d == Dialect::Masm && msvc) viaMsvc(QString("%1 /nologo /Zs").arg(b64 ? "ml64" : "ml"));
    else if (d == Dialect::Masm && T.has("uasm")) { program = T.path("uasm"); args << "-nologo" << "-Zs" << path; }
    else if (d == Dialect::Gas && T.has("as")) { program = T.path("as"); args << (b64 ? "--64" : "--32") << "-o" << out << path; }
    else if (d == Dialect::Arm) {
        static const QRegularExpression arm64Re(R"(\b[xw](?:\d|[12]\d|30|zr)\b)", QRegularExpression::CaseInsensitiveOption);
        const QString id = arm64Re.match(e->toPlainText()).hasMatch() ? "arm64as" : "arm32as";
        if (T.has(id)) { program = T.path(id); args << "-o" << out << path; }
    }
    else if (d == Dialect::Fasm && T.has("fasm")) { program = T.path("fasm"); args << path << (syntaxTemp_->path() + "/check.bin"); }
    else if ((d == Dialect::C || d == Dialect::Cpp) && T.has(d == Dialect::C ? "gcc" : "gpp")) { program = T.path(d == Dialect::C ? "gcc" : "gpp"); args << "-fsyntax-only" << "-Wall" << path; }
    else if ((d == Dialect::C || d == Dialect::Cpp) && msvc) viaMsvc("cl /nologo /Zs /EHsc");
    else if (d == Dialect::Rust && T.has("rustc")) { program = T.path("rustc"); args << "--edition" << "2021" << "--emit=metadata" << "-o" << (syntaxTemp_->path() + "/check.rmeta") << path; }
    if (program.isEmpty()) {
        syntaxTemp_.reset();
        QMessageBox::information(this, "Syntax check unavailable", "The tool for this language was not detected. Open Toolchains and rescan.");
        return;
    }

    resetOutput();
    buildSourceDir_ = QFileInfo(path).absolutePath();
    buildSingleFile_ = path;
    writeConsole("Syntax check: " + DialectUtil::name(d) + "\n", Builder::Info);
    syntaxOutput_.clear();
    syntaxProcess_ = new QProcess(this);
    syntaxProcess_->setWorkingDirectory(buildSourceDir_);
    if (d == Dialect::Fasm) {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("INCLUDE", QDir::toNativeSeparators(T.dir("fasm") + "/INCLUDE"));
        syntaxProcess_->setProcessEnvironment(env);
    }
    auto read = [this](const QByteArray &b, int kind) {
        const QString chunk = QString::fromLocal8Bit(b);
        syntaxOutput_ += chunk;
        writeConsole(chunk, kind);
    };
    connect(syntaxProcess_, &QProcess::readyReadStandardOutput, this, [this, read] { read(syntaxProcess_->readAllStandardOutput(), Builder::Info); });
    connect(syntaxProcess_, &QProcess::readyReadStandardError, this, [this, read] { read(syntaxProcess_->readAllStandardError(), Builder::Warn); });
    connect(syntaxProcess_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int code, QProcess::ExitStatus st) {
        ErrorParser parser; parser.reset();
        for (const QString &line : syntaxOutput_.split('\n')) { Diagnostic diag; if (parser.parse(line, diag)) addProblem(diag); }
        const bool ok = st == QProcess::NormalExit && code == 0;
        writeConsole(ok ? "\nSyntax check passed.\n" : "\nSyntax check failed (exit code " + QString::number(code) + ").\n", ok ? Builder::Ok : Builder::Err);
        if (!ok && problemCount_ > 0) bottomTabs_->setCurrentIndex(1);
        syntaxProcess_->deleteLater(); syntaxProcess_ = nullptr; syntaxTemp_.reset();
        statusBar()->showMessage(ok ? "Syntax check passed" : "Syntax check failed", 4000);
    });
    connect(syntaxProcess_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && syntaxProcess_) {
            writeConsole("Could not start the tool. Check its path and permissions.\n", Builder::Err);
            syntaxProcess_->deleteLater(); syntaxProcess_ = nullptr; syntaxTemp_.reset();
        }
    });
#ifdef Q_OS_WIN
    syntaxProcess_->setNativeArguments(native);
#else
    Q_UNUSED(native)
#endif
    syntaxProcess_->start(program, args);
    statusBar()->showMessage("Checking syntax…");
}

void MainWindow::openSettings()
{
    QSettings s;
    QDialog d(this);
    d.setWindowTitle("ASM Bolt Settings");
    d.setMinimumWidth(420);
    auto *layout = new QVBoxLayout(&d);
    auto *form = new QFormLayout;
    auto *fontBtn = new QPushButton(s.value("editor/fontFamily", "Lilex").toString());
    auto *lilexInfo = new QLabel("Lilex is recommended. Install it from the official release, then restart ASM Bolt. Consolas is used automatically when Lilex is unavailable.");
    lilexInfo->setWordWrap(true); lilexInfo->setObjectName("sub");
    auto *fontSize = new QSpinBox; fontSize->setRange(8, 28); fontSize->setValue(s.value("editor/fontSize", 12).toInt());
    auto *indent = new QSpinBox; indent->setRange(2, 8); indent->setValue(s.value("editor/indentWidth", 4).toInt());
    auto *autoIndent = new QCheckBox("Automatically copy indentation on new lines"); autoIndent->setChecked(s.value("editor/autoIndent", true).toBool());
    auto *remember = new QCheckBox("Remember the last workspace folder"); remember->setChecked(s.value("workspace/remember", true).toBool());
    form->addRow("Editor font", fontBtn); form->addRow("Font size", fontSize); form->addRow("Indent width", indent);
    layout->addLayout(form); layout->addWidget(lilexInfo); layout->addWidget(autoIndent); layout->addWidget(remember);
    connect(fontBtn, &QPushButton::clicked, &d, [fontBtn, &d] {
        bool ok = false; const QString chosen = QFontDialog::getFont(&ok, QFont(fontBtn->text()), &d, "Choose editor font").family();
        if (ok) fontBtn->setText(chosen);
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons); connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept); connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() == QDialog::Accepted) {
        s.setValue("editor/fontFamily", fontBtn->text()); s.setValue("editor/fontSize", fontSize->value());
        s.setValue("editor/indentWidth", indent->value()); s.setValue("editor/autoIndent", autoIndent->isChecked());
        s.setValue("workspace/remember", remember->isChecked());
        if (!remember->isChecked()) s.remove("workspace/activeFolder");
        for (int i = 0; i < tabs_->count(); ++i) applyEditorSettings(editorAt(i));
    }
}

void MainWindow::installWithWinget(const QString &packageId, const QString &toolName)
{
#ifdef Q_OS_WIN
    console_->clear(); bottomTabs_->setCurrentIndex(0);
    installProgress_->show();
    writeConsole("Installing " + toolName + " with Windows Package Manager…\n", Builder::Info);
    auto *proc = new QProcess(this);
    connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc] { writeConsole(QString::fromLocal8Bit(proc->readAllStandardOutput()), Builder::Info); });
    connect(proc, &QProcess::readyReadStandardError, this, [this, proc] { writeConsole(QString::fromLocal8Bit(proc->readAllStandardError()), Builder::Warn); });
    connect(proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this, proc](int code, QProcess::ExitStatus) {
        writeConsole(code == 0 ? "\nInstall command completed. Rescanning tools…\n" : "\nInstaller exited with code " + QString::number(code) + ".\n", code == 0 ? Builder::Ok : Builder::Err);
        installProgress_->hide();
        proc->deleteLater();
        QTimer::singleShot(1800, this, [this] { rescanTools(); });
    });
    proc->start("winget", {"install", "--exact", "--id", packageId, "--silent", "--accept-package-agreements", "--accept-source-agreements"});
    if (!proc->waitForStarted(2500)) { installProgress_->hide(); writeConsole("winget was not found. Install App Installer / Windows Package Manager, or use the official download link.\n", Builder::Err); proc->deleteLater(); }
#else
    Q_UNUSED(packageId)
    QMessageBox::information(this, "Package manager", "Automatic winget installation is available on Windows only. Use the official download link for this platform.");
#endif
}

// ---- toolchains ----------------------------------------------------------
void MainWindow::rescanTools()
{
    statusBar()->showMessage("Scanning for assemblers and linkers…");
    QApplication::processEvents();
    Toolchain::instance().scan();
    rebuildToolPanel();
    statusBar()->showMessage("Scan complete", 3000);
}

void MainWindow::rebuildToolPanel()
{
    while (QLayoutItem *it = toolList_->takeAt(0)) {
        if (QWidget *w = it->widget()) w->deleteLater();
        delete it;
    }
    const auto &tools = Toolchain::instance().tools();
    int ready = 0;
    QString lastCat;

    for (const Tool &t : tools) {
        if (t.found) ++ready;
        if (t.category != lastCat) {
            lastCat = t.category;
            auto *sec = new QLabel(t.category.toUpper());
            sec->setObjectName("section");
            sec->setContentsMargins(2, 8, 0, 0);
            toolList_->addWidget(sec);
        }
        auto *card = new QFrame;
        card->setObjectName("card");
        auto *h = new QHBoxLayout(card);
        h->setContentsMargins(12, 10, 12, 10);
        h->setSpacing(10);

        auto *dot = new QLabel("●");
        dot->setStyleSheet(QString("color:%1; font-size:11pt;").arg(t.found ? Theme::green.name() : Theme::comment.name()));
        h->addWidget(dot);

        auto *col = new QVBoxLayout;
        col->setSpacing(1);
        auto *name = new QLabel(t.name);
        name->setObjectName("cardName");
        auto *sub = new QLabel(t.found ? (t.version.isEmpty() ? "ready" : "v" + t.version) : "not found");
        sub->setObjectName("sub");
        col->addWidget(name);
        col->addWidget(sub);
        h->addLayout(col, 1);

        card->setToolTip(t.found ? t.path : t.note);

        if (!t.found) {
            auto *actions = new QHBoxLayout;
            actions->setContentsMargins(0, 4, 0, 0);
            QString packageId;
            if (t.id == "nasm") packageId = "NASM.NASM";
            else if (t.id == "fasm") packageId = "fasm.fasm";
            else if (t.id == "arm64as") packageId = "Arm.ArmGnuToolchain";
            else if (t.id == "arm32as") packageId = "Arm.GnuArmEmbeddedToolchain";
            else if (t.id == "clang") packageId = "LLVM.LLVM";
            else if (t.id == "rustc") packageId = "Rustlang.Rustup";
            if (!packageId.isEmpty()) {
                auto *install = new QPushButton("Install");
                install->setObjectName("accent"); install->setToolTip("Install using winget; ASM Bolt will rescan when it finishes.");
                connect(install, &QPushButton::clicked, this, [this, packageId, name = t.name] { installWithWinget(packageId, name); });
                actions->addWidget(install);
            }
            auto *get = new QPushButton("Get");
            get->setObjectName("link");
            get->setToolTip(t.note);
            const QString url = t.homepage;
            connect(get, &QPushButton::clicked, this, [url] { QDesktopServices::openUrl(QUrl(url)); });
            actions->addWidget(get);
            actions->addStretch();
            col->addLayout(actions);
        }
        toolList_->addWidget(card);
    }
    toolSummary_->setText(tools.isEmpty() ? "" : QString("%1 of %2 tools ready").arg(ready).arg(tools.size()));
}
