import QtQuick

// The music visualizer (audioscope.h supplies the sound). Each style is drawn
// in white on one canvas, then the look's colors are laid across what was
// drawn in a single pass (source-in), left to right:
//   pulse     thin mirrored lines, the bass in the middle
//   track     the whole song's loudness, the played part lit
//   dots      mirrored columns of dots
//   bars      a segmented equalizer standing on a floor
//   line      a fine line tracing the waveform
//   mountain  the spectrum as a filled ridge
Item {
    id: vis
    property string style: "pulse"
    readonly property var levels: audioScope.levels
    readonly property real progress: player.duration > 0 ? Math.min(1, player.position / player.duration) : 0

    // Only analyze while it can be seen.
    readonly property bool seen: visible && Window.visibility !== Window.Minimized && Window.visibility !== Window.Hidden
    Binding {
        target: audioScope
        property: "running"
        value: vis.seen
    }

    // The level at f (0 = lowest band, 1 = highest), between bands linearly.
    function level(f) {
        const n = levels.length
        if (!n)
            return 0
        const x = Math.max(0, Math.min(1, f)) * (n - 1)
        const i = Math.floor(x)
        const t = x - i
        return i + 1 < n ? levels[i] * (1 - t) + levels[i + 1] * t : levels[i]
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative

        onPaint: {
            const ctx = getContext("2d")
            const w = width, h = height
            ctx.reset()
            ctx.clearRect(0, 0, w, h)
            if (w <= 0 || h <= 0)
                return
            ctx.fillStyle = "white"
            ctx.strokeStyle = "white"
            const mid = h / 2
            const s = vis.style

            if (s === "track") {
                const source = audioScope.overview
                // One bar every 5 px, each the loudest stretch it covers.
                const n = Math.min(source.length, Math.floor(w / 5))
                if (n) {
                    const peaks = []
                    for (let i = 0; i < n; ++i) {
                        let p = 0
                        const from = Math.floor(i * source.length / n), to = Math.max(from + 1, Math.floor((i + 1) * source.length / n))
                        for (let j = from; j < to; ++j)
                            p = Math.max(p, source[j])
                        peaks.push(p)
                    }
                    const step = w / n
                    const bar = Math.max(1.5, step * 0.5)
                    const played = vis.progress * n
                    for (let i = 0; i < n; ++i) {
                        const half = Math.max(1, peaks[i] * h * 0.48)
                        ctx.globalAlpha = i < played ? 1 : 0.22
                        ctx.fillRect(i * step + (step - bar) / 2, mid - half, bar, half * 2)
                    }
                    ctx.globalAlpha = 1
                    // The playhead: a slim mark standing above the rest.
                    ctx.fillRect(Math.round(vis.progress * w) - 1, 0, 2, h)
                }
            } else if (s === "dots") {
                const d = 6, gap = 3, pitch = d + gap
                const cols = Math.floor(w / pitch)
                const rows = Math.max(1, Math.floor((h / pitch - 1) / 2))
                const x0 = (w - cols * pitch + gap) / 2
                ctx.beginPath()
                for (let c = 0; c < cols; ++c) {
                    const f = Math.abs(c - (cols - 1) / 2) / ((cols - 1) / 2)
                    const k = Math.round(vis.level(f) * rows)
                    const x = x0 + c * pitch
                    for (let r = -k; r <= k; ++r)
                        ctx.ellipse(x, mid + r * pitch - d / 2, d, d)
                }
                ctx.fill()
            } else if (s === "bars") {
                const segH = 5, segGap = 2, colW = 14, colGap = 5
                const cols = Math.floor((w + colGap) / (colW + colGap))
                const segs = Math.floor((h + segGap) / (segH + segGap))
                const x0 = (w - (cols * (colW + colGap) - colGap)) / 2
                ctx.beginPath()
                for (let c = 0; c < cols; ++c) {
                    const k = Math.max(1, Math.round(vis.level(c / Math.max(1, cols - 1)) * segs))
                    for (let r = 0; r < k; ++r)
                        ctx.rect(x0 + c * (colW + colGap), h - (r + 1) * (segH + segGap) + segGap, colW, segH)
                }
                ctx.fill()
            } else if (s === "line") {
                const wave = audioScope.wave
                const n = wave.length
                ctx.lineWidth = 2
                ctx.lineJoin = "round"
                ctx.beginPath()
                for (let i = 0; i < n; ++i) {
                    // Tapered at both ends, as the line runs out of the silence.
                    const edge = Math.sin(Math.PI * i / (n - 1))
                    const x = i / (n - 1) * w
                    const y = mid - wave[i] * edge * h * 0.45
                    if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                }
                ctx.stroke()
            } else if (s === "mountain") {
                const n = 64
                const pts = []
                for (let i = 0; i < n; ++i) {
                    const f = i / (n - 1)
                    const edge = Math.pow(Math.sin(Math.PI * f), 0.6)
                    pts.push([f * w, h - Math.max(2, vis.level(f) * edge * h * 0.95)])
                }
                ctx.beginPath()
                ctx.moveTo(0, h)
                ctx.lineTo(pts[0][0], pts[0][1])
                for (let i = 1; i < n - 1; ++i) {
                    const xc = (pts[i][0] + pts[i + 1][0]) / 2
                    const yc = (pts[i][1] + pts[i + 1][1]) / 2
                    ctx.quadraticCurveTo(pts[i][0], pts[i][1], xc, yc)
                }
                ctx.lineTo(pts[n - 1][0], pts[n - 1][1])
                ctx.lineTo(w, h)
                ctx.closePath()
                ctx.fill()
            } else {
                // pulse
                const bar = 3, gap = 4, pitch = bar + gap
                const n = Math.floor((w + gap) / pitch)
                const x0 = (w - (n * pitch - gap)) / 2
                ctx.beginPath()
                for (let i = 0; i < n; ++i) {
                    const f = Math.abs(i - (n - 1) / 2) / ((n - 1) / 2)
                    // Fades toward the ends, like a breath.
                    const edge = 0.35 + 0.65 * Math.cos(f * Math.PI / 2)
                    const half = Math.max(1.5, vis.level(f) * edge * h * 0.48)
                    ctx.roundedRect(x0 + i * pitch, mid - half, bar, half * 2, 1.5, 1.5)
                }
                ctx.fill()
            }

            // Color what was drawn with the look's gradient.
            const stops = player.waveColors
            const g = ctx.createLinearGradient(0, 0, w, 0)
            for (let i = 0; i < stops.length; ++i)
                g.addColorStop(stops.length > 1 ? i / (stops.length - 1) : 0, stops[i])
            ctx.globalCompositeOperation = "source-in"
            ctx.fillStyle = g
            ctx.fillRect(0, 0, w, h)
            ctx.globalCompositeOperation = "source-over"
        }
    }

    Connections {
        target: audioScope
        function onFrame() { canvas.requestPaint() }
        function onOverviewChanged() { canvas.requestPaint() }
    }
    onStyleChanged: canvas.requestPaint()
    Connections {
        target: player
        function onWavesChanged() { canvas.requestPaint() }
        // The track style moves with the playhead even while paused.
        function onPositionChanged() { if (vis.style === "track" && player.paused) canvas.requestPaint() }
    }

    // Track: click or drag along the song to jump there.
    MouseArea {
        anchors.fill: parent
        enabled: vis.style === "track" && player.duration > 0
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onPressed: m => player.seek(m.x / width * player.duration, true)
        onPositionChanged: m => { if (pressed) player.seek(Math.max(0, Math.min(1, m.x / width)) * player.duration, false) }
    }
}
