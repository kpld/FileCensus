#include "gui/MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QPainter>
#include <QPixmap>

namespace {

// Lightweight programmatic fallback icon so the window always has a crisp vector-rendered icon.
QIcon createAppIcon() {
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Rounded slate-blue badge
    p.setBrush(QColor(37, 99, 235));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(4, 4, 56, 56, 12, 12);

    // Folder silhouette
    p.setBrush(QColor(255, 255, 255, 235));
    p.drawRoundedRect(13, 21, 38, 27, 4, 4);
    p.drawRoundedRect(13, 16, 18, 9, 3, 3);

    // Three mini bar-chart columns inside the folder
    p.setBrush(QColor(37, 99, 235));
    p.drawRoundedRect(20, 34, 5, 10, 1.5, 1.5);
    p.drawRoundedRect(29, 27, 5, 17, 1.5, 1.5);
    p.drawRoundedRect(38, 30, 5, 14, 1.5, 1.5);

    return QIcon(pm);
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("FileCensus"));
    app.setApplicationVersion(QStringLiteral(FILECENSUS_VERSION));
    app.setOrganizationName(QStringLiteral("FileCensus"));
    app.setWindowIcon(createAppIcon());

    MainWindow win;
    win.show();
    return app.exec();
}
