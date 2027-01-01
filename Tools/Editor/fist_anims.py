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
#
# Cada golpe sigue el mismo esquema de claves (más fotogramas clave = movimiento más fluido):
#   anticipación (el puño se recoge un poco), recorrido (a media extensión), contacto con «_snap» (llega acelerando y
#   se frena en seco: es lo que da la sensación de impacto), rebote (1–2 fotogramas más allá), retroceso, media
#   vuelta y guardia. Se hornea a 60 fps.


def jab():
    # Puñetazo rápido: windup 0.10, recuperación 0.18.
    hit = T(0.10)
    return {"name": "FA_Jab", "length": T(0.28), "contact": hit, "keys": [
        (0.0, GUARD),
        # Juego de pies (20 dic): paso corto del pie delantero (sale levantado) y el de atrás arrastra detrás.
        (0.035, {"hand_l": V(25, -9, 155), "pelvis_rot": (18, 0, 0), "head_rot": (-14, -12, 0), "foot_l": V(19, -12, 13),
                 "foot_l_rot": (10, 8, 0), "foot_r_rot": (40, -10, 0)}),
        (0.08, {"pelvis_pos": V(5, 0, -8), "pelvis_rot": (25, 1, 0), "spine_rot": (-2, 12, 0), "head_rot": (-24, -10, 0),
                "clav_l": (8, 1), "hand_l": V(46, -7, 150), "hand_l_frame": 0.5, "elbow_l": V(-0.05, -0.8, -0.8),
                "palm_l": V(0, 0.6, -0.7), "foot_l": V(25, -12, 11), "foot_l_rot": (10, 4, 0)}),
        (hit, {"_snap": True, "extend_l": 1.0, "pelvis_pos": V(12, 0, -10), "pelvis_rot": (30, 3, 0), "spine_rot": (4, 10, 0),
               "head_rot": (-34, -8, 0), "clav_l": (16, 2), "hand_l": V(68, -3, 146), "hand_l_frame": 1.0,
               "elbow_l": V(0, -1, -0.4), "palm_l": V(0, 0, -1), "foot_l": V(28, -12, 8.2), "foot_l_rot": (10, 0, 0),
               "foot_r": V(-11, 14, 10), "foot_r_rot": (38, -16, 0)}),
        (hit + 0.033, {"hand_l": V(70, -3, 145.5), "pelvis_pos": V(11, 0, -8.5), "spine_rot": (5, 11, 0)}),
        (hit + 0.075, {"extend_l": 0.0, "hand_l": V(60, -4, 147), "clav_l": (12, 1), "pelvis_pos": V(10, 0, -9),
                       "foot_r": V(-8, 14, 8.2), "foot_r_rot": (40, 0, 0)}),
        (T(0.17), {"pelvis_pos": V(6, 0, -7.5), "pelvis_rot": (26, 1, 0), "spine_rot": (-2, 9, 0), "head_rot": (-24, -7, 0),
                   "clav_l": (8, 0), "hand_l": V(46, -7, 149), "hand_l_frame": 0.5, "elbow_l": V(-0.05, -0.7, -0.8),
                   "palm_l": V(0, 0.6, -0.7), "foot_l": V(22, -12, 11), "foot_r": V(-10, 14, 8.2)}),
        (T(0.22), {"pelvis_pos": V(3, 0, -7), "pelvis_rot": (22, 0, 0), "spine_rot": (-6, 8, 0), "head_rot": (-16, -6, 0),
                   "clav_l": (4, 0), "hand_l": V(32, -9, 150), "hand_l_frame": 0.0, "elbow_l": GUARD["elbow_l"],
                   "palm_l": GUARD["palm_l"], "foot_l": V(16, -12, 8.2), "foot_r": V(-13, 14, 10), "foot_r_rot": (40, -8, 0)}),
        (T(0.28), GUARD),
    ]}


def cross_punch():
    # Directo de derecha: la cadera y el hombro derecho giran hacia delante y el talón de atrás se levanta.
    hit = T(0.10)
    return {"name": "FA_Directo", "length": T(0.30), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.035, {"pelvis_rot": (24, 0, 0), "spine_rot": (-6, 14, 0), "hand_r": V(20, 13, 156), "foot_r_rot": (42, 0, 0)}),
        (0.075, {"pelvis_pos": V(4, 0, -8), "pelvis_rot": (8, 2, 0), "spine_rot": (-16, 11, 0), "head_rot": (10, -10, 0),
                 "clav_r": (8, 1), "hand_r": V(44, 9, 150), "hand_r_frame": 0.5, "elbow_r": V(-0.05, 0.8, -0.8),
                 "palm_r": V(0, -0.6, -0.7), "foot_r": V(-14, 14, 10), "foot_r_rot": (22, -12, 0)}),
        (hit, {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(9, 0, -9), "pelvis_rot": (-14, 4, 0), "spine_rot": (-26, 12, 0),
               "head_rot": (36, -10, 0), "clav_r": (18, 2), "hand_r": V(74, 3, 147), "hand_r_frame": 1.0,
               "elbow_r": V(0, 1, -0.4), "palm_r": V(0, 0, -1), "hand_l": V(26, -6, 152),
               "foot_r": V(-12, 13, 13), "foot_r_rot": (5, -28, 0), "foot_l": V(16, -12, 8.2)}),
        (hit + 0.033, {"hand_r": V(76, 3, 146.5), "pelvis_pos": V(10, 0, -9.5), "pelvis_rot": (-16, 4, 0)}),
        (hit + 0.08, {"extend_r": 0.0, "hand_r": V(66, 4, 148), "clav_r": (14, 1), "pelvis_rot": (-10, 3, 0)}),
        (T(0.18), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (2, 2, 0), "spine_rot": (-18, 10, 0), "head_rot": (14, -8, 0),
                   "clav_r": (9, 1), "hand_r": V(46, 8, 150), "hand_r_frame": 0.5, "elbow_r": V(-0.05, 0.7, -0.8),
                   "palm_r": V(0, -0.6, -0.7), "foot_r": V(-14, 14, 11), "foot_r_rot": (20, -15, 0)}),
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
        (0.045, {"pelvis_rot": (12, 1, 0), "spine_rot": (-12, 12, -2), "head_rot": (-2, -9, 0),
                 "hand_l": V(30, -20, 152), "elbow_l": V(-0.2, -0.8, -0.2), "foot_l_rot": (5, 0, 0)}),
        (0.09, {"pelvis_rot": (6, 2, 0), "spine_rot": (-16, 8, -4), "head_rot": (8, -6, 0),
                "hand_l": V(30, -34, 148), "elbow_l": V(-0.3, -1, 0.5), "palm_l": V(0, 0.3, -1),
                "pelvis_pos": V(2, 0, -14), "foot_l": V(16, -13, 8.2), "foot_l_rot": (0, 0, 0)}),
        (0.15, {"pelvis_pos": V(8, 0, -9), "pelvis_rot": (20, 4, 0), "spine_rot": (4, 12, 0), "head_rot": (-22, -10, 0),
                "clav_l": (10, 6), "hand_l": V(56, -22, 150), "hand_l_frame": 0.6, "elbow_l": V(-0.1, -1, 0.6),
                "palm_l": V(0, 0.1, -1), "foot_l_rot": (25, -8, 0), "foot_r": V(-16, 14, 8.2), "foot_r_rot": (40, 0, 0)}),
        # Gancho: por su estilo no queda recto; el brazo solo se estira a medias para que el puño llegue más lejos.
        (hit, {"_snap": True, "extend_l": 0.5, "pelvis_pos": V(15, 0, -10), "pelvis_rot": (34, 5, 0), "spine_rot": (22, 14, 4),
               "head_rot": (-50, -14, 0), "clav_l": (16, 8), "hand_l": V(71, 2, 150), "hand_l_frame": 1.0,
               "elbow_l": V(0.1, -1, 0.6), "palm_l": V(0, 0, -1), "foot_l": V(16, -13, 9.5), "foot_l_rot": (55, -14, 0),
               "foot_r": V(-17, 14, 8.2), "foot_r_rot": (36, 0, 0)}),
        (hit + 0.035, {"hand_l": V(68, 8, 150), "pelvis_rot": (37, 4, 0), "spine_rot": (24, 12, 4)}),
        (hit + 0.08, {"extend_l": 0.0, "hand_l": V(58, 14, 150), "pelvis_rot": (40, 3, 0), "spine_rot": (26, 8, 4), "head_rot": (-56, -8, 0)}),
        (T(0.24), {"pelvis_pos": V(8, 0, -8), "pelvis_rot": (32, 2, 0), "spine_rot": (12, 8, 2), "head_rot": (-36, -7, 0),
                   "clav_l": (8, 3), "hand_l": V(44, -2, 152), "hand_l_frame": 0.5, "elbow_l": V(-0.1, -0.8, -0.2)}),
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
        # Se enrosca al revés del giro, hundido, y espera un instante: después la vuelta entera sale de golpe (1 ene).
        (0.065, {"pelvis_pos": V(0, 1, -26), "pelvis_rot": (-14, 10, 0), "spine_rot": (-22, 18, 0), "head_rot": (26, -22, 0),
                 "foot_l": V(15, -11, 8.2), "foot_l_rot": (-4, 0, 0), "foot_r": V(-18, 16, 8.2), "foot_r_rot": (22, 0, 0),
                 "hand_l": V(20, 6, 138), "hand_r": V(8, 24, 130)}),
        (0.14, {"pelvis_pos": V(0, 1, -30), "pelvis_rot": (-20, 12, 0), "spine_rot": (-26, 18, 0), "head_rot": (34, -24, 0)}),
        # Arranque: el peso pasa al pie de delante, el cuerpo empieza a girar y la cabeza se adelanta al giro.
        (0.18, {"pelvis_pos": V(6, -2, -12), "pelvis_rot": (80, 4, -4), "spine_rot": (10, 10, -4), "head_rot": (40, -4, 0),
                "foot_l": V(16, -6, 8.2), "foot_l_rot": (80, 0, 0),
                "foot_r": V(-4, 20, 30), "foot_r_frame": 0.6, "foot_r_rot": (0, 0, -30), "knee_r": V(1, 0.5, 0),
                "hand_l": V(26, -16, 146), "hand_r": V(20, 16, 146)}),
        (0.213, {"pelvis_pos": V(10, -2, -8), "pelvis_rot": (138, 3, -8), "spine_rot": (9, 8, -7), "head_rot": (58, -3, 0),
                "foot_l": V(18, -5, 8.2), "foot_l_rot": (128, 0, 0),
                "foot_r": V(-16, 50, 58), "foot_r_frame": 0.85, "foot_r_rot": (0, 5, -55), "knee_r": V(1, 0.2, 0.1),
                "hand_l": V(24, -20, 143), "hand_r": V(19, 17, 145)}),
        # De espaldas al objetivo: la pierna derecha se abre y sube por el costado.
        (0.245, {"pelvis_pos": V(15, -2, -7), "pelvis_rot": (195, 2, -12), "spine_rot": (8, 6, -10), "head_rot": (60, -2, 0),
                "foot_l": V(21, -4, 8.2), "foot_l_rot": (175, 0, 0),
                "foot_r": V(-22, 78, 82), "foot_r_frame": 1.0, "foot_r_rot": (0, 10, -80), "knee_r": V(1, 0, 0.2),
                "hand_l": V(22, -24, 140), "hand_r": V(18, 18, 144)}),
        (0.276, {"pelvis_pos": V(21, -1, -6.5), "pelvis_rot": (235, 1, -13), "spine_rot": (7, 5, -11), "head_rot": (58, -3, 0),
                "foot_l": V(25, -3, 8.2), "foot_l_rot": (212, 0, 0),
                "foot_r": V(-12, 94, 92), "foot_r_rot": (0, 13, -83)}),
        # Contacto (270°): el costado derecho mira al objetivo y el talón pasa por delante, pierna casi recta.
        (hit, {"_snap": True, "pelvis_pos": V(26, -1, -6), "pelvis_rot": (270, 0, -14), "spine_rot": (6, 4, -12),
               "head_rot": (56, -4, 0), "foot_l": V(29, -3, 8.2), "foot_l_rot": (245, 0, 0),
               "foot_r": V(4, 100, 97), "foot_r_frame": 1.0, "foot_r_rot": (0, 15, -85), "knee_r": V(1, 0, 0.2),
               "hand_l": V(22, -26, 140), "hand_r": V(16, 16, 146)}),
        (hit + 0.04, {"pelvis_rot": (290, 1, -13), "foot_r": V(-10, 90, 90), "pelvis_pos": V(25, -1, -6.2)}),
        # Enganche: el talón sigue barriendo y la rodilla se dobla.
        (T(0.30), {"pelvis_pos": V(20, -1, -7), "pelvis_rot": (325, 2, -10), "spine_rot": (4, 6, -8), "head_rot": (28, -4, 0),
                   "foot_l": V(25, -4, 8.2), "foot_l_rot": (300, 0, 0),
                   "foot_r": V(-30, 62, 72), "foot_r_frame": 1.0, "foot_r_rot": (0, 0, -60), "knee_r": V(1, 0, -0.2)}),
        (T(0.35), {"pelvis_pos": V(16, -0.5, -8), "pelvis_rot": (348, 2, -6), "spine_rot": (0, 7, -5), "head_rot": (10, -5, 0),
                   "foot_l": V(23, -7, 8.2), "foot_l_rot": (325, 0, 0),
                   "foot_r": V(-22, 38, 46), "foot_r_frame": 0.7, "foot_r_rot": (15, 0, -35), "knee_r": V(1, 0.2, -0.1),
                   "hand_l": V(26, -18, 145), "hand_r": V(20, 14, 148)}),
        # Recoge la pierna y aterriza detrás, ya con la vuelta completa.
        (T(0.40), {"pelvis_pos": V(13, 0, -9), "pelvis_rot": (365, 2, -3), "spine_rot": (-4, 8, -2), "head_rot": (-6, -6, 0),
                   "foot_l": V(22, -10, 8.2), "foot_l_rot": (345, 0, 0),
                   "foot_r": V(-12, 18, 22), "foot_r_frame": 0.3, "foot_r_rot": (30, 0, -10), "knee_r": V(1, 0.4, 0),
                   "hand_l": V(28, -12, 148), "hand_r": V(22, 12, 150)}),
        # Aterrizaje: el peso cae y amortigua un poco.
        (T(0.45), {"pelvis_pos": V(8, 0, -11), "pelvis_rot": (373, 1, -1), "spine_rot": (-6, 10, -1), "head_rot": (-10, -6, 0),
                   "foot_l": V(18, -11, 8.2), "foot_l_rot": (357, 0, 0),
                   "foot_r": V(-15, 14, 8.2), "foot_r_frame": 0.0, "foot_r_rot": (38, 0, -2), "knee_r": GUARD["knee_r"]}),
        (T(0.50), {"pelvis_pos": V(3, 0, -8), "pelvis_rot": (378, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-12, -6, 0),
                   "foot_l": V(14, -12, 8.2), "foot_l_rot": (365, 0, 0),
                   "foot_r": V(-16, 14, 8.2), "foot_r_frame": 0.0, "foot_r_rot": (40, 0, 0), "knee_r": GUARD["knee_r"],
                   "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"]}),
        (end, g(pelvis_rot=(380.0, 0.0, 0.0), foot_l_rot=(370.0, 0.0, 0.0))),
    ]}


# ------------------------------------------------------------------ Contraataque


def uppercut():
    # Uppercut de derecha tras esquiva perfecta: se agacha, carga la cadera y sube el puño con la palma hacia sí.
    hit = T(0.20)
    return {"name": "FA_Uppercut", "length": T(0.55), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.06, {"pelvis_pos": V(4, 1, -14), "pelvis_rot": (26, 5, 4), "spine_rot": (-6, 16, 5), "head_rot": (-18, -13, -3),
                "hand_r": V(30, 13, 134), "elbow_r": V(-0.4, 0.4, -1), "palm_r": V(0, -0.8, 0.5)}),
        (0.12, {"pelvis_pos": V(8, 2, -20), "pelvis_rot": (30, 10, 8), "spine_rot": (-4, 16, 10), "head_rot": (-24, -14, -6),
                "hand_r": V(36, 14, 112), "elbow_r": V(-0.6, 0.3, -1), "palm_r": V(0, -0.6, 1),
                "foot_r": V(-14, 15, 8.2)}),
        (0.21, {"pelvis_pos": V(20, 1, -15), "pelvis_rot": (10, 8, 2), "spine_rot": (-16, 16, 2), "head_rot": (8, -11, -3),
                "clav_r": (10, 5), "hand_r": V(64, 8, 130), "hand_r_frame": 0.6, "elbow_r": V(-0.4, 0.3, -1),
                "palm_r": V(-0.6, -0.3, 0.6), "foot_l": V(26, -12, 8.2), "foot_r": V(-6, 14, 11), "foot_r_rot": (22, -15, 0)}),
        # Uppercut: es un gancho de abajo arriba; el brazo se estira a medias, con el mismo ángulo que el gancho.
        (hit, {"_snap": True, "extend_r": 0.5, "pelvis_pos": V(32, 0, -8), "pelvis_rot": (-12, 6, -4), "spine_rot": (-26, 16, -6),
               "head_rot": (38, -8, 0), "clav_r": (20, 10), "hand_r": V(84, 3, 158), "hand_r_frame": 1.0,
               "elbow_r": V(-0.2, 0.3, -1), "palm_r": V(-1, 0, 0.3), "knuckle_r": V(0.3, 0, 1),
               "foot_l": V(36, -12, 8.2), "foot_r": V(2, 14, 14), "foot_r_rot": (10, -30, 0)}),
        (hit + 0.035, {"hand_r": V(83, 3, 163), "spine_rot": (-27, 13, -6), "pelvis_pos": V(33, 0, -7)}),
        (hit + 0.08, {"extend_r": 0.0, "hand_r": V(78, 4, 168), "spine_rot": (-26, 8, -6), "head_rot": (38, -2, 0)}),
        (T(0.33), {"pelvis_pos": V(18, 0, -8), "pelvis_rot": (2, 3, -2), "spine_rot": (-18, 8, -3), "head_rot": (16, -4, 0),
                   "clav_r": (10, 4), "hand_r": V(52, 8, 160), "hand_r_frame": 0.5, "elbow_r": V(-0.3, 0.6, -1),
                   "knuckle_r": None, "palm_r": V(-0.4, -0.6, 0.2), "foot_l": V(26, -12, 8.2)}),
        (T(0.45), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-8, -6, 0),
                   "clav_r": (2, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "knuckle_r": None, "foot_l": V(16, -12, 8.2),
                   "foot_r": GUARD["foot_r"], "foot_r_rot": GUARD["foot_r_rot"]}),
        (T(0.55), GUARD),
    ]}


# ------------------------------------------------------------------ Puñetazo cargado
#
# Mientras se mantiene el botón el juego muestra FA_CargaPose (parte de arriba del cuerpo si se camina, entera si
# está quieto) con el tiempo = fracción de carga (0 → 1 s). El brazo izquierdo apunta al enemigo con la palma abierta
# y el puño derecho baja a las costillas con el codo hacia atrás al ritmo de la carga. Al soltar, FA_PunetazoCargado parte de la carga completa:
# la izquierda se recoge a la cadera mientras la derecha se estira hasta culminar el golpe.

_AIM_L = {"hand_l": V(56, -7, 147), "hand_l_frame": 1.0, "elbow_l": V(-0.2, -1, -0.6), "palm_l": V(1, 0, 0),
          "knuckle_l": V(0.1, 0, 1), "fist_l": 0.0, "clav_l": (12, 1)}


def _charge_key(f):
    """Pose de carga para la fracción f (0 = recién empezada, 1 = completa)."""
    e = f * f * (3 - 2 * f)  # El codo arranca y llega suave al tope
    u = max(0.0, (f - 0.7) / 0.3)
    lift = u * u * (3 - 2 * u)  # Pie delantero: solo en el último 30 % de la carga
    k = dict(_AIM_L)
    k.update({
        "pelvis_pos": V(-2 - 5 * e, 0, -9 - 4 * e),
        "pelvis_rot": (24 + 18 * e, -1 - 2 * e, 0),
        "spine_rot": (-6 + 16 * e, 6 - 3 * e, 4 * e),
        "head_rot": (-20 - 26 * e, -8 + 2 * e, 0),
        # La izquierda sigue apuntando al enemigo aunque el torso se tuerza (marco del personaje).
        "hand_l": V(56 - 2 * e, -7 + 1 * e, 147 - 1 * e),
        # El puño derecho baja de la guardia junto a la barbilla a las costillas, con el codo hacia atrás y la palma
        # mirando arriba (al soltar gira y pega con la palma abajo).
        "hand_r": V(22 - 24 * e, 11 + 9 * e, 157 - 39 * e),
        "elbow_r": V(-0.1 - 0.9 * e, 0.4 - 0.1 * e, -1 + 0.4 * e),
        "palm_r": V(0, -1 + 0.7 * e, 1.0 * e),
        "fist_r": 1.0,  # Puño cerrado durante toda la carga
        "clav_r": (-10 * e, -2 * e),
        # Puño plantado (20 dic): al final de la carga el pie delantero se levanta para el pisotón.
        "foot_l": V(18 - 4 * lift, -12, 8.2 + 14 * lift), "foot_r": V(-18, 15, 8.2), "foot_r_rot": (42, 0, 0),
        "foot_l_rot": (-5, 10 * lift, 0),
        "knee_l": V(1, 0, 0.5 * lift), "knee_r": V(1, 0.4, 0),
    })
    return k


def charge_pose():
    steps = [0.0, 0.2, 0.4, 0.6, 0.8, 1.0]
    return {"name": "FA_CargaPose", "length": 1.0, "contact": 0.0,
            "keys": [(f, _charge_key(f)) for f in steps]}


def charged_punch():
    # Descarga: la cadera gira hacia delante, la izquierda tira hacia atrás (a la cadera) y la derecha sale recta.
    hit = T(0.08)
    full = _charge_key(1.0)
    return {"name": "FA_PunetazoCargado", "length": T(0.53), "contact": hit, "keys": [
        (0.0, dict(full, fist_r=1.0)),
        (0.045, {"pelvis_pos": V(6, 0, -12), "pelvis_rot": (14, 3, 0), "spine_rot": (-10, 10, 2), "head_rot": (-10, -10, 0),
                 "clav_r": (2, 1), "hand_r": V(16, 16, 124), "hand_r_frame": 0.0, "elbow_r": V(-0.8, 0.4, -0.6),
                 "palm_r": V(0, -0.6, 0.6), "hand_l": V(44, -10, 144), "hand_l_frame": 0.6, "fist_l": 0.5,
                 "palm_l": V(0.4, 0.6, 0), "knuckle_l": V(0.5, 0, 0.6),
                 # Pisotón: el pie delantero cae de golpe y se clava (Puño plantado).
                 "foot_l": V(26, -12, 8.2), "foot_l_rot": (-5, 0, 0), "knee_l": V(1, 0, 0)}),
        (0.08, {"pelvis_pos": V(10, 0, -12), "pelvis_rot": (-4, 6, 0), "spine_rot": (-20, 14, 0), "head_rot": (24, -14, 0),
                "clav_r": (14, 2), "hand_r": V(56, 6, 138), "hand_r_frame": 0.6, "elbow_r": V(-0.3, 0.6, -0.8),
                "palm_r": V(0, -0.9, -0.3), "hand_l": V(22, -16, 136), "hand_l_frame": 0.0, "fist_l": 0.9,
                "elbow_l": V(-1, -0.4, -0.4), "palm_l": V(0, 0.2, 1), "knuckle_l": None, "clav_l": (2, 0),
                "foot_l": V(30, -12, 9), "foot_r": V(-12, 14, 10), "foot_r_rot": (20, -15, 0)}),
        # Impacto con el brazo derecho del todo estirado (la mano un poco más allá de su alcance: el codo queda recto).
        # La clave va en el fotograma 6 (0,100 s), justo antes del impacto (0,112 s, entre los fotogramas 6 y 7), y se
        # mantiene: así en el instante del golpe el brazo ya está recto aunque el motor mezcle dos fotogramas.
        (6 / 60.0, {"_snap": True, "pelvis_pos": V(14, 0, -11), "pelvis_rot": (-18, 8, 0), "spine_rot": (-28, 8, 0),
               "head_rot": (44, -16, 0), "clav_r": (22, 2), "hand_r": V(95, 2, 142), "hand_r_frame": 1.0, "fist_r": 1.0,
               "elbow_r": V(0, 1, -0.4), "palm_r": V(0, 0, -1),
               "hand_l": V(4, -20, 126), "hand_l_frame": 0.0, "fist_l": 1.0, "elbow_l": V(-1, -0.3, -0.3),
               "palm_l": V(0, 0, 1), "clav_l": (-4, 0),
               "foot_l": V(34, -12, 8.2), "foot_r": V(-6, 14, 12), "foot_r_rot": (5, -30, 0)}),
        (8 / 60.0, {"hand_r": V(96, 2, 141.8), "pelvis_pos": V(15, 0, -11.2)}),
        (hit + 0.035, {"hand_r": V(97, 2, 141.5), "pelvis_pos": V(16, 0, -11.5), "spine_rot": (-29, 10, 0)}),
        (hit + 0.12, {"hand_r": V(94, 3, 142.5), "pelvis_pos": V(14, 0, -12), "spine_rot": (-28, 8, 0)}),
        (T(0.30), {"pelvis_pos": V(16, 0, -10), "pelvis_rot": (0, 5, 0), "spine_rot": (-18, 12, 0), "head_rot": (18, -10, 0),
                   "clav_r": (10, 1), "hand_r": V(54, 7, 148), "hand_r_frame": 0.5, "elbow_r": V(-0.1, 0.8, -0.7),
                   "palm_r": V(0, -0.6, -0.7), "hand_l": V(18, -14, 142), "clav_l": (0, 0),
                   "foot_l": V(26, -12, 8.2), "foot_r": V(-10, 14, 10), "foot_r_rot": (20, -15, 0)}),
        (T(0.40), {"pelvis_pos": V(8, 0, -8), "pelvis_rot": (14, 2, 0), "spine_rot": (-10, 9, 0), "head_rot": (-4, -6, 0),
                   "clav_r": (2, 0), "hand_r": V(26, 11, 152), "hand_r_frame": 0.0, "elbow_r": GUARD["elbow_r"],
                   "palm_r": GUARD["palm_r"], "hand_l": GUARD["hand_l"], "elbow_l": GUARD["elbow_l"],
                   "palm_l": GUARD["palm_l"],
                   "foot_l": V(18, -12, 8.2), "foot_r": V(-14, 14, 9), "foot_r_rot": (35, -5, 0)}),
        (T(0.53), GUARD),
    ]}


# ------------------------------------------------------------------ Habilidades


def palm_strike():
    # Golpe de palma: la mano derecha se recoge a la cadera y sale abierta, dedos arriba, con la izquierda atrás.
    hit = T(0.22)
    return {"name": "FA_GolpePalma", "length": T(0.57), "contact": hit, "keys": [
        (0.0, GUARD),
        (0.08, {"pelvis_pos": V(0, 0, -11), "pelvis_rot": (28, 0, 0), "spine_rot": (-4, 6, 0), "head_rot": (-24, -8, 0),
                "hand_r": V(10, 15, 132), "elbow_r": V(-0.8, 0.4, -0.6), "palm_r": V(0, -1, 0.3), "fist_r": 0.6,
                "hand_l": V(32, -8, 148), "foot_l": V(17, -13, 9)}),
        (0.16, {"pelvis_pos": V(0, 0, -16), "pelvis_rot": (35, 0, 0), "spine_rot": (0, 4, 0), "head_rot": (-35, -4, 0),
                "hand_r": V(-2, 16, 108), "elbow_r": V(-1, 0.3, -0.3), "palm_r": V(0, -1, 0.6), "fist_r": 0.3,
                "hand_l": V(36, -6, 140), "foot_l": V(20, -14, 8.2)}),
        (0.24, {"pelvis_pos": V(12, 0, -16), "pelvis_rot": (12, 3, 0), "spine_rot": (-10, 9, 0), "head_rot": (0, -5, 0),
                "clav_r": (10, 0), "hand_r": V(40, 8, 122), "hand_r_frame": 0.5, "elbow_r": V(-0.5, 0.6, -0.4),
                "palm_r": V(0.6, -0.6, 0.3), "fist_r": 0.1, "hand_l": V(20, -12, 124), "foot_l": V(28, -15, 9)}),
        (hit, {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(26, 0, -15), "pelvis_rot": (-15, 6, 0), "spine_rot": (-22, 14, 0),
               "head_rot": (35, -6, 0), "clav_r": (20, 0), "hand_r": V(82, 0, 134), "hand_r_frame": 1.0,
               "elbow_r": V(0, 1, -0.5), "palm_r": V(1, 0, 0), "knuckle_r": V(0, 0, 1), "fist_r": 0.0,
               "hand_l": V(0, -16, 108), "elbow_l": V(-1, -0.3, -0.3), "palm_l": V(0, 1, 0.6),
               "foot_l": V(36, -16, 8.2), "foot_r": V(-4, 16, 8.2), "foot_r_rot": (20, 0, 0)}),
        (hit + 0.035, {"hand_r": V(85, 0, 134), "pelvis_pos": V(28, 0, -15.5)}),
        (hit + 0.12, {"hand_r": V(76, 0, 134)}),
        (T(0.38), {"extend_r": 0.0, "pelvis_pos": V(16, 0, -12), "pelvis_rot": (0, 3, 0), "spine_rot": (-15, 11, 0), "head_rot": (14, -6, 0),
                   "clav_r": (10, 0), "hand_r": V(52, 6, 142), "hand_r_frame": 0.5, "elbow_r": V(-0.3, 0.8, -0.6),
                   "palm_r": V(0.4, -0.7, 0), "knuckle_r": None, "fist_r": 0.6, "hand_l": V(20, -12, 132),
                   "foot_l": V(26, -14, 8.2)}),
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
        (0.07, dict(both, pelvis_pos=V(-2, 0, -11), pelvis_rot=(34, 0, 0), spine_rot=(2, 6, 3), head_rot=(-34, -8, 0),
                    hand_l=V(18, 0, 132), hand_r=V(12, 16, 130), elbow_l=V(-0.4, -0.5, -1), elbow_r=V(-0.6, 0.5, -0.7),
                    palm_l=V(0, 1, 0), palm_r=V(0, -1, 0), clav_l=(6, 0), foot_l=V(17, -13, 8.2))),
        (0.15, dict(both, pelvis_pos=V(-4, 0, -16), pelvis_rot=(45, 0, 0), spine_rot=(10, 2, 6), head_rot=(-55, -4, 0),
                    hand_l=V(4, 6, 112), hand_r=V(-2, 18, 110), elbow_l=V(-0.6, -0.4, -1), elbow_r=V(-1, 0.5, -0.4),
                    palm_l=V(0, 1, 0), palm_r=V(0, -1, 0), clav_l=(10, 0), foot_l=V(20, -14, 8.2))),
        (0.205, dict(both, pelvis_pos=V(6, 0, -15), pelvis_rot=(22, 2, 0), spine_rot=(4, 5, 3), head_rot=(-26, -5, 0),
                     hand_l=V(34, -2, 124), hand_r=V(30, 12, 122), hand_l_frame=0.5, hand_r_frame=0.5,
                     elbow_l=V(-0.3, -0.8, -0.8), elbow_r=V(-0.5, 0.8, -0.6), palm_l=V(0.6, 0.6, 0), palm_r=V(0.6, -0.6, 0),
                     clav_l=(13, 0), clav_r=(8, 0), foot_l=V(25, -14, 8.2))),
        (hit, dict(both, _snap=True, extend_l=1.0, extend_r=1.0, pelvis_pos=V(16, 0, -14), pelvis_rot=(0, 4, 0), spine_rot=(0, 8, 0),
                   head_rot=(0, -6, 0), hand_l=V(64, -5, 134), hand_r=V(64, 5, 134), hand_l_frame=1.0, hand_r_frame=1.0,
                   elbow_l=V(0, -1, -0.6), elbow_r=V(0, 1, -0.6),
                   palm_l=V(1, 0, 0), palm_r=V(1, 0, 0), knuckle_l=V(0, -0.4, 1), knuckle_r=V(0, 0.4, 1),
                   clav_l=(16, 0), clav_r=(16, 0), foot_l=V(30, -14, 8.2), foot_r=V(-12, 16, 8.2))),
        (hit + 0.035, dict(both, hand_l=V(66, -5, 134), hand_r=V(66, 5, 134), pelvis_pos=V(17, 0, -14.5))),
        (hit + 0.12, dict(both, hand_l=V(62, -6, 136), hand_r=V(62, 6, 136))),
        (T(0.32), {"extend_l": 0.0, "extend_r": 0.0, "pelvis_pos": V(12, 0, -11), "pelvis_rot": (8, 2, 0), "spine_rot": (-4, 8, 0), "head_rot": (-4, -6, 0),
                   "hand_l": V(44, -8, 144), "hand_r": V(42, 9, 144), "hand_l_frame": 0.5, "hand_r_frame": 0.5,
                   "fist_l": 0.5, "fist_r": 0.5, "knuckle_l": None, "knuckle_r": None,
                   "palm_l": V(0.4, 0.7, 0), "palm_r": V(0.4, -0.7, 0), "clav_l": (8, 0), "clav_r": (8, 0)}),
        (T(0.40), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (16, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-8, -6, 0),
                   "clav_l": (0, 0), "clav_r": (0, 0), "hand_l": GUARD["hand_l"], "hand_r": GUARD["hand_r"],
                   "hand_l_frame": 0.0, "hand_r_frame": 0.0, "elbow_l": GUARD["elbow_l"], "elbow_r": GUARD["elbow_r"],
                   "palm_l": GUARD["palm_l"], "palm_r": GUARD["palm_r"], "knuckle_l": None, "knuckle_r": None,
                   "fist_l": 1.0, "fist_r": 1.0, "foot_l": V(16, -12, 8.2), "foot_r": GUARD["foot_r"]}),
        (T(0.48), GUARD),
    ]}


def _flurry(name, windup, hits, interval, recovery, spin=0.0, reach=80.0):
    """Ráfaga alternando izquierda y derecha; con spin > 0 el cuerpo da esa vuelta (grados) durante los golpes.
    Entre golpe y golpe, el puño que acaba de pegar vuelve a media distancia mientras sale el otro."""
    length = T(windup + (hits - 1) * interval + recovery)
    first = T(windup)
    step = T(interval)
    keys = [(0.0, GUARD),
            (first * 0.6, {"pelvis_pos": V(6, 0, -12), "pelvis_rot": (20, 4, 0), "spine_rot": (-8, 12, 0),
                           "head_rot": (-12, -8, 0), "foot_l": V(22, -13, 8.2), "foot_r": V(-12, 15, 8.2)})]
    for i in range(hits):
        t = first + i * step
        left = i % 2 == 0
        turn = spin * (i / max(1, hits - 1))
        yaw = 20 + turn
        twist = 10 if left else -10
        h, o = ("l", "r") if left else ("r", "l")
        side = -1 if left else 1
        k = {"_snap": True, "extend_" + h: 1.0, "extend_" + o: 0.0, "pelvis_pos": V(18, 0, -12), "pelvis_rot": (yaw + twist, 6, 0), "spine_rot": (twist - 8, 16, 0),
             "head_rot": (-twist - 12, -8, 0),
             "hand_" + h: V(reach, side * 3, 144 + (i % 3) * 3), "hand_%s_frame" % h: 0.0 if spin else 1.0,
             "palm_" + h: V(0, 0, -1), "elbow_" + h: V(0, side, -0.4), "clav_" + h: (14, 2),
             "hand_" + o: GUARD["hand_" + o], "hand_%s_frame" % o: 0.0, "palm_" + o: GUARD["palm_" + o],
             "elbow_" + o: GUARD["elbow_" + o], "clav_" + o: (0, 0),
             "foot_l": V(27, -13, 8.2), "foot_r": V(-8, 15, 8.2),
             "foot_l_rot": (10 + turn, 0, 0), "foot_r_rot": (40 + turn, 0, 0)}
        if spin:
            # Girando, los golpes salen hacia delante del pecho.
            k["hand_" + h] = V(reach - 10, side * 6, 146 + (i % 3) * 3)
            if i >= hits // 2:
                k["foot_l"] = V(22, -13, 8.2)
        keys.append((t, k))
        if i < hits - 1:
            # Medio camino: el puño que pegó vuelve a media distancia y el otro ya ha salido a medias.
            mid_turn = spin * ((i + 0.5) / max(1, hits - 1))
            nh, nside = o, -side
            keys.append((t + step * 0.5, {
                "extend_l": 0.0, "extend_r": 0.0,
                "pelvis_rot": (20 + mid_turn, 6, 0), "spine_rot": (-8, 16, 0), "head_rot": (-12, -8, 0),
                "hand_" + h: V(reach * 0.55, side * 8, 148), "hand_%s_frame" % h: 0.0 if spin else 0.5,
                "palm_" + h: V(0, -side * 0.6, -0.7), "clav_" + h: (6, 1),
                "hand_" + nh: V(reach * 0.6, nside * 6, 147), "hand_%s_frame" % nh: 0.0 if spin else 0.5,
                "palm_" + nh: V(0, -nside * 0.6, -0.7), "elbow_" + nh: V(-0.05, nside * 0.9, -0.6), "clav_" + nh: (7, 1),
                "foot_l_rot": (10 + mid_turn, 0, 0), "foot_r_rot": (40 + mid_turn, 0, 0)}))
    end_yaw = 20 + spin
    last = first + (hits - 1) * step
    keys.append((last + 0.035, {}))  # Rebote: el último golpe se mantiene un instante
    keys.append((last + T(recovery) * 0.6,
                 {"extend_l": 0.0, "extend_r": 0.0, "pelvis_pos": V(4, 0, -8), "pelvis_rot": (end_yaw, 0, 0), "spine_rot": (-8, 8, 0), "head_rot": (-12, -6, 0),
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
        (0.05, {"pelvis_pos": V(3, 0, -9), "pelvis_rot": (14, -1, 0), "spine_rot": (-6, 8, 0), "head_rot": (-8, -8, 0),
                "foot_r": V(-12, 13, 16), "foot_r_rot": (30, -15, 0), "foot_l": V(15, -11, 8.2)}),
        (0.10, {"pelvis_pos": V(4, 0, -9), "pelvis_rot": (8, -2, 0), "spine_rot": (-4, 6, 0), "head_rot": (-4, -6, 0),
                "foot_r": V(-4, 12, 30), "foot_r_rot": (20, -30, 0), "knee_r": V(1, 0.2, 0), "foot_l": V(16, -10, 8.2)}),
        (0.165, {"pelvis_pos": V(6, 0, -7.5), "pelvis_rot": (4, -8, 0), "spine_rot": (-2, 0, 0), "head_rot": (-2, 3, 0),
                 "foot_r": V(44, 9, 84), "foot_r_rot": (10, 20, 0), "knee_r": V(0.7, 0.1, 0.6),
                 "hand_l": V(26, -15, 145), "hand_r": V(16, 18, 142)}),
        (hit, {"_snap": True, "pelvis_pos": V(8, 0, -6), "pelvis_rot": (0, -14, 0), "spine_rot": (0, -6, 0),
               "head_rot": (0, 12, 0), "foot_r": V(84, 6, 128), "foot_r_rot": (0, 60, 0), "knee_r": V(0, 0, 1),
               "foot_l": V(16, -9, 8.2), "foot_l_rot": (5, 0, 0),
               "hand_l": V(24, -20, 140), "hand_r": V(10, 22, 136)}),
        (hit + 0.035, {"foot_r": V(80, 6, 140), "foot_r_rot": (0, 65, 0)}),
        (hit + 0.08, {"foot_r": V(74, 6, 150), "foot_r_rot": (0, 70, 0)}),
        (T(0.29), {"pelvis_pos": V(6, 0, -8), "pelvis_rot": (8, -6, 0), "spine_rot": (-3, 2, 0), "head_rot": (-5, 2, 0),
                   "foot_r": V(30, 12, 70), "foot_r_rot": (20, 30, 0), "knee_r": V(1, 0.3, 0.3)}),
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
    settle = dict(slide, pelvis_pos=V(pelvis[1] * 0.7, -pelvis[0] * 0.7, pelvis[2] + 3))
    return {"name": name, "length": 0.40, "contact": 0.0, "keys": [
        (0.0, GUARD),
        (0.03, dict(push, pelvis_pos=V(pelvis[1] * 0.2, -pelvis[0] * 0.2, -9))),
        (0.06, push),
        (0.10, dict(slide, pelvis_pos=V(pelvis[1] * 0.8, -pelvis[0] * 0.8, pelvis[2] * 0.85))),
        (0.14, slide),
        (0.20, dict(slide, pelvis_pos=V(pelvis[1] * 0.85, -pelvis[0] * 0.85, pelvis[2] + 1.5))),
        (0.26, settle),
        (0.33, dict(GUARD, pelvis_pos=V(pelvis[1] * 0.3, -pelvis[0] * 0.3, -9))),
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


ALL = [jab, cross_punch, hook, spin_kick, uppercut, charge_pose, charged_punch, palm_strike, ki_wave, barrage, storm, rising_kick,
       dash_forward, dash_back, dash_left, dash_right]


FPS = 60


def _snap_to_frames(anim):
    """Las claves de impacto que caen entre dos fotogramas pasan al fotograma anterior: así, cuando el motor mezcla
    los dos fotogramas en el instante del golpe, el brazo ya está en la pose de impacto (estirado)."""
    keys = []
    for t, k in anim["keys"]:
        if k.get("_snap"):
            f = t * FPS
            if abs(f - round(f)) > 1e-4:
                t = int(f) / FPS
        keys.append((t, k))
    anim["keys"] = keys
    return anim


def all_anims():
    # Las animaciones del Estilo del Flujo Roto viven en flow_anims.py (importación tardía: flow_anims importa este módulo).
    import importlib
    import flow_anims
    importlib.reload(flow_anims)  # En el editor el módulo queda cargado entre ejecuciones
    import anime_anims
    importlib.reload(anime_anims)
    import combo_chains
    importlib.reload(combo_chains)
    import slide_anims
    importlib.reload(slide_anims)
    import counter_anims
    importlib.reload(counter_anims)
    return [_snap_to_frames(flow_anims.apply_steps(f())) for f in ALL + flow_anims.ALL + anime_anims.ALL + combo_chains.ALL + slide_anims.ALL
                                                                + counter_anims.ALL]
