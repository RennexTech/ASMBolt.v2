#pragma once
#include <QColor>
#include <QString>

class QApplication;

namespace Theme {
inline const QColor bg("#0e1016");
inline const QColor panel("#151822");
inline const QColor panel2("#1b1f2d");
inline const QColor border("#262b3d");
inline const QColor text("#d8dbe5");
inline const QColor dim("#7d869f");
inline const QColor accent("#7c5cff");
inline const QColor bolt("#ffc857");
inline const QColor green("#3ddc97");
inline const QColor red("#ff5d73");
inline const QColor orange("#ffb86b");
inline const QColor cyan("#5ad1ff");
inline const QColor violet("#c792ea");
inline const QColor pink("#ff7b9c");
inline const QColor yellow("#ffcb6b");
inline const QColor peach("#f78c6c");
inline const QColor lime("#c3e88d");
inline const QColor comment("#5c6482");

QString styleSheet();
void apply(QApplication &app);
}
