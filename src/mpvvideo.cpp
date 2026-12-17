#include "mpvvideo.h"

#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <mpv/client.h>
#include <mpv/render_gl.h>
#include <mpv/render.h>

namespace {

void *procAddress(void *, const char *name) {
    QOpenGLContext *context = QOpenGLContext::currentContext();
    return context ? reinterpret_cast<void *>(context->getProcAddress(name)) : nullptr;
}

// Qt can delete a QML item before its scene graph renderer. Queue updates
// through the longer-lived player so Qt drops them with the receiving item.
void requestUpdate(void *player) {
    emit static_cast<Player *>(player)->videoUpdateRequested();
}

void releaseContext(mpv_render_context *context) {
    if (context) {
        mpv_render_context_set_update_callback(context, nullptr, nullptr);
        mpv_render_context_free(context);
    }
}

// Lives on the scene graph's render thread; owns the mpv render context,
// which must be created and freed there, with the GL context current.
class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(const MpvVideo *item) : m_player(item->player()), m_window(item->window()) {}

    ~MpvRenderer() override { releaseContext(m_context); }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        if (!m_context && m_player && m_player->handle()) {
            mpv_opengl_init_params gl{procAddress, nullptr};
            // Qt suspends rendering for hidden windows. Advanced control would
            // require servicing every update even while the window is hidden.
            mpv_render_param params[] = {
                {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
                {MPV_RENDER_PARAM_INVALID, nullptr},
            };
            if (mpv_render_context_create(&m_context, m_player->handle(), params) >= 0) {
                mpv_render_context_set_update_callback(m_context, requestUpdate, m_player);
                m_player->renderContextReady();
            } else {
                m_context = nullptr;
            }
        }
        return QQuickFramebufferObject::Renderer::createFramebufferObject(size);
    }

    void render() override {
        if (!m_context)
            return;
        QOpenGLFramebufferObject *fbo = framebufferObject();
        mpv_opengl_fbo target{int(fbo->handle()), fbo->width(), fbo->height(), 0};
        // An FBO, unlike the default framebuffer, needs no flip.
        int flip = 0;
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &target},
            {MPV_RENDER_PARAM_FLIP_Y, &flip},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        // mpv issues its own GL calls; Qt must know so it restores its state.
        m_window->beginExternalCommands();
        mpv_render_context_render(m_context, params);
        m_window->endExternalCommands();
    }

private:
    Player *m_player;
    QQuickWindow *m_window;
    mpv_render_context *m_context = nullptr;
};

} // namespace

// No vertical mirror: with FLIP_Y off mpv draws GL-style (origin at the
// bottom left), which is what Qt samples the FBO's texture as. Mirroring it
// turned the picture upside down.
MpvVideo::MpvVideo(QQuickItem *parent) : QQuickFramebufferObject(parent) {}

void MpvVideo::setPlayer(Player *player) {
    if (m_player == player)
        return;
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (player)
        connect(player, &Player::videoUpdateRequested, this, &QQuickItem::update, Qt::QueuedConnection);
    emit playerChanged();
    update();
}

QQuickFramebufferObject::Renderer *MpvVideo::createRenderer() const {
    return new MpvRenderer(this);
}

#include <QPainter>

MpvSoftwareVideo::MpvSoftwareVideo(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setOpaquePainting(true);
    setFillColor(Qt::black);
}

MpvSoftwareVideo::~MpvSoftwareVideo() {
    releaseContext(m_context);
}

void MpvSoftwareVideo::setPlayer(Player *player) {
    if (m_player == player)
        return;
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    releaseContext(m_context);
    m_context = nullptr;
    m_player = player;
    if (player)
        connect(player, &Player::videoUpdateRequested, this, [this] { update(); }, Qt::QueuedConnection);
    emit playerChanged();
    attach();
}

void MpvSoftwareVideo::attach() {
    if (m_context || !m_player || !m_player->handle())
        return;
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_SW)},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (mpv_render_context_create(&m_context, m_player->handle(), params) < 0) {
        m_context = nullptr;
        return;
    }
    mpv_render_context_set_update_callback(m_context, requestUpdate, m_player);
    m_player->renderContextReady();
}

void MpvSoftwareVideo::paint(QPainter *painter) {
    if (!m_context)
        return;
    const qreal dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const QSize pixels(int(width() * dpr), int(height() * dpr));
    if (m_frame.size() != pixels)
        m_frame = QImage(pixels, QImage::Format_RGB32);
    QImage &frame = m_frame;
    if (frame.isNull())
        return;
    int size[2] = {frame.width(), frame.height()};
    size_t stride = size_t(frame.bytesPerLine());
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_SW_SIZE, size},
        {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char *>("bgr0")},
        {MPV_RENDER_PARAM_SW_STRIDE, &stride},
        {MPV_RENDER_PARAM_SW_POINTER, frame.bits()},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (mpv_render_context_render(m_context, params) >= 0) {
        frame.setDevicePixelRatio(dpr);
        painter->drawImage(QRectF(0, 0, width(), height()), frame);
    }
}
