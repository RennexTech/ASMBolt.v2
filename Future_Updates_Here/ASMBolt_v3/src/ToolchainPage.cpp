#include "ToolchainPage.h"
#include "Toolchain.h"
#include "Theme.h"
#include <functional>
#include <QtWidgets>

namespace {

// ---- install methods (Windows PowerShell). Method 1 is tried first, method 2 is the backup. ----
struct Method { QString name, script; };

QString psQuote(QString s) { return "'" + s.replace("'", "''") + "'"; }

// Appends one folder to the *user* PATH. Never replaces it, and keeps %VARIABLES% unexpanded.
QString addPathScript(const QString &dirExpression)
{
    return "$d = " + dirExpression + "\n"
           "$k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Environment', $true)\n"
           "$old = [string]$k.GetValue('Path', '', 'DoNotExpandEnvironmentNames')\n"
           "if (($old -split ';') -notcontains $d) { $k.SetValue('Path', ((@($old.TrimEnd(';'), $d) | Where-Object { $_ }) -join ';'), 'ExpandString') }\n"
           "$k.Close()\n"
           "[Environment]::SetEnvironmentVariable('ASMBOLT_PATH_CHANGED', $null, 'User')   # tells Windows to reload\n"
           "if (($env:Path -split ';') -notcontains $d) { $env:Path += \";$d\" }\n"
           "Write-Host \"On your PATH: $d\"\n";
}

Method winget(const QString &pkg, const QString &extra = {})
{
    return {"winget", "winget install --exact --id " + pkg + " --accept-package-agreements --accept-source-agreements" + extra
                      + "\nif ($LASTEXITCODE -ne 0) { throw \"winget failed with code $LASTEXITCODE\" }\n"};
}

Method zip(const QString &id, const QString &url, const QString &exe, const QString &sha256 = {})
{
    QString s = "$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'\n"
                "$z = \"$env:TEMP\\asmbolt-" + id + ".zip\"\n"
                "$to = \"$env:LOCALAPPDATA\\ASMBolt\\tools\\" + id + "\"\n"
                "curl.exe -L --fail -o $z " + psQuote(url) + "\n"
                "if ($LASTEXITCODE -ne 0) { throw 'Download failed' }\n";
    if (!sha256.isEmpty())
        s += "if ((Get-FileHash $z -Algorithm SHA256).Hash -ne " + psQuote(sha256) + ") { throw 'Checksum mismatch: do not use this file' }\n";
    s += "Expand-Archive $z $to -Force\n"
         "$hit = Get-ChildItem $to -Recurse -Filter " + exe + " | Select-Object -First 1\n"
         "if (-not $hit) { throw '" + exe + " is not in the download' }\n";
    return {"direct download", s + addPathScript("$hit.DirectoryName")};
}

QList<Method> methodsFor(const QString &id)
{
    const QString arm = "https://gitlab.arm.com/api/v4/projects/10698/packages/generic/gnu-toolchain/15.3.rel1/arm-gnu-toolchain-15.3.rel1-mingw-w64-x86_64-";
    const QString vcArgs = "--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended";
    if (id == "msvc") return {
        winget("Microsoft.VisualStudio.BuildTools", " --override \"" + vcArgs + "\""),
        {"Microsoft installer (VS 2022)",
         "$ErrorActionPreference = 'Stop'\n$f = \"$env:TEMP\\vs_buildtools.exe\"\n"
         "curl.exe -L --fail -o $f 'https://aka.ms/vs/17/release/vs_buildtools.exe'\n"
         "if ($LASTEXITCODE -ne 0) { throw 'Download failed' }\n"
         "$p = Start-Process $f -ArgumentList '" + vcArgs + "' -Wait -PassThru\n"
         "if ($p.ExitCode -ne 0 -and $p.ExitCode -ne 3010) { throw \"Installer failed with code $($p.ExitCode)\" }\n"}};
    if (id == "nasm") return {winget("NASM.NASM"),
        zip(id, "https://www.nasm.us/pub/nasm/releasebuilds/3.01/win64/nasm-3.01-win64.zip", "nasm.exe")};
    if (id == "fasm") return {winget("fasm.fasm"), zip(id, "https://flatassembler.net/fasmw17332.zip", "fasm.exe")};
    if (id == "uasm") return {zip(id, "https://github.com/Terraspace/UASM/releases/download/v2.62/uasm262_x64.zip", "uasm*.exe", "D034F0BDE478CDFE3FD727A97F6216678DE2B75B510C39C00256262AEBC45522")};
    // ARM uses Arm's own zips: a winget Arm package has been reported to overwrite the user's PATH.
    if (id == "arm64as") return {zip(id, arm + "aarch64-none-elf.zip", "aarch64-none-elf-as.exe")};
    if (id == "arm32as") return {zip(id, arm + "arm-none-eabi.zip", "arm-none-eabi-as.exe")};
    if (id == "clang") return {winget("LLVM.LLVM")};
    if (id == "rustc") return {winget("Rustlang.Rustup"),
        {"rustup-init", "$ErrorActionPreference = 'Stop'\n$f = \"$env:TEMP\\rustup-init.exe\"\n"
                        "curl.exe -L --fail -o $f 'https://win.rustup.rs/x86_64'\n"
                        "if ($LASTEXITCODE -ne 0) { throw 'Download failed' }\n& $f -y\n"
                        "if ($LASTEXITCODE -ne 0) { throw 'rustup failed' }\n"}};
    return {winget("BrechtSanders.WinLibs.POSIX.UCRT")};   // gcc, g++, as, ld
}

QString guideFor(const Tool &t)
{
    QString h;
    if (t.id == "msvc")
        h = "<h3>MASM: 32-bit and 64-bit</h3>"
            "<p>MASM is two programs. <b>ml.exe</b> builds 32-bit code and <b>ml64.exe</b> builds 64-bit code. "
            "ASM Bolt picks one from the target box (Win32 or Win64).</p>"
            "<p><b>No Visual Studio?</b> Install the free <b>Build Tools</b> below (no IDE, several GB). Microsoft's licence terms apply. "
            "Or use <b>UASM</b>, a small free MASM-compatible assembler that does both 32 and 64-bit. It is not 100% identical to MASM, "
            "and it only assembles: you still need a linker.</p>"
            "<p><b>Moved Visual Studio?</b> Press <b>Folder…</b> and choose the new folder, for example D:\\VSProfessional.</p>";
    else if (t.id == "uasm")
        h = "<p>Free MASM-compatible assembler for 32 and 64-bit. It does not link: 64-bit programs can be linked by GCC "
            "(WinLibs); 32-bit linking needs MSVC or a 32-bit MinGW.</p>";
    else
        h = "<p>" + t.note.toHtmlEscaped() + "</p>";
#ifdef Q_OS_WIN
    h += "<h3>Already have it?</h3><ol><li>Press <b>Program…</b> or <b>Folder…</b> above and choose it. That is all ASM Bolt needs.</li>"
         "<li>Optional: <b>Add to PATH</b> so terminals find it too.</li></ol>"
         "<h3>Add to PATH by hand</h3><ol><li>Press Start, type <i>environment variables</i>, open "
         "<i>Edit environment variables for your account</i>.</li><li>Select <b>Path</b>, then <b>Edit</b>, then <b>New</b>.</li>"
         "<li>Paste the folder that holds the program, then OK.</li><li>Press <b>Rescan</b> here. Open a new terminal to use it there.</li></ol>"
         "<h3>If installing fails</h3><p>Copy the command, paste it into PowerShell and read the last lines. "
         "Common causes: no internet, a proxy or antivirus blocking the download, or winget missing (update <i>App Installer</i>).</p>";
#else
    h += "<h3>Install on this system</h3><pre>sudo apt install nasm binutils gcc g++ clang\n"
         "sudo apt install fasm\n"
         "sudo apt install binutils-aarch64-linux-gnu\n"
         "sudo apt install binutils-arm-linux-gnueabihf</pre>"
         "<p>Or press <b>Program…</b> above to choose a copy you already have.</p>";
#endif
    if (!t.homepage.isEmpty()) h += "<p>Official page: <a href='" + t.homepage + "'>" + t.homepage + "</a></p>";
    return h;
}

const Tool *toolById(const QString &id)
{
    for (const Tool &t : Toolchain::instance().tools()) if (t.id == id) return &t;
    return nullptr;
}

} // namespace

ToolchainPage::ToolchainPage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    auto *across = new QSplitter(Qt::Horizontal);
    root->addWidget(across);
    list_ = new QListWidget;
    across->addWidget(list_);

    auto *right = new QWidget;
    auto *v = new QVBoxLayout(right);
    title_ = new QLabel; title_->setObjectName("fileName");
    status_ = new QLabel; status_->setWordWrap(true); status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status_->setTextFormat(Qt::PlainText);
    v->addWidget(title_);
    v->addWidget(status_);

    location_ = new QLineEdit;
    location_->setPlaceholderText("My own location (program or folder). Empty = find automatically");
    v->addWidget(location_);
    auto button = [](const QString &text, QBoxLayout *row) { auto *b = new QPushButton(text); row->addWidget(b); return b; };
    auto *r1 = new QHBoxLayout;
    auto *file = button("Program…", r1);
    auto *folder = button("Folder…", r1);
    auto *use = button("Save", r1); use->setObjectName("accent");
    autoBtn_ = button("Automatic", r1);
    pathBtn_ = button("Add to PATH", r1);
    auto *rescan = button("Rescan", r1);
    r1->addStretch();
    v->addLayout(r1);

    auto *r2 = new QHBoxLayout;
    method1_ = button("Install", r2); method1_->setObjectName("accent");
    copy1_ = button("Copy command", r2);
    method2_ = button("Backup method", r2);
    copy2_ = button("Copy backup", r2);
    r2->addStretch();
    v->addLayout(r2);

    auto *down = new QSplitter(Qt::Vertical);
    guide_ = new QTextBrowser; guide_->setOpenExternalLinks(true);
    log_ = new QPlainTextEdit; log_->setObjectName("console"); log_->setReadOnly(true);
    log_->setPlaceholderText("Install output appears here");
    log_->setMaximumBlockCount(2000);
    down->addWidget(guide_);
    down->addWidget(log_);
    down->setSizes({360, 130});
    v->addWidget(down, 1);
    across->addWidget(right);
    list_->setMinimumWidth(230);
    across->setSizes({240, 700});
    across->setStretchFactor(1, 1);

    connect(list_, &QListWidget::currentRowChanged, this, [this] { showCurrent(); });
    connect(file, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, "Choose the program");
        if (!f.isEmpty()) save(f);
    });
    connect(folder, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, "Choose the folder it is installed in");
        if (!d.isEmpty()) save(d);
    });
    connect(use, &QPushButton::clicked, this, [this] { save(location_->text()); });
    connect(location_, &QLineEdit::returnPressed, this, [this] { save(location_->text()); });
    connect(autoBtn_, &QPushButton::clicked, this, [this] { save({}); });
    connect(rescan, &QPushButton::clicked, this, &ToolchainPage::rescanRequested);
    connect(pathBtn_, &QPushButton::clicked, this, &ToolchainPage::addToPath);
    connect(method1_, &QPushButton::clicked, this, [this] { install(currentId(), 0, true); });
    connect(method2_, &QPushButton::clicked, this, [this] { install(currentId(), 1, false); });
    auto copy = [this](int i) {
        const auto m = methodsFor(currentId());
        if (i < m.size()) { QApplication::clipboard()->setText(m[i].script); log_->appendPlainText("Copied. Paste into PowerShell:\n" + m[i].script); }
    };
    connect(copy1_, &QPushButton::clicked, this, [copy] { copy(0); });
    connect(copy2_, &QPushButton::clicked, this, [copy] { copy(1); });
    reload();
}

QString ToolchainPage::currentId() const
{
    return list_->currentItem() ? list_->currentItem()->data(Qt::UserRole).toString() : QString();
}

void ToolchainPage::reload()
{
    const QString keep = currentId();
    const QSignalBlocker block(list_);
    list_->clear();
    for (const Tool &t : Toolchain::instance().tools()) {
        auto *it = new QListWidgetItem((t.found ? "●  " : "○  ") + t.name, list_);
        it->setData(Qt::UserRole, t.id);
        it->setForeground(t.found ? Theme::green : Theme::comment);
        if (t.id == keep) list_->setCurrentItem(it);
    }
    if (!list_->currentItem() && list_->count()) list_->setCurrentRow(0);
    showCurrent();
}

void ToolchainPage::showTool(const QString &id)
{
    for (int i = 0; i < list_->count(); ++i)
        if (list_->item(i)->data(Qt::UserRole).toString() == id) list_->setCurrentRow(i);
}

void ToolchainPage::showCurrent()
{
    const Tool *t = toolById(currentId());
    if (!t) return;
    title_->setText(t->name);
    QString s = t->found ? "Ready: " + t->path + (t->version.isEmpty() ? "" : "\nVersion: " + t->version) : "Not found";
    if (!t->origin.isEmpty()) s += "\n" + t->origin;
    status_->setText(s);
    location_->setText(QDir::toNativeSeparators(Toolchain::instance().savedLocation(t->id)));
    guide_->setHtml(guideFor(*t));
#ifdef Q_OS_WIN
    const bool win = true;
#else
    const bool win = false;
#endif
    const auto m = methodsFor(t->id);
    method1_->setVisible(win); copy1_->setVisible(win);
    method2_->setVisible(win && m.size() > 1); copy2_->setVisible(win && m.size() > 1);
    method1_->setText("Install (" + m.first().name + ")");
    if (m.size() > 1) method2_->setText("Backup: " + m[1].name);
    pathBtn_->setVisible(win);
    pathBtn_->setEnabled(t->found && !proc_);
    method1_->setEnabled(!proc_);
    method2_->setEnabled(!proc_);
}

void ToolchainPage::save(const QString &path)
{
    const QString id = currentId();
    if (id.isEmpty()) return;
    Toolchain::instance().setSavedLocation(id, path);
    emit rescanRequested();
    const Tool *t = toolById(id);
    if (t && !path.trimmed().isEmpty() && t->origin != "your saved location")
        QMessageBox::warning(this, "Not found there", "ASM Bolt could not find a working " + t->name + " at:\n" + path);
}

void ToolchainPage::addToPath()
{
    const Tool *t = toolById(currentId());
    if (!t || !t->found) return;
    QString dir = QFileInfo(t->path).absolutePath();
    if (t->id == "msvc") {   // the folder with ml64.exe and link.exe, not the one with vcvars
        QDir tools(dir + "/../../Tools/MSVC");
        const auto v = tools.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
        if (v.isEmpty()) return;
        dir = QDir::cleanPath(tools.absoluteFilePath(v.first() + "/bin/Hostx64/x64"));
    }
    runScript("$ErrorActionPreference = 'Stop'\n" + addPathScript(psQuote(QDir::toNativeSeparators(dir))),
              [this](bool) { emit rescanRequested(); });
}

void ToolchainPage::install(const QString &id, int method, bool fallThrough)
{
    const auto m = methodsFor(id);
    if (method >= m.size() || proc_) return;
    if (QMessageBox::question(this, "Install", "Run this in PowerShell?\n\n" + m[method].script) != QMessageBox::Yes) return;
    log_->appendPlainText("=== " + id + ": " + m[method].name + " ===");
    runScript(m[method].script, [this, id, method, fallThrough, m](bool ok) {
        emit rescanRequested();
        const Tool *t = toolById(id);
        if (ok && t && t->found) { log_->appendPlainText("Done: " + t->path); return; }
        log_->appendPlainText(ok ? "The command finished but the tool is still not found. Use Folder… to point to it."
                                 : "That method failed.");
        if (fallThrough && method + 1 < m.size()) install(id, method + 1, true);   // offer the backup
    });
}

void ToolchainPage::runScript(const QString &script, std::function<void(bool)> done)
{
    if (proc_) return;
    auto *file = new QTemporaryFile(QDir::tempPath() + "/asmbolt-XXXXXX.ps1", this);
    if (!file->open()) { log_->appendPlainText("Could not create a temporary script."); delete file; return; }
    file->write("\xEF\xBB\xBF" + script.toUtf8());
    file->close();
    proc_ = new QProcess(this);
    proc_->setProcessChannelMode(QProcess::MergedChannels);
    showCurrent();
    connect(proc_, &QProcess::readyReadStandardOutput, this, [this] {
        const QString out = QString::fromLocal8Bit(proc_->readAllStandardOutput()).remove('\r').trimmed();
        if (!out.isEmpty()) log_->appendPlainText(out);
    });
    auto end = [this, file, done](bool ok) {
        if (!proc_) return;
        proc_->deleteLater(); proc_ = nullptr;
        file->deleteLater();
        showCurrent();
        done(ok);
    };
    connect(proc_, &QProcess::finished, this, [end](int code, QProcess::ExitStatus st) { end(st == QProcess::NormalExit && code == 0); });
    connect(proc_, &QProcess::errorOccurred, this, [this, end](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) { log_->appendPlainText("PowerShell could not be started."); end(false); }
    });
    proc_->start("powershell.exe", {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", QDir::toNativeSeparators(file->fileName())});
}
