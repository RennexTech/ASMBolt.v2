#include "Theme.h"
#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

namespace Theme {

QString styleSheet()
{
    QString s = R"QSS(
* { font-family: "Segoe UI", "Inter", "Ubuntu", "Noto Sans", sans-serif; font-size: 10pt; }
QMainWindow, QDialog { background: @bg; }
QWidget { color: @tx; }
QToolTip { background: @pn2; color: @tx; border: 1px solid @bd; padding: 5px; }

QToolBar { background: @pn; border: none; border-bottom: 1px solid @bd; padding: 8px 12px; spacing: 8px; }
QToolBar::separator { background: @bd; width: 1px; margin: 4px 8px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 7px 7px; color: @tx; }
QToolButton:hover { background: @pn2; border-color: @bd; }
QToolButton:checked { background: @pn2; border-color: @ac; }

QPushButton { background: @pn2; border: 1px solid @bd; border-radius: 8px; padding: 7px 12px; }
QPushButton:hover { border-color: @ac; }
QPushButton:disabled { color: @dim; background: @pn; border-color: @bd; }
QPushButton#accent { border: none; color: white; font-weight: 600; padding: 8px 14px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #7c5cff, stop:1 #4c8dff); }
QPushButton#accent:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #8f73ff, stop:1 #65a0ff); }
QPushButton#accent:disabled { background: @pn2; color: @dim; }
QPushButton#danger { color: @rd; border-color: #5a2a36; }
QPushButton#danger:hover { background: #3a1f28; border-color: @rd; }
QPushButton#danger:disabled { color: @dim; border-color: @bd; background: @pn; }
QPushButton#link { background: transparent; border: 1px solid @bd; padding: 3px 10px; border-radius: 6px; font-size: 8.5pt; color: @cy; }
QPushButton#link:hover { border-color: @cy; }

QComboBox { background: @pn2; border: 1px solid @bd; border-radius: 8px; padding: 6px 8px; min-width: 88px; }
QComboBox:hover { border-color: @ac; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: @pn2; border: 1px solid @bd; selection-background-color: @ac; outline: 0; padding: 4px; }

QDockWidget { titlebar-close-icon: none; }
QDockWidget::title { background: @pn; padding: 11px 14px; border-bottom: 1px solid @bd; font-weight: 600; }

QTabWidget::pane { border: none; border-top: 1px solid @bd; background: @bg; }
QTabBar { background: @pn; }
QTabBar::tab { background: transparent; color: @dim; padding: 9px 18px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: @tx; border-bottom: 2px solid @ac; }
QTabBar::tab:hover { color: @tx; }

QPlainTextEdit { background: @bg; border: none; selection-background-color: #3a3f66; }
QPlainTextEdit#console { background: #0b0d12; padding: 8px; }
QListWidget { background: #0b0d12; border: none; outline: 0; padding: 6px; }
QListWidget::item { padding: 7px 10px; border-radius: 6px; }
QListWidget::item:hover { background: @pn; }
QListWidget::item:selected { background: @pn2; }

QLineEdit { background: @pn2; border: 1px solid @bd; border-radius: 8px; padding: 7px 12px; }
QLineEdit:focus { border-color: @ac; }
QLineEdit:disabled { color: @dim; background: @pn; }

QStatusBar { background: @pn; border-top: 1px solid @bd; color: @dim; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @dim; padding: 0 8px; }
QSplitter::handle { background: @bd; }
QSplitter::handle:vertical { height: 1px; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #2a3046; border-radius: 5px; min-height: 30px; margin: 2px; }
QScrollBar::handle:vertical:hover { background: #3a4263; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: #2a3046; border-radius: 5px; min-width: 30px; margin: 2px; }
QScrollBar::handle:horizontal:hover { background: #3a4263; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QFrame#card { background: @pn2; border: 1px solid @bd; border-radius: 10px; }
QFrame#card:hover { border-color: #384063; }
QFrame#fileBar { background: @pn; border-bottom: 1px solid @bd; }
QWidget#toolPanel { background: @bg; }
QLabel#cardName { font-weight: 600; }
QLabel#sub { color: @dim; font-size: 8.5pt; }
QLabel#section { color: @dim; font-weight: 700; font-size: 8pt; }
QLabel#logo { font-size: 15pt; font-weight: 800; }
QLabel#fileName { font-weight: 600; font-size: 10.5pt; }
QLabel#badge { background: @pn2; border: 1px solid @bd; border-radius: 10px; padding: 3px 11px; color: @cy; font-size: 8.5pt; font-weight: 600; }
QMenu { background: @pn2; border: 1px solid @bd; padding: 6px; }
QMenu::item { padding: 7px 22px; border-radius: 6px; }
QMenu::item:selected { background: @ac; }
QTabWidget#editorTabs QTabBar::tab { padding: 8px 14px; border-right: 1px solid @bd; }
QTabWidget#editorTabs QTabBar::tab:selected { background: @bg; }
QTreeView { background: @bg; border: none; outline: 0; }
QScrollArea, QScrollArea > QWidget > QWidget { background: @bg; }
)QSS";

    s.replace("@pn2", "#1b1f2d");
    s.replace("@pn", "#151822");
    s.replace("@bg", "#0e1016");
    s.replace("@bd", "#262b3d");
    s.replace("@tx", "#d8dbe5");
    s.replace("@dim", "#7d869f");
    s.replace("@ac", "#7c5cff");
    s.replace("@rd", "#ff5d73");
    s.replace("@cy", "#5ad1ff");
    return s;
}

void apply(QApplication &app)
{
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window, bg);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, bg);
    p.setColor(QPalette::AlternateBase, panel);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, panel2);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::ToolTipBase, panel2);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor("#5ad1ff"));
    p.setColor(QPalette::PlaceholderText, dim);
    p.setColor(QPalette::Disabled, QPalette::Text, dim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, dim);
    app.setPalette(p);
    app.setStyleSheet(styleSheet());
}

} // namespace Theme
