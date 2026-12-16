#include "mpvvideo.h"

#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <mpv/client.h>
#include <mpv/render_gl.h>

namespace {

void *procAddress(void *, const char *name) {
    QOpenGLContext *context = QOpenGLContext::currentContext();
    return context ? reinterpret_cast<void *>(context->getProcAddress(name)) : nullptr;
}

// Lives on the scene graph's render thread; owns the mpv render context,
// which must be created and freed there, with the GL context current.
class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(MpvVideo *item) : m_item(item) {}

    ~MpvRenderer() override {
        if (m_context)
            mpv_render_context_free(m_context);
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        if (!m_context && m_item->player() && m_item->player()->handle()) {
            mpv_opengl_init_params gl{procAddress, nullptr};
            int advanced = 1;
            mpv_render_param params[] = {
                {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
                {MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced},
                {MPV_RENDER_PARAM_INVALID, nullptr},
            };
            if (mpv_render_context_create(&m_context, m_item->player()->handle(), params) >= 0) {
                // Called from mpv's threads whenever a new frame is ready;
                // update() is queued to the GUI thread.
                mpv_render_context_set_update_callback(
                    m_context,
                    [](void *item) {
                        QMetaObject::invokeMethod(static_cast<MpvVideo *>(item), "update", Qt::QueuedConnection);
                    },
                    m_item);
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
        // The FBO is flipped relative to what mpv draws by default.
        int flip = 0;
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &target},
            {MPV_RENDER_PARAM_FLIP_Y, &flip},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        // mpv issues its own GL calls; Qt must know so it restores its state.
        m_item->window()->beginExternalCommands();
        mpv_render_context_render(m_context, params);
        m_item->window()->endExternalCommands();
    }

private:
    MpvVideo *m_item;
    mpv_render_context *m_context = nullptr;
};

} // namespace

MpvVideo::MpvVideo(QQuickItem *parent) : QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
}

void MpvVideo::setPlayer(Player *player) {
    if (m_player == player)
        return;
    m_player = player;
    emit playerChanged();
    update();
}

QQuickFramebufferObject::Renderer *MpvVideo::createRenderer() const {
    return new MpvRenderer(const_cast<MpvVideo *>(this));
}
