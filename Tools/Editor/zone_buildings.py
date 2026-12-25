"""Edificios del pueblo, con geometría propia en estilo pictórico (Paola, 23 dic: sin huecos y con el estilo aprobado).

Cada edificio es una malla a medida: tejado continuo de tejas con canto y cerrado por debajo, muros con grosor, y los
objetos de su oficio. No usa modelos de terceros. Las formas están en village_geometry.py; aquí, el diseño, el material
y cómo se colocan. Medidas en metros, PROVISIONALES. Los assets se crean en /Game/Local/Pueblo, que no se sube.

Lo usan create_test_zone.py (zona entera) y rebuild_village.py (solo el pueblo, sobre el mapa que haya).
"""
import math
import os
import re
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import graphics_params as gp  # noqa: E402
from material_builder import FLOAT1, FLOAT3, Builder  # noqa: E402
from pincel import PINCEL, ROOF, SUN_YAW  # noqa: E402
from village_geometry import CRISTAL, HOJA, MADERA, METAL, PIEDRA, TEJA, TELA, YESO, Mesh, Side  # noqa: E402

FOLDER = "/Game/Local/Pueblo"
M = 100.0
SHADE_FILL = 1.0     # Parámetro «RellenoSombra» de M_Pueblo_Pictorico: luz añadida a mano en la sombra. Con ciclo de noche, bajarlo a 0

# Colores (lineales), emparentados con las paletas de pincel.py y algo más claros: en sombra no se quedan en negro.
VIGA = (0.165, 0.100, 0.058)
TABLA = (0.235, 0.155, 0.092)
TABLA_CLARA = (0.360, 0.250, 0.150)
TESTA = (0.430, 0.310, 0.190)
SILLAR = (0.330, 0.268, 0.195)
SILLAR_OSCURO = (0.245, 0.196, 0.142)
MORTERO = (0.180, 0.143, 0.102)
CAL = (0.520, 0.415, 0.285)
OCRE = (0.430, 0.300, 0.165)
CAL_FRIA = (0.480, 0.415, 0.310)
TEJA_ROJA = (ROOF[2][0] * 1.05, ROOF[2][1] * 0.92, ROOF[2][2] * 0.85)
TEJA_PARDA = (0.200, 0.128, 0.086)
TEJA_MUSGO = (0.165, 0.150, 0.088)
HIERRO = (0.110, 0.092, 0.080)
ACERO = (0.300, 0.290, 0.275)
BRONCE = (0.420, 0.235, 0.090)
CARBON = (0.035, 0.032, 0.034)
SACO = (0.500, 0.355, 0.195)
BARRO = (0.330, 0.150, 0.085)
ROJO = (0.330, 0.070, 0.045)
VERDE = (0.105, 0.180, 0.105)
AZUL = (0.095, 0.165, 0.200)
CREMA = (0.520, 0.440, 0.310)
VIDRIO = (0.640, 0.345, 0.100)
HOJAS = (0.110, 0.180, 0.050)
FLOR = (0.480, 0.110, 0.070)
AGUA = (0.060, 0.120, 0.135)


# ---- Tejado ---------------------------------------------------------------------------------------------------------

class Roof:
    """Tejado a dos aguas con la cumbrera a lo largo de X. Los faldones son algo cóncavos y suben un poco en las puntas."""

    def __init__(self, L, W, H, rise, eave=0.55, verge=0.45, lift=0.10):
        self.L, self.W, self.H, self.rise, self.lift = L, W, H, rise, lift
        self.x1, self.y1 = L / 2 + verge, W / 2 + eave

    def under(self, x, y):
        """Altura de la cara de abajo."""
        v = abs(y) / (self.W / 2)
        belly = 0.10 * math.sin(math.pi * v) if v < 1 else -0.10 * math.pi * (v - 1.0)
        return self.H + self.rise * (1 - v - belly) + self.lift * (x / self.x1) ** 2

    def draw(self, m, color, tile=0.34, row=0.30, rafters=True):
        rng, thick = m.rng, 0.09
        xs = [-self.x1 + 2 * self.x1 * i / 8 for i in range(9)]
        for s in (-1, 1):
            ys = [s * self.y1 * i / 7 for i in range(8)]
            for i in range(8):
                for j in range(7):
                    quad = [(xs[i], ys[j]), (xs[i + 1], ys[j]), (xs[i + 1], ys[j + 1]), (xs[i], ys[j + 1])]
                    m.face([(x, y, self.under(x, y)) for x, y in quad], (0, 0, -1), TABLA, MADERA, (1, 0, 0))
                    m.face([(x, y, self.under(x, y) + thick) for x, y in quad], (0, 0, 1), TEJA_PARDA, TEJA)
            # Aleros: tabla de canto a lo largo y otra siguiendo cada punta.
            for i in range(8):
                a, b = xs[i], xs[i + 1]
                m.beam((a - 0.015, s * self.y1, self.under(a, self.y1) + 0.03), (b + 0.015, s * self.y1, self.under(b, self.y1) + 0.03), 0.07, 0.17, VIGA, bevel=0.012, spread=0.03)
            for x in (-self.x1, self.x1):
                n = 7 if self.W > 2 else 3  # Los tejadillos, con menos tramos: si no, la tabla sale dentada
                for j in range(n):
                    a, b = s * self.y1 * j / n, s * self.y1 * (j + 1) / n
                    m.beam((x, a - s * 0.02, self.under(x, a) + 0.015), (x, b + s * 0.02, self.under(x, b) + 0.015), 0.09, 0.25 if self.W > 2 else 0.17, VIGA, bevel=0.008, spread=0.02)
            if rafters:
                n = max(3, round(self.L / 0.75))
                for i in range(n + 1):
                    x = -self.L / 2 + self.L * i / n
                    pts = [(x, s * y, self.under(x, y) - 0.05) for y in (0.02, self.W / 4, self.W / 2, self.y1 - 0.08)]
                    for p, q in zip(pts, pts[1:]):
                        m.beam(p, q, 0.10, 0.12, VIGA, bevel=0.012, spread=0.05)
            # Tejas: hiladas solapadas, desde el alero hasta la cumbrera.
            slope = math.hypot(self.y1, self.under(0, 0) - self.under(0, self.y1))
            rows = max(4, round(slope / row))
            for r in range(rows):
                low, high = self.y1 * (1 - r / rows) + (0.05 if r == 0 else 0), max(0.0, self.y1 * (1 - (r + 1.45) / rows))
                x = -self.x1 - 0.03 - (tile / 2 if r % 2 else 0)
                while x < self.x1:
                    w = tile * rng.uniform(0.88, 1.12)
                    a, b = max(x, -self.x1 - 0.03) + 0.006, min(x + w, self.x1 + 0.03) - 0.006
                    x += w
                    if b - a > 0.05:
                        self._tile(m, a, b, s, low + rng.uniform(-0.015, 0.015), high, color, thick)
        # Cumbrera de tejas curvas: tapa la unión de los dos faldones.
        n = max(4, round(2 * self.x1 / 0.45))
        for i in range(n):
            a, b = -self.x1 - 0.04 + (2 * self.x1 + 0.08) * i / n, -self.x1 - 0.04 + (2 * self.x1 + 0.08) * (i + 1) / n
            m.lathe((a - 0.03, 0, self.under(a, 0) + 0.075), [(0.105, 0), (0.135, 0.03), (0.115, b - a + 0.04)], color, TEJA, 10, (1, 0, (self.under(b, 0) - self.under(a, 0)) / (b - a)))

    def _tile(self, m, a, b, s, low, high, color, thick):
        tone, w = m.tone(color, 0.26), b - a
        shape = [(a, 1.0), (b, 1.0), (b, 0.20), (b - 0.16 * w, 0.05), (a + 0.5 * w, 0.0), (a + 0.16 * w, 0.05), (a, 0.20)]
        base, tip = m.rng.uniform(0.050, 0.070), 0.012

        def at(x, t, extra):
            y = low + (high - low) * t
            return (x, s * y, self.under(x, y) + thick + base + (tip - base) * t + extra)

        top = [at(x, t, 0.0) for x, t in shape]
        shift = (m.rng.uniform(0, 40), m.rng.uniform(0, 40))
        m.face([top[0], top[1], top[2], top[6]], (0, s * 0.5, 1), tone, TEJA, (1, 0, 0), shift=shift)
        m.face(top[2:], (0, s * 0.5, 1), tone, TEJA, (1, 0, 0), shift=shift)
        edge = tuple(c * 0.72 for c in tone)
        for i in (1, 2, 3, 4, 5, 6):  # Canto: baja hasta tocar la hilada de debajo
            p, q = shape[i], shape[(i + 1) % 7]
            out = (1 if i == 1 else -1 if i == 6 else (q[1] - p[1]) * 0.5, s, 0)
            m.face([at(*p, 0), at(*q, 0), at(*q, -0.06), at(*p, -0.06)], out, edge, TEJA, (1, 0, 0))

    def gable(self, m, x, z0, color, kind, out, thick=0.2, planks=False):
        """Hastial cerrado hasta tocar el tejado. out: +1 o -1, hacia dónde da."""
        half, n = self.W / 2 - 0.02, 14
        inner = x - out * thick
        ys = [-half + 2 * half * i / n for i in range(n + 1)]
        for a, b in zip(ys, ys[1:]):
            tone = m.tone(color, 0.14) if planks else color
            for wall, side in ((x + (0.012 * (len(m.points) % 2) if planks else 0), out), (inner, -out)):
                m.face([(wall, a, z0), (wall, b, z0), (wall, b, self.under(x, b) + 0.05), (wall, a, self.under(x, a) + 0.05)], (side, 0, 0), tone, kind, (0, 0, 1))
            m.face([(x, a, z0), (x, b, z0), (inner, b, z0), (inner, a, z0)], (0, 0, -1), color, kind)

    def truss(self, m, x, out=0, post=True):
        """Armazón visto: tirante, pendolón y dos tornapuntas."""
        o, half = x + out * 0.04, self.W / 2
        m.beam((o, -half - 0.05, self.H + 0.06), (o, half + 0.05, self.H + 0.06), 0.16, 0.20, VIGA)
        if post:
            m.beam((o, 0, self.H + 0.1), (o, 0, self.under(x, 0) + 0.02), 0.15, 0.16, VIGA)
            for s in (-1, 1):
                m.beam((o, 0, self.H + 0.18), (o, s * half * 0.5, self.under(x, half * 0.5) - 0.02), 0.12, 0.13, VIGA)

    def solid(self, m):
        """Dos faldones macizos para el choque y la cámara."""
        for s in (-1, 1):
            m.solid_hull([(x, s * y, self.under(0, y) + z) for x in (-self.x1, self.x1) for y in (0.0, self.y1) for z in (0.0, 0.15)])


# ---- Paños de fachada -----------------------------------------------------------------------------------------------

def sides(m, L, W):
    """Frente, trasera, lado -X y lado +X de una planta rectangular."""
    return Side(m, (0, -W / 2), (0, -1)), Side(m, (0, W / 2), (0, 1)), Side(m, (-L / 2, 0), (-1, 0)), Side(m, (L / 2, 0), (1, 0))


def masonry(side, u0, u1, z0, z1, color=SILLAR, row=0.27, proud=0.05, holes=()):
    """Sillares a hiladas, con juntas hundidas. holes: huecos (u0, u1, z0, z1) que se respetan."""
    rng = side.m.rng
    rows = max(1, round((z1 - z0) / row))
    h = (z1 - z0) / rows
    for r in range(rows):
        u, a, b = u0, z0 + r * h + 0.008, z0 + (r + 1) * h - 0.008
        while u < u1 - 0.01:
            w = rng.uniform(0.30, 0.62)
            if u1 - u - w < 0.22:
                w = u1 - u
            pieces = [(u, u + w)]
            for h0, h1, hz0, hz1 in holes:
                if a < hz1 and b > hz0:
                    pieces = [q for p in pieces for q in ((p[0], min(p[1], h0)), (max(p[0], h1), p[1])) if q[1] - q[0] > 0.05]
            for p0, p1 in pieces:
                side.box(p0 + 0.008, p1 - 0.008, a, b, -0.10, proud + rng.uniform(-0.015, 0.02), color, PIEDRA, 0.022, 0.007, 0.17)
            u += w


def frame(side, u0, u1, z0, z1, posts=(), braces=(), rails=(), deep=0.07):
    """Entramado de madera sobre el paño: solera, carrera, esquinas y lo que se pida."""
    for z in (z0 + 0.08, z1 - 0.09):
        side.box(u0 - 0.03, u1 + 0.03, z - 0.09, z + 0.09, -0.06, deep, VIGA, MADERA, 0.018, 0.005)
    for u in (u0 + 0.08, u1 - 0.08, *posts):
        side.box(u - 0.095, u + 0.095, z0, z1, -0.06, deep + 0.015, VIGA, MADERA, 0.018, 0.005)
    for a, b, z in rails:
        side.box(a, b, z - 0.07, z + 0.07, -0.06, deep - 0.01, VIGA, MADERA, 0.016, 0.004)
    for a, za, b, zb in braces:
        k = 0.13 / math.hypot(b - a, zb - za)  # Las puntas quedan metidas en las vigas
        side.strut(a - (b - a) * k, za - (zb - za) * k, b + (b - a) * k, zb + (zb - za) * k, 0.14, -0.05, deep - 0.015, VIGA)


def window(side, u, z, w=0.85, h=1.05, shutters=VERDE, box=False, base=0.0):
    """Ventana con marco, cristal cálido (no enseña el interior), travesaños y contraventanas abiertas."""
    side.box(u - w / 2, u + w / 2, z, z + h, base - 0.05, base + 0.035, VIDRIO, CRISTAL, 0.0, spread=0.05)
    for a, b, c, d in ((u - w / 2 - 0.09, u - w / 2 + 0.01, z - 0.05, z + h + 0.05), (u + w / 2 - 0.01, u + w / 2 + 0.09, z - 0.05, z + h + 0.05),
                       (u - w / 2 - 0.13, u + w / 2 + 0.13, z + h, z + h + 0.12), (u - w / 2 - 0.15, u + w / 2 + 0.15, z - 0.12, z)):
        side.box(a, b, c, d, base - 0.05, base + (0.17 if d == z else 0.115), TABLA, MADERA)
    side.box(u - 0.022, u + 0.022, z, z + h, base, base + 0.065, VIGA, MADERA, 0.008)
    for k in (1 / 3, 2 / 3):
        side.box(u - w / 2, u + w / 2, z + h * k - 0.018, z + h * k + 0.018, base, base + 0.058, VIGA, MADERA, 0.008)
    if shutters:
        for s in (-1, 1):
            leaf = w * 0.5
            inner = u + s * (w / 2 + 0.10)
            for i in range(3):
                a, b = sorted((inner + s * leaf * i / 3, inner + s * leaf * (i + 1) / 3))
                side.box(a + 0.004, b - 0.004, z - 0.03, z + h + 0.03, base - 0.02, base + 0.085, shutters, MADERA, 0.010)
            for k in (0.18, 0.80):
                a, b = sorted((inner + s * 0.02, inner + s * (leaf - 0.02)))
                side.box(a, b, z + h * k - 0.04, z + h * k + 0.04, base + 0.05, base + 0.115, VIGA, MADERA, 0.010)
    if box:  # Jardinera con flores, apoyada en dos ménsulas
        side.box(u - w / 2, u + w / 2, z - 0.36, z - 0.14, base - 0.02, base + 0.30, TABLA, MADERA)
        for k in (-0.3, 0.3):
            side.strut(u + w * k, z - 0.55, u + w * k, z - 0.34, 0.06, base, base + 0.18, VIGA)
        rng = side.m.rng
        for i in range(44):  # Mata baja de hojas y, encima, flores pequeñas
            bloom = i >= 24
            at = side.p(u + rng.uniform(-0.44, 0.44) * w, z - (0.10 if bloom else 0.17) + rng.uniform(-0.02, 0.03), base + rng.uniform(0.05, 0.27))
            r = 0.030 if bloom else 0.062
            side.m.lathe(at, rounded([(r * 0.4, 0), (r, r * 0.6), (r * 0.7, r * 1.5), (0.0, r * 1.8)], 2), (FLOR, FLOR, CREMA)[i % 3] if bloom else HOJAS, HOJA, 12, lump=0.10)


def door(side, u, w=1.05, h=2.1, z=0.08, color=TABLA, base=0.0, step=True):
    """Puerta de tablas con marco grueso, herrajes, tirador y escalón."""
    n = 5
    for i in range(n):
        a = u - w / 2 + w * i / n
        side.box(a + 0.004, a + w / n - 0.004, z, z + h, base - 0.05, base + 0.055, color, MADERA, 0.010, spread=0.2)
    for s in (-1, 1):
        side.box(u + s * (w / 2 + 0.07) - 0.09, u + s * (w / 2 + 0.07) + 0.09, 0, z + h + 0.02, base - 0.08, base + 0.14, VIGA, MADERA, 0.02, 0.005)
    side.box(u - w / 2 - 0.24, u + w / 2 + 0.24, z + h, z + h + 0.20, base - 0.08, base + 0.17, VIGA, MADERA, 0.025, 0.006)
    for k in (0.17, 0.80):
        side.box(u - w / 2, u + w * 0.30, z + h * k - 0.035, z + h * k + 0.035, base + 0.04, base + 0.075, HIERRO, METAL, 0.008)
    side.m.lathe(side.p(u + w * 0.36, z + h * 0.47, base + 0.05), [(0.05, 0), (0.05, 0.015), (0.022, 0.03), (0.045, 0.06), (0.0, 0.085)], BRONCE, METAL, 10, side.n)
    if step:
        side.box(u - w / 2 - 0.22, u + w / 2 + 0.22, 0, 0.10, 0, 0.52, SILLAR, PIEDRA, 0.03, 0.01)


def ivy(side, u0, u1, height, base=0.07, count=520):
    """Enredadera: hojas en rombo, más densas abajo."""
    m, rng = side.m, side.m.rng
    for i in range(5):
        u, middle = u0 + (u1 - u0) * (i + 0.5) / 5, (u0 + u1) / 2
        side.strut(u, 0, middle + (u - middle) * 0.35, height * rng.uniform(0.55, 0.8), 0.025, base - 0.02, base + 0.01, VIGA, 0.005)
    for _ in range(count):
        t = rng.random() ** 1.4
        u = (u0 + u1) / 2 + (u1 - u0) / 2 * rng.uniform(-1, 1) * (1 - 0.55 * t)
        size, turn = rng.uniform(0.045, 0.085), rng.uniform(-0.6, 0.6)
        middle, tilt = side.p(u, 0.05 + t * height, base + rng.uniform(0.02, 0.09)), rng.uniform(0.01, 0.05)
        pts = []
        for a, r in ((0, 1.0), (1, 0.6), (2, 1.0), (3, 0.6)):
            angle = turn + a * math.pi / 2 - math.pi / 2
            du, dz = math.cos(angle) * size * r, math.sin(angle) * size * r
            pts.append(tuple(middle[k] + side.u[k] * du + side.n[k] * (tilt if a == 0 else 0) + (dz if k == 2 else 0) for k in range(3)))
        m.face(pts, side.n, m.tone(HOJAS, 0.35), HOJA)


def sign(m, roof, x, icon):
    """Rótulo con el dibujo del oficio, clavado en la tabla del alero de delante: se lee desde la plaza y no estorba el paso."""
    z = roof.under(x, roof.y1) + 0.03
    side = Side(m, (0, -roof.y1 - 0.035), (0, -1))
    side.box(x - 0.42, x + 0.42, z - 0.27, z + 0.27, 0, 0.05, TABLA_CLARA, MADERA, 0.015)
    for k in (-1, 1):
        side.box(x - 0.46, x + 0.46, z + k * 0.27 - 0.035, z + k * 0.27 + 0.035, -0.01, 0.075, VIGA, MADERA)
        side.box(x + k * 0.42 - 0.035, x + k * 0.42 + 0.035, z - 0.27, z + 0.27, -0.01, 0.07, VIGA, MADERA)
    icon(Side(m, (x, -roof.y1 - 0.085), (0, -1)), z)


def icon_anvil(f, z):
    f.box(-0.26, 0.26, z + 0.03, z + 0.15, 0, 0.025, HIERRO, METAL, 0.006)
    f.box(-0.09, 0.09, z - 0.10, z + 0.03, 0, 0.025, HIERRO, METAL, 0.006)
    f.box(-0.18, 0.18, z - 0.18, z - 0.10, 0, 0.025, HIERRO, METAL, 0.006)


def icon_saw(f, z):
    f.box(-0.30, 0.12, z - 0.05, z + 0.08, 0, 0.025, HIERRO, METAL, 0.006)
    f.box(0.12, 0.30, z - 0.10, z + 0.12, 0, 0.03, ROJO, MADERA, 0.01)


def icon_crate(f, z):
    f.box(-0.20, 0.20, z - 0.18, z + 0.18, 0, 0.018, TABLA, MADERA, 0.006)
    for k in (-1, 1):
        f.box(-0.21, 0.21, z + k * 0.165 - 0.025, z + k * 0.165 + 0.025, 0, 0.032, VIGA, MADERA, 0.006)
        f.box(k * 0.185 - 0.025, k * 0.185 + 0.025, z - 0.18, z + 0.18, 0, 0.030, VIGA, MADERA, 0.006)
    f.strut(-0.17, z - 0.15, 0.17, z + 0.15, 0.05, 0.01, 0.028, VIGA, 0.005)


# ---- Objetos --------------------------------------------------------------------------------------------------------

def barrel(m, x, y, z=0.0, r=0.32, h=0.95, fill=None, solid=True):
    bulge = [(r * (0.80 + 0.20 * math.sin(math.pi * t)), h * t) for t in (i / 10 for i in range(11))]
    m.lathe((x, y, z), bulge, TABLA, MADERA, 24, cap=fill or TESTA)
    for t in (0.10, 0.32, 0.68, 0.90):
        ring = r * (0.80 + 0.20 * math.sin(math.pi * t))
        m.lathe((x, y, z + h * t - 0.025), [(ring - 0.01, 0), (ring + 0.014, 0.004), (ring + 0.014, 0.046), (ring - 0.01, 0.05)], HIERRO, METAL, 24)
    m.lathe((x, y, z + h - 0.005), [(r * 0.80, 0), (r * 0.80, 0.03), (r * 0.70, 0.03), (r * 0.70, 0.0)], TABLA, MADERA, 24)
    if solid:
        m.solid(x - r * 0.85, x + r * 0.85, y - r * 0.85, y + r * 0.85, z, z + h)


def crate(m, x, y, z=0.0, w=0.6, h=0.5, d=None, yaw=0.0, solid=True):
    d = d or w
    with m.at(x, y, z, yaw):
        m.box(-w / 2 + 0.02, w / 2 - 0.02, -d / 2 + 0.02, d / 2 - 0.02, 0.01, h - 0.01, TABLA_CLARA, MADERA, 0.006)
        for a in (-1, 1):
            for b in (-1, 1):
                m.box(*sorted((a * w / 2, a * (w / 2 - 0.07))), *sorted((b * d / 2, b * (d / 2 - 0.07))), 0, h, TABLA, MADERA, 0.010)
            for z0 in (0, h - 0.08):
                m.box(-w / 2 + 0.05, w / 2 - 0.05, *sorted((a * d / 2, a * (d / 2 - 0.045))), z0, z0 + 0.08, TABLA, MADERA, 0.010)
                m.box(*sorted((a * w / 2, a * (w / 2 - 0.045))), -d / 2 + 0.05, d / 2 - 0.05, z0, z0 + 0.08, TABLA, MADERA, 0.010)
        for i in range(1, 4):
            m.box(-w / 2 + 0.05, w / 2 - 0.05, -d / 2 + 0.05, d / 2 - 0.05, h - 0.012, h + 0.002, TABLA_CLARA, MADERA, 0.004)
        if solid:
            m.solid(-w / 2, w / 2, -d / 2, d / 2, 0, h)


def rounded(points, steps=3):
    """Perfil de torno suavizado: curva de Catmull-Rom por los puntos dados."""
    out, last = [], len(points) - 1
    for i in range(last):
        a, b, c, d = points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, last)]
        for s in range(steps):
            t = s / steps
            out.append(tuple(0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t
                                    + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)))
    return out + [points[-1]]


def sack(m, x, y, z=0.0, r=0.24, h=0.55, color=SACO):
    """Saco panzudo, caído hacia abajo y con pliegues que nacen en la atadura."""
    shape = rounded([(r * 0.80, 0), (r * 1.08, h * 0.08), (r * 1.10, h * 0.26), (r * 0.92, h * 0.54), (r * 0.42, h * 0.78),
                     (r * 0.26, h * 0.85), (r * 0.46, h * 0.97), (r * 0.34, h)])
    depth = [0.0 if height < h * 0.45 else 0.11 * min(1.0, (height / h - 0.45) / 0.35) for _, height in shape]
    m.lathe((x, y, z), shape, color, TELA, 36, squash=(1.0, 0.86), lump=0.03, folds=(9, depth))
    m.lathe((x, y, z + h * 0.82), [(r * 0.26, 0), (r * 0.36, 0.012), (r * 0.36, 0.032), (r * 0.26, 0.044)], VIGA, TELA, 20, squash=(1.0, 0.86))


def jar(m, x, y, z=0.0, r=0.13, h=0.32, color=BARRO):
    m.lathe((x, y, z), rounded([(r * 0.6, 0), (r, h * 0.35), (r * 0.95, h * 0.6), (r * 0.5, h * 0.85), (r * 0.62, h)]), color, YESO, 24, lump=0.02,
            cap=tuple(c * 0.35 for c in color))


def firewood(m, x, y, rows=4, wide=1.4, length=0.42, yaw=0.0):
    """Leña apilada contra una pared, con las testas a la vista y dos estacas a los lados."""
    with m.at(x, y, 0, yaw):
        r = 0.085
        n = int(wide / (2 * r))
        for k in range(rows):
            for i in range(n - k % 2):
                u = -wide / 2 + r + 2 * r * i + (r if k % 2 else 0)
                j = m.rng.uniform(-0.03, 0.03)
                m.rod((u, -length / 2 + j, r + k * r * 1.75), (u, length / 2 + j, r + k * r * 1.75), r * m.rng.uniform(0.86, 1.03), VIGA, MADERA, 12, cap=m.tone(TESTA, 0.15), lump=0.03)
        for s in (-1, 1):
            m.box(*sorted((s * wide / 2, s * (wide / 2 + 0.08))), -0.05, 0.05, 0, rows * r * 1.75 + 0.22, TABLA, MADERA)
        m.solid(-wide / 2, wide / 2, -length / 2, length / 2, 0, rows * r * 1.75 + 0.08)


def shelf(side, u0, u1, levels, deep=0.38, base=0.0, top=None):
    """Estantería contra un paño, con sus montantes hasta el suelo."""
    for u in (u0 + 0.04, u1 - 0.04):
        for d in (base + 0.05, base + deep - 0.05):
            side.box(u - 0.04, u + 0.04, 0, top or levels[-1] + 0.35, d - 0.04, d + 0.04, VIGA, MADERA, 0.010)
    for z in levels:
        side.box(u0, u1, z - 0.05, z, base, base + deep, TABLA, MADERA, 0.012)


def hammer(side, u, z, base=0.04, size=1.0):
    side.box(u - 0.018, u + 0.018, z - 0.38 * size, z, base, base + 0.036, TABLA_CLARA, MADERA, 0.008)
    side.box(u - 0.10 * size, u + 0.10 * size, z - 0.03, z + 0.06, base - 0.015, base + 0.055, ACERO, METAL, 0.012)


def tongs(side, u, z, base=0.04):
    for s in (-1, 1):
        side.strut(u + s * 0.02, z, u + s * 0.055, z - 0.42, 0.022, base, base + 0.022, HIERRO, 0.004)
        side.strut(u - s * 0.02, z, u + s * 0.045, z + 0.12, 0.024, base, base + 0.022, HIERRO, 0.004)


def handsaw(side, u, z, base=0.04):
    m = side.m
    pts = [(u - 0.30, z + 0.02), (u + 0.14, z - 0.06), (u + 0.14, z + 0.10), (u - 0.30, z + 0.07)]
    for d, s in ((base + 0.012, 1), (base, -1)):
        m.face([side.p(a, b, d) for a, b in pts], tuple(c * s for c in side.n), ACERO, METAL)
    side.box(u + 0.13, u + 0.27, z - 0.06, z + 0.11, base - 0.01, base + 0.03, ROJO, MADERA, 0.02)


def tool_rail(side, u0, u1, z, base=0.0):
    side.box(u0, u1, z - 0.05, z + 0.05, base, base + 0.05, VIGA, MADERA, 0.012)


def lantern(m, x, y, z):
    """Farol colgado: su techo queda en z."""
    m.rod((x, y, z), (x, y, z + 0.14), 0.010, HIERRO, METAL, 6)
    m.lathe((x, y, z - 0.30), [(0.085, 0), (0.095, 0.03), (0.075, 0.04)], HIERRO, METAL, 8)
    m.lathe((x, y, z - 0.26), [(0.062, 0), (0.070, 0.10), (0.055, 0.19)], VIDRIO, CRISTAL, 8)
    m.lathe((x, y, z - 0.08), [(0.105, 0), (0.030, 0.09), (0.0, 0.10)], HIERRO, METAL, 8)


def heap(m, x, y, z, r, h, color, kind=PIEDRA, count=26, size=0.09):
    """Montón de trozos sueltos sobre un cono, para que no se vea el suelo entre ellos."""
    m.lathe((x, y, z), [(r * 0.95, 0), (r * 0.6, h * 0.5), (0.04, h * 0.92)], tuple(c * 0.7 for c in color), kind, 10, lump=0.12)
    for _ in range(count):
        a, k = m.rng.uniform(0, 2 * math.pi), m.rng.random() ** 0.6
        s = size * m.rng.uniform(0.6, 1.1)
        with m.at(x + math.cos(a) * r * k, y + math.sin(a) * r * k, z + h * (1 - k) + s * 0.2, m.rng.uniform(0, 90)):
            m.box(-s, s, -s * 0.8, s * 0.8, -s * 0.6, s * 0.7, color, kind, s * 0.35, s * 0.2, spread=0.3)


def chimney(m, x, y, w, d, z0, z1, color=SILLAR):
    """Chimenea de sillares con corona y dos caños de barro. El alma es maciza: no hay hueco entre sillares."""
    m.box(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z0, z1, MORTERO, PIEDRA, 0.0)
    with m.at(x, y):
        for side, half in zip(sides(m, w, d), (w / 2, w / 2, d / 2, d / 2)):
            masonry(side, -half - 0.04, half + 0.04, z0, z1, color, 0.24, 0.045)
    m.box(x - w / 2 - 0.12, x + w / 2 + 0.12, y - d / 2 - 0.12, y + d / 2 + 0.12, z1, z1 + 0.14, SILLAR_OSCURO, PIEDRA, 0.035, 0.012)
    for s in (-1, 1):
        m.lathe((x + s * w * 0.22, y, z1 + 0.12), [(0.12, 0), (0.105, 0.24), (0.13, 0.27), (0.13, 0.32), (0.085, 0.32), (0.08, 0.10)], BARRO, YESO, 10)


def paving(m, x0, x1, y0, y1, top=0.07):
    """Suelo de losas irregulares sobre una base oscura."""
    m.box(x0, x1, y0, y1, -0.05, top - 0.025, MORTERO, PIEDRA, 0.0)
    y = y0
    while y < y1 - 0.02:
        h = min(m.rng.uniform(0.42, 0.60), y1 - y)
        h = y1 - y if y1 - y - h < 0.25 else h
        x = x0
        while x < x1 - 0.02:
            w = m.rng.uniform(0.40, 0.78)
            w = x1 - x if x1 - x - w < 0.28 else w
            m.box(x + 0.01, x + w - 0.01, y + 0.01, y + h - 0.01, 0, top + m.rng.uniform(-0.008, 0.006), SILLAR, PIEDRA, 0.02, 0.006, spread=0.2)
            x += w
        y += h


def core(m, L, W, H, color):
    """Cuerpo macizo de una casa en la que no se entra: detrás de la fachada nunca hay hueco."""
    m.box(-L / 2, L / 2, -W / 2, W / 2, 0, H + 0.04, color, YESO, 0.0, spread=0.0)
    m.solid(-L / 2 - 0.06, L / 2 + 0.06, -W / 2 - 0.06, W / 2 + 0.06, 0, H)


def planks(side, u0, u1, z0, z1, d0, d1, color=TABLA, width=0.22):
    """Tablas verticales por los dos lados, sobre un alma que tapa las juntas."""
    n = max(1, round((u1 - u0) / width))
    side.box(u0, u1, z0, z1, d0 + 0.02, d1 - 0.02, VIGA, MADERA, 0.0)
    for i in range(n):
        a, b = u0 + (u1 - u0) * i / n, u0 + (u1 - u0) * (i + 1) / n
        side.box(a + 0.004, b - 0.004, z0, z1, d0, d1, color, MADERA, 0.012, 0.003, 0.2)


# ---- Los ocho edificios ---------------------------------------------------------------------------------------------

def cabana_yeso(m):
    """Cabaña encalada con entramado, chimenea por fuera y leñera detrás. 6 × 4 m."""
    L, W, H = 6.0, 4.0, 3.0
    core(m, L, W, H, CAL)
    front, back, left, right = sides(m, L, W)
    for side, half in ((front, L / 2), (back, L / 2), (left, W / 2), (right, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, 0.5, proud=0.08)
    frame(front, -L / 2, L / 2, 0.5, H, (-0.85, 0.85), ((-2.75, 0.75, -2.35, 1.5), (2.75, 0.75, 2.35, 1.5)))
    frame(back, -L / 2, L / 2, 0.5, H, (-1.0, 1.0), ((-2.75, 0.7, -1.2, 2.7), (2.75, 0.7, 1.2, 2.7)))
    frame(left, -W / 2, W / 2, 0.5, H, (0.0,), ((-1.75, 0.7, -0.2, 2.7), (1.75, 0.7, 0.2, 2.7)))
    frame(right, -W / 2, W / 2, 0.5, H, (-0.75, 0.75))
    door(front, 0.0, base=0.06)
    for u in (-1.72, 1.72):
        window(front, u, 1.25, 0.72, 1.05, box=True)
    window(back, 0.0, 1.3, 0.85, 0.95)
    roof = Roof(L, W, H, 2.2)
    roof.draw(m, TEJA_ROJA)
    roof.solid(m)
    for x, out, side in ((-L / 2, -1, left), (L / 2, 1, right)):
        roof.gable(m, x, H, CAL, YESO, out)
        roof.truss(m, x, out)
    chimney(m, L / 2 + 0.36, 0.0, 0.9, 0.62, 0, 6.0)
    m.solid(L / 2, L / 2 + 0.85, -0.35, 0.35, 0, 6)
    firewood(m, -1.95, W / 2 + 0.38, 5, 1.5)
    barrel(m, 2.35, W / 2 + 0.50)
    ivy(left, 0.5, 1.9, 2.6)
    m.box(-2.6, -1.2, -W / 2 - 0.62, -W / 2 - 0.26, 0.40, 0.47, TABLA, MADERA)  # Banco bajo la ventana
    for x in (-2.45, -1.35):
        m.box(x - 0.05, x + 0.05, -W / 2 - 0.58, -W / 2 - 0.30, 0, 0.41, VIGA, MADERA)
    m.solid(-2.6, -1.2, -W / 2 - 0.62, -W / 2 - 0.26, 0, 0.47)
    lantern(m, 0.78, -W / 2 - 0.28, 2.42)


def casa_piedra(m):
    """Casa baja y maciza de sillares, con chimenea ancha y contrafuertes. 5 × 4 m."""
    L, W, H = 5.0, 4.0, 2.7
    core(m, L, W, H, MORTERO)
    front, back, left, right = sides(m, L, W)
    for side, half in ((front, L / 2), (back, L / 2), (left, W / 2), (right, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, H, row=0.30, proud=0.06)
        for s in (-1, 1):  # Cadenas de esquina
            for k in range(5):
                w = 0.62 if (k + (side in (front, back))) % 2 else 0.40
                side.box(*sorted((s * (half + 0.10), s * (half + 0.10 - w))), k * 0.54 + 0.01, k * 0.54 + 0.53, -0.1, 0.10, SILLAR_OSCURO, PIEDRA, 0.035, 0.008)
    door(front, -0.8, 1.0, 2.0, base=0.10)
    window(front, 1.15, 1.05, 0.85, 0.95, ROJO, box=True, base=0.08)
    window(back, -0.9, 1.15, 0.8, 0.85, ROJO, base=0.08)
    window(right, 0.0, 1.15, 0.75, 0.85, ROJO, base=0.08)
    roof = Roof(L, W, H, 2.0, eave=0.6)
    roof.draw(m, TEJA_PARDA)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, OCRE, YESO, out)
        roof.truss(m, x, out)
    chimney(m, 1.55, 1.15, 1.05, 0.85, 2.6, 5.5, SILLAR_OSCURO)
    firewood(m, 1.25, W / 2 + 0.40, 6, 1.7)
    barrel(m, -2.0, W / 2 + 0.50, r=0.36, h=1.0)
    ivy(left, -1.7, -0.1, 2.3, 0.10)
    with m.at(-L / 2 - 0.42, 1.0, 0, 90):
        crate(m, 0, 0, 0, 0.62, 0.5)
        sack(m, -0.62, 0)
    lantern(m, -0.12, -W / 2 - 0.30, 2.30)


def casa_entramado(m):
    """La mayor: entramado denso, porche sobre la puerta y buhardilla. 7 × 4,5 m."""
    L, W, H = 7.0, 4.5, 3.2
    core(m, L, W, H, OCRE)
    front, back, left, right = sides(m, L, W)
    for side, half in ((front, L / 2), (back, L / 2), (left, W / 2), (right, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, 0.42, SILLAR_OSCURO, proud=0.09)
    frame(front, -L / 2, L / 2, 0.42, H, (-2.45, -0.55, 0.72, 2.28), ((2.42, 0.7, 3.3, 2.95), (-3.3, 2.95, -2.55, 0.7)), ((-2.45, -0.55, 0.95), (-2.45, -0.55, 2.55)))
    frame(back, -L / 2, L / 2, 0.42, H, (-1.9, -0.6, 0.6, 1.9), ((-3.3, 0.7, -2.0, 2.95), (3.3, 0.7, 2.0, 2.95), (-0.5, 0.7, 0.5, 2.95), (0.5, 0.7, -0.5, 2.95)), ((-3.4, 3.4, 1.85),))
    for side in (left, right):
        frame(side, -W / 2, W / 2, 0.42, H, (-0.75, 0.75), ((-2.0, 0.7, -0.9, 2.95), (2.0, 0.7, 0.9, 2.95)), ((-0.75, 0.75, 0.95),))
        window(side, 0.0, 1.2, 0.85, 1.15, None)
    door(front, 1.5, 1.1, 2.15, base=0.06)
    window(front, -1.5, 1.15, 0.95, 1.2, AZUL, box=True)
    for u in (-1.25, 1.25):
        window(back, u, 2.05 - 0.02, 0.55, 0.62, None)
    roof = Roof(L, W, H, 2.5, eave=0.6, verge=0.5, lift=0.14)
    roof.draw(m, TEJA_ROJA)
    roof.solid(m)
    for x, out, side in ((-L / 2, -1, left), (L / 2, 1, right)):
        roof.gable(m, x, H, CAL, YESO, out)
        roof.truss(m, x, out, post=False)
        for s in (-1, 1):
            m.beam((x + out * 0.04, s * 1.55, H + 0.1), (x + out * 0.04, s * 0.30, roof.under(x, 0.30) - 0.06), 0.12, 0.13, VIGA)
        window(side, 0.0, H + 0.42, 0.6, 0.75, None)
    # Buhardilla: caja maciza con su tejadillo, metida en el faldón.
    with m.at(-1.5, -1.30, 0, 90):
        m.box(-0.62, 1.2, -0.62, 0.62, 3.6, 5.00, CAL, YESO, 0.0)
        small = Roof(1.7, 1.24, 4.98, 0.75, eave=0.22, verge=0.22, lift=0.03)
        face = Side(m, (-0.62, 0), (-1, 0))
        with m.at(0.23, 0):
            small.draw(m, TEJA_ROJA, 0.26, 0.24, rafters=False)
            small.gable(m, -0.85, 4.98, CAL, YESO, -1, 0.1)
        frame(face, -0.62, 0.62, 3.50, 5.02, rails=((-0.62, 0.62, 4.06),), deep=0.05)
        window(face, 0.0, 4.25, 0.62, 0.58, None)
    # Porche de la puerta: tejadillo sobre dos pies.
    with m.at(1.5, -W / 2 - 0.62):
        porch = Roof(1.24, 1.9, 2.55, 0.62, eave=0.2, verge=0.14, lift=0.0)
    with m.at(1.5, -W / 2 - 0.55, 0, 90):
        porch.draw(m, TEJA_ROJA, 0.26, 0.24, rafters=False)
        porch.gable(m, -0.60, 2.55, TABLA, MADERA, -1, 0.08, planks=True)
        for y in (-0.85, 0.85):
            m.box(-0.62, -0.46, y - 0.08, y + 0.08, 0, 2.60, VIGA, MADERA, 0.02, 0.004, solid=True)
            m.beam((-0.54, y, 2.50), (0.6, y, 2.50), 0.13, 0.15, VIGA)
        m.beam((-0.54, -0.95, 2.52), (-0.54, 0.95, 2.52), 0.14, 0.17, VIGA)
    lantern(m, 1.5, -W / 2 - 0.62, 2.40)
    barrel(m, -3.05, -W / 2 - 0.52, r=0.34)
    firewood(m, 0.0, W / 2 + 0.40, 5, 2.4)
    crate(m, 2.55, W / 2 + 0.52, 0, 0.7, 0.55, yaw=8)
    crate(m, 2.60, W / 2 + 0.50, 0.55, 0.5, 0.42, yaw=-14)
    ivy(right, 1.0, 2.2, 3.0, 0.09)


def casita_huerto(m):
    """Casita encalada con zócalo alto y huerto vallado delante. 4,5 × 4 m."""
    L, W, H = 4.5, 4.0, 2.8
    core(m, L, W, H, CAL_FRIA)
    front, back, left, right = sides(m, L, W)
    for side, half in ((front, L / 2), (back, L / 2), (left, W / 2), (right, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, 0.85, proud=0.09)
        frame(side, -half, half, 0.85, H, (-0.75, 0.75) if side in (left, right) else ())
    door(front, 0.0, 1.0, 2.05, color=VERDE, base=0.07)
    for u in (-1.45, 1.45):
        window(front, u, 1.35, 0.56, 0.85, AZUL)
    window(back, 0.0, 1.35, 0.95, 0.9, AZUL, box=False)
    window(left, 0.0, 1.35, 0.7, 0.85, None)
    roof = Roof(L, W, H, 2.0)
    roof.draw(m, TEJA_MUSGO)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, TABLA, MADERA, out, planks=True)
        roof.truss(m, x, out)
    chimney(m, 1.2, 0.9, 0.7, 0.62, 3.2, 5.3)
    ivy(right, -1.8, -0.4, 2.5, 0.10)
    # Huerto: valla con paso, dos bancales con coles y calabazas.
    y0, y1 = -W / 2 - 3.0, -W / 2 - 0.05
    for a, b in (((-L / 2, y0), (-0.75, y0)), ((0.75, y0), (L / 2, y0)), ((-L / 2, y0), (-L / 2, y1)), ((L / 2, y0), (L / 2, y1))):
        n = max(2, round(math.dist(a, b) / 0.75))
        for i in range(n + 1):
            x, y = a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n
            m.box(x - 0.055, x + 0.055, y - 0.055, y + 0.055, 0, 0.95 + m.rng.uniform(-0.05, 0.06), TABLA, MADERA, 0.02, 0.008)
        for z in (0.38, 0.74):
            m.beam((*a, z), (*b, z + m.rng.uniform(-0.03, 0.03)), 0.05, 0.10, TABLA)
        m.solid(min(a[0], b[0]) - 0.05, max(a[0], b[0]) + 0.05, min(a[1], b[1]) - 0.05, max(a[1], b[1]) + 0.05, 0, 0.9)
    for s in (-1, 1):
        for k, (ya, yb) in enumerate(((y0 + 0.35, y0 + 1.15), (y0 + 1.45, y0 + 2.25))):
            xa, xb = sorted((s * 0.85, s * (L / 2 - 0.22)))
            m.box(xa, xb, ya, yb, -0.05, 0.14, (0.120, 0.078, 0.050), YESO, 0.05, 0.015)
            for i in range(3):
                for j in range(2):
                    x, y, r = xa + (xb - xa) * (i + 0.5) / 3, ya + (yb - ya) * (j + 0.5) / 2, m.rng.uniform(0.11, 0.15)
                    if (k + (s > 0)) % 2:
                        m.lathe((x, y, 0.13), rounded([(r * 0.6, 0), (r, r * 0.5), (r * 0.9, r * 1.1), (r * 0.35, r * 1.42), (0, r * 1.45)]), (0.200, 0.270, 0.095), HOJA, 20, lump=0.05)
                        for q in range(5):
                            t = q * 1.257 + i
                            m.lathe((x + math.cos(t) * r, y + math.sin(t) * r, 0.13), rounded([(0.03, 0), (r * 0.55, 0.05), (r * 0.40, 0.10), (0, 0.13)], 2), HOJAS, HOJA, 14, lump=0.08)
                    else:
                        m.lathe((x, y, 0.13), shape := rounded([(r * 0.5, 0), (r * 1.02, r * 0.5), (r * 1.02, r * 1.0), (r * 0.5, r * 1.45), (r * 0.14, r * 1.38)]), (0.480, 0.200, 0.045), YESO, 32, folds=(8, [0.045] * len(shape)))
                        m.lathe((x, y, 0.13 + r * 1.25), [(r * 0.15, 0), (r * 0.12, r * 0.35), (r * 0.16, r * 0.65)], HOJAS, HOJA, 12)
    barrel(m, L / 2 - 0.45, W / 2 + 0.50, r=0.34, fill=AGUA)
    firewood(m, -1.35, W / 2 + 0.40, 4, 1.3)
    lantern(m, 0.72, -W / 2 - 0.26, 2.38)


def forja(m):
    """Forja: hogar de piedra con campana y chimenea, banco, estante, carbón y agua. Abierta por delante. 5 × 4 m."""
    L, W, H, T = 5.0, 4.0, 3.0, 0.30
    # Muros con grosor: alma y sillares por las dos caras.
    for x0, x1, y0, y1 in ((-L / 2, L / 2, W / 2 - T, W / 2), (-L / 2, -L / 2 + T, -W / 2, W / 2), (L / 2 - T, L / 2, -W / 2, W / 2)):
        m.box(x0, x1, y0, y1, 0, H + 0.05, MORTERO, PIEDRA, 0.0)
        m.solid(x0, x1, y0, y1, 0, H)
    front, back, left, right = sides(m, L, W)
    for side, half in ((back, L / 2), (left, W / 2), (right, W / 2)):
        masonry(side, -half - 0.05, half + 0.05, 0, H, row=0.30, proud=0.05)
    inside_back = Side(m, (0, W / 2 - T), (0, -1))
    inside_left, inside_right = Side(m, (-L / 2 + T, 0), (1, 0)), Side(m, (L / 2 - T, 0), (-1, 0))
    masonry(inside_back, -L / 2 + T, L / 2 - T, 0, H, row=0.30, proud=0.03)
    # Desde detrás del pie delantero hasta el fondo (en la pared derecha, u va al revés).
    masonry(inside_left, -W / 2 + 0.21, W / 2 - T, 0, H, row=0.30, proud=0.03)
    masonry(inside_right, -W / 2 + T, W / 2 - 0.21, 0, H, row=0.30, proud=0.03)
    for x in (-L / 2 + 0.15, L / 2 - 0.15):  # Pies del frente, por delante de los muros
        m.box(x - 0.18, x + 0.18, -W / 2 - 0.13, -W / 2 + 0.20, 0, H - 0.03, VIGA, MADERA, 0.03, 0.006)
        s = 1 if x < 0 else -1
        m.beam((x + s * 0.12, -W / 2, 2.25), (x + s * 0.80, -W / 2, H - 0.02), 0.15, 0.17, VIGA)
    m.beam((-L / 2 - 0.1, -W / 2, H - 0.20), (L / 2 + 0.1, -W / 2, H - 0.20), 0.26, 0.28, VIGA, bevel=0.03)
    window(back, 1.2, 1.35, 0.8, 0.9, None, base=0.06)
    window(right, 0.0, 1.35, 0.8, 0.9, None, base=0.06)
    paving(m, -L / 2 + T, L / 2 - T, -W / 2 - 0.05, W / 2 - T)
    roof = Roof(L, W, H, 1.9, eave=0.6)
    roof.draw(m, TEJA_PARDA)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, TABLA, MADERA, out, planks=True)
        roof.truss(m, x, out)
    roof.truss(m, 0.9)
    # Hogar: las brasas de la estación (AForgeStation) quedan a 1,06-1,18 m, sobre la mesa y dentro de la boca.
    x0, x1, y0, y1 = -2.20, -1.00, -0.55, 0.95
    m.box(x0 + 0.06, x1 - 0.06, y0 + 0.06, y1, 0, 1.02, MORTERO, PIEDRA, 0.0)
    m.solid(x0, x1, y0, y1, 0, 1.05)
    with m.at((x0 + x1) / 2, (y0 + y1) / 2):
        hf, hb, hl, hr = sides(m, x1 - x0, y1 - y0)
        for side, half in ((hf, 0.6), (hb, 0.6), (hl, 0.75), (hr, 0.75)):
            masonry(side, -half, half, 0, 0.94, SILLAR_OSCURO, 0.235, 0.0, ((-0.30, 0.30, 0.06, 0.56),) if side is hf else ())
        hf.box(-0.28, 0.28, 0.10, 0.52, -0.05, 0.015, CARBON, PIEDRA, 0.0)  # Cenicero
        hf.box(-0.40, 0.40, 0.48, 0.62, -0.05, 0.06, SILLAR, PIEDRA, 0.02)
    for a, b, c, d in ((x0 - 0.05, x0 + 0.13, y0 - 0.05, y1), (x1 - 0.13, x1 + 0.05, y0 - 0.05, y1), (x0, x1, y0 - 0.05, y0 + 0.10), (x0, x1, 0.56, y1)):
        m.box(a, b, c, d, 0.94, 1.17, SILLAR, PIEDRA, 0.03, 0.006)
    m.box(x0 + 0.1, x1 - 0.1, y0 + 0.08, 0.60, 0.98, 1.05, CARBON, PIEDRA, 0.0)
    for _ in range(60):  # Carbón encima de las brasas (1,18 m), sobre todo por los bordes
        a, k = m.rng.uniform(0, 2 * math.pi), m.rng.uniform(0.55, 1.0) if _ % 5 else m.rng.uniform(0, 0.5)
        r = m.rng.uniform(0.035, 0.07)
        x, y = -1.60 + max(-1, min(1, 1.3 * math.cos(a))) * 0.40 * k, 0.03 + max(-1, min(1, 1.3 * math.sin(a))) * 0.46 * k
        m.lathe((x, y, 1.155), [(r * 0.8, 0), (r, r * 0.6), (r * 0.6, r * 1.3)], CARBON, PIEDRA, 6, lump=0.25)
    for x in (x0 + 0.10, x1 - 0.10):  # Pies de la campana
        for y in (y0 + 0.08, 0.72):
            m.box(x - 0.10, x + 0.10, y - 0.10, y + 0.10, 1.10, 1.85, SILLAR, PIEDRA, 0.03, 0.006)
    m.box(x0 - 0.10, x1 + 0.10, y0 - 0.10, y1 + 0.02, 1.82, 2.02, SILLAR_OSCURO, PIEDRA, 0.03, 0.006)
    m.box(x0 + 0.02, x1 - 0.02, 0.70, y1, 1.0, 1.9, MORTERO, PIEDRA, 0.0)  # Fondo de la boca
    top = (-1.95, -1.25, 0.00, 0.72, 2.92)  # Campana: tronco de pirámide hasta la chimenea
    low = (x0 - 0.02, x1 + 0.02, y0 - 0.02, y1 - 0.02, 2.02)
    ring = lambda c: [(c[0], c[2], c[4]), (c[1], c[2], c[4]), (c[1], c[3], c[4]), (c[0], c[3], c[4])]  # noqa: E731
    a, b = ring(low), ring(top)
    for i, out in enumerate(((0, -1, 0.4), (1, 0, 0.4), (0, 1, 0.4), (-1, 0, 0.4))):
        j = (i + 1) % 4
        m.face([a[i], a[j], b[j], b[i]], out, SILLAR, PIEDRA, (0, 0, 1))
    chimney(m, -1.60, 0.36, 0.78, 0.78, 2.88, 6.0)
    m.solid(x0, x1, y0, y1, 1.85, 3.0)
    m.solid(-2.0, -1.2, -0.05, 0.76, 3.0, 6.1)
    # Fuelle junto al hogar.
    with m.at(-1.60, 1.33):
        m.box(-0.42, 0.42, -0.24, 0.24, 0.72, 0.78, TABLA, MADERA)
        m.box(-0.36, 0.34, -0.20, 0.20, 0.78, 0.98, (0.200, 0.095, 0.055), TELA, 0.05, 0.02)
        m.box(-0.42, 0.42, -0.24, 0.24, 0.98, 1.04, TABLA, MADERA)
        for x in (-0.34, 0.34):
            m.box(x - 0.05, x + 0.05, -0.20, 0.20, 0, 0.73, VIGA, MADERA)
    # Banco con herramientas en la pared del fondo y estante de lingotes en la derecha.
    m.box(-0.55, 1.95, W / 2 - T - 0.68, W / 2 - T - 0.05, 0.80, 0.90, TABLA, MADERA, 0.02, 0.005)
    for x in (-0.42, 1.82):
        for y in (W / 2 - T - 0.60, W / 2 - T - 0.13):
            m.box(x - 0.06, x + 0.06, y - 0.06, y + 0.06, 0, 0.81, VIGA, MADERA)
    m.box(-0.45, 1.85, W / 2 - T - 0.62, W / 2 - T - 0.10, 0.26, 0.32, TABLA, MADERA)
    m.solid(-0.55, 1.95, W / 2 - T - 0.68, W / 2 - T, 0, 0.9)
    crate(m, 0.0, W / 2 - T - 0.36, 0.32, 0.5, 0.36, solid=False)
    sack(m, 0.7, W / 2 - T - 0.36, 0.32, 0.2, 0.44, (0.200, 0.160, 0.115))
    crate(m, 1.4, W / 2 - T - 0.36, 0.32, 0.55, 0.34, solid=False)
    for i in range(3):
        m.box(0.95 + i * 0.16, 1.07 + i * 0.16, W / 2 - T - 0.5, W / 2 - T - 0.22, 0.90, 0.97, BRONCE, METAL, 0.015)
    m.beam((-0.1, W / 2 - T - 0.35, 0.93), (0.55, W / 2 - T - 0.42, 0.93), 0.07, 0.02, ACERO, METAL, bevel=0.008)
    tool_rail(inside_back, -0.45, 0.75, 1.95, 0.05)
    for i, u in enumerate((-0.30, 0.0, 0.30, 0.58)):
        (hammer if i % 2 == 0 else tongs)(inside_back, u, 1.86 if i % 2 == 0 else 1.90, 0.10)
    shelf(inside_right, -1.0, 0.72, (0.45, 1.05), 0.40, 0.03, top=1.25)
    m.solid(L / 2 - T - 0.43, L / 2 - T, -0.72, 1.0, 0, 1.25)
    for z, metal in ((0.45, ACERO), (1.05, BRONCE)):
        for i in range(5):
            inside_right.box(-0.88 + i * 0.30, -0.66 + i * 0.30, z, z + 0.08, 0.10, 0.36, metal, METAL, 0.015)
            if i % 2 == 0:
                inside_right.box(-0.80 + i * 0.30, -0.58 + i * 0.30, z + 0.08, z + 0.16, 0.12, 0.34, metal, METAL, 0.015)
    heap(m, -0.62, 0.55, 0.06, 0.34, 0.30, CARBON, count=30)
    barrel(m, 2.0, -W / 2 - 0.62, r=0.38, h=0.95, fill=AGUA)
    with m.at(L / 2 + 0.16, 1.25, 0.62, 0):  # Rueda de carro apoyada en el lateral
        m.lathe((0, 0, 0), [(0.60, 0), (0.62, 0.02), (0.62, 0.08), (0.60, 0.10), (0.50, 0.10), (0.50, 0.0), (0.60, 0)], TABLA, MADERA, 18, (1, 0, 0))
        m.rod((-0.03, 0, 0), (0.15, 0, 0), 0.10, VIGA)
        for i in range(8):
            t = i * math.pi / 4
            m.beam((0.05, math.cos(t) * 0.08, math.sin(t) * 0.08), (0.05, math.cos(t) * 0.53, math.sin(t) * 0.53), 0.05, 0.05, TABLA, up=(1, 0, 0))
    firewood(m, -0.9, W / 2 + 0.40, 5, 2.0)
    crate(m, -L / 2 - 0.45, 0.9, 0, 0.6, 0.5)
    crate(m, -L / 2 - 0.45, 0.2, 0, 0.55, 0.42, yaw=12)
    sign(m, roof, 1.55, icon_anvil)
    lantern(m, 0.9, -0.2, 2.75)


def yunque(m):
    """Yunque de 0,8 m sobre un tocón, en el sitio de la estación."""
    m.lathe((0, 0, 0), [(0.34, 0), (0.31, 0.10), (0.29, 0.50)], VIGA, MADERA, 20, lump=0.04, cap=TESTA)
    m.lathe((0, 0, 0.36), [(0.29, 0), (0.312, 0.005), (0.312, 0.05), (0.29, 0.055)], HIERRO, METAL, 12)
    m.box(-0.22, 0.22, -0.15, 0.15, 0.49, 0.56, HIERRO, METAL, 0.02)
    m.box(-0.12, 0.12, -0.09, 0.09, 0.55, 0.67, HIERRO, METAL, 0.02)
    m.box(-0.27, 0.24, -0.115, 0.115, 0.65, 0.80, ACERO, METAL, 0.018)
    m.lathe((0.23, 0, 0.735), [(0.072, 0), (0.055, 0.12), (0.02, 0.26), (0.0, 0.28)], ACERO, METAL, 10, (1, 0, 0.05))
    m.box(-0.40, -0.26, -0.08, 0.08, 0.72, 0.80, ACERO, METAL, 0.015)
    m.solid(-0.42, 0.45, -0.25, 0.25, 0, 0.8)


def carpinteria(m):
    """Taller abierto: banco con sierra y virutas, pared de herramientas, tablones y troncos. 4 × 3 m."""
    L, W, H = 4.0, 3.0, 2.6
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            m.box(x - 0.13, x + 0.13, y - 0.13, y + 0.13, 0.12, H - 0.02, VIGA, MADERA, 0.025, 0.006)
            m.box(x - 0.20, x + 0.20, y - 0.20, y + 0.20, -0.05, 0.16, SILLAR, PIEDRA, 0.035, 0.012)
            m.solid(x - 0.13, x + 0.13, y - 0.13, y + 0.13, 0, H)
            s, t = (1 if x < 0 else -1), (1 if y < 0 else -1)
            m.beam((x + s * 0.08, y, 1.95), (x + s * 0.62, y, H - 0.02), 0.11, 0.13, VIGA)
            m.beam((x, y + t * 0.08, 1.95), (x, y + t * 0.58, H - 0.02), 0.11, 0.13, VIGA)
    for y in (-W / 2, W / 2):
        m.beam((-L / 2 - 0.25, y, H - 0.17), (L / 2 + 0.25, y, H - 0.17), 0.20, 0.20, VIGA, bevel=0.025)
    roof = Roof(L, W, H, 1.35, eave=0.55, verge=0.45)
    roof.draw(m, TEJA_MUSGO)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, TABLA, MADERA, out, 0.08, planks=True)
        roof.truss(m, x, out)
    # Pared del fondo, por fuera de los pies: el carpintero trabaja delante de ella.
    back = Side(m, (0, W / 2 + 0.13), (0, 1))
    planks(back, -L / 2 - 0.13, L / 2 + 0.13, 0.10, H + 0.02, 0.0, 0.08)
    back.box(-L / 2 - 0.13, L / 2 + 0.13, 0, 0.14, -0.02, 0.12, VIGA, MADERA)
    for z in (0.75, 1.95):
        back.box(-L / 2 - 0.13, L / 2 + 0.13, z - 0.06, z + 0.06, 0.07, 0.13, VIGA, MADERA)
    m.solid(-L / 2 - 0.13, L / 2 + 0.13, W / 2 + 0.11, W / 2 + 0.22, 0, H)
    wall = Side(m, (0, W / 2 + 0.13), (0, -1))
    tool_rail(wall, -1.75, 1.75, 1.92)
    for i, u in enumerate((-1.45, -0.80, 0.85, 1.45)):
        if i % 3 == 0:
            handsaw(wall, u, 1.72)
        else:
            hammer(wall, u, 1.86, size=0.9)
    # Lateral izquierdo: tablones de pie contra una barandilla.
    left = Side(m, (-L / 2, 0), (-1, 0))
    left.box(-1.37, 1.37, 1.00, 1.12, -0.05, 0.05, VIGA, MADERA)
    m.solid(-L / 2 - 0.07, -L / 2 + 0.07, -1.37, 1.37, 0, 1.1)
    for i in range(9):
        y = -1.15 + i * 0.28
        m.beam((-L / 2 - 0.46, y, 0.02), (-L / 2 - 0.08, y + m.rng.uniform(-0.05, 0.05), 1.75 + m.rng.uniform(-0.25, 0.2)), 0.21, 0.045, TABLA_CLARA if i % 3 else TABLA, up=(1, 0, 0), spread=0.2)
    # Banco: mismas medidas que antes, para la estación y la animación.
    m.box(-1.3, 1.3, -0.05, 0.65, 0.83, 0.95, TABLA_CLARA, MADERA, 0.02, 0.005)
    for x in (-1.12, 1.12):
        for y in (0.07, 0.53):
            m.box(x - 0.07, x + 0.07, y - 0.07, y + 0.07, 0, 0.84, VIGA, MADERA)
        m.beam((x, 0.07, 0.30), (x, 0.53, 0.30), 0.07, 0.09, VIGA)
    m.box(-1.12, 1.12, 0.10, 0.50, 0.32, 0.37, TABLA, MADERA)
    m.solid(-1.3, 1.3, -0.05, 0.65, 0, 0.95)
    crate(m, -0.7, 0.30, 0.37, 0.46, 0.30, solid=False)
    for i in range(3):
        m.beam((0.15, 0.18 + i * 0.12, 0.42 + 0.05 * (i % 2)), (1.0, 0.18 + i * 0.12, 0.42 + 0.05 * (i % 2)), 0.10, 0.05, TABLA_CLARA)
    with m.at(-1.0, 0.42, 0, 20):  # Garlopa
        m.box(-0.16, 0.16, -0.04, 0.04, 0.95, 1.02, TABLA, MADERA)
        m.box(-0.03, 0.03, -0.02, 0.02, 1.02, 1.09, ACERO, METAL, 0.006)
    m.beam((0.72, 0.30, 0.975), (1.24, 0.40, 0.975), 0.16, 0.045, TABLA, up=(0, 0, 1))
    m.box(1.30, 1.40, 0.10, 0.42, 0.68, 0.93, TABLA, MADERA)  # Tornillo de banco
    m.rod((1.26, 0.26, 0.78), (1.52, 0.26, 0.78), 0.022, HIERRO, METAL)
    for _ in range(26):  # Virutas
        x, y, r = m.rng.uniform(-1.3, 1.3), m.rng.uniform(-0.65, 0.95), m.rng.uniform(0.02, 0.045)
        m.lathe((x, y, 0.0), [(r, 0), (r * 1.1, 0.02), (r, 0.045)], TABLA_CLARA, MADERA, 7)
    # Fuera: tablones apilados (sobre rastreles) y troncos con cuñas.
    for x in (-3.35, -2.75):
        m.box(x - 0.05, x + 0.05, -1.25, 0.05, 0, 0.08, VIGA, MADERA)
    with m.at(-3.05, -0.6):
        for k in range(4):
            for i in range(3):
                m.box(-0.45 + i * 0.30, -0.17 + i * 0.30, -0.95 + m.rng.uniform(-0.06, 0.06), 0.95 + m.rng.uniform(-0.06, 0.06), 0.08 + k * 0.075, 0.148 + k * 0.075, TABLA_CLARA, MADERA, 0.012, 0.004, spread=0.2)
        m.solid(-0.47, 0.47, -1.0, 1.0, 0, 0.40)
    for x, z in ((2.72, 0.17), (3.08, 0.17), (2.90, 0.47)):
        m.rod((x, -0.85, z), (x, 1.15, z), 0.175, VIGA, MADERA, 20, cap=TESTA, taper=0.93, lump=0.03)
    for x in (2.50, 3.30):
        for y in (-0.5, 0.8):
            m.box(x - 0.06, x + 0.06, y - 0.05, y + 0.05, 0, 0.16, TABLA, MADERA, 0.02)
    m.solid(2.52, 3.28, -0.85, 1.15, 0, 0.62)
    sign(m, roof, -1.35, icon_saw)
    lantern(m, 0.0, -0.35, 2.55)
    # Dos tablones a medio serrar sobre calzos, uno a mano de cada lado del banco. Los cortes van donde craft_anims.py pone la
    # sierra (a 16 cm a la derecha de quien trabaja), y su hondura es la de los dientes (SAW_CUT = 1,007 m).
    for y0 in (0.01, 0.41):
        for x in (-0.42, 0.42):
            m.box(x - 0.03, x + 0.03, y0 + 0.01, y0 + 0.17, 0.945, 0.98, VIGA, MADERA, 0.004)
        color = m.tone(TESTA, 0.05)
        for a, b in ((-0.60, -0.164), (-0.156, 0.156), (0.164, 0.60)):
            m.box(a, b, y0, y0 + 0.18, 0.98, 1.027, color, MADERA, 0.004, spread=0.0)
        for x in (-0.16, 0.16):
            m.box(x - 0.006, x + 0.006, y0 + 0.002, y0 + 0.178, 0.982, 1.004, VIGA, MADERA, 0.0)
        for x in (-0.16, 0.16):  # Serrín a los lados del corte
            for _ in range(14):
                u, v, r = x + m.rng.uniform(-0.05, 0.05), y0 + m.rng.uniform(-0.05, 0.23), m.rng.uniform(0.004, 0.009)
                on = y0 < v < y0 + 0.18
                if not on or abs(u - x) > 0.012:
                    m.box(u - r, u + r, v - r, v + r, 1.026 if on else 0.949, 1.030 if on else 0.954, TESTA, MADERA, 0.0)


def comerciante(m):
    """Puesto: mostrador macizo con género, estantería detrás y toldo a rayas. 4 × 2,5 m."""
    L, W, H = 4.0, 2.5, 2.5
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            m.box(x - 0.11, x + 0.11, y - 0.11, y + 0.11, 0.12, H - 0.02, VIGA, MADERA, 0.025, 0.006)
            m.box(x - 0.18, x + 0.18, y - 0.18, y + 0.18, -0.05, 0.16, SILLAR, PIEDRA, 0.035, 0.012)
            m.solid(x - 0.11, x + 0.11, y - 0.11, y + 0.11, 0, H)
    for y in (-W / 2, W / 2):
        m.beam((-L / 2 - 0.22, y, H - 0.16), (L / 2 + 0.22, y, H - 0.16), 0.18, 0.19, VIGA, bevel=0.025)
    roof = Roof(L, W, H, 1.25, eave=0.45, verge=0.42)
    roof.draw(m, TEJA_ROJA)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, CAL, YESO, out, 0.10)
        roof.truss(m, x, out)
    # Toldo sobre el mostrador, con faldón ondulado; no estorba: queda por encima de 2,1 m.
    stripes, y0, y1 = 12, -W / 2 - 0.12, -W / 2 - 1.02
    xs = [-L / 2 - 0.1 + (L + 0.2) * i / stripes for i in range(stripes + 1)]
    colors = lambda c: ROJO if c % 2 == 0 else CREMA  # noqa: E731
    m.cloth([[(x, y0 + (y1 - y0) * t, 2.52 - 0.28 * t - 0.05 * math.sin(math.pi * t)) for x in xs] for t in (0, 0.33, 0.67, 1.0)], colors)
    for i in range(stripes):
        a, b, z = xs[i], xs[i + 1], 2.24
        for out in (-1, 1):
            m.face([(a, y1 + out * -0.0, z), (b, y1, z), (b, y1, z - 0.13), ((a + b) / 2, y1, z - 0.21), (a, y1, z - 0.13)], (0, out, 0), colors(i), TELA)
    for x in (-L / 2 - 0.05, L / 2 + 0.05):
        m.beam((x, -W / 2, 1.98), (x, y1 + 0.03, 2.21), 0.05, 0.06, VIGA)
    m.beam((-L / 2 - 0.12, y1 + 0.02, 2.225), (L / 2 + 0.12, y1 + 0.02, 2.225), 0.045, 0.045, VIGA)
    # Mostrador: cuerpo de tablas y tablero grueso.
    front = Side(m, (0, -1.10), (0, -1))
    planks(front, -1.85, 1.85, 0.06, 0.92, -0.50, 0.0)
    front.box(-1.90, 1.90, 0, 0.12, -0.52, 0.04, VIGA, MADERA)
    for u in (-1.85, -0.62, 0.62, 1.85):
        front.box(u - 0.07, u + 0.07, 0.05, 0.94, -0.52, 0.045, VIGA, MADERA)
    m.box(-1.98, 1.98, -1.20, -0.52, 0.92, 1.02, TABLA_CLARA, MADERA, 0.025, 0.005)
    m.solid(-1.95, 1.95, -1.18, -0.54, 0, 1.02)
    # Género: el centro queda libre para que se vea al comerciante.
    crate(m, -1.55, -0.86, 1.02, 0.52, 0.18, 0.46, solid=False)
    for i in range(9):
        m.lathe((-1.70 + (i % 3) * 0.15, -1.0 + (i // 3) * 0.14, 1.19), rounded([(0.03, 0), (0.07, 0.05), (0.06, 0.10), (0.018, 0.118), (0.0, 0.108)]), ROJO if i % 2 else (0.420, 0.300, 0.060), HOJA, 18, lump=0.02)
    jar(m, -1.08, -0.80, 1.02, 0.12, 0.30)
    jar(m, -0.86, -0.92, 1.02, 0.09, 0.22, AZUL)
    sack(m, 1.62, -0.84, 1.02, 0.19, 0.40)
    jar(m, 1.22, -0.78, 1.02, 0.11, 0.26, OCRE)
    for i in range(3):
        m.rod((0.80 + i * 0.03, -1.02 + i * 0.14, 1.07), (1.10, -1.00 + i * 0.12, 1.07), 0.05, (ROJO, AZUL, VERDE)[i], TELA, 20)
    # Trasera: pared de tablas con estantes llenos.
    back = Side(m, (0, W / 2 + 0.11), (0, 1))
    planks(back, -L / 2 - 0.11, L / 2 + 0.11, 0.10, H + 0.02, 0.0, 0.08)
    back.box(-L / 2 - 0.11, L / 2 + 0.11, 0, 0.14, -0.02, 0.12, VIGA, MADERA)
    for z in (0.8, 1.9):
        back.box(-L / 2 - 0.11, L / 2 + 0.11, z - 0.06, z + 0.06, 0.07, 0.13, VIGA, MADERA)
    m.solid(-L / 2 - 0.11, L / 2 + 0.11, W / 2 + 0.09, W / 2 + 0.20, 0, H)
    wall = Side(m, (0, W / 2 + 0.11), (0, -1))
    shelf(wall, -1.80, 1.80, (0.50, 1.12, 1.70), 0.42, top=2.1)
    m.solid(-1.8, 1.8, W / 2 - 0.31, W / 2 + 0.11, 0, 2.0)
    for i in range(7):
        x, y = -1.52 + i * 0.505, W / 2 - 0.10
        jar(m, x, y, 1.70, 0.11, 0.24 + 0.05 * (i % 3), (BARRO, AZUL, OCRE, VERDE)[i % 4])
        if i % 2:
            crate(m, x, y, 1.12, 0.36, 0.26, 0.32, solid=False)
        else:
            m.rod((x - 0.18, y, 1.20), (x + 0.18, y, 1.20), 0.075, (ROJO, CREMA, AZUL, VERDE)[i // 2], TELA, 20)
            m.rod((x - 0.17, y + 0.02, 1.33), (x + 0.17, y + 0.02, 1.33), 0.065, (CREMA, VERDE, ROJO, OCRE)[i // 2], TELA, 20)
        if i % 3 == 0:
            crate(m, x, y, 0.50, 0.42, 0.34, 0.34, solid=False)
        else:
            sack(m, x, y, 0.50, 0.17, 0.42)
    for x, s in ((-L / 2, -1), (L / 2, 1)):  # Costados cerrados a media altura
        side = Side(m, (x, 0.35), (s, 0))
        planks(side, -0.90, 0.85, 0.06, 1.0, -0.04, 0.04)
        side.box(-0.92, 0.87, 0.98, 1.08, -0.07, 0.07, VIGA, MADERA)
        m.solid(x - 0.05, x + 0.05, -0.55, W / 2, 0, 1.08)
    barrel(m, L / 2 + 0.62, 0.0, r=0.34)
    barrel(m, L / 2 + 0.62, 0.80, r=0.34)
    crate(m, -L / 2 - 0.55, 0.65, 0, 0.7, 0.55, yaw=6)
    crate(m, -L / 2 - 0.55, 0.65, 0.55, 0.5, 0.40, yaw=-12)
    sack(m, -L / 2 - 0.52, -0.05, 0, 0.27, 0.6)
    firewood(m, 0.9, W / 2 + 0.52, 3, 1.4)
    barrel(m, -1.1, W / 2 + 0.62, r=0.32)
    lantern(m, 0.0, -0.25, 2.45)


def almacen(m):
    """Almacén de tablas con zócalo de piedra, lleno por dentro y abierto por delante. 2,8 × 2,2 m."""
    L, W, H = 2.8, 2.2, 2.45
    front, back, left, right = sides(m, L, W)
    paving(m, -L / 2, L / 2, -W / 2, W / 2)
    for side, half in ((back, L / 2), (left, W / 2), (right, W / 2)):
        planks(side, -half, half, 0.30, H + 0.05, -0.14, 0.0)
        side.box(-half - 0.02, half + 0.02, 0, 0.32, -0.17, 0.02, MORTERO, PIEDRA, 0.0)
        masonry(side, -half - 0.05, half + 0.05, 0, 0.34, proud=0.07)
        for z in (0.42, 1.45, H - 0.06):
            side.box(-half - 0.03, half + 0.03, z - 0.07, z + 0.07, -0.02, 0.055, VIGA, MADERA)
        side.solid(-half, half, 0, H, -0.16, 0.05)
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            m.box(x - 0.11, x + 0.11, y - 0.11, y + 0.11, 0, H - 0.02, VIGA, MADERA, 0.025, 0.006)
        s = 1 if x < 0 else -1
        m.beam((x + s * 0.06, -W / 2, 2.02), (x + s * 0.42, -W / 2, H - 0.02), 0.11, 0.12, VIGA)
    m.beam((-L / 2 - 0.2, -W / 2, H - 0.17), (L / 2 + 0.2, -W / 2, H - 0.17), 0.20, 0.20, VIGA, bevel=0.025)
    roof = Roof(L, W, H, 1.25, eave=0.5, verge=0.4)
    roof.draw(m, TEJA_PARDA)
    roof.solid(m)
    for x, out in ((-L / 2, -1), (L / 2, 1)):
        roof.gable(m, x, H, TABLA, MADERA, out, 0.12, planks=True)
        roof.truss(m, x, out)
    inside = Side(m, (0, W / 2 - 0.14), (0, -1))
    shelf(inside, -1.18, 1.18, (0.62, 1.24, 1.80), 0.50, top=2.1)
    m.solid(-1.2, 1.2, W / 2 - 0.66, W / 2 - 0.14, 0, 2.05)
    y = W / 2 - 0.40
    for i in range(4):
        x = -0.86 + i * 0.575
        crate(m, x, y, 0.62, 0.46, 0.38, 0.40, solid=False) if i % 2 else sack(m, x, y, 0.62, 0.21, 0.48)
        crate(m, x, y, 1.24, 0.42, 0.34, 0.38, solid=False) if i % 2 == 0 else jar(m, x, y, 1.24, 0.16, 0.40, (BARRO, OCRE)[i // 2])
        crate(m, x, y, 1.80, 0.44, 0.26, 0.38, solid=False) if i != 2 else sack(m, x, y, 1.80, 0.18, 0.36)
        sack(m, x, y, 0.07, 0.23, 0.48) if i != 1 else crate(m, x, y, 0.07, 0.48, 0.44, 0.42, solid=False)
    shelf(Side(m, (-L / 2 + 0.14, 0), (1, 0)), -0.30, 0.85, (1.35,), 0.30, top=1.45)
    for i in range(3):
        jar(m, -L / 2 + 0.29, 0.10 - i * 0.30, 1.35, 0.10, 0.24, (AZUL, BARRO, VERDE)[i])
    sack(m, -L / 2 + 0.36, 0.05, 0.07, 0.22, 0.50)
    barrel(m, -L / 2 + 0.42, -0.55, 0.07, 0.27, 0.80)
    barrel(m, -1.05, -W / 2 - 0.55, r=0.30, h=0.85)
    crate(m, -L / 2 - 0.45, 0.35, 0, 0.6, 0.5, yaw=5)
    crate(m, -L / 2 - 0.45, 0.35, 0.5, 0.42, 0.34, yaw=-16)
    firewood(m, 0.55, W / 2 + 0.36, 4, 1.2)
    barrel(m, -0.75, W / 2 + 0.48, r=0.30, h=0.85)
    crate(m, L / 2 + 0.42, 0.45, 0, 0.55, 0.45)
    sign(m, roof, -0.75, icon_crate)
    lantern(m, 0.0, -W / 2 - 0.16, 2.30)


TYPES = {
    "cabana_yeso": cabana_yeso, "casa_piedra": casa_piedra, "casa_entramado": casa_entramado, "casita_huerto": casita_huerto,
    "forja": forja, "yunque": yunque, "carpinteria": carpinteria, "comerciante": comerciante, "almacen": almacen,
}
# Suelos que se pisan (x0, x1, y0, y1): llevan «Piedra» en el nombre para que suenen a piedra (forge::surfaceFromName).
FLOORS = {"forja": (-2.2, 2.2, -2.05, 1.7), "almacen": (-1.4, 1.4, -1.1, 1.1)}
# Farol encendido (x, y, z del edificio): luz corta y sin sombras donde el sol no entra.
LAMPS = {"comerciante": (0.0, -0.25, 2.05), "almacen": (0.0, -0.45, 1.95)}
LAMP_POWER, LAMP_REACH = 3.0, 2.6   # candelas y metros
# Etiqueta, tipo, x, y (m) y giro (0 = frente hacia -Y).
VILLAGE = [
    ("Casa_1", "cabana_yeso", -18, 18, 0), ("Casa_2", "casa_entramado", 18, 18, 0), ("Casa_3", "casa_piedra", -18, -18, 180),
    ("Casa_4", "casita_huerto", 18, -18, 180), ("Forja", "forja", -10, 7, 0), ("Forja_Yunque", "yunque", -9, 3.2, 0),
    ("Carpinteria", "carpinteria", 10, 7, 0), ("Comerciante", "comerciante", 0, -10, 180), ("Almacen", "almacen", 5, -5, 180),
]
# Lo que coloca este módulo, y lo que colocaba con las piezas del pack: «Zona_Casa_1_07», «Zona_Forja_Horno»...
OURS = re.compile(r"(Casa_[1-4]|Forja|Carpinteria|Comerciante|Almacen)(_\d\d|_Yunque|_Horno|_Edificio|_Choque|_Suelo|_Farol)*$")


# ---- Unreal ---------------------------------------------------------------------------------------------------------

assets = unreal.EditorAssetLibrary

# El color viene del vértice; aquí se le dan pinceladas, veta, algo de suciedad junto al suelo, relieve fino y brillo.
PAINT = PINCEL + """
float3 base = V.rgb * V.rgb;
int tipo = (int)round(A * 7.0);
float2 giro = float2(dot(UV, float2(0.82, 0.57)), dot(UV, float2(-0.57, 0.82)));
float ancho = 0.5, t = 0.5, fuerza = 0.42;
[branch] if (Pinceladas > 0.5)
{
    ancho = k.mancha(giro * float2(1.1, 2.6));
    float fino = k.mancha(giro * float2(3.6, 8.5) + 9.0);
    t = ancho * 0.6 + fino * 0.4;
    if (tipo == 1)        // Madera: la pincelada sigue la veta, con algún nudo
    {
        float onda = k.n(UV * float2(0.9, 3.0)) * 0.5;
        t = k.mancha(float2(UV.x * 0.9, (UV.y + onda * 0.05) * 15.0)) * 0.65 + k.mancha(float2(UV.x * 2.6, UV.y * 34.0) + 5.0) * 0.35;
        fuerza = 0.62;
    }
    else if (tipo == 2) { t = k.mancha(giro * float2(0.55, 1.5)) * 0.65 + fino * 0.35; fuerza = 0.30; }  // Cal
    else if (tipo == 3) fuerza = 0.50;   // Teja
    else if (tipo == 4) fuerza = 0.55;   // Metal
    else if (tipo == 5) { t = k.mancha(UV * float2(5.0, 9.0)); fuerza = 0.28; }  // Tela
    else if (tipo == 6) { t = k.mancha(giro * float2(2.2, 3.4)); fuerza = 0.55; }  // Cristal
}
float s = (t - 0.5) * 2.0 * fuerza;
// La sombra de la pincelada enfría un poco y la luz calienta: es lo que hace el resto de la zona.
float3 color = base * (1.0 + s) * lerp(float3(0.93, 0.98, 1.08), float3(1.06, 1.01, 0.92), saturate(0.5 + s));
color *= 1.0 + 0.12 * N.z;
color *= lerp(0.70, 1.0, smoothstep(0.0, 0.85, P.z / 100.0 + (ancho - 0.5) * 0.35));
color = saturate(color);

// Relieve: veta en la madera, martillado en el metal, trazo ancho en piedra, cal y teja. Telas, cristal y hojas, lisas.
Normal = float3(0.0, 0.0, 1.0);
[branch] if (Relieve > 0.01 && Lejos < %.0f && tipo < 5)
{
    bool recto = tipo == 1 || tipo == 4;
    float2 escala = tipo == 1 ? float2(2.6, 34.0) : tipo == 2 ? float2(1.1, 2.6) : tipo == 4 ? float2(13.0, 13.0) : float2(3.6, 8.5);
    float hondo = tipo == 1 ? 0.0045 : tipo == 2 ? 0.020 : tipo == 4 ? 0.006 : 0.014;
    float2 q0 = recto ? UV : giro, cuesta;
    %s
    if (!recto) cuesta = cuesta.x * float2(0.82, 0.57) + cuesta.y * float2(-0.57, 0.82);
    Normal = normalize(float3(-cuesta * Relieve * smoothstep(%.0f, 900.0, Lejos), 1.0));
}
float liso = tipo == 4 ? 0.55 : tipo == 6 ? 0.45 : 0.92;
float vario = tipo == 0 ? 0.76 + 0.18 * t : tipo == 1 ? 0.70 + 0.22 * t : tipo == 2 ? 0.90 : tipo == 3 ? 0.72 + 0.20 * t : tipo == 4 ? 0.36 + 0.34 * t : tipo == 6 ? 0.22 : 0.95;
Rugoso = lerp(liso, vario, Rugosidad);
Brillo = tipo == 4 ? 0.5 : lerp(0.2, tipo == 6 ? 0.5 : tipo == 1 || tipo == 3 ? 0.3 : 0.2, Rugosidad);
// Cristal con luz cálida. En lo demás, un relleno mínimo y un rebote cálido en las caras de espaldas al sol: así una
// fachada en sombra conserva su color. Con la luz rebotada de verdad, el relleno a mano baja.
float rebote = smoothstep(-0.2, 0.9, dot(normalize(N).xy, float2(%.3f, %.3f)));
Luz = tipo == 6 ? color * 0.42 * Decorado : color * float3(1.14, 1.0, 0.82) * (0.055 + 0.075 * rebote) * F * Relleno;
// Hojas y telas dejan pasar algo de sol por detrás.
Paso = color * (tipo == 7 ? 0.55 : 0.40);
Deja = (tipo == 5 || tipo == 7) ? PasoDeLuz : 0.0;
return color;
""" % (gp.FAR, gp.slopes("k.mancha({q} * escala + 5.0) * hondo", "0.01"), gp.FAR,
       math.cos(math.radians(SUN_YAW)), math.sin(math.radians(SUN_YAW)))


def village_material(name="M_Pueblo_Pictorico", wind=None):
    """Un solo material para todo el pueblo: así cada edificio se dibuja de una vez. wind: código que mueve los vértices
    (cm), para la variante de las telas."""
    # Con nodo de atributos: el modelo de sombreado por píxel no tiene salida propia en Python (MP_ShadingModel está oculta).
    b = Builder(FOLDER, name, keep=True, used_with_nanite=True, use_material_attributes=True,
                shading_model=unreal.MaterialShadingModel.MSM_FROM_MATERIAL_EXPRESSION)
    made = b.node(unreal.MaterialExpressionMakeMaterialAttributes)
    vertex, where, uv = b.node(unreal.MaterialExpressionVertexColor), b.position(), b.node(unreal.MaterialExpressionTextureCoordinate)
    outputs = {**gp.SURFACE, "Luz": FLOAT3, "Paso": FLOAT3, "Deja": FLOAT1}
    paint = b.custom(FLOAT3, PAINT, outputs, V=vertex, A=(vertex, "A"), UV=uv, N=b.node(unreal.MaterialExpressionVertexNormalWS), P=where,
                     Lejos=b.node(unreal.MaterialExpressionPixelDepth), F=b.scalar("RellenoSombra", SHADE_FILL), Relleno=gp.node(b.node, "RellenoSombra"),
                     **{key: gp.node(b.node, key) for key in ("Pinceladas", "Relieve", "Rugosidad", "PasoDeLuz", "Decorado")})
    b.wire(made, ("BaseColor",), paint)
    for output, pin in (("Normal", "Normal"), ("Rugoso", "Roughness"), ("Brillo", "Specular"), ("Luz", "EmissiveColor"), ("Paso", "SubsurfaceColor")):
        b.wire(made, (pin,), paint, output)
    # Lo que deja pasar la luz se sombrea como hoja; el resto, normal.
    choose = b.node(unreal.MaterialExpressionIf, const_b=0.5)
    b.link(paint, choose, "A", "Deja")
    leaf = b.node(unreal.MaterialExpressionShadingModel, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    solid = b.node(unreal.MaterialExpressionShadingModel, shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    b.wire(choose, ("A > B", "AGreaterThanB"), leaf)
    b.wire(choose, ("A == B", "A = B", "AEqualsB"), solid)
    b.wire(choose, ("A < B", "ALessThanB"), solid)
    b.wire(made, ("ShadingModel",), choose)
    if wind:
        b.wire(made, ("WorldPositionOffset",), b.custom(FLOAT3, wind, V=vertex, A=(vertex, "A"), UV=uv, P=where, T=b.node(unreal.MaterialExpressionTime)))
    b.out(made, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
    return b.done()


def bake(mesh, name, material, solid=False, nanite=True):
    """Convierte la geometría en una malla de Unreal. Si ya existe, la actualiza. solid: malla tosca de choque. nanite: falso en lo que
    mueve el viento, que así sale más barato."""
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    for key, value in (("vertices", [unreal.Vector(x * M, y * M, z * M) for x, y, z in mesh.points]),
                       ("normals", [unreal.Vector(*n) for n in mesh.normals]), ("uv0", [unreal.Vector2D(*uv) for uv in mesh.uvs]),
                       ("vertex_colors", [unreal.LinearColor(*c) for c in mesh.colors]), ("triangles", [unreal.IntVector(*t) for t in mesh.triangles])):
        buffers.set_editor_property(key, value)
    dyn = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dyn, buffers, 0)
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        static = unreal.load_asset(path)
        options = unreal.GeometryScriptCopyMeshToAssetOptions()
        options.set_editor_property("enable_recompute_normals", False)
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn, static, options, unreal.GeometryScriptMeshWriteLOD())
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        for key, value in (("enable_recompute_normals", False), ("enable_collision", solid), ("enable_nanite", nanite and not solid),
                           ("collision_mode", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if solid else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)):
            options.set_editor_property(key, value)
        static, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn, path, options)
    if not static:
        raise RuntimeError(f"No se pudo crear {path}")
    static.set_material(0, material)
    assets.save_loaded_asset(static)
    return static


def remove_old(actors, prefix):
    """Quita los edificios que haya, sean de este módulo o de las piezas del pack. No toca estaciones, vecinos ni rótulos."""
    gone = []
    for actor in actors.get_all_level_actors():
        name = actor.get_actor_label()
        if isinstance(actor, (unreal.StaticMeshActor, unreal.PointLight)) and name.startswith(prefix) and OURS.match(name[len(prefix):]):
            gone.append(name)
            actors.destroy_actor(actor)
    return gone


def build_village(actors, prefix, only=None):
    """Crea las mallas y coloca los edificios. only: tipos a rehacer (todos si no se dice)."""
    material = village_material()

    def place(static, label, x, y, yaw, visible):
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, 0), unreal.Rotator(0, 0, yaw))
        actor.set_actor_label(prefix + label)
        component = actor.static_mesh_component
        component.set_static_mesh(static)
        if visible:
            component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            actor.set_actor_enable_collision(False)
        else:
            component.set_visibility(False)
            component.set_editor_property("cast_shadow", False)

    for i, (label, kind, x, y, yaw) in enumerate(VILLAGE):
        if only and kind not in only:
            continue
        mesh = Mesh(100 + i)
        TYPES[kind](mesh)
        name = "SM_Pueblo_" + kind.title().replace("_", "")
        place(bake(mesh, name, material), label + "_Edificio", x, y, yaw, True)
        place(bake(mesh.collision(), name + "_Choque_Madera", material, True), label + "_Choque", x, y, yaw, False)
        if kind in FLOORS:
            floor = Mesh()
            floor.solid(*FLOORS[kind], -0.1, 0.07)
            place(bake(floor.collision(), name + "_Suelo_Piedra", material, True), label + "_Suelo", x, y, yaw, False)
        if kind in LAMPS:
            lx, ly, lz = LAMPS[kind]
            a = math.radians(yaw)
            lamp = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector((x + lx * math.cos(a) - ly * math.sin(a)) * M, (y + lx * math.sin(a) + ly * math.cos(a)) * M, lz * M))
            lamp.set_actor_label(f"{prefix}{label}_Farol")
            light = lamp.point_light_component
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            for key, value in (("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", LAMP_POWER), ("attenuation_radius", LAMP_REACH * M),
                               ("light_color", unreal.Color(r=255, g=196, b=124, a=255)), ("cast_shadows", False), ("source_radius", 8.0), ("specular_scale", 0.2)):
                light.set_editor_property(key, value)
        unreal.log(f"[Pueblo] {label}: {len(mesh.triangles)} triángulos, {len(mesh.solids)} cajas de choque")
