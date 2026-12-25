"""Suelo de la zona: dónde hay césped y dónde tierra, los caminos de losas y las calles del pueblo.

ground_code() es la pintura del material y earth_at() lo mismo en Python, para saber dónde plantar hierba. Lo usan
create_painterly_zone.py (zona entera) y village_life.py (solo repinta el material, que el suelo del mapa ya usa).
"""
import math

import unreal

import graphics_params as gp
from material_builder import FLOAT3, Builder
from pincel import EARTH, GRASS, PAVING, PINCEL, f3
from village_plan import STREETS

FOLDER = "/Game/Local/Estilo"
BRUSH = 0.22   # Cuánto se notan las pinceladas en el color del suelo
RUT = (0.48, 0.13)   # Rodadas de carro: a cuánto del centro de la calle y medio ancho (m)
# Claros de tierra (x, y, radio en m) y caminos de losas (x0, y0, x1, y1, medio ancho), los de create_test_zone.py.
EARTH_SPOTS = [(0, 0, 49), (40, 88, 8.6), (45, 0, 12.6), (-102, -8, 7.6)]
EARTH_PATHS = [(8, 12, 35, 78, 1.5), (0, -12, 0, -30, 1.5), (12, 0, 33, 0, 1.5)]
VILLAGE_CLEAR = (10, 21)   # Desde el centro del pueblo (m): dónde empiezan y dónde ya salen del todo las islas de césped
# Sin matas (x, y, radio en m): edificios del pueblo, montañas y grieta.
NO_GRASS = [(-18, 18, 7), (18, 18, 7), (-18, -18, 7), (18, -18, 8), (-10, 7, 6), (10, 7, 5), (0, -10, 5), (5, -5, 4),
            (-85, -68, 31), (82, -80, 46), (112, 10, 6)]


def village_segments():
    return [(ax, ay, bx, by, half) for _, points, half in STREETS for (ax, ay), (bx, by) in zip(points, points[1:])]


def village_lines():
    """Calles del pueblo: tierra pisada que corta el césped, con dos rodadas. Solo se calcula cerca del pueblo."""
    lines = ["float rodada = 0.0;", "if (max(abs(p.x), abs(p.y)) < 50.0) {", "float cerca = 99.0;"]
    for x0, y0, x1, y1, half in village_segments():
        lines.append("{ float2 a = float2(%.2f, %.2f), b = float2(%.2f, %.2f) - a; float d = length(p - a - b * saturate(dot(p - a, b) / dot(b, b))); "
                     "tierra = max(tierra, smoothstep(0.4, -0.4, d - %.2f + rasgo * 0.6)); cerca = min(cerca, d); }" % (x0, y0, x1, y1, half))
    lines.append("rodada = smoothstep(%.2f, 0.03, abs(cerca + (k.n(p * 0.7) - 0.5) * 0.16 - %.2f)) * smoothstep(0.25, 0.6, k.n(p * 0.33 + 5.0)); }" % (RUT[1], RUT[0]))
    return lines


def ground_code(slabs):
    """Color del suelo en un punto del mundo (P, cm). Lo usan el suelo y las matas: por eso se funden. Pinceladas: 0 las quita.

    slabs: pinta también las losas del camino (las matas no las necesitan). earth_at() repite la tierra en Python.
    """
    lines = [PINCEL, "float2 p = P.xy / 100.0;",
             "float rasgo = (k.n(p * 0.9) - 0.5) * 2.2 + (k.n(p * 3.1) - 0.5) * 0.7;",
             "float tierra = 0.0;"]
    for x, y, radius in EARTH_SPOTS:
        lines.append(f"tierra = max(tierra, smoothstep(0.5, -0.5, length(p - float2({x:.2f}, {y:.2f})) - {radius:.2f} + rasgo));")
        if (x, y) == (0, 0):  # El pueblo no es una explanada vacía: islas de césped entre las casas y hacia fuera
            lines.append("tierra *= 1.0 - smoothstep(0.52, 0.64, k.n(p * 0.14 + 70.0)) * smoothstep(%.1f, %.1f, length(p));" % VILLAGE_CLEAR)
    lines.append("float senda = 0.0;")
    for x0, y0, x1, y1, half in EARTH_PATHS:
        lines.append("{ float2 a = float2(%.2f, %.2f), b = float2(%.2f, %.2f) - a; "
                     "float d = length(p - a - b * saturate(dot(p - a, b) / dot(b, b))); "
                     "tierra = max(tierra, smoothstep(0.4, -0.4, d - %.2f + rasgo * 0.6)); "
                     "senda = max(senda, smoothstep(0.15, -0.15, d - %.2f + rasgo * 0.35)); }" % (x0, y0, x1, y1, half, half - 0.35))
    lines += village_lines()
    lines += [
        "float2 giro = float2(dot(p, float2(0.82, 0.57)), dot(p, float2(-0.57, 0.82)));",
        "float trazo = 0.5;",
        "[branch] if (Pinceladas > 0.5) trazo = k.mancha(giro * float2(0.55, 1.5)) * 0.6 + k.mancha(giro * float2(1.7, 4.2) + 9.0) * 0.4;",
        "float grande = k.n(p * 0.085) * 0.65 + k.n(p * 0.27 + 31.0) * 0.35;",
        "float t = saturate((grande - 0.5) * 1.3 + 0.48 + (trazo - 0.5) * %.3f);" % (BRUSH * 2.2),
        f"float3 hierba = k.tonos(t, {f3(GRASS[0])}, {f3(GRASS[1])}, {f3(GRASS[2])});",
        f"float3 suelo = k.tonos(t, {f3(EARTH[0])}, {f3(EARTH[1])}, {f3(EARTH[2])});",
        "float3 color = lerp(hierba, suelo * (1.0 - 0.24 * rodada), tierra);",
    ]
    if slabs:
        lines += [
            "float2 losa = k.losa(p * 1.25);",
            "float piedra = senda * smoothstep(0.05, 0.16, losa.x) * step(0.14, losa.y);",
            f"float3 tono = k.tonos(0.30 + losa.y * 0.35 + (trazo - 0.5) * 0.5, {f3(PAVING[0])}, {f3(PAVING[1])}, {f3(PAVING[2])});",
            "color = lerp(color * (1.0 - 0.18 * senda), tono, piedra);",
        ]
    return "\n".join(lines)


# Altura del suelo en metros, con ruido suave (los bordes de mancha() salían como baldosas en la hierba): matices de tierra pisada y, en el camino, losas con el canto hundido.
GROUND_HEIGHT = ("k.n(float2(dot({q}, float2(0.82, 0.57)), dot({q}, float2(-0.57, 0.82))) * float2(1.7, 4.2) + 9.0) * (0.012 + 0.022 * tierra)"
                 " + (senda > 0.05 ? senda * smoothstep(0.02, 0.20, k.losa({q} * 1.25).x) * 0.035 : 0.0)")
GROUND_SURFACE = """
Normal = float3(0.0, 0.0, 1.0);
[branch] if (Relieve > 0.01 && Lejos < %.0f)
{
    float2 q0 = p, cuesta;
    %s
    Normal = normalize(float3(-cuesta * Relieve * smoothstep(%.0f, 1000.0, Lejos), 1.0));
}
// La piedra pisada y las rodadas pulen algo más que la tierra suelta y el césped.
Rugoso = lerp(0.95, lerp(lerp(0.96, 0.86, tierra * rodada), 0.60 + 0.22 * losa.y, piedra), Rugosidad);
Brillo = lerp(0.15, 0.40, piedra * Rugosidad);
return color;""" % (gp.FAR, gp.slopes(GROUND_HEIGHT, "0.02"), gp.FAR)


def ground_material():
    b = Builder(FOLDER, "M_Suelo_Pictorico", keep=True, tangent_space_normal=False)
    paint = b.custom(FLOAT3, ground_code(True) + GROUND_SURFACE, gp.SURFACE, P=b.position(), Lejos=b.node(unreal.MaterialExpressionPixelDepth),
                     **{name: gp.node(b.node, name) for name in ("Pinceladas", "Relieve", "Rugosidad")})
    b.out(paint, unreal.MaterialProperty.MP_BASE_COLOR)
    for output, prop in (("Normal", unreal.MaterialProperty.MP_NORMAL), ("Rugoso", unreal.MaterialProperty.MP_ROUGHNESS),
                         ("Brillo", unreal.MaterialProperty.MP_SPECULAR)):
        b.out(paint, prop, output)
    return b.done()


# El mismo ruido que el material (PINCEL), para saber desde aquí dónde pinta tierra.
def _hash(x, y):
    q = [v - math.floor(v) for v in (x * 0.1031, y * 0.1030, x * 0.0973)]
    d = q[0] * (q[1] + 33.33) + q[1] * (q[2] + 33.33) + q[2] * (q[0] + 33.33)
    q = [v + d for v in q]
    return ((q[0] + q[1]) * q[2]) % 1.0


def noise(x, y):
    i, j = math.floor(x), math.floor(y)
    u, v = x - i, y - j
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    return (_hash(i, j) * (1 - u) + _hash(i + 1, j) * u) * (1 - v) + (_hash(i, j + 1) * (1 - u) + _hash(i + 1, j + 1) * u) * v


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def earth_at(x, y):
    """Cuánta tierra pinta el suelo en (x, y), de 0 (césped) a 1. Igual que ground_code()."""
    rough = (noise(x * 0.9, y * 0.9) - 0.5) * 2.2 + (noise(x * 3.1, y * 3.1) - 0.5) * 0.7
    earth = 0.0
    for ex, ey, radius in EARTH_SPOTS:
        earth = max(earth, smoothstep(0.5, -0.5, math.dist((x, y), (ex, ey)) - radius + rough))
        if (ex, ey) == (0, 0):
            earth *= 1 - smoothstep(0.52, 0.64, noise(x * 0.14 + 70, y * 0.14 + 70)) * smoothstep(*VILLAGE_CLEAR, math.hypot(x, y))
    for x0, y0, x1, y1, half in EARTH_PATHS + village_segments():
        dx, dy = x1 - x0, y1 - y0
        t = min(1.0, max(0.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        earth = max(earth, smoothstep(0.4, -0.4, math.dist((x, y), (x0 + dx * t, y0 + dy * t)) - half + rough * 0.6))
    return earth
