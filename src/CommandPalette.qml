import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

CmdSheet {
    id: menu
    y: Math.round(win.height * 0.18)
    // Fit whole rows even at the minimum window height.
    readonly property int fixedHeight: ui.barHeight + ui.s8 + 4 + 2 * ui.s3 - ui.s1
    readonly property int capacity: Math.floor((win.height - y - ui.s4 - fixedHeight) / (rowSize + ui.s1))
    height: fixedHeight + Math.max(1, Math.min(9, capacity, results.length)) * (rowSize + ui.s1)
    readonly property string mode: /^[>#@:]/.test(query.text) ? query.text[0] : ""
    readonly property string term: query.text.slice(mode.length).trim().toLowerCase()
    readonly property int rowSize: mode === ">" ? ui.rowTall : ui.row
    readonly property var sourceRows: !visible ? [] : mode === ">" ? fileRows()
                                      : mode === "#" ? chapterRows() : mode === "@" ? trackRows()
                                      : mode === ":" ? timeRows() : actions.list
    readonly property var results: filtered(sourceRows, mode === ":" ? "" : term)
    readonly property string emptyMessage: {
        if (mode === ":") {
            if (!player.hasMedia) return qsTr("Open media to seek")
            return term ? qsTr("Enter a time within this file") : qsTr("Enter a time or percentage, e.g. 1:23:45, 90 or 50%")
        }
        if (term) return qsTr("No matches")
        if (mode === "#") return qsTr("No chapters")
        if (mode === ">") return qsTr("No recent files or playlist entries")
        return qsTr("No audio or subtitle tracks")
    }

    function openWith(prefix) {
        query.text = prefix || ""
        query.cursorPosition = query.length
        open()
        query.forceActiveFocus()
        resetSelection()
    }
    function resetSelection() {
        rows.currentIndex = results.length ? 0 : -1
        rows.positionViewAtBeginning()
    }
    function execute(index) {
        const item = results[index]
        if (!item) return
        close()
        item.entry.run()
    }
    function fileRows() {
        const items = []
        const queued = new Set()
        // Read the model only on entry to file search, not on every keystroke.
        // The roles follow Playlist::UrlRole and Playlist::TitleRole.
        for (let i = 0; i < playlist.count; ++i) {
            const index = playlist.index(i, 0)
            const path = playlist.data(index, Qt.UserRole + 1)
            const title = playlist.data(index, Qt.UserRole + 2)
            queued.add(path.replace(/^file:\/\//, ""))
            items.push({title: title || path, path, category: qsTr("Playlist"), icon: "list-video",
                        run: () => { if (typeof playlist.playIndex === "function") playlist.playIndex(i) }})
        }
        for (const file of history.recent || []) {
            if (queued.has(file.url.replace(/^file:\/\//, ""))) continue
            items.push({title: file.title || file.url, path: file.url, category: qsTr("Recent"), icon: "history",
                        run: () => win.openFiles([file.url], false)})
        }
        return items
    }
    function chapterRows() {
        return player.chapters.map((chapter, i) => ({
            title: chapter.title || qsTr("Chapter %1").arg(i + 1), category: ui.time(chapter.time),
            icon: player.chapter === i ? "check" : "bookmark", run: () => actions.jumpChapter(i)
        }))
    }
    function trackRows() {
        return player.tracks.filter(t => t.type === "audio" || t.type === "sub").map(t => ({
            title: actions.trackName(t), category: t.type === "sub" ? qsTr("Subtitles") : qsTr("Audio"),
            icon: t.selected ? "check" : t.type === "sub" ? "captions" : "audio-lines",
            run: () => actions.selectTrack(t.type, t)
        }))
    }
    function timeRows() {
        if (!player.hasMedia) return []
        let time = 0
        if (/^\d+(\.\d+)?%$/.test(term) && player.duration > 0) {
            time = Number(term.slice(0, -1)) * player.duration / 100
        } else if (/^\d+(:[0-5]?\d){0,2}(\.\d+)?$/.test(term)) {
            for (const part of term.split(":"))
                time = time * 60 + Number(part)
        } else {
            return []
        }
        if (!isFinite(time) || (player.duration > 0 && time > player.duration)) return []
        return [{title: qsTr("Go to %1").arg(ui.time(time)), category: qsTr("Seek"), icon: "clock",
                 run: () => actions.seekTo(time)}]
    }

    // Prefer complete phrases, then adjacent letters and starts of words.
    // Keep offsets so a delegate can highlight without re-running the search.
    function filtered(entries, needle) {
        const matches = []
        for (const entry of entries) {
            const offsets = []
            let score = 0
            if (needle) {
                const title = entry.title.toLowerCase()
                const contiguous = title.indexOf(needle)
                let cursor = Math.max(0, contiguous)
                for (let i = 0; i < needle.length; ++i) {
                    const pos = title.indexOf(needle[i], cursor)
                    if (pos < 0) break
                    if (!pos || /[\s._/-]/.test(title[pos - 1])) score += 8
                    score -= pos - cursor
                    offsets.push(pos)
                    cursor = pos + 1
                }
                if (offsets.length !== needle.length) {
                    if (![entry.keys, entry.category, entry.path].some(s => s && s.toLowerCase().includes(needle)))
                        continue
                    offsets.length = 0
                    score = -1000
                } else if (contiguous >= 0) {
                    score += 100 + (contiguous === 0 ? 50 : 0) - contiguous
                }
            }
            matches.push({entry, offsets, score})
        }
        return needle ? matches.sort((a, b) => b.score - a.score) : matches
    }
    function highlight(text, offsets) {
        // File and track names can contain markup. Only our own tags may render.
        let output = "", cursor = 0
        function escape(s) {
            return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
        }
        for (const pos of offsets) {
            output += escape(text.slice(cursor, pos)) + "<b>" + escape(text[pos]) + "</b>"
            cursor = pos + 1
        }
        return output + escape(text.slice(cursor))
    }

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 0

        RowLayout {
            Layout.preferredHeight: ui.barHeight
            Layout.maximumHeight: ui.barHeight
            Layout.leftMargin: ui.s6
            Layout.rightMargin: ui.s6
            spacing: ui.s4
            CmdGlyph { name: "search" }
            CmdField {
                id: query
                Layout.fillWidth: true
                Layout.fillHeight: true
                hint: qsTr("Type a command or search…")
                onAccepted: menu.execute(rows.currentIndex)
                onTextChanged: menu.resetSelection()
                Keys.onUpPressed: rows.decrementCurrentIndex()
                Keys.onDownPressed: rows.incrementCurrentIndex()
                Keys.onEscapePressed: menu.close()
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: ui.hairline }
        ListView {
            id: rows
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: ui.s3
            clip: true
            spacing: ui.s1
            model: menu.results
            keyNavigationWraps: true
            highlightMoveDuration: 0
            highlightResizeDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}
            Text {
                anchors.centerIn: parent
                visible: !rows.count
                color: ui.textMuted
                font.family: ui.font
                font.pixelSize: ui.small
                text: menu.emptyMessage
            }
            delegate: Rectangle {
                id: row
                required property int index
                required property var modelData
                readonly property var entry: modelData.entry
                width: rows.width
                height: menu.rowSize
                color: ListView.isCurrentItem ? ui.selection : hover.hovered ? ui.fillRest : "transparent"
                border.color: ListView.isCurrentItem ? ui.accent : "transparent"
                radius: ui.radius
                HoverHandler { id: hover }
                TapHandler { onTapped: menu.execute(row.index) }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: ui.s4
                    anchors.rightMargin: ui.s4
                    spacing: ui.s4
                    CmdGlyph { name: row.entry.icon; ink: row.ListView.isCurrentItem ? ui.text : ui.icon }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            textFormat: Text.StyledText
                            text: menu.highlight(row.entry.title, row.modelData.offsets)
                            font.family: ui.font
                            font.pixelSize: ui.body
                            elide: Text.ElideRight
                            color: ui.text
                        }
                        Text {
                            visible: !!row.entry.path
                            Layout.fillWidth: true
                            font.family: ui.font
                            font.pixelSize: ui.caption
                            color: ui.textMuted
                            elide: Text.ElideMiddle
                            textFormat: Text.PlainText
                            text: row.entry.path || ""
                        }
                    }
                    Text {
                        Layout.maximumWidth: rows.width / 3
                        text: row.entry.category
                        elide: Text.ElideRight
                        font.family: ui.font
                        font.pixelSize: ui.caption
                        color: ui.textMuted
                    }
                    CmdKey { visible: !!row.entry.keys; label: row.entry.labels?.[0] || "" }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: ui.hairline }
        RowLayout {
            Layout.preferredHeight: ui.s8
            Layout.leftMargin: ui.s6
            Layout.rightMargin: ui.s6
            spacing: ui.s2
            component Hint: Text {
                Layout.rightMargin: ui.s4
                font.family: ui.font
                font.pixelSize: ui.caption
                color: ui.textMuted
            }
            CmdKey { label: "↑↓" }
            Hint { text: qsTr("Move") }
            CmdKey { label: "↵" }
            Hint { text: qsTr("Run") }
            CmdKey { label: "Esc" }
            Hint { text: qsTr("Close") }
            Item { Layout.fillWidth: true }
            Hint {
                Layout.rightMargin: 0
                text: menu.mode === ">" ? qsTr("Files") : menu.mode === "#" ? qsTr("Chapters")
                      : menu.mode === "@" ? qsTr("Tracks") : menu.mode === ":" ? qsTr("Go to time") : ""
            }
        }
    }
}
