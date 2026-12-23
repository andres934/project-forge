"""Plano del pueblo: dónde va cada cosa, por dónde pasan las calles y la comprobación de que nada estorba.

Python puro (no necesita Unreal). Metros. Unreal es zurdo: visto desde arriba con +Y hacia arriba (como se
entra por el arco), +X queda a la izquierda. Todas las posiciones son PROVISIONALES y se cambian aquí.

    python Tools/Editor/village_plan.py [plano.svg]     comprueba y, si se le da un archivo, dibuja el plano
"""
import math
import sys

NAME = "FRAGUAVIEJA"      # El nombre del arco. Letras disponibles en village_props.LETTERS

# Lo que ya estaba y no se mueve: (nombre, x, y, medio ancho, medio fondo).
BUILDINGS = [("Cabana", -18, 18, 3.0, 2.0), ("Casa grande", 18, 18, 3.5, 2.25), ("Casa de piedra", -18, -18, 2.5, 2.0), ("Casa del huerto", 18, -18, 2.25, 2.0),
             ("Huerto", 18, -14.5, 2.25, 1.5), ("Forja", -10, 7, 2.5, 2.0), ("Carpinteria", 10, 7, 2.0, 1.75), ("Comerciante", 0, -10, 2.1, 1.35),
             ("Almacen", 5, -5, 1.4, 1.1), ("Yunque", -9, 3.2, 0.45, 0.25)]
# Puntos que deben quedar libres 1,5 m: puertas, mostradores, bancos, vecinos y el punto seguro.
KEEP_CLEAR = [("puerta de la cabana", -18, 15.2), ("puerta de la casa grande", 19.5, 14.0), ("puerta de piedra", -17.2, -15.2), ("puerta del huerto", 18, -12.4),
              ("mostrador del comerciante", 0, -8.2), ("mostrador del almacen", 4.1, -3.4), ("yunque", -9, 2.4), ("horno", -11.6, 5.9), ("banco", 10, 6.4),
              ("herrero", -7.3, 3.4), ("vecina del almacen", 3.2, -3.4), ("carpintero", 10, 8.0), ("vigia", 14, 2.4), ("punto seguro", 0, -25)]
CLEARANCE = 1.5

PLAZA = ((0.2, 0.3), (7.0, 6.0))      # Centro y radios del empedrado
# Calles nuevas: puntos y medio ancho. Las tres de losas que ya había (Camino_Sur, _Campo y _Pradera) no se tocan.
STREETS = [
    ("Sur a plaza", [(0, -13.5), (-3.9, -12.0), (-4.6, -8.6), (-2.4, -4.6)], 1.15),
    ("A la casa del huerto", [(0, -14.2), (6.0, -12.6), (12.5, -11.0), (18, -11.6)], 1.0),
    ("A la casa de piedra", [(-4.6, -9.2), (-10.5, -11.2), (-17.2, -14.6)], 1.0),
    ("Del este", [(5.5, -0.6), (12.5, 0)], 1.2),
    ("Del oeste", [(-5.8, -1.2), (-13.0, -3.0), (-20.0, -3.9), (-27.0, -4.3), (-36.0, -5.2), (-44.0, -6.0)], 1.2),
    ("A la taberna", [(0, 5.4), (0.1, 9.8), (0, 13.9)], 1.2),
    ("A la cabana", [(0.0, 10.9), (-7.0, 11.4), (-13.0, 12.6), (-18, 14.6)], 1.05),
    ("A la pradera", [(0.1, 10.9), (5.0, 11.6), (8.6, 13.2)], 1.05),
    ("A la casa grande", [(8.4, 12.2), (13.5, 12.3), (19.5, 13.4)], 1.0),
    ("A la capilla", [(-12.6, -2.9), (-14.6, 0.4), (-15.4, 3.6)], 0.95),
]
OLD_PATHS = [("Camino_Sur", [(0, -12), (0, -30)], 1.5), ("Camino_Campo", [(12, 0), (33, 0)], 1.5), ("Camino_Pradera", [(8, 12), (35, 78)], 1.5)]
PUDDLES = [(-9.6, -2.5, 0.62, 0.36, 20), (6.9, -12.2, 0.75, 0.42, 14), (-12.0, 12.6, 0.55, 0.34, -10), (2.6, 10.4, 0.42, 0.28, 30)]

# Límites: murete de piedra al sur, valla de madera en lo demás. Los huecos son las salidas.
WALLS = [[(-3.5, -21.6), (-9.0, -23.6), (-22.0, -23.6), (-27.0, -19.0)], [(3.5, -21.6), (9.0, -23.6), (22.0, -23.6), (27.0, -19.0)]]
FENCES = [[(-27.0, -19.0), (-27.0, -6.9)], [(-27.0, -1.8), (-27.0, 21.0), (-22.0, 26.0), (11.0, 26.0)], [(16.4, 26.0), (22.0, 26.0), (27.0, 21.0), (27.0, 2.6)],
          [(27.0, -2.6), (27.0, -19.0)]]
GATES = [("Sur", 0, -21.6, 5.2), ("Oeste", -27.0, -4.3, 4.6), ("Pradera", 13.7, 26.0, 4.8), ("Este", 27.0, 0, 4.6)]

# Zonas a las que apuntan los postes (las de create_test_zone.py).
PLACES = {"GRIETA": (112, 10), "SAQUEADORES": (40, 88), "CANTERA": (-102, -8), "PINAR": (-86, 72), "ROBLEDAL": (-8, -108), "ENTRENAMIENTO": (45, 0),
          "DUELISTAS": (76, 62), "LOBOS": (78, 108), "LANZADORES": (5, 112), "HIERRO": (82, -80), "COBRE": (-85, -68), "PUNTO SEGURO": (0, -25), "PLAZA": (0, 0)}

# Etiqueta, forma (función de village_props), x, y, giro (0 = frente hacia -Y), medio ancho y medio fondo que ocupa, y datos.
LIFE = [
    ("Pozo", "pozo", -2.7, 1.3, 20, 1.2, 1.1, {}),
    ("Arbol", "arbol", 3.7, 3.5, 0, 1.45, 1.45, {}),
    ("Tablon", "tablon", 7.3, 3.2, -90, 1.1, 0.35, {}),
    ("Arco", "arco", 0, -21.6, 0, 3.4, 0.45, {"name": NAME}),
    ("Torre_Guardia", "torre_guardia", 17.4, 5.2, 0, 1.5, 2.05, {}),
    ("Taberna", "taberna", 0, 18.5, 0, 4.9, 3.4, {}),
    ("Torre_Campana", "torre_campana", -20.4, 3.6, 90, 2.5, 4.9, {}),
    # Cabaña: gallinas y ropa
    ("Gallinero", "gallinero", -23.6, 12.6, 0, 2.05, 2.05, {}),
    ("Tendedero_Cabana", "tendedero", -11.9, 19.4, 80, 2.2, 0.5, {}),
    ("Macetas_Cabana", "macetas", -15.6, 15.45, 0, 0.55, 0.25, {}),
    # Casa grande: familia con carro, mesa y más ropa
    ("Carro_Lena", "carro", 22.6, 6.9, 100, 2.5, 0.85, {"cargo": "lena"}),
    ("Tendedero_Casa", "tendedero", 24.4, 17.6, 95, 2.2, 0.5, {"long": 4.2, "seed": 1}),
    ("Mesa_Casa", "mesa", 23.0, 12.3, 12, 1.0, 0.9, {"rich": False}),
    ("Macetas_Casa", "macetas", 16.9, 14.9, 0, 0.55, 0.25, {}),
    # Casa de piedra: cantero y leñador
    ("Cantero", "cantero", -23.0, -17.6, 60, 1.4, 0.9, {}),
    ("Tajo", "tajo", -13.0, -18.6, 0, 1.2, 1.3, {}),
    ("Banco_Piedra", "banco", -20.3, -15.2, 180, 0.8, 0.2, {}),
    # Casa del huerto: colmenas, bancal, carretilla y paja
    ("Colmenas", "colmenas", 23.6, -18.4, 90, 1.5, 0.6, {}),
    ("Huerta", "huerta", 12.6, -16.4, 0, 1.6, 1.2, {}),
    ("Carretilla", "carretilla", 21.8, -12.6, 200, 1.1, 0.8, {}),
    ("Pajar", "pajar", 23.0, -7.4, 0, 1.9, 1.5, {}),
    # Calles y plaza
    ("Bebedero", "bebedero", -17.4, -7.2, 0, 1.3, 1.05, {}),
    ("Carro_Mercancia", "carro", 8.9, -8.2, -20, 2.5, 0.85, {"cargo": "sacos"}),
    ("Carro_Heno", "carro", -8.8, -15.6, 165, 2.5, 0.85, {"cargo": "heno"}),
    ("Mesa_Taberna_1", "mesa", -3.4, 13.3, 4, 1.0, 0.9, {}),
    ("Mesa_Taberna_2", "mesa", 3.7, 13.62, -3, 1.0, 0.9, {}),
    # Farolas
    ("Farol_1", "farol", 2.1, -17.6, -90, 0.2, 0.2, {}), ("Farol_2", "farol", -7.0, -8.3, 90, 0.2, 0.2, {}), ("Farol_3", "farol", 8.2, 1.4, 0, 0.2, 0.2, {}),
    ("Farol_4", "farol", -11.0, -0.7, 0, 0.2, 0.2, {}), ("Farol_5", "farol", -5.4, 9.6, 180, 0.2, 0.2, {}), ("Farol_6", "farol", 12.7, 10.6, 180, 0.2, 0.2, {}),
    ("Farol_7", "farol", -20.6, -5.8, 180, 0.2, 0.2, {}), ("Farol_8", "farol", 12.7, -9.4, 0, 0.2, 0.2, {}), ("Farol_9", "farol", 20.8, -1.9, 180, 0.2, 0.2, {}),
    ("Farol_10", "farol", -11.4, -9.9, 0, 0.2, 0.2, {}),
    # Postes de las puertas
    ("Puerta_O1", "poste_puerta", -27.0, -6.75, 180, 0.25, 0.25, {}), ("Puerta_O2", "poste_puerta", -27.0, -1.95, 0, 0.25, 0.25, {}),
    ("Puerta_P1", "poste_puerta", 11.15, 26.0, 90, 0.25, 0.25, {}), ("Puerta_P2", "poste_puerta", 16.25, 26.0, -90, 0.25, 0.25, {}),
    ("Puerta_E1", "poste_puerta", 27.0, 2.45, 0, 0.25, 0.25, {}), ("Puerta_E2", "poste_puerta", 27.0, -2.45, 180, 0.25, 0.25, {}),
    # Señales
    ("Poste_Plaza", "poste", 8.0, -2.0, 0, 0.2, 0.2, {"to": ["GRIETA", "ENTRENAMIENTO", "SAQUEADORES", "CANTERA", "PINAR", "ROBLEDAL"]}),
    ("Poste_Sur", "poste", -2.3, -18.8, 0, 0.2, 0.2, {"to": ["PLAZA", "PUNTO SEGURO", "ROBLEDAL"]}),
    ("Poste_Pradera", "poste", 7.0, 15.4, 0, 0.2, 0.2, {"to": ["SAQUEADORES", "LOBOS", "DUELISTAS", "LANZADORES"]}),
    ("Poste_Oeste", "poste", -24.6, -2.1, 0, 0.2, 0.2, {"to": ["CANTERA", "PINAR", "COBRE"]}),
    ("Poste_Este", "poste", 24.6, 2.3, 0, 0.2, 0.2, {"to": ["GRIETA", "ENTRENAMIENTO", "DUELISTAS", "HIERRO"]}),
    ("Cartel_Forja", "cartel", -6.6, 6.0, 0, 0.2, 0.2, {"words": "FORJA"}),
    ("Cartel_Carpinteria", "cartel", 6.6, 6.2, 180, 0.2, 0.2, {"words": "CARPINTERIA"}),
    ("Cartel_Comercio", "cartel", 2.9, -8.4, 0, 0.2, 0.2, {"words": "COMERCIO"}),
    ("Cartel_Almacen", "cartel", 7.2, -4.6, 0, 0.2, 0.2, {"words": "ALMACEN"}),
]
BUNTING = [[(-4.4, 15.05, 4.4, False), (-1.75, 8.6, 3.5, True), (2.3, 8.4, 3.5, True), (4.4, 15.05, 4.4, False)]]
SLIM = {"farol", "poste", "cartel", "poste_puerta"}   # Postes: pueden ir a 0,2 m de la calle


def corners(x, y, yaw, hx, hy):
    a = math.radians(yaw)
    return [(x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a)) for u, v in ((-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy))]


def to_segment(p, a, b):
    d = (b[0] - a[0], b[1] - a[1])
    t = min(1.0, max(0.0, ((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1]) / (d[0] ** 2 + d[1] ** 2)))
    return math.dist(p, (a[0] + d[0] * t, a[1] + d[1] * t))


def to_line(p, points):
    return min(to_segment(p, a, b) for a, b in zip(points, points[1:]))


def inside(p, poly):
    signs = [(b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) > 0 for a, b in zip(poly, poly[1:] + poly[:1])]
    return all(signs) or not any(signs)


def gap(a, b):
    """Distancia entre dos huellas (0 si se pisan)."""
    if any(inside(p, b) for p in a) or any(inside(p, a) for p in b):
        return 0.0
    best = min(to_segment(p, q, r) for one, two in ((a, b), (b, a)) for p in one for q, r in zip(two, two[1:] + two[:1]))
    for p, q in zip(a, a[1:] + a[:1]):  # Cruce de bordes
        for k in range(1, 8):
            if inside((p[0] + (q[0] - p[0]) * k / 8, p[1] + (q[1] - p[1]) * k / 8), b):
                return 0.0
    return best


def footprints():
    old = [(n, corners(x, y, 0, hx, hy)) for n, x, y, hx, hy in BUILDINGS]
    new = [(n, corners(x, y, yaw, hx, hy)) for n, _, x, y, yaw, hx, hy, _ in LIFE]
    return old, new


def blocked(x, y, margin=0.12):
    """Hay algo encima de este punto: ahí no van losas, hierba ni piedras."""
    old, new = footprints()
    slim = {n for n, kind, *_ in LIFE if kind in SLIM or kind in ("arco", "arbol", "mesa")}
    return any(inside((x, y), poly) or min(to_segment((x, y), a, b) for a, b in zip(poly, poly[1:] + poly[:1])) < margin for n, poly in old + new if n not in slim)


def in_plaza(x, y, k=1.0):
    (cx, cy), (rx, ry) = PLAZA
    return ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 < k * k


def on_street(x, y, extra=0.0):
    return in_plaza(x, y) or any(to_line((x, y), pts) < half + extra for _, pts, half in STREETS + OLD_PATHS)


def check():
    """Lista de problemas; vacía si todo cabe."""
    bad = []
    old, new = footprints()
    kinds = {n: kind for n, kind, *_ in LIFE}
    solid = [(n, p) for n, p in new if n != "Arco"]
    for name, poly in solid:
        for other, place in old:
            if gap(poly, place) < 0.25:
                bad.append(f"{name} se pega a {other}")
        for what, x, y in KEEP_CLEAR:
            d = 0 if inside((x, y), poly) else min(to_segment((x, y), a, b) for a, b in zip(poly, poly[1:] + poly[:1]))
            if d < CLEARANCE:
                bad.append(f"{name} a {d:.2f} m de {what}")
        for street, pts, half in STREETS + OLD_PATHS:
            d = min(to_line(p, pts) for p in poly + [((p[0] + q[0]) / 2, (p[1] + q[1]) / 2) for p, q in zip(poly, poly[1:] + poly[:1])])
            if street.startswith("A la taberna") and name == "Taberna" or street == "A la capilla" and name == "Torre_Campana":
                continue
            if d < half + (0.05 if kinds[name] in SLIM else 0.0):
                bad.append(f"{name} pisa la calle «{street}» ({d:.2f} m)")
        for line in WALLS + FENCES:
            if kinds[name] != "poste_puerta" and min(to_line(p, line) for p in poly) < 0.35:
                bad.append(f"{name} toca la valla")
    for i, (a, pa) in enumerate(solid):
        for b, pb in solid[i + 1:]:
            if gap(pa, pb) < 0.5:
                bad.append(f"{a} y {b} están a {gap(pa, pb):.2f} m")
    for line in WALLS + FENCES:
        for street, pts, half in STREETS + OLD_PATHS:
            for a, b in zip(line, line[1:]):
                for k in range(41):
                    p = (a[0] + (b[0] - a[0]) * k / 40, a[1] + (b[1] - a[1]) * k / 40)
                    if to_line(p, pts) < half + 0.4:
                        bad.append(f"La valla corta «{street}» en {p[0]:.1f}, {p[1]:.1f}")
                        break
    for name, kind, x, y, *_ in LIFE:
        if math.hypot(x, y) > 35:
            bad.append(f"{name} queda fuera de la zona segura")
    return bad


def arrows(x, y, names):
    """Texto y rumbo (grados del mundo) de cada flecha de un poste puesto en (x, y)."""
    return [(n, math.degrees(math.atan2(PLACES[n][1] - y, PLACES[n][0] - x))) for n in names]


def draw(path):
    k, half = 13, 33
    size = 2 * half * k

    def at(x, y):
        return (half - x) * k, (half - y) * k

    def poly(points, style):
        return '<polygon points="%s" %s/>' % (" ".join("%.1f,%.1f" % at(*p) for p in points), style)

    def line(points, wide, color, extra=""):
        return '<polyline points="%s" fill="none" stroke="%s" stroke-width="%.1f" stroke-linejoin="round" stroke-linecap="round" %s/>' % (" ".join("%.1f,%.1f" % at(*p) for p in points), color, wide * k, extra)

    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}" font-family="Georgia, serif" font-size="11">', f'<rect width="{size}" height="{size}" fill="#8f9a5b"/>']
    out += [line(p, h * 2, "#b9a27c") for _, p, h in OLD_PATHS] + [line(p, h * 2, "#b08d63") for _, p, h in STREETS]
    (cx, cy), (rx, ry) = PLAZA
    px, py = at(cx, cy)
    out.append(f'<ellipse cx="{px}" cy="{py}" rx="{rx * k}" ry="{ry * k}" fill="#c4b392" stroke="#8c7a5b"/>')
    out += [line(p, 0.45, "#6f6a60") for p in WALLS] + [line(p, 0.22, "#5b3f27") for p in FENCES]
    old, new = footprints()
    out += [poly(p, 'fill="#8a5a3c" stroke="#3c2616"') for _, p in old]
    big = {"Taberna", "Torre_Campana", "Torre_Guardia", "Arco"}
    out += [poly(p, 'fill="%s" stroke="#2b2b2b"' % ("#a8442f" if n in big else "#d8b25a")) for n, p in new]
    for n, p in old + [q for q in new if not q[0].startswith(("Farol", "Puerta"))]:
        x, y = at(sum(c[0] for c in p) / 4, max(c[1] for c in p) + 0.25)
        out.append(f'<text x="{x:.1f}" y="{y:.1f}" text-anchor="middle" fill="#1d1a14" stroke="#f3ead2" stroke-width="2.4" paint-order="stroke">{n.replace("_", " ")}</text>')
    for n, x, y in KEEP_CLEAR:
        a, b = at(x, y)
        out.append(f'<circle cx="{a:.1f}" cy="{b:.1f}" r="{CLEARANCE * k:.1f}" fill="none" stroke="#1f5f7a" stroke-dasharray="4 3"/>')
    out.append("</svg>")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out))


if __name__ == "__main__":
    problems = check()
    print("\n".join(problems) or f"Todo cabe: {len(LIFE)} piezas, {len(STREETS)} calles y {len(GATES)} salidas libres")
    if len(sys.argv) > 1:
        draw(sys.argv[1])
    sys.exit(1 if problems else 0)
