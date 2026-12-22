"""Dibuja los efectos de combate (forge::fxCatalog) en una lámina, para revisarlos sin abrir Unreal.

Necesita numpy y Pillow (Python de escritorio) y las texturas de Tools/Arte. Uso:
  python Tools/Editor/preview_fx.py <ruta de forge_fx> lamina.png [efecto ...]
Cada fila es un efecto; cada columna, un instante. Las siluetas son el personaje (delante) y el enemigo.
"""
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H = 400, 330
TIMES = (0.02, 0.06, 0.12, 0.22, 0.40)
CAMERA, TARGET, FOV = np.array([-330.0, 60.0, 235.0]), np.array([75.0, 5.0, 95.0]), 62.0
HERE = os.path.dirname(os.path.abspath(__file__))
ATLAS = np.asarray(Image.open(os.path.join(HERE, "..", "Arte", "T_EfectosCombate.png")).resize((1024, 1024), Image.BOX), np.float32) / 255
CELL = 256

forward = (TARGET - CAMERA) / np.linalg.norm(TARGET - CAMERA)
right = np.cross([0, 0, 1.0], forward)
right /= np.linalg.norm(right)
up = np.cross(forward, right)
focal = W / 2 / np.tan(np.radians(FOV / 2))


def project(points):
    d = np.atleast_2d(points) - CAMERA
    z = np.maximum(d @ forward, 5)
    return np.stack([W / 2 + focal * (d @ right) / z, H / 2 - focal * (d @ up) / z], -1)


def background():
    image = np.zeros((H, W, 3), np.float32)
    horizon = int(project(np.array([[60000.0, 60.0, 0.0]]))[0, 1])
    image[:] = (0.23, 0.29, 0.36)
    image[max(0, horizon):] = (0.13, 0.17, 0.08)
    picture = Image.fromarray((image ** (1 / 2.2) * 255).astype(np.uint8))
    pen = ImageDraw.Draw(picture)
    for x, color in ((115, (112, 70, 62)), (0, (92, 98, 108))):
        def blob(z0, z1, half):
            (cx, y0), (_, y1) = project(np.array([[x, 0, z0], [x, 0, z1]]))
            r = half * focal / ((np.array([x, 0, z0]) - CAMERA) @ forward)
            pen.rounded_rectangle((cx - r, y1, cx + r, y0), r * 0.8, fill=color)
        blob(2, 95, 17)
        blob(80, 150, 23)
        blob(152, 180, 11)
    return (np.asarray(picture, np.float32) / 255) ** 2.2


def draw(rows, base):
    image = base.copy()
    if rows:
        image += base * np.array(rows[0][0:3]) * min(3, rows[0][3]) * 0.6
    # Primero la materia y encima la luz, como quedan en el juego.
    for row in sorted(rows, key=lambda r: -r[5]):
        cell, alpha, color, opacity, erosion = int(row[4]), row[5], np.array(row[6:9]), row[9], row[10]
        c, r, u = (np.array(row[i:i + 3]) for i in (11, 14, 17))
        quad = project(np.array([c - r - u, c + r - u, c + r + u, c - r + u]))
        x0, y0 = np.maximum(np.floor(quad.min(0)).astype(int), 0)
        x1, y1 = np.minimum(np.ceil(quad.max(0)).astype(int) + 1, (W, H))
        if x1 <= x0 or y1 <= y0:
            continue
        # De la pantalla a la casilla (homografía del rectángulo).
        m = []
        for (x, y), (s, t) in zip(quad, ((0, 0), (1, 0), (1, 1), (0, 1))):
            m += [[x, y, 1, 0, 0, 0, -s * x, -s * y, s], [0, 0, 0, x, y, 1, -t * x, -t * y, t]]
        m = np.array(m)
        try:
            h = np.append(np.linalg.solve(m[:, :8], m[:, 8]), 1)
        except np.linalg.LinAlgError:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        w = h[6] * gx + h[7] * gy + 1
        s, t = (h[0] * gx + h[1] * gy + h[2]) / w, (h[3] * gx + h[4] * gy + h[5]) / w
        inside = (s >= 0) & (s < 1) & (t >= 0) & (t < 1)
        cy, cx = divmod(cell, 4)
        tex = ATLAS[np.clip((cy + t) * CELL, 0, 1023).astype(int), np.clip((cx + s) * CELL, 0, 1023).astype(int)] * inside
        a = np.clip((tex - erosion) * (1 + 3 * erosion), 0, 1) * opacity
        block = image[y0:y1, x0:x1]
        if alpha:
            block *= 1 - a[..., None]
            block += a[..., None] * color * 0.9
        else:
            block += a[..., None] * color
    # Brillo que desborda y curva de color parecida a la del motor.
    hot = np.clip(image - 1, 0, 12)
    small = Image.fromarray((np.clip(hot / 12, 0, 1) * 255).astype(np.uint8)).resize((W // 8, H // 8), Image.BOX)
    bloom = np.asarray(small.resize((W, H), Image.BICUBIC), np.float32) / 255 * 12
    image = image + bloom * 0.35
    mapped = np.clip(image * (2.51 * image + 0.03) / (image * (2.43 * image + 0.59) + 0.14), 0, 1)
    return Image.fromarray((mapped ** (1 / 2.2) * 255).astype(np.uint8))


def main():
    tool, out = sys.argv[1], sys.argv[2]
    ids = sys.argv[3:] or subprocess.run([tool], capture_output=True, text=True, check=True).stdout.split()
    base = background()
    sheet = Image.new("RGB", (W * len(TIMES), H * len(ids)))
    try:
        font = ImageFont.truetype("DejaVuSans.ttf", 17)
    except OSError:
        font = ImageFont.load_default(17)
    for column, time in enumerate(TIMES):
        rows = {i: [] for i in ids}
        for line in subprocess.run([tool, str(time), *ids], capture_output=True, text=True, check=True).stdout.splitlines():
            name, *numbers = line.split()
            rows[name].append([float(v) for v in numbers])
        for i, name in enumerate(ids):
            cell = draw(rows[name], base)
            ImageDraw.Draw(cell).text((10, 8), f"{name}  {time:.2f} s" if column == 0 else f"{time:.2f} s", fill=(255, 255, 255), font=font)
            sheet.paste(cell, (W * column, H * i))
    sheet.save(out)


if __name__ == "__main__":
    main()
