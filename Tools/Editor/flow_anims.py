"""Animaciones del Estilo del Flujo Roto (golpeador, 20 dic): hechas a mano por claves, sin assets de terceros.

Siguen las maquetas aprobadas por Paola (animaciones/golpeador/ en los archivos del proyecto). Mismo formato que
fist_anims.py: {nombre, length, contact, keys}; los tiempos son los del núcleo (Abilities.cpp) por TIME_SCALE.
Las animaciones no mueven la cápsula: el desplazamiento (Embestida) lo pone el código.
"""
import math

from forge_pose import V
from fist_anims import GUARD, T, g


def _rot(v, deg):
    """Gira un punto (delante, derecha, arriba) alrededor del eje vertical; positivo = a la derecha."""
    f, r, u = v[1], -v[0], v[2]
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    return V(f * c - r * s, f * s + r * c, u)


# Ritmo de anime en las habilidades (1 ene, pulido del combate; el porqué, en anime_anims.py): llega pronto a una carga muy
# marcada, se queda casi quieto en ella, sale en 2–3 fotogramas y sostiene la pose del impacto. Los tiempos del núcleo
# (duración e instante del contacto) y los puntos de contacto no cambian.
F = 1.0 / 60.0


# Brazos de vuelta a la guardia (para las claves de recuperación).
ARMS_GUARD = {"hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"], "hand_l_frame": 0.0, "hand_r_frame": 0.0,
              "elbow_l": GUARD["elbow_l"], "elbow_r": GUARD["elbow_r"], "palm_l": GUARD["palm_l"],
              "palm_r": GUARD["palm_r"], "knuckle_l": None, "knuckle_r": None, "fist_l": 1.0, "fist_r": 1.0,
              "extend_l": 0.0, "extend_r": 0.0, "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0)}

# Directos rectos reutilizables (marco del personaje; el brazo llega estirado del todo).
STRAIGHT_L = {"_snap": True, "extend_l": 1.0, "pelvis_pos": V(10, 0, -9), "pelvis_rot": (30, 3, 0),
              "spine_rot": (4, 10, 0), "head_rot": (-34, -8, 0), "clav_l": (16, 2), "hand_l": V(70, -3, 146),
              "hand_l_frame": 1.0, "elbow_l": V(0, -1, -0.4), "palm_l": V(0, 0, -1)}
STRAIGHT_R = {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(10, 0, -10), "pelvis_rot": (-14, 4, 0),
              "spine_rot": (-26, 12, 0), "head_rot": (36, -10, 0), "clav_r": (18, 2), "hand_r": V(76, 3, 146),
              "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.4), "palm_r": V(0, 0, -1), "hand_l": V(26, -6, 152),
              "foot_r": V(-12, 13, 13), "foot_r_rot": (5, -28, 0)}


# ------------------------------------------------------------------ 1. Embestida (DashStrike)

# Brazos pegados a los costados, puños cerrados junto a la cadera (Tipo aniquilación de Akaza).
_ARMS_SIDES = {"hand_l": V(-8, -26, 106), "hand_r": V(-10, 26, 106), "hand_l_frame": 1.0, "hand_r_frame": 1.0,
               "elbow_l": V(-1, -0.3, 0.1), "elbow_r": V(-1, 0.3, 0.1), "palm_l": V(0, 1, 0), "palm_r": V(0, -1, 0),
               "clav_l": (-6, 0), "clav_r": (-6, 0)}
_LAND = dict(_ARMS_SIDES, pelvis_pos=V(4, 0, -16), pelvis_rot=(4, 20, 0), spine_rot=(0, 12, 0),
             head_rot=(0, -28, 0), hand_r=V(-14, 24, 114), foot_l=V(32, -13, 14), foot_l_rot=(-5, 10, 0),
             foot_r=V(-40, 15, 22), foot_r_rot=(0, -40, 0), knee_l=V(1, 0, 0.4), knee_r=V(1, 0.3, 0))


def embestida_avance():
    """Acercamiento de la Embestida (lo que dura el dash): se agacha con los brazos en tensión a los costados,
    empuja con el pie de atrás y vuela bajo con el tronco inclinado. La cápsula la mueve el código."""
    return {"name": "FA_EmbestidaAvance", "length": 0.40, "contact": 0.0, "keys": [
        (0.0, GUARD),
        (0.06, dict(_ARMS_SIDES, pelvis_pos=V(-4, 0, -22), pelvis_rot=(0, 22, 0), spine_rot=(0, 14, 0),
                    head_rot=(0, -26, 0), foot_l=V(20, -13, 8.2), foot_r=V(-30, 15, 12), foot_r_rot=(0, -40, 0))),
        # Despegue: el pie de atrás empuja y el delantero ya va por el aire.
        (0.13, dict(_ARMS_SIDES, pelvis_pos=V(10, 0, -14), pelvis_rot=(0, 38, 0), spine_rot=(0, 10, 0),
                    head_rot=(0, -40, 0), foot_r=V(-62, 15, 20), foot_r_rot=(0, -60, 0),
                    foot_l=V(30, -13, 30), knee_l=V(1, 0, 0.5))),
        # Vuelo bajo.
        (0.26, dict(_ARMS_SIDES, pelvis_pos=V(6, 0, -10), pelvis_rot=(0, 32, 0), spine_rot=(0, 10, 0),
                    head_rot=(0, -38, 0), hand_r=V(-14, 26, 110), foot_l=V(26, -13, 32), foot_r=V(-46, 15, 36),
                    foot_r_rot=(0, -45, 0))),
        (0.40, _LAND),
    ]}


def embestida():
    """Golpe de la Embestida: el pie delantero toca el suelo a la vez que sale el directo de derecha."""
    hit = T(0.10)
    return {"name": "FA_Embestida", "length": T(0.44), "contact": hit, "keys": [
        (0.0, _LAND),
        # Pisa y se retuerce: el puño se queda atrás, escondido, mientras el cuerpo ya ha llegado.
        (3 * F, {"pelvis_pos": V(4, 0, -24), "pelvis_rot": (40, 16, 0), "spine_rot": (20, 14, 4), "head_rot": (-54, -24, 0),
                 "clav_r": (-16, 0), "hand_r": V(-30, 24, 112), "hand_r_frame": 1.0, "elbow_r": V(-1, 0.3, 0.3),
                 "hand_l": V(44, -12, 138), "elbow_l": V(-0.1, -1, -0.5), "palm_l": V(0, 0.3, -1), "clav_l": (14, 2),
                 "foot_l": V(35, -13, 8.2), "foot_l_rot": (-5, 0, 0), "knee_l": V(1, 0, 0),
                 "foot_r": V(-38, 15, 8.2), "foot_r_rot": (40, 0, 0)}),
        (6 * F, {"pelvis_pos": V(5, 0, -27), "hand_r": V(-32, 24, 111)}),
        (hit, {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(14, 0, -14), "pelvis_rot": (-20, 12, 0),
               "spine_rot": (-26, 10, 0), "head_rot": (42, -18, 0), "clav_r": (22, 2), "hand_r": V(92, 2, 140),
               "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.4), "palm_r": V(0, 0, -1),
               "hand_l": V(-10, -28, 112), "elbow_l": V(-1, -0.4, 0.1), "palm_l": V(0, 1, 0), "clav_l": (-10, 0), "foot_l": V(36, -12, 8.2), "foot_r": V(-32, 14, 12), "foot_r_rot": (5, -30, 0)}),
        (hit + 0.05, {"hand_r": V(95, 2, 139.5), "pelvis_pos": V(16, 0, -14.5)}),
        (hit + 0.17, {"hand_r": V(93, 2, 140), "pelvis_pos": V(15, 0, -14)}),
        # Frenado: el pie de atrás patina hasta su sitio.
        (T(0.31), {"extend_r": 0.0, "pelvis_pos": V(12, 0, -11), "pelvis_rot": (0, 6, 0), "spine_rot": (-14, 10, 0),
                   "head_rot": (14, -10, 0), "clav_r": (8, 1), "hand_r": V(50, 8, 146), "hand_r_frame": 0.5,
                   "elbow_r": V(-0.1, 0.8, -0.7), "palm_r": V(0, -0.6, -0.7), "hand_l": V(20, -14, 140),
                   "hand_l_frame": 0.0, "clav_l": (0, 0), "foot_r": V(-20, 14, 8.2), "foot_r_rot": (30, -5, 0)}),
        (T(0.38), dict(ARMS_GUARD, pelvis_pos=V(5, 0, -8), pelvis_rot=(16, 1, 0), spine_rot=(-8, 8, 0),
                       head_rot=(-10, -6, 0), foot_l=GUARD["foot_l"], foot_r=GUARD["foot_r"],
                       foot_r_rot=GUARD["foot_r_rot"])),
        (T(0.44), GUARD),
    ]}


# ------------------------------------------------------------------ 4. Golpe al aire (3 ondas)


def golpe_al_aire():
    """Directos cortos y secos al aire, izquierda-derecha-izquierda, sin dar el paso; en cada extensión nace una
    onda (la lanza el código en el instante de cada impacto)."""
    first, step = T(0.10), T(0.115)
    mid = {"extend_l": 0.0, "extend_r": 0.0, "pelvis_pos": V(6, 0, -9), "pelvis_rot": (20, 2, 0),
           "spine_rot": (-8, 10, 0), "head_rot": (-12, -8, 0), "hand_l": V(46, -7, 149), "hand_l_frame": 0.5,
           "hand_r": V(44, 9, 150), "hand_r_frame": 0.5, "elbow_l": V(-0.05, -0.8, -0.8), "elbow_r": V(-0.05, 0.8, -0.8),
           "palm_l": V(0, 0.6, -0.7), "palm_r": V(0, -0.6, -0.7), "clav_l": (6, 1), "clav_r": (6, 1),
           "foot_r": GUARD["foot_r"], "foot_r_rot": GUARD["foot_r_rot"]}
    keys = [(0.0, GUARD),
            (first * 0.55, {"hand_l": V(24, -9, 154), "pelvis_rot": (18, 0, 0), "head_rot": (-14, -12, 0)})]
    order = [STRAIGHT_L, STRAIGHT_R, STRAIGHT_L]
    for i, pose in enumerate(order):
        t = first + i * step
        keys.append((t, pose))
        side = "l" if pose is STRAIGHT_L else "r"
        keys.append((t + 0.03, {"hand_" + side: tuple(c + d for c, d in zip(pose["hand_" + side], V(1.5, 0, -0.5)))}))
        if i < len(order) - 1:
            keys.append((t + step * 0.55, mid))
    last = first + 2 * step
    keys.append((last + T(0.10), dict(mid, hand_l=V(36, -9, 150), hand_r=V(28, 11, 151))))
    keys.append((T(0.10 + 0.23 + 0.17), GUARD))
    return {"name": "FA_GolpeAlAire", "length": T(0.10 + 0.23 + 0.17), "contact": first, "keys": keys}


# ------------------------------------------------------------------ 3. Lectura (postura y golpe leído)

READ = {"pelvis_pos": V(0, 0, -16), "pelvis_rot": (24, 4, 0), "spine_rot": (-8, 12, 0), "head_rot": (-16, -10, 0),
        "foot_l": V(24, -17, 8.2), "foot_r": V(-24, 19, 8.2), "foot_l_rot": (5, 0, 0), "foot_r_rot": (45, 0, 0),
        "knee_l": V(1, -0.3, 0), "knee_r": V(1, 0.4, 0),
        # La izquierda tantea el aire, abierta y con la palma hacia abajo; el puño derecho, recogido en la cadera.
        "hand_l": V(48, -8, 126), "hand_l_frame": 1.0, "fist_l": 0.0, "palm_l": V(0, 0, -1), "knuckle_l": V(1, 0, 0),
        "elbow_l": V(0, -1, -0.7), "clav_l": (10, 0),
        "hand_r": V(0, 22, 106), "hand_r_frame": 1.0, "elbow_r": V(-1, 0.4, -0.2), "palm_r": V(0, -0.3, 1)}


def lectura_postura():
    """Postura de Lectura (se muestra encima de la locomoción mientras dura). Respira levemente."""
    breathe = dict(READ, pelvis_pos=V(0, 0, -17), spine_rot=(-8, 13, 0), hand_l=V(48, -8, 125))
    return {"name": "FA_LecturaPostura", "length": 1.0, "contact": 0.0,
            "keys": [(0.0, READ), (0.5, breathe), (1.0, READ)]}


def lectura_contra():
    """Golpe leído: se aparta en diagonal con el tronco ladeado y desde ahí suelta un directo de derecha al costado
    del enemigo (el código ya le ha girado hacia quien atacó)."""
    hit = T(0.10)
    return {"name": "FA_LecturaContra", "length": T(0.40), "contact": hit, "keys": [
        (0.0, READ),
        # Apartarse: la pelvis sale a la derecha y abajo, el tronco se ladea y la cabeza esquiva la línea del golpe.
        (0.07, {"pelvis_pos": V(4, 16, -24), "pelvis_rot": (16, 8, 10), "spine_rot": (-6, 12, 14), "head_rot": (-10, -6, 8),
                "hand_l": V(30, -10, 150), "hand_l_frame": 0.0, "fist_l": 1.0, "palm_l": GUARD["palm_l"],
                "knuckle_l": None, "elbow_l": GUARD["elbow_l"], "clav_l": (0, 0),
                "hand_r": V(10, 18, 128), "hand_r_frame": 0.6, "elbow_r": V(-0.8, 0.5, -0.5),
                "foot_r": V(-18, 26, 8.2), "foot_l": V(26, -12, 8.2)}),
        (hit, dict(STRAIGHT_R, pelvis_pos=V(12, 12, -18), pelvis_rot=(-18, 8, 6), spine_rot=(-26, 12, 6),
                   hand_r=V(86, 4, 142), hand_l=V(24, -8, 150), foot_r=V(-14, 24, 12))),
        (hit + 0.035, {"hand_r": V(88, 4, 141.5), "pelvis_pos": V(13, 12, -18.5)}),
        (T(0.26), dict(ARMS_GUARD, pelvis_pos=V(8, 6, -12), pelvis_rot=(6, 4, 2), spine_rot=(-14, 10, 2),
                       head_rot=(10, -8, 0), hand_r=V(46, 8, 150), hand_r_frame=0.5, foot_r=V(-20, 18, 8.2),
                       foot_r_rot=(35, -5, 0))),
        (T(0.40), GUARD),
    ]}


# ------------------------------------------------------------------ 5. Ráfaga (mantener)

# Postura fija: de frente, base ancha y baja, rodillas hacia fuera y pies anclados.
ROOT = {"pelvis_pos": V(0, 0, -22), "pelvis_rot": (0, 8, 0), "spine_rot": (0, 10, 0), "head_rot": (0, -14, 0),
        "foot_l": V(12, -30, 8.2), "foot_r": V(-10, 30, 8.2), "foot_l_rot": (-18, 0, 0), "foot_r_rot": (18, 0, 0),
        "knee_l": V(1, -0.8, 0), "knee_r": V(1, 0.8, 0)}
_RAF_MID = dict(ROOT, extend_l=0.0, extend_r=0.0, hand_l=V(44, -9, 142), hand_r=V(44, 9, 140), hand_l_frame=0.5,
                hand_r_frame=0.5, elbow_l=V(-0.05, -0.8, -0.8), elbow_r=V(-0.05, 0.8, -0.8),
                palm_l=V(0, 0.6, -0.7), palm_r=V(0, -0.6, -0.7), clav_l=(6, 1), clav_r=(6, 1), fist_l=1.0, fist_r=1.0,
                knuckle_l=None, knuckle_r=None)


def _raf_punch(side, height):
    o = "r" if side == "l" else "l"
    sign = -1 if side == "l" else 1
    k = dict(ROOT)
    k.update({"_snap": True, "extend_" + side: 1.0, "extend_" + o: 0.0,
              "pelvis_rot": (-6 * sign, 8, 0), "spine_rot": (-10 * sign, 12, 0), "head_rot": (8 * sign, -14, 0),
              "hand_" + side: V(80, sign * 3, height), "hand_%s_frame" % side: 1.0,
              "elbow_" + side: V(0, sign, -0.4), "palm_" + side: V(0, 0, -1), "clav_" + side: (16, 2),
              # El otro puño vuelve a la cara: ataque y guardia a la vez.
              "hand_" + o: V(24, -sign * 12, 146), "hand_%s_frame" % o: 0.3, "elbow_" + o: V(-0.2, -sign * 0.6, -1),
              "palm_" + o: V(0, -sign, 0), "clav_" + o: (2, 0)})
    return k


def rafaga_bucle():
    """Bucle de la Ráfaga: cuatro directos alternos a distintas alturas (cara, estómago, pecho, cara). Un golpe cada
    0,2 s a velocidad 1; el código cambia la velocidad para seguir el ritmo del núcleo (de 0,28 a 0,07 s)."""
    keys = [(0.0, _RAF_MID)]
    plan = [("l", 150), ("r", 118), ("l", 134), ("r", 148)]
    for i, (side, h) in enumerate(plan):
        t = 0.10 + 0.20 * i
        keys.append((t, _raf_punch(side, h)))
        keys.append((t + 0.03, {"hand_" + side: V(82, (-3 if side == "l" else 3), h - 0.5)}))
        keys.append((t + 0.10, _RAF_MID))
    return {"name": "FA_RafagaBucle", "length": 0.80, "contact": 0.10, "keys": keys}


def rafaga_remate():
    """Remate de la Ráfaga (solo si se mantiene hasta el final): giro completo de cadera y hombro con el brazo
    derecho estirado del todo; luego suelta el ancla y vuelve a la guardia."""
    hit = T(0.10)
    return {"name": "FA_RafagaRemate", "length": T(0.42), "contact": hit, "keys": [
        (0.0, _RAF_MID),
        # La lluvia se corta de golpe: un instante quieto con el puño atrás y la palma por delante.
        (3 * F, dict(ROOT, pelvis_pos=V(-8, 2, -32), pelvis_rot=(46, 8, 0), spine_rot=(26, 12, 6), head_rot=(-66, -16, 0),
                     clav_r=(-18, 0), hand_r=V(-28, 26, 110), hand_r_frame=1.0, elbow_r=V(-1, 0.3, 0.3), palm_r=V(0, -0.3, 1),
                     clav_l=(16, 3), hand_l=V(56, -6, 142), hand_l_frame=1.0, elbow_l=V(-0.1, -1, -0.5), fist_l=0.0,
                     palm_l=V(1, 0, 0), knuckle_l=V(0.15, 0, 1))),
        (6 * F, {"pelvis_pos": V(-10, 2, -35), "hand_r": V(-31, 27, 108), "hand_l": V(58, -6, 141)}),
        (hit, dict(ROOT, **{"_snap": True, "extend_r": 1.0, "pelvis_pos": V(8, 0, -21), "pelvis_rot": (-34, 10, 0),
                            "spine_rot": (-24, 12, 0), "head_rot": (44, -14, 0), "clav_r": (24, 2),
                            "hand_r": V(96, 2, 136), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.3),
                            "palm_r": V(0, 0, -1), "hand_l": V(-4, -22, 112), "hand_l_frame": 1.0,
                            "elbow_l": V(-1, -0.3, -0.2), "palm_l": V(0, 0, 1), "clav_l": (-12, 0), "fist_l": 1.0, "knuckle_l": None,
                            "foot_r": V(-10, 30, 12), "foot_r_rot": (18, -30, 0)})),
        (hit + 0.05, {"hand_r": V(99, 2, 135.5), "pelvis_pos": V(10, 0, -22)}),
        (hit + 0.22, {"hand_r": V(96, 3, 136.5), "pelvis_pos": V(9, 0, -21)}),
        (T(0.345), dict(ARMS_GUARD, pelvis_pos=V(4, 0, -14), pelvis_rot=(10, 4, 0), spine_rot=(-8, 8, 0),
                       head_rot=(-6, -8, 0), hand_r=V(46, 8, 148), hand_r_frame=0.5, foot_l=V(16, -20, 8.2),
                       foot_r=V(-14, 22, 8.2), foot_l_rot=(0, 0, 0), foot_r_rot=(30, 0, 0))),
        (T(0.42), GUARD),
    ]}


# ------------------------------------------------------------------ 7. Hacha invertida


def hacha_invertida():
    """Patada que sube estirada por delante como un péndulo, golpea a la altura de la barbilla (lanza) y, en vez de
    bajar, sigue el arco por encima de la cabeza con el tronco echado atrás hasta caer detrás."""
    hit = T(0.20)
    return {"name": "FA_HachaInvertida", "length": T(0.54), "contact": hit, "keys": [
        (0.0, GUARD),
        # Carga: la pierna derecha atrás y el tronco adelante.
        (5 * F, {"pelvis_pos": V(8, 0, -24), "pelvis_rot": (22, 24, 0), "spine_rot": (-6, 18, 0), "head_rot": (-16, -36, 0),
                 "foot_r": V(-52, 15, 24), "foot_r_rot": (30, -60, 0), "foot_l": V(16, -11, 8.2), "knee_l": V(1, 0, 0.2),
                 "hand_l": V(30, -14, 138), "hand_r": V(4, 24, 128)}),
        (11 * F, {"pelvis_pos": V(9, 0, -28), "foot_r": V(-55, 15, 27)}),
        (13.5 * F, {"pelvis_pos": V(5, 0, -8), "pelvis_rot": (6, 2, 0), "spine_rot": (-4, 6, 0), "head_rot": (-4, -6, 0),
                "foot_r": V(14, 10, 46), "foot_r_rot": (15, 0, 0), "knee_r": V(1, 0.1, 0.4)}),
        (15.3 * F, {"pelvis_pos": V(6, 0, -7), "pelvis_rot": (2, -8, 0), "spine_rot": (-2, 0, 0), "head_rot": (-2, 4, 0),
                "foot_r": V(56, 8, 104), "foot_r_rot": (10, 30, 0), "knee_r": V(0.6, 0.1, 0.8),
                "hand_l": V(26, -16, 145), "hand_r": V(14, 20, 140)}),
        # Impacto delante (lanza): empeine y talón a la altura de la barbilla.
        (hit, {"_snap": True, "pelvis_pos": V(6, 0, -6), "pelvis_rot": (0, -16, 0), "spine_rot": (0, -8, 0),
               "head_rot": (0, 14, 0), "foot_r": V(80, 6, 136), "foot_r_rot": (0, 65, 0), "knee_r": V(0, 0, 1),
               "foot_l": V(16, -9, 8.2), "foot_l_rot": (5, 0, 0), "hand_l": V(22, -26, 138), "hand_r": V(8, 26, 132)}),
        # Sigue por encima de la cabeza: el tronco se echa atrás y el pie pasa por arriba.
        (hit + 0.06, {"foot_r": V(76, 6, 141), "pelvis_rot": (0, -19, 0), "pelvis_pos": V(5, 0, -6)}),
        (T(0.27), {"pelvis_pos": V(2, 0, -8), "pelvis_rot": (0, -28, 0), "spine_rot": (0, -14, 0), "head_rot": (0, 22, 0),
                   "foot_r": V(46, 6, 168), "foot_r_rot": (0, 80, 0), "knee_r": V(0, 0, 1),
                   "hand_l": V(18, -34, 130), "hand_r": V(4, 34, 126)}),
        (T(0.31), {"pelvis_pos": V(-4, 0, -12), "pelvis_rot": (0, -38, 0), "spine_rot": (0, -18, 0), "head_rot": (0, 26, 0),
                   "foot_r": V(-2, 6, 178), "foot_r_rot": (0, 100, 0)}),
        # Golpea detrás.
        (T(0.345), {"pelvis_pos": V(-6, 0, -14), "pelvis_rot": (0, -30, 0), "spine_rot": (0, -10, 0), "head_rot": (0, 18, 0),
                   "foot_r": V(-34, 8, 140), "foot_r_rot": (0, 120, 0), "knee_r": V(-0.2, 0, 1)}),
        (T(0.42), {"pelvis_pos": V(0, 0, -12), "pelvis_rot": (14, 6, 0), "spine_rot": (-6, 8, 0), "head_rot": (-10, -8, 0),
                   "foot_r": V(-26, 14, 28), "foot_r_rot": (35, -10, 0), "knee_r": GUARD["knee_r"],
                   "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"], "foot_l": GUARD["foot_l"],
                   "foot_l_rot": GUARD["foot_l_rot"]}),
        (T(0.48), {"foot_r": GUARD["foot_r"], "foot_r_rot": GUARD["foot_r_rot"], "pelvis_pos": V(2, 0, -10)}),
        (T(0.54), GUARD),
    ]}


# ------------------------------------------------------------------ 9. Doble palma

_PALMS = {"fist_l": 0.0, "fist_r": 0.0, "palm_l": V(1, 0, 0), "palm_r": V(1, 0, 0),
          "knuckle_l": V(0, 0.15, 1), "knuckle_r": V(0, -0.15, 1)}


def doble_palma():
    """Palmas a la cadera con los codos atrás, el pie delantero se levanta, paso corto y empujón con las dos palmas
    a la vez, de frente; las palmas se quedan delante un instante."""
    hit = T(0.23)
    return {"name": "FA_DoblePalma", "length": T(0.54), "contact": hit, "keys": [
        (0.0, GUARD),
        (7 * F, dict(_PALMS, pelvis_pos=V(-16, 0, -28), pelvis_rot=(6, -6, 0), spine_rot=(0, 20, 0), head_rot=(-6, -16, 0),
                    hand_l=V(-24, -26, 104), hand_r=V(-24, 26, 104), hand_l_frame=1.0, hand_r_frame=1.0,
                    elbow_l=V(-1, -0.3, 0), elbow_r=V(-1, 0.3, 0), clav_l=(-16, 0), clav_r=(-16, 0),
                    foot_l=V(18, -13, 20), knee_l=V(1, 0, 0.5))),
        (16 * F, {"pelvis_pos": V(-18, 0, -32), "hand_l": V(-27, -27, 102), "hand_r": V(-27, 27, 102), "foot_l": V(22, -13, 16)}),
        (17.7 * F, {"pelvis_pos": V(10, 0, -20), "pelvis_rot": (4, 6, 0), "spine_rot": (0, 8, 0),
                "hand_l": V(30, -18, 112), "hand_r": V(30, 18, 112), "elbow_l": V(-0.6, -0.6, -0.4),
                "elbow_r": V(-0.6, 0.6, -0.4), "clav_l": (6, 0), "clav_r": (6, 0),
                "foot_l": V(34, -13, 8.2), "knee_l": V(1, 0, 0)}),
        (hit, dict(_PALMS, **{"_snap": True, "extend_l": 1.0, "extend_r": 1.0, "pelvis_pos": V(20, 0, -17),
                              "pelvis_rot": (0, 10, 0), "spine_rot": (0, 12, 0), "head_rot": (0, -18, 0),
                              "hand_l": V(84, -12, 124), "hand_r": V(84, 12, 124), "elbow_l": V(0, -1, -0.5),
                              "elbow_r": V(0, 1, -0.5), "clav_l": (18, 0), "clav_r": (18, 0),
                              "foot_l": V(36, -13, 8.2), "foot_r": V(-14, 14, 12), "foot_r_rot": (5, -30, 0)})),
        (hit + 0.05, {"hand_l": V(87, -12, 124), "hand_r": V(87, 12, 124), "pelvis_pos": V(22, 0, -18)}),
        (hit + 0.22, {"hand_l": V(84, -12, 125), "hand_r": V(84, 12, 125), "pelvis_pos": V(21, 0, -17)}),
        (T(0.465), dict(ARMS_GUARD, pelvis_pos=V(8, 0, -10), pelvis_rot=(14, 2, 0), spine_rot=(-6, 8, 0),
                       head_rot=(-8, -6, 0), foot_l=V(20, -12, 8.2), foot_r=GUARD["foot_r"],
                       foot_r_rot=GUARD["foot_r_rot"])),
        (T(0.54), GUARD),
    ]}


# ------------------------------------------------------------------ 8. Mil direcciones (definitiva)


def _stance(turn, wide=True, low=-22):
    """Base ancha de frente girada 'turn' grados a la derecha (los pies se recolocan con el giro)."""
    fl, fr = (V(10, -30, 8.2), V(-10, 30, 8.2)) if wide else (GUARD["foot_l"], GUARD["foot_r"])
    return {"pelvis_pos": V(0, 0, low), "foot_l": _rot(fl, turn), "foot_r": _rot(fr, turn),
            "foot_l_rot": (-15 + turn, 0, 0), "foot_r_rot": (15 + turn, 0, 0),
            "knee_l": _rot(V(1, -0.7, 0), turn), "knee_r": _rot(V(1, 0.7, 0), turn)}


def mil_direcciones():
    """Se planta de frente con los puños cruzados, golpea a los cuatro lados girando sobre sí mismo (frente, derecha,
    patada atrás, izquierda) y al final abre los brazos de golpe: estallido de ondas en todas direcciones."""
    w, step = T(0.39), T(0.143)
    times = [w + i * step for i in range(5)]
    length = T(0.39 + 4 * 0.143 + 0.54)
    keys = [(0.0, GUARD)]
    # Preparación: puños cruzados delante del pecho (marco del pecho: siguen al tronco al girar).
    gather = dict(_stance(0, low=-36), pelvis_rot=(26, 14, 0), spine_rot=(16, 20, 0), head_rot=(-36, -26, 0),
                  hand_l=V(28, 8, 140), hand_r=V(28, -8, 134), hand_l_frame=0.0, hand_r_frame=0.0,
                  elbow_l=V(0, -1, -0.4), elbow_r=V(0, 1, -0.4), clav_l=(10, 0), clav_r=(10, 0))
    keys.append((w * 0.35, gather))
    keys.append((w - 3 * F, dict(gather, pelvis_pos=V(0, 0, -41), pelvis_rot=(30, 16, 0))))
    # Golpes en el marco del pecho (V(alcance, lado, alto) con el tronco girado).
    punch_r = {"_snap": True, "extend_r": 1.0, "extend_l": 0.0, "hand_r": V(72, 4, 146), "hand_r_frame": 0.0,
               "elbow_r": V(0, 1, -0.4), "palm_r": V(0, 0, -1), "clav_r": (16, 2), "hand_l": V(26, -10, 150),
               "hand_l_frame": 0.0, "elbow_l": GUARD["elbow_l"], "palm_l": GUARD["palm_l"], "clav_l": (0, 0)}
    punch_l = {"_snap": True, "extend_l": 1.0, "extend_r": 0.0, "hand_l": V(72, -4, 146), "hand_l_frame": 0.0,
               "elbow_l": V(0, -1, -0.4), "palm_l": V(0, 0, -1), "clav_l": (16, 2), "hand_r": V(24, 10, 150),
               "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"], "palm_r": GUARD["palm_r"], "clav_r": (0, 0)}
    rest = {"extend_l": 0.0, "extend_r": 0.0, "hand_l": V(30, -10, 150), "hand_r": V(26, 10, 150),
            "elbow_l": GUARD["elbow_l"], "elbow_r": GUARD["elbow_r"], "palm_l": GUARD["palm_l"],
            "palm_r": GUARD["palm_r"], "clav_l": (0, 0), "clav_r": (0, 0)}
    # Frente.
    keys.append((times[0], dict(_stance(0), pelvis_rot=(-12, 8, 0), spine_rot=(-14, 10, 0), head_rot=(12, -12, 0), **punch_r)))
    keys.append((times[0] + step * 0.5, dict(_stance(45), pelvis_rot=(45, 6, 0), spine_rot=(0, 8, 0), head_rot=(15, -10, 0), **rest)))
    # Derecha.
    keys.append((times[1], dict(_stance(90), pelvis_rot=(102, 8, 0), spine_rot=(10, 10, 0), head_rot=(-12, -12, 0), **punch_l)))
    keys.append((times[1] + step * 0.5, dict(_stance(135), pelvis_rot=(135, 2, 0), spine_rot=(0, 4, 0), head_rot=(10, -6, 0), **rest)))
    # Atrás: patada frontal de derecha (pierna en el marco de la pelvis).
    kick = dict(_stance(180), pelvis_rot=(180, -14, 0), spine_rot=(0, -6, 0), head_rot=(0, 10, 0), **rest)
    kick.update({"_snap": True, "pelvis_pos": V(0, 0, -14), "foot_r": V(84, 10, 104), "foot_r_frame": 1.0,
                 "foot_r_rot": (0, 50, 0), "knee_r": V(0, 0, 1)})
    keys.append((times[2], kick))
    keys.append((times[2] + step * 0.5, dict(_stance(225), pelvis_rot=(225, 4, 0), spine_rot=(0, 6, 0), head_rot=(0, -8, 0),
                                             foot_r_frame=0.0, **rest)))
    # Izquierda.
    keys.append((times[3], dict(_stance(270), pelvis_rot=(258, 8, 0), spine_rot=(-14, 10, 0), head_rot=(12, -12, 0), **punch_r)))
    # Se encoge un instante antes de soltarlo todo.
    keys.append((times[3] + step * 0.62, dict(_stance(330, low=-38), pelvis_rot=(335, 14, 0), spine_rot=(0, 22, 0), head_rot=(0, -24, 0),
                                             hand_l=V(30, 8, 146), hand_r=V(30, -8, 140), elbow_l=V(0, -1, -0.4),
                                             elbow_r=V(0, 1, -0.4), extend_l=0.0, extend_r=0.0, clav_l=(8, 0), clav_r=(8, 0))))
    # Estallido: abre los brazos de golpe con las palmas abiertas.
    burst = dict(_stance(360, low=-26), pelvis_rot=(360, 0, 0), spine_rot=(0, -6, 0), head_rot=(0, -4, 0))
    burst.update({"_snap": True, "extend_l": 1.0, "extend_r": 1.0, "hand_l": V(12, -78, 142), "hand_r": V(12, 78, 142),
                  "hand_l_frame": 0.0, "hand_r_frame": 0.0, "elbow_l": V(0, 0, -1), "elbow_r": V(0, 0, -1),
                  "palm_l": V(1, 0, 0), "palm_r": V(1, 0, 0), "fist_l": 0.0, "fist_r": 0.0,
                  "clav_l": (0, 8), "clav_r": (0, 8)})
    keys.append((times[4], burst))
    keys.append((times[4] + 0.05, {"hand_l": V(12, -80, 143), "hand_r": V(12, 80, 143)}))
    keys.append((times[4] + 0.32, {"hand_l": V(11, -79, 142), "hand_r": V(11, 79, 142)}))
    keys.append((times[4] + 0.50, dict(rest, pelvis_rot=(370, 2, 0), spine_rot=(-6, 8, 0), head_rot=(-8, -6, 0),
                                       fist_l=1.0, fist_r=1.0, pelvis_pos=V(2, 0, -14))))
    keys.append((length, g(pelvis_rot=(380.0, 0.0, 0.0), foot_l_rot=(370.0, 0.0, 0.0), foot_r_rot=(400.0, 0.0, 0.0))))
    return {"name": "FA_MilDirecciones", "length": length, "contact": times[0], "keys": keys}


# ------------------------------------------------------------------ 10. Remate marcial (puño al suelo)


def remate_marcial():
    """Tras rematar con el Puño plantado: torsión con el puño derecho por encima de la cabeza, cae sobre la rodilla
    derecha y descarga el puño contra el suelo (onda alrededor); se levanta a la guardia."""
    hit = T(0.27)
    return {"name": "FA_RemateMarcial", "length": T(0.71), "contact": hit, "keys": [
        (0.0, GUARD),
        (8 * F, {"pelvis_pos": V(2, 0, -4), "pelvis_rot": (50, -8, 0), "spine_rot": (26, -14, 0), "head_rot": (-46, 12, 0),
                "hand_r": V(4, 20, 204), "hand_r_frame": 1.0, "elbow_r": V(0, 1, 0.4), "palm_r": V(0, -0.2, 1),
                "clav_r": (0, 14), "hand_l": V(38, -18, 120), "hand_l_frame": 1.0}),
        (18 * F, {"pelvis_pos": V(0, 0, -3), "pelvis_rot": (54, -10, 0), "hand_r": V(0, 21, 207), "hand_l": V(40, -18, 118)}),
        (20.5 * F, {"pelvis_pos": V(10, 0, -42), "pelvis_rot": (12, 26, 0), "spine_rot": (0, 14, 0), "head_rot": (-6, -24, 0),
                "hand_r": V(52, 10, 96), "elbow_r": V(-0.4, 1, 0.4), "clav_r": (10, 4),
                "hand_l": V(4, -30, 104), "elbow_l": V(-1, -0.4, -0.3),
                "foot_l": V(38, -13, 8.2), "knee_l": V(1, 0, 0.2),
                "foot_r": V(-38, 15, 8.2), "foot_r_rot": (30, -50, 0), "knee_r": V(0.2, 0.2, -1)}),
        (hit, {"_snap": True, "extend_r": 0.8, "pelvis_pos": V(14, 0, -50), "pelvis_rot": (6, 38, 0), "spine_rot": (0, 24, 0),
               "head_rot": (0, -34, 0), "hand_r": V(64, 8, 10), "elbow_r": V(0, 1, 0.3), "palm_r": V(0, 0, -1),
               "knuckle_r": V(0, 0, -1), "clav_r": (18, 0), "hand_l": V(0, -32, 92),
               "foot_r": V(-42, 15, 8.2), "knee_r": V(0.2, 0.2, -1)}),
        (hit + 0.05, {"hand_r": V(65, 8, 9), "pelvis_pos": V(15, 0, -51)}),
        (hit + 0.24, {"hand_r": V(64, 8, 10), "pelvis_pos": V(14, 0, -50)}),
        (T(0.55), {"extend_r": 0.0, "pelvis_pos": V(8, 0, -24), "pelvis_rot": (14, 14, 0), "spine_rot": (-6, 10, 0),
                   "head_rot": (-8, -10, 0), "hand_r": V(34, 14, 124), "knuckle_r": None, "palm_r": GUARD["palm_r"],
                   "elbow_r": V(-0.3, 0.6, -0.8), "clav_r": (4, 0), "hand_l": V(26, -12, 140),
                   "foot_l": V(26, -12, 8.2), "foot_r": V(-20, 15, 8.2), "foot_r_rot": (40, 0, 0), "knee_r": GUARD["knee_r"]}),
        (T(0.71), GUARD),
    ]}


# ------------------------------------------------------------------ Bloqueo (poses encima de la locomoción)


def bloqueo():
    """Bloqueo normal: antebrazos altos delante de la cara, codos hacia abajo y barbilla recogida."""
    pose = g(pelvis_pos=V(0, 0, -10), head_rot=(-12, 6, 0), hand_l=V(26, -8, 166), hand_r=V(22, 8, 164),
             hand_l_frame=1.0, hand_r_frame=1.0, elbow_l=V(0.6, -0.2, -1), elbow_r=V(0.6, 0.2, -1),
             palm_l=V(-1, 0.3, 0), palm_r=V(-1, -0.3, 0), clav_l=(6, 2), clav_r=(6, 2))
    return {"name": "FA_Bloqueo", "length": 1.0, "contact": 0.0, "keys": [(0.0, pose), (1.0, pose)]}


def bloqueo_endurecido():
    """Cuerpo endurecido: antebrazos cruzados en X delante de la cara, pies más abiertos y pecho fuera. Hombros y cabeza de frente,
    para que la X salga en espejo; la distancia entre los brazos la ajusta el juego (forge/GuardFit.h). Pulgares
    recogidos: el del brazo de atrás queda entre el puño y la cara."""
    pose = g(pelvis_pos=V(0, 0, -16), pelvis_rot=(10, 2, 0), spine_rot=(-10, -4, 0), head_rot=(0, 8, 0),
             hand_l=V(28, 12, 162), hand_r=V(28, -12, 160), hand_l_frame=1.0, hand_r_frame=1.0,
             elbow_l=V(0.4, -1, -0.6), elbow_r=V(0.4, 1, -0.6), palm_l=V(-1, 0, 0), palm_r=V(-1, 0, 0),
             clav_l=(10, 4), clav_r=(10, 4), thumb_l=1.0, thumb_r=1.0, foot_l=V(22, -18, 8.2), foot_r=V(-22, 20, 8.2))
    tense = dict(pose, spine_rot=(-10, -5, 0), clav_l=(11, 5), clav_r=(11, 5))
    return {"name": "FA_BloqueoEndurecido", "length": 1.0, "contact": 0.0,
            "keys": [(0.0, pose), (0.5, tense), (1.0, pose)]}


# ------------------------------------------------------------------ Combo básico Aguja de brújula (20 dic)


def directo_cuerpo():
    """2.º golpe del combo: dobla las rodillas (no la espalda), baja unos 16 cm y pega al estómago con la derecha
    estirada; la izquierda se queda arriba guardando la cara."""
    hit = T(0.10)
    low = {"pelvis_pos": V(10, 0, -24), "pelvis_rot": (-14, 6, 0), "spine_rot": (-26, 20, 0), "head_rot": (36, -22, 0),
           "clav_r": (18, 2), "hand_r": V(76, 4, 112), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.3),
           "palm_r": V(0, 0, -1), "hand_l": V(24, -7, 170), "foot_r": V(-10, 14, 13), "foot_r_rot": (5, -30, 0),
           "foot_l": V(30, -15, 8.2), "foot_l_rot": (0, 0, 0)}
    return {"name": "FA_DirectoCuerpo", "length": T(0.30), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.035, {"pelvis_pos": V(2, 0, -14), "pelvis_rot": (24, 3, 0), "spine_rot": (-6, 18, 0), "head_rot": (-8, -18, 0),
                 "hand_r": V(22, 13, 140), "foot_r_rot": (40, 0, 0), "foot_l": V(20, -13, 14), "foot_l_rot": (5, 10, 0)}),
        (0.075, {"pelvis_pos": V(6, 0, -20), "pelvis_rot": (6, 5, 0), "spine_rot": (-16, 20, 0), "head_rot": (14, -20, 0),
                 "clav_r": (8, 1), "hand_r": V(46, 9, 124), "hand_r_frame": 0.5, "elbow_r": V(-0.05, 0.8, -0.6),
                 "palm_r": V(0, -0.6, -0.7), "foot_r": V(-13, 14, 10), "foot_r_rot": (22, -12, 0),
                 "foot_l": V(27, -14, 10), "foot_l_rot": (0, 4, 0)}),
        (hit, dict(low, _snap=True, extend_r=1.0)),
        (hit + 0.033, {"hand_r": V(78, 4, 111), "pelvis_pos": V(11, 0, -24.5)}),
        (hit + 0.08, {"extend_r": 0.0, "hand_r": V(66, 5, 116), "clav_r": (14, 1), "foot_r": V(-7, 14, 8.2),
                      "foot_r_rot": (30, 0, 0)}),
        (T(0.18), {"pelvis_pos": V(6, 0, -18), "pelvis_rot": (2, 4, 0), "spine_rot": (-18, 17, 0), "head_rot": (14, -16, 0),
                   "clav_r": (9, 1), "hand_r": V(44, 8, 136), "hand_r_frame": 0.5, "elbow_r": V(-0.05, 0.7, -0.8),
                   "palm_r": V(0, -0.6, -0.7), "foot_l": V(24, -13, 11), "foot_r": V(-8, 14, 8.2)}),
        (T(0.24), {"pelvis_pos": V(3, 0, -11), "pelvis_rot": (14, 1, 0), "spine_rot": (-10, 15, 0), "head_rot": (-4, -12, 0),
                   "clav_r": (4, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "hand_l": GUARD["hand_l"], "foot_r": V(-15, 14, 9), "foot_r_rot": (35, -5, 0),
                   "foot_l": GUARD["foot_l"]}),
        (T(0.30), GUARD),
    ]}


def directo_diagonal():
    """Remate del combo: vuelve a bajar con el puño derecho a la altura de las costillas y explota hacia arriba y
    adelante; el brazo sale recto en diagonal (unos 30°, no vertical como el uppercut) y acaba de puntillas."""
    hit = T(0.19)
    return {"name": "FA_DirectoDiagonal", "length": T(0.59), "contact": hit, "keys": [
        (0.0, GUARD),
        (T(0.06), {"pelvis_pos": V(2, 0, -18), "pelvis_rot": (30, 3, 0), "spine_rot": (4, 20, 0), "head_rot": (-22, -18, 0),
                   "hand_r": V(10, 18, 118), "elbow_r": V(-1, 0.4, -0.4), "palm_r": V(0, -1, 0.2),
                   "hand_l": V(30, -8, 152), "foot_r_rot": (30, 0, 0)}),
        (T(0.13), {"pelvis_pos": V(4, 0, -22), "pelvis_rot": (34, 4, 0), "spine_rot": (8, 22, 0), "head_rot": (-28, -20, 0),
                   "hand_r": V(6, 20, 112), "foot_r": V(-17, 14, 8.2), "foot_r_rot": (40, 0, 0),
                   "foot_l": V(20, -12, 13), "foot_l_rot": (0, 10, 0)}),
        (T(0.16), {"pelvis_pos": V(8, 0, -14), "pelvis_rot": (10, 0, 0), "spine_rot": (-12, 10, 0), "head_rot": (2, -10, 0),
                   "clav_r": (8, 4), "hand_r": V(40, 10, 138), "hand_r_frame": 0.5, "elbow_r": V(-0.2, 0.8, -0.7),
                   "palm_r": V(0, -0.4, -0.8), "foot_r": V(-14, 14, 14), "foot_r_rot": (20, -24, 0),
                   "foot_l": V(27, -12, 8.2), "foot_l_rot": (0, 0, 0)}),
        (hit, {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(16, 0, -2), "pelvis_rot": (-16, -2, 0),
               "spine_rot": (-28, -2, 0), "head_rot": (38, 0, 0), "clav_r": (20, 8), "hand_r": V(86, 4, 172),
               "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.6), "palm_r": V(0, 0, -1), "hand_l": V(24, -6, 150),
               "foot_r": V(-7, 13, 18), "foot_r_rot": (5, -45, 0), "foot_l": V(28, -12, 8.2)}),
        (hit + 0.04, {"hand_r": V(72, 4, 174), "pelvis_pos": V(12, 0, -1)}),
        (hit + 0.12, {"extend_r": 0.0, "hand_r": V(60, 6, 170), "clav_r": (12, 4), "pelvis_pos": V(10, 0, -3),
                      "foot_r": V(-4, 14, 10), "foot_r_rot": (20, -10, 0)}),
        (T(0.40), {"pelvis_pos": V(6, 0, -6), "pelvis_rot": (2, 1, 0), "spine_rot": (-16, 8, 0), "head_rot": (12, -8, 0),
                   "clav_r": (6, 1), "hand_r": V(40, 9, 156), "hand_r_frame": 0.5, "elbow_r": V(-0.05, 0.7, -0.8),
                   "palm_r": V(0, -0.6, -0.7), "foot_r": V(-4, 14, 8.2), "foot_r_rot": (35, 0, 0),
                   "foot_l": V(24, -12, 11)}),
        (T(0.50), {"pelvis_pos": V(2, 0, -7), "pelvis_rot": (16, 0, 0), "spine_rot": (-10, 13, 0), "head_rot": (-8, -11, 0),
                   "clav_r": (0, 0), "hand_r": V(24, 11, 157), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "hand_l": GUARD["hand_l"], "foot_r": V(-13, 14, 12),
                   "foot_r_rot": (38, -6, 0), "foot_l": GUARD["foot_l"]}),
        (T(0.59), GUARD),
    ]}


ALL = [embestida_avance, embestida, golpe_al_aire, lectura_postura, lectura_contra, rafaga_bucle, rafaga_remate,
       hacha_invertida, doble_palma, mil_direcciones, remate_marcial, bloqueo, bloqueo_endurecido,
       directo_cuerpo, directo_diagonal]


# ------------------------------------------------------------------ Juego de pies del combo (20 dic, v2)
# Pasos de verdad con movimiento raíz: el pie que se mueve despega entero (talón y punta a la vez) 6–8 cm, viaja y
# apoya; el pie apoyado se queda clavado en el suelo del mundo; la raíz (el personaje) avanza con los pasos.
# Cada animación acaba en guardia desplazada lo que avanzó, para enlazar con la siguiente.
# Maquetas: animaciones/golpeador/15_juego_de_pies_combo.png y 16_juego_de_pies_huellas.png.
FOOT_KEYS = ("foot_l", "foot_r", "foot_l_rot", "foot_r_rot", "root_pos")
GL, GR = GUARD["foot_l"], GUARD["foot_r"]
L_ROT, R_ROT = GUARD["foot_l_rot"], GUARD["foot_r_rot"]


def _f(v, fwd=0.0, right=0.0, up=0.0):
    """Pie de la guardia desplazado (adelante, derecha) y con el tobillo a la altura up (0 = la de la guardia)."""
    return (v[0] - right, v[1] + fwd, v[2] + up)


def _r(d):
    return V(d, 0, 0)


def _plan(*keys):
    out = []
    for t, k in keys:
        out.append((t, k))
    return out


STEP_PLANS = {
    # Jab: paso y arrastre. Sale el delantero (+14 cm) y apoya con el puño; luego el de atrás despega y llega.
    "FA_Jab": (14, _plan(
        (0.0, {"foot_l": GL, "foot_r": GR, "foot_l_rot": L_ROT, "foot_r_rot": R_ROT, "root_pos": _r(0)}),
        (0.03, {"foot_l": _f(GL, 2, 0, 5), "foot_l_rot": (10, 3, 0), "foot_r": _f(GR, 0, 0, 2.5),
                "foot_r_rot": (40, -14, 0), "root_pos": _r(2)}),
        (0.085, {"foot_l": _f(GL, 9, 0, 7), "foot_l_rot": (10, 2, 0), "root_pos": _r(8)}),
        (T(0.10), {"foot_l": _f(GL, 14), "foot_l_rot": L_ROT, "root_pos": _r(14)}),
        (T(0.10) + 0.025, {"foot_r": _f(GR, 5, 0, 6), "foot_r_rot": (40, -3, 0)}),
        (T(0.10) + 0.065, {"foot_r": _f(GR, 14, 0, 1.2), "foot_r_rot": (40, -10, 0)}),
        (T(0.28), {"foot_r": _f(GR, 14), "foot_r_rot": R_ROT}),
    )),
    # Directo al cuerpo: paso de entrada largo y algo abierto; el de atrás gira sobre la bola (talón afuera) y, tras
    # el golpe, se arrastra para recuperar la base.
    "FA_DirectoCuerpo": (12, _plan(
        (0.0, {"foot_l": GL, "foot_r": GR, "foot_l_rot": L_ROT, "foot_r_rot": R_ROT, "root_pos": _r(0)}),
        (0.035, {"foot_l": _f(GL, 3, -1, 6), "foot_l_rot": (5, 5, 0), "foot_r": _f(GR, 0, 0, 3),
                 "foot_r_rot": (40, -18, 0), "root_pos": _r(2)}),
        (0.09, {"foot_l": _f(GL, 9, -3, 7), "root_pos": _r(7)}),
        (T(0.10), {"foot_l": _f(GL, 12, -3), "foot_l_rot": (0, 0, 0), "foot_r": _f(GR, 0, 0, 5),
                   "foot_r_rot": (10, -32, 0), "root_pos": _r(11)}),
        (T(0.10) + 0.03, {"foot_r": _f(GR, 5, 0, 6), "foot_r_rot": (30, -4, 0), "root_pos": _r(12)}),
        (T(0.10) + 0.07, {"foot_r": _f(GR, 12, 0, 1.2), "foot_r_rot": (40, -10, 0)}),
        (T(0.30), {"foot_l": _f(GL, 12), "foot_l_rot": L_ROT, "foot_r": _f(GR, 12), "foot_r_rot": R_ROT}),
    )),
    # Gancho: sin paso. El delantero gira sobre la punta (talón afuera 45°) y el de atrás apoya plano: el peso pasa
    # atrás.
    "FA_Gancho": (0, _plan(
        (0.0, {"foot_l": GL, "foot_r": GR, "foot_l_rot": L_ROT, "foot_r_rot": R_ROT, "root_pos": _r(0)}),
        (0.09, {"foot_l": GL, "foot_l_rot": L_ROT, "foot_r": GR, "foot_r_rot": R_ROT}),
        (T(0.14), {"foot_l": _f(GL, 0, 0, 2), "foot_l_rot": (55, -14, 0), "foot_r": _f(GR, -1), "foot_r_rot": (36, 0, 0)}),
        (T(0.14) + 0.08, {"foot_l": _f(GL, 0, 0, 1.5), "foot_l_rot": (50, -10, 0)}),
        (T(0.30), {"foot_l": GL, "foot_l_rot": L_ROT, "foot_r": GR, "foot_r_rot": R_ROT}),
    )),
    # Directo diagonal: carga en la pierna de atrás (plana) mientras el delantero da un paso corto; al soltar, la de
    # atrás empuja de puntillas girando sobre la bola y luego despega entera para recolocar la guardia.
    "FA_DirectoDiagonal": (11, _plan(
        (0.0, {"foot_l": GL, "foot_r": GR, "foot_l_rot": L_ROT, "foot_r_rot": R_ROT, "root_pos": _r(0)}),
        (T(0.06), {"foot_l": _f(GL, 2, 0, 5), "foot_l_rot": (10, 4, 0), "foot_r": GR, "foot_r_rot": (40, 0, 0),
                   "root_pos": _r(0)}),
        (T(0.13), {"foot_l": _f(GL, 8, 0, 7), "root_pos": _r(4)}),
        (T(0.16), {"foot_l": _f(GL, 11), "foot_l_rot": L_ROT, "root_pos": _r(8)}),
        (T(0.19), {"foot_r": _f(GR, 5), "foot_r_rot": (10, -45, 0), "root_pos": _r(11)}),
        (T(0.19) + 0.04, {"foot_r": _f(GR, 5), "foot_r_rot": (10, -45, 0)}),  # Sigue empujando justo tras el contacto
        (T(0.19) + 0.09, {"foot_r": _f(GR, 5, 0, 6), "foot_r_rot": (30, -5, 0)}),
        (T(0.19) + 0.15, {"foot_r": _f(GR, 11, 0, 1.2), "foot_r_rot": (40, -8, 0)}),
        (T(0.50), {"foot_r": _f(GR, 11), "foot_r_rot": R_ROT}),
    )),
}


def apply_steps(anim):
    """Sustituye los pies y la raíz de una animación por su plan de pasos (STEP_PLANS) y activa el movimiento raíz."""
    entry = STEP_PLANS.get(anim["name"])
    if not entry:
        return anim
    from forge_pose import sample
    _, plan = entry
    base = [(t, {n: v for n, v in k.items() if n not in FOOT_KEYS}) for t, k in anim["keys"]]
    times = sorted(set(t for t, _ in base) | set(t for t, _ in plan if t <= anim["length"]))
    by_time = dict(base)
    keys = []
    for t in times:
        if t in by_time:
            k = dict(by_time[t])
        else:
            k = {n: v for n, v in sample(base, t).items() if n not in FOOT_KEYS}
        feet = sample(plan, t)
        k.update({n: feet[n] for n in FOOT_KEYS})
        keys.append((t, k))
    out = dict(anim)
    out["keys"] = keys
    out["root_motion"] = True
    return out
