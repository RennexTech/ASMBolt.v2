#include <QApplication>
#include <QIcon>
#include <QTimer>
#include <QDirIterator>
#include <QFontDatabase>
#include <QDir>
#include <QScreen>
#include <QFileInfo>
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("ASMBolt");
    app.setOrganizationName("ASMBolt");
    const QString fontsDir = QDir(QCoreApplication::applicationDirPath()).filePath("fonts");
    QDirIterator fontIt(fontsDir, QStringList() << "*.ttf" << "*.otf", QDir::Files, QDirIterator::Subdirectories);
    while (fontIt.hasNext()) QFontDatabase::addApplicationFont(fontIt.next());
#ifdef ASMBOLT_EMBEDDED_FONTS
    // Single-file builds carry their fonts inside the executable (see ASMBOLT_EMBED_FONTS in CMakeLists.txt).
    QDirIterator embeddedFonts(":/embedded-fonts", QStringList() << "*.ttf" << "*.otf", QDir::Files, QDirIterator::Subdirectories);
    while (embeddedFonts.hasNext()) QFontDatabase::addApplicationFont(embeddedFonts.next());
#endif
    app.setWindowIcon(QIcon(":/icons/app.png"));
    Theme::apply(app);

    MainWindow w;
    w.resize(QSize(1360, 860).boundedTo(app.primaryScreen()->availableSize()));
    w.show();

    const QStringList args = app.arguments();
    const int screenshotIndex = args.indexOf("--screenshot");
    const int workspaceIndex = args.indexOf("--workspace");
    const int sessionIndex = args.indexOf("--session-id");
    const int openIndex = args.indexOf("--open");

    if (sessionIndex >= 0 && sessionIndex + 1 < args.size())
        w.setSessionId(args.at(sessionIndex + 1));

    if (workspaceIndex >= 0 && workspaceIndex + 1 < args.size())
        w.setWorkspace(args.at(workspaceIndex + 1), true);

    w.restoreSession(openIndex < 0);

    // A new workspace window can receive several files after --open.
    if (openIndex >= 0) {
        for (int n = openIndex + 1; n < args.size(); ++n) {
            if (args.at(n).startsWith("--")) break;
            if (QFileInfo(args.at(n)).isFile()) w.openFile(args.at(n));
        }
    } else if (workspaceIndex < 0 && args.size() > 1 && !args.at(1).startsWith("--")) {
        if (QFileInfo(args.at(1)).isDir()) w.setWorkspace(args.at(1), true);
        else w.openFile(args.at(1));
    }

    // Dev helper: ASMBolt --screenshot out.png
    if (screenshotIndex >= 0 && screenshotIndex + 1 < args.size()) {
        const QString out = args.at(screenshotIndex + 1);
        QTimer::singleShot(1800, &app, [&app, &w, out] { w.grab().save(out); app.quit(); });
    }
    return app.exec();
}
