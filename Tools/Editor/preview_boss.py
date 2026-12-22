"""Dibuja en un PNG las posturas de la bestia de la anomalía (forge::bossPose), para revisarlas sin abrir Unreal.

Necesita numpy y Pillow. Uso (Python de escritorio):
  forge_boss > posturas.txt
  python Tools/Editor/preview_boss.py posturas.txt lamina.png [postura ...]
Cada recuadro lleva una silueta de 1,80 m al lado para ver la escala.
"""
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H, COLUMNS = 480, 400, 4
SCALE = 0.72  # px por cm
PAINT = {0: (70, 58, 82), 1: (112, 104, 120), 2: (214, 204, 184), 3: (150, 60, 235), 4: (255, 70, 200), 5: (255, 190, 60)}
GLOWS = {3, 4, 5}
TITLES = {
    "dormida": "Dormida", "acecha": "Acecha", "ruge": "Rugido (cambio de fase)", "zarpazo_aviso": "Zarpazo: aviso",
    "zarpazo_contacto": "Zarpazo: contacto", "imparable_aviso": "Zarpazo imparable: aviso", "embestida_aviso": "Embestida: aviso",
    "embestida": "Embestida", "clavada": "Clavada (castigo)", "suelo_aviso": "Golpe de suelo: aviso", "suelo_golpe": "Golpe de suelo: onda",
    "invoca": "Invoca larvas", "nucleo_expuesto": "Núcleo expuesto (castigo)", "salto_aviso": "Salto: aviso", "salto_sube": "Salto: sube",
    "salto_cae": "Salto: cae", "parry": "Desviada con parry", "ruptura": "Ruptura (remate)", "muerta": "Derrotada"}


def shapes():
    """Triángulos y normales de cada forma, con semiejes de longitud 1."""
    made = {}
    faces = []
    for axis in range(3):
        for sign in (-1, 1):
            n = np.zeros(3)
            n[axis] = sign
            u, v = np.roll(n, 1), np.roll(n, 2)
            q = [n + a * u + b * v for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            faces += [((q[0], q[1], q[2]), (n,) * 3), ((q[0], q[2], q[3]), (n,) * 3)]
    made[0] = faces
    ring = [2 * np.pi * i / 14 for i in range(15)]
    lat = [np.pi * (i / 9 - 0.5) for i in range(10)]
    point = lambda a, b: np.array([np.cos(b) * np.cos(a), np.cos(b) * np.sin(a), np.sin(b)])
    faces = []
    for a0, a1 in zip(ring, ring[1:]):
        for b0, b1 in zip(lat, lat[1:]):
            q = [point(a0, b0), point(a1, b0), point(a1, b1), point(a0, b1)]
            faces += [((q[0], q[1], q[2]),) * 2, ((q[0], q[2], q[3]),) * 2]
    made[1] = faces
    for shape, top in ((2, 1.0), (3, 0.0)):
        faces = []
        for a0, a1 in zip(ring, ring[1:]):
            c0, c1 = (np.array([np.cos(a), np.sin(a), 0]) for a in (a0, a1))
            up = np.array([0, 0, 1.0])
            slope = 0.0 if top else 0.5
            q = [c0 - up, c1 - up, c1 * top + up, c0 * top + up]
            n0, n1 = c0 + slope * up, c1 + slope * up
            faces += [((q[0], q[1], q[2]), (n0, n1, n1)), ((q[0], q[2], q[3]), (n0, n1, n0)), ((-up, c0 - up, c1 - up), (-up,) * 3)]
            if top:
                faces.append(((up, c0 + up, c1 + up), (up,) * 3))
        made[shape] = faces
    return {k: (np.array([f[0] for f in v]), np.array([f[1] for f in v])) for k, v in made.items()}


SHAPES = shapes()


def view(points):
    """Vista de tres cuartos por delante y algo desde arriba: pantalla x, y y profundidad."""
    yaw, tilt = np.radians(-128), np.radians(14)
    x = points[..., 0] * np.cos(yaw) - points[..., 1] * np.sin(yaw)
    y = points[..., 0] * np.sin(yaw) + points[..., 1] * np.cos(yaw)
    z = points[..., 2]
    return np.stack([x, z * np.cos(tilt) - y * np.sin(tilt), y * np.cos(tilt) + z * np.sin(tilt)], -1)


def draw(parts):
    big = 2
    image = np.zeros((H * big, W * big, 3), np.float32)
    image[:] = np.linspace(46, 24, H * big, dtype=np.float32)[:, None, None]
    depth = np.full((H * big, W * big), -1e9, np.float32)
    light = np.array([-0.35, 0.75, 0.55])
    light = light / np.linalg.norm(light)

    def fill(tris, shades):
        px = tris[..., 0] * SCALE * big + W * big * 0.46
        py = H * big * 0.84 - tris[..., 1] * SCALE * big
        for (x, y, z, color) in zip(px, py, tris[..., 2], shades):
            x0, x1 = max(0, int(x.min())), min(W * big - 1, int(x.max()) + 1)
            y0, y1 = max(0, int(y.min())), min(H * big - 1, int(y.max()) + 1)
            area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
            if x0 > x1 or y0 > y1 or abs(area) < 1e-6:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            w1 = ((gx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (gy - y[0])) / area
            w2 = ((x[1] - x[0]) * (gy - y[0]) - (gx - x[0]) * (y[1] - y[0])) / area
            w0 = 1 - w1 - w2
            deep = w0 * z[0] + w1 * z[1] + w2 * z[2]
            block = depth[y0:y1 + 1, x0:x1 + 1]
            mask = (w0 >= 0) & (w1 >= 0) & (w2 >= 0) & (deep > block)
            block[mask] = deep[mask]
            image[y0:y1 + 1, x0:x1 + 1][mask] = w0[mask, None] * color[0] + w1[mask, None] * color[1] + w2[mask, None] * color[2]

    def add(shape, matrix, origin, color, glow):
        tris, normals = SHAPES[shape]
        world = tris @ matrix + origin
        n = normals @ np.linalg.inv(matrix).T
        n = view(n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9))
        seen = n * np.where(n[..., 2:].mean(1, keepdims=True) < 0, -1, 1)
        lit = 0.32 + 0.85 * np.clip(seen @ light, 0, 1)
        if glow is not None:
            lit = 0.55 + 0.35 * lit + 0.12 * min(glow, 5)
        fill(view(world), np.clip(np.array(color) * lit[..., None], 0, 255))

    floor = np.array([[[-330, -260, 0], [330, -260, 0], [330, 260, 0]], [[-330, -260, 0], [330, 260, 0], [-330, 260, 0]]], float)
    floor_seen = view(floor)
    floor_seen[..., 2] -= 200
    fill(floor_seen, np.full((2, 3, 3), 58.0))
    for shape, paint, glow, numbers in parts:
        matrix = np.array(numbers[3:]).reshape(3, 3)
        add(shape, matrix, np.array(numbers[:3]), PAINT[paint], glow if paint in GLOWS else None)
    # Silueta de 1,80 m, delante y a un lado.
    for shape, at, size in ((2, (215, -150, 72), (17, 17, 72)), (1, (215, -150, 161), (13, 13, 17))):
        add(shape, np.diag(np.array(size, float)), np.array(at, float), (120, 170, 200), None)
    return Image.fromarray(image.astype(np.uint8)).resize((W, H), Image.LANCZOS)


def label_font():
    # La fuente de serie de Pillow no trae todas las tildes.
    for name in ("DejaVuSans.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, 19)
        except OSError:
            pass
    return ImageFont.load_default(20)


def main():
    poses = {}
    with open(sys.argv[1], encoding="utf-8") as source:
        for line in source:
            f = line.split()
            poses.setdefault(f[0], []).append((int(f[1]), int(f[2]), float(f[3]), [float(v) for v in f[4:]]))
    names = sys.argv[3:] or list(poses)
    rows = (len(names) + COLUMNS - 1) // COLUMNS
    sheet = Image.new("RGB", (W * min(COLUMNS, len(names)), H * rows), (24, 24, 24))
    font = label_font()
    for i, name in enumerate(names):
        cell = draw(poses[name])
        ImageDraw.Draw(cell).text((14, 10), TITLES.get(name, name), fill=(240, 235, 225), font=font)
        sheet.paste(cell, (W * (i % COLUMNS), H * (i // COLUMNS)))
    sheet.save(sys.argv[2])


if __name__ == "__main__":
    main()
