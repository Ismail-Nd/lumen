#pragma once

#include <QQuickImageProvider>

// Serves the Lucide icons compiled into the binary as `image://icon/<name>`
// or `image://icon/<name>?color=%23rrggbb&stroke=1.5`, painted in the given
// color and stroke at exactly the requested size, so they stay crisp at any
// scale and follow the theme without a tinting shader.
class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
