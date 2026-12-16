# KMPlayer for Windows — feature checklist for Lumen

This is a design reference for an original Linux player built with Qt Quick and libmpv. It covers the Pandora TV Windows player across the classic 3.x/4.x line and 64X. Features and bindings vary by build. The KDE application with a similar name and the mobile apps are outside scope.

**P0** must ship for core playback · **P1** should follow for everyday use · **P2** optional · **SKIP** excluded. Priorities are recommendations, independent of implementation status. Each row counts once.

**Evidence** uses the source IDs below. **Design** marks a requested capability or Linux adaptation for which I found no clear Windows confirmation. A source plus Design means the general feature is documented and the specific behavior is proposed. **Scope** marks an exclusion. Mappings are Lumen implementation suggestions [MPV, FF], with option and command names checked against local mpv 0.42.0 where available. Qt owns the embedded window, input, persistence and dialogs. Filter names under `lavfi` require a compatible FFmpeg build. Examples use mpv command notation, with placeholders such as `N` for a value.

## Playback

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Open a local video or audio file, replacing the queue | P0 | Qt file dialog → `loadfile PATH replace` | PC, SP |
| Play or pause | P0 | Read/write `pause` or `cycle pause` | GT, X |
| Stop and return to an idle player | P0 | Save position if enabled, then `stop` with `idle=yes` | DK |
| Display elapsed, remaining and total time | P0 | `time-pos`, `time-remaining`, `duration` | Design |
| Scrub the timeline with an accurate final seek | P0 | `seek N absolute+keyframes` during drag, `seek N absolute+exact` on release if `seekable` | VH, Design |
| Jump backward or forward by 5 s, 30 s, 1 min or 10 min | P0 | `seek ±N relative` with configurable intervals | GT, DK |
| Jump to a typed timestamp | P1 | Parse in Qt → `seek N absolute+exact` | Design |
| Change speed, select a preset or reset to 1× | P0 | Set `speed` to a positive multiplier | 64, X |
| Step one frame forward while inspecting a scene | P1 | `frame-step` | AK |
| Step one frame backward on seekable video | P1 | `frame-back-step` can require decoding from an earlier keyframe | VH |
| Mark loop start A and end B, then clear both | P1 | `ab-loop` cycles states or set `ab-loop-a`, `ab-loop-b` in seconds and clear with `no` | AB, SP |
| Show A/B markers and toggle repetition without losing the selection | P1 | Qt retains bounds while mpv loop points are cleared | AB, Design |
| Repeat current file or turn repeat off | P0 | `loop-file=inf` or `no`, coordinate with playlist repeat | SP, Design |
| Repeat a clip or file a fixed number of times | P1 | `ab-loop-count` or `loop-file`, account for initial play in UI | Design |
| Resume unfinished media or restart from zero | P1 | Store `time-pos` by media identity in Qt, seek after file load, clear on natural completion | SP |
| Stop after current item instead of advancing | P1 | Qt queue policy with `keep-open=always` and `eof-reached` | Design |
| Try incomplete or damaged AVI files | P2 | Normal `loadfile`, handle demux errors and partial seeking without promising repair | 64 |
| Play a timed slideshow of still images | P2 | Queue images with `image-display-duration` | SP |
| Play numbered multi-part videos as one timeline | P2 | Qt groups matching parts and constructs an mpv `edl://` timeline with escaped paths | AT |

## Video

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Select embedded video stream or disable video | P0 | `track-list`, `vid` or `vid=no` | Design |
| Preserve original aspect or override with 4∶3, 16∶9 or custom ratio | P0 | `video-aspect-override`, reset to `-1` | SP |
| Fit, fill by cropping, or stretch to viewport | P1 | `keepaspect=yes` with `panscan` 0 or 1, stretch with `keepaspect=no` | GT |
| Crop borders manually or by preset | P1 | `video-crop=WxH+X+Y`, clear with an empty value | Design |
| Detect black bars automatically | P2 | Analyze frames using FFmpeg `cropdetect`, stabilize results before applying `video-crop` | Design |
| Zoom in or out around the center | P1 | `video-zoom` uses log₂ scale, 0 resets | AK |
| Pan the enlarged picture and recenter | P1 | `video-pan-x`, `video-pan-y` reset to 0 | AK |
| Rotate by quarter turns | P1 | `video-rotate` 0, 90, 180 or 270 | 64, SP |
| Mirror horizontally or flip vertically | P1 | `vf` with labeled `lavfi=[hflip]` or `lavfi=[vflip]` | SP |
| Adjust brightness | P1 | `brightness` | SP |
| Adjust contrast | P1 | `contrast` | SP |
| Adjust saturation | P1 | `saturation` | SP |
| Adjust hue | P1 | `hue` | SP |
| Adjust gamma | P1 | `gamma` | Design |
| Reset picture adjustments | P1 | Set the five color controls to 0 and remove only Lumen’s own effect labels | AK, Design |
| Deinterlace interlaced video | P1 | `deinterlace`, optionally inspect `video-frame-info/interlaced` | SP |
| Sharpen fine detail | P2 | `vf=lavfi=[unsharp]` | SP |
| Reduce noise | P2 | `vf=lavfi=[hqdn3d]` | 64 |
| Choose scaling quality | P2 | `scale`, `cscale`, `dscale` where supported by the renderer | SP, Design |
| Convert side-by-side or over/under 3D to one eye or anaglyph | P2 | `vf=lavfi=[stereo3d=sbsl:ml]` for left eye from full-width SBS, match actual packing | PC, SP |
| Look around a 360° video by dragging | P2 | Qt yaw/pitch → FFmpeg `v360` equirectangular-to-flat transform or GPU projection shader | PC, FH |
| Tone-map HDR sources for SDR displays | P1 | Check transfer in `video-params/gamma`, use renderer `tone-mapping` and `target-peak` where supported | Design |
| Output native HDR on compatible displays | P2 | Validate Qt render target, compositor and display signaling end to end, `target-colorspace-hint` alone cannot configure a Qt surface | Design |
| Apply blur, levels or custom shaders | P2 | FFmpeg `gblur`, `colorlevels` or trusted `glsl-shaders` with renderer support | AT |

### Screenshots and recording

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Save a still with or without subtitles | P0 | `screenshot subtitles` or `screenshot video` | SP, SS, Design |
| Choose capture directory, file pattern and image format | P1 | `screenshot-directory`, `screenshot-template`, `screenshot-format` or `screenshot-to-file` | SS, SP |
| Capture the displayed picture with viewport scaling | P1 | `screenshot window` for mpv output, Qt grab for app overlays | CAP |
| Copy frame to clipboard | P1 | `screenshot-raw` → QImage respecting stride and format → QClipboard | X |
| Capture consecutive frames | P2 | `screenshot each-frame` toggles, enforce an output limit in Qt | Design |
| Export a thumbnail contact sheet | P2 | Sample timestamps in a separate decoder and tile in Qt or FFmpeg | X, Design |
| Record incoming compressed media without effects | P2 | `stream-record` to a compatible container, avoid seeking while recording | PC, Design |
| Export a video segment with chosen format | P2 | Qt passes selected times to FFmpeg for accurate transcoding, `ab-loop-dump-cache` only for cached packet ranges | SP, Design |
| Export audio only | P2 | FFmpeg audio stream selection with `-vn` and chosen encoder | SP |
| Create an animated GIF from a short selection | P2 | FFmpeg trim, `fps`, `scale`, `palettegen` and `paletteuse` | 64, X |

## Audio

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Choose or cycle audio tracks | P0 | `track-list`, `aid`, `cycle audio` | VH, SP |
| Prefer a language automatically | P1 | `alang` before loading | SP |
| Attach or remove external audio | P1 | `audio-add PATH select`, `audio-remove ID` | Design |
| Adjust volume and toggle mute | P0 | `volume`, `mute` | SP, DK |
| Boost volume above 100% with a visible clipping warning | P1 | Set `volume-max` above 100, cap `volume` at that limit | AT |
| Advance, delay or reset audio sync | P1 | `audio-delay` in seconds, positive plays later | AS |
| Keep voices at natural pitch when changing speed | P0 | `audio-pitch-correction=yes` | Design |
| Transpose pitch independently | P2 | `pitch` multiplier on supported builds | Design |
| Normalize by track or album tags | P1 | `replaygain=track` or `album`, `replaygain-clip=no` | Design |
| Level uneven sound dynamically | P1 | `af=lavfi=[dynaudnorm]`, account for latency | Design |
| Adjust a 10-band graphic equalizer | P1 | Chain ten labeled bands like `af=lavfi=[equalizer=f=1000:t=o:w=1:g=3]` with gains in dB | 64, SP, Design |
| Select, save or reset equalizer presets | P1 | Qt stores ten gains per preset and rebuilds the EQ chain | 64, SP |
| Select stereo downmix or supported surround layout | P1 | `audio-channels`, `audio-normalize-downmix` | Design |
| Swap channels, isolate a channel or remap speakers | P2 | `af=lavfi=[pan=stereo\|c0=c1\|c1=c0]` swaps stereo | AT, Design |
| Pick an audio output device | P1 | `audio-device-list`, `audio-device` | SP |
| Pass supported compressed audio to a receiver | P2 | `audio-spdif` for supported codecs, disable incompatible PCM effects | Design |
| Resample to a chosen output rate | P2 | `audio-samplerate` | SP |
| Reduce background noise | P2 | `af=lavfi=[afftdn]` | SP |
| Add room ambience or reverb | P2 | FFmpeg `afir` with a separate impulse response input through a complex filter graph | AT |
| Display album art or audio visualization | P2 | Inspect `track-list` for cover art, optionally render a spectrum from decoded audio via a separate analysis path | VH |

## Subtitles

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Load external text or bitmap subtitles, including SRT, ASS/SSA and IDX/SUB | P0 | `sub-add PATH select`, subject to decoder support | PC, DK |
| Select embedded or external tracks, or turn them off | P0 | `track-list`, `sid`, `sid=no` | SP |
| Show or hide without losing the current selection | P0 | `sub-visibility` | GT |
| Auto-load matching sidecars and search configured folders | P0 | `sub-auto=exact` or `fuzzy`, `sub-file-paths` | SP, Design |
| Choose preferred subtitle languages | P1 | `slang` before opening media | SP |
| Show a second subtitle simultaneously | P1 | `secondary-sid`, `secondary-sub-visibility`, `secondary-sub-pos` | DU |
| Time and size the second track separately | P1 | `secondary-sub-delay`, `secondary-sub-scale` on recent builds | Design |
| Move cues earlier or later, then reset | P0 | `sub-delay` in seconds, positive plays later | SY, ST |
| Align a cue with speech or seek to the next line | P1 | `sub-step` adjusts timing, `sub-seek` moves playback where supported | SY, Design |
| Correct progressive subtitle drift | P2 | `sub-speed` or `sub-fps` for frame-based material | Design |
| Increase, decrease or restore text size | P0 | `sub-scale`, `sub-font-size` | GT |
| Adjust vertical position, alignment and margins | P1 | `sub-pos`, `sub-align-x`, `sub-align-y`, `sub-margin-x`, `sub-margin-y` | SP, AK |
| Choose font, bold or italic | P1 | `sub-font`, `sub-bold`, `sub-italic` | SP |
| Set text color, opacity, outline and shadow | P1 | `sub-color`, `sub-outline-size`, `sub-outline-color`, `sub-shadow-offset`, `sub-back-color` | SP, Design |
| Preserve ASS styling or override it explicitly | P1 | `sub-ass-override`, text styling does not reformat bitmap glyphs | Design |
| Handle legacy subtitle encodings | P1 | `sub-codepage` before load, then `sub-reload` for external tracks | Design |
| Browse and edit subtitle text and timing | P2 | Qt parses a supported sidecar, saves a copy and calls `sub-reload` or `sub-add` | SY |
| Search online for subtitles on explicit request | P2 | Separate provider integration with permission to fetch results, then `sub-add` on the chosen file | VH |

## Playlist

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Show queue, highlight current item and play a selected row | P0 | Observe `playlist`, `playlist-pos`, call `playlist-play-index N` | SP |
| Append one or multiple files | P0 | `loadfile PATH append` per item in selection order, add `+play` only for the first item when idle | SP |
| Open or enqueue an entire folder | P0 | Qt enumerates playable paths in natural order, optional recursion, then append | SP, DK |
| Remove a queue entry without deleting media | P0 | `playlist-remove N` | SP, Design |
| Clear pending items | P0 | `playlist-clear` keeps the playing item, `stop` to close everything | Design |
| Go to previous or next item | P0 | `playlist-prev`, `playlist-next` | DK |
| Advance automatically at natural end | P0 | Use mpv queue progression with `keep-open=no` | SP, Design |
| Reorder by dragging | P1 | `playlist-move FROM TO`, adjust for insertion before destination | SP, VH |
| Sort by filename, title or duration | P1 | Qt stable sort, fetch missing metadata as needed and apply moves by entry ID | SP, Design |
| Filter or search the queue | P1 | Qt proxy model over `playlist`, map selections back to source indices | SP |
| Shuffle and restore original order | P1 | `playlist-shuffle`, `playlist-unshuffle` | SP |
| Repeat the entire queue or play once | P0 | `loop-playlist=inf` or `no` with `loop-file=no` | SP |
| Load M3U or M3U8 playlist | P1 | `loadlist PATH replace`, distinguish HLS manifests from ordinary lists | SP, VH |
| Save M3U or UTF-8 M3U8 | P1 | Qt serializes `playlist` filenames with optional EXTINF metadata and relative paths | SP |
| Import or export legacy ASX and PLS lists | P2 | Use supported demuxers for import or Qt parser/writer for interchange | SP |
| Create, rename, copy and remove named albums | P2 | Qt persists named collections independently of mpv’s active queue | SP |
| Restore the last queue and current index | P1 | Persist paths and position in Qt, reload and select by index | Design |

## Bookmarks and chapters

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Add a named bookmark at the current timestamp | P1 | Store media ID, `time-pos` and label locally in Qt | GT, VH |
| List, rename, delete and jump between bookmarks | P1 | Qt sorts stored times and issues `seek N absolute+exact` | GT, Design |
| Pin favorite files, folders or URLs | P1 | Qt favorites model → `loadfile` or folder action | SP |
| List chapters and highlight the current chapter | P0 | `chapter-list`, `chapter` | SP |
| Jump to a selected, previous or next chapter | P1 | Set `chapter` or use `add chapter ±1` | SP |
| Choose alternate editions or cuts | P2 | `edition-list`, `edition` when supported by the container | Design |

## Media info

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Show title, path, size, container and duration | P0 | `media-title`, `path`, `file-size`, `file-format`, `duration` | SP, VH |
| Inspect tags, stream IDs, languages and defaults | P1 | `metadata`, `track-list` | SP |
| Inspect resolution, aspect, codec, frame rate, color and bitrate | P1 | `video-params`, `video-codec`, `container-fps`, `video-bitrate` | SP, VH |
| Inspect audio codec, sample rate, channels and bitrate | P1 | `audio-codec`, `audio-params`, `audio-out-params`, `audio-bitrate` | SP |
| Show live sync, dropped frames, hardware decoding and buffering | P1 | `avsync`, `frame-drop-count`, `decoder-frame-drop-count`, `hwdec-current`, `cache-buffering-state` | SP, Design |
| Show active audio and video filters | P2 | `af`, `vf` in a Qt diagnostic panel | DK |

## URL and stream playback

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Open a direct HTTP(S) media URL | P0 | `loadfile URL replace`, surface load errors in Qt | PC, DK |
| Play network streams including HLS, RTSP and supported IPTV sources | P1 | `loadfile` via available demuxers, hide unavailable controls for nonseekable streams | SP, Design |
| Open mounted network shares | P1 | Use local mount paths with `loadfile` | SP |
| Play supported YouTube pages via yt-dlp | P1 | Enable mpv’s `ytdl` hook with Lua and yt-dlp available, pass page URL to `loadfile` | PC, 64, Design |
| Select online quality before loading | P2 | `ytdl-format` for extractor sources, `hls-bitrate` for supported HLS | Design |
| Show buffering and handle stream timeouts | P1 | `paused-for-cache`, `demuxer-cache-duration`, `cache`, `network-timeout`, Qt retry action | Design |
| Built-in online video downloader or restricted-site workarounds | SKIP | Exclude site-download workflows, keep authorized streaming separate | 64, Scope |

## DVD, Blu-ray and disc folders

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Open an unencrypted DVD device, disc folder or supported image | P1 | `dvd-device=PATH` then `loadfile dvd://`, requires DVD support | PC, SP |
| Open an unencrypted Blu-ray device or BDMV disc root | P1 | `bluray-device=PATH` then `loadfile bd://`, requires libbluray | 64, SP |
| Choose a disc title and navigate chapters | P1 | `dvd://N` or `bd://N`, `chapter-list`, `chapter` | SP |
| Navigate disc menus on supported builds | P2 | `disc-menu=yes`, `disc-menu-active`, `discnav` with Qt key and pointer forwarding, test per format | SP, Design |
| Choose camera angle | P2 | `dvd-angle` or `bluray-angle` when authored | Design |
| Play Video CD content | P2 | Open accessible MPEGAV files via `loadfile` if supported by the mounted filesystem | DK, WK |
| Bypass encryption, access controls or region restrictions | SKIP | No bypass or key acquisition workflow | Scope |

## Interface

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Toggle windowed and fullscreen playback | P0 | Qt `showFullScreen()` and restore the prior window state | GT, X |
| Resize window to 50%, 100%, 150% or 200% of video | P1 | Qt uses `dwidth`, `dheight` and available screen geometry | GT |
| Keep window always on top | P1 | Qt `WindowStaysOnTopHint`, subject to compositor policy | SP |
| Mini player or compact shade mode | P1 | Qt Quick alternate layout sharing the same player | SP |
| Hide controls and pointer after inactivity | P1 | Qt timer and hover handlers, remain visible during interaction | SP, Design |
| Display transient OSD feedback for seek, volume and settings | P0 | Qt overlays driven by observed mpv properties or `show-text` | SP, VH |
| Drag files, folders, subtitles and URLs onto the player | P0 | Qt `DropArea` dispatches to `loadfile`, `sub-add` or playlist actions | VH, Design |
| Change volume with the mouse wheel | P0 | Qt `WheelHandler` → `add volume ±N` | AK |
| Double-click video to toggle fullscreen | P0 | Qt `TapHandler` double tap → window state change | Design |
| Bind middle click to play/pause or another chosen action | P1 | Qt middle-button handler → `cycle pause` by default in Lumen | Design |
| Assign side buttons or additional mouse gestures | P2 | Qt input map → seek, playlist or other actions | VH, Design |
| Offer context menus and a quick adjustment panel | P0 | Qt actions backed by the same properties as keyboard shortcuts | SP, GT |
| Remap keyboard shortcuts and resolve conflicts | P1 | Qt action registry, avoid duplicate handling by mpv input bindings | AS, VH |
| Support light, dark and system themes | P1 | Qt palette and original style tokens | SP, Design |
| Offer user-selectable skins | P2 | Qt data-only theme definitions and original assets | SP |
| Localize interface strings | P1 | Qt translations and locale-aware time formatting | PC, 64 |
| Move fullscreen playback to another monitor | P2 | Qt screen selection subject to desktop placement policy | VH |
| Minimize to system tray | P2 | Qt `QSystemTrayIcon` where available | SP |
| Announce track changes using speech | P2 | Qt TextToSpeech reads `media-title` on file change | SP |

## Hardware acceleration

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| Decode supported formats including H.264, HEVC and VP9 | P0 | libmpv and FFmpeg decoders, inspect `decoder-list` for build capabilities | PC, 64 |
| Use hardware decoding when available and fall back to software | P0 | `hwdec=auto`, monitor `hwdec-current` and allow software fallback | 64 |
| Select automatic, software-only or explicit Linux decoding backend | P1 | `hwdec=auto`, `no`, or available VA-API/NVDEC variants, test interop with Qt | PC, Design |
| Render UHD and high-frame-rate video efficiently | P1 | libmpv render API, profile 4K/8K and 60 fps against dropped frames, hardware dependent | 64 |
| Switch to copy-back decoding for CPU filters | P2 | Try supported `hwdec` copy variants when direct hardware frames cannot enter FFmpeg filters | Design |
| DirectShow registration, Windows renderer packs, WDM/BDA TV and WiDi controls | SKIP | Windows-specific integrations excluded | SP |

## Miscellaneous

| Feature | Lumen priority | mpv mapping | Evidence |
| --- | --- | --- | --- |
| List, reopen and clear recent files | P1 | Qt local history → `loadfile`, offer opt-out | DK, Design |
| Register supported file associations | P1 | Linux desktop entry and MIME declarations, leave default selection to the user | SP |
| Prevent screensaver activation during playback | P1 | Qt desktop inhibition via portal or session service, release on pause or stop | SP |
| Persist settings and restore defaults | P1 | Qt settings store, reset only Lumen-managed properties | SP |
| Pause or quit after a sleep timer | P2 | Qt timer → `set pause yes` or orderly app exit | SD, Design |
| Shut down at a chosen time or after the queue ends | P2 | Qt checks natural end, loop state and pending items, offers cancellation before desktop power request | SD, Design |
| Export and restore preferences | P2 | Qt versioned settings file with validated keys | AT |
| Choose single-instance enqueue or independent windows | P2 | Qt local IPC forwards paths or starts a separate player | SP |
| Ads, bundled toolbars, tracking and promotions | SKIP | No integration | SP, WK |
| Bundled games, content portals and service apps | SKIP | Outside playback scope | AT, Scope |
| Cloud storage, account sync and remote libraries | SKIP | Keep playback history and preferences local | Scope |
| Windows shell extensions, Internet Explorer URL extraction and Winamp plug-ins | SKIP | No Windows plug-in or browser bridge | DK, SP |
## KMPlayer default keyboard shortcuts

**Verified** means a published source explicitly lists the action. These are desk findings without a live Windows installation. **Varies** flags differing editions or conflicting accounts. **Unverified** means the proposed default lacks support in the checked sources. **Custom** denotes a user assignment. Unqualified rows refer to legacy Windows guides. Num means the numeric keypad. Paired keys follow the action order shown.

### Opening, navigation and playback

| Key | Action | Verification |
| --- | --- | --- |
| Ctrl+O / Ctrl+F / Ctrl+U | Open files / folder / URL | Verified · DK, GR |
| Ctrl+R / Ctrl+P | Open recent media / reopen after settings change | Verified · DK |
| Ctrl+D / Ctrl+V / Ctrl+K | Open default DVD drive / DVD file / Video CD | Verified · DK |
| Ctrl+J / Ctrl+I | Open for TV output / import URL from Internet Explorer | Verified · DK |
| Ctrl+M / Ctrl+W | Open WDM TV device / default WDM device | Verified · DK |
| Space | Play or pause | Verified · GT, GR, X |
| Ctrl+Space | Stop playback | Verified · GR |
| Ctrl+Z | Close current file | Verified · GT, X |
| Esc | Pause and minimize or hide player | Verified · GT, GR |
| Page Up / Page Down | Previous / next item | Verified · DK, GR |
| ← / → | Seek backward / forward 5 seconds | Verified · DK, GT |
| Ctrl+← / Ctrl+→ | Seek backward / forward 30 seconds | Verified · DK, GT |
| Alt+← / Alt+→ | Seek backward / forward 1 minute | Verified · DK, GT |
| Ctrl+Alt+← / Ctrl+Alt+→ | Seek backward / forward 10 minutes | Verified · DK, GT |
| ↑ / ↓ | Raise / lower volume | Verified · DK, GR |
| M | Toggle mute | Verified · DK, GR |
| F | Step forward one frame | Verified · AK, GR |
| Shift+F / Alt+F | Previous frame in a classic guide / reported alternative in 64-bit player | Varies · GR, FS |
| D | Backward frame step is unconfirmed, classic lists assign saturation | Unverified · GT, AK |
| Shift+Num − / Shift+Num * / Shift+Num + | Slower / normal speed / faster in 64X | Verified · X |
| C / X / Z | Speed up / slow down / reset is unconfirmed, classic lists assign contrast | Unverified · GT, AK |
| F5 / F6 | Mark beginning A / end B for section repeat | Verified · AB, AK |
| F8 / F9 | A–B repeat control / more repeat options, exact F8 behavior unclear | Varies · AK |
| [ / ] | A–B markers are unconfirmed, see subtitle timing below | Unverified · AB, ST |
| P | Bookmark current position | Verified · GT, AT |
| Alt+Page Up / Alt+Page Down | Navigate bookmarks, another guide gives Alt+↑ / Alt+↓ | Varies · GT, TK |
| Ctrl+Shift+1 through 7 | Example audio resync bindings created in preferences | Custom · AS |

### Window, picture and tools

| Key | Action | Verification |
| --- | --- | --- |
| Enter / Ctrl+Enter | Toggle fullscreen / use stretched or filled fullscreen | Verified · GT, X |
| Ctrl+Alt+Enter | Overscan fullscreen in one guide, normal fullscreen in another | Varies · GT, TK |
| 5 / 6 / 7 | Fullscreen, stretch, scan in one classic list, 5 also reported as reset | Varies · AK, DK, TK |
| 9 | Desktop background playback in classic player | Verified · AK |
| Alt+1 / Alt+2 / Alt+3 / Alt+4 | Resize to 50% / 100% / 150% / 200% | Verified · GT, DK |
| Alt+5 | Restore original size or double it depending on guide | Varies · GT, TK |
| 1 / 2 / 3 | 64X window size 50% / 100% / 200%, classic guide uses 4 for 200% | Varies · X, AK |
| Num − / Num + | Zoom out / in | Verified · AK |
| Num 4 / 6 / 8 / 2 | Pan image left / right / up / down | Verified · AK |
| Num . / Num * | Cycle window sizes / scaling modes | Verified · AK |
| Ctrl+Alt+4 / 6 / 8 / 2 | Move window left / right / up / down | Verified · GT |
| Q / W / E | Hardware brightness adjustment, middle key resets | Verified · GT, AK |
| A / S / D | Hardware saturation adjustment, middle key resets | Verified · GT, AK |
| Z / X / C | Hardware contrast adjustment, middle key resets | Verified · GT, AK |
| T / Y / U | Software brightness adjustment, middle key resets | Verified · GT, TK |
| G / H / J | Software saturation adjustment, middle key resets | Verified · GT, TK |
| V / B / N | Software contrast adjustment, middle key resets | Verified · GT, TK |
| R | Reset basic picture controls | Verified · AK |
| Tab / Shift+Tab / Ctrl+Tab | Playback overlay / playback message / detailed statistics | Verified · DK |
| Ctrl+' | Advanced filter information | Verified · DK |
| Alt+J | Media information dialog | Verified · AT, CAP |
| Alt+E / Alt+G | Playlist editor / control box | Verified · GT, DK, AT |
| Ctrl+Alt+L | Change skin or album-art presentation | Verified · GT, TK |
| F1 / F2 | Help / preferences | Verified · DK, GT |
| Alt+F4 | Exit player | Verified · DK, GT |

### Subtitles and capture

| Key | Action | Verification |
| --- | --- | --- |
| Alt+O / Alt+X | Load external subtitles / toggle visibility | Verified · DK, GT |
| Ctrl+L / Shift+L | Next subtitle language / next subtitle stream | Verified · GR |
| Alt+Q / Alt+Y | Subtitle explorer / enter a timing correction | Verified · SY, ST, GR |
| [ / ] | Show subtitles 0.5 s earlier / later | Verified · ST, GR |
| Shift+[ / Shift+] or Ctrl+[ / Ctrl+] | Show subtitles 5 s earlier / later, modifier differs by guide | Varies · ST, GR |
| Ctrl+Alt+[ / Ctrl+Alt+] | Subtitle resync in historical release notes, interval unspecified | Verified · VH |
| Alt+F1 / Alt+F2 / Alt+F3 | Enlarge / shrink / reset subtitle font | Verified · DK, GT |
| Alt+[ / Alt+] | Move subtitles down / up in one guide, another reports font sizing | Varies · AK, AT |
| F3 / F11 | Cycle bottom margin / subtitle placement | Verified · AK |
| Ctrl+E | Save source frame in classic, save still in 64X | Verified · SS, CAP, X |
| Ctrl+A / Ctrl+C | Quick-save frame / copy frame to clipboard | Verified · CAP, X |
| Ctrl+Alt+E / Ctrl+Alt+A / Ctrl+Alt+C | Save displayed frame / quick-save it / copy it | Verified · CAP |
| Alt+A / Alt+C | Open audio / video capture | Verified · CAP |
| Ctrl+G | Frame extraction in classic, GIF capture in 64X, also listed once for control box | Varies · CAP, X, GT |
| Ctrl+Alt+S | Save thumbnail in 64X | Verified · X |
| Shift+Delete | Move file to recycle bin in reported 64X build, omit from Lumen defaults | Verified · X |

## Sources

The Windows sources describe different releases. The 64X menu report and older translated guides are secondary sources. The capture screenshot predates 3.x and is included for historical comparison. Implementation references describe mpv and FFmpeg only.

- **64** [KMPlayer 64X product page](https://www.kmplayer.com/pc64x)
- **PC** [KMPlayer Windows product page](https://www.kmplayer.com/pc)
- **WK** [Wikipedia — product identity and history](https://en.wikipedia.org/wiki/KMPlayer)
- **SP** [Softpedia — 2013 Windows review](https://www.softpedia.com/reviews/windows/KMPlayer-Review-405427.shtml)
- **FH** [FileHorse — 64-bit Windows review](https://www.filehorse.com/download-kmplayer-64/)
- **VH** [VideoHelp — version history including 4.x changes](https://www.videohelp.com/software/KMPlayer/version-history)
- **AT** [AddictiveTips — classic playback, audio, filters and customization](https://www.addictivetips.com/windows-tips/20-features-of-kmplayer-that-you-probably-dont-know-about/)
- **DU** [VideoHelp forum — displaying a second subtitle](https://forum.videohelp.com/threads/294590-2-subtitles-at-once)
- **SD** [Download.vn — timed shutdown guide (Vietnamese)](https://download.vn/tat-may-tu-dong-bang-phan-mem-kmplayer-5765)
- **GT** [Guiding Tech — classic Windows shortcuts](https://www.guidingtech.com/13029/kmplayer-keyboard-shortcuts/)
- **DK** [DefKey — Windows keyboard reference](https://defkey.com/kmplayer-shortcuts)
- **AK** [Alibaba Cloud community mirror — translated classic key list](https://topic.alibabacloud.com/a/kmplayer-shortcut-keys_8_8_10256668.html)
- **TK** [TipsMake — shortcut groups](https://tipsmake.com/shortcuts-in-kmplayer)
- **GR** [Juggler — classic playback and timing keys (Greek)](https://juggler8.blogspot.com/2011/12/kmplayer.html)
- **FS** [furulevi — 64-bit frame-step walkthrough, keys in title](https://www.youtube.com/watch?v=uyCI-bnJCqg)
- **SY** [Guiding Tech — subtitle explorer and cue alignment](https://www.guidingtech.com/9546/sync-subtitles-videos-easily-using-kmplayer/)
- **ST** [ThuThuatPhanMem — subtitle timing keys (Vietnamese)](https://thuthuatphanmem.vn/chinh-phu-de-bi-lech-thoi-gian-chinh-khop-phu-de-bang-kmplayer/)
- **AS** [About Device — assigning custom audio-sync shortcuts](https://aboutdevice.com/how-to-fix-audio-and-video-out-of-sync-kmplayer/)
- **SS** [KMPlayer-media.ru — version 3.9 frame capture (Russian)](https://kmplayer-media.ru/how-to-make-screenshot.html)
- **CAP** [The KM Player — historical capture menu screenshot, page 3](https://fatherkwongsy.weebly.com/uploads/1/6/6/4/1664701/_the_km_player.pdf#page=3)
- **AB** [The KMPlayer blog — 64X section repeat (Korean)](https://thekmplayer.tistory.com/entry/km-%ED%94%8C%EB%A0%88%EC%9D%B4%EC%96%B4-64X-km%ED%94%8C%EB%A0%88%EC%9D%B4%EC%96%B464X-%EB%A1%9C-%EC%95%88%EB%AC%B4-%EB%B0%B0%EC%9A%B0%EA%B8%B01%EA%B5%AC%EA%B0%84%EB%B0%98%EB%B3%B5%EB%B0%98%EB%B3%B5%EC%9E%AC%EC%83%9D?category=783029)
- **X** [Windows 64X build 2026.10.27.9 menu and capture key report (Korean)](https://lifesimplejoys.tistory.com/35)
- **MPV** [mpv stable manual — options, properties, filters, commands and protocols](https://mpv.io/manual/stable/)
- **FF** [FFmpeg filter documentation — audio, video and palette processing](https://ffmpeg.org/ffmpeg-filters.html)
