"""Geometría propia de los edificios del pueblo: vigas biseladas, sillares, tejas, sacos, barriles... Python puro.

Medidas en metros, en el espacio local del edificio: X a lo largo, frente hacia -Y, Z arriba. Todo se dibuja con un solo
material (zone_buildings.py): el color va en los vértices (raíz cuadrada del valor lineal, para no perder tono en lo
oscuro) y el alfa dice cómo se pinta (PIEDRA, MADERA...). Las UV van en metros, con U a lo largo de la veta.

Cada edificio es una malla visible y otra tosca, solo de choque, hecha con las cajas de solid().
"""
import math
import random
from contextlib import contextmanager

PIEDRA, MADERA, YESO, TEJA, METAL, TELA, CRISTAL, HOJA = (i / 7 for i in range(8))


def loose(kind, amount):
    """El mismo tipo de pintura, con cuánto lo mueve el viento (0 a 1) en el hueco que deja el alfa hasta el siguiente."""
    return kind + 0.45 * min(1.0, max(0.0, amount)) / 7


def add(a, b, k=1.0):
    return (a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k)


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    n = math.sqrt(dot(a, a))
    return (a[0] / n, a[1] / n, a[2] / n) if n > 1e-9 else (0.0, 0.0, 1.0)


class Mesh:
    """Lista de caras planas con color. at() coloca lo que se dibuje dentro en otro sitio y girado."""

    def __init__(self, seed=1):
        self.rng = random.Random(seed)
        self.points, self.normals, self.uvs, self.colors, self.triangles = [], [], [], [], []
        self.solids = []     # (caja orientada) para el choque
        self._place = [(0.0, 0.0, 0.0, 0.0)]

    @contextmanager
    def at(self, x=0.0, y=0.0, z=0.0, yaw=0.0):
        ox, oy, oz, turn = self._place[-1]
        a = math.radians(turn)
        self._place.append((ox + x * math.cos(a) - y * math.sin(a), oy + x * math.sin(a) + y * math.cos(a), oz + z, turn + yaw))
        yield self
        self._place.pop()

    def _point(self, p):
        x, y, z, turn = self._place[-1]
        a = math.radians(turn)
        return (x + p[0] * math.cos(a) - p[1] * math.sin(a), y + p[0] * math.sin(a) + p[1] * math.cos(a), z + p[2])

    def _direction(self, d):
        a = math.radians(self._place[-1][3])
        return (d[0] * math.cos(a) - d[1] * math.sin(a), d[0] * math.sin(a) + d[1] * math.cos(a), d[2])

    def tone(self, color, spread=0.12):
        """El mismo color, algo más claro u oscuro: cada pieza sale distinta."""
        k = 1.0 + self.rng.uniform(-spread, spread)
        return tuple(min(1.0, c * k) for c in color)

    def face(self, pts, out, color, kind, grain=None, smooth=None, shift=None, uvs=None):
        """Polígono convexo. out: hacia dónde mira; smooth: normales por vértice; grain: dirección de la veta.
        kind: uno para toda la cara o una lista, uno por vértice (telas sueltas, ver loose())."""
        n = (0.0, 0.0, 0.0)
        for i in range(1, len(pts) - 1):
            n = add(n, cross(sub(pts[i], pts[0]), sub(pts[i + 1], pts[0])))
        if dot(n, n) < 1e-16:
            return
        n = unit(n)
        if dot(n, out) < 0:
            pts, n = pts[::-1], (-n[0], -n[1], -n[2])
            smooth = smooth[::-1] if smooth else None
            uvs = uvs[::-1] if uvs else None
            kind = kind[::-1] if isinstance(kind, list) else kind
        u = grain or (pts[1][0] - pts[0][0], pts[1][1] - pts[0][1], pts[1][2] - pts[0][2])
        u = add(u, n, -dot(u, n))
        if dot(u, u) < 1e-8:  # La veta sale de cara: es una testa
            u = cross(n, (0.0, 0.0, 1.0)) if abs(n[2]) < 0.9 else (1.0, 0.0, 0.0)
        u = unit(u)
        v = cross(n, u)
        su, sv = shift or (0.0, 0.0)
        first = len(self.points)
        paint = tuple(math.sqrt(max(0.0, c)) for c in color)
        for i, p in enumerate(pts):
            self.points.append(self._point(p))
            self.normals.append(self._direction(smooth[i] if smooth else n))
            self.uvs.append((uvs[i][0] + su, uvs[i][1] + sv) if uvs else (dot(p, u) + su, dot(p, v) + sv))
            self.colors.append(paint + (kind[i] if isinstance(kind, list) else kind,))
        for i in range(1, len(pts) - 1):  # Unreal es zurdo: el orden va al revés
            self.triangles.append((first, first + i + 1, first + i))

    # ---- Piezas ----
    def block(self, center, half, axes, color, kind, bevel=0.015, wobble=0.0, spread=0.12):
        """Caja orientada con los cantos biselados. wobble: cuánto se mueven sus esquinas (m)."""
        color, rng = self.tone(color, spread), self.rng
        shift = (rng.uniform(0, 40), rng.uniform(0, 40))
        bevel = min(bevel, *(h * 0.45 for h in half))
        grain = axes[max(range(3), key=lambda i: half[i])]
        corners = {}
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    p = center
                    for s, h, a in zip((sx, sy, sz), half, axes):
                        p = add(p, a, s * h)
                    corners[sx, sy, sz] = add(p, (rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)), wobble)

        def inset(key, axis):  # Punto de la cara «axis» junto a esa esquina
            p = corners[key]
            for i in range(3):
                if i != axis:
                    p = add(p, axes[i], -key[i] * bevel)
            return p

        for axis in range(3):
            i, j = [k for k in range(3) if k != axis]
            for s in (-1, 1):
                keys = []
                for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    key = [0, 0, 0]
                    key[axis], key[i], key[j] = s, a, b
                    keys.append(tuple(key))
                out = tuple(c * s for c in axes[axis])
                self.face([inset(k, axis) for k in keys], out, color, kind, grain, shift=shift)
        if bevel < 0.004:
            return
        edge = tuple(min(1.0, c * 1.18) for c in color)  # El canto, algo más claro: se lee la forma sin contorno
        for axis in range(3):  # Aristas paralelas a «axis»
            i, j = [k for k in range(3) if k != axis]
            for a in (-1, 1):
                for b in (-1, 1):
                    low, high = [0, 0, 0], [0, 0, 0]
                    low[axis], low[i], low[j] = -1, a, b
                    high[axis], high[i], high[j] = 1, a, b
                    low, high = tuple(low), tuple(high)
                    out = add(tuple(c * a for c in axes[i]), axes[j], b)
                    self.face([inset(low, i), inset(high, i), inset(high, j), inset(low, j)], out, edge, kind, grain, shift=shift)
        for key in corners:
            out = (0.0, 0.0, 0.0)
            for s, a in zip(key, axes):
                out = add(out, a, s)
            self.face([inset(key, 0), inset(key, 1), inset(key, 2)], out, edge, kind, grain, shift=shift)

    def box(self, x0, x1, y0, y1, z0, z1, color, kind, bevel=0.015, wobble=0.0, solid=False, spread=0.12):
        self.block(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), ((x1 - x0) / 2, (y1 - y0) / 2, (z1 - z0) / 2),
                   ((1, 0, 0), (0, 1, 0), (0, 0, 1)), color, kind, bevel, wobble, spread)
        if solid:
            self.solid(x0, x1, y0, y1, z0, z1)

    def beam(self, p, q, wide, deep, color, kind=MADERA, up=(0, 0, 1), bevel=0.018, wobble=0.004, spread=0.12):
        """Viga de p a q. deep se mide hacia up; wide, de lado."""
        d = unit(sub(q, p))
        if abs(dot(d, up)) > 0.98:
            up = (0, 1, 0)
        side = unit(cross(up, d))
        top = cross(d, side)
        length = math.sqrt(dot(sub(q, p), sub(q, p)))
        self.block(add(p, sub(q, p), 0.5), (length / 2, wide / 2, deep / 2), (d, side, top), color, kind, bevel, wobble, spread)

    def lathe(self, base, profile, color, kind, sides=20, axis=(0, 0, 1), squash=(1.0, 1.0), lump=0.0, cap=None, folds=None):
        """Pieza de torno: profile = [(radio, altura)...] de abajo arriba. squash aplasta; lump la hace irregular
        (con 12 lados o más, de forma suave; con menos, a trozos, como el carbón). folds = (cuántos, [hondura por anillo])."""
        color, rng = self.tone(color), self.rng
        axis = unit(axis)
        a = unit(cross(axis, (0, 0, 1) if abs(axis[2]) < 0.9 else (1, 0, 0)))
        b = cross(axis, a)
        if sides >= 12:
            p2, p3 = rng.uniform(0, 6.28), rng.uniform(0, 6.28)
            bumps = [[1 + lump * 0.6 * (math.cos(2 * t + p2 + 0.12 * k) + math.cos(3 * t + p3 - 0.15 * k))
                      + (folds[1][k] * math.cos(folds[0] * t + p2) if folds else 0.0)
                      for t in (2 * math.pi * i / sides for i in range(sides))] for k in range(len(profile))]
        else:
            bumps = [[1 + rng.uniform(-lump, lump) for _ in range(sides)] for _ in profile]
        rings = []
        for k, (r, h) in enumerate(profile):
            ring = []
            for i in range(sides):
                t = 2 * math.pi * i / sides
                radius = r * bumps[k][i]
                ring.append(add(add(add(base, axis, h), a, math.cos(t) * radius * squash[0]), b, math.sin(t) * radius * squash[1]))
            rings.append(ring)
        shift = (rng.uniform(0, 40), rng.uniform(0, 40))

        def normal(k, i):
            k0, k1 = max(0, k - 1), min(len(profile) - 1, k + 1)
            if (lump or folds) and sides >= 12 and profile[k][0] > 0.004:  # Con bultos o pliegues, la normal sale de la forma real
                around, up = sub(rings[k][(i + 1) % sides], rings[k][i - 1]), sub(rings[k1][i], rings[k0][i])
                n = cross(around, up)
                if dot(n, n) > 1e-16:
                    return unit(n)
            dr, dh = profile[k1][0] - profile[k0][0], profile[k1][1] - profile[k0][1]
            t = 2 * math.pi * i / sides
            return unit(add(add(tuple(-dr * c for c in axis), a, math.cos(t) * dh), b, math.sin(t) * dh))

        # La pintura da la vuelta a la pieza sin saltos: con UV propias en cada cara, se veían facetas.
        girth = 2 * math.pi * max(r for r, _ in profile) / sides
        along = [0.0]
        for (r0, h0), (r1, h1) in zip(profile, profile[1:]):
            along.append(along[-1] + math.hypot(r1 - r0, h1 - h0))
        for k in range(len(profile) - 1):
            for i in range(sides):
                j = (i + 1) % sides
                quad = [(k, i), (k, j), (k + 1, j), (k + 1, i)]
                smooth = [normal(*q) for q in quad]
                out = add(add(add(smooth[0], smooth[1]), smooth[2]), smooth[3])
                if dot(out, out) < 1e-6:
                    continue
                self.face([rings[q[0]][q[1]] for q in quad], out, color, kind, axis, smooth, shift,
                          [(along[k], i * girth), (along[k], (i + 1) * girth), (along[k + 1], (i + 1) * girth), (along[k + 1], i * girth)])
        for k, s in ((0, -1), (-1, 1)):
            if profile[k][0] > 0.004:
                self.face(rings[k], tuple(c * s for c in axis), cap or color, kind, a, shift=shift)

    def rod(self, p, q, radius, color, kind=MADERA, sides=14, cap=None, taper=1.0, lump=0.0):
        d = sub(q, p)
        length = math.sqrt(dot(d, d))
        c = min(radius * 0.25, length * 0.2)
        self.lathe(p, [(radius - c, 0), (radius, c), (radius * taper, length - c), (radius * taper - c, length)], color, kind, sides, d, lump=lump, cap=cap)

    def cloth(self, grid, color_of, thick=0.02, sway=None):
        """Tela: malla de puntos [fila][columna], vista por los dos lados. color_of(columna). sway(fila, columna): cuánto
        la mueve el viento en ese punto, de 0 a 1; solo se nota en las mallas con M_Pueblo_Viento."""
        if sway:  # Suelta: normales compartidas, para que no se abran rendijas entre los paños ni al moverse
            rows, cols = len(grid), len(grid[0])

            def normal(i, j):
                a, b = grid[i][min(j + 1, cols - 1)], grid[i][max(j - 1, 0)]
                d, e = grid[min(i + 1, rows - 1)][j], grid[max(i - 1, 0)][j]
                return unit(cross(sub(a, b), sub(d, e)))

            facing = [[normal(i, j) for j in range(cols)] for i in range(rows)]
            for r in range(rows - 1):
                for c in range(cols - 1):
                    spots = [(r, c), (r, c + 1), (r + 1, c + 1), (r + 1, c)]
                    kind = [loose(TELA, sway(i, j)) for i, j in spots]
                    for s in (1, -1):
                        out = [tuple(v * s for v in facing[i][j]) for i, j in spots]
                        self.face([add(grid[i][j], n, thick / 2) for (i, j), n in zip(spots, out)], out[0], color_of(c), kind, smooth=out)
            return
        for r in range(len(grid) - 1):
            for c in range(len(grid[0]) - 1):
                spots = [(r, c), (r, c + 1), (r + 1, c + 1), (r + 1, c)]
                quad = [grid[i][j] for i, j in spots]
                n = unit(cross(sub(quad[1], quad[0]), sub(quad[3], quad[0])))
                if n[2] < 0:
                    n = (-n[0], -n[1], -n[2])
                self.face(quad, n, color_of(c), TELA)
                self.face([add(p, n, -thick) for p in quad], (-n[0], -n[1], -n[2]), color_of(c), TELA)

    # ---- Choque ----
    def solid(self, x0, x1, y0, y1, z0, z1):
        self.solids.append([self._point((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)])

    def solid_hull(self, corners):
        """Ocho esquinas en el orden de solid(): sirve para los faldones."""
        self.solids.append([self._point(p) for p in corners])

    def collision(self):
        """Malla tosca con las cajas de choque."""
        coarse = Mesh()
        for c in self.solids:
            middle = tuple(sum(p[i] for p in c) / 8 for i in range(3))
            for ids in ((0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)):
                pts = [c[i] for i in ids]
                center = tuple(sum(p[i] for p in pts) / 4 for i in range(3))
                coarse.face(pts, sub(center, middle), (0.5, 0.5, 0.5), PIEDRA)
        return coarse


class Side:
    """Un paño de pared: u a lo largo, z arriba y d hacia fuera. Todo lo que cuelga de una fachada se dibuja aquí."""

    def __init__(self, mesh, origin, out):
        self.m, self.o, self.n = mesh, (origin[0], origin[1], 0.0), (out[0], out[1], 0.0)
        self.u = (-out[1], out[0], 0.0)  # En Unreal (zurdo), visto desde fuera, u crece hacia la izquierda

    def p(self, u, z, d=0.0):
        q = add(add(self.o, self.u, u), self.n, d)
        return (q[0], q[1], z)

    def box(self, u0, u1, z0, z1, d0, d1, color, kind, bevel=0.015, wobble=0.0, spread=0.12):
        self.m.block(self.p((u0 + u1) / 2, (z0 + z1) / 2, (d0 + d1) / 2), ((u1 - u0) / 2, (d1 - d0) / 2, (z1 - z0) / 2),
                     (self.u, self.n, (0, 0, 1)), color, kind, bevel, wobble, spread)

    def strut(self, u0, z0, u1, z1, wide, d0, d1, color, bevel=0.018):
        """Madera inclinada en el plano de la pared."""
        middle = (d0 + d1) / 2
        self.m.beam(self.p(u0, z0, middle), self.p(u1, z1, middle), wide, d1 - d0, color, up=self.n, bevel=bevel)

    def solid(self, u0, u1, z0, z1, d0, d1):
        a, b = self.p(u0, z0, d0), self.p(u1, z1, d1)
        self.m.solid(min(a[0], b[0]), max(a[0], b[0]), min(a[1], b[1]), max(a[1], b[1]), z0, z1)
