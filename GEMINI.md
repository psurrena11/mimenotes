# Mime Notes Project Guidelines

## Product Positioning & Documentation
- Always describe Mime Notes as a **Markdown notepad** (sitting between Vim and Obsidian), never as a "text editor" or code editor, across `README.md`, `mimenotes.desktop`, CLI help, and demos.
- Emphasize the color/highlighter system and local-first `.md` file storage early in copy and demos.
- Keep the `README.md` External Libraries & Dependencies section focused on runtime dependencies (`Qt 6`, C++17 stdlib, optional fonts); do not list `demo.py` tooling there.

## Shortcut & Editor Invariants
- Keep leader commands unified under **`jj`** (formatting, colors, highlighting, line numbers, and tabs: `jj+t`, `jj+r`, `jj+[`, `jj+]`). Do not add 2-letter chords that collide with common English words (such as `ff` in `coffee` / `office`).
- Keep `//` (and `Ctrl+F`) for Vim-style Find & Replace (with `*` wildcards) and `\\` for Quick Open.
- Whenever modifying the 4 lower-left toolbar buttons (`formatButtons_[0..3]`), also update the matching `jj + format_keys` (`a`, `s`, `d`, `f`) handlers, `pendingDeleteLineTimer_` / `pendingDeleteLineKey_` fallbacks, button tooltips, and `README.md` in the same change.
- Never call `mergeCurrentCharFormat` (including `applyTypingFormatToCursor()`) while `textCursor().hasSelection()` is true during cursor navigation; `Shift+Arrow` keys must strictly select text without altering font size or styles.
- In `tryConvertLiveMarkdown`, process trigger conversions like `---` dividers before any `isDividerBlock(blk)` early-return guard so typed trigger text is hidden and converted cleanly.

## Build, CI & Local Install
- Linux CI builds on **Ubuntu 24.04 (Qt 6.4)** while local development may use a newer Qt 6 version. Avoid Qt 6.5+ / 6.7+ only APIs (such as `QShortcutEvent(seq, QShortcut*)`) and stick to Qt 6.0+ compatible APIs.
- Remember that `make` only updates `./mimenotes`; if the user tests via their desktop launcher, run `make install` to update `~/.local/bin/mimenotes`, `~/.config/mimenotes/`, and `~/.local/share/applications/mimenotes.desktop`.
