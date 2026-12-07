#!/usr/bin/env python3
"""Automated demo runner and video/GIF exporter for Mime Notes.

Usage:
    # 1. Run live on screen (watch or record with Spectacle / OBS):
    python3 demo.py
    python3 demo.py --delay 3

    # 2. Export a polished MP4 or GIF directly via ffmpeg:
    python3 demo.py --record demo.mp4
    python3 demo.py --record demo.gif --fps 24
    python3 demo.py --record demo.mp4 --no-overlay --no-backdrop
"""

from __future__ import annotations

import argparse
import io
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Any

try:
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
except ImportError:
    Image = None  # Only required for --record mode


REPO_ROOT = Path(__file__).resolve().parent
DEFAULT_BINARY = REPO_ROOT / "mimenotes"
DEFAULT_LOGO = REPO_ROOT / "mimenotes.svg"


@dataclass(frozen=True)
class ThemeStyle:
    name: str
    label: str
    subtitle: str
    bg_top: tuple[int, int, int]
    bg_bottom: tuple[int, int, int]
    accent: tuple[int, int, int]
    pill_bg: tuple[int, int, int, int]
    pill_border: tuple[int, int, int, int]
    text_primary: tuple[int, int, int]
    text_muted: tuple[int, int, int]
    keycap_bg: tuple[int, int, int, int]
    keycap_border: tuple[int, int, int, int]
    window_border: tuple[int, int, int, int]


THEME_STYLES: dict[str, ThemeStyle] = {
    "default": ThemeStyle(
        name="default",
        label="default",
        subtitle="Dark · Inter",
        bg_top=(18, 22, 20),
        bg_bottom=(28, 36, 32),
        accent=(170, 255, 228),
        pill_bg=(33, 38, 35, 225),
        pill_border=(170, 255, 228, 70),
        text_primary=(244, 248, 246),
        text_muted=(162, 174, 168),
        keycap_bg=(44, 52, 48, 240),
        keycap_border=(170, 255, 228, 120),
        window_border=(255, 255, 255, 28),
    ),
    "monospace-dark": ThemeStyle(
        name="monospace-dark",
        label="monospace-dark",
        subtitle="Monokai · JetBrainsMono",
        bg_top=(15, 17, 21),
        bg_bottom=(26, 30, 38),
        accent=(166, 226, 46),
        pill_bg=(29, 32, 36, 225),
        pill_border=(166, 226, 46, 80),
        text_primary=(248, 248, 242),
        text_muted=(162, 168, 176),
        keycap_bg=(42, 46, 52, 240),
        keycap_border=(166, 226, 46, 130),
        window_border=(255, 255, 255, 28),
    ),
    "paper-light": ThemeStyle(
        name="paper-light",
        label="paper-light",
        subtitle="Warm Paper · Inter",
        bg_top=(219, 212, 200),
        bg_bottom=(236, 231, 221),
        accent=(74, 124, 89),
        pill_bg=(247, 244, 238, 235),
        pill_border=(74, 124, 89, 95),
        text_primary=(35, 35, 35),
        text_muted=(108, 102, 92),
        keycap_bg=(255, 253, 249, 245),
        keycap_border=(74, 124, 89, 135),
        window_border=(35, 35, 35, 32),
    ),
}


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def lerp_color(
    c1: tuple[int, ...], c2: tuple[int, ...], t: float
) -> tuple[int, ...]:
    return tuple(int(round(lerp(a, b, t))) for a, b in zip(c1, c2))


def ease_out_cubic(t: float) -> float:
    t = max(0.0, min(1.0, t))
    return 1.0 - (1.0 - t) ** 3


def resolve_font_path(pattern: str, fallback: str) -> str:
    try:
        out = subprocess.check_output(
            ["fc-match", "-f", "%{file}\n", pattern],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()
        if out and os.path.exists(out):
            return out
    except Exception:
        pass
    return fallback


def render_svg_logo(svg_path: Path, size_px: int) -> Image.Image | None:
    """Rasterize mimenotes.svg to an RGBA PIL Image at the requested square size."""
    if Image is None or not svg_path.exists():
        return None
    if shutil.which("rsvg-convert"):
        try:
            png_bytes = subprocess.check_output(
                ["rsvg-convert", "-w", str(size_px), "-h", str(size_px), str(svg_path)],
                stderr=subprocess.DEVNULL,
            )
            return Image.open(io.BytesIO(png_bytes)).convert("RGBA")
        except Exception:
            pass
    try:
        from PySide6.QtCore import QBuffer, QIODevice
        from PySide6.QtGui import QImage, QPainter
        from PySide6.QtSvg import QSvgRenderer

        renderer = QSvgRenderer(str(svg_path))
        if renderer.isValid():
            qimg = QImage(size_px, size_px, QImage.Format.Format_RGBA8888)
            qimg.fill(0)
            painter = QPainter(qimg)
            renderer.render(painter)
            painter.end()
            buf = QBuffer()
            buf.open(QIODevice.OpenModeFlag.WriteOnly)
            qimg.save(buf, "PNG")
            return Image.open(io.BytesIO(bytes(buf.data()))).convert("RGBA")
    except Exception:
        pass
    return None


class FrameCompositor:
    """Composites raw Mime Notes frames onto a studio backdrop with shortcut HUD."""

    def __init__(
        self,
        app_w: int,
        app_h: int,
        scale: int = 2,
        backdrop: bool = True,
        overlay: bool = True,
        initial_theme: str = "default",
        logo_path: Path = DEFAULT_LOGO,
    ) -> None:
        self.app_w = app_w
        self.app_h = app_h
        self.scale = scale
        self.backdrop = backdrop
        self.overlay = overlay

        if backdrop:
            pad_x = 116 * scale // 2
            pad_top = (112 if overlay else 64) * scale // 2
            pad_bottom = (108 if overlay else 64) * scale // 2
        else:
            pad_x = 0
            pad_top = 0
            pad_bottom = 0

        # Ensure even canvas dimensions for H.264 yuv420p compatibility
        self.canvas_w = (app_w + pad_x * 2 + 1) & ~1
        self.canvas_h = (app_h + pad_top + pad_bottom + 1) & ~1
        self.win_x = (self.canvas_w - app_w) // 2
        self.win_y = pad_top
        self.corner_radius = 14 * scale

        # Fonts
        sans_reg = resolve_font_path("Inter", "/usr/share/fonts/noto/NotoSans-Regular.ttf")
        sans_bold = resolve_font_path(
            "Inter:weight=semibold", "/usr/share/fonts/noto/NotoSans-Bold.ttf"
        )
        mono_bold = resolve_font_path(
            "JetBrainsMono Nerd Font:weight=semibold",
            "/usr/share/fonts/TTF/JetBrainsMonoNerdFont-Regular.ttf",
        )
        self.font_brand = ImageFont.truetype(sans_bold, max(12, int(14 * scale)))
        self.font_section = ImageFont.truetype(sans_reg, max(10, int(11.5 * scale)))
        self.font_pill = ImageFont.truetype(sans_bold, max(11, int(12.5 * scale)))
        self.font_sub = ImageFont.truetype(sans_reg, max(10, int(11.5 * scale)))
        self.font_key = ImageFont.truetype(mono_bold, max(11, int(13 * scale)))
        self.font_hud = ImageFont.truetype(sans_bold, max(12, int(13.5 * scale)))

        # Rasterized brand logo for top-left header lockup (28px logical)
        self.logo_size = 28 * scale
        self._logo_img = render_svg_logo(logo_path, self.logo_size)
        self._logo_watermark = (
            render_svg_logo(logo_path, 22 * scale) if not backdrop else None
        )

        # Precompute rounded-window mask and soft drop shadow
        self._round_mask = self._make_round_mask(app_w, app_h, self.corner_radius)
        self._shadow_layer = self._make_shadow_layer()
        self._bg_cache: dict[tuple[tuple[int, int, int], tuple[int, int, int]], Image.Image] = {}

        # Dynamic HUD & theme transition state
        self.prev_theme = THEME_STYLES.get(initial_theme, THEME_STYLES["default"])
        self.curr_theme = self.prev_theme
        self.theme_change_t = -10.0
        self.section_title = "Mime Notes"
        self.hud_keys: list[str] = []
        self.hud_label = ""
        self.hud_start_t = -10.0
        self.hud_end_t = -10.0

    def _make_round_mask(self, w: int, h: int, radius: int) -> Image.Image:
        # Supersample 2x for silky anti-aliased rounded corners
        mask = Image.new("L", (w * 2, h * 2), 0)
        d = ImageDraw.Draw(mask)
        d.rounded_rectangle((0, 0, w * 2 - 1, h * 2 - 1), radius=radius * 2, fill=255)
        return mask.resize((w, h), Image.Resampling.LANCZOS)

    def _make_shadow_layer(self) -> Image.Image:
        layer = Image.new("RGBA", (self.canvas_w, self.canvas_h), (0, 0, 0, 0))
        if not self.backdrop:
            return layer
        d = ImageDraw.Draw(layer)
        off_y = 14 * self.scale
        spread = 4 * self.scale
        d.rounded_rectangle(
            (
                self.win_x - spread,
                self.win_y + off_y - spread,
                self.win_x + self.app_w + spread,
                self.win_y + self.app_h + off_y + spread,
            ),
            radius=self.corner_radius + spread,
            fill=(0, 0, 0, 125),
        )
        return layer.filter(ImageFilter.GaussianBlur(radius=24 * self.scale))

    def _get_gradient_bg(
        self, top: tuple[int, int, int], bottom: tuple[int, int, int]
    ) -> Image.Image:
        key = (top, bottom)
        cached = self._bg_cache.get(key)
        if cached is not None:
            return cached
        # Generate vertical gradient via 1px strip stretched horizontally (fast!)
        strip = Image.new("RGBA", (1, self.canvas_h))
        px = strip.load()
        h_minus = max(1, self.canvas_h - 1)
        for y in range(self.canvas_h):
            t = y / h_minus
            r, g, b = lerp_color(top, bottom, t)
            px[0, y] = (r, g, b, 255)
        bg = strip.resize((self.canvas_w, self.canvas_h), Image.Resampling.BILINEAR)
        if len(self._bg_cache) > 48:
            self._bg_cache.clear()
        self._bg_cache[key] = bg
        return bg

    def set_theme(self, theme_name: str, now: float) -> None:
        self.prev_theme = self._blended_theme(now)
        self.curr_theme = THEME_STYLES.get(theme_name, THEME_STYLES["default"])
        self.theme_change_t = now

    def set_section(self, title: str) -> None:
        self.section_title = title

    def show_hud(self, keys: list[str], label: str, now: float, duration: float = 2.1) -> None:
        self.hud_keys = keys
        self.hud_label = label
        self.hud_start_t = now
        self.hud_end_t = now + duration

    def _blended_theme(self, now: float) -> ThemeStyle:
        dt = now - self.theme_change_t
        if dt >= 0.35 or dt < 0:
            return self.curr_theme
        t = ease_out_cubic(dt / 0.35)
        a, b = self.prev_theme, self.curr_theme
        return ThemeStyle(
            name=b.name,
            label=b.label,
            subtitle=b.subtitle,
            bg_top=lerp_color(a.bg_top, b.bg_top, t),  # type: ignore[arg-type]
            bg_bottom=lerp_color(a.bg_bottom, b.bg_bottom, t),  # type: ignore[arg-type]
            accent=lerp_color(a.accent, b.accent, t),  # type: ignore[arg-type]
            pill_bg=lerp_color(a.pill_bg, b.pill_bg, t),  # type: ignore[arg-type]
            pill_border=lerp_color(a.pill_border, b.pill_border, t),  # type: ignore[arg-type]
            text_primary=lerp_color(a.text_primary, b.text_primary, t),  # type: ignore[arg-type]
            text_muted=lerp_color(a.text_muted, b.text_muted, t),  # type: ignore[arg-type]
            keycap_bg=lerp_color(a.keycap_bg, b.keycap_bg, t),  # type: ignore[arg-type]
            keycap_border=lerp_color(a.keycap_border, b.keycap_border, t),  # type: ignore[arg-type]
            window_border=lerp_color(a.window_border, b.window_border, t),  # type: ignore[arg-type]
        )

    def compose(self, app_rgba: bytes, now: float) -> bytes:
        win_img = Image.frombytes("RGBA", (self.app_w, self.app_h), app_rgba)

        if not self.backdrop:
            if not self.overlay:
                return win_img.convert("RGB").tobytes()
            canvas = win_img.copy()
            theme = self._blended_theme(now)
            self._draw_corner_watermark(canvas, theme)
            self._draw_hud_overlay(canvas, theme, now, inside_window=True)
            return canvas.convert("RGB").tobytes()

        theme = self._blended_theme(now)
        canvas = self._get_gradient_bg(theme.bg_top, theme.bg_bottom).copy()
        canvas.alpha_composite(self._shadow_layer)

        # Paste rounded window
        rounded_win = Image.new("RGBA", (self.app_w, self.app_h), (0, 0, 0, 0))
        rounded_win.paste(win_img, (0, 0), self._round_mask)
        canvas.alpha_composite(rounded_win, (self.win_x, self.win_y))

        # Crisp hairline border around the window
        border_overlay = Image.new("RGBA", (self.canvas_w, self.canvas_h), (0, 0, 0, 0))
        bd = ImageDraw.Draw(border_overlay)
        bd.rounded_rectangle(
            (
                self.win_x,
                self.win_y,
                self.win_x + self.app_w - 1,
                self.win_y + self.app_h - 1,
            ),
            radius=self.corner_radius,
            outline=theme.window_border,
            width=max(1, self.scale),
        )
        canvas.alpha_composite(border_overlay)

        if self.overlay:
            self._draw_header_overlay(canvas, theme, now)
            self._draw_hud_overlay(canvas, theme, now, inside_window=False)

        return canvas.convert("RGB").tobytes()

    def _draw_corner_watermark(self, canvas: Image.Image, theme: ThemeStyle) -> None:
        """Subtle brand watermark inside raw window when --no-backdrop is used."""
        if self._logo_watermark is None:
            return
        overlay = Image.new("RGBA", (self.canvas_w, self.canvas_h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        s = self.scale
        icon = self._logo_watermark.copy()
        r, g, b, a = icon.split()
        a = a.point(lambda v: int(v * 0.65))
        icon = Image.merge("RGBA", (r, g, b, a))

        label = "Mime Notes"
        lb = d.textbbox((0, 0), label, font=self.font_sub)
        lw, lh = lb[2] - lb[0], lb[3] - lb[1]
        gap = 6 * s
        total_w = icon.width + gap + lw
        x = self.canvas_w - total_w - 20 * s
        y = self.canvas_h - max(icon.height, lh) - 46 * s
        overlay.alpha_composite(icon, (x, y))
        d.text(
            (x + icon.width + gap, y + (icon.height - lh) // 2 - lb[1]),
            label,
            font=self.font_sub,
            fill=(*theme.text_muted, 155),
        )
        canvas.alpha_composite(overlay)

    def _draw_header_overlay(
        self, canvas: Image.Image, theme: ThemeStyle, now: float
    ) -> None:
        overlay = Image.new("RGBA", (self.canvas_w, self.canvas_h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        s = self.scale
        bar_cy = self.win_y // 2

        # Left: App logo + stacked "Mime Notes" / active chapter subtitle
        cur_x = self.win_x + 2 * s
        if self._logo_img is not None:
            lx = cur_x
            ly = bar_cy - self.logo_size // 2
            logo_radius = int(round(self.logo_size * (20.0 / 89.0)))
            # Subtle shadow + crisp hairline border so the dark tile stands out on all themes
            d.rounded_rectangle(
                (lx, ly + 2 * s, lx + self.logo_size, ly + self.logo_size + 2 * s),
                radius=logo_radius,
                fill=(0, 0, 0, 70),
            )
            overlay.alpha_composite(self._logo_img, (lx, ly))
            d.rounded_rectangle(
                (lx, ly, lx + self.logo_size - 1, ly + self.logo_size - 1),
                radius=logo_radius,
                outline=(*theme.window_border[:3], min(255, theme.window_border[3] + 28)),
                width=max(1, s),
            )
            cur_x = lx + self.logo_size + 10 * s

        brand_text = "Mime Notes"
        bb = d.textbbox((0, 0), brand_text, font=self.font_brand)
        bh = bb[3] - bb[1]
        sb = d.textbbox((0, 0), self.section_title, font=self.font_section)
        sh = sb[3] - sb[1]
        line_gap = 2 * s
        stack_h = bh + line_gap + sh
        top_y = bar_cy - stack_h // 2

        d.text(
            (cur_x - bb[0], top_y - bb[1]),
            brand_text,
            font=self.font_brand,
            fill=(*theme.text_primary, 245),
        )
        d.text(
            (cur_x - sb[0], top_y + bh + line_gap - sb[1]),
            self.section_title,
            font=self.font_section,
            fill=(*theme.text_muted, 215),
        )

        # Right: Active theme pill
        dot_r = 4 * s
        gap = 7 * s
        pad_x = 12 * s
        pad_y = 6 * s
        theme_text = f"Theme: {theme.label}"
        sub_text = f"  ·  {theme.subtitle}"

        b1 = d.textbbox((0, 0), theme_text, font=self.font_pill)
        b2 = d.textbbox((0, 0), sub_text, font=self.font_sub)
        w1, h1 = b1[2] - b1[0], b1[3] - b1[1]
        w2, h2 = b2[2] - b2[0], b2[3] - b2[1]

        pill_w = pad_x * 2 + dot_r * 2 + gap + w1 + w2
        pill_h = max(h1, h2) + pad_y * 2
        px1 = self.win_x + self.app_w - pill_w
        py1 = bar_cy - pill_h // 2

        # Highlight border briefly right after theme switch
        flash = max(0.0, 1.0 - max(0.0, now - self.theme_change_t) / 0.8)
        border_alpha = int(min(255, theme.pill_border[3] + flash * 140))
        border_col = (*theme.accent, border_alpha)

        d.rounded_rectangle(
            (px1, py1, px1 + pill_w, py1 + pill_h),
            radius=pill_h // 2,
            fill=theme.pill_bg,
            outline=border_col,
            width=max(1, s),
        )

        # Accent status dot
        dx = px1 + pad_x + dot_r
        dy = py1 + pill_h // 2
        d.ellipse(
            (dx - dot_r, dy - dot_r, dx + dot_r, dy + dot_r),
            fill=(*theme.accent, 255),
        )

        tx = dx + dot_r + gap
        d.text(
            (tx, dy - h1 // 2 - b1[1]),
            theme_text,
            font=self.font_pill,
            fill=(*theme.text_primary, 245),
        )
        d.text(
            (tx + w1, dy - h2 // 2 - b2[1]),
            sub_text,
            font=self.font_sub,
            fill=(*theme.text_muted, 220),
        )

        canvas.alpha_composite(overlay)

    def _draw_hud_overlay(
        self,
        canvas: Image.Image,
        theme: ThemeStyle,
        now: float,
        inside_window: bool,
    ) -> None:
        if not self.hud_label and not self.hud_keys:
            return
        if now < self.hud_start_t or now > self.hud_end_t:
            return

        # Smooth fade-in (0.14s) and fade-out (0.28s)
        fade_in = min(1.0, (now - self.hud_start_t) / 0.14)
        fade_out = min(1.0, (self.hud_end_t - now) / 0.28)
        alpha = ease_out_cubic(min(fade_in, fade_out))
        if alpha <= 0.01:
            return

        overlay = Image.new("RGBA", (self.canvas_w, self.canvas_h), (0, 0, 0, 0))
        d = ImageDraw.Draw(overlay)
        s = self.scale

        key_pad_x = 9 * s
        key_pad_y = 5 * s
        plus_gap = 6 * s
        section_gap = 12 * s
        outer_pad_x = 14 * s
        outer_pad_y = 8 * s

        # Measure keycaps
        key_boxes: list[tuple[str, int, int, tuple[int, int, int, int]]] = []
        plus_bb = d.textbbox((0, 0), "+", font=self.font_sub)
        plus_w = plus_bb[2] - plus_bb[0]
        plus_h = plus_bb[3] - plus_bb[1]

        keys_total_w = 0
        max_cap_h = 0
        for idx, k in enumerate(self.hud_keys):
            bb = d.textbbox((0, 0), k, font=self.font_key)
            tw, th = bb[2] - bb[0], bb[3] - bb[1]
            cw = max(tw + key_pad_x * 2, 24 * s)
            ch = th + key_pad_y * 2
            key_boxes.append((k, cw, ch, bb))
            keys_total_w += cw
            if idx < len(self.hud_keys) - 1:
                keys_total_w += plus_gap * 2 + plus_w
            max_cap_h = max(max_cap_h, ch)

        lbl_bb = d.textbbox((0, 0), self.hud_label, font=self.font_hud)
        lbl_w = lbl_bb[2] - lbl_bb[0]
        lbl_h = lbl_bb[3] - lbl_bb[1]

        inner_w = keys_total_w + (section_gap if self.hud_keys and self.hud_label else 0) + lbl_w
        inner_h = max(max_cap_h, lbl_h)
        pill_w = inner_w + outer_pad_x * 2
        pill_h = inner_h + outer_pad_y * 2

        if inside_window:
            cy = self.canvas_h - pill_h // 2 - 42 * s
        else:
            bottom_space = self.canvas_h - (self.win_y + self.app_h)
            cy = self.win_y + self.app_h + bottom_space // 2

        # Subtle upward slide on entry
        slide_y = int(round((1.0 - ease_out_cubic(fade_in)) * 6 * s))
        px1 = (self.canvas_w - pill_w) // 2
        py1 = cy - pill_h // 2 + slide_y

        def a_col(rgba: tuple[int, ...], mult: float = alpha) -> tuple[int, int, int, int]:
            base_a = rgba[3] if len(rgba) == 4 else 255
            return (rgba[0], rgba[1], rgba[2], int(round(base_a * mult)))

        d.rounded_rectangle(
            (px1, py1, px1 + pill_w, py1 + pill_h),
            radius=12 * s,
            fill=a_col(theme.pill_bg),
            outline=a_col(theme.pill_border),
            width=max(1, s),
        )

        cur_x = px1 + outer_pad_x
        mid_y = py1 + pill_h // 2
        for idx, (k, cw, ch, bb) in enumerate(key_boxes):
            ky1 = mid_y - ch // 2
            d.rounded_rectangle(
                (cur_x, ky1, cur_x + cw, ky1 + ch),
                radius=6 * s,
                fill=a_col(theme.keycap_bg),
                outline=a_col(theme.keycap_border),
                width=max(1, s),
            )
            tw = bb[2] - bb[0]
            th = bb[3] - bb[1]
            d.text(
                (cur_x + (cw - tw) // 2 - bb[0], mid_y - th // 2 - bb[1]),
                k,
                font=self.font_key,
                fill=a_col((*theme.accent, 255)),
            )
            cur_x += cw
            if idx < len(key_boxes) - 1:
                cur_x += plus_gap
                d.text(
                    (cur_x - plus_bb[0], mid_y - plus_h // 2 - plus_bb[1]),
                    "+",
                    font=self.font_sub,
                    fill=a_col((*theme.text_muted, 210)),
                )
                cur_x += plus_w + plus_gap

        if self.hud_keys and self.hud_label:
            cur_x += section_gap

        if self.hud_label:
            d.text(
                (cur_x - lbl_bb[0], mid_y - lbl_h // 2 - lbl_bb[1]),
                self.hud_label,
                font=self.font_hud,
                fill=a_col((*theme.text_primary, 245)),
            )

        canvas.alpha_composite(overlay)


class MimeNotesController:
    """Drives a Mime Notes instance over stdin/stdout --control JSONL protocol."""

    def __init__(
        self,
        binary: Path,
        notes_dir: Path,
        config_path: Path,
        theme: str = "default",
        headless: bool = False,
        scale: int = 2,
        record_path: Path | None = None,
        fps: int = 30,
        backdrop: bool = True,
        overlay: bool = True,
        speed: float = 1.0,
    ) -> None:
        self.binary = binary
        self.notes_dir = notes_dir
        self.config_path = config_path
        self.theme = theme
        self.headless = headless
        self.scale = scale
        self.record_path = record_path
        self.fps = fps
        self.backdrop = backdrop
        self.overlay = overlay
        self.speed = max(0.25, speed)

        self.proc: subprocess.Popen[bytes] | None = None
        self.ffmpeg_proc: subprocess.Popen[bytes] | None = None
        self.compositor: FrameCompositor | None = None
        self.frame_interval = 1.0 / fps
        self.t_start = 0.0
        self.next_frame_t = 0.0
        self.frames_written = 0

    def start(self) -> None:
        env = os.environ.copy()
        if self.headless:
            env["QT_QPA_PLATFORM"] = "offscreen"
        if self.record_path is not None:
            env["QT_SCALE_FACTOR"] = str(self.scale)

        cmd = [
            str(self.binary),
            "--dir",
            str(self.notes_dir),
            "--config",
            str(self.config_path),
            "--theme",
            self.theme,
            "--control",
        ]
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            env=env,
        )
        resp, _ = self._send({"cmd": "ping"})
        if not resp.get("ok"):
            raise RuntimeError(f"Failed to connect to mimenotes --control: {resp}")

        self.t_start = time.monotonic()
        self.next_frame_t = self.t_start

        if self.record_path is not None:
            if Image is None:
                raise RuntimeError("Pillow (PIL) is required for --record mode.")
            grab_resp, _ = self._send({"cmd": "grab"})
            self.compositor = FrameCompositor(
                app_w=int(grab_resp["w"]),
                app_h=int(grab_resp["h"]),
                scale=self.scale,
                backdrop=self.backdrop,
                overlay=self.overlay,
                initial_theme=self.theme,
            )
            self._start_ffmpeg(self.compositor.canvas_w, self.compositor.canvas_h)

    def _start_ffmpeg(self, width: int, height: int) -> None:
        assert self.record_path is not None
        ext = self.record_path.suffix.lower()
        out = str(self.record_path)

        if ext == ".gif":
            vf = (
                f"fps={self.fps},"
                "split[s0][s1];"
                "[s0]palettegen=max_colors=192:stats_mode=diff[p];"
                "[s1][p]paletteuse=dither=bayer:bayer_scale=3"
            )
            ff_cmd = [
                "ffmpeg",
                "-y",
                "-f",
                "rawvideo",
                "-pix_fmt",
                "rgb24",
                "-s",
                f"{width}x{height}",
                "-r",
                str(self.fps),
                "-i",
                "pipe:0",
                "-vf",
                vf,
                out,
            ]
        else:
            ff_cmd = [
                "ffmpeg",
                "-y",
                "-f",
                "rawvideo",
                "-pix_fmt",
                "rgb24",
                "-s",
                f"{width}x{height}",
                "-r",
                str(self.fps),
                "-i",
                "pipe:0",
                "-c:v",
                "libx264",
                "-preset",
                "medium",
                "-crf",
                "16",
                "-pix_fmt",
                "yuv420p",
                "-movflags",
                "+faststart",
                out,
            ]

        self.ffmpeg_proc = subprocess.Popen(
            ff_cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )

    def _send(self, payload: dict[str, Any]) -> tuple[dict[str, Any], bytes]:
        assert self.proc is not None and self.proc.stdin and self.proc.stdout
        raw = (json.dumps(payload) + "\n").encode("utf-8")
        self.proc.stdin.write(raw)
        self.proc.stdin.flush()
        header_line = self.proc.stdout.readline()
        if not header_line:
            raise RuntimeError("mimenotes exited unexpectedly")
        resp = json.loads(header_line.decode("utf-8"))
        blob = b""
        n_bytes = int(resp.get("bytes", 0))
        if n_bytes > 0:
            chunks: list[bytes] = []
            remaining = n_bytes
            while remaining > 0:
                chunk = self.proc.stdout.read(remaining)
                if not chunk:
                    raise RuntimeError("Truncated frame from mimenotes")
                chunks.append(chunk)
                remaining -= len(chunk)
            blob = b"".join(chunks)
        return resp, blob

    def _now(self) -> float:
        return time.monotonic() - self.t_start

    def _pump_frame_if_due(self) -> None:
        if self.record_path is None or self.compositor is None or self.ffmpeg_proc is None:
            return
        now_mono = time.monotonic()
        if now_mono < self.next_frame_t:
            return
        resp, rgba = self._send({"cmd": "grab"})
        if not resp.get("ok"):
            return
        # If a frame ran slightly late, duplicate it minimally to keep A/V cadence accurate
        video_t = self.frames_written * self.frame_interval
        rgb = self.compositor.compose(rgba, video_t)
        assert self.ffmpeg_proc.stdin is not None
        while self.next_frame_t <= now_mono:
            self.ffmpeg_proc.stdin.write(rgb)
            self.frames_written += 1
            self.next_frame_t += self.frame_interval

    def wait(self, seconds: float) -> None:
        duration = seconds / self.speed
        target = time.monotonic() + duration
        if self.record_path is None:
            time.sleep(max(0.0, duration))
            return
        while True:
            self._pump_frame_if_due()
            now = time.monotonic()
            if now >= target:
                break
            sleep_for = min(target - now, max(0.002, self.next_frame_t - now))
            if sleep_for > 0:
                time.sleep(sleep_for)

    def section(self, title: str) -> None:
        if self.compositor is not None:
            self.compositor.set_section(title)

    def hud(self, keys: list[str], label: str, duration: float = 2.0) -> None:
        if self.compositor is not None:
            video_t = self.frames_written * self.frame_interval
            self.compositor.show_hud(keys, label, video_t, duration / self.speed)

    def press(
        self,
        key: str = "",
        text: str = "",
        modifiers: list[str] | None = None,
        after: float = 0.04,
    ) -> None:
        cmd: dict[str, Any] = {"cmd": "key"}
        if key:
            cmd["key"] = key
        if text:
            cmd["text"] = text
        if modifiers:
            cmd["modifiers"] = modifiers
        self._send(cmd)
        if after > 0:
            self.wait(after)
        else:
            self._pump_frame_if_due()

    def type_text(self, text: str, cps: float = 19.0) -> None:
        base_delay = 1.0 / cps
        for i, ch in enumerate(text):
            if ch == "\n":
                self.press(key="Return", after=base_delay * 2.2)
                continue
            # Slight organic cadence: faster on spaces/letters, tiny beat on punctuation
            mult = 0.85 if ch == " " else (1.25 if ch in ",.;:—-" else 1.0)
            jitter = 0.92 + 0.16 * ((math.sin(i * 1.7) + 1.0) * 0.5)
            self.press(text=ch, after=base_delay * mult * jitter)

    def chord(self, keys: str, gap: float = 0.05, settle: float = 0.25) -> None:
        """Type a fast leader chord (e.g. 'jju', 'jjk', 'fft', 'ffr', '//')."""
        for idx, ch in enumerate(keys):
            # Keep chords well under the 350ms leader timeout even at slower speeds
            delay = min(gap, 0.08) if idx < len(keys) - 1 else settle
            self._send({"cmd": "key", "text": ch})
            if idx < len(keys) - 1:
                self.wait(delay)
            elif settle > 0:
                self.wait(settle)

    def click_task(self, text: str, index: int = 0, after: float = 0.45) -> None:
        self._send({"cmd": "click_task", "text": text, "index": index})
        if after > 0:
            self.wait(after)

    def set_theme(self, name: str, hold: float = 0.35) -> None:
        self._send({"cmd": "set_theme", "name": name})
        self.theme = name
        if self.compositor is not None:
            video_t = self.frames_written * self.frame_interval
            self.compositor.set_theme(name, video_t)
        if hold > 0:
            self.wait(hold)

    def close(self) -> None:
        if self.proc is not None:
            try:
                self._send({"cmd": "quit"})
            except Exception:
                pass
            if self.proc.stdin:
                try:
                    self.proc.stdin.close()
                except Exception:
                    pass
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
            self.proc = None

        if self.ffmpeg_proc is not None:
            if self.ffmpeg_proc.stdin:
                try:
                    self.ffmpeg_proc.stdin.close()
                except Exception:
                    pass
            stderr_out = b""
            if self.ffmpeg_proc.stderr:
                stderr_out = self.ffmpeg_proc.stderr.read()
            rc = self.ffmpeg_proc.wait(timeout=60)
            self.ffmpeg_proc = None
            if rc != 0:
                raise RuntimeError(
                    f"ffmpeg exited with code {rc}:\n{stderr_out.decode('utf-8', 'replace')}"
                )


def seed_demo_workspace(workspace: Path) -> tuple[Path, Path]:
    """Create an isolated empty notes dir and config.json (using per-theme accent colors)."""
    notes_dir = workspace / "notes"
    notes_dir.mkdir(parents=True, exist_ok=True)

    # Copy base config.json without active_tool_color so each theme shows its own signature accent
    base_cfg = json.loads((REPO_ROOT / "config.json").read_text(encoding="utf-8"))
    base_cfg.pop("active_tool_color", None)
    base_cfg["theme"] = "default"
    base_cfg["notes_dir"] = str(notes_dir)

    config_path = workspace / "config.json"
    config_path.write_text(json.dumps(base_cfg, indent=2), encoding="utf-8")

    # Symlink themes/ next to config.json so Mime Notes finds all themes cleanly
    themes_dst = workspace / "themes"
    if not themes_dst.exists():
        os.symlink(REPO_ROOT / "themes", themes_dst)

    return notes_dir, config_path


def seed_searchable_notes(notes_dir: Path) -> None:
    """Write extra notes into notes_dir right before Quick Search (//) so they aren't pre-opened as tabs."""
    (notes_dir / "2026-12-04_142000_Project Ideas.md").write_text(
        "# Project Ideas\n"
        "Native desktop utilities that start in **<100ms**.\n"
        "---\n"
        "- [x] Local-first `.md` storage\n"
        "- [x] Hot-reloading JSON themes\n"
        "- [ ] Keyboard-first quick capture\n",
        encoding="utf-8",
    )
    (notes_dir / "2026-12-05_093000_Release Notes.md").write_text(
        "## Release v1.3\n"
        "> Minimalist WYSIWYG Markdown built with C++17 & Qt6.\n"
        "- [x] Home-row formatting chords\n"
        "- [x] Line numbers toggle\n",
        encoding="utf-8",
    )


def run_demo_script(app: MimeNotesController) -> None:
    """Choreographed showcase of Mime Notes features and all 3 built-in styles."""

    # ── Scene 1: Live WYSIWYG Markdown (default dark theme) ──────────────────
    app.section("Live Markdown")
    app.wait(0.75)

    # Rename initial tab cleanly via ff + r
    app.hud(["ff", "r"], "Rename Tab", duration=1.8)
    app.chord("ffr", settle=0.22)
    app.type_text("Mime Notes", cps=19)
    app.press(key="Return", after=0.32)

    # Heading (# )
    app.hud(["#", "Space"], "Live Heading", duration=1.6)
    app.type_text("# Mime Notes", cps=20)
    app.press(key="Return", after=0.26)

    # Inline formatting (**bold**, *italic*, `code`, ==highlight==)
    app.hud(["**bold**", "*italic*", "`code`"], "Live Markdown", duration=2.6)
    app.type_text("Minimalist **WYSIWYG** *Markdown* & `code`.", cps=24)
    app.press(key="Return", after=0.3)

    # Auto divider (---)
    app.hud(["---"], "Auto Divider", duration=1.4)
    app.type_text("---", cps=14)
    app.wait(0.4)

    # Blockquote (> )
    app.hud([">", "Space"], "Blockquote", duration=1.8)
    app.type_text("> Fast, native Qt6 — ~31 MB RAM.", cps=24)
    app.press(key="Return", after=0.14)
    app.press(key="Return", after=0.24)

    # Interactive task checkboxes (- [ ])
    app.hud(["- [ ]"], "Task Checkboxes", duration=2.4)
    app.type_text("- [ ] Live Markdown & tasks", cps=25)
    app.press(key="Return", after=0.15)
    app.type_text("Fast home-row leader chords", cps=25)
    app.press(key="Return", after=0.15)
    app.type_text("Instant theme switching", cps=25)
    app.press(key="Return", after=0.14)
    app.press(key="Return", after=0.26)

    # Click the first two checkboxes
    app.hud(["Click"], "Toggle Tasks", duration=1.4)
    app.click_task("Live Markdown", after=0.32)
    app.click_task("Fast home-row", after=0.48)

    # ── Scene 2: Home-Row Colors & Multi-Color Highlighter (jj) ──────────────
    app.section("Colors & Highlighter (jj)")
    app.type_text("Palette: ", cps=24)

    app.hud(["jj", "k"], "Text Color 2", duration=1.0)
    app.chord("jjk", settle=0.1)
    app.type_text("Design", cps=22)
    app.chord("jjj", settle=0.05)
    app.type_text(" · ", cps=26)

    app.hud(["jj", "l"], "Text Color 3", duration=1.0)
    app.chord("jjl", settle=0.1)
    app.type_text("Build", cps=22)
    app.chord("jjj", settle=0.05)
    app.type_text(" · ", cps=26)

    app.hud(["jj", ";"], "Text Color 4", duration=1.1)
    app.chord("jj;", settle=0.1)
    app.type_text("Ship", cps=22)
    app.chord("jjj", settle=0.08)
    app.press(key="Return", after=0.28)

    # Highlighter mode (jj + u): swatches morph to squares, show all 3 colors + auto contrast
    app.type_text("Highlight: ", cps=23)
    app.hud(["jj", "u"], "Highlighter Mode (Square Swatches)", duration=1.8)
    app.chord("jju", settle=0.55)

    app.hud(["jj", "k"], "Pink Highlight · Auto-Contrast", duration=1.4)
    app.chord("jjk", settle=0.15)
    app.type_text(" Priority ", cps=22)
    app.chord("jju", settle=0.05)
    app.chord("jjj", settle=0.05)
    app.type_text(" ", cps=26)

    app.hud(["jj", "l"], "Yellow Highlight · Auto-Contrast", duration=1.4)
    app.chord("jju", settle=0.08)
    app.chord("jjl", settle=0.15)
    app.type_text(" Focus ", cps=22)
    app.chord("jju", settle=0.05)
    app.chord("jjj", settle=0.05)
    app.type_text(" ", cps=26)

    app.hud(["jj", ";"], "Mint Highlight · Auto-Contrast", duration=1.5)
    app.chord("jju", settle=0.08)
    app.chord("jj;", settle=0.15)
    app.type_text(" Ready ", cps=22)
    app.wait(0.35)

    app.hud(["jj", "h"], "Reset Formatting", duration=1.2)
    app.chord("jjh", settle=0.25)
    app.press(key="Return", after=0.22)

    # Also showcase live ==highlight== Markdown syntax!
    app.hud(["==text=="], "Live Markdown Highlight", duration=2.0)
    app.type_text("Or type ==spotlight== inline!", cps=22)
    app.wait(0.55)

    # ── Scene 3: Vim-Style Find & Replace (//) ───────────────────────────────
    app.section("Find & Replace (//)")
    app.hud(["//"], "Vim-Style Find", duration=2.0)
    app.chord("//", settle=0.45)

    app.hud(["/Fast*"], "Live Wildcard Highlight", duration=2.4)
    app.type_text("Fast*", cps=12)
    app.wait(0.85)
    app.press(key="Return", after=0.75)

    app.hud(["/Fast*/Instant"], "Wildcard Find & Replace", duration=2.6)
    app.type_text("/Instant", cps=13)
    app.wait(1.0)
    app.hud(["Enter"], "Replaced 2 Matches", duration=1.5)
    app.press(key="Return", after=0.9)

    # Toggle Line Numbers (jj + n) before theme showcase
    app.hud(["jj", "n"], "Toggle Line Numbers", duration=1.5)
    app.chord("jjn", settle=0.75)

    # ── Scene 4: Live Theme Showcase (all 3 built-in styles) ─────────────────
    app.section("Built-In Themes")
    app.hud(["themes/default.json"], "Default Dark · Inter", duration=1.5)
    app.wait(1.4)

    app.hud(["themes/monospace-dark.json"], "Monospace Dark · JetBrainsMono", duration=2.4)
    app.set_theme("monospace-dark", hold=2.4)

    app.hud(["themes/paper-light.json"], "Paper Light · Warm Studio", duration=2.4)
    app.set_theme("paper-light", hold=1.2)
    # Check off "Instant theme switching" while on Paper Light
    app.click_task("Instant theme", after=1.3)

    # Return to default dark theme and hide line numbers for minimal view
    app.set_theme("default", hold=0.5)
    app.chord("jjn", settle=0.35)

    # ── Scene 5: Tab Commands (ff), Local .md Storage & Quick Open (\\) ──────
    app.section("Local .md Files & Tabs")

    # Write background notes to disk now so Quick Open discovers them cleanly
    seed_searchable_notes(app.notes_dir)

    app.hud(["ff", "t"], "New Tab", duration=1.2)
    app.chord("fft", settle=0.3)

    app.hud(["ff", "r"], "Rename Tab", duration=1.4)
    app.chord("ffr", settle=0.2)
    app.type_text("Scratchpad", cps=21)
    app.press(key="Return", after=0.26)

    app.hud(["~/Documents/Mimenotes"], "Auto-Saved Local .md Files", duration=3.6)
    app.type_text("## Local-First Storage", cps=22)
    app.press(key="Return", after=0.18)
    app.type_text("Auto-saved as plain `.md` files on disk.", cps=24)
    app.press(key="Return", after=0.18)
    app.type_text("Zero cloud lock-in — your notes stay yours.", cps=24)
    app.wait(0.85)

    app.hud(["ff", "j"], "Previous Tab", duration=1.1)
    app.chord("ffj", settle=0.6)

    # Quick Open Overlay (\\)
    app.hud(["\\\\"], "Quick Open Local Notes", duration=2.5)
    app.chord("\\\\", settle=0.65)
    app.type_text("idea", cps=11)
    app.wait(0.85)
    app.hud(["Enter"], "Open Matching Note", duration=1.5)
    app.press(key="Return", after=1.2)

    # Switch back to main showcase note for a crisp final frame
    app.hud(["ff", "j"], "Back to Mime Notes", duration=1.4)
    app.chord("ffj", settle=0.25)
    app.chord("ffj", settle=1.6)


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(
        description="Automated demo runner & MP4/GIF recorder for Mime Notes."
    )
    p.add_argument(
        "--record",
        type=Path,
        default=None,
        help="Output video/GIF path (e.g. demo.mp4 or demo.gif). Omit to run live on screen.",
    )
    p.add_argument(
        "--binary",
        type=Path,
        default=DEFAULT_BINARY,
        help=f"Path to mimenotes binary (default: {DEFAULT_BINARY}).",
    )
    p.add_argument(
        "--fps",
        type=int,
        default=30,
        help="Frames per second when recording (default: 30).",
    )
    p.add_argument(
        "--scale",
        type=int,
        default=2,
        choices=[1, 2],
        help="HiDPI scale factor when recording (default: 2).",
    )
    p.add_argument(
        "--show",
        action="store_true",
        help="Keep the live desktop window visible even when using --record.",
    )
    p.add_argument(
        "--no-overlay",
        action="store_true",
        help="Disable the shortcut HUD and active theme pill in recorded video.",
    )
    p.add_argument(
        "--no-backdrop",
        action="store_true",
        help="Export only the raw app window without gradient backdrop or shadow.",
    )
    p.add_argument(
        "--delay",
        type=float,
        default=0.0,
        help="Seconds to pause after launching before typing starts (useful for live recording).",
    )
    p.add_argument(
        "--speed",
        type=float,
        default=1.0,
        help="Playback speed multiplier (e.g. 1.25 for snappier pacing, default: 1.0).",
    )
    p.add_argument(
        "--keep-open",
        action="store_true",
        help="In live mode, wait for Enter in terminal before closing Mime Notes.",
    )
    return p.parse_args()


def main() -> int:
    args = parse_args()
    if not args.binary.exists():
        print(f"Error: binary not found at {args.binary}. Run `make` first.", file=sys.stderr)
        return 1
    if args.record is not None and shutil.which("ffmpeg") is None:
        print("Error: ffmpeg is required for --record mode.", file=sys.stderr)
        return 1

    headless = args.record is not None and not args.show

    with tempfile.TemporaryDirectory(prefix="mimenotes-demo-") as tmp:
        workspace = Path(tmp)
        notes_dir, config_path = seed_demo_workspace(workspace)

        app = MimeNotesController(
            binary=args.binary,
            notes_dir=notes_dir,
            config_path=config_path,
            theme="default",
            headless=headless,
            scale=args.scale,
            record_path=args.record,
            fps=args.fps,
            backdrop=not args.no_backdrop,
            overlay=not args.no_overlay,
            speed=args.speed,
        )

        try:
            mode_desc = f"recording to {args.record}" if args.record else "live desktop window"
            print(f"Launching Mime Notes ({mode_desc})...")
            app.start()

            if args.delay > 0 and args.record is None:
                for sec in range(int(math.ceil(args.delay)), 0, -1):
                    print(f"Starting demo in {sec}...", flush=True)
                    time.sleep(1.0)

            t0 = time.monotonic()
            run_demo_script(app)
            elapsed = time.monotonic() - t0

            if args.keep_open and args.record is None:
                input("Demo finished. Press Enter to close Mime Notes...")

            app.close()
            if args.record is not None:
                size_kb = args.record.stat().st_size / 1024
                print(
                    f"Done! Saved {args.record} "
                    f"({app.frames_written} frames @ {args.fps}fps, "
                    f"{elapsed:.1f}s, {size_kb:.0f} KB)."
                )
            else:
                print(f"Live demo completed in {elapsed:.1f}s.")
            return 0
        except KeyboardInterrupt:
            print("\nInterrupted.", file=sys.stderr)
            app.close()
            return 130
        except Exception as exc:
            app.close()
            print(f"Error: {exc}", file=sys.stderr)
            return 1


if __name__ == "__main__":
    raise SystemExit(main())
