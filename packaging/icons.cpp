// Draw a two-sided depth chart and generate all three application icons.
// c++ -fPIC -std=c++17 packaging/icons.cpp -o build/icons $(pkg-config --cflags --libs Qt6Gui)
// ./build/icons
#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QImage>
#include <QMap>
#include <QPainter>
#include <QPainterPath>

static void save(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.flush())
        qFatal("Unable to write %s", qPrintable(path));
}

int main()
{
    QImage original(1024, 1024, QImage::Format_ARGB32_Premultiplied);
    original.fill(Qt::transparent);
    QPainter painter(&original);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#221b25"));
    painter.drawRoundedRect(QRectF(16, 16, 992, 992), 225, 225);
    const auto depth = [&](QColor color) {
        QPainterPath line;
        line.moveTo(145, 300);
        line.lineTo(265, 300);
        line.lineTo(265, 457);
        line.lineTo(410, 457);
        line.lineTo(410, 620);
        QPainterPath area = line;
        area.lineTo(410, 765);
        area.lineTo(145, 765);
        area.closeSubpath();
        painter.fillPath(area, QColor(color.red(), color.green(), color.blue(), 65));
        painter.strokePath(line, QPen(color, 76, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    depth(QColor("#41e5ad"));
    painter.translate(1024, 0);
    painter.scale(-1, 1);
    depth(QColor("#ff7794"));
    painter.setBrush(QColor("#ffda79"));
    painter.drawEllipse(QPointF(512, 730), 46, 46);
    painter.end();
    if (!original.save("ui/icon.png"))
        qFatal("Unable to write ui/icon.png");
    QMap<int, QByteArray> images;
    for (int n : {16, 24, 32, 48, 64, 128, 256, 512, 1024}) {
        QBuffer buffer(&images[n]);
        if (!buffer.open(QIODevice::WriteOnly) ||
            !original.scaled(n, n, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                 .convertToFormat(QImage::Format_ARGB32).save(&buffer, "PNG"))
            qFatal("Unable to encode %dpx icon", n);
    }

    // ICO uses little-endian offsets. A zero width denotes 256px.
    const QList<int> sizes{16, 24, 32, 48, 64, 128, 256};
    QByteArray ico;
    QDataStream win(&ico, QIODevice::WriteOnly);
    win.setByteOrder(QDataStream::LittleEndian);
    win << quint16(0) << quint16(1) << quint16(sizes.size());
    quint32 offset = 6 + 16 * sizes.size();
    for (int n : sizes) {
        win << quint8(n) << quint8(n) << quint16(0) << quint16(1) << quint16(32)
            << quint32(images[n].size()) << offset;
        offset += images[n].size();
    }
    for (int n : sizes)
        ico += images[n];
    save("packaging/icon.ico", ico);

    // ICNS uses big-endian lengths. Retina entries include both 1x and 2x variants.
    QByteArray icns;
    QDataStream mac(&icns, QIODevice::WriteOnly);
    mac.writeRawData("icns", 4);
    mac << quint32(0);
    const auto entry = [&](const char *name, int size) {
        const auto &png = images[size];
        mac.writeRawData(name, 4);
        mac << quint32(8 + png.size());
        mac.writeRawData(png.data(), png.size());
    };
    entry("icp4", 16);  entry("ic11", 32);
    entry("icp5", 32);  entry("ic12", 64);
    entry("ic07", 128); entry("ic13", 256);
    entry("ic08", 256); entry("ic14", 512);
    entry("ic09", 512); entry("ic10", 1024);
    mac.device()->seek(4);
    mac << quint32(icns.size());
    save("packaging/icon.icns", icns);
}
