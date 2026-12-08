#!/usr/bin/env python3
"""Render charade's real ANSI example output into README PNG/GIF assets.

Requires Python 3, Pillow, wcwidth, and DejaVu Sans Mono. No terminal or network
is needed. The motion example emits an OSC frame marker after each real frame.
"""
import argparse
import copy
import io
import re
import subprocess
import unicodedata
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from wcwidth import wcwidth

try:
    import regex
except ImportError:
    regex = None

ROOT = Path(__file__).resolve().parents[1]
MARKER = b"\x1b]777;charade-frame\x07"
BASE16 = [
    (0, 0, 0), (205, 49, 49), (13, 188, 121), (229, 229, 16),
    (36, 114, 200), (188, 63, 188), (17, 168, 205), (229, 229, 229),
    (102, 102, 102), (241, 76, 76), (35, 209, 139), (245, 245, 67),
    (59, 142, 234), (214, 112, 214), (41, 184, 219), (255, 255, 255),
]


def xterm(index):
    if index < 16:
        return BASE16[index]
    if index < 232:
        index -= 16
        levels = (0, 95, 135, 175, 215, 255)
        return (levels[index // 36], levels[(index // 6) % 6], levels[index % 6])
    level = 8 + (index - 232) * 10
    return (level, level, level)


@dataclass
class Style:
    fg: object = None
    bg: object = None
    bold: bool = False
    faint: bool = False
    italic: bool = False
    underline: bool = False
    reverse: bool = False
    conceal: bool = False
    strike: bool = False
    overline: bool = False


class Terminal:
    def __init__(self, width, height):
        self.width, self.height = width, height
        self.x = self.y = 0
        self.style = Style()
        self.cells = [[(" ", Style()) for _ in range(width)] for _ in range(height)]

    def clear(self):
        self.cells = [[(" ", Style()) for _ in range(self.width)] for _ in range(self.height)]
        self.x = self.y = 0

    def sgr(self, values):
        values = values or [0]
        i = 0
        while i < len(values):
            value = values[i]
            if value == 0:
                self.style = Style()
            elif value == 1:
                self.style.bold = True
            elif value == 2:
                self.style.faint = True
            elif value == 3:
                self.style.italic = True
            elif value == 4:
                self.style.underline = True
            elif value == 7:
                self.style.reverse = True
            elif value == 8:
                self.style.conceal = True
            elif value == 9:
                self.style.strike = True
            elif value == 22:
                self.style.bold = self.style.faint = False
            elif value == 23:
                self.style.italic = False
            elif value == 24:
                self.style.underline = False
            elif value == 27:
                self.style.reverse = False
            elif value == 28:
                self.style.conceal = False
            elif value == 29:
                self.style.strike = False
            elif value == 53:
                self.style.overline = True
            elif value == 55:
                self.style.overline = False
            elif 30 <= value <= 37:
                self.style.fg = BASE16[value - 30]
            elif value == 39:
                self.style.fg = None
            elif 40 <= value <= 47:
                self.style.bg = BASE16[value - 40]
            elif value == 49:
                self.style.bg = None
            elif 90 <= value <= 97:
                self.style.fg = BASE16[value - 90 + 8]
            elif 100 <= value <= 107:
                self.style.bg = BASE16[value - 100 + 8]
            elif value in (38, 48) and i + 1 < len(values):
                color = None
                if values[i + 1] == 5 and i + 2 < len(values):
                    color = xterm(values[i + 2])
                    i += 2
                elif values[i + 1] == 2 and i + 4 < len(values):
                    color = tuple(values[i + 2:i + 5])
                    i += 4
                if color is not None:
                    if value == 38:
                        self.style.fg = color
                    else:
                        self.style.bg = color
            i += 1

    def csi(self, body, command):
        private = body.startswith("?")
        if private:
            body = body[1:]
        values = [int(p) if p else 0 for p in re.split("[;:]", body) if p != ":"]
        if command in "Hf":
            self.y = (values[0] if values and values[0] else 1) - 1
            self.x = (values[1] if len(values) > 1 and values[1] else 1) - 1
        elif command == "A":
            self.y = max(0, self.y - (values[0] if values and values[0] else 1))
        elif command == "B":
            self.y = min(self.height - 1, self.y + (values[0] if values and values[0] else 1))
        elif command == "C":
            self.x = min(self.width - 1, self.x + (values[0] if values and values[0] else 1))
        elif command == "D":
            self.x = max(0, self.x - (values[0] if values and values[0] else 1))
        elif command == "G":
            self.x = max(0, (values[0] if values and values[0] else 1) - 1)
        elif command == "J" and (not values or values[0] in (0, 2)):
            self.clear()
        elif command == "K":
            start = self.x if not values or values[0] == 0 else 0
            end = self.width if not values or values[0] == 0 else self.x
            for x in range(start, end):
                self.cells[self.y][x] = (" ", copy.copy(self.style))
        elif command == "m" and not private:
            self.sgr(values)

    def text(self, text):
        clusters = regex.findall(r"\X", text) if regex else list(text)
        for cluster in clusters:
            if cluster == "\r":
                self.x = 0
                continue
            if cluster == "\n":
                self.y = min(self.height - 1, self.y + 1)
                continue
            if cluster in ("\b", "\a", "\0"):
                if cluster == "\b":
                    self.x = max(0, self.x - 1)
                continue
            width = max(0, wcwidth(cluster[0]))
            if any(ord(c) == 0x200D for c in cluster):
                width = 2
            if width == 0:
                if self.x > 0:
                    old, style = self.cells[self.y][self.x - 1]
                    self.cells[self.y][self.x - 1] = (old + cluster, style)
                continue
            if self.x >= self.width:
                self.x = 0
                self.y = min(self.height - 1, self.y + 1)
            if 0 <= self.y < self.height:
                self.cells[self.y][self.x] = (cluster, copy.copy(self.style))
                if width == 2 and self.x + 1 < self.width:
                    self.cells[self.y][self.x + 1] = ("", copy.copy(self.style))
            self.x += width

    def feed(self, data):
        text = data.decode("utf-8")
        plain = io.StringIO()
        i = 0
        while i < len(text):
            if text[i] != "\x1b":
                plain.write(text[i])
                i += 1
                continue
            if plain.tell():
                self.text(plain.getvalue())
                plain = io.StringIO()
            if i + 1 >= len(text):
                break
            kind = text[i + 1]
            if kind == "[":
                end = i + 2
                while end < len(text) and not ("@" <= text[end] <= "~"):
                    end += 1
                if end < len(text):
                    self.csi(text[i + 2:end], text[end])
                i = end + 1
            elif kind == "]":
                end = text.find("\a", i + 2)
                i = len(text) if end < 0 else end + 1
            else:
                i += 2
        if plain.tell():
            self.text(plain.getvalue())


def font_path(name):
    candidates = [
        Path("/usr/share/fonts/truetype/dejavu") / name,
        Path("/usr/share/fonts/dejavu") / name,
    ]
    for path in candidates:
        if path.exists():
            return str(path)
    raise RuntimeError(f"font not found: {name}")


def blend(color, amount):
    return tuple(max(0, min(255, round(c * amount))) for c in color)


def render(terminal, title, cell_w=12, row_h=23, font_size=18):
    margin, header, footer = 24, 48, 32
    content_w, content_h = terminal.width * cell_w, terminal.height * row_h
    width, height = content_w + margin * 2, content_h + header + footer + margin
    image = Image.new("RGB", (width, height), (7, 12, 20))
    draw = ImageDraw.Draw(image)
    for y in range(height):
        shade = round(5 * y / max(1, height - 1))
        draw.line((0, y, width, y), fill=(7 + shade, 12 + shade, 20 + shade * 2))
    box = (12, 12, width - 13, height - 13)
    draw.rounded_rectangle(box, radius=16, fill=(11, 17, 27), outline=(42, 57, 76), width=1)
    for x, color in zip((34, 52, 70), ((255, 95, 86), (255, 189, 46), (39, 201, 63))):
        draw.ellipse((x - 5, 31, x + 5, 41), fill=color)
    regular = ImageFont.truetype(font_path("DejaVuSansMono.ttf"), font_size)
    bold = ImageFont.truetype(font_path("DejaVuSansMono-Bold.ttf"), font_size)
    italic = ImageFont.truetype(font_path("DejaVuSansMono-Oblique.ttf"), font_size)
    small = ImageFont.truetype(font_path("DejaVuSansMono.ttf"), 12)
    sans = ImageFont.truetype(font_path("DejaVuSans.ttf"), font_size)
    cjk_path = Path("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc")
    cjk = ImageFont.truetype(str(cjk_path), font_size) if cjk_path.exists() else sans
    emoji_path = Path("/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf")
    emoji_font = ImageFont.truetype(str(emoji_path), 109) if emoji_path.exists() else None
    emoji_cache = {}
    draw.text((92, 28), title, font=small, fill=(146, 164, 184), anchor="lm")
    draw.text((width - 24, 28), "ACTUAL TERMINAL CAPTURE", font=small,
              fill=(74, 96, 119), anchor="rm")
    default_fg, default_bg = (207, 217, 229), (11, 17, 27)
    for y, row in enumerate(terminal.cells):
        for x, (text, style) in enumerate(row):
            if not text:
                continue
            fg = style.fg or default_fg
            bg = style.bg or default_bg
            if style.reverse:
                fg, bg = bg, fg
            if style.faint:
                fg = blend(fg, 0.62)
            if style.bold:
                fg = tuple(min(255, round(c * 1.08)) for c in fg)
            px = margin + x * cell_w
            py = header + y * row_h
            if bg != default_bg:
                draw.rectangle((px, py, px + cell_w * max(1, wcwidth(text[0])) - 1,
                                py + row_h - 1), fill=bg)
            if style.conceal or text == " ":
                continue
            selected = bold if style.bold else italic if style.italic else regular
            is_emoji = any(ord(c) >= 0x1F000 for c in text)
            is_cjk = any(unicodedata.east_asian_width(c) in "WF" for c in text)
            is_braille = any(0x2800 <= ord(c) <= 0x28FF for c in text)
            if is_emoji and emoji_font is not None:
                if text not in emoji_cache:
                    tile = Image.new("RGBA", (180, 180), (0, 0, 0, 0))
                    tile_draw = ImageDraw.Draw(tile)
                    tile_draw.text((8, 8), text, font=emoji_font, embedded_color=True)
                    bounds = tile.getbbox()
                    tile = tile.crop(bounds) if bounds else tile
                    tile.thumbnail((cell_w * 2 - 2, row_h - 2), Image.Resampling.LANCZOS)
                    emoji_cache[text] = tile
                tile = emoji_cache[text]
                image.paste(tile, (px + (cell_w * 2 - tile.width) // 2,
                                   py + (row_h - tile.height) // 2), tile)
            else:
                if is_cjk:
                    selected = cjk
                elif is_braille:
                    selected = sans
                draw.text((px, py + 2), text, font=selected, fill=fg)
            line_y = py + row_h - 4
            if style.underline:
                draw.line((px, line_y, px + cell_w - 2, line_y), fill=fg, width=1)
            if style.strike:
                draw.line((px, py + row_h // 2, px + cell_w - 2, py + row_h // 2), fill=fg)
            if style.overline:
                draw.line((px, py + 1, px + cell_w - 2, py + 1), fill=fg)
    draw.text((24, height - 23), "charade · strict C11 · caller-owned storage · zero hot-path allocation",
              font=small, fill=(74, 96, 119), anchor="lm")
    return image


def capture(command):
    result = subprocess.run(command, cwd=ROOT, stdout=subprocess.PIPE, check=True)
    result.stdout.decode("utf-8")
    return result.stdout


def save_png(data, width, height, title, destination):
    terminal = Terminal(width, height)
    terminal.feed(data)
    image = render(terminal, title)
    destination.parent.mkdir(parents=True, exist_ok=True)
    image.save(destination, optimize=True)
    print(f"{destination.relative_to(ROOT)}: {image.width}x{image.height}")


def save_gif(data, width, height, title, destination):
    chunks = data.split(MARKER)
    if len(chunks) < 3:
        raise RuntimeError("motion capture did not contain enough frame markers")
    chunks = chunks[:-1]  # Final chunk is terminal restoration, not a new frame.
    frames = []
    terminal = Terminal(width, height)
    for chunk in chunks:
        if not chunk:
            continue
        terminal.feed(chunk)
        frames.append(render(terminal, title, cell_w=11, row_h=21, font_size=16))
    if len(frames) < 2:
        raise RuntimeError("motion capture did not contain frame markers")
    destination.parent.mkdir(parents=True, exist_ok=True)
    palette = frames[0].quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    indexed = [palette] + [frame.quantize(palette=palette, dither=Image.Dither.NONE)
                           for frame in frames[1:]]
    indexed[0].save(destination, save_all=True, append_images=indexed[1:], duration=33,
                    loop=0, disposal=2, optimize=False)
    print(f"{destination.relative_to(ROOT)}: {len(frames)} frames, {frames[0].width}x{frames[0].height}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--components", required=True, type=Path)
    parser.add_argument("--dashboard", required=True, type=Path)
    parser.add_argument("--motion", required=True, type=Path)
    args = parser.parse_args()
    media = ROOT / "docs" / "media"
    save_png(capture([str(args.components.resolve())]), 100, 36,
             "charade / stock components", media / "components.png")
    save_png(capture([str(args.dashboard.resolve())]), 80, 24,
             "charade / animation + flex + layers + mouse", media / "dashboard.png")
    save_gif(capture([str(args.motion.resolve()), "--capture"]), 72, 18,
             "charade / analytic spring", media / "motion.gif")


if __name__ == "__main__":
    main()
