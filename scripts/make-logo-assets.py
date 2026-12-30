#!/usr/bin/env python3
# Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
"""
Rebuilds every logo and icon file from the master artwork.

    python scripts/make-logo-assets.py

Only needed when the logo artwork changes. The results are already in the
project, so building Draw1 does NOT need Python.

Needs:  pip install pillow numpy

Reads:   assets/logo/sarkcore-logo-original.png   (square, dark background)
Writes:  assets/logo/sarkcore-logo.png     see-through logo for the corner watermark
         assets/logo/sarkcore-icon.png     app icon tile (whole logo), 512 px
         assets/logo/sarkcore-emblem.png   dragon head only, for icons of 48 px and smaller
         assets/draw1-icon-512.png         same tile, for stores and documentation
         assets/draw1.ico                  Windows program and installer icon
         assets/draw1.icns                 macOS icon
         android/res/drawable/icon.png     Android launcher icon
         installer/welcome.bmp             picture on the first and last page of the Windows installer

The crop positions below were measured on the 1254 x 1254 master. They are
scaled automatically if the master is replaced by the same artwork at
another size; a different design needs new numbers.
"""
import io
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MASTER = os.path.join(ROOT, "assets", "logo", "sarkcore-logo-original.png")
REF = 1254.0                                              # size the numbers below were measured at
DIAMOND = [(624, 31), (1205, 626), (624, 1207), (47, 626)]  # tips: top, right, bottom, left
EMBLEM = (300, 76, 924, 700)                              # square around the dragon head


def out(*parts):
    return os.path.join(ROOT, *parts)


def smooth(x, lo, hi):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def blurred(mask, grow, blur):
    img = Image.fromarray((np.clip(mask, 0, 1) * 255).astype(np.uint8))
    if grow > 1:
        img = img.filter(ImageFilter.MaxFilter(grow))
    return np.asarray(img.filter(ImageFilter.GaussianBlur(blur))).astype(np.float32) / 255.0


def rounded(img, radius, inset=0.0):
    """Square image with rounded corners; 'radius' and 'inset' are fractions of the side."""
    n = img.size[0]
    big = n * 4
    mask = Image.new("L", (big, big), 0)
    i = int(big * inset)
    ImageDraw.Draw(mask).rounded_rectangle([i, i, big - 1 - i, big - 1 - i], radius=int(big * radius), fill=255)
    result = img.convert("RGBA")
    result.putalpha(mask.resize((n, n), Image.LANCZOS))
    return result


def watermark(src):
    """Cuts the logo out of its background: the diamond stays solid, the lettering that
    sticks out past it keeps a soft dark backing so it reads on white paper too."""
    w = src.size[0]
    k = w / REF
    a = np.asarray(src).astype(np.float32) / 255.0
    lum = a.max(axis=2)  # blue glow counts as bright

    mask = Image.new("L", (w * 2, w * 2), 0)
    ImageDraw.Draw(mask).polygon([(x * k * 2, y * k * 2) for x, y in DIAMOND], fill=255)
    diamond = np.asarray(mask.resize((w, w), Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32) / 255.0

    bright = smooth(lum, 0.10, 0.42)
    backing = np.clip(blurred(smooth(lum, 0.22, 0.5), 9, 7) * 1.5, 0, 1) * 0.92
    alpha = np.maximum(np.maximum(diamond, bright), backing)
    # only keep what is close to the artwork, so background noise does not survive
    alpha *= np.clip(blurred(np.maximum(diamond, smooth(lum, 0.3, 0.5)), 31, 6) * 1.6, 0, 1)

    mark = Image.fromarray((np.dstack([a, alpha]) * 255 + 0.5).astype(np.uint8), "RGBA")
    box = mark.getchannel("A").point(lambda v: 255 if v > 6 else 0).getbbox()
    cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
    half = max(box[2] - box[0], box[3] - box[1]) / 2 + 6
    x0, y0 = int(round(cx - half)), int(round(cy - half))
    side = int(round(half * 2))
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.paste(mark, (-x0, -y0))
    return square.resize((640, 640), Image.LANCZOS)


def emblem(src):
    k = src.size[0] / REF
    crop = src.crop(tuple(int(round(v * k)) for v in EMBLEM))
    px = np.asarray(crop).astype(np.float32) / 255.0
    px = np.clip(px ** 0.85 * 1.12, 0, 1)  # a little brighter, so it survives at 16 px
    return rounded(Image.fromarray((px * 255).astype(np.uint8)).resize((256, 256), Image.LANCZOS), 0.2)


def installer_side(src):
    """164 x 314 picture for the installer's Welcome and Finish pages (NSIS wants a 24-bit BMP)."""
    w = src.size[0]
    px = np.asarray(src).astype(np.float32)
    rim = int(round(10 * w / REF))
    edge = np.concatenate([px[:rim].reshape(-1, 3), px[-rim:].reshape(-1, 3),
                           px[:, :rim].reshape(-1, 3), px[:, -rim:].reshape(-1, 3)]).mean(axis=0)
    side = Image.new("RGB", (164, 314), tuple(int(round(v)) for v in edge))
    side.paste(src.resize((164, 164), Image.LANCZOS), (0, 58))
    return side


def png_bytes(img):
    buf = io.BytesIO()
    img.save(buf, "PNG", optimize=True)
    return buf.getvalue()


def ico_entry(img):
    """256 px pictures are stored as PNG, smaller ones as plain bitmaps: that is the
    combination every Windows tool (resource compilers, NSIS, Explorer) accepts."""
    n = img.size[0]
    if n >= 256:
        return png_bytes(img)
    rgba = np.asarray(img.convert("RGBA"))
    bgra = rgba[::-1, :, [2, 1, 0, 3]].tobytes()                 # bottom row first
    row = ((n + 31) // 32) * 4                                    # 1-bit mask rows, padded to 4 bytes
    mask = b"".join(np.packbits(rgba[y, :, 3] == 0).tobytes().ljust(row, b"\0") for y in range(n - 1, -1, -1))
    header = struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(bgra) + len(mask), 0, 0, 0, 0)
    return header + bgra + mask


def write_ico(path, images):
    blobs = [ico_entry(im) for im in images]
    data = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    for im, blob in zip(images, blobs):
        n = im.size[0]
        data += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    with open(path, "wb") as f:
        f.write(data + b"".join(blobs))


def write_icns(path, pick):
    kinds = [(b"ic07", 128), (b"ic08", 256), (b"ic09", 512), (b"ic10", 1024),
             (b"ic11", 32), (b"ic12", 64), (b"ic13", 256), (b"ic14", 512)]
    chunks = [(kind, png_bytes(pick(n))) for kind, n in kinds]
    toc = b"".join(kind + struct.pack(">I", len(blob) + 8) for kind, blob in chunks)
    body = b"TOC " + struct.pack(">I", len(toc) + 8) + toc
    body += b"".join(kind + struct.pack(">I", len(blob) + 8) + blob for kind, blob in chunks)
    with open(path, "wb") as f:
        f.write(b"icns" + struct.pack(">I", len(body) + 8) + body)


def main():
    if not os.path.exists(MASTER):
        sys.exit("Missing " + MASTER)
    src = Image.open(MASTER).convert("RGB")
    if src.size[0] != src.size[1]:
        sys.exit("The master artwork must be square.")
    w = src.size[0]
    edge = int(round(12 * w / REF))
    full = src.crop((edge, edge, w - edge, w - edge)).resize((1024, 1024), Image.LANCZOS)
    head = emblem(src)

    def tile(n):          # Windows / Android: fills the square
        if n <= 48:
            return head.resize((n, n), Image.LANCZOS)
        return rounded(full.resize((n, n), Image.LANCZOS), 0.18)

    def mac_tile(n):      # macOS icons sit inside a margin
        if n <= 64:
            inner = head.resize((round(n * 0.86), round(n * 0.86)), Image.LANCZOS)
        else:
            inner = rounded(full.resize((round(n * 0.82), round(n * 0.82)), Image.LANCZOS), 0.2)
        canvas = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        canvas.alpha_composite(inner, ((n - inner.size[0]) // 2, (n - inner.size[1]) // 2))
        return canvas

    os.makedirs(out("assets", "logo"), exist_ok=True)
    watermark(src).save(out("assets", "logo", "sarkcore-logo.png"), optimize=True)
    tile(512).save(out("assets", "logo", "sarkcore-icon.png"), optimize=True)
    head.save(out("assets", "logo", "sarkcore-emblem.png"), optimize=True)
    tile(512).save(out("assets", "draw1-icon-512.png"), optimize=True)
    tile(192).save(out("android", "res", "drawable", "icon.png"), optimize=True)
    write_ico(out("assets", "draw1.ico"), [tile(n) for n in (16, 24, 32, 48, 64, 128, 256)])
    write_icns(out("assets", "draw1.icns"), mac_tile)
    installer_side(src).save(out("installer", "welcome.bmp"), "BMP")
    print("Logo and icon files rebuilt.")


if __name__ == "__main__":
    main()
