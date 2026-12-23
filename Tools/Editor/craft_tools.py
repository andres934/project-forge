"""Herramientas de mano del herrero y del carpintero, con geometría propia: martillo, tenazas con la pieza y sierra.

Se dibujan en el espacio del agarre (ForgeComputeHandGripPose): X sale del puño por el lado del índice, Y son los nudillos y
Z el dorso de la mano derecha (en la izquierda, la palma). El centro del puño queda en X = 0,103 y la palma, a 2 cm hacia dentro.
Los puntos que tocan la pieza y el tablón están en craft_anims.py, que coloca las manos a partir de ellos.
bake() las guarda en /Game/Local/Pueblo, que no se sube: lo llama village_life.py.
"""
import craft_anims as anims
from forge_pose import V, cross, dot, mul, norm, sub
from village_geometry import CRISTAL, MADERA, METAL, Mesh, add, unit

MANGO, ACERO, HIERRO, LATON = (0.33, 0.19, 0.085), (0.46, 0.47, 0.48), (0.10, 0.10, 0.11), (0.55, 0.38, 0.12)
CANDENTE = (1.0, 0.30, 0.05)
IN = -0.02      # Hacia la palma de la derecha


def hammer():
    m = Mesh(41)
    x, y, z = (c / 100 for c in anims.HAMMER_FACE)
    m.lathe((0.035, 0, IN), [(0.010, 0), (0.017, 0.006), (0.0185, 0.05), (0.015, 0.11), (0.013, 0.20), (0.014, x - 0.012)], MANGO, MADERA, 12, (1, 0, 0), squash=(0.86, 1.12))
    m.box(x - 0.026, x + 0.026, -0.030, 0.034, z - 0.024, z + 0.024, HIERRO, METAL, 0.006)           # Ojo
    m.lathe((x, 0.030, z), [(0.022, 0), (0.026, 0.008), (0.026, y - 0.036), (0.022, y - 0.030)], ACERO, METAL, 12, (0, 1, 0))   # Boca
    m.block((x, -0.052, z), (0.022, 0.026, 0.011), ((1, 0, 0), (0, 1, 0), (0, 0, 1)), HIERRO, METAL, 0.006)                     # Peña
    m.box(x + 0.024, x + 0.030, -0.008, 0.008, z - 0.009, z + 0.009, MANGO, MADERA, 0.0)
    return m


def piece_way():
    """Hacia dónde va la pieza desde la boca de las tenazas (hasta debajo del martillo), en el espacio de la mano izquierda."""
    x = norm(anims.TONGS[0])
    y = norm(sub(anims.TONGS[1], mul(x, dot(anims.TONGS[1], x))))
    axes = (x, y, cross(x, y))
    way = norm(sub(V(anims.HIT_FWD, anims.HIT_RIGHT, 0), V(anims.TONGS_AT[1], -anims.TONGS_AT[0], 0)))
    return tuple(dot(way, a) for a in axes), tuple(dot(V(0, 0, 1), a) for a in axes)


def tongs():
    m = Mesh(42)
    x, y, z = (c / 100 for c in anims.TONGS_TIP)
    way, up = piece_way()
    high = anims.PIECE_HIGH / 100
    tip = (x, y, z)
    side = unit(cross(up, way))
    joint = (x - 0.10, y, z)
    for s in (-1, 1):   # Dos brazos que se cruzan en el pasador; dentro del puño van juntos
        off = lambda k: tuple(c * k * s for c in side)
        path = [(-0.045, 0.012), (0.05, 0.007), (0.15, 0.007), (joint[0] - 0.02, 0.012), (joint[0] + 0.02, -0.010), (x - 0.045, -0.026), (x - 0.012, -0.024)]
        pts = [add((px, y, z), off(k)) for px, k in path]
        for a, b in zip(pts, pts[1:]):
            m.beam(a, b, 0.011, 0.011, HIERRO, METAL, up=up, bevel=0.0, wobble=0.0, spread=0.05)
        grab = add(tip, off(-0.023))
        m.beam(add(grab, way, -0.02), add(grab, way, 0.045), 0.010, 0.020, HIERRO, METAL, up=up, bevel=0.0, wobble=0.0, spread=0.05)
    m.lathe(add(joint, up, -0.012), [(0.012, 0), (0.014, 0.003), (0.014, 0.021), (0.010, 0.024)], ACERO, METAL, 10, up)
    # La pieza, al rojo por la punta: de la boca al martillo y un poco más allá.
    m.beam(add(tip, way, -0.01), add(tip, way, 0.10), 0.034, high, (0.42, 0.10, 0.04), METAL, up=up, bevel=0.004, wobble=0.0)
    m.beam(add(tip, way, 0.10), add(tip, way, 0.205), 0.036, high, CANDENTE, CRISTAL, up=up, bevel=0.004, wobble=0.0, spread=0.0)
    return m


def saw():
    m = Mesh(43)
    low, heel = anims.SAW_TEETH[0] / 100, 0.055
    toe, back, end = 0.575, 0.150, 0.075      # Punta, lomo en el talón y lomo en la punta
    # Mango cerrado: el puño agarra el montante de atrás y los dos brazos sujetan la hoja.
    m.lathe((0.050, 0, IN), [(0.013, 0), (0.0165, 0.01), (0.0155, 0.055), (0.0165, 0.10), (0.013, 0.112)], MANGO, MADERA, 12, (1, 0, 0), squash=(0.85, 1.15))
    m.beam((0.052, -0.012, IN), (0.040, 0.105, IN), 0.024, 0.026, MANGO, MADERA, up=(1, 0, 0), bevel=0.006, wobble=0.0, spread=0.03)
    m.beam((0.158, -0.012, IN), (0.140, 0.105, IN), 0.024, 0.026, MANGO, MADERA, up=(1, 0, 0), bevel=0.006, wobble=0.0, spread=0.03)
    m.beam((0.035, 0.090, IN), (0.148, 0.085, IN), 0.022, 0.030, MANGO, MADERA, up=(0, 1, 0), bevel=0.006, wobble=0.0, spread=0.03)
    for x in (0.060, 0.120):
        m.lathe((x, 0.088, IN - 0.014), [(0.006, 0), (0.006, 0.028)], LATON, METAL, 8, (0, 0, 1))
    thick, n = 0.0016, 40
    gum = low + 0.007
    for s in (-1, 1):
        m.face([(gum, heel + 0.01, IN + s * thick), (gum, toe, IN + s * thick), (end, toe, IN + s * thick), (back, 0.10, IN + s * thick), (back, heel + 0.01, IN + s * thick)], (0, 0, s), ACERO, METAL, (0, 1, 0))
        for i in range(n):   # Dientes
            a, b = heel + 0.01 + (toe - heel - 0.01) * i / n, heel + 0.01 + (toe - heel - 0.01) * (i + 1) / n
            m.face([(gum, a, IN + s * thick), (gum, b, IN + s * thick), (low, (a + b) / 2, IN + s * thick)], (0, 0, s), ACERO, METAL, (0, 1, 0))
    for p, q, out in (((end, toe), (back, 0.10), (1, 0.15, 0)), ((gum, toe), (end, toe), (0, 1, 0)), ((gum, heel + 0.01), (gum, toe), (-1, 0, 0))):
        m.face([(*p, IN - thick), (*q, IN - thick), (*q, IN + thick), (*p, IN + thick)], out, ACERO, METAL)
    return m


SHAPES = {"SM_Util_Martillo": hammer, "SM_Util_Tenazas": tongs, "SM_Util_Sierra": saw}


def bake(village, material):
    """village: el módulo zone_buildings, que es quien habla con Unreal."""
    for name, make in SHAPES.items():
        village.bake(make(), name, material, nanite=False)
