#pragma once

#include <QPointer>
#include <QQuickFramebufferObject>

#include "player.h"

// Draws the Player's video into the scene through mpv's OpenGL render API.
// It is created only once there is something to show (Main.qml keeps it in a
// Loader), and frames arrive when mpv says one is ready, not on a timer.
class MpvVideo : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(Player *player READ player WRITE setPlayer NOTIFY playerChanged)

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
