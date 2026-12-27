#include <QApplication>
#include <QDebug>

#include <clocale>

#include <mpv/client.h>
#include <sqlite3.h>

#include "app/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // QApplication resets the locale; libmpv requires LC_NUMERIC=C before mpv_create().
    std::setlocale(LC_NUMERIC, "C");

    app.setApplicationName("shriek");
    app.setOrganizationName("shriek");

    qInfo().noquote() << QStringLiteral("Shriek starting: sqlite3 %1, mpv client API %2.%3")
                             .arg(QString::fromUtf8(sqlite3_libversion()))
                             .arg(MPV_CLIENT_API_VERSION >> 16)
                             .arg(MPV_CLIENT_API_VERSION & 0xFFFF);

    MainWindow window;
    window.show();
    return app.exec();
}
