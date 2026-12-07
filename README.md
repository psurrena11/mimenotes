# Mime Notes

**A fast, distraction-free Markdown notepad that sits right between Vim and Obsidian.**

Built as a focused Markdown notepad rather than a heavy code or text editor, Mime Notes pairs the speed and keyboard-first flow of Vim with the clean, live-formatted writing experience of Obsidian, without the Electron bloat or steep configuration curve. Written natively in C++17 and Qt6 for **Linux, macOS, and Android**, it uses around **~31 MB of memory** (roughly 8-20x lighter than Electron/web-based note apps), launches instantly, and saves every note automatically as a plain, portable `.md` file you own.

<p align="center">
  <img src="assets/demo.gif" alt="Mime Notes demo showcasing live Markdown, highlighting, Vim-style find and replace, themes, and local .md storage" width="600" />
</p>

## Why Mime Notes?

- **Write in Markdown, see it formatted live:** Headings, **bold**, *italic*, ~~strikethrough~~, `` `inline code` ``, links, blockquotes, dividers, bullet lists, and clickable task checkboxes render smoothly as you type.
- **Keep your hands on the keyboard:** Quick home-row shortcuts (`jj` for formatting, colors, highlights, and tabs; `//` for Vim-style find & replace with `*` wildcards; and `\\` to jump to any note).
- **Rich color & highlighter mode:** Color-code text or flip into Highlighter Mode (`jj + u` or `==highlight==`) with automatic black/white text contrast so highlights stay readable in any theme.
- **Instant theme switching:** Switch between dark, monospace, and warm paper-light themes (or tweak JSON theme files and watch your notes update live).
- **Local-first & auto-saved:** Every note is stored as a plain, chronologically sorted `.md` file on your machine with automatic saving and non-destructive tab closing.

## Download

Grab the latest prebuilt binary for your platform from the **[GitHub Releases](https://github.com/psurrena11/mimenotes/releases/latest)** page:

| Platform | File | Notes |
| --- | --- | --- |
| **Linux (x64)** | `MimeNotes-Linux-x64.tar.gz` | Extract and run `./mimenotes` (requires Qt6 Widgets & SVG) |
| **macOS (Apple Silicon)** | `MimeNotes-macOS-arm64.dmg` | Open DMG and drag **Mime Notes** to Applications |
| **Android (arm64)** | `MimeNotes-Android-arm64.apk` | Sideload `.apk` directly on Android 8.0+ |

> **First launch notes**:
> - **macOS**: Prebuilt macOS releases are not currently Apple-notarized. Right-click **Mime Notes.app** → **Open** (or allow in System Settings → Privacy & Security).
> - **Android**: CI builds are self-signed per release, so uninstall any previous sideloaded version before installing a newer `.apk`.

## Features & Shortcuts

### Live WYSIWYG Markdown
Notes save directly as portable `.md` files (and `.txt` files render automatically too):
- **Inline styles**: `**bold**`, `*italic*`, `***bold italic***`, `~~strikethrough~~`, `` `code` ``, `[label](url)` (`Ctrl+Click` to open)
- **Headings & sizing**: Type `# `, `## `, `### ` at the start of a line (or use `Ctrl+=` / `Ctrl+-`; `Ctrl+0` resets to Normal `16px`)
- **Lists, checkboxes & blockquotes**: `- item` (or `jj + d`) renders a clean bullet list, `- [ ] task` / `- [x] done` (or `jj + f`) renders clickable checkboxes (both also available via the bottom-left toolbar icons), and `> quote` renders with a vertical accent bar
- **Dividers**: Typing `---` creates a clean full-width divider (press `Backspace` right after to remove it in one keystroke)
- **Colors & highlights**: `<span style="color:#HEX">...</span>`, `<mark style="background:#HEX;color:#HEX">...</mark>`, and inline `==highlight==`
- **Minimal footer toolbar**: Bottom-left **Bold**, **Italic**, **Bullet List**, and **Checkbox List** buttons (highlighting automatically when active) paired with 4 bottom-right color/highlighter swatches

### Home-Row Commands (`jj`): Formatting, Highlighting & Tabs
Type `jj` quickly, then press:
- `a` → Toggle **Bold**
- `s` → Toggle *Italic*
- `d` → Toggle **Bullet List** (`- item`)
- `dd` → **Delete Current Line** (requires `jj` leader first so normal words like `additional` type uninterrupted)
- `f` → Toggle **Checkbox List** (`- [ ] task`)
- `j`, `k`, `l`, `;` → Switch between the 4 theme color swatches
- `u` → Toggle **Highlighter Mode** (swatches turn from circles into squares; text automatically switches between `#000000` and `#FFFFFF` for WCAG contrast)
- `h` → **Reset** formatting (Normal `16px`, default color, no bold/italic/highlight)
- `n` → Toggle **Line Numbers**
- `t` (or `Ctrl+T`) → **New Tab**
- `r` (or `F2`) → **Rename Tab**
- `[` (or `Ctrl+Shift+Tab`) → **Previous Tab**
- `]` (or `Ctrl+Tab`) → **Next Tab**

### Find & Replace (`//`), Quick Open (`\\`), & Tab Shortcuts
- **Close / Reopen tabs**: `Ctrl+W` / `Ctrl+Shift+T` (closing a tab never deletes files from disk)
- **Vim-style Find & Replace (`//` or `Ctrl+F`)**:
  - `/term` → Live-highlights all matching instances in the current note (`Enter` / `Down` / `Up` / `Shift+Enter` to step through matches; smart-case)
  - `/needle/replacement` → Live-highlights all matches and presses `Enter` to replace every occurrence in place (preserving formatting, single `Ctrl+Z` undo step)
  - Supports `*` wildcards (`note*`, `*ing`, `Fast*Qt6`, `(*)`, `TODO: *`) as well as `\*` and `\/` escapes
- **Quick Open (`\\`)**:
  - Opens a fast search overlay to filter and open any `.md` or `.txt` note in your notes folder

### Local-First Auto-Save
Each new note is saved as `YYYY-MM-DD_HHMMSS_<Title>.md` in `Documents/Mimenotes/` (or your custom `notes_dir` / `--dir <path>`). The timestamp prefix stays hidden in the tab bar so tabs remain clean while your folder stays chronologically sorted. Notes save automatically 300ms after you stop typing and immediately on tab switch, rename, close, focus loss, or exit.

## Themes (`themes/*.json`)

Mime Notes ships with 3 built-in styles, and **hot-reloads** `config.json` and active theme JSON files as soon as you save them:

- [themes/default.json](themes/default.json): Dark theme (`#212421`, `Inter` `16px`, Pink / Yellow / Mint accents)
- [themes/monospace-dark.json](themes/monospace-dark.json): Dark monospace theme (`JetBrainsMono Nerd Font`, Monokai accents)
- [themes/paper-light.json](themes/paper-light.json): Warm light paper theme (`#F7F4EE`, `Inter` `16px`, Sage / Plum / Ocean accents)

Switch themes by editing `"theme"` in `config.json` or passing `--theme <name>`:

```bash
./mimenotes --theme monospace-dark
./mimenotes --theme paper-light
```

## Configuration (`config.json`)

Mime Notes looks for `config.json` in:
1. `--config <path>` (or `$MIMENOTES_CONFIG`)
2. `./config.json` (current directory or binary directory, for portable setups)
3. Your OS user config directory (auto-created on first launch):
   - **Linux**: `~/.config/mimenotes/config.json`
   - **macOS**: `~/Library/Application Support/mimenotes/config.json`
   - **Android**: App-private data directory (`AppDataLocation/config.json`, notes in `AppDataLocation/Mimenotes/`)
   - **Windows** *(source/CMake builds)*: `%LOCALAPPDATA%\mimenotes\config.json`

Example [config.json](config.json):

```json
{
  "theme": "default",
  "default_font_size": 16,
  "font_size_step": 4,
  "active_tool_color": "#AAFFE4",
  "notes_dir": "~/Documents/Mimenotes",
  "keybindings": {
    "new_tab": "jj+t",
    "new_tab_alt": "Ctrl+T",
    "close_tab": "Ctrl+W",
    "reopen_closed_tab": "Ctrl+Shift+T",
    "save": "Ctrl+S",
    "rename_tab": "jj+r",
    "rename_tab_alt": "F2",
    "next_tab": "jj+]",
    "next_tab_alt": "Ctrl+Tab",
    "prev_tab": "jj+[",
    "prev_tab_alt": "Ctrl+Shift+Tab",
    "zoom_in": "Ctrl+=",
    "zoom_out": "Ctrl+-",
    "zoom_reset": "Ctrl+0",
    "divider_trigger": "---",
    "delete_line_trigger": "dd",
    "delete_line_timeout_ms": 350,
    "search_trigger": "\\\\",
    "search_timeout_ms": 350,
    "find_replace_trigger": "//",
    "find_replace_timeout_ms": 350,
    "find_replace_alt": "Ctrl+F",
    "leader_trigger": "jj",
    "leader_timeout_ms": 350,
    "reset_format_key": "h",
    "highlight_mode_key": "u",
    "line_numbers_key": "n",
    "color_keys": ["j", "k", "l", ";"],
    "format_keys": ["a", "s", "d", "f"]
  }
}
```

## Automated Demo & Recording (`demo.py`)

This repo includes [demo.py](demo.py), a Python script that drives Mime Notes via its built-in `--control` flag to run a live walkthrough or export a polished MP4/GIF video (requires Python 3, Pillow, and `ffmpeg`):

```bash
# Run live on screen (e.g. to watch or capture with OBS/Spectacle):
python3 demo.py --delay 3

# Export directly to a high-DPI MP4 or GIF with shortcut overlay & branding:
python3 demo.py --record demo.mp4
python3 demo.py --record demo.gif --fps 24
```

## External Libraries & Dependencies

Mime Notes is intentionally minimal and has **only one external runtime dependency**:

### Application Runtime (`mimenotes`)
- **[Qt 6](https://www.qt.io/)** (`Qt6::Core`, `Qt6::Gui`, `Qt6::Widgets`, `Qt6::Svg`): Cross-platform native UI, rich-text document rendering, JSON config/theme parsing, file watching, and SVG icon rendering.
- **C++17 Standard Library**: Used for everything else (Markdown parsing/export, formatting, search/replace, and `--control` automation). There are no third-party Markdown parsers, JSON libraries, web engines, or telemetry SDKs.

### Optional Fonts (Recommended)
- **[Inter](https://rsms.me/inter/)**: Default UI and notepad font (`themes/default.json`, `themes/paper-light.json`).
- **[JetBrainsMono Nerd Font](https://www.nerdfonts.com/)**: Monospace theme and inline code font (`themes/monospace-dark.json`).
- *(If either font is not installed, Mime Notes falls back gracefully to your system sans-serif / monospace fonts.)*

### Optional Demo Recorder (`demo.py` only)
Not required to build or run Mime Notes:
- **Python 3** (standard library for live playback mode)
- **[Pillow (`PIL`)](https://python-pillow.org/)**: Frame compositing and shortcut HUD overlays (`--record` mode)
- **[FFmpeg](https://ffmpeg.org/)**: H.264 MP4 and GIF video encoding (`--record` mode)
- **[librsvg (`rsvg-convert`)](https://gitlab.gnome.org/GNOME/librsvg)** or **[PySide6 (`QtSvg`)](https://doc.qt.io/qtforpython-6/)**: Rasterizing `mimenotes.svg` for the brand header (`--record` mode; also used in CI to generate macOS `.icns` and Android launcher icons)

## Build & Install

### 1. Prerequisites

Ensure a C++17 compiler (`g++`), `make`, `pkg-config`, and Qt6 Widgets + Qt6 SVG development headers are installed:

- **Arch Linux**:
  ```bash
  sudo pacman -S base-devel qt6-base qt6-svg
  ```
- **Ubuntu / Debian**:
  ```bash
  sudo apt install build-essential pkg-config qt6-base-dev qt6-svg-dev
  ```
- **Fedora**:
  ```bash
  sudo dnf install gcc-c++ make pkgconf-pkg-config qt6-qtbase-devel qt6-qtsvg-devel
  ```

### 2. Build & Run Locally

**Linux (`make`)**:
```bash
git clone git@github.com:psurrena11/mimenotes.git
cd mimenotes
make
./mimenotes
```

**Cross-platform (`CMake`: Linux, macOS, Windows)**:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Prebuilt binaries for **Linux** (`.tar.gz`), **macOS** (`.dmg`), and **Android** (`.apk`) are automatically compiled by GitHub Actions ([.github/workflows/release.yml](.github/workflows/release.yml)) and published to **GitHub Releases** whenever a version tag (`v*`) is pushed:

```bash
git tag v1.0.0
git push origin v1.0.0
```

### 3. Install as a Desktop GUI Application

To install **Mime Notes** into your Linux desktop application launcher (so it appears in GNOME/KDE app menus, Rofi/Wofi, and docks with its icon):

```bash
make install
```

This installs:
- **Binary**: `~/.local/bin/mimenotes`
- **Desktop Entry**: `~/.local/share/applications/mimenotes.desktop`
- **App Icon**: `~/.local/share/icons/hicolor/scalable/apps/mimenotes.svg`
- **User Config & Themes**: `~/.config/mimenotes/config.json` and `~/.config/mimenotes/themes/`

To install system-wide (e.g. under `/usr/local`) instead of `~/.local`:

```bash
sudo make install PREFIX=/usr/local
```

### 4. Uninstall

```bash
make uninstall
```
