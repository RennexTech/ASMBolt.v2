// Explorer tree, context menus and project (multi-file) handling.
#include "MainWindow.h"
#include "CodeEditor.h"

#include <QtWidgets>
#include <QFileSystemModel>
#include <QProcess>
#include <QUuid>

void MainWindow::buildExplorer()
{
    explorerDock_ = new QDockWidget("Explorer", this);
    explorerDock_->setObjectName("explorerDock");
    explorerDock_->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);

    fileModel_ = new QFileSystemModel(this);
    fileModel_->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    fileTree_ = new QTreeView;
    fileTree_->setModel(fileModel_);
    fileTree_->setHeaderHidden(true);
    for (int c = 1; c < 4; ++c) fileTree_->hideColumn(c);
    fileTree_->setAnimated(true);
    fileTree_->setIndentation(16);
    fileTree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    fileTree_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(fileTree_, &QWidget::customContextMenuRequested, this, &MainWindow::explorerMenu);
    auto openIndex = [this](const QModelIndex &idx) {
        const QString path = fileModel_->filePath(idx);
        if (QFileInfo(path).isFile()) openFile(path);
    };
    connect(fileTree_, &QTreeView::clicked, this, [openIndex](const QModelIndex &idx) {
        if (!(QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) openIndex(idx);
    });
    connect(fileTree_, &QTreeView::activated, this, openIndex);

    auto shortcut = [this](const QKeySequence &ks, auto slot) {
        auto *s = new QShortcut(ks, fileTree_);
        s->setContext(Qt::WidgetShortcut);
        connect(s, &QShortcut::activated, this, slot);
    };
    shortcut(Qt::Key_F2, [this] { if (!selectedPaths().isEmpty()) renamePath(selectedPaths().first()); });
    shortcut(Qt::Key_Delete, [this] { deletePaths(selectedPaths()); });

    auto *host = new QWidget;
    auto *v = new QVBoxLayout(host);
    v->setContentsMargins(0, 6, 0, 0);
    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(8, 0, 8, 0);
    auto button = [&](const QString &text, const QString &tip, auto slot) {
        auto *b = new QPushButton(text);
        b->setObjectName("link");
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, slot);
        bar->addWidget(b);
    };
    button("+ File", "New file in this folder", [this] { createInTree(workspacePath_, false); });
    button("+ Folder", "New folder", [this] { createInTree(workspacePath_, true); });
    button("Open…", "Open folder", [this] { openWorkspace(); });
    bar->addStretch();
    v->addLayout(bar);
    v->addWidget(fileTree_, 1);
    explorerDock_->setWidget(host);
    addDockWidget(Qt::LeftDockWidgetArea, explorerDock_);

    QSettings s;
    QString dir = s.value("workspace/remember", true).toBool() ? s.value("workspace/activeFolder").toString() : QString();
    if (dir.isEmpty() || !QDir(dir).exists()) dir = QDir::homePath();
    setWorkspace(dir, false);
}

void MainWindow::setWorkspace(const QString &dir, bool askProject)
{
    workspacePath_ = QDir(dir).absolutePath();
    fileModel_->setRootPath(workspacePath_);
    fileTree_->setRootIndex(fileModel_->index(workspacePath_));
    explorerDock_->setWindowTitle("Explorer — " + QDir(workspacePath_).dirName());
    // Only the main window decides which folder the next launch starts in; extra
    // workspace windows must not overwrite it.
    if (isPrimarySession() && QSettings().value("workspace/remember", true).toBool())
        QSettings().setValue("workspace/activeFolder", workspacePath_);
    project_.load(workspacePath_);
    if (askProject) offerProject();
    if (tabs_ && editor()) refreshDialect();
}

void MainWindow::openWorkspace()
{
    const QString dir = QFileDialog::getExistingDirectory(this, "Open Folder", workspacePath_);
    if (dir.isEmpty()) return;
    setWorkspace(dir, true);
    explorerDock_->show();
    statusBar()->showMessage("Workspace: " + QDir::toNativeSeparators(workspacePath_), 4000);
}

QStringList MainWindow::selectedPaths() const
{
    QStringList out;
    for (const QModelIndex &i : fileTree_->selectionModel()->selectedRows(0)) out << fileModel_->filePath(i);
    return out;
}

void MainWindow::explorerMenu(const QPoint &pos)
{
    const QModelIndex idx = fileTree_->indexAt(pos);
    // Right-clicking an unselected row starts a new selection; right-clicking an
    // already-selected row preserves the whole multi-selection.
    if (idx.isValid() && !fileTree_->selectionModel()->isSelected(idx)) {
        fileTree_->selectionModel()->clearSelection();
        fileTree_->selectionModel()->select(idx, QItemSelectionModel::Select | QItemSelectionModel::Rows);
        fileTree_->setCurrentIndex(idx);
    }
    const QStringList sel = idx.isValid() ? selectedPaths() : QStringList();
    const QString path = idx.isValid() ? fileModel_->filePath(idx) : workspacePath_;
    const bool isDir = QFileInfo(path).isDir();
    const QString dir = isDir ? path : QFileInfo(path).absolutePath();

    QStringList sources, asmFiles;
    for (const QString &p : sel) {
        if (!QFileInfo(p).isFile() || !DialectUtil::isSourceFile(p)) continue;
        sources << p;
        const QString ext = QFileInfo(p).suffix().toLower();
        if (!QStringList{"c", "cpp", "cc", "cxx", "rs"}.contains(ext)) asmFiles << p;
    }

    QMenu m(this);
    auto openInNewWorkspace = [this](const QString &root, const QStringList &files) {
        QStringList args;
        args << "--workspace" << root << "--session-id" << QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!files.isEmpty()) { args << "--open"; args << files; }
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), args))
            QMessageBox::warning(this, "New workspace", "ASMBolt could not start a new workspace window.");
    };
    if (idx.isValid() && !isDir) {
        m.addAction("Open in new tab", this, [this, sel] { for (const QString &p : sel) if (QFileInfo(p).isFile()) openFile(p); });
        if (!sel.isEmpty()) {
            m.addAction("Open selection in new workspace", this, [this, openInNewWorkspace, sel] {
                openInNewWorkspace(workspacePath_, sel);
            });
        }
        if (!sources.isEmpty()) {
            m.addAction("Build && run this file only", this, [this, path] { if (openFile(path)) startBuild(true, true); });
        }
        if (sources.size() > 1)
            m.addAction(QString("Build %1 selected files into one program").arg(sources.size()), this, [this, sources] { buildFiles(sources, true); });
        if (!asmFiles.isEmpty())
            m.addAction("Generate C header for assembly exports", this, [this, asmFiles] { generateHeader(asmFiles); });
        if (!sources.isEmpty() && path.startsWith(workspacePath_ + "/")) {
            const bool in = project_.contains(path);
            m.addAction(in ? "Remove from project" : "Add to project", this, [this, sources, in] {
                if (!project_.valid()) {
                    project_ = Project();
                    project_.root = workspacePath_;
                    project_.name = QDir(workspacePath_).dirName().replace(QRegularExpression("[^\\w.-]"), "_");
                }
                for (const QString &p : sources) {
                    const QString rel = QDir(project_.root).relativeFilePath(p);
                    project_.files.removeAll(rel);
                    project_.ignored.removeAll(rel);
                    (in ? project_.ignored : project_.files) << rel;
                }
                project_.save();
                refreshDialect();
            });
        }
        m.addSeparator();
    }
    m.addAction("New file…", this, [this, dir] { createInTree(dir, false); });
    m.addAction("New folder…", this, [this, dir] { createInTree(dir, true); });
    m.addAction("Open folder…", this, [this] { openWorkspace(); });
    if (idx.isValid() && isDir) {
        m.addAction("Use as workspace folder", this, [this, path] { setWorkspace(path, true); });
        m.addAction("Open folder in new workspace", this, [openInNewWorkspace, path] {
            openInNewWorkspace(path, {});
        });
    }
    m.addAction("Set up project…", this, [this] { editProject(); });
    if (idx.isValid()) {
        m.addSeparator();
        if (sel.size() == 1) m.addAction("Rename…\tF2", this, [this, path] { renamePath(path); });
        m.addAction("Move to trash\tDel", this, [this, sel] { deletePaths(sel); });
        m.addAction("Copy path", this, [path] { QApplication::clipboard()->setText(QDir::toNativeSeparators(path)); });
    }
    m.addAction("Reveal in file manager", this, [this, path] { revealPath(path); });
    m.exec(fileTree_->viewport()->mapToGlobal(pos));
}

void MainWindow::createInTree(const QString &dir, bool folder)
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, folder ? "New folder" : "New file",
        folder ? "Folder name:" : "File name (the extension picks the language: .asm .s .c .cpp .rs):", QLineEdit::Normal, {}, &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    const QString path = QDir(dir).filePath(name);
    if (QFileInfo::exists(path)) { QMessageBox::warning(this, "Already exists", name + " already exists."); return; }
    if (folder) {
        if (!QDir().mkpath(path)) QMessageBox::warning(this, "New folder", "Could not create the folder.");
        return;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) { QMessageBox::warning(this, "New file", "Could not create the file."); return; }
    f.close();
    openFile(path);
    offerNewFiles();
}

void MainWindow::renamePath(const QString &path)
{
    const QFileInfo fi(path);
    bool ok = false;
    const QString name = QInputDialog::getText(this, "Rename", "New name:", QLineEdit::Normal, fi.fileName(), &ok).trimmed();
    if (!ok || name.isEmpty() || name == fi.fileName() || name.contains('/') || name.contains('\\')) return;
    const QString to = fi.absolutePath() + "/" + name;
    if (!QDir().rename(path, to)) { QMessageBox::warning(this, "Rename", "Could not rename (does the name already exist?)."); return; }

    // keep open tabs and the project pointing at the new location
    auto moved = [&](const QString &p) { return p == path ? to : (p.startsWith(path + "/") ? to + p.mid(path.size()) : p); };
    for (int i = 0; i < tabs_->count(); ++i)
        if (!editorAt(i)->path.isEmpty()) editorAt(i)->path = moved(editorAt(i)->path);
    if (project_.valid()) {
        const QDir root(project_.root);
        for (QString &f : project_.files) f = root.relativeFilePath(moved(root.absoluteFilePath(f)));
        for (QString &f : project_.ignored) f = root.relativeFilePath(moved(root.absoluteFilePath(f)));
        project_.save();
    }
    updateTitle();
    refreshDialect();
}

void MainWindow::deletePaths(const QStringList &paths)
{
    if (paths.isEmpty()) return;
    const QString what = paths.size() == 1 ? QFileInfo(paths.first()).fileName() : QString("%1 items").arg(paths.size());
    if (QMessageBox::question(this, "Delete", "Move " + what + " to the trash?") != QMessageBox::Yes) return;
    for (const QString &path : paths) {
        if (!QFileInfo::exists(path)) continue;
        if (!QFile::moveToTrash(path)) { QMessageBox::warning(this, "Delete", "Could not move to trash:\n" + path); continue; }
        // Tabs with unsaved edits stay open so nothing is lost; the rest close.
        for (int i = tabs_->count() - 1; i >= 0; --i) {
            CodeEditor *e = editorAt(i);
            if ((e->path == path || e->path.startsWith(path + "/")) && !e->document()->isModified()) closeTab(i);
        }
    }
}

void MainWindow::revealPath(const QString &path)
{
#ifdef Q_OS_WIN
    if (QFileInfo(path).isFile()) {
        QProcess p;
        p.setProgram("explorer.exe");
        p.setNativeArguments("/select,\"" + QDir::toNativeSeparators(path) + "\"");
        p.startDetached();
        return;
    }
#endif
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).isDir() ? path : QFileInfo(path).absolutePath()));
}

// ---- projects ---------------------------------------------------------------
bool MainWindow::chooseProjectFiles(const QStringList &candidates, const QStringList &checked, const QString &question)
{
    QDialog d(this);
    d.setWindowTitle("Link files into one program");
    d.setMinimumSize(520, 420);
    auto *v = new QVBoxLayout(&d);
    auto *q = new QLabel(question);
    q->setWordWrap(true);
    v->addWidget(q);
    auto *list = new QListWidget;
    int entries = 0;
    for (const QString &f : candidates) {
        const bool entry = Project::definesEntry(QDir(workspacePath_).filePath(f));
        auto *it = new QListWidgetItem(f + (entry ? "      (has main / _start)" : ""), list);
        it->setData(Qt::UserRole, f);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        const bool on = checked.contains(f);
        it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        entries += entry;
    }
    v->addWidget(list, 1);
    auto *warn = new QLabel("A program has exactly one entry point. Tick only one file marked main / _start.");
    warn->setWordWrap(true);
    warn->setObjectName("sub");
    warn->setVisible(entries > 1);
    v->addWidget(warn);
    auto *name = new QLineEdit(project_.name.isEmpty() ? QDir(workspacePath_).dirName().replace(QRegularExpression("[^\\w.-]"), "_") : project_.name);
    auto *libs = new QLineEdit(project_.libs.join(' '));
    libs->setPlaceholderText("optional, space separated (e.g. m, user32)");
    auto *flags = new QLineEdit(project_.cflags.join(' '));
    flags->setPlaceholderText("optional (e.g. -O2 -masm=intel)");
    auto *form = new QFormLayout;
    form->addRow("Program name", name);
    form->addRow("Libraries", libs);
    form->addRow("C/C++ flags", flags);
    v->addLayout(form);
    auto *bb = new QDialogButtonBox;
    bb->addButton("Link into one program", QDialogButtonBox::AcceptRole);
    bb->addButton("Keep files separate", QDialogButtonBox::RejectRole);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(bb);
    if (d.exec() != QDialog::Accepted) return false;

    project_.root = workspacePath_;
    project_.name = name->text().trimmed().replace(QRegularExpression("[^\\w.-]"), "_");
    if (project_.name.isEmpty() || project_.name.startsWith('.')) project_.name = "program";
    project_.libs = libs->text().split(' ', Qt::SkipEmptyParts);
    project_.cflags = flags->text().split(' ', Qt::SkipEmptyParts);
    project_.files.clear();
    project_.ignored.clear();
    for (int i = 0; i < list->count(); ++i) {
        const QString f = list->item(i)->data(Qt::UserRole).toString();
        (list->item(i)->checkState() == Qt::Checked ? project_.files : project_.ignored) << f;
    }
    if (!project_.save()) QMessageBox::warning(this, "Project", "Could not write asmbolt.project.json in this folder.");
    return true;
}

// Default selection: everything, except extra files that define their own entry point.
static QStringList suggested(const QString &root, const QStringList &files)
{
    QStringList entries, out;
    for (const QString &f : files)
        if (Project::definesEntry(QDir(root).filePath(f))) entries << f;
    QString main = entries.value(0);
    for (const QString &f : std::as_const(entries))
        if (QFileInfo(f).completeBaseName() == "main") main = f;
    for (const QString &f : files)
        if (!entries.contains(f) || f == main) out << f;
    return out;
}

void MainWindow::offerProject()
{
    if (project_.valid()) { offerNewFiles(); return; }
    if (workspacePath_ == QDir::homePath() || QDir(workspacePath_).isRoot()) return;
    const QStringList files = Project::scanSources(workspacePath_);
    if (files.size() < 2) return;
    QStringList declined = QSettings().value("project/declined").toStringList();
    if (declined.contains(workspacePath_)) return;
    if (!chooseProjectFiles(files, suggested(workspacePath_, files),
            QString("This folder has %1 source files. Should they be compiled and linked into one program? "
                    "If you keep them separate, each file builds into its own build/<file>/ folder.").arg(files.size()))) {
        declined << workspacePath_;
        QSettings().setValue("project/declined", declined);
    }
    refreshDialect();
}

void MainWindow::offerNewFiles()
{
    if (!project_.valid()) return;
    QStringList fresh;
    for (const QString &f : Project::scanSources(project_.root))
        if (!project_.files.contains(f) && !project_.ignored.contains(f)) fresh << f;
    if (fresh.isEmpty()) return;
    const auto r = QMessageBox::question(this, "New files in project",
        "These new files aren't part of \"" + project_.name + "\" yet:\n\n  " + fresh.mid(0, 12).join("\n  ") +
        "\n\nLink them into the program?", QMessageBox::Yes | QMessageBox::No);
    (r == QMessageBox::Yes ? project_.files : project_.ignored) << fresh;
    project_.save();
    refreshDialect();
}

void MainWindow::editProject()
{
    if (workspacePath_ == QDir::homePath()) { openWorkspace(); return; }
    const QStringList files = Project::scanSources(workspacePath_);
    if (files.isEmpty()) { QMessageBox::information(this, "Project", "There are no source files in this folder yet."); return; }
    QStringList declined = QSettings().value("project/declined").toStringList();
    if (chooseProjectFiles(files, project_.valid() ? project_.files : suggested(workspacePath_, files),
                           "Tick the files that link into one program.")) {
        declined.removeAll(workspacePath_);
        QSettings().setValue("project/declined", declined);
    }
    refreshDialect();
}

void MainWindow::generateHeader(const QStringList &asmFiles)
{
    const QString path = QDir(workspacePath_).filePath("asm_exports.h");
    if (QFileInfo::exists(path) &&
        QMessageBox::question(this, "Replace header", "asm_exports.h already exists. Replace it?") != QMessageBox::Yes) return;
    const int open = tabFor(path);
    if (open >= 0 && !closeTab(open)) return;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(Interop::header(asmFiles, "ASM_EXPORTS_H").toUtf8());
    if (f.commit()) openFile(path);
}
