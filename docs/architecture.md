# Lumen architecture and team contract

Lumen is an original, KMPlayer-class media player for Omarchy: C++20, Qt 6.12 Quick (Material style), libmpv
render API (OpenGL). It is built the way Omarchy's own apps are built (read
`/home/ismail/.claude/skills/omarchy-make-app/SKILL.md` once — especially "Omarchy conventions", "Tests",
and "Qt Quick traps").

Read first: `docs/design.md` (visual language and tokens — follow it exactly), `docs/kmplayer-features.md`
(feature checklist with mpv mappings; P0/P1 are in scope).

## Golden rules for every agent

1. **Only edit the files you own** (table below). Several agents work in this checkout at the same time.
   If you need something from a file you don't own, use the existing API, or write it down under
   "Requests" at the end of your final reply. Never `git commit`, `git stash`, `git checkout`, or
   reformat other files. The lead (Opus) integrates and commits.
2. **Speed is the #1 feature.** Nothing slow on the GUI thread (no `waitForFinished`, no sync file scans
   of big folders, no sync mpv calls in hot paths). Window opens in <300 ms. Seeking answers instantly.
   No polling timers while idle; react to signals.
3. Every visible string through `qsTr("…")` (QML) / `tr("…")` (C++), with `%1` + `.arg()`, plurals as
   `qsTr("%Ln files", "", n)`. **Don't edit `src/i18n/*.json`** — the lead runs `scripts/i18n-sync.py`.
4. Colors/sizes/motion only from the `ui` tokens object (`src/Tokens.qml`): `ui.text`, `ui.textMuted`,
   `ui.icon`, `ui.fillRest`, `ui.fillHover`, `ui.border`, `ui.hairline`, `ui.glass`, `ui.surface`,
   `ui.surfaceRaised`, `ui.accent`, `ui.onAccent`, `ui.selection`, `ui.radius`, `ui.s1…ui.s8`,
   `ui.caption/small/body/title/display`, `ui.row/rowCompact/rowTall/barHeight`, `ui.enter/exit`,
   `ui.easeOut`, `ui.ink(a)`, `ui.mix(a,b,t)`, `ui.time(seconds)`, `ui.font` (desktop monospace).
   Every QML file that uses `Material.*` attached props must `import QtQuick.Controls.Material`.
5. Icons: `Glyph { name: "play"; size: 16; color: ui.icon }` draws `src/icons/<name>.svg` (Lucide).
   Available names: `ls src/icons`. Chrome buttons: `IconButton { icon: "play"; tip: qsTr("Play (Space)"); active: bool; onClicked: … }`.
   You may add Lucide icons with
   `curl -sfo src/icons/<name>.svg https://unpkg.com/lucide-static@1.93.0/icons/<name>.svg`.
6. New `.qml`, `.svg`, `.cpp/.h` files in `src/` and `tests/*_tests.cpp` are picked up by CMake
   automatically (generated qrc; one test binary per `tests/*_tests.cpp`). Don't edit `CMakeLists.txt`
   unless you're told you own it.
7. Before finishing: `/usr/lib/qt6/bin/qmllint --unqualified disable src/YourFile.qml` (fix real warnings;
   context properties like `player`, `ui`, `win` are fine), `bin/build` warning-free for your files,
   `bin/test` green for your tests. QML loaded with errors makes `lumen_tests` fail
   (`windowLoadsWithoutWarnings`). If another agent's file breaks the build meanwhile, wait a minute and
   retry rather than editing their file.
8. Look at your UI: `omarchy agent look app -- ./build/lumen` (prints a screenshot path; open it with the
   Read tool). Add `--keys "ctrl+k"` etc. to press Shortcuts first, `--theme catppuccin-latte` for light.
   Never run `./build/lumen` directly from the shell (it never exits).

## Context properties (set in `src/main.cpp`, owned by the lead)

| Name | Type | Owner |
|---|---|---|
| `theme` | `Theme` (Omarchy palette, `radius`, `light`) | scaffold |
| `translator` | `Translator` | scaffold |
| `monoFamily` | string | lead |
| `player` | `Player` (`src/player.h`) | lead |
| `playlist` | `Playlist` (QAbstractListModel) | library agent |
| `history` | `History` (recents, resume positions, bookmarks) | library agent |
| `settings` | `Settings` (persisted preferences) | library agent |
| `thumbnails` | `Thumbnailer` | media agent |
| `mediaInfo` | `MediaInfo` | media agent |
| `picker` | `FilePicker` (xdg portal) | media agent |
| `startFiles` | string list of URLs from the command line | lead |

Constructors are fixed (main.cpp and tests already call them): `Playlist()`, `History(const QString &directory = {})`,
`Settings(const QString &directory = {})`, `Thumbnailer()`, `MediaInfo()`, `FilePicker()` — each also takes
`QObject *parent = nullptr` last. An empty directory means the real XDG location
(`QStandardPaths::AppDataLocation` / `AppConfigLocation`); tests pass a temp dir.

### `player` (done — `src/player.h`)
Properties (all NOTIFY): `active` (engine created), `hasMedia`, `paused` (rw), `position`, `duration`,
`volume` (rw, 0–200), `muted` (rw), `speed` (rw), `title`, `path`, `tracks` (mpv `track-list`: list of maps with
`id,type("video"|"audio"|"sub"),title,lang,codec,selected,external,default,demux-w,demux-h,demux-channel-count,demux-samplerate`),
`chapters` (list of `{title,time}`), `chapter`, `abLoopA`/`abLoopB` (−1 = unset), `hasVideo`, `videoWidth`,
`videoHeight`, `buffering`, `cacheAhead` (seconds), `seeking`, `hwdec`, `error`, `props` (live map).
Methods: `open(location, start=-1)`, `stop()`, `togglePause()`, `seek(seconds, exact=true)`,
`seekRelative(seconds, exact=false)`, `frameStep(backwards=false)`, `setTrack("video"|"audio"|"sub"|"secondary-sub", id|"no")`,
`setChapter(i)`, `cycleAbLoop()`, `clearAbLoop()`, `screenshot(folder, withSubtitles=true)`,
`addSubtitle(url)`, `addAudio(url)`, `get(name)`, `set(name, value)` (async), `command([args…])` (async),
`observe(name)` → then bind to `player.props[name]` (e.g. `player.observe("brightness")` once in
`Component.onCompleted`, then `player.props["brightness"]`).
Signals: `fileLoaded()`, `endReached()`, `message(text)`, `aboutToUnload(path, position, duration)`.
Any mpv property/command works through `set`/`command`: `brightness contrast saturation gamma hue` (−100…100),
`video-aspect-override` ("16:9", "-1"), `video-zoom`, `video-pan-x/y`, `video-rotate`, `vf` ("hflip"),
`deinterlace`, `af` (e.g. `lavfi=[superequalizer=…]`/`equalizer`), `audio-delay`, `sub-delay`, `sub-scale`,
`sub-pos`, `sub-visibility`, `secondary-sid`, `sub-codepage`, `loop-file` ("inf"/"no"), `ontop` is NOT
used (window flag instead), `audio-pitch-correction`, `volume-max` is 200.

### Window API (`win`, `src/Main.qml`, owned by the lead) — call from any component
- `win.openFiles(urls, append)` — plays the first (via `playlist.addUrls` + `playlist.playIndex`).
- `win.toggleFullscreen()`, `win.fullscreen` (bool)
- `win.showOsd(iconName, text, value)` — value 0..1 draws a bar, omit or −1 for none.
- `win.panel` (string: `"" | "playlist" | "tracks" | "video" | "audio" | "subtitles" | "equalizer" | "info"`),
  `win.togglePanel(name)`, `win.openPanel(name)`.
- `win.openPalette(prefix)` — prefix `""` commands, `">"` files/recents, `"#"` chapters, `"@"` tracks, `":"` go to time.
- `win.showShortcuts()`
- `win.chromeVisible`, `win.chromeHolds` (++ while a menu/drag must keep chrome up, −− after),
  `win.poke()` (show chrome, restart idle timer), `win.compact` (narrow window).
- `actions.run(id)` — run any named action (see commands agent).
- `ui` — tokens.

## File ownership

| Agent | Files (create/own) |
|---|---|
| lead (Opus) | `src/main.cpp`, `src/Main.qml`, `src/player.*`, `src/mpvvideo.*`, `src/iconprovider.*`, `src/Tokens.qml`, `src/Glyph.qml`, `src/IconButton.qml`, `CMakeLists.txt`, `tests/lumen_tests.cpp`, `src/i18n/*`, `share/*`, `README.md` |
| **library** (Astra) | `src/playlist.{h,cpp}`, `src/history.{h,cpp}`, `src/settings.{h,cpp}`, `tests/library_tests.cpp` |
| **media** (Opus) | `src/thumbnailer.{h,cpp}`, `src/mediainfo.{h,cpp}`, `src/filepicker.h`, `src/portalfilepicker.{h,cpp}`, `tests/media_tests.cpp` |
| **chrome** (Opus) | `src/TopBar.qml`, `src/ControlBar.qml`, `src/SeekBar.qml`, `src/Osd.qml`, `src/IdleView.qml`, `src/VolumeSlider.qml`, `src/SeekPreview.qml`, any `src/Chrome*.qml` helpers |
| **panels** (Astra) | `src/SidePanel.qml`, `src/Panel*.qml` (PanelPlaylist, PanelTracks, PanelVideo, PanelAudio, PanelSubtitles, PanelEqualizer, PanelInfo, PanelRow, PanelSlider, …) |
| **commands** (Astra) | `src/Actions.qml`, `src/CommandPalette.qml`, `src/ShortcutsOverlay.qml`, `src/VideoMenu.qml`, `src/UrlDialog.qml`, `src/Cmd*.qml` helpers |

## Interfaces between agents (implement exactly these names)

### `playlist` (library)
QAbstractListModel, roles: `url` (string), `title` (string, file name or media title), `duration` (seconds, 0 unknown),
`current` (bool), `index` (int). Properties (NOTIFY): `count`, `currentIndex`, `repeat` (`"off"|"one"|"all"`), `shuffle` (bool),
`totalDuration`. Invokables: `int addUrls(QStringList urls, bool replace)` (expands folders to their media files
off the GUI thread or lazily, natural sort; returns index of first added), `playIndex(int)`, `next()`, `previous()`,
`remove(int)`, `move(int from, int to)`, `clear()`, `sortBy(QString key /*"name"|"date"|"random"*/)`,
`bool save(QString m3uPath)`, `bool load(QString m3uPath)`, `setDuration(int index, double)`.
Plays by calling `Player::open(url, resumePosition)` — give the Playlist a `setPlayer(Player*)` and
`setHistory(History*)`, which the lead calls in main.cpp. It advances on `Player::endReached` according to repeat/shuffle,
asks `History` for the resume position, and records `duration` on `fileLoaded`.

### `history` (library)
Properties: `recent` (QVariantList of `{url, title, position, duration, watched(bool), lastPlayed(ISO string)}`, newest first, max 50).
Invokables: `double resumePosition(QString url)` (0 if none, or if within 5 s of start or 95% watched),
`record(QString url, QString title, double position, double duration)` (saves atomically with QSaveFile, debounced),
`removeRecent(QString url)`, `clearRecent()`, `QVariantList bookmarks(QString url)` (`{time, title}`),
`addBookmark(QString url, double time, QString title)`, `removeBookmark(QString url, int index)`.
Hooked to `Player::aboutToUnload` and app quit (lead wires it; give `History::attach(Player*)` that does the wiring).

### `settings` (library)
Generic persisted key/value with typed defaults: invokables `QVariant value(QString key, QVariant fallback)`,
`setValue(QString key, QVariant value)`, signal `changed(QString key)`. Saves JSON atomically (debounced 500 ms)
to `<dir>/settings.json`. Keys used by others: `volume`, `muted`, `eq.bands` (list of 10 dB values),
`eq.preamp`, `eq.preset`, `seek.small` (5), `seek.large` (30), `screenshot.folder` (default `~/Pictures/Lumen`),
`sub.scale`, `sub.font`, `panel.last`, `remainingTime` (bool). Also `apply(Player*)` restoring volume/mute at start.

### `thumbnails` (media)
`Thumbnailer`: a second, separate headless mpv instance (or ffmpeg QProcess) that makes 160×90 seek-preview frames
for the current file without touching playback. Properties: `ready` (bool). Invokables: `setSource(QString url)`,
`request(double seconds)`; emits `thumbnailReady(double seconds, QString imageUrl)` (imageUrl served by an image provider
`image://thumb/<key>` registered by the lead via a static `Thumbnailer::provider()` returning a `QQuickImageProvider*`;
or via a `QImage` → data URL). Debounce requests to the latest; snap to a grid (e.g. every 2 s or duration/200) and
cache in memory (LRU ~300). Must never block the GUI thread, must skip audio-only and network streams gracefully.

### `mediaInfo` (media)
`MediaInfo`: invokable `load(QString url)` runs `ffprobe -v quiet -print_format json -show_format -show_streams`
asynchronously; properties `info` (QVariantMap: `container, duration, bitrate, size, video{codec,profile,width,height,fps,pixfmt,bitrate,hdr}`,
`audio{codec,channels,layout,samplerate,bitrate,language}`, `subtitles[]`, `tags{}`), `loading`. Also a
`Q_INVOKABLE QString formatBytes(qint64)`.

### `picker` (media)
Copy Omacut's portal file picker (`https://github.com/omacom/omacut` → `src/filepicker.h`, `src/portalfilepicker.{h,cpp}`,
keep attribution). Expose to QML as `FilePicker` with invokables `openFiles()` (multiple, media filters),
`openFolder()`, `openSubtitle()`, `saveFile(QString suggestedName)`; signal `picked(QString purpose, QStringList urls)`
where purpose is `"files"|"folder"|"subtitle"|"save"`. The lead connects `picked` in Main.qml. `FilePicker` in
`src/filepicker.h` must stay constructible as `FilePicker()` (make it a concrete class wrapping the portal, or make main
use `PortalFilePicker` — then put a `Requests` note for the lead).

### `actions` (commands) — `src/Actions.qml`
An `Item` holding the single action registry: a JS array `actions.list` of
`{ id, title, category, icon, keys /*display string, e.g. "Space"*/, run: function() }` and `run(id)`, plus the
`Shortcut` objects for every key binding (context: window; disabled while a text field has focus — use
`enabled: !win.activeFocusItem || !(win.activeFocusItem instanceof TextInput)` or similar). KMPlayer-style defaults from
`docs/kmplayer-features.md` (Space play/pause, Enter/F/double-click fullscreen, ←/→ 5 s, Ctrl+←/→ 30 s,
Shift+←/→ frame or 1 s, ↑/↓ volume, M mute, C/X/Z speed up/down/reset, [ ] or Ctrl+[ … A-B, D/F frame step,
PgUp/PgDn chapter, Ctrl+O open, Ctrl+U URL, Ctrl+L playlist panel, Ctrl+K palette, ? shortcuts, Ctrl+E/Ctrl+A screenshot,
1-9 seek to 10–90%, etc.). Action ids used by others: `volume-up`, `volume-down`, `mute`, `play-pause`, `seek-forward`,
`seek-back`, `next`, `previous`, `fullscreen`, `screenshot`, `ab-loop`, `speed-up`, `speed-down`, `speed-reset`,
`open-file`, `open-folder`, `open-url`, `open-subtitle`, `frame-step`, `frame-back`, `next-chapter`, `prev-chapter`,
`cycle-audio`, `cycle-sub`, `toggle-sub`, `always-on-top`, `panel-playlist`, `panel-video`, `panel-audio`,
`panel-subtitles`, `panel-equalizer`, `panel-info`, `palette`, `shortcuts`, `quit`, `stop`, `repeat`, `shuffle`,
`add-bookmark`, `copy-timestamp`. Each action that changes a value calls `win.showOsd(...)`.
