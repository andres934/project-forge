"""Dibuja las texturas propias de los efectos de combate, sin imágenes de terceros.

  T_EfectosCombate.png  rejilla de 4 x 4 casillas en gris (el orden de forge::FxCell, Effects.h)
  T_Vineta.png          borde de pantalla al recibir daño (blanco con transparencia)

Necesita numpy, scipy y Pillow (Python de escritorio, no el de Unreal). Siempre dibuja lo mismo.
Uso: python Tools/Arte/make_fx_textures.py    (deja los PNG junto a este archivo)
"""
import os

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates

CELL, GRID, SUPER = 512, 4, 2
N = CELL * SUPER
HERE = os.path.dirname(os.path.abspath(__file__))
axis = (np.arange(N, dtype=np.float32) + 0.5) / N * 2 - 1
X, Y = np.meshgrid(axis, axis)
R = np.hypot(X, Y)
A = np.arctan2(Y, X)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(seed, size, octaves=4):
    """Ruido suave de 0 a 1 en toda la casilla."""
    rng = np.random.default_rng(seed)
    total, weight = np.zeros((N, N), np.float32), 0
    for o in range(octaves):
        cells = max(2, int(size * 2 ** o))
        grid = rng.random((cells + 3, cells + 3)).astype(np.float32)
        c = (axis + 1) / 2 * cells + 1
        layer = map_coordinates(grid, np.meshgrid(c, c, indexing="ij"), order=3, mode="nearest")
        total += layer * 0.5 ** o
        weight += 0.5 ** o
    total /= weight
    return (total - total.min()) / (total.max() - total.min())


def ring_noise(seed, knots):
    """Ruido de 0 a 1 según el ángulo, sin costura."""
    rng = np.random.default_rng(seed)
    v = rng.random(knots)
    t = (A / (2 * np.pi) + 0.5) * knots
    i = np.floor(t).astype(int)
    f = t - i
    f = f * f * (3 - 2 * f)
    return v[i % knots] * (1 - f) + v[(i + 1) % knots] * f


def rays(seed, count, width, low, high):
    """Puntas desde el centro: ángulo, anchura y largo distintos."""
    rng = np.random.default_rng(seed)
    out = np.zeros((N, N), np.float32)
    for k in range(count):
        angle = 2 * np.pi * (k + rng.uniform(-0.38, 0.38)) / count
        reach = rng.uniform(low, high)
        along = X * np.cos(angle) + Y * np.sin(angle)
        across = np.abs(-X * np.sin(angle) + Y * np.cos(angle))
        w = width * rng.uniform(0.6, 1.5) * np.clip(1 - along / reach, 0, 1) ** 0.8
        out = np.maximum(out, np.where(along > 0, np.clip(1 - across / np.maximum(w, 1e-4), 0, 1), 0) * step(0, 0.35, 1 - along / reach))
    return out


def glow():
    return np.exp(-(R / 0.34) ** 2) * step(1, 0.75, R)


def spark():
    body = np.clip(1 - np.abs(X), 0, 1) ** 1.2
    return np.clip(np.exp(-(Y / (0.10 * body + 0.004)) ** 2) + 0.35 * np.exp(-(Y / (0.30 * body + 0.01)) ** 2), 0, 1) * step(0.95, 0.55, np.abs(X))


def ring():
    """Onda de choque: borde fino y cortante, cuerpo a jirones que la erosión va rompiendo."""
    ragged = 0.6 * ring_noise(5, 46) + 0.4 * ring_noise(6, 130)
    r = R + 0.014 * (ring_noise(3, 40) - 0.5)
    rim = step(0.905, 0.885, r) * step(0.845, 0.885, r)
    body = step(0.90, 0.87, r) * np.clip((r - (0.84 - 0.36 * ragged)) / 0.22, 0, 1) ** 2
    return np.clip(rim * (0.35 + 0.75 * ragged) + body * (0.15 + 0.85 * ragged) * 0.75, 0, 1)


def star():
    core = np.exp(-(R / 0.17) ** 2) * 1.4
    return np.clip(core + rays(11, 9, 0.10, 0.62, 0.93) + 0.7 * rays(12, 15, 0.045, 0.35, 0.72), 0, 1)


def smoke(seed):
    puff = np.zeros((N, N), np.float32)
    rng = np.random.default_rng(seed)
    for _ in range(11):
        a, d, r = rng.uniform(0, 2 * np.pi), rng.uniform(0.0, 0.40), rng.uniform(0.20, 0.34)
        puff += np.exp(-((X - d * np.cos(a)) ** 2 + (Y - d * np.sin(a)) ** 2) / r ** 2) * 0.42
    n = noise(seed + 50, 5, 5)
    return np.clip(step(0.12, 1.0, puff + 0.75 * (n - 0.5)) * (0.45 + 0.7 * n), 0, 1) * step(0.96, 0.6, R)


def shard(points, facet):
    """Esquirla: polígono convexo con una arista de luz."""
    p = np.array(points, float)
    inside = np.full((N, N), 1e9)
    for a, b in zip(p, np.roll(p, -1, 0)):
        n = np.array([-(b - a)[1], (b - a)[0]])
        inside = np.minimum(inside, ((X - a[0]) * n[0] + (Y - a[1]) * n[1]) / np.linalg.norm(n))
    light = np.where(X * np.cos(facet) + Y * np.sin(facet) > 0.05, 1.0, 0.62)
    return step(0, 0.02, inside) * np.clip(light + 0.5 * step(0.07, 0.0, inside), 0, 1)


def crack():
    """Grietas que salen del centro en zigzag y se ramifican."""
    rng = np.random.default_rng(21)
    dist = np.full((N, N), 9.0, np.float32)

    def line(a, b, wa, wb):
        d = b - a
        t = np.clip(((X - a[0]) * d[0] + (Y - a[1]) * d[1]) / (d @ d), 0, 1)
        np.minimum(dist, np.hypot(X - a[0] - t * d[0], Y - a[1] - t * d[1]) - (wa + (wb - wa) * t), out=dist)

    def grow(at, angle, length, width, depth):
        for _ in range(rng.integers(3, 6)):
            to = at + length * rng.uniform(0.7, 1.2) * np.array([np.cos(angle), np.sin(angle)])
            if np.hypot(*to) > 0.92:
                return
            line(at, to, width, width * 0.62)
            if depth and rng.random() < 0.7:
                grow(to, angle + rng.choice([-1, 1]) * rng.uniform(0.5, 1.0), length * 0.6, width * 0.5, depth - 1)
            at, width, angle = to, width * 0.62, angle + rng.uniform(-0.55, 0.55)

    for k in range(9):
        a = 2 * np.pi * (k + rng.uniform(-0.3, 0.3)) / 9
        grow(np.array([0.06 * np.cos(a), 0.06 * np.sin(a)]), a, 0.21, 0.026, 2)
    n = noise(23, 14, 3)
    line_mask = step(0.006, -0.004, dist + 0.012 * (n - 0.5))
    fade = np.clip(1.15 - R, 0, 1)
    return np.clip(line_mask * fade + 0.30 * np.exp(-np.clip(dist, 0, 9) / 0.035) * fade + 0.55 * np.exp(-(R / 0.13) ** 2), 0, 1)


def arc():
    """Media luna que se afila por la cola: la estela de una patada circular."""
    t = (A / (2 * np.pi)) % 1.0
    head = step(0.0, 0.015, t) * np.clip(1 - t / 0.74, 0, 1) ** 1.2
    width = 0.06 + 0.42 * head
    r = np.clip((0.90 - R) / width, -1, 5)
    blade = step(-0.02, 0.10, r) * np.clip(1 - r, 0, 1) ** 1.3
    streak = 0.6 + 0.4 * np.sin(R * 130 + 5 * noise(31, 6))
    return np.clip(blade * (head > 0) * (0.35 + 0.65 * head) * streak * 1.3 + 0.8 * step(0.03, 0, np.abs(R - 0.885)) * head, 0, 1)


def speed():
    spokes = np.clip((ring_noise(41, 120) - 0.52) * 3.4, 0, 1)
    start = 0.30 + 0.28 * ring_noise(42, 60)
    end = 0.70 + 0.24 * ring_noise(43, 75)
    return spokes * step(0, 0.10, R - start) * np.clip((end - R) / 0.22, 0, 1)


def trail():
    v = np.clip(1 - np.abs(Y) / 0.9, 0, 1)
    return np.clip(v ** 2.2 * 0.75 + 0.6 * np.exp(-(Y / 0.14) ** 2), 0, 1)


def splash():
    """Salpicón de tinta: puntas curvas, gotas sueltas y centro mordido por ruido."""
    rng = np.random.default_rng(61)
    n = noise(62, 7, 4)
    bend = A + 0.12 * R
    spikes = np.zeros((N, N), np.float32)
    for k in range(17):
        a = 2 * np.pi * (k + rng.uniform(-0.4, 0.4)) / 17
        d = np.abs((bend - a + np.pi) % (2 * np.pi) - np.pi)
        reach = rng.uniform(0.45, 0.90)
        spikes = np.maximum(spikes, np.clip(1 - d / (rng.uniform(0.16, 0.34) * np.clip(1.02 - R / reach, 0, 1) ** 1.4 + 1e-4), 0, 1))
    drops = np.zeros((N, N), np.float32)
    for _ in range(26):
        a, r, s = rng.uniform(0, 2 * np.pi), rng.uniform(0.55, 0.88), rng.uniform(0.010, 0.032)
        drops = np.maximum(drops, step(s, s * 0.5, np.hypot(X - r * np.cos(a), Y - r * np.sin(a))))
    body = step(0.40, 0.18, R + 0.30 * (n - 0.5))
    return np.clip(np.maximum(np.maximum(step(0.1, 0.5, spikes), body), drops) * (0.45 + 0.75 * n), 0, 1)


def dust_ring():
    n = noise(71, 8, 5)
    r = R + 0.14 * (n - 0.5)
    return np.clip(step(0.92, 0.78, r) * step(0.42, 0.76, r) * (0.30 + 0.95 * n) + 0.35 * step(0.03, 0, np.abs(r - 0.82)), 0, 1) * step(0.98, 0.9, R)


def glint():
    def beam(u, v, reach, w):
        return np.exp(-np.abs(v) / (w * np.clip(1 - np.abs(u) / reach, 1e-3, 1))) * step(reach, reach * 0.3, np.abs(u))
    d1, d2 = (X + Y) / np.sqrt(2), (X - Y) / np.sqrt(2)
    return np.clip(beam(X, Y, 0.94, 0.030) + beam(Y, X, 0.94, 0.030) + 0.6 * (beam(d1, d2, 0.46, 0.022) + beam(d2, d1, 0.46, 0.022)) + np.exp(-(R / 0.10) ** 2), 0, 1)


def ember():
    return np.clip(step(0.42, 0.22, R) + 0.4 * np.exp(-(R / 0.42) ** 2) * step(0.95, 0.6, R), 0, 1)


CELLS = [glow, spark, ring, star, lambda: smoke(5), lambda: smoke(9),
         lambda: shard([(-0.72, -0.18), (0.10, -0.62), (0.70, 0.05), (-0.05, 0.55)], 0.9),
         lambda: shard([(-0.35, -0.75), (0.42, -0.10), (-0.12, 0.78)], 2.6),
         crack, arc, speed, trail, splash, dust_ring, glint, ember]


def shrink(image):
    return image.reshape(CELL, SUPER, CELL, SUPER).mean((1, 3))


def main():
    sheet = np.zeros((CELL * GRID, CELL * GRID), np.float32)
    edge = np.minimum(np.minimum(X + 1, 1 - X), np.minimum(Y + 1, 1 - Y))
    guard = step(0.008, 0.035, edge)  # Borde negro: las casillas vecinas no se mezclan al reducir la textura
    sides = step(0.008, 0.035, np.minimum(Y + 1, 1 - Y))
    for i, cell in enumerate(CELLS):
        # La estela llega a los lados para que sus tramos empalmen; las demás van con margen.
        tile = shrink(np.clip(cell(), 0, 1) * (sides if cell is trail else guard))
        y, x = divmod(i, GRID)
        sheet[y * CELL:(y + 1) * CELL, x * CELL:(x + 1) * CELL] = tile
    Image.fromarray((sheet * 255 + 0.5).astype(np.uint8)).save(os.path.join(HERE, "T_EfectosCombate.png"))

    x, y = np.meshgrid(np.linspace(-1, 1, 512), np.linspace(-1, 1, 512))
    far = (np.abs(x) ** 3 + np.abs(y) ** 3) ** (1 / 3)
    rough = gaussian_filter(np.random.default_rng(81).random((512, 512)), 14, mode="wrap")
    rough = (rough - rough.min()) / (rough.max() - rough.min())
    alpha = np.clip((far - 0.62 + 0.12 * (rough - 0.5)) / 0.42, 0, 1) ** 1.7
    image = np.full((512, 512, 4), 255, np.uint8)
    image[..., 3] = (alpha * 255).astype(np.uint8)
    Image.fromarray(image).save(os.path.join(HERE, "T_Vineta.png"))


if __name__ == "__main__":
    main()
