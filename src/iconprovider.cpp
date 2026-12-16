#include "iconprovider.h"

#include <QFile>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrlQuery>

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const int q = id.indexOf('?');
    const QString name = q < 0 ? id : id.left(q);
    const QUrlQuery query(q < 0 ? QString() : id.mid(q + 1));
    const QString color = query.hasQueryItem("color") ? query.queryItemValue("color", QUrl::FullyDecoded) : "#ffffff";
    const QString stroke = query.hasQueryItem("stroke") ? query.queryItemValue("stroke") : "1.5";
    const QString fill = query.hasQueryItem("fill") ? query.queryItemValue("fill", QUrl::FullyDecoded) : QString();

    const QSize out = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize : QSize(24, 24);
    if (size)
        *size = out;

    QFile file(":/icons/" + name + ".svg");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // QML writes translucent colors as #AARRGGBB, which SVG reads as
    // nothing; draw opaque and apply the alpha to the finished image.
    const QColor ink(color);
    const qreal opacity = ink.isValid() ? ink.alphaF() : 1.0;
    QByteArray svg = file.readAll();
    svg.replace("currentColor", (ink.isValid() ? ink.name(QColor::HexRgb) : color).toUtf8());
    svg.replace("stroke-width=\"2\"", "stroke-width=\"" + stroke.toUtf8() + "\"");
    if (!fill.isEmpty()) {
        const QColor fillColor(fill);
        svg.replace("fill=\"none\"", "fill=\"" + (fillColor.isValid() ? fillColor.name(QColor::HexRgb) : fill).toUtf8() + "\"");
    }

    QImage image(out, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QSvgRenderer renderer(svg);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setOpacity(opacity);
    renderer.render(&painter);
    return image;
}
