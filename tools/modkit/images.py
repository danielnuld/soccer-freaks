"""Turns pictures into the paletted textures of MOD.BIN."""
import numpy as np
from PIL import Image
from scipy.cluster.vq import kmeans2
from scipy.ndimage import distance_transform_edt
from scipy.spatial import cKDTree

from errors import ModError, require
from layout import FLAG_HEIGHT, FLAG_WIDTH, STADIUM_ZONES

OPAQUE = 128  # for the console

FACE_COLORS = 96
FIRST_FACE_COLOR = 160
FACE_EDGE = 9  # pixels in which a face melts into the skin

KIT_PALETTE = 160
CLOTH_COLORS = 156
FIXED_CLOTH_COLORS = (*range(10), 154, 155)  # ink, skin and others the game itself changes
FEWEST_KIT_COLORS = 24

# How much a difference counts in each channel of a stadium's texture: r, g, b, colour of team a, of team b, light.
ATLAS_WEIGHTS = np.float32([0.8, 1, 0.7, 1.1, 1.1, 0.8])
ATLAS_COLORS = 256
ATLAS_SAMPLE = 20000

FLAG_SUPERSAMPLING = 4
FLAG_SOURCE_SIZE = 58 * FLAG_SUPERSAMPLING, 36 * FLAG_SUPERSAMPLING  # the cloth takes 58x36 of its 64x44 place
FLAG_INK = 28, 18, 38


# ---- colours ----


def hex_color(color):
    return "#%02x%02x%02x" % tuple(int(value) for value in color)


def rgb(color):
    return np.array([int(color[start : start + 2], 16) for start in (1, 3, 5)], float)


def console_color(color):
    """0xBBGGRR"""
    return int(color[5:7] + color[3:5] + color[1:3], 16)


def swap_palette_groups(palette):
    """The GS reads a 256-colour palette with the two middle groups of every 32 colours swapped. It undoes itself."""
    swapped = palette.copy()
    for start in range(0, 256, 32):
        swapped[start + 8 : start + 16] = palette[start + 16 : start + 24]
        swapped[start + 16 : start + 24] = palette[start + 8 : start + 16]
    return swapped


# ---- pictures ----


def open_image(path):
    try:
        with Image.open(path) as image:
            return image.convert("RGBA")
    except Exception as error:  # a damaged file makes Pillow raise almost anything
        raise ModError(f"{path}: it cannot be read as an image ({error})") from None


def fit(image, width, height):
    if image.size == (width, height):
        return np.asarray(image)
    return np.asarray(image.resize((width, height), Image.LANCZOS if image.width > width else Image.BICUBIC))


def zoom(pixels, size):
    return np.asarray(Image.fromarray(pixels).resize(size, Image.BICUBIC))


def same_picture(image, pixels):
    size = pixels.shape[1], pixels.shape[0]
    return image.size == size and np.array_equal(np.asarray(image), np.asarray(Image.fromarray(pixels).convert("RGBA")))


def halve(pixels):
    return (pixels[::2, ::2] + pixels[1::2, ::2] + pixels[::2, 1::2] + pixels[1::2, 1::2]) / 4


def quantized(image, count):
    """(palette, indices) of an RGB picture in at most count colours."""
    indexed = image.quantize(count, Image.Quantize.MEDIANCUT, kmeans=3, dither=Image.Dither.NONE)
    palette = (indexed.getpalette() + [0] * 768)[: count * 3]
    return np.array(palette, np.uint8).reshape(count, 3), np.asarray(indexed, np.uint8)


def reduce_colors(pixels, count):
    """pixels: rows of r, g, b. Returns a palette of count colours and the index of each pixel."""
    pixels = np.round(np.clip(pixels, 0, 255)).astype(np.uint8)
    colors, indices = np.unique(pixels, axis=0, return_inverse=True)
    if len(colors) <= count:
        return np.r_[colors, np.zeros((count - len(colors), 3), np.uint8)], indices.ravel()
    palette, indices = quantized(Image.fromarray(pixels[None]), count)
    return palette, indices.ravel()


# ---- faces ----


def encode_face(portraits, skin):
    """portraits: the serious face and maybe the celebrating one, which share the palette. 128x128 RGBA."""
    y, x = np.mgrid[:128, :128]
    to_edge = np.minimum(np.minimum(x, 127 - x), np.minimum(y, 127 - y))
    fade = np.clip(to_edge / FACE_EDGE, 0, 1)[..., None]
    fade = fade * fade * (3 - 2 * fade)
    levels = []
    for portrait in portraits:
        alpha = portrait[..., 3:] / 255.0 * fade
        face = portrait[..., :3] * alpha + rgb(skin) * (1 - alpha)
        levels += [face, halve(face), halve(halve(face))]
    palette, indices = reduce_colors(np.concatenate([level.reshape(-1, 3) for level in levels]), FACE_COLORS)
    palette = np.c_[palette, np.full(FACE_COLORS, OPAQUE, np.uint8)]
    return palette.astype(np.uint8).tobytes() + (indices + FIRST_FACE_COLOR).astype(np.uint8).tobytes()


def skin_of(portrait, where):
    """The tone of cheeks and nose, leaving out shadows and highlights."""
    pixels = portrait[56:92, 26:102].reshape(-1, 4)
    pixels = pixels[pixels[:, 3] > 200][:, :3]
    message = "the face is almost all transparent: its skin colour cannot be found, write it in players.csv"
    require(len(pixels) > 300, f"{where}: {message}")
    light = pixels.sum(1)
    usual = (light >= np.percentile(light, 35)) & (light <= np.percentile(light, 90))
    return hex_color(np.median(pixels[usual], 0))


# ---- kits ----


def encode_kit(image, garment_mask, body):
    """What is painted replaces the texture of the body; skin, gloves, boots and hair keep their entries, which the game
    fills in for each player. body: the three levels of the texture of the game."""
    painted = garment_mask & (image[..., 3] > 127)
    weights = painted.astype(float)
    colors = image[..., :3].astype(float) * weights[..., None]
    masks, pixels, used = [], [], set(FIXED_CLOTH_COLORS)
    for level, original in enumerate(body):
        if level:
            colors, weights = halve(colors), halve(weights)
        mask = weights > 0.5
        masks.append(mask)
        pixels.append(colors[mask] / weights[mask][:, None])
        used |= set(np.unique(original[~mask]).tolist())
    free = np.array([entry for entry in range(CLOTH_COLORS) if entry not in used], np.uint8)
    require(len(free) >= FEWEST_KIT_COLORS, f"kit: only {len(free)} colours are free")

    reduced, indices = reduce_colors(np.concatenate(pixels), len(free))
    palette = np.zeros((KIT_PALETTE, 4), np.uint8)
    palette[free, :3] = reduced
    palette[free, 3] = OPAQUE
    out, start = [palette.tobytes()], 0
    for original, mask, painted_pixels in zip(body, masks, pixels):
        texture = original.copy()
        texture[mask] = free[indices[start : start + len(painted_pixels)]]
        start += len(painted_pixels)
        out.append(texture.tobytes())
    return b"".join(out)


def main_color(image, mask):
    """The usual colour of what is painted there, or None."""
    pixels = image[..., :3][mask & (image[..., 3] > 127)]
    return hex_color(np.median(pixels, 0)) if len(pixels) else None


# ---- stadiums, ball and menu ----


def encode_props(atlas, pictures):
    """atlas: the texture of a stadium in its six channels. pictures: what replaces each zone."""
    atlas = atlas.copy()
    for zone, picture in pictures.items():
        x, y, width, height = STADIUM_ZONES[zone]
        area = atlas[y : y + height, x : x + width]
        area[..., :3] = picture
        area[..., 3:5] = 0  # nothing of the colours of the teams
        area[..., 5] = 255
    pixels = atlas.reshape(-1, 6)
    colors = np.unique(pixels, axis=0)
    if len(colors) > ATLAS_COLORS:
        sample = np.random.default_rng(1).permutation(len(colors))[:ATLAS_SAMPLE]
        points = np.float64(colors * ATLAS_WEIGHTS)[sample]
        colors = kmeans2(points, ATLAS_COLORS, iter=20, minit="++", seed=1)[0] / ATLAS_WEIGHTS
    colors = np.r_[colors, np.zeros((ATLAS_COLORS - len(colors), 6))]
    indices = cKDTree(colors * ATLAS_WEIGHTS).query(pixels * ATLAS_WEIGHTS)[1]
    palette = np.zeros((ATLAS_COLORS, 8), np.uint8)
    palette[:, :6] = np.clip(np.round(colors), 0, 255)
    return palette.tobytes() + indices.astype(np.uint8).tobytes()


def tint_palette(palette, color):
    """The grass palette with another average colour. Its alpha does not change."""
    tinted = palette.astype(float)
    average = tinted[:, :3].mean(0)
    tinted[:, :3] = np.clip(tinted[:, :3] * (rgb(color) / np.maximum(average, 1)), 0, 255)
    return np.round(tinted).astype(np.uint8).tobytes()


def encode_ball(pixels):
    palette, indices = quantized(Image.fromarray(pixels), 256)
    palette = np.c_[palette, np.full(256, OPAQUE, np.uint8)]
    return swap_palette_groups(palette).tobytes() + indices.tobytes()


def encode_sheet(sheet):
    """sheet: RGBA with alpha already from 0 to 128."""
    indexed = Image.fromarray(sheet).quantize(256, Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    palette = np.array((list(indexed.getpalette("RGBA")) + [0] * 1024)[:1024], np.uint8).reshape(256, 4)
    return swap_palette_groups(palette).tobytes() + np.asarray(indexed, np.uint8).tobytes()


def wave_flag(flat):
    """A flat flag as the menu shows it: leaning, waving and with an ink outline.

    flat: RGB in FLAG_SOURCE_SIZE. Returns 64x44 RGBA with alpha up to 128.
    """
    scale = FLAG_SUPERSAMPLING
    width, height = FLAG_SOURCE_SIZE
    row, column = np.mgrid[: FLAG_HEIGHT * scale, : FLAG_WIDTH * scale].astype(float)
    outline = 2.0 * scale
    x = column - outline - scale - ((FLAG_HEIGHT - 1) * scale - row) * 0.05
    y = row - outline - 1.6 * scale + np.sin(x / width * 6.28) * 1.7 * scale
    cloth = (x >= 0) & (x < width) & (y >= 0) & (y < height)

    folds = 1 + 0.10 * np.cos(x / width * 6.28)
    waved = flat[np.clip(y, 0, height - 1).astype(int), np.clip(x, 0, width - 1).astype(int)] * folds[..., None]
    colors = np.where(cloth[..., None], np.clip(waved, 0, 255), FLAG_INK)
    alpha = np.clip((outline + 0.5 - distance_transform_edt(~cloth)) * 255, 0, 255)[..., None] / 255
    premultiplied, alpha = halve(halve(colors * alpha)), halve(halve(alpha))
    colors = np.where(alpha > 0, premultiplied / np.maximum(alpha, 1e-6), FLAG_INK)
    return np.concatenate([colors, alpha * OPAQUE], -1).round().astype(np.uint8)
