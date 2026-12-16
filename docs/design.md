# Lumen — Design

Lumen is a media player that looks like it belongs next to Monodrive on an Omarchy desktop: thin, quiet, dense, keyboard-first, with the video always the loudest thing on screen. This doc covers the visual language, the tokens, each surface's layout, motion and icons. Views use the tokens in `Theme` (QML singleton) and never invent their own numbers or colors.

References: `docs/ref/monodrive-omarchy-tokyo-night-columns.png`, `docs/ref/monodrive-omarchy-catppuccin-latte-columns.png`, `docs/ref/monodrive-macos-overview.png` (from the Monodrive repo, `public/`).

---

## 1. Monodrive's visual language (measured from source)

Source: `donnes/monodrive` → `DESIGN.md`, `crates/monodrive/src/theme.rs`, `motion.rs`, `palettes.rs`, `crates/monodrive-core/src/omarchy.rs`, `assets/icons/`.

### What makes it look "thin and stylish"
1. **One ink, many alphas.** Every grey is the theme's foreground ("content") at a fixed alpha. No hand-picked greys, ever.
2. **Hairlines, not boxes.** Regions are split by 1px lines at 6% foreground; floating surfaces get 1px at 12%. No heavy borders, no gradients, one shadow recipe.
3. **Dense, regular rows** (24/28/32/40) with a 2px gap between highlightable rows so highlights never touch.
4. **Accent is rare.** It's only selection-with-focus, focus rings, primary buttons, switches, and the sidebar's "you are here" edge on Omarchy. Everything else is ink.
5. **On Omarchy the whole UI is set in the desktop's monospace font** (`fc-match monospace` → JetBrainsMono Nerd Font here). Combined with 12–13px sizes this is most of the "thin" feeling in the screenshots.
6. **Nothing frequent animates.** Hover, selection, menus and the palette are instant. Only occasional things (sheets, toasts, sidebar) move, fast, with an ease-out.

### Numbers
| Thing | Value |
|---|---|
| Type scale | caption 11, small 12, body 13, title 14, display 22 (semibold). Weights: regular; medium for section labels/sidebar rows/selected; semibold for current-location title and group titles |
| Font | System UI font; **Omarchy: desktop monospace for everything**. Mono (Menlo/desktop mono) for code/paths |
| Spacing scale | 2, 4, 6, 8, 12, 16, 24 |
| Pane inset | 16 (text in bars/cards aligns at 16) |
| Card inset | 6 (rows sit 6 inside a card; 5 inside a 1px border); card text padding 13–14 |
| Row heights | file rows 24 / 28 / 34 (setting); menu/popover rows 28, or 40 with subtitle; sidebar rows 32 (40 with capacity bar); inspector rows 24 |
| Row gap | 2 |
| Bars | top bar 40, sheet header 40, sidebar foot 40, path bar 28, column titles 28, toast 36, sheet footer 32 |
| Controls | text button 24 high, 12 side padding (8 when ghost); icon button 24 circle with 14 icon (20 circle / 12 icon inside a row); text field 28 high; key cap 16 high |
| Sidebar | default 240 wide, resizable 160–400; inspector 260; popovers 240 / 280 / 320 / 360; column view 220 |
| Radius (macOS) | rows 8, cards/popovers/sheets/toasts 14, thumbnails 4, buttons/fields/chips fully rounded |
| Radius (Omarchy) | window = Hyprland `decoration:rounding`; **everything inside = min(rounding, 4)**, thumbnails min(rounding, 2). Square desktop → square UI. True circles stay round |
| Ink alphas | 1 primary · 0.65 muted text (floor for text) · 0.55 icons at rest · 0.3 disabled · 0.2 pressed · 0.14 hovered button / selected-unfocused row / progress track · 0.12 outlines of fields + floating surfaces, separators · 0.08 button at rest / hovered row · 0.06 hairlines between regions · 0.03 stripes/plates |
| Selection (Omarchy) | fill = theme `selection` color (not accent), 1px accent outline where the keyboard is; sidebar marks "here" with an accent bar on the row's edge |
| Section labels (Omarchy) | ALL CAPS, theme blue, caption size, medium |
| Focus ring | 2.5px accent at 0.8, outside the shape, keyboard only |
| Shadow (popover) | 0 8 24, spread −4, black 0.25 · (sheet) 0 16 40, spread −8, black 0.30 |
| Scrim | black 0.30 dark / 0.15 light |
| Floating fill (Linux) | opaque `background`-family "shell" color (no blur off macOS) + 1px border at 0.12 |
| Icons | Hugeicons-style SVG, 24 viewBox, stroke 1.75 (some 1.5), round caps/joins, tinted by text color. Sizes 12 (small controls), 14 (chrome, fields), 16 (rows) |
| Motion | enter 200ms ease-out, exit 150ms ease-out, pulse 150ms linear, rise 8px; ease-out = cubic-bezier(0.22, 1, 0.36, 1); slides = critically damped spring (looks done ~130ms, settled ~280ms, no overshoot). No ease-in, no continuous animation, nothing scales |
| Tooltips | every icon-only button has one; below the button when it sits over video/top bar. "Close (Esc)" style |

---

## 2. Zed / modern player conventions folded in

- **Zed**: 1px borders at low alpha, ~13px UI type, 24–28px rows, muted foreground for secondary info, accent only for focus/selection, command palette as a centered card hanging from the top third, fuzzy-matched rows with the matched characters in primary ink + bold and keybindings right-aligned in key caps.
- **IINA**: floating rounded translucent control bar over the video (not docked); title bar fades with controls; seek bar with hover time bubble + thumbnail; OSD text top-left; right side panels (Playlist / Chapters, Video, Audio, Subtitles) slide in over the video.
- **Infuse / Apple TV**: very thin scrubber that thickens on hover; big centered play glyph only on pause; chapter ticks; elapsed left / remaining right in tabular figures; heavy dimming gradient only where text sits.
- **Plex / Haruna / Celluloid**: recent files as a list with progress, a right drawer with tabs, everything reachable from keyboard; mini (compact) mode.

---

## 3. Lumen design tokens

All colors come live from the Omarchy theme (`~/.config/omarchy/current/theme/colors.toml`, which uses **named keys**: `background`, `foreground`, `accent`, `selection`, `muted`, `dark_background`, `lighter_background`, `red`, `yellow`, `orange`, `green`, `cyan`, `blue`, `magenta`, `bright_*`, `mode = "dark"|"light"`). Older themes may only have `color0…color15`; fall back: `red=color1`, `green=color2`, `yellow=color3`, `blue=color4`, `magenta=color5`, `cyan=color6`, `selection = selection_background || color8`. Watch the file and re-read on change.

`ink(a)` = `foreground` with alpha `a`. `mix(a, b, t)` = linear blend from a toward b by t.

### 3.1 Color
| Token | Formula | Use |
|---|---|---|
| `bg` | `background` | window, idle screen |
| `bgVideo` | `#000000` | letterbox behind video (always black) |
| `surface` | `mix(background, foreground, 0.04)` (or `lighter_background` if present) | sidebar panel, cards on idle screen |
| `surfaceRaised` | `mix(background, foreground, 0.07)` | popovers, menus, palette, toasts, control bar (opaque fallback) |
| `glass` | `surfaceRaised` at 0.82 alpha (dark) / 0.92 (light) | control bar, top overlay pill, OSD, side panel over video |
| `hairline` | `ink(0.06)` | lines between regions |
| `border` | `ink(0.12)` | outline of floating surfaces, fields, separators in menus |
| `text` | `ink(1.0)` | primary |
| `textMuted` | `ink(0.65)` | secondary text — the floor for readable text |
| `icon` | `ink(0.55)` | icons at rest (→ `ink(1)` on hover/active) |
| `textDisabled` | `ink(0.30)` | disabled text & icons only |
| `fillRest` | `ink(0.08)` | button at rest, hovered row |
| `fillHover` | `ink(0.14)` | hovered button, selected-unfocused row, track of sliders/seek |
| `fillPressed` | `ink(0.20)` | pressed |
| `stripe` | `ink(0.03)` | list stripes, plates |
| `accent` | `accent` | focus, current item, seek progress, primary button, switches on |
| `onAccent` | `background` if contrast ≥ 4.5 else `foreground` | text on accent |
| `selection` | `selection` key, else `mix(background, accent, 0.25)` | selected row fill (+1px accent outline when focused) |
| `seekBuffered` | `ink(0.30)` | demuxer cache ahead on seek bar |
| `danger` | `red` | errors only |
| `success` | `green` | done states |
| `sectionLabel` | `blue` | ALL-CAPS section labels (Monodrive-on-Omarchy) |
| `scrim` | black 0.30 dark / 0.15 light | behind palette / shortcut overlay |
| `videoShade` | linear gradient black 0.55 → 0 over 120px (top & bottom) | readability of overlays over bright video |

Over video, chrome sits on `glass` with `border`; ink formulas stay the same, so the glass must be opaque enough (≥0.82) that 0.65 text keeps ~4.5:1.

### 3.2 Radius
`R = hyprland decoration:rounding` (read via `hyprctl getoption decoration:rounding -j`; fall back 0).
| Token | Value |
|---|---|
| `radiusWindow` | `R` (Hyprland draws it) |
| `radius` | `min(R, 4)` — rows, buttons, fields, cards, popovers, control bar, panels |
| `radiusThumb` | `min(R, 2)` — thumbnails, seek preview |
| `radiusRound` | full circle — only true circles (seek handle, volume knob, status dots) |

### 3.3 Spacing
`s1=2, s2=4, s3=6, s4=8, s5=12, s6=16, s7=24, s8=32`. Pane inset 16. Card inset 6 (rows inside a bordered card start 5px in, their text 14px in). Row gap 2.

### 3.4 Type
Font family: Omarchy desktop font (`fc-match monospace -f '%{family}'`, e.g. JetBrainsMono Nerd Font) for all UI, matching Monodrive and Omarchy apps; fallback `Inter`/system sans. Timecodes always in that mono with `font.features: { "tnum": 1 }` so digits don't jitter.
| Token | px | Weight | Use |
|---|---|---|---|
| `caption` | 11 | 400 | shortcuts, key caps, captions, metadata, section labels (caps, 500, letter-spacing 0.5) |
| `small` | 12 | 400 | buttons, tab labels, toasts, menu shortcuts, timecode on control bar |
| `body` | 13 | 400 | rows, panel content, palette rows |
| `title` | 14 | 500 | panel titles, video title in top overlay, palette query |
| `display` | 22 | 600 | idle screen wordmark/heading only |

### 3.5 Sizes
| Token | px |
|---|---|
| `rowCompact` / `row` / `rowTall` | 24 / 28 / 40 (40 = title + subtitle) |
| `barHeight` | 40 (top bar, panel header, palette input) |
| `controlBarHeight` | 56 (floating), 44 in compact window |
| `button` | 24 high, 12 h-padding (8 ghost) |
| `iconButton` | 28 square hit target, 16 icon in chrome; 20 / 12 inside rows |
| `field` | 28 |
| `keyCap` | 16 high, min 16 wide, caption type, `ink(0.08)` fill |
| `icon` | 16 (chrome & rows), 14 (fields, small), 12 (chevrons) ; stroke 1.5 |
| `sidePanel` | 320 (resizable 280–440) |
| `palette` | 560 wide, ≤ 9 rows visible, top at 18% of window height |
| `toastHeight` | 32 |
| `seekTrack` | 3 at rest → 5 on hover; hit area 16 |
| `seekHandle` | 0 at rest → 12 circle on hover/drag |
| `seekPreview` | 160×90 thumbnail (16:9; letterboxed), + time bubble |

### 3.6 Elevation
Two levels only, Monodrive's recipe:
- `popover`: 1px `border`, shadow `0 8 24 -4 rgba(0,0,0,.25)` — menus, toasts, control bar, tooltips, seek preview.
- `sheet`: 1px `border`, shadow `0 16 40 -8 rgba(0,0,0,.30)` over `scrim` — palette, shortcut overlay.
Side panel is flush with the window edge: no shadow, 1px `hairline` on its inner edge (when docked) or `border` (when overlaying video).

---

## 4. Surfaces

### 4.1 Window frame
- No client-side decorations on Hyprland (tiled). A 40px **top overlay** is part of the content, not a title bar.
- In idle state the top bar is solid `bg` with a `hairline` below; in playing state it's an overlay that auto-hides.

### 4.2 Idle / empty state
```
┌──────────────────────────────────────────────────────────────┐
│ ◧  Lumen                                     ⌘K  ⚙          │ 40, hairline
├──────────────────────────────────────────────────────────────┤
│                                                              │
│           ┌ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ┐            │
│              ⊕  Drop a file or folder to play               │ drop zone 560×160
│           │   Open File  Ctrl+O · Open URL  Ctrl+U │          │
│           └ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ┘            │
│                                                              │
│           RECENT                               Clear         │ caption caps, blue
│           ▸ ▭  The.Film.2024.mkv      1:12:03 / 2:01:40  2d  │ 40 rows: thumb 48×27,
│             ▭  podcast-ep12.mp3        ━━━━━━──── 18:22  5d  │ name (body), path (caption muted),
│             ▭  lecture-04.webm         ✓ watched         1w  │ progress 2px under name
└──────────────────────────────────────────────────────────────┘
```
- Content column 560 wide, centered, starts at ~22% height.
- Drop zone: 1px dashed `border` (dash 4/4), `radius`, `stripe` fill. On drag-over: border → `accent`, fill `mix(bg, accent, 0.06)`, label "Release to play" — instant, no animation.
- Recent list rows are Monodrive rows: 40px tall (thumb + two lines), 2px gap, 6px inset, hover `fillRest`, keyboard-selected `selection` + accent outline. Trailing: relative date in `caption` `textMuted`; on hover a 20px row icon button `x` (Remove from recents). ↑/↓ moves, ↩ plays, Del removes.
- Progress: 2px track `fillHover`, fill `accent` at 0.8, only for partially watched.

### 4.3 Playing state
```
┌──────────────────────────────────────────────────────────────┐
│ ‹  The Film (2024)  · 1080p HEVC · 5.1                ⧉ ◫ ⛶ │ top overlay 40, on videoShade
│                                                              │
│                       VIDEO full-bleed                       │
│ ┃ Volume 80%                                                 │ OSD top-left (below overlay)
│                                                              │
│   ┌──────────────────────────────────────────────────────┐   │
│   │ ━━━━━━━━━━━━━━━●━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ │   │ seek row
│   │ ⏮ ▶ ⏭  0:42:10 / 1:58:00   ·   🔊━━  1×  CC  ♫  ☰  ⚙  ⛶ │   │ controls row
│   └──────────────────────────────────────────────────────┘   │ floating, 16 from edges
└──────────────────────────────────────────────────────────────┘
```
- **Video**: full-bleed, black letterbox. No chrome reserves space; everything floats.
- **Top overlay** (40px): `videoShade` gradient behind; left: back chevron (to idle/library), title in `title`, then `· metadata` in `caption textMuted` (resolution, codec, channels). Right: icon buttons Picture-in-picture/compact (`picture-in-picture-2`), toggle side panel (`panel-right`), fullscreen. Tooltips below.
- **Control bar**: floating card, `glass`, `border`, `radius`, `popover` shadow. Width = min(window − 32, 880), centered, 16px above bottom edge. Padding 8/12. Two rows:
  1. **Seek row** (16 hit height): elapsed handled in controls row; track spans full card width minus 12px padding each side.
  2. **Controls row** (32): left `skip-back` `play/pause` `skip-forward`, then timecode `0:42:10 / 1:58:00` in `small` mono tnum (`text` / `textMuted`; click toggles remaining `−1:15:50`). Right: `volume-2` + 72px slider (appears on hover of the icon, or always when width > 720), speed as a text button `1×`, `captions`, `audio-lines` (audio track), `list-video` (playlist), `settings-2`, `maximize`/`minimize`. Icon buttons 28 hit, 16 icon, `icon` ink → `text` on hover with `fillRest`. Active toggles (subs on, panel open) use `text` ink + a 2px accent dot under the icon, not an accent fill.
- **Seek bar**:
  - Track 3px `fillHover`, buffered `seekBuffered`, played `accent`. Hover: track grows to 5px (instant), handle 12px circle `foreground` with `popover` shadow appears at the played edge.
  - **Chapter ticks**: 2px wide gaps cut into the track at chapter boundaries (Infuse style) — a gap, not a dot, so they read on any color.
  - **Hover preview**: card above the pointer, 8px gap: 160×90 thumbnail (`radiusThumb`, 1px `border`) over a time bubble (`small` mono tnum) and the chapter name in `caption textMuted`. Clamped to the card's edges. Thumbnails from a second low-res mpv instance or a keyframe cache; until ready show bubble only (no spinner).
  - Click jumps, drag scrubs (exact seek on release, keyframe seek while dragging), wheel over bar = ±5s.
- **Pause**: no giant center icon by default; an OSD "Paused" toast and the controls pin visible while paused. Optional: 64px circular `glass` play button center on first frame / after load.
- **Mini / compact mode** (window < 480 wide or toggled): single-row bar, 44 high, seek bar as a 2px line along the bar's top edge; hides speed/audio/subs (still in palette & context menu).

### 4.4 Right side panel (Playlist, Tracks, Video, Audio, Subtitles, Equalizer, Info)
- 320px, docks on the right. In windowed mode it **pushes** the video (video re-centers); in fullscreen it **overlays** with `glass` and `border` on its left edge.
- **Header** 40: panel title `title` 500 + close `x` icon button. Below it, a **tab strip styled like Monodrive's sidebar list**: a vertical-feeling row of compact tabs is too wide at 320, so use a horizontal row of 28px icon tabs (`list-video`, `layers`, `monitor-play`, `audio-lines`, `captions`, `sliders-horizontal`, `info`) with tooltips; selected tab = `fillHover` + `text` ink and a 2px accent bar under it; rest = `icon` ink. `hairline` under the strip.
- **Body**: 6px inset; Monodrive rows (28, or 40 with subtitle), 2px gap; section labels in caps `caption` `sectionLabel` with 16px top margin.
  - *Playlist*: 40 rows — index/now-playing glyph (12 `audio-lines` in accent for current) · name · duration right in `caption` mono tnum. Drag handle `grip-vertical` on hover. Footer 32: `+ Add`, shuffle, repeat, clear.
  - *Tracks / Audio / Subtitles*: radio-style rows: 12px check column (`check` in accent for active), title (`Lang · Codec · Channels`), `caption` muted subtitle (title tag). "Off" row first for subtitles. Below, controls: delay (±0.1s stepper with value in mono), sub scale, position, "Load external…" button.
  - *Video*: aspect, crop, rotate (segmented pills), deinterlace/hwdec switches, brightness/contrast/saturation/gamma sliders (each a 28 row: label 84 wide muted, slider, value mono right).
  - *Equalizer*: 10-band vertical sliders, track 2px `fillHover`, fill accent, knob 10px; presets dropdown; preamp; reset ghost button.
  - *Info*: label/value 24-row table (label 96 muted, value `text` right, mono for numbers): file, container, video codec, res, fps, bitrate, hwdec, audio codec, rate, channels, dropped frames (live).
- Slide in/out horizontally with the spring (see §5). Esc closes if focused.

### 4.5 Command palette (Ctrl+K / Ctrl+P)
- `sheet` card 560 wide, top at 18% of the window, over `scrim`. Radius `radius`.
- Header 40: bare query field, no outline (Spotlight/Monodrive), `title` size, placeholder "Type a command or search…" in `textMuted`, leading 16 `search` icon at `icon` ink.
- `hairline`, then results: 28 rows (40 for files with path subtitle), 6px inset, 2px gap, max 9 visible, scroll beyond. Row: 16 icon · title (matched chars `text` 600, rest `text` 400) · category in `caption textMuted` · key caps right.
- Prefixes (Zed-like): none = commands; `>` files/recents; `#` chapters (jump); `@` tracks (audio/sub); `:` seek to time (`:1:23:45`).
- Footer 32 under a hairline: `↑↓ Move  ↩ Run  Esc Close` as key caps + `caption` 0.65.
- Opens/closes instantly (frequent action — Monodrive rule); only the scrim fades 100ms.

### 4.6 OSD toast
- Top-left, 16px from edges, below the top overlay when it's visible (y = 56) or at y = 16 when hidden.
- 32 high, `glass`, `border`, `radius`, padding 0 12, 16 icon + `small` text, e.g. `volume-2 Volume 80%`, `gauge 1.25×`, `captions English (SDH)`, `camera Screenshot saved`.
- Value OSDs (volume, speed, brightness) add a 96×3 bar (`fillHover` track, `text` fill).
- Enter: fade + rise 8px, 200ms ease-out. Stay 1200ms (2000 for messages with text). Exit 150ms. A new toast **replaces the text in place** without re-animating.

### 4.7 Shortcut overlay (`?` or F1)
- `sheet`, 720 wide, max 80% height, scrim. Title row 40 "Keyboard shortcuts" + filter field. Three columns grouped by section (PLAYBACK, SEEK, AUDIO & SUBTITLES, VIDEO, WINDOW, PANELS) — caps section labels, 24 rows: action `body` left, key caps right.

### 4.8 Context menu (right-click on video)
- `popover` card, min 220 / max 300 wide, 6px inset, rows 28, 2px gap, `radius`. Leading 16 icon column (kept for all rows), title `body`, shortcut `caption textMuted` right, submenu chevron 12 at `icon`. Separators: 1px `border` with 4px vertical margin, inset 8.
- Items: Play/Pause · Open File… · Open URL… · ─ · Audio Track ▸ · Subtitle Track ▸ · Speed ▸ · Aspect ▸ · ─ · Screenshot · Copy timestamp · ─ · Playlist · Video settings · Info · ─ · Fullscreen · Always on top.
- Submenus open on hover instantly, first row level with parent, overlap 2px, close 200ms after pointer settles elsewhere. Esc closes all.

### 4.9 Tooltips
`popover`, 24 high, `caption`, padding 0 8, 400ms delay (0 when moving between tooltipped buttons within 500ms). Above controls; below in the top overlay. Format: `Subtitles (C)`.

---

## 5. Motion

| Token | Value | Use |
|---|---|---|
| `easeOut` | `cubic-bezier(0.22, 1, 0.36, 1)` (QML: `Easing.Bezier` [0.22,1,0.36,1,1,1]) | everything that eases |
| `enter` | 200ms easeOut | toast, preview card, control bar & top overlay showing |
| `exit` | 150ms easeOut | leaving (always faster than entering) |
| `chromeHide` | 300ms easeOut | auto-hide fade of control bar/overlay (slower so it doesn't startle) |
| `rise` | 8px | translateY on enter (control bar rises from +8, top overlay drops from −8, toast rises) |
| `slide` | critically damped spring: `SpringAnimation { spring: 6; damping: 1.0; epsilon: 0.25 }` (≈130ms visually done, ≈280ms settled, no overshoot) | side panel, compact-mode transitions; reversible mid-way |
| `pulse` | 150ms linear | drop-zone accept dip |

Rules (from Monodrive): animate only opacity and translate (never width/height/scale). Hover, press, selection, menus, palette, tab switches: **instant**. Nothing loops (no spinners longer than needed; buffering = indeterminate 2px accent bar at top of seek track). Respect a reduce-motion setting by making every duration 0.

### Auto-hide
- Chrome (top overlay + control bar + cursor) hides after **1500ms** of no pointer movement while playing.
- Never hides while: paused · pointer over any chrome · a menu/palette/panel has focus · seeking/dragging · within 1000ms after a keyboard seek/volume change (OSD covers it).
- Any pointer move shows chrome instantly-ish (`enter`, 200ms); keyboard actions show an OSD instead of the chrome.
- Cursor hides together with chrome (`Qt.BlankCursor`) in fullscreen and windowed.
- Side panel never auto-hides.

### Hover states (summary)
| Element | Rest → Hover → Pressed |
|---|---|
| icon button | `icon` ink, no fill → `text` ink + `fillRest` → `fillPressed` |
| text button | `fillRest` → `fillHover` → `fillPressed`; primary: `accent` → 0.9 opacity → 0.8 |
| row | none → `fillRest`; selected = `selection` (+1px `accent` outline when focused) |
| seek track | 3px → 5px + handle + preview |
| slider (volume) | 3px track, no knob → 10px knob appears |
| tab | `icon` ink → `text` ink; selected: `fillHover` + accent underline |

Focus ring: 2px `accent` at 0.8, outset 2px, only for keyboard focus.

---

## 6. Icons

Inline SVG files in `assets/icons/` (Lucide, ISC license; include `LICENSE`), `viewBox="0 0 24 24"`, `fill="none"`, `stroke="currentColor"` replaced at load (or tinted via `ColorOverlay`/`MultiEffect`), **stroke-width 1.5**, round caps & joins. Render at 16 (chrome/rows), 14 (fields), 12 (chevrons/checks in rows). Monodrive uses Hugeicons at 1.75; Lumen goes to 1.5 for a slightly thinner read at 16px.

| Purpose | Lucide name |
|---|---|
| Play / Pause | `play`, `pause` |
| Prev / Next | `skip-back`, `skip-forward` |
| Seek ±10s | `rotate-ccw`, `rotate-cw` (or `undo-2`/`redo-2`) |
| Stop | `square` |
| Volume | `volume`, `volume-1`, `volume-2`, `volume-x` |
| Speed | `gauge` |
| Subtitles | `captions`, `captions-off` |
| Audio track | `audio-lines` |
| Playlist | `list-video` |
| Settings | `settings-2` |
| Sliders / video adjust | `sliders-horizontal` |
| Equalizer | `audio-waveform` (or `sliders-vertical`) |
| Info | `info` |
| Video panel | `monitor-play` |
| Tracks panel | `layers` |
| Fullscreen | `maximize`, `minimize` |
| Picture-in-picture / compact | `picture-in-picture-2` |
| Side panel toggle | `panel-right`, `panel-right-close` |
| Open file / folder | `file-video`, `folder-open` |
| Open URL | `link` |
| Drop zone | `circle-plus` (or `import`) |
| Recent | `history` |
| Search / palette | `search`, `command` |
| Keyboard | `keyboard` |
| Screenshot | `camera` |
| Loop / repeat | `repeat`, `repeat-1` |
| Shuffle | `shuffle` |
| Chapters | `bookmark` |
| Add / Remove / Close | `plus`, `minus`, `x` |
| Check / chevrons | `check`, `chevron-right`, `chevron-down`, `chevron-left` |
| Drag handle | `grip-vertical` |
| Crop / rotate / flip | `crop`, `rotate-cw-square`, `flip-horizontal-2` |
| Aspect | `ratio` |
| Pin on top | `pin` |
| Music file | `music` |
| Error / warning | `circle-alert`, `triangle-alert` |
| Trash | `trash-2` |

---

## 7. Do / don't (carried over from Monodrive)
- Don't hand-pick greys: use `ink(alpha)` from the table. Text never below 0.65 except disabled.
- Don't pick radii by eye: `radius`, `radiusThumb`, `radiusRound` only.
- Don't use accent for decoration, errors, or hover. Errors are `danger`.
- Don't add a second shadow recipe.
- Don't let highlights touch: 2px row gap.
- Don't crowd the top overlay: title + 3 buttons. Everything else lives in the control bar, panel, palette or context menu.
- Every icon-only button has a tooltip with its shortcut.
- One-off font sizes are bugs: 11/12/13/14/22 only.
