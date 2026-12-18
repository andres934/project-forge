"""Animaciones de combate a puños de Project Forge, diseñadas a mano por claves (sin assets de terceros).

Cada animación es {nombre, length (s), contact (s), keys: [(tiempo, parámetros)]} con los parámetros de
forge_pose.DEFAULTS. Los tiempos siguen a los golpes del núcleo (Source/ForgeCore/Private/Combat.cpp y
Abilities.cpp) multiplicados por AttackTimeScale (1.4), para que el juego las reproduzca casi a velocidad 1 y el
impacto caiga en el fotograma de contacto. Guardia ortodoxa: pie y mano izquierdos delante.

Alcances (las hitboxes siguen a manos y pies): el personaje se planta a 0.75 × alcance del enemigo y la cápsula del
enemigo mide 40 cm de radio, así que en el contacto la muñeca (o el tobillo) tiene que llegar bastante adelante:
jab ≈ 62 cm, directo y gancho ≈ 70, uppercut y cargado ≈ 84, palma y ráfaga ≈ 77, patada giratoria ≈ 100.
"""
from forge_pose import V

TIME_SCALE = 1.4


def T(seconds):
    """Segundos del núcleo → segundos de animación."""
    return seconds * TIME_SCALE


# ------------------------------------------------------------------ Guardia

GUARD = {
    "pelvis_pos": V(0, 0, -7),
    "pelvis_rot": (20.0, 0.0, 0.0),
    "spine_rot": (-8.0, 15.0, 0.0),
    "head_rot": (-12.0, -12.0, 0.0),
    "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0),
    "hand_l": V(28, -9, 157), "hand_r": V(22, 11, 159),
    "hand_l_frame": 0.0, "hand_r_frame": 0.0,
    "elbow_l": V(-0.1, -0.4, -1), "elbow_r": V(-0.1, 0.4, -1),
    "palm_l": V(0, 1, 0), "palm_r": V(0, -1, 0),
    "knuckle_l": None, "knuckle_r": None,
    "fist_l": 1.0, "fist_r": 1.0,
    "foot_l": V(14, -12, 8.2), "foot_r": V(-16, 14, 8.2),
    "foot_l_frame": 0.0, "foot_r_frame": 0.0,
    "foot_l_rot": (10.0, 0.0, 0.0), "foot_r_rot": (40.0, 0.0, 0.0),
    "knee_l": V(1, 0.1, 0), "knee_r": V(1, 0.4, 0),
}


def g(**changes):
    """Guardia con cambios."""
    d = dict(GUARD)
    d.update(changes)
    return d


# ------------------------------------------------------------------ Combo: jab, directo, gancho, patada giratoria


def jab():
    # Puñetazo rápido: windup 0.10, recuperación 0.18.
    hit = T(0.10)
    return {"name": "FA_Jab", "length": T(0.28), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.05, {"hand_l": V(38, -8, 150), "pelvis_rot": (24, 0, 0), "foot_l": V(18, -12, 12)}),
        (hit, {"pelvis_pos": V(10, 0, -8), "pelvis_rot": (30, 3, 0), "spine_rot": (4, 10, 0), "head_rot": (-34, -8, 0),
               "clav_l": (16, 2), "hand_l": V(68, -3, 146), "hand_l_frame": 1.0, "elbow_l": V(0, -1, -0.4),
               "palm_l": V(0, 0, -1), "foot_l": V(24, -12, 8.2), "foot_r": V(-13, 14, 8.2)}),
        (hit + 0.06, {"hand_l": V(62, -4, 147)}),
        (T(0.22), {"pelvis_pos": V(3, 0, -7), "pelvis_rot": (22, 0, 0), "spine_rot": (-6, 8, 0), "head_rot": (-16, -6, 0),
                   "clav_l": (4, 0), "hand_l": V(32, -9, 150), "hand_l_frame": 0.0, "elbow_l": GUARD["elbow_l"],
                   "palm_l": GUARD["palm_l"], "foot_l": V(16, -12, 8.2), "foot_r": V(-15, 14, 8.2)}),
        (T(0.28), GUARD),
    ]}


def cross_punch():
    # Directo de derecha: la cadera y el hombro derecho giran hacia delante y el talón de atrás se levanta.
    hit = T(0.10)
    return {"name": "FA_Directo", "length": T(0.30), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.06, {"pelvis_rot": (14, 2, 0), "spine_rot": (-14, 10, 0), "hand_r": V(30, 10, 151)}),
        (hit, {"pelvis_pos": V(9, 0, -9), "pelvis_rot": (-14, 4, 0), "spine_rot": (-26, 12, 0), "head_rot": (36, -10, 0),
               "clav_r": (18, 2), "hand_r": V(74, 3, 147), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.4),
               "palm_r": V(0, 0, -1), "hand_l": V(26, -6, 152),
               "foot_r": V(-12, 13, 13), "foot_r_rot": (5, -28, 0), "foot_l": V(16, -12, 8.2)}),
        (hit + 0.06, {"hand_r": V(68, 4, 148)}),
        (T(0.24), {"pelvis_pos": V(3, 0, -7), "pelvis_rot": (14, 1, 0), "spine_rot": (-10, 9, 0), "head_rot": (-4, -6, 0),
                   "clav_r": (4, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "hand_l": GUARD["hand_l"],
                   "foot_r": V(-15, 14, 9), "foot_r_rot": (35, -5, 0), "foot_l": GUARD["foot_l"]}),
        (T(0.30), GUARD),
    ]}


def hook():
    # Gancho de izquierda: el codo sube a la altura del hombro y el puño cruza en horizontal con el giro del cuerpo.
    hit = T(0.14)
    return {"name": "FA_Gancho", "length": T(0.38), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.08, {"pelvis_rot": (6, 2, 0), "spine_rot": (-16, 8, -4), "head_rot": (8, -6, 0),
                "hand_l": V(30, -34, 148), "elbow_l": V(-0.3, -1, 0.5), "palm_l": V(0, 0.3, -1),
                "foot_l": V(14, -12, 8.2), "foot_l_rot": (0, 0, 0)}),
        (hit, {"pelvis_pos": V(15, 0, -10), "pelvis_rot": (34, 5, 0), "spine_rot": (22, 14, 4), "head_rot": (-50, -14, 0),
               "clav_l": (16, 8), "hand_l": V(71, 2, 150), "hand_l_frame": 1.0, "elbow_l": V(0.1, -1, 0.6),
               "palm_l": V(0, 0, -1), "foot_l_rot": (30, 0, 0), "foot_r": V(-14, 14, 10), "foot_r_rot": (50, -12, 0)}),
        (hit + 0.07, {"hand_l": V(58, 14, 150), "pelvis_rot": (40, 3, 0), "spine_rot": (26, 8, 4), "head_rot": (-56, -8, 0)}),
        (T(0.30), {"pelvis_pos": V(3, 0, -7), "pelvis_rot": (22, 1, 0), "spine_rot": (-4, 8, 0), "head_rot": (-16, -6, 0),
                   "clav_l": (2, 0), "hand_l": V(32, -10, 150), "hand_l_frame": 0.0, "elbow_l": GUARD["elbow_l"],
                   "palm_l": GUARD["palm_l"], "foot_l_rot": GUARD["foot_l_rot"], "foot_r": GUARD["foot_r"],
                   "foot_r_rot": GUARD["foot_r_rot"]}),
        (T(0.38), GUARD),
    ]}


def spin_kick():
    """Patada giratoria de talón con la pierna derecha: una vuelta completa a la derecha pivotando sobre el pie
    izquierdo. La pierna sale extendida por el costado derecho y el talón barre por delante cuando el cuerpo lleva
    270°, a la altura del pecho del enemigo; luego recoge la pierna, aterriza y vuelve a la guardia."""
    hit = T(0.22)
    end = T(0.62)
    # La pierna que patea va en el marco de la pelvis (gira con el cuerpo): coordenadas como de pie en referencia.
    return {"name": "FA_PatadaGiratoria", "length": end, "contact": hit, "keys": [
        (0.0, GUARD),
        # Arranque: el peso pasa al pie de delante, el cuerpo empieza a girar y la cabeza se adelanta al giro.
        (0.09, {"pelvis_pos": V(6, -2, -10), "pelvis_rot": (95, 4, -4), "spine_rot": (10, 10, -4), "head_rot": (40, -4, 0),
                "foot_l": V(16, -6, 8.2), "foot_l_rot": (80, 0, 0),
                "foot_r": V(-4, 20, 30), "foot_r_frame": 0.6, "foot_r_rot": (0, 0, -30), "knee_r": V(1, 0.5, 0),
                "hand_l": V(26, -16, 146), "hand_r": V(20, 16, 146)}),
        # De espaldas al objetivo: la pierna derecha se abre y sube por el costado.
        (0.19, {"pelvis_pos": V(15, -2, -7), "pelvis_rot": (195, 2, -12), "spine_rot": (8, 6, -10), "head_rot": (60, -2, 0),
                "foot_l": V(21, -4, 8.2), "foot_l_rot": (175, 0, 0),
                "foot_r": V(-22, 78, 82), "foot_r_frame": 1.0, "foot_r_rot": (0, 10, -80), "knee_r": V(1, 0, 0.2),
                "hand_l": V(22, -24, 140), "hand_r": V(18, 18, 144)}),
        # Contacto (270°): el costado derecho mira al objetivo y el talón pasa por delante, pierna casi recta.
        (hit, {"pelvis_pos": V(26, -1, -6), "pelvis_rot": (270, 0, -14), "spine_rot": (6, 4, -12), "head_rot": (56, -4, 0),
               "foot_l": V(29, -3, 8.2), "foot_l_rot": (245, 0, 0),
               "foot_r": V(4, 100, 97), "foot_r_frame": 1.0, "foot_r_rot": (0, 15, -85), "knee_r": V(1, 0, 0.2),
               "hand_l": V(22, -26, 140), "hand_r": V(16, 16, 146)}),
        # Enganche: el talón sigue barriendo y la rodilla se dobla.
        (T(0.30), {"pelvis_pos": V(20, -1, -7), "pelvis_rot": (325, 2, -10), "spine_rot": (4, 6, -8), "head_rot": (28, -4, 0),
                   "foot_l": V(25, -4, 8.2), "foot_l_rot": (300, 0, 0),
                   "foot_r": V(-30, 62, 72), "foot_r_frame": 1.0, "foot_r_rot": (0, 0, -60), "knee_r": V(1, 0, -0.2)}),
        # Recoge la pierna y aterriza detrás, ya con la vuelta completa.
        (T(0.40), {"pelvis_pos": V(13, 0, -9), "pelvis_rot": (365, 2, -3), "spine_rot": (-4, 8, -2), "head_rot": (-6, -6, 0),
                   "foot_l": V(22, -10, 8.2), "foot_l_rot": (345, 0, 0),
                   "foot_r": V(-12, 18, 22), "foot_r_frame": 0.3, "foot_r_rot": (30, 0, -10), "knee_r": V(1, 0.4, 0),
                   "hand_l": V(28, -12, 148), "hand_r": V(22, 12, 150)}),
        (T(0.50), {"pelvis_pos": V(3, 0, -8), "pelvis_rot": (378, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-12, -6, 0),
                   "foot_l": V(14, -12, 8.2), "foot_l_rot": (365, 0, 0),
                   "foot_r": V(-16, 14, 8.2), "foot_r_frame": 0.0, "foot_r_rot": (40, 0, 0), "knee_r": GUARD["knee_r"],
                   "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"]}),
        (end, g(pelvis_rot=(380.0, 0.0, 0.0), foot_l_rot=(370.0, 0.0, 0.0))),
    ]}


# ------------------------------------------------------------------ Contraataque y cargado


def uppercut():
    # Uppercut de derecha tras esquiva perfecta: se agacha, carga la cadera y sube el puño con la palma hacia sí.
    hit = T(0.20)
    return {"name": "FA_Uppercut", "length": T(0.55), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.12, {"pelvis_pos": V(8, 2, -20), "pelvis_rot": (30, 10, 8), "spine_rot": (-4, 16, 10), "head_rot": (-24, -14, -6),
                "hand_r": V(36, 14, 112), "elbow_r": V(-0.6, 0.3, -1), "palm_r": V(0, -0.6, 1),
                "foot_r": V(-14, 15, 8.2)}),
        (hit, {"pelvis_pos": V(32, 0, -8), "pelvis_rot": (-12, 6, -4), "spine_rot": (-26, 16, -6), "head_rot": (38, -8, 0),
               "clav_r": (20, 10), "hand_r": V(84, 3, 158), "hand_r_frame": 1.0, "elbow_r": V(-0.2, 0.3, -1),
               "palm_r": V(-1, 0, 0.3), "knuckle_r": V(0.3, 0, 1),
               "foot_l": V(36, -12, 8.2), "foot_r": V(2, 14, 14), "foot_r_rot": (10, -30, 0)}),
        (hit + 0.08, {"hand_r": V(78, 4, 168), "spine_rot": (-26, 8, -6), "head_rot": (38, -2, 0)}),
        (T(0.45), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-8, -6, 0),
                   "clav_r": (2, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "knuckle_r": None, "foot_l": V(16, -12, 8.2),
                   "foot_r": GUARD["foot_r"], "foot_r_rot": GUARD["foot_r_rot"]}),
        (T(0.55), GUARD),
    ]}


def charged_punch():
    # Puñetazo cargado: empieza ya cargado (el jugador ha mantenido el botón) y descarga un directo enorme con zancada.
    hit = T(0.08)
    coiled = g(pelvis_pos=V(-6, 0, -12), pelvis_rot=(40.0, -2.0, 0.0), spine_rot=(10.0, 2.0, 4.0), head_rot=(-48.0, -6.0, 0.0),
               hand_r=V(-6, 20, 146), elbow_r=V(-1, 0.6, -0.6), clav_r=(-14.0, 4.0),
               hand_l=V(40, -6, 148), foot_l=V(18, -12, 8.2))
    return {"name": "FA_PunetazoCargado", "length": T(0.53), "contact": hit, "keys": [
        (0.0, coiled),
        (hit, {"pelvis_pos": V(26, 0, -12), "pelvis_rot": (-18, 8, 0), "spine_rot": (-28, 16, 0), "head_rot": (44, -16, 0),
               "clav_r": (22, 2), "hand_r": V(88, 2, 144), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.4),
               "palm_r": V(0, 0, -1), "hand_l": V(18, -6, 140),
               "foot_l": V(34, -12, 8.2), "foot_r": V(-6, 14, 12), "foot_r_rot": (5, -30, 0)}),
        (hit + 0.12, {"hand_r": V(82, 3, 145), "pelvis_pos": V(26, 0, -13)}),
        (T(0.40), {"pelvis_pos": V(8, 0, -8), "pelvis_rot": (14, 2, 0), "spine_rot": (-10, 9, 0), "head_rot": (-4, -6, 0),
                   "clav_r": (2, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "hand_l": GUARD["hand_l"],
                   "foot_l": V(18, -12, 8.2), "foot_r": V(-14, 14, 9), "foot_r_rot": (35, -5, 0)}),
        (T(0.53), GUARD),
    ]}


# ------------------------------------------------------------------ Habilidades


def palm_strike():
    # Golpe de palma: la mano derecha se recoge a la cadera y sale abierta, dedos arriba, con la izquierda atrás.
    hit = T(0.22)
    return {"name": "FA_GolpePalma", "length": T(0.57), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.16, {"pelvis_pos": V(0, 0, -16), "pelvis_rot": (35, 0, 0), "spine_rot": (0, 4, 0), "head_rot": (-35, -4, 0),
                "hand_r": V(-2, 16, 108), "elbow_r": V(-1, 0.3, -0.3), "palm_r": V(0, -1, 0.6), "fist_r": 0.3,
                "hand_l": V(36, -6, 140), "foot_l": V(20, -14, 8.2)}),
        (hit, {"pelvis_pos": V(26, 0, -15), "pelvis_rot": (-15, 6, 0), "spine_rot": (-22, 14, 0), "head_rot": (35, -6, 0),
               "clav_r": (20, 0), "hand_r": V(82, 0, 134), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.5),
               "palm_r": V(1, 0, 0), "knuckle_r": V(0, 0, 1), "fist_r": 0.0,
               "hand_l": V(0, -16, 108), "elbow_l": V(-1, -0.3, -0.3), "palm_l": V(0, 1, 0.6),
               "foot_l": V(36, -16, 8.2), "foot_r": V(-4, 16, 8.2), "foot_r_rot": (20, 0, 0)}),
        (hit + 0.12, {"hand_r": V(76, 0, 134)}),
        (T(0.47), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-8, -6, 0),
                   "clav_r": (0, 0), "hand_r": GUARD["hand_r"], "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "knuckle_r": None, "fist_r": 1.0, "hand_l": GUARD["hand_l"],
                   "elbow_l": GUARD["elbow_l"], "palm_l": GUARD["palm_l"], "foot_l": V(16, -12, 8.2),
                   "foot_r": GUARD["foot_r"], "foot_r_rot": GUARD["foot_r_rot"]}),
        (T(0.57), GUARD),
    ]}


def ki_wave():
    # Onda de ki: junta las dos manos abiertas junto a la cadera derecha y las empuja de golpe hacia delante.
    hit = T(0.18)
    both = {"fist_l": 0.0, "fist_r": 0.0}
    return {"name": "FA_OndaKi", "length": T(0.48), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.15, dict(both, pelvis_pos=V(-4, 0, -16), pelvis_rot=(45, 0, 0), spine_rot=(10, 2, 6), head_rot=(-55, -4, 0),
                    hand_l=V(4, 6, 112), hand_r=V(-2, 18, 110), elbow_l=V(-0.6, -0.4, -1), elbow_r=V(-1, 0.5, -0.4),
                    palm_l=V(0, 1, 0), palm_r=V(0, -1, 0), clav_l=(10, 0), foot_l=V(20, -14, 8.2))),
        (hit, dict(both, pelvis_pos=V(16, 0, -14), pelvis_rot=(0, 4, 0), spine_rot=(0, 8, 0), head_rot=(0, -6, 0),
                   hand_l=V(64, -5, 134), hand_r=V(64, 5, 134), hand_l_frame=1.0, hand_r_frame=1.0,
                   elbow_l=V(0, -1, -0.6), elbow_r=V(0, 1, -0.6),
                   palm_l=V(1, 0, 0), palm_r=V(1, 0, 0), knuckle_l=V(0, -0.4, 1), knuckle_r=V(0, 0.4, 1),
                   clav_l=(16, 0), clav_r=(16, 0), foot_l=V(30, -14, 8.2), foot_r=V(-12, 16, 8.2))),
        (hit + 0.12, dict(both, hand_l=V(62, -6, 136), hand_r=V(62, 6, 136))),
        (T(0.40), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-8, -6, 0),
                   "clav_l": (0, 0), "clav_r": (0, 0), "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"],
                   "hand_l_frame": 0.0, "hand_r_frame": 0.0, "elbow_l": GUARD["elbow_l"], "elbow_r": GUARD["elbow_r"],
                   "palm_l": GUARD["palm_l"], "palm_r": GUARD["palm_r"], "knuckle_l": None, "knuckle_r": None,
                   "fist_l": 1.0, "fist_r": 1.0, "foot_l": V(16, -12, 8.2), "foot_r": GUARD["foot_r"]}),
        (T(0.48), GUARD),
    ]}


def _flurry(name, windup, hits, interval, recovery, spin=0.0, reach=80.0):
    """Ráfaga alternando izquierda y derecha; con spin > 0 el cuerpo da esa vuelta (grados) durante los golpes."""
    length = T(windup + (hits - 1) * interval + recovery)
    first = T(windup)
    step = T(interval)
    keys = [(0.0, GUARD),
            (first * 0.6, {"pelvis_pos": V(6, 0, -12), "pelvis_rot": (20, 4, 0), "spine_rot": (-8, 12, 0),
                           "head_rot": (-12, -8, 0), "foot_l": V(22, -13, 8.2), "foot_r": V(-12, 15, 8.2)})]
    for i in range(hits):
        t = first + i * step
        left = i % 2 == 0
        yaw = 20 + spin * (i / max(1, hits - 1))
        twist = 10 if left else -10
        h, o = ("l", "r") if left else ("r", "l")
        side = -1 if left else 1
        k = {"pelvis_pos": V(18, 0, -12), "pelvis_rot": (yaw + twist, 6, 0), "spine_rot": (twist - 8, 16, 0),
             "head_rot": (-twist - 12, -8, 0),
             "hand_" + h: V(reach, side * 3, 144 + (i % 3) * 3), "hand_%s_frame" % h: 0.0 if spin else 1.0,
             "palm_" + h: V(0, 0, -1), "elbow_" + h: V(0, side, -0.4), "clav_" + h: (14, 2),
             "hand_" + o: GUARD["hand_" + o], "hand_%s_frame" % o: 0.0, "palm_" + o: GUARD["palm_" + o],
             "elbow_" + o: GUARD["elbow_" + o], "clav_" + o: (0, 0),
             "foot_l": V(27, -13, 8.2), "foot_r": V(-8, 15, 8.2),
             "foot_l_rot": (10 + spin * (i / max(1, hits - 1)), 0, 0), "foot_r_rot": (40 + spin * (i / max(1, hits - 1)), 0, 0)}
        if spin:
            # Girando, los golpes salen hacia delante del pecho.
            k["hand_" + h] = V(reach - 10, side * 6, 146 + (i % 3) * 3)
            if spin and i >= hits // 2:
                k["foot_l"] = V(22, -13, 8.2)
        keys.append((t, k))
    end_yaw = 20 + spin
    keys.append((first + (hits - 1) * step + T(recovery) * 0.6,
                 {"pelvis_pos": V(4, 0, -8), "pelvis_rot": (end_yaw, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-12, -6, 0),
                  "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"], "hand_l_frame": 0.0, "hand_r_frame": 0.0,
                  "palm_l": GUARD["palm_l"], "palm_r": GUARD["palm_r"], "elbow_l": GUARD["elbow_l"],
                  "elbow_r": GUARD["elbow_r"], "clav_l": (0, 0), "clav_r": (0, 0),
                  "foot_l": GUARD["foot_l"], "foot_r": GUARD["foot_r"],
                  "foot_l_rot": (10 + spin, 0, 0), "foot_r_rot": (40 + spin, 0, 0)}))
    keys.append((length, g(pelvis_rot=(end_yaw, 0.0, 0.0), foot_l_rot=(10 + spin, 0.0, 0.0), foot_r_rot=(40 + spin, 0.0, 0.0))))
    return {"name": name, "length": length, "contact": first, "keys": keys}


def barrage():
    # Lluvia de puños: 8 golpes cada 0.08 s tras 0.12 s de preparación.
    return _flurry("FA_LluviaPunos", 0.12, 8, 0.08, 0.35)


def storm():
    # Tormenta de mil golpes (definitiva): 16 golpes en área mientras el cuerpo da una vuelta completa.
    return _flurry("FA_TormentaGolpes", 0.25, 16, 0.07, 0.60, spin=360.0, reach=70.0)


def rising_kick():
    # Patada ascendente: la pierna derecha sube recta desde atrás hasta lo alto por delante y lanza al enemigo.
    hit = T(0.16)
    return {"name": "FA_PatadaAscendente", "length": T(0.46), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.10, {"pelvis_pos": V(4, 0, -9), "pelvis_rot": (8, -2, 0), "spine_rot": (-4, 6, 0), "head_rot": (-4, -6, 0),
                "foot_r": V(-4, 12, 30), "foot_r_rot": (20, -30, 0), "knee_r": V(1, 0.2, 0), "foot_l": V(16, -10, 8.2)}),
        (hit, {"pelvis_pos": V(8, 0, -6), "pelvis_rot": (0, -14, 0), "spine_rot": (0, -6, 0), "head_rot": (0, 12, 0),
               "foot_r": V(84, 6, 128), "foot_r_rot": (0, 60, 0), "knee_r": V(0, 0, 1),
               "foot_l": V(16, -9, 8.2), "foot_l_rot": (5, 0, 0),
               "hand_l": V(24, -20, 140), "hand_r": V(10, 22, 136)}),
        (hit + 0.08, {"foot_r": V(74, 6, 150), "foot_r_rot": (0, 70, 0)}),
        (T(0.36), {"pelvis_pos": V(4, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-6, 8, 0), "head_rot": (-10, -6, 0),
                   "foot_r": V(-12, 14, 14), "foot_r_rot": (35, -5, 0), "knee_r": GUARD["knee_r"],
                   "foot_l": GUARD["foot_l"], "foot_l_rot": GUARD["foot_l_rot"],
                   "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"]}),
        (T(0.46), GUARD),
    ]}


# ------------------------------------------------------------------ Esquivas (dash) por dirección


def _dash(name, lean, pelvis, foot_l, foot_r, foot_l_rot, foot_r_rot, hands=None):
    """Dash corto en guardia: impulso, deslizamiento agachado inclinado hacia donde va y vuelta a la guardia.
    La cápsula la mueve el código (DashDistance en DashDuration); la animación se ajusta a esa duración."""
    slide = {"pelvis_pos": pelvis, "pelvis_rot": lean[0], "spine_rot": lean[1], "head_rot": lean[2],
             "foot_l": foot_l, "foot_r": foot_r, "foot_l_rot": foot_l_rot, "foot_r_rot": foot_r_rot}
    if hands:
        slide.update(hands)
    push = {k: v for k, v in slide.items()}
    push["pelvis_pos"] = V(pelvis[1] * 0.4, -pelvis[0] * 0.4, -10)
    return {"name": name, "length": 0.40, "contact": 0.0, "keys": [
        (0.0, GUARD),
        (0.06, push),
        (0.14, slide),
        (0.26, dict(slide, pelvis_pos=V(pelvis[1] * 0.7, -pelvis[0] * 0.7, pelvis[2] + 3))),
        (0.40, GUARD),
    ]}


def dash_forward():
    return _dash("FA_EsquivaDelante", ((15, 22, 0), (-6, 14, 0), (-10, -28, 0)), V(8, 0, -20),
                 V(30, -12, 8.2), V(-38, 15, 14), (5, 0, 0), (30, -35, 0),
                 {"hand_l": V(30, -12, 150), "hand_r": V(24, 14, 152)})


def dash_back():
    return _dash("FA_EsquivaAtras", ((20, -6, 0), (-8, 4, 0), (-12, 0, 0)), V(-10, 0, -18),
                 V(36, -12, 12), V(-22, 15, 8.2), (10, 25, 0), (40, 0, 0))


def dash_left():
    return _dash("FA_EsquivaIzquierda", ((10, 8, -16), (-4, 10, -10), (-6, -8, 14)), V(0, -12, -18),
                 V(10, -30, 8.2), V(-8, 30, 14), (-20, 0, 0), (40, 0, -25))


def dash_right():
    return _dash("FA_EsquivaDerecha", ((28, 8, 16), (-10, 10, 10), (-18, -8, -14)), V(0, 12, -18),
                 V(12, -26, 14), V(-10, 32, 8.2), (10, 0, 25), (60, 0, 0))


def guard_idle():
    # Guardia quieta (de referencia para revisar la postura).
    return {"name": "FA_Guardia", "length": 1.0, "contact": 0.0, "keys": [(0.0, GUARD), (1.0, GUARD)]}


ALL = [jab, cross_punch, hook, spin_kick, uppercut, charged_punch, palm_strike, ki_wave, barrage, storm, rising_kick,
       dash_forward, dash_back, dash_left, dash_right]


def all_anims():
    return [f() for f in ALL]
