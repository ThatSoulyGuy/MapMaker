#include "baking/TextureUtils.hpp"
#include <QPainter>
#include <QPen>
#include <QFont>
#include <algorithm>

QImage TextureUtils::MakeUvTestImage(int tiles, int tileSize)
{
    const int W = tiles * tileSize, H = tiles * tileSize;

    QImage img(W, H, QImage::Format_RGBA8888);

    img.fill(QColor(220, 220, 220));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont f = p.font();
    f.setPointSize(std::max(10, tileSize / 5));
    p.setFont(f);

    for (int v = 0; v < tiles; ++v)
    {
        for (int u = 0; u < tiles; ++u)
        {
            const QRect r(u * tileSize, v * tileSize, tileSize, tileSize);

            QColor a = ((u + v) & 1) ? QColor(200, 200, 200) : QColor(180, 180, 180);

            p.fillRect(r, a);

            p.setPen(QPen(QColor(60, 60, 60), 2));
            p.drawRect(r.adjusted(1, 1, -1, -1));

            p.setPen(Qt::black);
            p.drawText(r.adjusted(4, 4, -4, -4), Qt::AlignLeft | Qt::AlignTop, QString("U%1 V%2").arg(u).arg(v));
        }
    }

    p.end();

    return img.mirrored();
}
