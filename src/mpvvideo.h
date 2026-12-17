#pragma once

#include <QPointer>
#include <QQuickFramebufferObject>

#include "player.h"

// Draws the Player's video into the scene through mpv's OpenGL render API.
// It is created only once there is something to show (Main.qml keeps it in a
// Loader), and frames arrive when mpv says one is ready, not on a timer.
class MpvVideo : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(Player *engine READ player WRITE setPlayer NOTIFY playerChanged)

public:
    explicit MpvVideo(QQuickItem *parent = nullptr);

    Player *player() const { return m_player; }
    void setPlayer(Player *player);

    Renderer *createRenderer() const override;

signals:
    void playerChanged();

private:
    QPointer<Player> m_player;
};

#include <QImage>
#include <QQuickPaintedItem>

struct mpv_render_context;

// The same video through mpv's software renderer, for a scene graph without
// OpenGL (the software backend, offscreen screenshots, broken GPU drivers).
// Slower than MpvVideo, so Main.qml uses it only when GL is unavailable.
class MpvSoftwareVideo : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Player *engine READ player WRITE setPlayer NOTIFY playerChanged)

public:
    explicit MpvSoftwareVideo(QQuickItem *parent = nullptr);
    ~MpvSoftwareVideo() override;

    Player *player() const { return m_player; }
    void setPlayer(Player *player);
    void paint(QPainter *painter) override;

signals:
    void playerChanged();

private:
    void attach();

    QPointer<Player> m_player;
    QImage m_frame;
    mpv_render_context *m_context = nullptr;
};
