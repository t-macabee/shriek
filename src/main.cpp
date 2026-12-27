#include <QApplication>
#include <QDebug>

#include <clocale>

#include <mpv/client.h>
#include <sqlite3.h>

#include "app/AppIcon.h"
#include "app/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // QApplication resets the locale; libmpv requires LC_NUMERIC=C before mpv_create().
    std::setlocale(LC_NUMERIC, "C");

    app.setApplicationName("shriek");
    app.setOrganizationName("shriek");
    app.setWindowIcon(AppIcon::create());
    app.setDesktopFileName(QStringLiteral("shriek"));

    const unsigned long mpvVersion = mpv_client_api_version();
    qInfo().noquote() << QStringLiteral("Shriek starting: sqlite3 %1, mpv client API %2.%3")
                             .arg(QString::fromUtf8(sqlite3_libversion()))
                             .arg(mpvVersion >> 16)
                             .arg(mpvVersion & 0xFFFF);

    MainWindow window;
    window.show();
    return app.exec();
}
