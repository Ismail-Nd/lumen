<img src="docs/logo.png" width="96" alt="Lumen logo">

# Lumen

A fast, keyboard-first media player for Omarchy. It has the feature set of the classic Windows power players (playlist, A‑B repeat, frame stepping, equalizer, subtitle and audio sync, video adjustments, bookmarks, resume) in a thin, quiet interface that follows your Omarchy theme and language live.

![Playing, with the playlist panel](docs/screenshots/playing.png)

| Start screen | Command palette |
|---|---|
| ![Idle](docs/screenshots/idle.png) | ![Palette](docs/screenshots/palette.png) |

## Why it's fast

- The window opens without starting the video engine. libmpv starts with the first file.
- Video is drawn by libmpv straight into the window through OpenGL, with hardware decoding (`hwdec=auto-safe`).
- Dragging the seek bar jumps keyframe to keyframe, which shows a frame at once, and lands on the exact frame when you let go. A large back buffer makes seeking backwards inside what was just played instant.
- Seek-bar previews come from a second, low-priority mpv instance: ~30 ms for a new frame, instant from the cache, and prefetched in the background.
- Nothing slow runs on the interface thread: media info, folder scans and file dialogs all run in the background.

## Features

- **Playback:** play/pause, stop, previous/next, speed 0.1×–16× (C/X/Z), frame step forward and back, A‑B repeat, repeat one/all, shuffle, resume where you left off, go to a time or percentage.
- **Playlist:** drag-and-drop files and folders (natural sort), add, remove, drag to reorder, sort, search, M3U save/load, total duration.
- **Video:** aspect ratio, crop, zoom and pan, rotate, flip, brightness/contrast/saturation/gamma/hue, deinterlace, sharpen and denoise, hardware decoding toggle, screenshots (Ctrl+E).
- **Audio:** track selection, delay, boost up to 200%, normalization, downmix, pitch correction, a 10-band equalizer with presets and preamp.
- **Music:** audio files play with their cover art over a visualizer drawn from the song itself, in the theme's colors: pulse lines, the whole track (click to jump), dots, equalizer bars, a fine line or a mountain ridge (Ctrl+K → "Visualizer"). Mini mode (Ctrl+M) and a sleep timer (Ctrl+Shift+T) suit long listening.
- **Subtitles:** track and secondary track, load external, delay, size, position, encoding, style, ASS override.
- **Online subtitles:** Alt+D finds and loads subtitles from OpenSubtitles. It matches the exact file first, then the title, year or episode taken from the file name. The subtitle is saved beside the video, with ads removed. Subtitles → Find online lets you search and pick a language, and it can download automatically when a video has none.
- **Subtitle alignment:** Alt+A matches the subtitle on screen to the speech in the video. It fixes a late or early subtitle and the drift from a frame-rate mismatch by rewriting the file, and keeps the original in `~/.cache/lumen/subtitles/original/`. Subtitles found by title are aligned automatically.
- **Library:** recent files with progress, bookmarks per file, chapters, media info (codec, HDR, bitrate, channels, live dropped frames).
- **Streams:** open a URL (Ctrl+U); YouTube and other sites play through yt-dlp.
- **Interface:** a Zed-style command palette (Ctrl+K: `>` files, `#` chapters, `@` tracks, `:` time), a searchable shortcut sheet (`?`), a right-click menu, a floating control bar that hides itself, on-screen messages, fullscreen, always on top, window size presets.

## Shortcuts

Press `?` in the app for the full, searchable list. The most used:

| Key | Action |
|---|---|
| Space | Play / pause |
| ← / → | Seek 5 s |
| Ctrl+← / Ctrl+→ | Seek 30 s |
| Shift+← / Shift+→ | Seek 1 s, exact |
| 0–9 | Jump to 0–90% |
| ↑ / ↓, wheel | Volume |
| M, middle click | Mute |
| Enter, F11, double-click | Fullscreen |
| F / D | Next / previous frame |
| C / X / Z | Faster / slower / normal speed |
| F5 / F6 / F8 | Loop start / loop end / cycle A‑B repeat |
| PgUp / PgDn | Previous / next chapter |
| Ctrl+PgUp / Ctrl+PgDn | Previous / next file |
| A / S | Cycle audio / subtitle track |
| [ / ] | Subtitles earlier / later |
| Alt+D | Download subtitles |
| Alt+A | Align subtitles to speech |
| Ctrl+E | Screenshot |
| Ctrl+B | Add bookmark |
| Ctrl+O / Ctrl+F / Ctrl+U | Open files / folder / URL |
| Ctrl+L | Playlist panel |
| Ctrl+Shift+E | Equalizer |
| Ctrl+I | Media info |
| Ctrl+K | Command palette |
| ? | All shortcuts |
| Q | Quit |

## Install

On Arch Linux and Omarchy, one line installs the latest release as a regular pacman package:

```sh
curl -fsSL https://raw.githubusercontent.com/Ismail-Nd/lumen/master/install.sh | bash
```

Or download `lumen-player-*.pkg.tar.zst` from the [latest release](https://github.com/Ismail-Nd/lumen/releases/latest) and run `sudo pacman -U` on it. Lumen then appears in the app launcher, and `lumen` runs it. Remove it with `sudo pacman -R lumen-player`.

An AUR package (`lumen-player`, as `lumen` is taken there) is ready in `packaging/aur` and will be published once AUR registration reopens; then `yay -S lumen-player` works too.

### Updates

Every new version is a [GitHub release](https://github.com/Ismail-Nd/lumen/releases) with the package attached. Lumen tells you itself: once per launch it asks GitHub for the latest release, and a newer one shows as an **Update** button on the start screen. Click it and Lumen opens a terminal that installs the new version (pacman asks for your password). Running the install line above again does the same. The check sends nothing about you; turn it off from Ctrl+K → "Automatic update checks on/off", or check by hand with Ctrl+K → "Check for updates".

## Build


Needs `cmake`, a C++20 compiler, Qt 6 (base, declarative, svg, wayland), `mpv` (libmpv) and `ffmpeg` (for ffprobe); all part of Omarchy.

```sh
bin/build        # into build/
bin/test         # builds, then runs the tests offscreen
cmake --install build --prefix ~/.local   # adds Lumen to the app launcher
```

`LUMEN_DEBUG=1 lumen file.mkv` prints mpv's own log, and `LUMEN_STARTUP=1 lumen` how long the window took to appear.

### Releasing

1. Set the new version in `CMakeLists.txt` (`project(lumen VERSION x.y.z ...)`) and commit.
2. `git tag vx.y.z && git push --tags`.

The Release workflow then creates the GitHub release with notes from the commits, builds the Arch package from `packaging/aur/PKGBUILD` (running the tests) and attaches it, which is what `install.sh` and the Update button install. With the AUR account's SSH private key as the repository secret `AUR_SSH_PRIVATE_KEY`, it also pushes the recipe to the AUR; without it that step is skipped.

## Design

Lumen's default look is **Eclipse**. The window is near-black glass, and Hyprland blurs the desktop behind it. Text is a cool moonlit white, and the accent is the ember from the logo's lower rim. The seek bar is drawn in the logo's prism: it starts blue at the beginning of a file, passes through lavender and pink, and ends in ember, so playback uncovers it as it goes. A light variant follows the desktop's light or dark setting. The older **Lumen** look (graphite glass with a lamplight gold) and **Omarchy** (follows the desktop theme) are still available. Text is set in IBM Plex Sans with Lilex for monospace, the faces Monodrive ships on Linux, both bundled. Switch looks from the palette (Ctrl+K → "Theme"):

| Command | Key |
|---|---|
| Theme: Eclipse / Theme: Lumen / Theme: follow Omarchy | — |
| Theme: cycle dark, light, auto | Ctrl+Shift+D |
| Glass window on/off | Ctrl+Shift+G |

The rest follows [docs/design.md](docs/design.md): one ink color at fixed alphas, hairline borders, dense rows, and the accent only for focus and progress, after Monodrive's visual language. Icons are [Lucide](https://lucide.dev) (ISC, see `src/icons/LICENSE-lucide.txt`); fonts are IBM Plex Sans and Lilex (SIL OFL, see `src/fonts/`). The logo, a play mark eclipsing a prism-lit ring, is in `share/logo/lumen-logo.svg`, with PNG sizes from 16 to 512 px in `share/icons/`.

## License

MIT, see [LICENSE](LICENSE).
