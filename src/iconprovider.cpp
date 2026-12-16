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
    QByteArray svg = file.readAll();
    svg.replace("currentColor", color.toUtf8());
    svg.replace("stroke-width=\"2\"", "stroke-width=\"" + stroke.toUtf8() + "\"");
    if (!fill.isEmpty())
        svg.replace("fill=\"none\"", "fill=\"" + fill.toUtf8() + "\"");

    QImage image(out, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QSvgRenderer renderer(svg);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    return image;
}
