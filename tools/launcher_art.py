"""The app icon, the launcher's backdrop and the loading splash, composed at build time.

    python tools/launcher_art.py icon OUT.png          (tools/game_build.py calls these during build_apk.py)
    python tools/launcher_art.py splash OUT.jpg
    python tools/launcher_art.py backdrop OUT.jpg

The icon and the splash are made from the player's installed game, so the repository holds none of the game's art:
the icon from the bat emblem of BMGame/Movies/Splash.bmp, the splash from the title of BMGame/Splash/PC/Splash.bmp.
The backdrop is drawn here (a winter night with falling snow) and needs no game files.

The game folder is ARKHAM_ORIGINS_GAME_DIR, else "game_dir" in local.json, else "Batman Arkham Origins" in one of
Steam's library folders. Requires Pillow.
"""
import os
from pathlib import Path
import random
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
GAME_FOLDER = "Batman Arkham Origins"
MARKER = "SinglePlayer/Binaries/Win32/BatmanOrigins.exe"


def _steam_libraries():
    roots = []
    try:
        import winreg
        for hive, key, name in ((winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"),
                                (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"),
                                (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Valve\Steam", "InstallPath")):
            try:
                with winreg.OpenKey(hive, key) as handle:
                    roots.append(Path(winreg.QueryValueEx(handle, name)[0]))
            except OSError:
                pass
    except ImportError:
        roots += [Path.home() / ".steam/steam", Path.home() / ".local/share/Steam"]
    libraries = []
    for root in roots:
        libraries.append(root)
        vdf = root / "steamapps/libraryfolders.vdf"
        if vdf.is_file():
            for match in re.finditer(r'"path"\s+"([^"]+)"', vdf.read_text(encoding="utf-8", errors="replace")):
                libraries.append(Path(match.group(1).replace("\\\\", "\\")))
    return libraries


def game_folder():
    """The installed game: the folder that holds SinglePlayer/ and Online/."""
    value = os.environ.get("ARKHAM_ORIGINS_GAME_DIR")
    if not value:
        local = ROOT / "local.json"
        if local.is_file():
            import json
            value = json.loads(local.read_text(encoding="utf-8")).get("game_dir")
    if value:
        path = Path(value).expanduser()
        return path if path.is_absolute() else ROOT / path
    for library in _steam_libraries():
        candidate = library / "steamapps/common" / GAME_FOLDER
        if (candidate / MARKER).is_file():
            return candidate
    raise SystemExit(f"{GAME_FOLDER} is not in Steam's library folders, and the app icon and loading splash are made "
                     "from it: set ARKHAM_ORIGINS_GAME_DIR, or game_dir in local.json, to the game's folder")


def _game_file(relative, purpose):
    path = game_folder() / relative
    if not path.is_file():
        raise SystemExit(f"The game's file for the {purpose} is missing: {path}")
    return path


def _vertical(width, height, stops):
    """A vertical gradient through (position 0..1, (r, g, b)) stops."""
    from PIL import Image
    column = Image.new("RGB", (1, height))
    for y in range(height):
        t = y / max(1, height - 1)
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t0 <= t <= t1:
                f = (t - t0) / max(1e-9, t1 - t0)
                column.putpixel((0, y), tuple(round(a + (b - a) * f) for a, b in zip(c0, c1)))
                break
    return column.resize((width, height))


def _glow(width, height, cx, cy, radius, colour, strength):
    """A soft round light at (cx, cy), returned as the RGB layer and its mask."""
    from PIL import Image, ImageDraw, ImageFilter
    mask = Image.new("L", (width, height))
    ImageDraw.Draw(mask).ellipse((cx - radius, cy - radius, cx + radius, cy + radius), fill=round(255 * strength))
    return Image.new("RGB", (width, height), colour), mask.filter(ImageFilter.GaussianBlur(radius * 0.6))


def icon(target, size=432):
    """The adaptive icon's foreground over the whole 108 dp canvas (432 px, xxxhdpi): the bat emblem of the game's
    intro splash (BMGame/Movies/Splash.bmp, cyan on black, 512x256) on a dark winter gradient, inside the 66 dp
    safe circle. The emblem's scanlines are blurred away before it is scaled down, so they do not alias."""
    from PIL import Image, ImageChops, ImageFilter, ImageOps
    source = Image.open(_game_file("SinglePlayer/BMGame/Movies/Splash.bmp", "app icon")).convert("RGB")
    # The emblem: the source's bright part, cropped to its bounds.
    light = source.convert("L").point(lambda v: 0 if v < 18 else v)
    box = light.getbbox()
    emblem = source.crop(box).filter(ImageFilter.GaussianBlur(0.8))
    coverage = ImageOps.autocontrast(emblem.convert("L"), cutoff=(0, 2))
    coverage = coverage.point(lambda v: min(255, round(v * 1.6)))
    # Fit it inside the safe circle (66 dp of 108): its wing tips sit at mid-height and its lower corners are cut
    # away, so 92% of the circle's diameter across keeps the whole shape inside the circle.
    w, h = emblem.size
    scale = size * 66 / 108 * 0.92 / w
    w, h = round(w * scale), round(h * scale)
    emblem = emblem.resize((w, h), Image.LANCZOS)
    coverage = coverage.resize((w, h), Image.LANCZOS)
    # Brighten the emblem's own colours toward ice, keeping its shading.
    emblem = ImageChops.screen(emblem, Image.new("RGB", (w, h), (40, 70, 80)))
    picture = _vertical(size, size, [(0, (24, 42, 54)), (0.55, (10, 18, 25)), (1, (4, 7, 10))])
    layer, mask = _glow(size, size, size / 2, size / 2, size * 0.30, (70, 140, 165), 0.45)
    picture = Image.composite(layer, picture, mask)
    picture.paste(emblem, ((size - w) // 2, (size - h) // 2 + round(size * 0.01)), coverage)
    target.parent.mkdir(parents=True, exist_ok=True)
    picture.save(target, optimize=True)


def splash(target, width=1920, height=1080):
    """The loading screen: the game's title (BMGame/Splash/PC/Splash.bmp, the emblem and title over a snowy sky that
    turns white below, 640x260) at 68% of the width. Around it, each row continues the colour of the bitmap's own
    left and right edges in that row (grey sky above, white below), so the title sits in an unbroken sky.
    CENTER_CROP shows the middle 1440 px on a 4:3 tablet, so the title stays whole on every screen."""
    from PIL import Image, ImageFilter, ImageStat
    image = Image.open(_game_file("SinglePlayer/BMGame/Splash/PC/Splash.bmp", "loading splash")).convert("RGB")
    image = image.crop((2, 2, image.width - 2, image.height - 2))   # the bitmap has a thin frame
    w = round(width * 0.68)
    h = round(image.height * w / image.width)
    sharp = image.resize((w, h), Image.LANCZOS)
    top = (height - h) // 2
    edges = 12
    column = Image.new("RGB", (1, height))
    for y in range(height):
        row = min(h - 1, max(0, y - top))
        strip = Image.new("RGB", (2 * edges, 1))
        strip.paste(sharp.crop((0, row, edges, row + 1)), (0, 0))
        strip.paste(sharp.crop((w - edges, row, w, row + 1)), (edges, 0))
        column.putpixel((0, y), tuple(round(v) for v in ImageStat.Stat(strip).median))
    column = column.resize((1, height)).filter(ImageFilter.GaussianBlur(height * 0.02))
    picture = column.resize((width, height))
    mask = Image.new("L", (w, h), 255)
    edge = round(h * 0.10)
    for i in range(edge):   # feather all four sides into the sky
        level = round(255 * i / edge)
        mask.paste(level, (i, i, w - i, i + 1))
        mask.paste(level, (i, h - 1 - i, w - i, h - i))
        mask.paste(level, (i, i, i + 1, h - i))
        mask.paste(level, (w - 1 - i, i, w - i, h - i))
    picture.paste(sharp, ((width - w) // 2, top), mask)
    target.parent.mkdir(parents=True, exist_ok=True)
    picture.save(target, quality=88, optimize=True)


def backdrop(target, width=1920, height=1080, seed=1224):
    """The launcher's background, drawn for the port: a cold night sky, a haze of city light low down, and snow
    falling in three depths (far flakes small and sharp, near ones large and soft). No game files are read."""
    from PIL import Image, ImageDraw, ImageFilter
    rng = random.Random(seed)
    picture = _vertical(width, height, [(0, (8, 13, 19)), (0.5, (14, 24, 33)), (0.82, (26, 40, 52)),
                                        (1, (18, 27, 35))])
    layer, mask = _glow(width, height, width * 0.5, height * 1.05, height * 0.55, (60, 92, 112), 0.55)
    picture = Image.composite(layer, picture, mask)
    layer, mask = _glow(width, height, width * 0.5, height * 0.38, height * 0.45, (36, 58, 76), 0.35)
    picture = Image.composite(layer, picture, mask)
    # Wind from the left: flakes are drawn as short slanted streaks, longer when nearer.
    for count, size, blur, alpha, streak in ((1400, (1.0, 2.0), 0.4, (70, 140), 1.5),
                                             (420, (2.0, 3.6), 1.2, (90, 170), 3.0),
                                             (70, (5.0, 9.0), 3.5, (70, 130), 6.0)):
        flakes = Image.new("L", (width, height))
        draw = ImageDraw.Draw(flakes)
        for _ in range(count):
            x, y = rng.uniform(0, width), rng.uniform(0, height)
            r = rng.uniform(*size)
            a = rng.randint(*alpha)
            dx, dy = streak * 0.45, streak
            draw.line((x - dx, y - dy, x + dx, y + dy), fill=a, width=max(1, round(r * 1.2)))
            draw.ellipse((x - r, y - r, x + r, y + r), fill=a)
        flakes = flakes.filter(ImageFilter.GaussianBlur(blur))
        picture = Image.composite(Image.new("RGB", (width, height), (222, 234, 242)), picture, flakes)
    # A faint grain keeps the dark gradient from banding after JPEG compression.
    noise = Image.effect_noise((width, height), 6).point(lambda v: v - 128 + 128)
    picture = Image.blend(picture, Image.merge("RGB", (noise, noise, noise)), 0.025)
    target.parent.mkdir(parents=True, exist_ok=True)
    picture.save(target, quality=84, optimize=True, progressive=False)


if __name__ == "__main__":
    {"backdrop": backdrop, "splash": splash, "icon": icon}[sys.argv[1]](Path(sys.argv[2]))
