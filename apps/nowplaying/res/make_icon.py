"""Draws res/app.ico, Now Playing's icon, in BatteryHub's style: a white turntable (a record with its tonearm) above
back, play and next buttons, on the same dark slate tile with a pale border. Needs Python 3 and Pillow. Each size is drawn 8x
larger and scaled down for smooth edges; Pillow stores every size as PNG, which keeps the icon (and so the exe) small.
"""
import io
import os
import struct
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = [16, 20, 24, 32, 40, 48, 64, 256]
SUPER = 8
PLATE, BORDER, WHITE = (36, 45, 60, 255), (143, 157, 180, 255), (255, 255, 255, 255)


def plate(n):
    """BatteryHub's tile (apps/batteryhub/res/make_icon.py): dark slate, rounded, a pale border."""
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    m = round(n * 0.032)
    ImageDraw.Draw(img).rounded_rectangle((m, m, n - m - 1, n - m - 1), radius=round(n * 0.21), fill=PLATE,
                                          outline=BORDER, width=max(1, round(n * 0.045)))
    return img


def draw(size):
    n = size * SUPER
    img = plate(n)
    d = ImageDraw.Draw(img)
    u = n / 32.0

    def box(*v):
        return [x * u for x in v]

    def tri(*pts):
        d.polygon([(pts[i] * u, pts[i + 1] * u) for i in range(0, len(pts), 2)], fill=WHITE)

    # the record: two grooves, a label and its spindle
    cx, cy, r = 14.2, 12.6, 8.4
    d.ellipse(box(cx - r, cy - r, cx + r, cy + r), fill=WHITE)
    for g in (r * 0.78, r * 0.58):
        d.ellipse(box(cx - g, cy - g, cx + g, cy + g), outline=PLATE, width=max(1, round(0.6 * u)))
    lr = r * 0.34
    d.ellipse(box(cx - lr, cy - lr, cx + lr, cy + lr), fill=PLATE)
    d.ellipse(box(cx - lr * 0.36, cy - lr * 0.36, cx + lr * 0.36, cy + lr * 0.36), fill=WHITE)
    # the tonearm: pivot, arm, head on the record
    d.ellipse(box(24.0, 4.0, 27.6, 7.6), fill=WHITE)
    d.line(box(25.8, 5.8, 26.2, 12.6, 22.6, 16.4), fill=WHITE, width=round(1.7 * u), joint="curve")
    d.rounded_rectangle(box(20.6, 14.8, 23.8, 18.0), radius=0.8 * u, fill=WHITE)
    # back, play, next
    x, y, h = 4.6, 23.0, 4.0
    d.rectangle(box(x, y, x + 1.1, y + h), fill=WHITE)
    tri(x + 1.1, y + h / 2, x + 4.4, y, x + 4.4, y + h)
    tri(x + 4.4, y + h / 2, x + 7.7, y, x + 7.7, y + h)
    tri(14.4, 22.6, 18.6, 25.0, 14.4, 27.4)
    x = 19.7
    tri(x, y, x + 3.3, y + h / 2, x, y + h)
    tri(x + 3.3, y, x + 6.6, y + h / 2, x + 3.3, y + h)
    d.rectangle(box(x + 6.6, y, x + 7.7, y + h), fill=WHITE)
    return img.resize((size, size), Image.LANCZOS)


def write_ico(path, images):
    blobs = []
    for im in images:
        buf = io.BytesIO()
        im.save(buf, "PNG", optimize=True)
        blobs.append(buf.getvalue())
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    for im, blob in zip(images, blobs):
        w = im.width if im.width < 256 else 0
        entries += struct.pack("<BBBBHHII", w, w, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    with open(path, "wb") as f:
        f.write(header + entries + b"".join(blobs))


if __name__ == "__main__":
    write_ico(os.path.join(HERE, "app.ico"), [draw(s) for s in SIZES])
    print("wrote app.ico")
