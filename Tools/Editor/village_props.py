"""Lo que convierte las casas en un pueblo: pozo, árbol, calles, arco, vallas, torres, taberna, patios, postes y animales.

Solo formas (ver village_geometry.py), en metros y con el frente hacia -Y. Cada función recibe la malla fija «m» y la
malla suelta «w», que lleva lo que mueve el viento (telas y banderines). Dónde va cada cosa está en village_life.py.
"""
import math

from village_geometry import CRISTAL, HOJA, MADERA, METAL, PIEDRA, TEJA, TELA, YESO, Mesh, Side, add, cross, dot, loose, sub, unit
from zone_buildings import (ACERO, AGUA, AZUL, BARRO, BRONCE, CAL, CARBON, CREMA, FLOR, HIERRO, HOJAS, MORTERO, OCRE, ROJO, SACO, SILLAR,
                            SILLAR_OSCURO, TABLA, TABLA_CLARA, TEJA_MUSGO, TEJA_PARDA, TEJA_ROJA, TESTA, VERDE, VIDRIO, VIGA, Roof, barrel,
                            chimney, core, crate, door, firewood, frame, ivy, jar, lantern, masonry, planks, rounded, sack, sides, window)

PAJA = (0.500, 0.360, 0.135)
TINTA = (0.050, 0.030, 0.020)   # Letras quemadas en la madera
HIERBA = (0.115, 0.175, 0.052)
LOSA = (0.265, 0.232, 0.182)
COPA = (0.120, 0.190, 0.056)
TIERRA_HUERTO = (0.120, 0.078, 0.050)

# ---- Letras talladas ------------------------------------------------------------------------------------------------
# Trazos en una rejilla de 4 de ancho por 6 de alto.
LETTERS = {
    "A": ["0,0 2,6 4,0", "0.8,2 3.2,2"], "B": ["0,0 0,6 3,6 4,5 3,3 0,3", "3,3 4,1.6 3,0 0,0"], "C": ["4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1"],
    "D": ["0,0 0,6 2.4,6 4,4.4 4,1.6 2.4,0 0,0"], "E": ["4,0 0,0 0,6 4,6", "0,3 3,3"], "F": ["0,0 0,6 4,6", "0,3 3,3"],
    "G": ["4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1 4,2.8 2.4,2.8"], "H": ["0,0 0,6", "4,0 4,6", "0,3 4,3"], "I": ["2,0 2,6"],
    "J": ["3.4,6 3.4,1 2.4,0 1,0 0.2,1"], "L": ["0,6 0,0 4,0"], "M": ["0,0 0,6 2,2.6 4,6 4,0"], "N": ["0,0 0,6 4,0 4,6"],
    "Ñ": ["0,0 0,5 4,0 4,5", "0.8,6 3.2,6.5"], "O": ["1,0 0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0"], "P": ["0,0 0,6 3,6 4,5 4,4 3,3 0,3"],
    "Q": ["1,0 0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0", "2.6,1.6 4.2,-0.4"], "R": ["0,0 0,6 3,6 4,5 4,4 3,3 0,3", "2,3 4,0"],
    "S": ["4,5 3,6 1,6 0,5 0,4 1,3.2 3,2.8 4,2 4,1 3,0 1,0 0,1"], "T": ["2,0 2,6", "0,6 4,6"], "U": ["0,6 0,1 1,0 3,0 4,1 4,6"],
    "V": ["0,6 2,0 4,6"], "Z": ["0,6 4,6 0,0 4,0"], " ": [],
}
for _plain, _accented, _middle in (("A", "Á", 2.0), ("E", "É", 2.0), ("I", "Í", 2.0), ("O", "Ó", 2.0), ("U", "Ú", 2.0)):
    LETTERS[_accented] = LETTERS[_plain] + [f"{_middle - 0.1},7.1 {_middle + 0.9},8.1"]
NARROW = "IÍ"


def text_width(words, high):
    k = high / 6
    return sum((1.6 if c in NARROW else 2.6 if c == " " else 5.6) * k for c in words) - 1.6 * k


def text(side, u, z, high, words, color, base=0.0, deep=0.012, bold=0.16):
    """Rótulo centrado en u, con la base de las letras en z. En Side la u crece hacia la izquierda de quien mira."""
    k, x = high / 6, -text_width(words, high) / 2
    for letter in words:
        shift = -2.0 if letter in NARROW else 0.0
        for stroke in LETTERS[letter]:
            pts = [tuple(map(float, p.split(","))) for p in stroke.split()]
            for (a, b), (c, d) in zip(pts, pts[1:]):
                n = math.hypot(c - a, d - b)
                ea, eb = (c - a) / n * bold * 2.2, (d - b) / n * bold * 2.2
                side.strut(u - x - (a - ea + shift) * k, z + (b - eb) * k, u - x - (c + ea + shift) * k, z + (d + eb) * k, bold * high, base - 0.01, base + deep, color, 0.003)
        x += (1.6 if letter in NARROW else 2.6 if letter == " " else 5.6) * k


def cut(side, pts, d0, d1, color, kind=MADERA):
    """Tabla recortada con la silueta convexa pts [(u, z)...]."""
    m = side.m
    color = m.tone(color)
    middle = (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts))
    m.face([side.p(u, z, d1) for u, z in pts], side.n, color, kind, side.u)
    m.face([side.p(u, z, d0) for u, z in pts], tuple(-c for c in side.n), color, kind, side.u)
    for (a, b), (c, d) in zip(pts, pts[1:] + pts[:1]):
        out = sub(side.p((a + c) / 2, (b + d) / 2, d0), side.p(*middle, d0))
        m.face([side.p(a, b, d0), side.p(c, d, d0), side.p(c, d, d1), side.p(a, b, d1)], out, tuple(min(1, x * 1.15) for x in color), kind, side.u)


# ---- Piezas comunes -------------------------------------------------------------------------------------------------

def rope(m, p, q, sag=0.12, n=8, thick=0.018, color=SACO):
    pts = [add(add(p, sub(q, p), i / n), (0, 0, -sag * 4 * (i / n) * (1 - i / n))) for i in range(n + 1)]
    for a, b in zip(pts, pts[1:]):
        m.beam(a, b, thick, thick, color, TELA, bevel=0.0, wobble=0.0, spread=0.03)
    return pts


def ball(m, x, y, z, r, color, kind=HOJA, sides=18, lump=0.05, squash=(1.0, 1.0), tall=1.0):
    rings = [(r * math.sin(math.pi * i / 8), r * tall * (1 - math.cos(math.pi * i / 8))) for i in range(9)]
    m.lathe((x, y, z - r * tall), rings, color, kind, sides, squash=squash, lump=lump)


def tuft(m, x, y, size=1.0, color=HIERBA):
    """Mata de briznas con la normal hacia arriba, como las del campo."""
    rng = m.rng
    for _ in range(7):
        a, reach = rng.uniform(0, 6.28), rng.uniform(0, 0.09) * size
        px, py, h, b = x + math.cos(a) * reach, y + math.sin(a) * reach, rng.uniform(0.10, 0.24) * size, rng.uniform(0.012, 0.02) * size
        lean, turn = rng.uniform(0.02, 0.09) * size, rng.uniform(0, 3.14)
        side = (math.cos(turn) * b, math.sin(turn) * b)
        pts = [(px - side[0], py - side[1], -0.01), (px + side[0], py + side[1], -0.01), (px + math.cos(a) * lean, py + math.sin(a) * lean, h)]
        tone = m.tone(color, 0.25)
        for out in ((side[1], -side[0], 0.2), (-side[1], side[0], 0.2)):
            m.face(pts, out, tone, HOJA, (0, 0, 1), smooth=[(0, 0, 1)] * 3)


def pebble(m, x, y, r, color=LOSA):
    m.lathe((x, y, -r * 0.35), [(r * 0.7, 0), (r, r * 0.45), (r * 0.75, r * 0.85), (0.0, r * 1.05)], color, PIEDRA, 9, lump=0.16)


def cobble(m, pts, top, color, inset=0.012):
    """Losa del suelo con cualquier silueta convexa: casi a ras, con el canto redondeado."""
    cx, cy = sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)

    def ring(gap, z):
        out = []
        for x, y in pts:
            d = math.hypot(x - cx, y - cy)
            k = max(0.2, 1 - gap / d)
            out.append((cx + (x - cx) * k, cy + (y - cy) * k, z))
        return out

    color = m.tone(color, 0.20)
    low, high = ring(inset, -0.01), ring(inset + 0.022, top)
    shift = (m.rng.uniform(0, 40), m.rng.uniform(0, 40))
    m.face(high, (0, 0, 1), color, PIEDRA, shift=shift)
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        out = (low[i][0] + low[j][0] - 2 * cx, low[i][1] + low[j][1] - 2 * cy, 0.5)
        m.face([low[i], low[j], high[j], high[i]], out, tuple(c * 0.92 for c in color), PIEDRA, shift=shift)


def wheel(m, x, y, z, r, spokes=8):
    """Rueda de carro en el plano XZ."""
    n = 14
    for i in range(n):
        a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        for rad, thick, wide, color, kind in ((r - 0.045, 0.09, 0.075, TABLA, MADERA), (r + 0.006, 0.018, 0.085, HIERRO, METAL)):
            m.beam((x + math.cos(a) * rad, y, z + math.sin(a) * rad), (x + math.cos(b) * rad, y, z + math.sin(b) * rad), wide, thick, color, kind,
                   up=(math.cos((a + b) / 2), 0, math.sin((a + b) / 2)), bevel=0.006, wobble=0.0, spread=0.04)
    for i in range(spokes):
        a = 2 * math.pi * i / spokes
        m.beam((x, y, z), (x + math.cos(a) * (r - 0.06), y, z + math.sin(a) * (r - 0.06)), 0.045, 0.055, TABLA, up=(0, 1, 0), bevel=0.01, spread=0.05)
    m.lathe((x, y - 0.11, z), [(0.07, 0), (0.10, 0.03), (0.10, 0.19), (0.07, 0.22)], VIGA, MADERA, 14, (0, 1, 0))


def hip(m, half, z, rise, color, rows=9, tile=0.32):
    """Tejado a cuatro aguas de base cuadrada, con tejas sueltas y algo de caída hacia fuera en el alero."""
    def at(t, u, lift=0.0):  # t: 0 alero, 1 punta; u: -1..1 a lo largo
        w = half * (1 - t)
        return (u * w, -w, z + rise * (t - 0.10 * math.sin(math.pi * t)) + lift)

    for side in range(4):
        with m.at(0, 0, 0, 90 * side):
            for r in range(rows):
                a, b = r / rows, (r + 1) / rows
                m.face([at(a, -1), at(a, 1), at(b, 1), at(b, -1)], (0, -0.4, 1), TEJA_PARDA, TEJA)
                m.face([at(a, -1, -0.05), at(a, 1, -0.05), at(b, 1, -0.05), at(b, -1, -0.05)], (0, 0.4, -1), TABLA, MADERA, (1, 0, 0))
                w, over = half * (1 - a) * 2, min(1.0, b + 0.45 / rows)
                n = max(1, round(w / tile))
                off = 0.5 / n if r % 2 else 0.0
                for i in range(n + (r % 2)):
                    u0, u1 = max(-1, -1 + 2 * (i / n - off)), min(1, -1 + 2 * ((i + 1) / n - off))
                    if u1 - u0 < 0.02:
                        continue
                    g = 0.012 / max(w, 0.1)
                    top = [at(a, u0 + g, 0.075), at(a, u1 - g, 0.075), at(over, u1 - g, 0.03), at(over, u0 + g, 0.03)]
                    tone, shift = m.tone(color, 0.26), (m.rng.uniform(0, 40), m.rng.uniform(0, 40))
                    m.face(top, (0, -0.6, 1), tone, TEJA, (1, 0, 0), shift=shift)
                    m.face([top[0], top[1], add(top[1], (0, 0, -0.07)), add(top[0], (0, 0, -0.07))], (0, -1, 0), tuple(c * 0.72 for c in tone), TEJA, (1, 0, 0))
            m.beam(at(0, -1.0, 0.0), at(0, 1.0, 0.0), 0.09, 0.17, VIGA, bevel=0.012, spread=0.04)
            m.beam(at(0.0, -1, 0.09), at(0.5, -1, 0.09), 0.14, 0.10, color, TEJA)
            m.beam(at(0.5, -1, 0.09), at(0.99, -1, 0.09), 0.13, 0.10, color, TEJA)


def big_lantern(m, x, y, z):
    """Farol de calle colgado: su techo queda en z."""
    m.rod((x, y, z - 0.02), (x, y, z + 0.12), 0.012, HIERRO, METAL, 6)
    m.lathe((x, y, z - 0.46), [(0.10, 0), (0.125, 0.03), (0.105, 0.05)], HIERRO, METAL, 8)
    m.lathe((x, y, z - 0.41), [(0.080, 0), (0.105, 0.28)], VIDRIO, CRISTAL, 8)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        m.beam((x + math.cos(a) * 0.088, y + math.sin(a) * 0.088, z - 0.42), (x + math.cos(a) * 0.113, y + math.sin(a) * 0.113, z - 0.12), 0.016, 0.016, HIERRO, METAL, bevel=0.0)
    m.lathe((x, y, z - 0.14), [(0.155, 0), (0.16, 0.02), (0.05, 0.12), (0.0, 0.14)], HIERRO, METAL, 8)


def flag(w, p, long, high, color, color2=None, to=(1, 0, 0)):
    """Bandera sujeta por un canto en p (arriba) y suelta hacia «to»."""
    n = 7
    grid = [[add(add(p, to, long * c / n), (0, 0, -high * r / 3 - 0.10 * long * (c / n) ** 2)) for c in range(n + 1)] for r in range(4)]
    w.cloth(grid, lambda c: color2 if color2 and c >= n - 2 else color, 0.012, lambda r, c: 0.9 * c / n)


def hanging(w, side, u0, u1, z, drop, color, stripe=None, point=False, base=0.0):
    """Estandarte colgado de su canto de arriba, en el paño «side»."""
    cols, rows = 6, 6
    grid = []
    for r in range(rows + 1):
        row = []
        for c in range(cols + 1):
            t = c / cols
            tail = drop * (0.22 * (1 - abs(2 * t - 1)) if point else 0.0) * (r / rows)
            row.append(side.p(u0 + (u1 - u0) * t, z - drop * r / rows - tail, base + 0.03 * math.sin(t * 9 + r * 0.5) * (0.3 + r / rows)))
        grid.append(row)
    w.cloth(grid, lambda c: stripe if stripe and c in (0, cols - 1) else color, 0.012, lambda r, c: 0.65 * (r / rows) ** 1.3)


def pots(m, places, seed=0):
    """Macetas con plantas: (x, y, radio)."""
    for i, (x, y, r) in enumerate(places):
        h = r * 1.7
        m.lathe((x, y, 0), rounded([(r * 0.68, 0), (r * 0.95, h * 0.55), (r, h * 0.88), (r * 1.08, h * 0.90), (r * 1.08, h)]), BARRO, YESO, 20, lump=0.015, cap=TIERRA_HUERTO)
        ball(m, x, y, h + r * 0.55, r * 0.95, HOJAS, lump=0.16)
        for _ in range(16):
            a, up = m.rng.uniform(0, 6.28), m.rng.uniform(0.1, 1.2)
            d = r * 0.92 * math.cos(up * 0.9)
            ball(m, x + math.cos(a) * d, y + math.sin(a) * d, h + r * (0.55 + 0.9 * math.sin(up)), r * 0.17, (FLOR, CREMA, (0.42, 0.30, 0.06), (0.22, 0.13, 0.33))[(i + seed) % 4], sides=8, lump=0.0)


def bench(m, L=1.4, seat=0.45, deep=0.34, solid=True):
    m.box(-L / 2, L / 2, -deep / 2, deep / 2, seat - 0.06, seat, TABLA_CLARA, MADERA, 0.015, 0.004)
    for x in (-L / 2 + 0.16, L / 2 - 0.16):
        m.box(x - 0.045, x + 0.045, -deep / 2 + 0.03, deep / 2 - 0.03, 0, seat - 0.05, VIGA, MADERA, 0.012)
    m.box(-L / 2 + 0.16, L / 2 - 0.16, -0.025, 0.025, 0.18, 0.25, VIGA, MADERA, 0.008)
    if solid:
        m.solid(-L / 2, L / 2, -deep / 2, deep / 2, 0, seat)


def mug(m, x, y, z):
    m.lathe((x, y, z), [(0.045, 0), (0.05, 0.02), (0.046, 0.12)], TABLA, MADERA, 14, cap=CREMA)
    m.lathe((x, y, z + 0.05), [(0.05, 0), (0.053, 0.005), (0.053, 0.02), (0.05, 0.025)], HIERRO, METAL, 14)
    m.beam((x + 0.05, y, z + 0.03), (x + 0.085, y, z + 0.05), 0.014, 0.014, TABLA, bevel=0.0)
    m.beam((x + 0.085, y, z + 0.045), (x + 0.085, y, z + 0.09), 0.014, 0.014, TABLA, bevel=0.0)
    m.beam((x + 0.05, y, z + 0.10), (x + 0.085, y, z + 0.09), 0.014, 0.014, TABLA, bevel=0.0)


# ---- Plaza ----------------------------------------------------------------------------------------------------------

def pozo(m, w):
    """Pozo de sillares con tejadillo, torno, cuerda y cubo."""
    r, n = 0.98, 14
    m.lathe((0, 0, -0.05), [(r - 0.07, 0), (r - 0.07, 0.80)], MORTERO, PIEDRA, 28)
    for k in range(3):
        for i in range(n):
            a = 2 * math.pi * (i + 0.5 * (k % 2)) / n
            c, s = math.cos(a), math.sin(a)
            m.block((c * (r - 0.02), s * (r - 0.02), 0.13 + k * 0.265), (0.16 + m.rng.uniform(-0.01, 0.015), math.pi * r / n - 0.012, 0.122), ((c, s, 0), (-s, c, 0), (0, 0, 1)), SILLAR, PIEDRA, 0.028, 0.010, 0.17)
    for i in range(10):
        a = 2 * math.pi * (i + 0.25) / 10
        c, s = math.cos(a), math.sin(a)
        m.block((c * (r - 0.02), s * (r - 0.02), 0.845), (0.215, math.pi * r / 10 + 0.045, 0.055), ((c, s, 0), (-s, c, 0), (0, 0, 1)), SILLAR_OSCURO, PIEDRA, 0.025, 0.008, 0.12)
    m.lathe((0, 0, 0.806), [(0.0, 0), (0.74, 0.0)], AGUA, METAL, 28)
    for x in (-1.0, 1.0):
        m.box(x - 0.085, x + 0.085, -0.085, 0.085, 0, 2.35, VIGA, MADERA, 0.02, 0.005)
        m.beam((x * 0.98, 0, 1.85), (x * 0.45, 0, 2.30), 0.09, 0.10, VIGA)
        for y in (-0.60, 0.60):
            m.beam((x, 0, 1.92), (x, y, 2.30), 0.08, 0.09, VIGA)
    roof = Roof(2.0, 1.5, 2.30, 0.72, eave=0.22, verge=0.30, lift=0.05)
    roof.draw(m, TEJA_ROJA, 0.24, 0.23, rafters=False)
    m.beam((-1.1, 0, 2.28), (1.1, 0, 2.28), 0.13, 0.14, VIGA)
    m.rod((-1.02, 0, 1.42), (1.02, 0, 1.42), 0.075, TABLA, MADERA, 14, cap=TESTA)
    m.rod((1.0, 0, 1.42), (1.17, 0, 1.42), 0.030, HIERRO, METAL, 10)
    for i in range(7):
        m.lathe((-0.13 + i * 0.036, 0, 1.42), [(0.075, 0), (0.094, 0.008), (0.094, 0.026), (0.075, 0.034)], SACO, TELA, 14, (1, 0, 0))
    m.beam((1.15, 0, 1.44), (1.15, 0, 1.16), 0.04, 0.045, HIERRO, METAL)
    m.rod((1.14, 0, 1.18), (1.36, 0, 1.18), 0.022, TABLA_CLARA, MADERA, 10)
    m.beam((0, -0.09, 1.42), (0, -0.09, 1.24), 0.02, 0.02, SACO, TELA, bevel=0.0)
    m.lathe((0, -0.09, 0.90), [(0.105, 0), (0.135, 0.25)], TABLA, MADERA, 16, cap=AGUA)
    for z in (0.94, 1.09):
        m.lathe((0, -0.09, z), [(0.115, 0), (0.132, 0.004), (0.134, 0.028), (0.115, 0.032)], HIERRO, METAL, 16)
    for s in (-1, 1):
        m.beam((s * 0.13, -0.09, 1.14), (0, -0.09, 1.25), 0.014, 0.014, HIERRO, METAL, bevel=0.0)
    m.lathe((1.45, 0.62, 0), [(0.13, 0), (0.165, 0.30)], TABLA, MADERA, 16, cap=AGUA)  # Otro cubo, en el suelo
    m.lathe((1.45, 0.62, 0.20), [(0.15, 0), (0.166, 0.004), (0.168, 0.03), (0.15, 0.034)], HIERRO, METAL, 16)
    for i in range(4):
        with m.at(0, 0, 0, i * 45):
            m.solid(-0.42, 0.42, -1.05, 1.05, 0, 0.9)
    for x in (-1.0, 1.0):
        m.solid(x - 0.1, x + 0.1, -0.1, 0.1, 0.9, 2.3)


def arbol(m, w):
    """Árbol viejo de la plaza, con raíces, ramas y copa de hojas sueltas, y un banco que lo rodea."""
    rng = m.rng
    trunk = rounded([(0.66, -0.05), (0.50, 0.30), (0.40, 0.9), (0.36, 1.9), (0.40, 2.7), (0.30, 3.3)], 4)
    m.lathe((0, 0, 0), trunk, VIGA, MADERA, 26, lump=0.10, folds=(7, [0.10 * max(0.25, 1 - h) for _, h in trunk]))
    for i in range(8):
        a = i * 0.785 + rng.uniform(-0.2, 0.2)
        c, s = math.cos(a), math.sin(a)
        m.rod((c * 0.30, s * 0.30, 0.42), (c * 0.98, s * 0.98, -0.10), 0.15, VIGA, MADERA, 12, taper=0.45, lump=0.08)
    crowns = [(0, 0, 5.5, 1.75), (1.65, 0.3, 4.6, 1.35), (-1.55, 0.55, 4.7, 1.40), (0.35, 1.70, 4.55, 1.30), (-0.25, -1.65, 4.65, 1.35),
              (1.05, -1.20, 5.35, 1.15), (-1.10, -0.90, 5.75, 1.15), (0.75, 0.95, 6.35, 1.15), (-0.55, 0.65, 6.65, 1.05), (1.9, 1.35, 4.25, 0.85), (-1.8, -1.0, 4.35, 0.95)]
    for x, y, z, r in crowns:
        foot = (x * 0.10, y * 0.10, 2.6 + 0.12 * (z - 4))
        knee = (x * 0.55, y * 0.55, foot[2] + (z - foot[2]) * 0.55)
        m.rod(foot, knee, 0.17, VIGA, MADERA, 12, taper=0.72, lump=0.05)
        m.rod(knee, (x * 0.92, y * 0.92, z), 0.12, VIGA, MADERA, 10, taper=0.4)
        base = m.tone(COPA, 0.10)
        ball(m, x, y, z, r * 0.90, tuple(c * 0.62 for c in base), HOJA, 20, 0.10, tall=0.82)
        for _ in range(int(620 * r * r)):
            up, a = rng.uniform(-0.75, 1.0), rng.uniform(0, 6.28)
            flat = math.sqrt(max(0.0, 1 - up * up))
            n = (math.cos(a) * flat, math.sin(a) * flat, up)
            k = r * rng.uniform(0.86, 1.10)
            at = (x + n[0] * k, y + n[1] * k, z + n[2] * k * 0.82)
            if any((at[0] - q[0]) ** 2 + (at[1] - q[1]) ** 2 + ((at[2] - q[2]) / 0.82) ** 2 < (q[3] * 0.82) ** 2 for q in crowns):
                continue
            out = unit(add(add(n, (0, 0, 1), 0.25), (rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)), 0.45))
            t = unit(cross(out, (rng.uniform(-1, 1), rng.uniform(-1, 1), 0.3)))
            b, size = cross(out, t), rng.uniform(0.085, 0.155)
            light = 0.78 + 0.34 * (up * 0.5 + 0.5) + rng.uniform(-0.14, 0.14)
            m.face([add(at, t, size), add(at, b, size * 0.58), add(at, t, -size), add(at, b, -size * 0.58)], out, tuple(c * light for c in base), HOJA, smooth=[n] * 4)
    # Banco de ocho lados.
    n, r0, r1 = 8, 0.98, 1.42
    for i in range(n):
        a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        for q in range(3):
            ra, rb = r0 + (r1 - r0) * q / 3 + 0.006, r0 + (r1 - r0) * (q + 1) / 3 - 0.006
            pts = [(math.cos(a) * ra, math.sin(a) * ra), (math.cos(b) * ra, math.sin(b) * ra), (math.cos(b) * rb, math.sin(b) * rb), (math.cos(a) * rb, math.sin(a) * rb)]
            tone, along = m.tone(TABLA_CLARA, 0.14), (pts[1][0] - pts[0][0], pts[1][1] - pts[0][1], 0)
            shift = (rng.uniform(0, 40), rng.uniform(0, 40))
            m.face([(*p, 0.46) for p in pts], (0, 0, 1), tone, MADERA, along, shift=shift)
            m.face([(*p, 0.40) for p in pts], (0, 0, -1), tone, MADERA, along, shift=shift)
            for j, sign in ((0, -1), (2, 1)):
                p, o = pts[j], pts[(j + 1) % 4]
                m.face([(*p, 0.40), (*o, 0.40), (*o, 0.46), (*p, 0.46)], (sign * math.cos((a + b) / 2), sign * math.sin((a + b) / 2), 0), tuple(c * 1.12 for c in tone), MADERA, along)
        c, s = math.cos(a), math.sin(a)
        for rad in (r0 + 0.08, r1 - 0.08):
            m.beam((c * rad, s * rad, 0), (c * rad, s * rad, 0.41), 0.09, 0.09, VIGA, up=(c, s, 0))
        m.beam((c * r0, s * r0, 0.365), (c * r1, s * r1, 0.365), 0.07, 0.07, VIGA)
    for i in range(4):
        with m.at(0, 0, 0, i * 45 + 22.5):
            m.solid(-0.56, 0.56, -1.32, 1.32, 0, 0.46)
    m.solid(-0.36, 0.36, -0.36, 0.36, 0.46, 3.2)


def tablon(m, w):
    """Tablón de avisos con tejadillo y papeles clavados. Solo decora."""
    for x in (-0.95, 0.95):
        m.box(x - 0.075, x + 0.075, -0.075, 0.075, 0, 2.12, VIGA, MADERA, 0.02, 0.005)
        m.box(x - 0.14, x + 0.14, -0.14, 0.14, -0.03, 0.14, SILLAR, PIEDRA, 0.03, 0.01)
    face = Side(m, (0, 0), (0, -1))
    for i in range(6):
        face.box(-0.90, 0.90, 0.82 + i * 0.19, 1.004 + i * 0.19, -0.03, 0.03, TABLA_CLARA, MADERA, 0.008, spread=0.16)
    for z in (0.78, 1.98):
        face.box(-0.95, 0.95, z - 0.045, z + 0.045, -0.05, 0.05, VIGA, MADERA)
    roof = Roof(2.1, 0.62, 2.10, 0.36, eave=0.14, verge=0.10, lift=0.03)
    roof.draw(m, TEJA_ROJA, 0.22, 0.20, rafters=False)
    face.box(-0.52, 0.52, 1.72, 1.93, 0.02, 0.055, TABLA_CLARA, MADERA, 0.012)
    text(face, 0, 1.765, 0.12, "AVISOS", TINTA, 0.055)
    papers = [(-0.66, 1.36, 0.30, 0.40, 3), (-0.24, 1.42, 0.26, 0.33, -4), (0.20, 1.34, 0.34, 0.44, 2), (0.65, 1.42, 0.28, 0.32, -3), (-0.48, 0.98, 0.34, 0.24, -2), (0.48, 0.97, 0.26, 0.28, 5)]
    for u, z, a, b, turn in papers:
        t = math.radians(turn)

        def on(du, dz):
            return (u + du * math.cos(t) - dz * math.sin(t), z + du * math.sin(t) + dz * math.cos(t))

        cut(face, [on(-a / 2, -b / 2), on(a / 2, -b / 2), on(a / 2, b / 2), on(-a / 2, b / 2)], 0.031, 0.037, CREMA, TELA)
        for k in range(4):
            y = b * (0.22 - 0.15 * k)
            long = a * (0.34 if k < 3 else 0.10)
            face.strut(*on(-a * 0.34, y), *on(long, y), 0.012, 0.034, 0.0395, CARBON, 0.0)
        m.lathe(face.p(*on(0, b * 0.41), 0.037), [(0.013, 0), (0.013, 0.008), (0.0, 0.014)], ROJO if turn > 0 else HIERRO, METAL, 8, face.n)
    m.solid(-1.05, 1.05, -0.10, 0.10, 0, 2.1)


# ---- Calles ---------------------------------------------------------------------------------------------------------

def empedrado(m, centre, radii, blocked):
    """Plaza de adoquines en anillos, con el borde roto para que se funda con la tierra. blocked(x, y): ahí no van."""
    rng = m.rng
    cx, cy = centre
    r, ring = 0.34, 0
    cobble(m, [(cx + math.cos(i * 0.785) * 0.33, cy + math.sin(i * 0.785) * 0.33) for i in range(8)], 0.018, SILLAR_OSCURO)
    limit = max(radii)
    while r < limit:
        wide = rng.uniform(0.34, 0.46)
        n = max(8, round(2 * math.pi * (r + wide / 2) / rng.uniform(0.40, 0.52)))
        off = rng.uniform(0, 6.28)
        for i in range(n):
            a, b = off + 2 * math.pi * i / n, off + 2 * math.pi * (i + 1) / n
            mid = (a + b) / 2
            x, y = cx + math.cos(mid) * (r + wide / 2), cy + math.sin(mid) * (r + wide / 2)
            edge = math.hypot((x - cx) / radii[0], (y - cy) / radii[1]) + 0.05 * math.sin(3 * mid + 1) + 0.04 * math.sin(7 * mid)
            if edge > 1.0 or (edge > 0.80 and rng.random() < (edge - 0.80) / 0.20 * 0.85) or blocked(x, y):
                if edge > 0.86 and rng.random() < 0.16 and not blocked(x, y):
                    pebble(m, x, y, rng.uniform(0.03, 0.07))
                continue
            j = 0.014
            pts = [(cx + math.cos(t) * rad + rng.uniform(-j, j), cy + math.sin(t) * rad + rng.uniform(-j, j)) for t, rad in ((a, r), (b, r), (b, r + wide), (mid, r + wide + 0.02), (a, r + wide))]
            cobble(m, pts, rng.uniform(0.010, 0.021), SILLAR_OSCURO if ring % 4 == 3 else LOSA)
        r += wide
        ring += 1


def along(points, step):
    """Puntos cada «step» metros sobre una línea quebrada: (x, y, dirección)."""
    out, left = [], 0.0
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        d = math.hypot(bx - ax, by - ay)
        t = left
        while t < d:
            out.append((ax + (bx - ax) * t / d, ay + (by - ay) * t / d, math.atan2(by - ay, bx - ax)))
            t += step
        left = t - d
    return out


def calle(m, points, half, blocked, slabs=0.5):
    """Losas sueltas por el centro y, en las orillas, hierba, piedras y algún bordillo. La tierra la pinta el suelo."""
    rng = m.rng
    for x, y, a in along(points, 0.62):
        for _ in range(2):
            if rng.random() > slabs:
                continue
            d, r = rng.uniform(-0.62, 0.62) * half, rng.uniform(0.20, 0.33)
            px, py = x - math.sin(a) * d + rng.uniform(-0.1, 0.1), y + math.cos(a) * d + rng.uniform(-0.1, 0.1)
            if blocked(px, py) or any(math.hypot(px - q[0], py - q[1]) < r + q[2] for q in m.laid):
                continue
            m.laid.append((px, py, r))
            n, turn = rng.randint(5, 7), rng.uniform(0, 6.28)
            cobble(m, [(px + math.cos(turn + 6.2832 * i / n) * r * rng.uniform(0.86, 1.1), py + math.sin(turn + 6.2832 * i / n) * r * rng.uniform(0.86, 1.1)) for i in range(n)], rng.uniform(0.010, 0.020), LOSA)
    for x, y, a in along(points, 0.34):
        for s in (-1, 1):
            d = s * (half + rng.uniform(0.0, 0.30))
            px, py = x - math.sin(a) * d, y + math.cos(a) * d
            if blocked(px, py) or m.on_street(px, py):
                continue
            what = rng.random()
            if what < 0.50:
                tuft(m, px, py, rng.uniform(0.7, 1.25))
            elif what < 0.74:
                pebble(m, px, py, rng.uniform(0.05, 0.12))
            elif what < 0.80:
                with m.at(px, py, 0, math.degrees(a) + rng.uniform(-9, 9)):
                    m.box(-0.20, 0.20, -0.08, 0.08, -0.04, 0.09, SILLAR, PIEDRA, 0.03, 0.012, spread=0.2)


def charco(m, x, y, rx, ry, turn=0.0):
    """Charco poco hondo, con el borde de barro."""
    a0, p = math.radians(turn), m.rng.uniform(0, 6)

    def ring(k, z):
        out = []
        for i in range(24):
            t = 2 * math.pi * i / 24
            f = k * (1 + 0.10 * math.sin(2 * t + p) + 0.07 * math.sin(5 * t + 2 * p))
            u, v = math.cos(t) * rx * f, math.sin(t) * ry * f
            out.append((x + u * math.cos(a0) - v * math.sin(a0), y + u * math.sin(a0) + v * math.cos(a0), z))
        return out

    mud = (0.105, 0.072, 0.048)
    outer, inner = ring(1.18, 0.001), ring(1.0, 0.006)
    for i in range(24):
        j = (i + 1) % 24
        m.face([outer[i], outer[j], inner[j], inner[i]], (0, 0, 1), mud, YESO, smooth=[(0, 0, 1)] * 4)
    m.face(inner, (0, 0, 1), (0.095, 0.120, 0.130), METAL)


# ---- Entrada y límites ----------------------------------------------------------------------------------------------

def arco(m, w, name):
    """Arco de la entrada: dos pies de madera sobre basas de piedra, tejadillo y el nombre por las dos caras."""
    for x in (-2.95, 2.95):
        m.box(x - 0.42, x + 0.42, -0.42, 0.42, -0.05, 0.34, SILLAR_OSCURO, PIEDRA, 0.05, 0.015)
        m.box(x - 0.34, x + 0.34, -0.34, 0.34, 0.33, 0.66, SILLAR, PIEDRA, 0.05, 0.015)
        m.box(x - 0.17, x + 0.17, -0.17, 0.17, 0.6, 4.55, VIGA, MADERA, 0.035, 0.008)
        s = -1 if x > 0 else 1
        m.beam((x + s * 0.10, 0, 3.05), (x + s * 1.05, 0, 4.18), 0.16, 0.18, VIGA)
        for y in (-1, 1):
            m.beam((x, y * 0.08, 3.75), (x, y * 0.62, 4.45), 0.12, 0.13, VIGA)
        m.lathe((x, 0, 2.95), [(0.245, 0), (0.262, 0.01), (0.262, 0.09), (0.245, 0.10)], HIERRO, METAL, 4)
        m.solid(x - 0.34, x + 0.34, -0.34, 0.34, 0, 4.5)
        big_lantern(m, x + s * 0.55, -0.30, 3.05)
        big_lantern(m, x + s * 0.55, 0.30, 3.05)
        m.beam((x, -0.34, 3.14), (x + s * 0.60, -0.30, 3.14), 0.045, 0.05, HIERRO, METAL)
        m.beam((x, 0.34, 3.14), (x + s * 0.60, 0.30, 3.14), 0.045, 0.05, HIERRO, METAL)
    m.beam((-3.35, 0, 4.30), (3.35, 0, 4.30), 0.24, 0.28, VIGA, bevel=0.03)
    roof = Roof(6.5, 1.15, 4.50, 0.62, eave=0.18, verge=0.25, lift=0.10)
    roof.draw(m, TEJA_ROJA, 0.28, 0.25, rafters=False)
    for x, out in ((-3.25, -1), (3.25, 1)):
        roof.gable(m, x, 4.42, TABLA, MADERA, out, 0.08, planks=True)
    for u in (-1.75, 1.75):
        for y in (-0.05, 0.05):
            m.beam((u, y, 4.18), (u, y, 3.94), 0.025, 0.025, HIERRO, METAL, bevel=0.0)
    for side in (Side(m, (0, -0.0), (0, -1)), Side(m, (0, 0.0), (0, 1))):
        cut(side, [(-2.0, 3.36), (-1.86, 3.22), (1.86, 3.22), (2.0, 3.36), (2.0, 3.82), (1.86, 3.96), (-1.86, 3.96), (-2.0, 3.82)], 0.0, 0.06, TABLA_CLARA)
        for z in (3.265, 3.915):
            side.box(-1.84, 1.84, z - 0.03, z + 0.03, 0.05, 0.085, VIGA, MADERA, 0.008)
        text(side, 0, 3.415, 0.34, name, TINTA, 0.06, 0.022, 0.17)
    for y, out in ((-0.19, -1), (0.19, 1)):
        for x in (-2.95, 2.95):
            hanging(w, Side(w, (x, y), (0, out)), -0.21, 0.21, 2.75, 1.25, ROJO, OCRE, point=True, base=0.05)


def valla(m, points):
    """Valla baja de madera. points en metros del mundo."""
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        d = math.hypot(bx - ax, by - ay)
        n = max(1, round(d / 1.75))
        with m.at(ax, ay, 0, math.degrees(math.atan2(by - ay, bx - ax))):
            for i in range(n + 1):
                x = d * i / n
                m.box(x - 0.065, x + 0.065, -0.065, 0.065, -0.05, 1.05 + m.rng.uniform(-0.06, 0.07), VIGA, MADERA, 0.022, 0.010)
                if m.rng.random() < 0.7:
                    tuft(m, x + m.rng.uniform(-0.2, 0.2), m.rng.choice((-1, 1)) * 0.14, 1.2)
            for i in range(n):
                x0, x1 = d * i / n - 0.09, d * (i + 1) / n + 0.09
                for z in (0.42, 0.82):
                    y = 0.075 * (1 if (i + (z > 0.5)) % 2 else -1)
                    m.beam((x0, y, z + m.rng.uniform(-0.035, 0.035)), (x1, y, z + m.rng.uniform(-0.035, 0.035)), 0.045, 0.12, TABLA, wobble=0.008, spread=0.2)
            m.solid(0, d, -0.09, 0.09, 0, 1.05)


def murete(m, points):
    """Murete de piedra seca con albardilla."""
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        d = math.hypot(bx - ax, by - ay)
        with m.at(ax, ay, 0, math.degrees(math.atan2(by - ay, bx - ax))):
            m.box(0, d, -0.14, 0.14, -0.05, 0.74, MORTERO, PIEDRA, 0.0)
            for y, out in ((-0.14, -1), (0.14, 1)):
                side = Side(m, (0, y), (0, out))
                lo, hi = (0, d) if out < 0 else (-d, 0)
                masonry(side, lo - 0.04, hi + 0.04, -0.02, 0.74, SILLAR, 0.25, 0.05)
            x = -0.10
            while x < d:
                long = min(m.rng.uniform(0.45, 0.75), d + 0.10 - x)
                m.box(x + 0.008, x + long - 0.008, -0.25, 0.25, 0.73, 0.86 + m.rng.uniform(-0.015, 0.02), SILLAR_OSCURO, PIEDRA, 0.035, 0.012, spread=0.18)
                x += long
            for _ in range(int(d * 1.6)):
                tuft(m, m.rng.uniform(0, d), m.rng.choice((-1, 1)) * m.rng.uniform(0.24, 0.36), m.rng.uniform(0.8, 1.4))
            m.solid(0, d, -0.23, 0.23, 0, 0.86)


def poste_puerta(m, w):
    """Remate de los huecos de la valla: poste grueso con farol y banderola."""
    m.box(-0.24, 0.24, -0.24, 0.24, -0.05, 0.46, SILLAR, PIEDRA, 0.045, 0.014)
    m.box(-0.12, 0.12, -0.12, 0.12, 0.4, 2.45, VIGA, MADERA, 0.028, 0.006)
    m.lathe((0, 0, 2.45), [(0.17, 0), (0.17, 0.05), (0.0, 0.22)], TABLA, MADERA, 4)
    m.beam((0, -0.05, 2.22), (0, -0.62, 2.22), 0.07, 0.08, VIGA)
    m.beam((0, -0.08, 1.88), (0, -0.42, 2.18), 0.05, 0.06, VIGA)
    big_lantern(m, 0, -0.52, 2.10)
    m.solid(-0.22, 0.22, -0.22, 0.22, 0, 2.4)


def torre_guardia(m, w):
    """Torre de vigía de madera, con escalera, tejado y bandera. 2,6 × 2,6 m."""
    top, out, inn = 4.3, 1.30, 1.12
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box(sx * out - 0.21, sx * out + 0.21, sy * out - 0.21, sy * out + 0.21, -0.05, 0.22, SILLAR, PIEDRA, 0.04, 0.012)
            m.beam((sx * out, sy * out, 0.15), (sx * inn, sy * inn, top), 0.22, 0.22, VIGA, up=(1, 0, 0), bevel=0.03)
            m.beam((sx * inn, sy * inn, top), (sx * inn, sy * inn, 6.55), 0.16, 0.16, VIGA, up=(1, 0, 0))
            m.solid(sx * out - 0.14, sx * out + 0.14, sy * out - 0.14, sy * out + 0.14, 0, top)
    for i in range(4):
        with m.at(0, 0, 0, i * 90):
            for z0, z1 in ((0.75, 2.45), (2.45, 4.15)):
                a, b = out - 0.042 * z0, out - 0.042 * z1
                m.beam((-a, -a, z0), (b, -b, z1), 0.09, 0.12, TABLA, up=(0, 1, 0))
                m.beam((a, -a - 0.03, z0), (-b, -b - 0.03, z1), 0.09, 0.12, TABLA, up=(0, 1, 0))
                m.beam((-b - 0.08, -b, z1), (b + 0.08, -b, z1), 0.13, 0.15, VIGA)
            m.beam((-1.5, -1.40, top + 0.02), (1.5, -1.40, top + 0.02), 0.13, 0.17, VIGA)
            m.beam((-1.12, -inn, 6.48), (1.12, -inn, 6.48), 0.15, 0.17, VIGA)
            # Antepecho de tablas, con hueco para la escalera en un lado.
            face = Side(m, (0, -1.38), (0, -1))
            spans = ((-1.38, 1.38),) if i else ((-1.38, -0.42), (0.42, 1.38))
            for a, b in spans:
                planks(face, a, b, top + 0.10, top + 0.86, -0.03, 0.03, TABLA, 0.20)
                face.box(a - 0.03, b + 0.03, top + 0.84, top + 0.93, -0.06, 0.06, VIGA, MADERA)
    for i in range(12):
        x = -1.44 + i * 0.24
        m.box(x + 0.006, x + 0.234, -1.44, 1.44, top + 0.05, top + 0.12, TABLA_CLARA, MADERA, 0.01, 0.004, spread=0.18)
    hip(m, 1.75, 6.50, 1.45, TEJA_ROJA, 7)
    m.rod((0, 0, 7.85), (0, 0, 9.75), 0.045, VIGA, MADERA, 10, taper=0.7)
    flag(w, (0.04, 0, 9.65), 1.35, 0.72, ROJO, OCRE)
    for x in (-0.26, 0.26):  # Escalera de mano
        m.beam((x, -2.02, 0.0), (x, -1.52, top + 0.95), 0.06, 0.08, TABLA, up=(0, 1, 0))
    for i in range(13):
        z = 0.32 + i * 0.36
        y = -2.02 + 0.50 * z / (top + 0.95)
        m.rod((-0.28, y, z), (0.28, y, z), 0.026, TABLA_CLARA, MADERA, 8)
    lantern(m, 0, 0, 6.36)
    barrel(m, 0.85, 0.80, top + 0.12, 0.24, 0.62, solid=False)
    crate(m, 0.0, 0.42, 0, 0.62, 0.5, yaw=12)
    sack(m, -0.62, 0.55)
    # Escudo colgado en la cara del camino.
    shield = Side(m, (0, -1.41), (0, -1))
    with m.at(0, 0, 0, 180):
        shield = Side(m, (0, -1.41), (0, -1))
        cut(shield, [(-0.24, 4.95), (-0.24, 4.68), (0, 4.42), (0.24, 4.68), (0.24, 4.95)], 0.0, 0.05, ROJO)
        shield.box(-0.03, 0.03, 4.50, 4.94, 0.045, 0.062, BRONCE, METAL, 0.004)
        shield.box(-0.22, 0.22, 4.74, 4.80, 0.045, 0.062, BRONCE, METAL, 0.004)
    m.solid(-1.45, 1.45, -1.45, 1.45, top, top + 0.12)
    m.solid(-0.3, 0.3, -2.05, -1.6, 0, 3.0)


# ---- Edificios de todos ---------------------------------------------------------------------------------------------

def taberna(m, w):
    """Taberna de dos plantas: abajo piedra y ventanas encendidas; arriba, entramado que vuela sobre la calle. 9 × 6 m."""
    L, W, H1, H = 9.0, 6.0, 2.95, 5.55
    core(m, L, W, H1, MORTERO)
    low = sides(m, L, W)
    front = low[0]
    holes = [(-0.95, 0.95, 0, 2.6), (-3.9, -1.75, 0.85, 2.35), (1.75, 3.9, 0.85, 2.35)]
    for side, half in zip(low, (L / 2, L / 2, W / 2, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, H1 - 0.12, row=0.29, proud=0.06, holes=holes if side is front else ())
        for s in (-1, 1):
            for k in range(5):
                wide = 0.62 if (k + (side in low[:2])) % 2 else 0.40
                side.box(*sorted((s * (half + 0.10), s * (half + 0.10 - wide))), k * 0.56 + 0.01, k * 0.56 + 0.55, -0.1, 0.11, SILLAR_OSCURO, PIEDRA, 0.035, 0.008)
    # Puerta de dos hojas bajo un arco de dovelas.
    door(front, 0.0, 1.55, 2.25, base=0.03)
    front.box(-0.02, 0.02, 0.1, 2.3, 0.0, 0.10, VIGA, MADERA, 0.006)
    for i in range(9):
        a, b = math.pi * i / 9, math.pi * (i + 1) / 9
        c = (a + b) / 2
        mid = front.p(math.cos(c) * 1.10, 2.30 + math.sin(c) * 0.42, 0.04)
        d = unit(add(tuple(x * math.cos(c) for x in front.u), (0, 0, 1), math.sin(c) * 0.75))
        m.block(mid, (0.17, 0.11, 0.17), (d, front.n, cross(d, front.n)), SILLAR_OSCURO, PIEDRA, 0.025, 0.006, 0.16)
    for u in (-2.82, 2.82):
        for k in (-0.54, 0.54):
            window(front, u + k, 1.02, 0.86, 1.18, None, base=0.03)
        front.box(u - 1.15, u + 1.15, 2.24, 2.46, -0.04, 0.16, VIGA, MADERA, 0.025, 0.006)
        front.box(u - 1.15, u + 1.15, 0.80, 0.92, -0.04, 0.22, SILLAR, PIEDRA, 0.03, 0.01)
    window(low[3], 0.9, 1.15, 0.95, 1.05, VERDE, base=0.07)
    window(low[3], -1.4, 1.15, 0.95, 1.05, VERDE, base=0.07)
    window(low[1], -2.6, 1.15, 0.9, 1.0, VERDE, base=0.07)
    window(low[1], 0.4, 1.15, 0.9, 1.0, VERDE, base=0.07)
    door(low[1], 2.9, 0.95, 2.0, base=0.05)
    # Planta alta, 35 cm más ancha por cada lado, sobre canes.
    j = 0.35
    L2, W2 = L + 2 * j, W + 2 * j
    m.box(-L2 / 2, L2 / 2, -W2 / 2, W2 / 2, H1, H + 0.04, CAL, YESO, 0.0, spread=0.0)
    up = sides(m, L2, W2)
    for side, half in zip(low, (L / 2, L / 2, W / 2, W / 2)):
        n = round(half * 2 / 0.9)
        for i in range(n + 1):
            u = -half + 2 * half * i / n
            side.box(u - 0.08, u + 0.08, H1 - 0.22, H1 + 0.02, -0.05, j + 0.13, VIGA, MADERA, 0.02, 0.004)
            side.strut(u, H1 - 0.62, u, H1 - 0.16, 0.10, 0.02, 0.18, VIGA)
    front2, back2, left2, right2 = up
    for side, half in ((front2, L2 / 2), (back2, L2 / 2)):
        posts = (-3.7, -2.25, -0.75, 0.75, 2.25, 3.7)
        frame(side, -half, half, H1, H, posts, ((-half + 0.2, H1 + 0.25, -3.8, H - 0.25), (half - 0.2, H1 + 0.25, 3.8, H - 0.25), (-3.6, H1 + 0.3, -3.05, H1 + 1.0), (3.6, H1 + 0.3, 3.05, H1 + 1.0)),
              ((-3.7, -2.25, H1 + 0.95), (2.25, 3.7, H1 + 0.95), (-0.75, 0.75, H1 + 0.95)))
        for u in (-1.5, 1.5):
            window(side, u, H1 + 0.80, 0.86, 1.15, ROJO if side is front2 else None, box=side is front2)
            for s in (-1, 1):
                side.strut(u + s * 0.66, H1 + 0.24, u + s * 0.18, H1 + 0.62, 0.11, -0.05, 0.055, VIGA)
        for u in (-2.97, 2.97, 0.0):
            window(side, u, H1 + 1.12, 0.62, 0.85, None)
    for side in (left2, right2):
        frame(side, -W2 / 2, W2 / 2, H1, H, (-1.1, 1.1), ((-3.1, H1 + 0.25, -1.25, H - 0.25), (3.1, H1 + 0.25, 1.25, H - 0.25)), ((-1.1, 1.1, H1 + 0.80),))
        window(side, 0.0, H1 + 0.98, 0.95, 1.10, ROJO)
    roof = Roof(L2, W2, H, 3.0, eave=0.62, verge=0.55, lift=0.16)
    roof.draw(m, TEJA_MUSGO)
    roof.solid(m)
    for x, out, side in ((-L2 / 2, -1, left2), (L2 / 2, 1, right2)):
        roof.gable(m, x, H, OCRE, YESO, out)
        roof.truss(m, x, out, post=False)
        for s in (-1, 1):
            m.beam((x + out * 0.04, s * 2.1, H + 0.1), (x + out * 0.04, s * 0.42, roof.under(x, 0.42) - 0.06), 0.13, 0.14, VIGA)
            m.beam((x + out * 0.04, s * 0.95, H + 0.1), (x + out * 0.04, s * 0.95, roof.under(x, 0.95)), 0.13, 0.13, VIGA)
        window(side, 0.0, H + 0.62, 0.72, 0.95, None)
    for u in (-2.4, 2.4):  # Buhardillas
        with m.at(u, -1.55, 0, 90):
            base = roof.under(u, 2.55)
            m.box(-0.75, 1.5, -0.68, 0.68, base - 0.2, base + 1.30, CAL, YESO, 0.0)
            small = Roof(2.0, 1.36, base + 1.28, 0.82, eave=0.22, verge=0.22, lift=0.03)
            with m.at(0.25, 0):
                small.draw(m, TEJA_MUSGO, 0.26, 0.24, rafters=False)
                small.gable(m, -1.0, base + 1.28, CAL, YESO, -1, 0.1)
            face = Side(m, (-0.75, 0), (-1, 0))
            frame(face, -0.68, 0.68, base - 0.10, base + 1.32, deep=0.05)
            window(face, 0.0, base + 0.42, 0.66, 0.66, None)
    # Chimenea grande por fuera del hastial.
    with m.at(L / 2 + 0.62, 1.1):
        m.box(-0.62, 0.55, -0.85, 0.85, 0, 3.6, MORTERO, PIEDRA, 0.0)
        for side, half in zip(sides(m, 1.12, 1.7), (0.56, 0.56, 0.85, 0.85)):
            masonry(side, -half - 0.04, half + 0.04, 0, 3.6, SILLAR, 0.30, 0.05)
        m.box(-0.66, 0.66, -0.95, 0.95, 3.55, 3.75, SILLAR_OSCURO, PIEDRA, 0.05, 0.012)
    chimney(m, L / 2 + 0.72, 1.1, 1.0, 1.05, 3.6, 10.0)
    m.solid(L / 2, L / 2 + 1.25, 0.2, 2.0, 0, 9)
    # Letrero colgado: una jarra de espuma.
    m.beam((-1.50, -W2 / 2, 4.05), (-1.50, -W2 / 2 - 1.15, 4.05), 0.09, 0.11, VIGA)
    m.beam((-1.50, -W2 / 2, 3.50), (-1.50, -W2 / 2 - 0.62, 4.0), 0.07, 0.08, VIGA)
    for y in (-0.32, -1.0):
        m.beam((-1.50, -W2 / 2 + y, 4.0), (-1.50, -W2 / 2 + y, 3.82), 0.02, 0.02, HIERRO, METAL, bevel=0.0)
    for out in (-1, 1):
        board = Side(m, (-1.50, -W2 / 2 - 0.66), (out, 0))
        cut(board, [(-0.46, 3.16), (-0.36, 3.06), (0.36, 3.06), (0.46, 3.16), (0.46, 3.74), (0.36, 3.84), (-0.36, 3.84), (-0.46, 3.74)], 0.0, 0.035, TABLA_CLARA)
        board.box(-0.15, 0.15, 3.20, 3.55, 0.03, 0.065, BRONCE, METAL, 0.02)
        for k in (-0.12, 0.0, 0.12):
            m.lathe(board.p(k, 3.60, 0.03), [(0.085, 0), (0.08, 0.03), (0.0, 0.05)], CREMA, YESO, 14, board.n)
        for a, b, c, d in ((0.15, 0.27, 3.46, 3.51), (0.15, 0.27, 3.25, 3.30), (0.23, 0.28, 3.25, 3.51)):
            board.box(a, b, c, d, 0.03, 0.06, BRONCE, METAL, 0.01)
    for u in (-1.28, 1.28):
        lantern(m, u, -W / 2 - 0.24, 2.35)
    barrel(m, -4.05, -W / 2 - 0.45, r=0.36, h=1.02)
    barrel(m, -3.35, -W / 2 - 0.42, r=0.31, h=0.9)
    crate(m, 4.0, -W / 2 - 0.46, 0, 0.66, 0.52, yaw=6)
    jar(m, 3.52, -W / 2 - 0.42, 0, 0.15, 0.42)
    firewood(m, -1.1, W / 2 + 0.42, 6, 2.2)
    for x in (-4.0, -3.25, 1.7):
        barrel(m, x, W / 2 + 0.50, r=0.34)
    ivy(low[2], -2.3, 0.6, 2.7, 0.10, 760)


def torre_campana(m, w):
    """Capilla pequeña con torre y campana, la señal que se ve desde lejos. Frente hacia -Y; la torre va delante."""
    half, top = 1.8, 9.4
    with m.at(0, -2.2):
        core(m, 2 * half, 2 * half, top, MORTERO)
        faces = sides(m, 2 * half, 2 * half)
        for i, side in enumerate(faces):
            holes = [(-0.72, 0.72, 0, 2.5)] if i == 0 else []
            holes += [(-0.28, 0.28, 4.6, 6.1)]
            masonry(side, -half - 0.05, half + 0.05, 0, top, row=0.33, proud=0.06, holes=holes)
            for s in (-1, 1):
                for k in range(16):
                    wide = 0.66 if (k + i // 2) % 2 else 0.42
                    side.box(*sorted((s * (half + 0.12), s * (half + 0.12 - wide))), k * 0.585 + 0.01, k * 0.585 + 0.575, -0.1, 0.12, SILLAR_OSCURO, PIEDRA, 0.035, 0.008)
            for z in (3.55, 7.4, top):
                side.box(-half - 0.20, half + 0.20, z - 0.09, z + 0.09, -0.1, 0.20, SILLAR_OSCURO, PIEDRA, 0.035, 0.008)
            window(side, 0.0, 4.72, 0.46, 1.25, None, base=0.03)
        door(faces[0], 0.0, 1.15, 2.2, base=0.05)
        lantern(m, 0.95, -half - 0.26, 2.35)
        # Cuerpo de campanas: cuatro machones, arcos de madera y tejado en punta.
        for sx in (-1, 1):
            for sy in (-1, 1):
                m.box(sx * 1.45 - 0.33, sx * 1.45 + 0.33, sy * 1.45 - 0.33, sy * 1.45 + 0.33, top, top + 2.35, SILLAR, PIEDRA, 0.05, 0.012)
        for i in range(4):
            with m.at(0, 0, 0, i * 90):
                m.beam((-1.85, -1.45, top + 2.30), (1.85, -1.45, top + 2.30), 0.34, 0.32, VIGA, bevel=0.03)
                for s in (-1, 1):
                    m.beam((s * 1.14, -1.45, top + 1.45), (s * 0.45, -1.45, top + 2.18), 0.15, 0.17, VIGA)
                m.box(-1.14, 1.14, -1.70, -1.52, top + 0.08, top + 0.62, SILLAR_OSCURO, PIEDRA, 0.03, 0.01)
        m.box(-1.75, 1.75, -1.75, 1.75, top + 0.02, top + 0.09, TABLA, MADERA, 0.01)
        hip(m, 2.25, top + 2.42, 3.4, TEJA_ROJA, 11)
        m.rod((0, 0, top + 5.6), (0, 0, top + 6.7), 0.035, HIERRO, METAL, 8)  # Veleta
        vane = Side(m, (0, 0), (0, -1))
        vane.box(-0.42, 0.42, top + 6.28, top + 6.32, -0.012, 0.012, HIERRO, METAL, 0.0)
        cut(vane, [(0.62, top + 6.30), (0.38, top + 6.42), (0.38, top + 6.18)], -0.012, 0.012, HIERRO, METAL)
        cut(vane, [(-0.62, top + 6.46), (-0.62, top + 6.14), (-0.36, top + 6.24), (-0.36, top + 6.36)], -0.012, 0.012, HIERRO, METAL)
        m.beam((-1.3, 0, top + 2.02), (1.3, 0, top + 2.02), 0.20, 0.22, VIGA)
        bell = rounded([(0.56, 0), (0.52, 0.10), (0.42, 0.32), (0.35, 0.58), (0.30, 0.78), (0.15, 0.90), (0.0, 0.92)], 4)
        m.lathe((0, 0, top + 1.02), bell, BRONCE, METAL, 32, cap=CARBON)
        for z in (0.12, 0.62):
            r = 0.52 if z < 0.3 else 0.345
            m.lathe((0, 0, top + 1.02 + z), [(r, 0), (r + 0.022, 0.01), (r + 0.022, 0.035), (r, 0.045)], BRONCE, METAL, 32)
        m.lathe((0, 0, top + 0.90), [(0.0, 0), (0.075, 0.05), (0.06, 0.13), (0.02, 0.2)], HIERRO, METAL, 14)
        m.rod((0, 0, top + 1.9), (0, 0, top + 2.0), 0.06, HIERRO, METAL, 10)
        for s in (-1, 1):
            hanging(w, Side(w, (0, -half - 0.22), (0, -1)), s * 1.12 - 0.28, s * 1.12 + 0.28, 3.42, 1.55, AZUL, CREMA, point=True)
    # Nave, detrás de la torre.
    with m.at(0, 2.2, 0, 90):
        L, W, H = 5.2, 4.8, 3.1
        core(m, L, W, H, CAL)
        for i, (side, h) in enumerate(zip(sides(m, L, W), (L / 2, L / 2, W / 2, W / 2))):
            masonry(side, -h - 0.05, h + 0.05, 0, 0.7, proud=0.09)
            if i == 2:
                continue  # Lado de la torre
            posts = (-0.85, 0.85) if i < 2 else (-0.7, 0.7)
            frame(side, -h, h, 0.7, H, posts, ((-h + 0.2, 0.95, -0.95, H - 0.3), (h - 0.2, 0.95, 0.95, H - 0.3)))
            if i < 2:
                window(side, 0.0, 1.35, 0.62, 1.25, None)
        roof = Roof(L, W, H, 2.5, eave=0.5, verge=0.35)
        roof.draw(m, TEJA_PARDA)
        roof.solid(m)
        roof.gable(m, L / 2, H, OCRE, YESO, 1)
        roof.truss(m, L / 2, 1)
        end = Side(m, (L / 2, 0), (1, 0))
        m.lathe(end.p(0, 2.05, 0.0), [(0.46, 0), (0.46, 0.05)], VIDRIO, CRISTAL, 20, (1, 0, 0))
        m.lathe(end.p(0, 2.05, 0.0), [(0.46, 0), (0.60, 0.01), (0.60, 0.10), (0.46, 0.10), (0.46, 0.0)], VIGA, MADERA, 20, (1, 0, 0))
        roof.gable(m, -L / 2, H, OCRE, YESO, -1)
    ivy(Side(m, (-2.4, 2.2), (-1, 0)), -2.2, -0.9, 2.6, 0.10, 460)
    pots(m, [(-1.35, -4.55, 0.17), (1.35, -4.55, 0.17)], 1)


# ---- Patios y vida diaria -------------------------------------------------------------------------------------------

def tendedero(m, w, long=4.2, seed=0):
    """Ropa tendida entre dos palos."""
    for x in (-long / 2, long / 2):
        m.rod((x, 0, -0.05), (x, 0, 2.15), 0.055, VIGA, MADERA, 12, cap=TESTA, taper=0.85)
        m.beam((x, -0.28, 2.02), (x, 0.28, 2.02), 0.06, 0.07, VIGA)
        s = 1 if x < 0 else -1
        m.beam((x, 0, 0.75), (x - s * 0.45, 0, 0.0), 0.05, 0.06, VIGA)
        m.solid(x - 0.08, x + 0.08, -0.08, 0.08, 0, 2.1)
    line = rope(m, (-long / 2, 0, 2.06), (long / 2, 0, 2.06), 0.10, 12)

    def height(x):
        t = (x + long / 2) / long
        return 2.06 - 0.10 * 4 * t * (1 - t) - 0.005

    clothes = [("sabana", 1.05, CREMA), ("camisa", 0.72, AZUL), ("camisa", 0.62, OCRE), ("pano", 0.45, ROJO)]
    clothes = clothes[seed % 2:] + clothes[:seed % 2]
    x = -long / 2 + 0.35
    gap = (long - 0.6 - sum(c[1] for c in clothes)) / len(clothes)
    for what, wide, color in clothes:
        drop = {"sabana": 1.15, "camisa": 0.78, "pano": 0.52}[what]
        cols, rows = 6, 6
        grid = []
        for r in range(rows + 1):
            t = r / rows
            row = []
            for c in range(cols + 1):
                u = c / cols - 0.5
                k = 1.0
                if what == "camisa":  # Mangas arriba y talle más estrecho
                    k = 1.35 if t < 0.28 else 0.92 if t < 0.8 else 1.0
                px = x + wide / 2 + u * wide * k * (0.80 if what == "camisa" else 1)
                row.append((px, 0.045 * math.sin(u * 14 + r * 0.4) * (0.25 + t), height(px) - drop * t))
            grid.append(row)
        tone = w.tone(color, 0.08)
        w.cloth(grid, lambda c, tone=tone: tone, 0.012, lambda r, c: 0.75 * (r / rows) ** 1.2)
        for px in (x + 0.08, x + wide - 0.08):
            m.box(px - 0.012, px + 0.012, -0.022, 0.022, height(px) - 0.05, height(px) + 0.035, TABLA_CLARA, MADERA, 0.004)
        x += wide + gap
    with m.at(long * 0.28, -0.42):  # Cesto de la ropa
        basket(m, 0, 0, 0.27, 0.30, CREMA)
        for i, tone in enumerate((CREMA, AZUL, CREMA, OCRE)):  # Prendas dobladas de cualquier manera
            with m.at(0.03 * (i % 2) - 0.02, 0.02 * i - 0.03, 0.27 + 0.045 * i, 25 + 40 * i):
                m.box(-0.17, 0.17, -0.11, 0.11, 0, 0.05, tone, TELA, 0.018, 0.012)


def basket(m, x, y, r, high, fill):
    """Cesta de mimbre: aros trenzados, borde y dos asas."""
    n = max(4, round(high / 0.045))
    for i in range(n):
        a, h = r * (0.74 + 0.26 * i / n), high / n
        m.lathe((x, y, i * h), [(a - 0.012, 0), (a + 0.008, h * 0.3), (a + 0.008, h * 0.7), (a - 0.010, h)], PAJA if i % 2 else tuple(c * 0.72 for c in PAJA), TELA, 20)
    m.lathe((x, y, high - 0.01), [(r - 0.03, 0), (r + 0.02, 0.005), (r + 0.02, 0.03), (r - 0.03, 0.035)], VIGA, TELA, 20)
    m.lathe((x, y, high - 0.05), [(0.0, 0), (r - 0.012, 0.0)], tuple(c * 0.6 for c in fill), TELA, 20)
    for s in (-1, 1):
        m.beam((x + s * r, y - 0.05, high), (x + s * (r + 0.02), y - 0.04, high + 0.07), 0.018, 0.018, VIGA, TELA, bevel=0.0)
        m.beam((x + s * r, y + 0.05, high), (x + s * (r + 0.02), y + 0.04, high + 0.07), 0.018, 0.018, VIGA, TELA, bevel=0.0)
        m.beam((x + s * (r + 0.02), y - 0.045, high + 0.07), (x + s * (r + 0.02), y + 0.045, high + 0.07), 0.018, 0.018, VIGA, TELA, bevel=0.0)


def hay_load(m, floor):
    """Heno dentro de la caja del carro: llena hasta el borde y solo sobresale por arriba. floor(x): altura del fondo."""
    x0, x1, half, rim = -1.10, 0.98, 0.525, 0.44    # rim: hasta dónde llega pegado a los tableros, sobre el fondo
    m.beam((-1.18, -0.56, floor(-1.18) + 0.28), (-1.18, 0.56, floor(-1.18) + 0.28), 0.04, 0.34, TABLA)      # Trasera
    waves = [(m.rng.uniform(2, 7), m.rng.uniform(3, 9), m.rng.uniform(0, 6.28)) for _ in range(6)]

    def top(x, y):
        u, v = (2 * x - x0 - x1) / (x1 - x0), y / half
        dome = (max(0.0, 1 - abs(u) ** 3.0) * max(0.0, 1 - abs(v) ** 2.6)) ** 0.62
        return floor(x) + rim + dome * (0.50 + 0.022 * sum(math.sin(a * x + b * y + c) for a, b, c in waves))

    def normal(x, y):
        e = 0.02
        lean = [max(-2.5, min(2.5, s)) for s in ((top(x + e, y) - top(x - e, y)) / (2 * e), (top(x, y + e) - top(x, y - e)) / (2 * e))]
        return unit((-lean[0], -lean[1], 1.0))

    nx, ny = 30, 18
    # Más filas junto al borde, que es donde se redondea.
    xs = [(x0 + x1) / 2 - (x1 - x0) / 2 * math.cos(math.pi * i / nx) for i in range(nx + 1)]
    ys = [-half * math.cos(math.pi * j / ny) for j in range(ny + 1)]
    for i in range(nx):
        for j in range(ny):
            spots = [(xs[i], ys[j]), (xs[i + 1], ys[j]), (xs[i + 1], ys[j + 1]), (xs[i], ys[j + 1])]
            m.face([(x, y, top(x, y)) for x, y in spots], (0, 0, 1), PAJA, TELA, (1, 0, 0), smooth=[normal(x, y) for x, y in spots], uvs=spots)
    for y, s in ((-half, -1), (half, 1)):    # Lo que se ve entre los tableros
        m.face([(x0, y, floor(x0) + 0.09), (x1, y, floor(x1) + 0.09), (x1, y, floor(x1) + rim), (x0, y, floor(x0) + rim)], (0, s, 0), PAJA, TELA, (1, 0, 0))
    for x, s in ((x0, -1), (x1, 1)):
        m.face([(x, -half, floor(x) + 0.09), (x, half, floor(x) + 0.09), (x, half, floor(x) + rim), (x, -half, floor(x) + rim)], (s, 0, 0), PAJA, TELA, (0, 1, 0))
    placed = 0
    while placed < 900:      # Pajas peinadas sobre el montón
        x, y = m.rng.uniform(x0 + 0.03, x1 - 0.03), m.rng.uniform(-half + 0.03, half - 0.03)
        n, turn, long = normal(x, y), m.rng.uniform(0, 6.28), m.rng.uniform(0.10, 0.26)
        if abs(y) > half * 0.6:  # Junto a los tableros, a lo largo
            turn = m.rng.choice((0.0, math.pi)) + m.rng.uniform(-0.5, 0.5)
        d = (math.cos(turn), math.sin(turn), 0.0)
        d = unit(add(d, n, -dot(d, n) + m.rng.uniform(0.0, 0.12)))
        p = (x, y, top(x, y) + 0.004)
        q = add(p, d, long)
        if q[2] < floor(q[0]) + 0.54 and not (x0 < q[0] < x1 and -half < q[1] < half):
            continue         # Atravesaría un tablero
        m.beam(p, q, 0.010, 0.008, PAJA, TELA, up=n, bevel=0.0, spread=0.45)
        placed += 1


def carro(m, w, cargo="sacos"):
    """Carro de dos ruedas apoyado en sus varas, con carga."""
    for y in (-0.72, 0.72):
        wheel(m, 0, y, 0.56, 0.56)
    m.rod((0, -0.80, 0.56), (0, 0.80, 0.56), 0.05, HIERRO, METAL, 10)
    tilt = 0.09  # Más bajo hacia las varas (+X)

    def z(x):
        return 0.78 - tilt * x

    for y in (-0.44, 0.44):
        m.beam((-1.15, y, z(-1.15)), (2.55, y, z(2.55) - 0.10), 0.09, 0.11, VIGA)
    for i in range(9):
        x = -1.10 + i * 0.245
        m.beam((x, -0.58, z(x) + 0.075), (x, 0.58, z(x) + 0.075), 0.232, 0.04, TABLA_CLARA, up=(tilt, 0, 1), bevel=0.008, spread=0.2)
    for y in (-0.57, 0.57):
        for k in range(2):
            m.beam((-1.18, y, z(-1.18) + 0.21 + k * 0.20), (1.02, y, z(1.02) + 0.21 + k * 0.20), 0.04, 0.17, TABLA, bevel=0.01, spread=0.16)
        for x in (-1.05, -0.05, 0.92):
            m.beam((x, y * 1.06, z(x) + 0.02), (x, y * 1.06, z(x) + 0.54), 0.06, 0.06, VIGA, up=(1, 0, 0))
    m.beam((1.02, -0.56, z(1.02) + 0.24), (1.02, 0.56, z(1.02) + 0.24), 0.04, 0.24, TABLA)
    m.beam((2.0, 0.44, z(2.0) - 0.12), (2.05, 0.44, 0.0), 0.06, 0.06, VIGA, up=(1, 0, 0))
    m.beam((2.0, -0.44, z(2.0) - 0.12), (2.05, -0.44, 0.0), 0.06, 0.06, VIGA, up=(1, 0, 0))
    top = 0.88
    if cargo == "heno":
        hay_load(m, z)
    elif cargo == "sacos":
        for x, y in ((-0.82, -0.26), (-0.82, 0.27), (-0.30, -0.26), (-0.32, 0.26)):
            sack(m, x, y, z(x) + 0.09, 0.25, 0.55)
        barrel(m, 0.42, 0.0, z(0.42) + 0.09, 0.30, 0.78, solid=False)
    else:
        for i in range(5):
            m.rod((-1.25, -0.36 + i * 0.18, top + 0.10), (1.20, -0.36 + i * 0.18, top - 0.10), 0.095, VIGA, MADERA, 14, cap=TESTA, lump=0.03)
        for i in range(4):
            m.rod((-1.20, -0.27 + i * 0.18, top + 0.265), (1.15, -0.27 + i * 0.18, top + 0.07), 0.095, VIGA, MADERA, 14, cap=TESTA, lump=0.03)
    m.solid(-1.2, 1.05, -0.78, 0.78, 0, 1.3)


def straws(m, x, y, z, r, count, stretch=(1.0, 1.0)):
    """Pajas sueltas que rompen el contorno de un montón."""
    for _ in range(count):
        a, up = m.rng.uniform(0, 6.28), m.rng.uniform(-0.2, 0.9)
        n = (math.cos(a) * math.cos(up) * stretch[0], math.sin(a) * math.cos(up) * stretch[1], math.sin(up) * 0.5)
        p = add((x, y, z), n, r * m.rng.uniform(0.82, 0.98))
        q = add(p, unit(add(n, (m.rng.uniform(-1, 1), m.rng.uniform(-1, 1), m.rng.uniform(-0.8, 0.4)), 0.9)), m.rng.uniform(0.10, 0.22))
        m.beam(p, q, 0.012, 0.012, PAJA, TELA, bevel=0.0, spread=0.3)


def pajar(m, w):
    """Almiar alrededor de un palo, con horca clavada y dos balas."""
    m.lathe((0, 0, 0), rounded([(1.12, 0), (1.34, 0.55), (1.22, 1.15), (0.78, 1.85), (0.22, 2.45), (0.05, 2.58)], 4), PAJA, TELA, 32, lump=0.05, folds=(11, [0.02] * 21))
    m.rod((0, 0, 2.2), (0, 0, 2.95), 0.05, VIGA, MADERA, 10)
    for z, r in ((1.28, 1.19), (1.92, 0.76)):
        m.lathe((0, 0, z), [(r, 0), (r + 0.035, 0.015), (r + 0.03, 0.05), (r - 0.02, 0.065)], VIGA, TELA, 32)
    straws(m, 0, 0, 0.75, 1.36, 160)
    straws(m, 0, 0, 1.75, 0.92, 60)
    for x, y, yaw in ((1.75, -0.55, 25), (1.62, 0.62, -12)):
        with m.at(x, y, 0, yaw):
            m.box(-0.42, 0.42, -0.25, 0.25, 0, 0.42, PAJA, TELA, 0.06, 0.02)
            for k in (-0.2, 0.2):
                m.box(k - 0.015, k + 0.015, -0.262, 0.262, -0.01, 0.432, VIGA, TELA, 0.004)
            m.solid(-0.42, 0.42, -0.25, 0.25, 0, 0.42)
    m.beam((-0.75, -1.45, 0.0), (-0.55, -1.0, 1.75), 0.035, 0.035, TABLA_CLARA)
    for k in (-0.10, 0, 0.10):
        m.beam((-0.55 + k, -1.0, 1.74), (-0.50 + k, -0.86, 2.08), 0.016, 0.016, HIERRO, METAL, bevel=0.0)
    m.beam((-0.66, -1.0, 1.74), (-0.44, -1.0, 1.74), 0.025, 0.025, HIERRO, METAL, bevel=0.0)
    for i in range(4):
        with m.at(0, 0, 0, i * 45):
            m.solid(-0.5, 0.5, -1.2, 1.2, 0, 2.0)


def gallinero(m, w):
    """Corral vallado de 4 × 4 m con caseta sobre patas, comedero y agua. Las gallinas van aparte."""
    h = 2.0
    for i in range(4):
        with m.at(0, 0, 0, i * 90):
            for k in range(8):
                x = -h + 2 * h * k / 7
                m.box(x - 0.045, x + 0.045, -h - 0.045, -h + 0.045, -0.05, 0.92 + m.rng.uniform(-0.04, 0.05), VIGA, MADERA, 0.016, 0.006)
            for z in (0.16, 0.36, 0.56, 0.78):
                m.beam((-h, -h - 0.02, z), (h, -h - 0.02, z + m.rng.uniform(-0.02, 0.02)), 0.022, 0.055, TABLA, bevel=0.005, spread=0.2)
            m.solid(-h, h, -h - 0.05, -h + 0.05, 0, 0.95)
    with m.at(-0.95, 1.10):  # Caseta
        for x in (-0.68, 0.68):
            for y in (-0.42, 0.42):
                m.box(x - 0.05, x + 0.05, y - 0.05, y + 0.05, 0, 0.62, VIGA, MADERA, 0.012)
        m.box(-0.75, 0.75, -0.50, 0.50, 0.55, 1.32, VIGA, MADERA, 0.0)
        for side, half in zip(sides(m, 1.5, 1.0), (0.75, 0.75, 0.5, 0.5)):
            planks(side, -half, half, 0.55, 1.32, -0.02, 0.03, TABLA, 0.17)
            for s in (-1, 1):
                side.box(*sorted((s * half, s * (half - 0.08))), 0.52, 1.34, 0.0, 0.05, VIGA, MADERA, 0.01)
        face = sides(m, 1.5, 1.0)[0]
        face.box(-0.17, 0.17, 0.62, 1.02, 0.02, 0.036, CARBON, YESO, 0.0)
        for a, b, c, d in ((-0.22, -0.16, 0.60, 1.08), (0.16, 0.22, 0.60, 1.08), (-0.22, 0.22, 1.02, 1.08)):
            face.box(a, b, c, d, 0.02, 0.055, TABLA_CLARA, MADERA, 0.008)
        roof = Roof(1.5, 1.0, 1.32, 0.52, eave=0.20, verge=0.16, lift=0.03)
        roof.draw(m, TEJA_MUSGO, 0.22, 0.20, rafters=False)
        for x, out in ((-0.75, -1), (0.75, 1)):
            roof.gable(m, x, 1.32, TABLA, MADERA, out, 0.05, planks=True)
        m.beam((0, -0.52, 0.60), (0, -1.35, 0.02), 0.30, 0.03, TABLA_CLARA)
        for i in range(6):
            t = (i + 0.5) / 6
            m.beam((-0.14, -0.52 - 0.83 * t, 0.625 - 0.58 * t), (0.14, -0.52 - 0.83 * t, 0.625 - 0.58 * t), 0.025, 0.025, VIGA)
        m.solid(-0.78, 0.78, -0.53, 0.53, 0, 1.5)
    with m.at(1.25, 1.45, 0, 8):  # Comedero
        m.box(-0.45, 0.45, -0.13, 0.13, 0.05, 0.10, TABLA, MADERA, 0.01)
        for y in (-0.13, 0.13):
            m.box(-0.45, 0.45, y - 0.02, y + 0.02, 0.05, 0.22, TABLA, MADERA, 0.01)
        for x in (-0.45, 0.45):
            m.box(x - 0.025, x + 0.025, -0.16, 0.16, 0, 0.25, VIGA, MADERA, 0.01)
        m.box(-0.42, 0.42, -0.11, 0.11, 0.10, 0.16, PAJA, TELA, 0.02)
    m.lathe((1.45, -1.45, 0), [(0.22, 0), (0.27, 0.10)], BARRO, YESO, 20, cap=AGUA)
    for _ in range(46):  # Paja y grano por el suelo
        x, y, a = m.rng.uniform(-1.8, 1.8), m.rng.uniform(-1.8, 1.8), m.rng.uniform(0, 3.14)
        m.beam((x, y, 0.008), (x + math.cos(a) * 0.13, y + math.sin(a) * 0.13, 0.010), 0.012, 0.010, PAJA, TELA, bevel=0.0, spread=0.3)


def bebedero(m, w):
    """Abrevadero de tronco vaciado, con barra para atar y un cubo."""
    m.box(-1.05, 1.05, -0.30, 0.30, 0.14, 0.24, TABLA, MADERA, 0.02)
    for y in (-0.29, 0.29):
        m.box(-1.10, 1.10, y - 0.055, y + 0.055, 0.14, 0.62, TABLA, MADERA, 0.028, 0.008)
    for x in (-1.05, 1.05):
        m.box(x - 0.055, x + 0.055, -0.30, 0.30, 0.14, 0.62, TABLA, MADERA, 0.028, 0.008)
    m.box(-1.0, 1.0, -0.24, 0.24, 0.50, 0.54, AGUA, METAL, 0.0)
    for x in (-0.7, 0.7):
        m.box(x - 0.10, x + 0.10, -0.38, 0.38, -0.02, 0.16, SILLAR, PIEDRA, 0.03, 0.01)
        for y in (-0.345, 0.345):
            m.box(x - 0.03, x + 0.03, y - 0.01, y + 0.01, 0.12, 0.63, HIERRO, METAL, 0.004)
    for x in (-1.0, 1.0):
        m.box(x - 0.065, x + 0.065, 0.90, 1.03, -0.05, 1.12, VIGA, MADERA, 0.02, 0.006)
    m.rod((-1.25, 0.965, 0.96), (1.25, 0.965, 0.96), 0.055, TABLA, MADERA, 12, cap=TESTA)
    rope(m, (0.35, 0.90, 1.0), (0.35, 0.88, 0.45), 0.0, 3)
    m.lathe((1.48, -0.1, 0), [(0.13, 0), (0.165, 0.30)], TABLA, MADERA, 16, cap=AGUA)
    m.lathe((1.48, -0.1, 0.20), [(0.15, 0), (0.166, 0.004), (0.168, 0.03), (0.15, 0.034)], HIERRO, METAL, 16)
    m.solid(-1.1, 1.1, -0.35, 0.35, 0, 0.62)
    m.solid(-1.1, 1.1, 0.90, 1.03, 0, 1.05)


def colmenas(m, w):
    """Tres colmenas de paja sobre un banco techado."""
    for x in (-1.35, 1.35):
        for y in (-0.32, 0.32):
            m.box(x - 0.055, x + 0.055, y - 0.055, y + 0.055, -0.03, 1.62 if y > 0 else 1.42, VIGA, MADERA, 0.015)
    m.box(-1.45, 1.45, -0.38, 0.38, 0.42, 0.49, TABLA_CLARA, MADERA, 0.012)
    for i in range(7):
        x = -1.62 + i * 0.465
        m.beam((x + 0.23, -0.62, 1.42), (x + 0.23, 0.52, 1.72), 0.455, 0.045, TABLA, bevel=0.01, spread=0.2)
    for i in range(3):
        x = -0.90 + i * 0.90
        for k in range(8):
            r = 0.31 * math.sqrt(max(0.05, 1 - (k / 8.3) ** 2.2))
            m.lathe((x, 0, 0.49 + k * 0.065), [(r - 0.02, 0), (r, 0.018), (r, 0.048), (r - 0.02, 0.066)], PAJA, TELA, 24)
        m.lathe((x, 0, 0.49 + 0.52), [(0.12, 0), (0.05, 0.03), (0.035, 0.09), (0.0, 0.10)], PAJA, TELA, 14)
        m.box(x - 0.055, x + 0.055, -0.325, -0.29, 0.50, 0.57, CARBON, YESO, 0.0)
        m.box(x - 0.09, x + 0.09, -0.40, -0.29, 0.485, 0.505, TABLA, MADERA, 0.006)
    for _ in range(26):
        tuft(m, m.rng.uniform(-1.6, 1.6), m.rng.uniform(-0.75, 0.75), m.rng.uniform(0.8, 1.3))
    m.solid(-1.45, 1.45, -0.4, 0.4, 0, 1.5)


def mesa(m, w, rich=True):
    """Mesa de tablones con dos bancos, jarras y pan."""
    for i in range(4):
        y = -0.36 + i * 0.18
        m.box(-0.95, 0.95, y + 0.004, y + 0.176, 0.70, 0.76, TABLA_CLARA, MADERA, 0.012, 0.004, spread=0.16)
    for x in (-0.68, 0.68):
        m.beam((x, -0.34, 0.02), (x, 0.10, 0.70), 0.07, 0.09, VIGA, up=(1, 0, 0))
        m.beam((x, 0.34, 0.02), (x, -0.10, 0.70), 0.07, 0.09, VIGA, up=(1, 0, 0))
        m.box(x - 0.04, x + 0.04, -0.33, 0.33, 0.63, 0.70, VIGA, MADERA, 0.01)
    m.box(-0.68, 0.68, -0.03, 0.03, 0.30, 0.37, VIGA, MADERA, 0.01)
    m.solid(-0.95, 0.95, -0.36, 0.36, 0, 0.76)
    for y in (-0.68, 0.68):
        with m.at(0, y):
            bench(m, 1.7)
    if rich:
        for x, y in ((-0.6, -0.2), (-0.35, 0.22), (0.3, -0.22), (0.68, 0.18)):
            mug(m, x, y, 0.76)
        jar(m, -0.02, 0.02, 0.76, 0.085, 0.24)
        m.lathe((0.40, 0.08, 0.76), [(0.15, 0), (0.17, 0.018), (0.12, 0.022)], TABLA, MADERA, 18, cap=TABLA)
        ball(m, 0.40, 0.08, 0.83, 0.10, OCRE, YESO, 14, 0.05, tall=0.6)
    else:
        jar(m, 0.2, 0.05, 0.76, 0.10, 0.22, CREMA)
        for k in range(5):
            ball(m, -0.35 + 0.09 * (k % 3), -0.05 + 0.10 * (k // 3), 0.81, 0.05, (ROJO, VERDE)[k % 2], YESO, 12, 0.03)


def tajo(m, w):
    """Tajo con el hacha clavada, leña partida y troncos por partir."""
    m.lathe((0, 0, -0.02), [(0.36, 0), (0.32, 0.10), (0.31, 0.52)], VIGA, MADERA, 22, lump=0.04, cap=TESTA)
    m.beam((0.02, 0.0, 0.62), (-0.50, 0.12, 1.02), 0.045, 0.038, TABLA_CLARA)
    m.block((0.05, -0.02, 0.585), (0.13, 0.022, 0.075), (unit((0.55, 0.0, -0.85)), (0, 1, 0), unit((0.85, 0, 0.55))), ACERO, METAL, 0.01)
    for i in range(15):
        a, r = m.rng.uniform(0, 6.28), m.rng.uniform(0.6, 1.25)
        with m.at(math.cos(a) * r, math.sin(a) * r, 0.0, m.rng.uniform(0, 180)):
            h = m.rng.uniform(0.06, 0.09)
            m.box(-0.21, 0.21, -h, h, 0, h * 1.6, TESTA if i % 3 else VIGA, MADERA, 0.02, 0.012, spread=0.2)
    for i in range(20):
        a, r = m.rng.uniform(0, 6.28), m.rng.uniform(0.35, 0.95)
        m.box(math.cos(a) * r - 0.03, math.cos(a) * r + 0.03, math.sin(a) * r - 0.018, math.sin(a) * r + 0.018, 0, 0.015, TESTA, MADERA, 0.004, 0.004)
    with m.at(0.2, 1.55):
        for x, z in ((-0.45, 0.17), (-0.08, 0.17), (0.29, 0.17), (-0.27, 0.46), (0.10, 0.46)):
            m.rod((x, -0.75, z), (x, 0.75, z), 0.17, VIGA, MADERA, 16, cap=TESTA, lump=0.04)
        m.solid(-0.62, 0.46, -0.75, 0.75, 0, 0.6)
    m.solid(-0.28, 0.28, -0.28, 0.28, 0, 0.5)


def cantero(m, w):
    """Rincón de cantero: banco con un sillar a medio labrar, maza y cinceles, sillares apilados por tamaños, muela y lascas."""
    rng = m.rng
    # Banco: dos pies de piedra y un tablero grueso.
    with m.at(-0.72, -0.18, 0, 4):
        for x in (-0.42, 0.42):
            m.box(x - 0.12, x + 0.12, -0.27, 0.27, -0.03, 0.42, SILLAR_OSCURO, PIEDRA, 0.03, 0.015)
        for y in (-0.165, 0.165):
            m.box(-0.64, 0.64, y - 0.16, y + 0.16, 0.42, 0.52, TABLA, MADERA, 0.018, 0.005)
        # El sillar: la mitad derecha ya lisa y a escuadra; la izquierda, en bruto y más alta.
        m.box(-0.06, 0.32, -0.19, 0.19, 0.52, 0.82, SILLAR, PIEDRA, 0.008, 0.0, spread=0.03)
        m.box(-0.36, -0.05, -0.205, 0.205, 0.52, 0.835, SILLAR, PIEDRA, 0.045, 0.022, spread=0.03)
        for i in range(34):  # Piedra a medio saltar: trozos con aristas
            x, y, z = rng.uniform(-0.33, -0.09), rng.uniform(-0.17, 0.17), 0.832
            if i % 2:
                y, z = rng.choice((-0.203, 0.203)), rng.uniform(0.58, 0.80)
            a, b = rng.uniform(0, 6.28), rng.uniform(-0.35, 0.35)
            d = unit((math.cos(a), math.sin(a) * 0.4 if i % 2 else math.sin(a), b))
            flat = unit(cross(d, (0.1, 1.0, 0.1) if i % 2 else (0.1, 0.1, 1.0)))
            r = rng.uniform(0.025, 0.055)
            m.block((x, y, z), (r, r * 0.8, r * 0.35), (d, flat, unit(cross(flat, d))), SILLAR, PIEDRA, 0.0, r * 0.22, spread=0.10)
        for k in range(5):  # Surcos del cincel en el borde de lo labrado
            m.box(-0.045 + k * 0.022, -0.036 + k * 0.022, -0.17, 0.17, 0.818, 0.8215, SILLAR_OSCURO, PIEDRA, 0.0, spread=0.05)
        # Cincel de pie, apoyado en el escalón, y la maza al lado.
        m.rod((-0.035, -0.02, 0.822), (0.075, -0.045, 0.985), 0.011, ACERO, METAL, 8)
        m.lathe((0.075, -0.045, 0.98), [(0.015, 0), (0.017, 0.008), (0.012, 0.014)], ACERO, METAL, 8, (0.55, -0.12, 0.82))
        m.lathe((0.17, 0.05, 0.822), [(0.055, 0), (0.072, 0.02), (0.066, 0.12), (0.045, 0.135)], TABLA_CLARA, MADERA, 14)      # Cabeza de la maza, de pie
        m.rod((0.17, 0.05, 0.95), (0.175, 0.055, 1.12), 0.015, VIGA, MADERA, 8)
        for i, (long, thick) in enumerate(((0.21, 0.010), (0.17, 0.013), (0.24, 0.009))):   # Cinceles en fila sobre el tablero
            m.rod((0.42 + i * 0.055, -0.20, 0.52 + thick), (0.43 + i * 0.055, -0.20 + long, 0.52 + thick), thick, ACERO if i % 2 else HIERRO, METAL, 8)
        m.beam((-0.55, -0.24, 0.528), (-0.55, 0.14, 0.528), 0.035, 0.012, HIERRO, METAL, bevel=0.0)          # Escuadra
        m.beam((-0.565, -0.24, 0.528), (-0.40, -0.24, 0.528), 0.035, 0.012, HIERRO, METAL, bevel=0.0)
        m.solid(-0.64, 0.64, -0.33, 0.33, 0, 0.84)
    # Sillares apilados sobre rastreles: los grandes abajo.
    for x in (0.34, 1.14):
        m.box(x - 0.045, x + 0.045, -0.42, 0.42, 0, 0.07, VIGA, MADERA, 0.01)
    z = 0.07
    for high, deep, cuts in ((0.32, 0.38, (0.16, 0.74, 1.32)), (0.25, 0.33, (0.20, 0.60, 0.98, 1.27)), (0.19, 0.27, (0.24, 0.55, 0.84))):
        for row in (-1, 1):
            for a, b in zip(cuts, cuts[1:]):
                if high < 0.2 and row > 0:
                    continue
                shift = rng.uniform(-0.012, 0.012)
                m.box(a + 0.008, b - 0.008, row * deep / 2 - deep / 2 + 0.006 + shift, row * deep / 2 + deep / 2 - 0.006 + shift, z, z + high - 0.004, SILLAR, PIEDRA, 0.014, 0.005, spread=0.16)
        z += high
    m.solid(0.16, 1.32, -0.38, 0.38, 0, 0.64)
    # Muela terminada, apoyada en la pila por detrás.
    m.lathe((0.72, 0.53, 0.47), [(0.48, 0), (0.50, 0.02), (0.50, 0.12), (0.48, 0.14)], SILLAR, PIEDRA, 28, (0.0, 1.0, 0.24))
    m.lathe((0.72, 0.666, 0.503), [(0.085, 0), (0.085, 0.006)], CARBON, YESO, 12, (0.0, 1.0, 0.24))
    m.solid(0.22, 1.22, 0.5, 0.85, 0, 0.9)
    # Dos piezas sueltas por labrar, de menor a mayor.
    for x, y, s, a in ((-1.22, 0.55, 0.15, 12), (-0.78, 0.60, 0.20, -7)):
        with m.at(x, y, 0, a):
            m.box(-s, s, -s * 0.75, s * 0.75, -0.02, s * 1.35, SILLAR_OSCURO, PIEDRA, 0.04, 0.02, spread=0.18)
    # Lascas: finas y con pico, más juntas al pie del banco.
    for i in range(70):
        near = i % 3
        x, y = (-0.72 + rng.gauss(0, 0.34), -0.50 + rng.gauss(0, 0.17)) if near else (rng.uniform(-1.4, 1.35), rng.uniform(-0.9, -0.42))
        r, turn = rng.uniform(0.018, 0.055), rng.uniform(0, 6.28)
        d = (math.cos(turn), math.sin(turn), rng.uniform(-0.12, 0.12))
        flat = unit(cross(unit(d), (0, 0, 1)))
        m.block((x, y, 0.010), (r, r * rng.uniform(0.45, 0.8), rng.uniform(0.004, 0.011)), (unit(d), flat, unit(cross(flat, unit(d)))), SILLAR, PIEDRA, 0.0, r * 0.28, spread=0.22)


def huerta(m, w):
    """Bancal con lechugas y un espantapájaros."""
    m.box(-1.5, 1.5, -1.1, 1.1, -0.05, 0.07, TIERRA_HUERTO, YESO, 0.05, 0.02)
    for r in range(4):
        y = -0.80 + r * 0.53
        m.box(-1.4, 1.4, y - 0.15, y + 0.15, 0.02, 0.15, tuple(c * 1.1 for c in TIERRA_HUERTO), YESO, 0.05, 0.015)
        for i in range(8):
            x = -1.25 + i * 0.36
            if abs(x) < 0.25 and r in (1, 2):
                continue
            if r % 2:
                for q in range(6):  # Puerros
                    a = q * 1.05
                    m.beam((x, y, 0.13), (x + math.cos(a) * 0.10, y + math.sin(a) * 0.10, 0.40 + 0.03 * (q % 3)), 0.03, 0.012, HOJAS, HOJA, bevel=0.0, spread=0.25)
            else:
                ball(m, x, y, 0.19, 0.075, (0.200, 0.280, 0.085), HOJA, 14, 0.10, tall=0.9)
                for q in range(11):  # Lechuga: hojas abiertas alrededor del cogollo
                    a, far = q * 2.4, 0.075 + 0.055 * (q % 3) / 2
                    c, s = math.cos(a), math.sin(a)
                    leaf = [(x + c * 0.03, y + s * 0.03, 0.145), (x + c * far - s * 0.055, y + s * far + c * 0.055, 0.215), (x + c * (far + 0.035), y + s * (far + 0.035), 0.265 - 0.03 * (q % 3)), (x + c * far + s * 0.055, y + s * far - c * 0.055, 0.215)]
                    tone = m.tone((0.170, 0.260, 0.070), 0.25)
                    m.face(leaf, (c, s, 0.8), tone, HOJA)
                    m.face(leaf, (-c, -s, -0.8), tuple(v * 0.8 for v in tone), HOJA)
    m.beam((0, 0, 0), (0, 0, 1.95), 0.06, 0.06, VIGA, up=(1, 0, 0))
    m.beam((-0.68, 0, 1.42), (0.68, 0, 1.42), 0.05, 0.05, VIGA)
    ball(m, 0, 0, 1.80, 0.16, SACO, TELA, 18, 0.03, tall=1.1)
    m.lathe((0, 0, 1.90), [(0.32, 0), (0.33, 0.02), (0.17, 0.04), (0.14, 0.20), (0.05, 0.27), (0.0, 0.28)], PAJA, TELA, 20, lump=0.04)
    for s in (-1, 1):
        ball(m, s * 0.055, -0.145, 1.83, 0.016, CARBON, YESO, 8, 0.0)
        straws(m, s * 0.70, 0, 1.42, 0.05, 9)
    for s, out in ((-1, -1), (1, 1)):  # Casaca suelta: delante y detrás
        side = Side(w, (0, out * 0.07), (0, out))
        cols, rows = 8, 5
        grid = []
        for r in range(rows + 1):
            t, row = r / rows, []
            for c in range(cols + 1):
                u = c / cols - 0.5
                wide = 1.24 if t < 0.30 else 0.52 + 0.20 * t
                row.append(side.p(u * wide, 1.50 - 0.88 * t if abs(u) < 0.26 or t >= 0.30 else 1.50 - 0.88 * t, 0.03 * math.sin(u * 16) * t))
            grid.append(row)
        w.cloth(grid, lambda c: AZUL, 0.012, lambda r, c: 0.5 * (r / rows) ** 1.5)
    for x in (-1.5, 1.5):
        for y in (-1.1, 1.1):
            m.box(x - 0.04, x + 0.04, y - 0.04, y + 0.04, 0, 0.42, VIGA, MADERA, 0.012)
    for y in (-1.1, 1.1):
        rope(m, (-1.5, y, 0.36), (1.5, y, 0.36), 0.04, 6)
    for x in (-1.5, 1.5):
        rope(m, (x, -1.1, 0.36), (x, 1.1, 0.36), 0.03, 5)


def carretilla(m, w):
    """Carretilla con hortalizas y dos cestas al lado."""
    wheel(m, 0.72, 0, 0.27, 0.27, 6)
    for y in (-0.26, 0.26):
        m.beam((-1.05, y * 1.15, 0.50), (0.74, y * 0.45, 0.28), 0.05, 0.065, VIGA)
        m.beam((-0.35, y * 1.1, 0.45), (-0.42, y * 1.2, 0.0), 0.05, 0.05, VIGA, up=(0, 1, 0))
        m.beam((-0.45, y * 1.25, 0.63), (0.48, y * 1.12, 0.55), 0.03, 0.24, TABLA)
    m.beam((-0.45, 0, 0.485), (0.48, 0, 0.375), 0.56, 0.035, TABLA_CLARA)
    m.beam((0.49, -0.28, 0.50), (0.49, 0.28, 0.50), 0.03, 0.27, TABLA)
    m.beam((-0.46, -0.30, 0.60), (-0.46, 0.30, 0.60), 0.03, 0.24, TABLA)
    for i in range(9):
        ball(m, -0.28 + 0.21 * (i % 4), -0.16 + 0.16 * (i // 3 % 3), 0.62 + 0.02 * (i % 2), 0.115, ((0.480, 0.200, 0.045), (0.200, 0.280, 0.085))[i % 2], YESO, 14, 0.05, tall=0.85)
    for x, y, c in ((-0.2, -0.85, ROJO), (0.35, -0.95, OCRE)):
        basket(m, x, y, 0.22, 0.23, c)
        for k in range(8):
            a = k * 0.785
            ball(m, x + math.cos(a) * 0.12, y + math.sin(a) * 0.12, 0.24, 0.055, c, YESO, 10, 0.0)
        ball(m, x, y, 0.27, 0.06, c, YESO, 10, 0.0)
    m.solid(-0.5, 0.95, -0.35, 0.35, 0, 0.7)


def banco(m, w):
    bench(m, 1.5)


def macetas(m, w):
    pots(m, [(-0.36, 0.02, 0.17), (0.02, -0.12, 0.13), (0.34, 0.05, 0.20)], int(m.rng.uniform(0, 4)))


def farol(m, w):
    """Farol de calle con brazo."""
    m.box(-0.16, 0.16, -0.16, 0.16, -0.05, 0.20, SILLAR, PIEDRA, 0.035, 0.012)
    m.box(-0.07, 0.07, -0.07, 0.07, 0.15, 2.85, VIGA, MADERA, 0.02, 0.005)
    m.beam((0, 0.10, 2.72), (0, -0.66, 2.72), 0.07, 0.08, VIGA)
    m.beam((0, -0.04, 2.30), (0, -0.44, 2.69), 0.05, 0.06, VIGA)
    m.lathe((0, 0, 2.85), [(0.10, 0), (0.10, 0.03), (0.0, 0.12)], VIGA, MADERA, 4)
    big_lantern(m, 0, -0.56, 2.60)
    m.solid(-0.12, 0.12, -0.12, 0.12, 0, 2.8)


def banderines(m, w, points):
    """Cuerdas de banderines entre puntos (x, y, z). Los que nacen del suelo llevan su palo."""
    colors = (ROJO, OCRE, AZUL, CREMA, VERDE)
    for x, y, z, pole in points:
        if pole:
            m.rod((x, y, -0.05), (x, y, z + 0.12), 0.055, VIGA, MADERA, 12, cap=TESTA, taper=0.8)
            m.solid(x - 0.08, x + 0.08, y - 0.08, y + 0.08, 0, z)
    k = 0
    for (ax, ay, az, _), (bx, by, bz, _) in zip(points, points[1:]):
        d = math.dist((ax, ay, az), (bx, by, bz))
        line = rope(m, (ax, ay, az), (bx, by, bz), d * 0.045, 14)
        n = max(3, int(d / 0.34))
        for i in range(n):
            t0 = (i + 0.18) / n
            t1 = (i + 0.82) / n

            def on(t):
                f = t * 14
                j = min(13, int(f))
                return add(line[j], sub(line[j + 1], line[j]), f - j)

            p, q = on(t0), on(t1)
            tip = (add(p, sub(q, p), 0.5)[0], add(p, sub(q, p), 0.5)[1], (p[2] + q[2]) / 2 - 0.27)
            normal = unit(cross(sub(q, p), (0, 0, 1)))
            tone = w.tone(colors[k % 5], 0.08)
            k += 1
            for s in (1, -1):
                w.face([add(p, normal, 0.004 * s), add(q, normal, 0.004 * s), add(tip, normal, 0.004 * s)], tuple(c * s for c in normal), tone, [loose(TELA, 0.0), loose(TELA, 0.0), loose(TELA, 0.55)])


# ---- Señales --------------------------------------------------------------------------------------------------------

def poste(m, w, arrows):
    """Poste con flechas: (texto, dirección en grados del mundo). La más alta es la primera."""
    top = 1.62 + 0.31 * len(arrows)
    m.box(-0.17, 0.17, -0.17, 0.17, -0.05, 0.18, SILLAR, PIEDRA, 0.035, 0.012)
    m.box(-0.065, 0.065, -0.065, 0.065, 0.1, top, VIGA, MADERA, 0.02, 0.005)
    m.lathe((0, 0, top), [(0.095, 0), (0.095, 0.03), (0.0, 0.13)], VIGA, MADERA, 4)
    for i, (words, yaw) in enumerate(arrows):
        z, high = top - 0.24 - 0.31 * i, 0.125
        long = text_width(words, high) + 0.46
        with m.at(0, 0, 0, yaw):  # La tabla sale del poste hacia +X
            a, b = -0.20, -0.20 + long
            for out in (-1, 1):
                side = Side(m, (0, out * 0.075), (0, out))
                s = -out  # u de Side respecto a X
                pts = [(a, z - 0.12), (b, z - 0.12), (b + 0.17, z), (b, z + 0.12), (a, z + 0.12), (a + 0.07, z)]
                body = [(s * u, v) for u, v in (pts[0], pts[1], pts[2], pts[3], pts[4])]
                cut(side, body, -0.0 if out > 0 else -0.0, 0.028, TABLA_CLARA)
                text(side, s * ((a + b) / 2 + 0.04), z - high / 2, high, words, TINTA, 0.028, 0.008, 0.17)
            m.box(a, b, -0.075, 0.075, z - 0.115, z + 0.115, TABLA_CLARA, MADERA, 0.0)
    m.solid(-0.1, 0.1, -0.1, 0.1, 0, top)


def cartel(m, w, words):
    """Poste con brazo y tabla colgada: el nombre del oficio, por las dos caras."""
    long = text_width(words, 0.15) + 0.30
    m.box(-0.16, 0.16, -0.16, 0.16, -0.05, 0.18, SILLAR, PIEDRA, 0.035, 0.012)
    m.box(-0.065, 0.065, -0.065, 0.065, 0.1, 2.75, VIGA, MADERA, 0.02, 0.005)
    m.beam((-0.12, 0, 2.60), (long + 0.26, 0, 2.60), 0.08, 0.09, VIGA)
    m.beam((0.04, 0, 2.22), (0.40, 0, 2.57), 0.055, 0.065, VIGA)
    middle = 0.13 + long / 2
    for x in (middle - long * 0.36, middle + long * 0.36):
        m.beam((x, 0, 2.56), (x, 0, 2.38), 0.018, 0.018, HIERRO, METAL, bevel=0.0)
    for out in (-1, 1):
        side = Side(m, (middle, 0), (0, out))
        h = long / 2
        cut(side, [(-h, 2.05), (-h + 0.07, 1.98), (h - 0.07, 1.98), (h, 2.05), (h, 2.34), (h - 0.07, 2.41), (-h + 0.07, 2.41), (-h, 2.34)], 0.0, 0.025, TABLA_CLARA)
        text(side, 0, 2.12, 0.15, words, TINTA, 0.025, 0.010, 0.17)
    m.solid(-0.1, 0.1, -0.1, 0.1, 0, 2.7)


# ---- Animales -------------------------------------------------------------------------------------------------------
# Miran hacia +X. Cada función devuelve cuerpo, cabeza y miembro, con el origen donde giran.
HEN_COLORS = (((0.300, 0.130, 0.055), (0.120, 0.060, 0.035)), ((0.520, 0.470, 0.380), (0.330, 0.290, 0.230)), ((0.110, 0.085, 0.070), (0.055, 0.050, 0.055)))
HEN_HEAD, HEN_LEG = (0.105, 0.0, 0.270), (0.0, 0.050, 0.135)


def gallina(kind=0):
    body, wing = HEN_COLORS[kind % 3]
    b, h, leg = Mesh(1 + kind), Mesh(2), Mesh(3)
    b.lathe((-0.15, 0, 0.205), rounded([(0.0, 0), (0.060, 0.03), (0.098, 0.11), (0.100, 0.18), (0.070, 0.26), (0.0, 0.31)]), body, TELA, 20, (1, 0, 0.12), squash=(1.05, 0.88))
    for s in (-1, 1):
        b.lathe((-0.13, s * 0.080, 0.232), rounded([(0.0, 0), (0.050, 0.06), (0.060, 0.13), (0.0, 0.21)]), wing, TELA, 14, (1, 0, 0.05), squash=(0.95, 0.36))
    for i in range(5):  # Cola en abanico
        y = (i - 2) * 0.018
        side = 0.030
        base, tip = (-0.125, y * 0.6, 0.235), (-0.225 + abs(i - 2) * 0.012, y * 2.0, 0.375 - abs(i - 2) * 0.022)
        b.beam(base, tip, side, 0.010, wing, TELA, up=(1, 0, 0.6), bevel=0.003)
    h.lathe((-0.03, 0, -0.03), rounded([(0.056, 0), (0.046, 0.05), (0.034, 0.09)]), body, TELA, 16, (0.35, 0, 1))
    ball(h, 0.016, 0, 0.088, 0.037, body, TELA, 16, 0.0, squash=(1.12, 0.95))
    h.lathe((0.045, 0, 0.084), [(0.014, 0), (0.0, 0.036)], (0.480, 0.260, 0.060), YESO, 8, (1, 0, -0.25))
    for x, r in ((0.030, 0.012), (0.012, 0.016), (-0.008, 0.013)):
        ball(h, x, 0, 0.122, r, (0.480, 0.045, 0.030), YESO, 10, 0.0, squash=(1, 0.5))
    ball(h, 0.042, 0, 0.055, 0.012, (0.480, 0.045, 0.030), YESO, 10, 0.0, tall=1.3)
    for s in (-1, 1):
        ball(h, 0.033, s * 0.029, 0.096, 0.0065, CARBON, METAL, 8, 0.0)
    yellow = (0.460, 0.270, 0.075)
    leg.rod((0, 0, 0), (0, 0, -0.128), 0.008, yellow, YESO, 8)
    for a in (-0.6, 0, 0.6, math.pi):
        leg.beam((0, 0, -0.128), (math.cos(a) * 0.045, math.sin(a) * 0.045, -0.131), 0.008, 0.007, yellow, YESO, bevel=0.0)
    return b, h, leg


CAT_HEAD, CAT_TAIL = (0.075, 0.0, 0.265), (-0.110, 0.0, 0.030)


def gato():
    fur, dark, cream = (0.430, 0.215, 0.075), (0.270, 0.115, 0.045), (0.560, 0.450, 0.310)
    b, h, tail = Mesh(5), Mesh(6), Mesh(7)
    b.lathe((-0.045, 0, 0), rounded([(0.085, 0), (0.108, 0.06), (0.095, 0.15), (0.065, 0.23), (0.045, 0.28), (0.0, 0.30)]), fur, TELA, 22, (0.26, 0, 1), squash=(0.92, 1.05))
    b.lathe((0.060, 0, 0.05), rounded([(0.0, 0), (0.048, 0.06), (0.042, 0.14), (0.0, 0.20)]), cream, TELA, 14, (0.08, 0, 1), squash=(0.95, 0.6))
    for s in (-1, 1):
        b.rod((0.060, s * 0.032, 0.15), (0.098, s * 0.032, 0.008), 0.022, fur, TELA, 12, taper=0.85)
        ball(b, 0.108, s * 0.033, 0.014, 0.022, cream, TELA, 12, 0.0, tall=0.65)
        ball(b, -0.015, s * 0.082, 0.058, 0.055, fur, TELA, 14, 0.0, squash=(1.25, 0.8))
        ball(b, 0.045, s * 0.088, 0.014, 0.024, cream, TELA, 12, 0.0, squash=(1.5, 0.9), tall=0.6)
    for i in range(3):
        b.beam((-0.120 + i * 0.030, -0.05, 0.13 + i * 0.045), (-0.120 + i * 0.030, 0.05, 0.13 + i * 0.045), 0.012, 0.012, dark, TELA)
    ball(h, 0.012, 0, 0.045, 0.062, fur, TELA, 20, 0.0, squash=(0.95, 1.08), tall=0.90)
    ball(h, 0.060, 0, 0.027, 0.026, cream, TELA, 14, 0.0, squash=(0.9, 1.25), tall=0.75)
    ball(h, 0.083, 0, 0.036, 0.007, (0.420, 0.160, 0.130), YESO, 8, 0.0)
    for s in (-1, 1):
        h.lathe((0.0, s * 0.040, 0.082), [(0.026, 0), (0.0, 0.050)], fur, TELA, 8, (0.05, s * 0.28, 1), squash=(1.0, 0.6))
        ball(h, 0.060, s * 0.026, 0.056, 0.0105, (0.330, 0.360, 0.080), CRISTAL, 10, 0.0)
        ball(h, 0.0685, s * 0.026, 0.056, 0.0050, CARBON, METAL, 8, 0.0, tall=1.6)
        for k in (-1, 1):
            h.beam((0.070, s * 0.020, 0.028), (0.075, s * 0.080, 0.028 + k * 0.010), 0.0016, 0.0016, cream, TELA, bevel=0.0)
    p = (0.0, 0.0, 0.0)
    for i in range(9):
        a = 0.25 * i
        q = add(p, (-0.036 * math.cos(a), 0.036 * math.sin(a), -0.012 if i < 2 else 0.0))
        tail.rod(p, q, 0.020 - 0.0008 * i, dark if i % 3 == 2 else fur, TELA, 10)
        p = q
    return b, h, tail


BIRD_WING = (0.02, 0.028, 0.0)


def pajaro():
    dark, light = (0.075, 0.075, 0.095), (0.430, 0.400, 0.350)
    b, wing = Mesh(8), Mesh(9)
    b.lathe((-0.15, 0, 0), rounded([(0.012, 0), (0.030, 0.06), (0.042, 0.14), (0.034, 0.21), (0.030, 0.25), (0.0, 0.29)]), dark, TELA, 12, (1, 0, 0))
    b.lathe((0.135, 0, 0), [(0.010, 0), (0.0, 0.035)], (0.400, 0.240, 0.070), YESO, 6, (1, 0, -0.1))
    b.lathe((-0.04, 0, -0.012), rounded([(0.0, 0), (0.034, 0.06), (0.0, 0.14)]), light, TELA, 10, (1, 0, 0))
    for s in (-1, 1):
        for up in (-1, 1):
            b.face([(-0.13, 0, 0.004 * up), (-0.13, s * 0.022, 0.004 * up), (-0.27, s * 0.060, 0.004 * up), (-0.22, 0.0, 0.004 * up)], (0, 0, up), dark, TELA)
    for up in (-1, 1):
        z = 0.004 * up
        wing.face([(0.055, 0, z), (0.075, 0.17, z), (-0.045, 0.19, z), (-0.075, 0, z)], (0, 0, up), dark, TELA)
        wing.face([(0.075, 0.17, z), (-0.02, 0.40, z), (-0.055, 0.38, z), (-0.045, 0.19, z)], (0, 0, up), dark, TELA)
    return b, None, wing
