#include "app/AppIcon.h"

#include <QColor>
#include <QPainter>
#include <QPen>
#include <QPixmap>

#include <array>

namespace AppIcon {

QIcon create()
{
    QIcon icon;
    const std::array<int, 7> sizes = {16, 24, 32, 48, 64, 128, 256};
    const std::array<qreal, 5> barHeights = {28.0, 56.0, 84.0, 52.0, 24.0};

    for (const int size : sizes) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.scale(size / 128.0, size / 128.0);

        painter.setPen(QPen(QColor(QStringLiteral("#282d38")), 3.0));
        painter.setBrush(QColor(QStringLiteral("#0f1116")));
        painter.drawRoundedRect(QRectF(3.0, 3.0, 122.0, 122.0), 28.0, 28.0);

        painter.setPen(Qt::NoPen);
        for (int i = 0; i < static_cast<int>(barHeights.size()); ++i) {
            const qreal x = 18.0 + i * 20.0;
            const qreal height = barHeights.at(i);
            const qreal y = 64.0 - height / 2.0;
            painter.setBrush(QColor(i == 2 ? QStringLiteral("#e06c4e")
                                           : QStringLiteral("#e6eaf2")));
            painter.drawRoundedRect(QRectF(x, y, 12.0, height), 6.0, 6.0);
        }
        painter.end();

        icon.addPixmap(pixmap);
    }
    return icon;
}

}
