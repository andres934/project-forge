"""Animaciones de ataque de los enemigos humanoides (hito 8), diseñadas a mano por claves sin assets de terceros.

Mismo formato que fist_anims.py: {nombre, length (s), contact (s), weapon (cm), keys: [(tiempo, parámetros)]} con los
parámetros de forge_pose.DEFAULTS. El juego estira la preparación para que el contacto caiga justo al acabar el aviso
del golpe (AForgeEnemy::UpdateAnimations), así que aquí importan las proporciones, no los segundos exactos: la fracción
del contacto (contact / length) es la que se apunta en DefaultGame.ini.

El arma va en la mano derecha (ForgeHandPose): la hoja sale del puño por el lado del índice, así que su dirección es
palma × nudillos. Con la palma hacia la izquierda: nudillos arriba = hoja atrás; nudillos delante = hoja arriba;
nudillos abajo = hoja delante. Las vistas previas (preview_anims.py enemigos) dibujan la hoja en gris.
"""
from forge_pose import V

PALM_IN = V(0, -1, 0)   # Palma de la derecha hacia el cuerpo (izquierda)

# Postura de partida y llegada: de pie, algo agachado, arma en la mano por delante de la cadera.
STANCE = {
    "pelvis_pos": V(0, 0, -4),
    "pelvis_rot": (10.0, 0.0, 0.0),
    "spine_rot": (-4.0, 6.0, 0.0),
    "head_rot": (-6.0, -6.0, 0.0),
    "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0),
    "hand_l": V(18, -26, 112), "hand_r": V(30, 20, 112),
    "hand_l_frame": 0.0, "hand_r_frame": 0.0,
    "elbow_l": V(-0.3, -0.6, -1), "elbow_r": V(-0.3, 0.6, -1),
    "palm_l": V(0, 1, 0), "palm_r": PALM_IN,
    "knuckle_l": None, "knuckle_r": V(1, 0, 0.3),
    "fist_l": 0.5, "fist_r": 1.0,
    "extend_l": 0.0, "extend_r": 0.0,
    "foot_l": V(12, -14, 8.2), "foot_r": V(-12, 16, 8.2),
    "foot_l_frame": 0.0, "foot_r_frame": 0.0,
    "foot_l_rot": (-8.0, 0.0, 0.0), "foot_r_rot": (25.0, 0.0, 0.0),
    "knee_l": V(1, -0.2, 0), "knee_r": V(1, 0.3, 0),
}


def s(**changes):
    d = dict(STANCE)
    d.update(changes)
    return d


# ------------------------------------------------------------------ Saqueador raso: tajo de arriba abajo


def raider_chop():
    # Sube la espada por encima del hombro derecho con el cuerpo girado, aguanta arriba (el aviso) y baja en
    # diagonal con un paso del pie izquierdo. Contacto al 60 %.
    hit = 0.54
    return {"name": "EA_Raso_Tajo", "length": 0.9, "contact": hit, "weapon": 75, "keys": [
        (0.0, STANCE),
        (0.16, {"spine_rot": (14, -4, 0), "head_rot": (-12, -2, 0), "hand_r": V(14, 30, 150), "elbow_r": V(-0.4, 1, -0.3),
                "knuckle_r": V(0, 0.2, 1), "hand_l": V(22, -22, 120)}),
        (0.34, {"pelvis_pos": V(-3, 0, -5), "spine_rot": (24, -10, -4), "head_rot": (-20, 6, 0), "hand_r": V(-6, 24, 186),
                "elbow_r": V(-0.2, 1, 0.4), "knuckle_r": V(-0.7, 0, 1), "hand_l": V(26, -18, 128), "foot_r_rot": (30, 0, 0)}),
        (0.44, {"hand_r": V(-10, 22, 190), "knuckle_r": V(-0.9, 0, 0.8), "spine_rot": (26, -12, -4)}),
        (0.49, {"pelvis_pos": V(4, 0, -7), "spine_rot": (4, 4, 0), "hand_r": V(24, 16, 182), "knuckle_r": V(0.3, 0, 1),
                "foot_l": V(20, -14, 13), "foot_l_frame": 0.0}),
        (hit, {"_snap": True, "pelvis_pos": V(10, 0, -11), "pelvis_rot": (-4, 4, 0), "spine_rot": (-18, 22, 2), "head_rot": (14, -8, 0),
               "clav_r": (12, 0), "hand_r": V(62, 6, 118), "elbow_r": V(0, 0.4, -1), "knuckle_r": V(1, 0, -0.7),
               "extend_r": 0.5, "hand_l": V(10, -26, 112), "foot_l": V(26, -14, 8.2), "foot_r": V(-14, 16, 10),
               "foot_r_rot": (10, -8, 0)}),
        (hit + 0.05, {"hand_r": V(58, 4, 102), "knuckle_r": V(0.7, 0, -1), "spine_rot": (-20, 26, 2)}),
        (0.72, {"pelvis_pos": V(5, 0, -8), "spine_rot": (-8, 14, 0), "head_rot": (2, -6, 0), "hand_r": V(42, 14, 104),
                "knuckle_r": V(1, 0, -0.2), "extend_r": 0.0, "foot_l": V(18, -14, 8.2), "foot_r": V(-12, 16, 8.2),
                "foot_r_rot": (25, 0, 0)}),
        (0.9, STANCE),
    ]}


# ------------------------------------------------------------------ Duelista: tajo rápido y estocada


def duelist_quick():
    # Tajo corto de derecha a izquierda a la altura del pecho, casi sin preparación (golpe rápido). Contacto al 50 %.
    hit = 0.3
    return {"name": "EA_Duelista_Rapido", "length": 0.6, "contact": hit, "weapon": 115, "keys": [
        (0.0, STANCE),
        (0.14, {"spine_rot": (26, 2, 0), "head_rot": (-24, -4, 0), "hand_r": V(10, 46, 140), "elbow_r": V(-0.6, 1, -0.2),
                "palm_r": V(0, 0, -1), "knuckle_r": V(-1, 0.4, 0), "hand_l": V(24, -24, 124)}),
        (0.24, {"spine_rot": (8, 6, 0), "hand_r": V(48, 34, 140), "knuckle_r": V(-0.2, 1, 0), "palm_r": V(0, 0, -1)}),
        (hit, {"_snap": True, "pelvis_pos": V(8, 0, -8), "spine_rot": (-28, 12, 0), "head_rot": (20, -6, 0), "clav_r": (14, 0),
               "hand_r": V(60, -14, 138), "elbow_r": V(0, 0.6, -0.6), "palm_r": V(0, 0, -1), "knuckle_r": V(0.6, -1, 0),
               "extend_r": 0.4, "foot_l": V(22, -14, 8.2), "foot_r_rot": (12, -10, 0)}),
        (hit + 0.05, {"hand_r": V(46, -30, 134), "spine_rot": (-34, 12, 0), "knuckle_r": V(0, -1, 0)}),
        (0.45, {"spine_rot": (-14, 8, 0), "hand_r": V(36, 4, 120), "palm_r": PALM_IN, "knuckle_r": V(1, 0, 0.3),
                "extend_r": 0.0, "foot_l": V(16, -14, 8.2), "foot_r_rot": (25, 0, 0)}),
        (0.6, STANCE),
    ]}


def duelist_thrust():
    # Estocada: recoge la espada junto a la cadera con la punta hacia delante y se lanza a fondo. Contacto al 58 %.
    hit = 0.46
    return {"name": "EA_Duelista_Estocada", "length": 0.8, "contact": hit, "weapon": 115, "keys": [
        (0.0, STANCE),
        (0.2, {"pelvis_pos": V(-6, 0, -9), "spine_rot": (22, -2, 0), "head_rot": (-20, -4, 0), "hand_r": V(-6, 26, 118),
               "elbow_r": V(-1, 0.4, -0.3), "knuckle_r": V(0.2, 0, -1), "hand_l": V(30, -20, 134), "fist_l": 0.2,
               "foot_r": V(-16, 16, 8.2)}),
        (0.38, {"pelvis_pos": V(-8, 0, -10), "hand_r": V(-10, 26, 120), "spine_rot": (26, -2, 0)}),
        (hit, {"_snap": True, "pelvis_pos": V(22, 0, -16), "pelvis_rot": (-10, 10, 0), "spine_rot": (-14, 16, 0), "head_rot": (10, -14, 0),
               "clav_r": (20, 0), "hand_r": V(78, 10, 132), "elbow_r": V(0, 0.6, -0.6), "knuckle_r": V(0.3, 0, -1),
               "extend_r": 1.0, "hand_l": V(-10, -30, 120), "foot_l": V(44, -14, 8.2), "foot_r": V(-20, 16, 8.2),
               "foot_r_rot": (0, -20, 0), "knee_l": V(1, -0.1, 0)}),
        (hit + 0.05, {"hand_r": V(80, 10, 131), "pelvis_pos": V(23, 0, -16)}),
        (0.64, {"pelvis_pos": V(10, 0, -9), "spine_rot": (-4, 8, 0), "hand_r": V(44, 18, 118), "extend_r": 0.0,
                "knuckle_r": V(1, 0, 0.1), "hand_l": V(16, -26, 114), "foot_l": V(30, -14, 8.2)}),
        (0.8, s(foot_l=V(20, -14, 8.2))),
    ]}


# ------------------------------------------------------------------ Rompemuros: gancho pesado y golpe al suelo

BRUTE = dict(STANCE)
BRUTE.update({"pelvis_pos": V(0, 0, -8), "spine_rot": (-6, 12, 0), "head_rot": (-6, -12, 0),
              "hand_l": V(32, -20, 128), "hand_r": V(28, 22, 126), "palm_l": V(0, 1, 0), "palm_r": PALM_IN,
              "knuckle_l": V(1, 0, 0.5), "knuckle_r": V(1, 0, 0.5), "fist_l": 1.0, "fist_r": 1.0,
              "elbow_l": V(-0.2, -1, -1), "elbow_r": V(-0.2, 1, -1),
              "foot_l": V(14, -18, 8.2), "foot_r": V(-14, 20, 8.2)})


def wallbreaker_hook():
    # Gancho de derecha con el guantelete enorme: se echa atrás girando el tronco y descarga de lado. Contacto al 62 %.
    hit = 0.62
    return {"name": "EA_Rompemuros_Gancho", "length": 1.0, "contact": hit, "weapon": 34, "keys": [
        (0.0, BRUTE),
        (0.3, {"pelvis_pos": V(-4, 0, -10), "spine_rot": (34, 2, -4), "head_rot": (-30, -10, 0), "hand_r": V(-8, 46, 140),
               "elbow_r": V(-0.8, 1, 0.2), "knuckle_r": V(-0.3, 0.6, 0.6), "hand_l": V(36, -14, 136), "foot_r_rot": (30, 0, 0)}),
        (0.52, {"spine_rot": (40, 0, -6), "hand_r": V(-14, 48, 144), "pelvis_pos": V(-5, 0, -11)}),
        (hit, {"_snap": True, "pelvis_pos": V(8, 0, -12), "pelvis_rot": (-12, 6, 0), "spine_rot": (-32, 16, 2), "head_rot": (24, -12, 0),
               "clav_r": (16, 6), "hand_r": V(62, -6, 144), "elbow_r": V(-0.2, 1, 0.6), "palm_r": V(0, 0, -1),
               "knuckle_r": V(0.4, -1, 0), "hand_l": V(24, -26, 124), "foot_l": V(22, -18, 8.2),
               "foot_r": V(-12, 20, 11), "foot_r_rot": (0, -20, 0)}),
        (hit + 0.06, {"hand_r": V(50, -24, 140), "spine_rot": (-38, 16, 2)}),
        (0.84, {"pelvis_pos": V(3, 0, -9), "spine_rot": (-12, 12, 0), "head_rot": (4, -12, 0), "hand_r": V(34, 16, 128),
                "palm_r": PALM_IN, "knuckle_r": V(1, 0, 0.5), "elbow_r": V(-0.2, 1, -1), "foot_l": V(16, -18, 8.2),
                "foot_r": V(-14, 20, 8.2), "foot_r_rot": (25, 0, 0)}),
        (1.0, BRUTE),
    ]}


def wallbreaker_slam():
    # Golpe al suelo a dos manos (imparable): junta los puños por encima de la cabeza, se arquea hacia atrás y los
    # deja caer al suelo delante de él, doblando las rodillas. Contacto al 66 %.
    hit = 0.86
    up = {"pelvis_pos": V(-4, 0, 2), "pelvis_rot": (-8, 0, 0), "spine_rot": (0, -20, 0), "head_rot": (0, -14, 0),
          "clav_l": (4, 14), "clav_r": (4, 14), "hand_l": V(4, -8, 206), "hand_r": V(4, 8, 206),
          "elbow_l": V(0, -1, 0.3), "elbow_r": V(0, 1, 0.3), "palm_l": V(0, 1, 0), "palm_r": PALM_IN,
          "knuckle_l": V(-0.5, 0, 1), "knuckle_r": V(-0.5, 0, 1), "foot_l_rot": (-8, 0, 0)}
    return {"name": "EA_Rompemuros_Suelo", "length": 1.3, "contact": hit, "weapon": 34, "keys": [
        (0.0, BRUTE),
        (0.3, {"pelvis_pos": V(-2, 0, -4), "spine_rot": (0, -6, 0), "hand_l": V(18, -12, 176), "hand_r": V(18, 12, 176),
               "elbow_l": V(-0.3, -1, -0.2), "elbow_r": V(-0.3, 1, -0.2), "knuckle_l": V(0, 0, 1), "knuckle_r": V(0, 0, 1),
               "clav_l": (4, 8), "clav_r": (4, 8)}),
        (0.6, up),
        (0.76, dict(up, hand_l=V(-2, -8, 210), hand_r=V(-2, 8, 210), spine_rot=(0, -24, 0))),
        (0.81, {"pelvis_pos": V(4, 0, -10), "pelvis_rot": (14, 0, 0), "spine_rot": (0, 20, 0), "head_rot": (0, 4, 0),
                "hand_l": V(44, -8, 170), "hand_r": V(44, 8, 170), "knuckle_l": V(1, 0, 0.6), "knuckle_r": V(1, 0, 0.6)}),
        (hit, {"_snap": True, "pelvis_pos": V(10, 0, -36), "pelvis_rot": (28, 0, 0), "spine_rot": (0, 44, 0), "head_rot": (0, -10, 0),
               "clav_l": (14, -4), "clav_r": (14, -4), "hand_l": V(70, -8, 40), "hand_r": V(70, 8, 40),
               "elbow_l": V(0, -1, 0.2), "elbow_r": V(0, 1, 0.2), "knuckle_l": V(0.3, 0, -1), "knuckle_r": V(0.3, 0, -1),
               "extend_l": 0.6, "extend_r": 0.6, "foot_l": V(24, -20, 8.2), "foot_r": V(-16, 22, 8.2),
               "foot_r_rot": (10, 0, 0), "knee_l": V(1, -0.3, 0), "knee_r": V(1, 0.4, 0)}),
        (hit + 0.06, {"pelvis_pos": V(10, 0, -38), "hand_l": V(70, -9, 36), "hand_r": V(70, 9, 36)}),
        (1.08, {"pelvis_pos": V(5, 0, -18), "pelvis_rot": (16, 0, 0), "spine_rot": (-4, 24, 0), "hand_l": V(44, -16, 90),
                "hand_r": V(44, 16, 90), "extend_l": 0.0, "extend_r": 0.0, "knuckle_l": V(1, 0, 0), "knuckle_r": V(1, 0, 0),
                "elbow_l": V(-0.2, -1, -1), "elbow_r": V(-0.2, 1, -1), "clav_l": (4, 0), "clav_r": (4, 0)}),
        (1.3, s(**{k: BRUTE[k] for k in BRUTE})),
    ]}


# ------------------------------------------------------------------ Lanzador de jabalinas


def javelin_throw():
    # Lanzamiento por encima del hombro: jabalina atrás a la altura de la oreja, brazo izquierdo apuntando,
    # paso largo con la izquierda y latigazo del brazo. La jabalina sale en el contacto (60 %).
    hit = 0.6
    return {"name": "EA_Lanzador_Lanzar", "length": 1.0, "contact": hit, "weapon": 150, "keys": [
        (0.0, STANCE),
        (0.28, {"pelvis_pos": V(-6, 0, -6), "pelvis_rot": (30, -4, 0), "spine_rot": (30, -10, -6), "head_rot": (-50, 4, 0),
                "hand_r": V(-34, 30, 168), "elbow_r": V(-0.4, 1, -0.2), "palm_r": V(0, 0, 1), "knuckle_r": V(-1, 0, 0.2),
                "hand_l": V(40, -26, 150), "fist_l": 0.0, "palm_l": V(0, 0, -1), "elbow_l": V(0, -1, -0.4),
                "foot_r": V(-18, 16, 8.2), "foot_r_rot": (40, 0, 0)}),
        (0.5, {"hand_r": V(-40, 32, 170), "spine_rot": (34, -12, -6), "foot_l": V(22, -14, 14)}),
        (hit, {"_snap": True, "pelvis_pos": V(14, 0, -10), "pelvis_rot": (-16, 8, 0), "spine_rot": (-26, 20, 4), "head_rot": (24, -8, 0),
               "clav_r": (18, 8), "hand_r": V(52, 14, 174), "elbow_r": V(0, 1, -0.2), "palm_r": V(0, 0, 1),
               "knuckle_r": V(0.6, 0, 1), "extend_r": 0.8, "hand_l": V(-6, -32, 118), "fist_l": 0.5, "palm_l": V(0, 1, 0),
               "foot_l": V(36, -14, 8.2), "foot_r": V(-18, 16, 11), "foot_r_rot": (0, -16, 0)}),
        (hit + 0.07, {"hand_r": V(56, 6, 140), "knuckle_r": V(1, 0, -0.3), "spine_rot": (-30, 26, 4)}),
        (0.82, {"pelvis_pos": V(6, 0, -8), "spine_rot": (-8, 12, 0), "head_rot": (2, -6, 0), "hand_r": V(34, 20, 112),
                "palm_r": PALM_IN, "knuckle_r": V(1, 0, 0.3), "extend_r": 0.0, "foot_l": V(22, -14, 8.2),
                "foot_r": V(-12, 16, 8.2), "foot_r_rot": (25, 0, 0)}),
        (1.0, s(foot_l=V(16, -14, 8.2))),
    ]}


# ------------------------------------------------------------------ Encajar golpes (1 ene, pulido del combate)
#
# La primera clave ya es el cuerpo golpeado: el juego la pone sin mezcla y la micro-pausa la congela, así que se ve el golpe
# entrar. Después el cuerpo cede un poco más y vuelve a su postura. Dos fuerzas (golpe y golpazo) y dos pesos (normal y bruto,
# que apenas mueve los pies). DefaultGame.ini las lista en este orden: delante, detrás, izquierda y derecha, primero los golpes
# y luego los golpazos. «Delante» es de dónde viene el golpe.


def _mix(a, b, k):
    return tuple(x + (y - x) * k for x, y in zip(a, b))


def _struck(base, side, k):
    """Postura del cuerpo golpeado desde un lado con fuerza k (1 = golpazo a alguien normal)."""
    p = dict(base)

    def turn(key, yaw, pitch, roll):
        r = base[key]
        p[key] = (r[0] + yaw * k, r[1] + pitch * k, r[2] + roll * k)

    def move(key, fwd, right, up):
        o = V(fwd * k, right * k, up * k)
        p[key] = tuple(x + y for x, y in zip(base[key], o))

    if side == "front":
        # El pecho se hunde hacia atrás, la barbilla sube y los brazos se quedan delante, sueltos.
        move("pelvis_pos", -13, 0, -6)
        turn("pelvis_rot", 6, -12, 0)
        turn("spine_rot", 10, -30, -4)
        turn("head_rot", -8, -36, 0)
        move("hand_l", 16, -20, 12)
        move("hand_r", 8, 20, 4)
        move("foot_r", -20 if k > 0.8 else 0, 2, 0)
        p["clav_l"], p["clav_r"] = (16 * k, 6 * k), (14 * k, 4 * k)
    elif side == "back":
        # Empujado hacia delante: se dobla por la cintura y la cabeza va detrás.
        move("pelvis_pos", 14, 0, -8)
        turn("pelvis_rot", 0, 14, 0)
        turn("spine_rot", -6, 32, 0)
        turn("head_rot", 0, -38, 0)
        move("hand_l", -14, -16, -8)
        move("hand_r", -16, 16, -4)
        move("foot_l", 20 if k > 0.8 else 0, 0, 0)
    else:
        sign = 1 if side == "left" else -1   # Hacia dónde sale el cuerpo: + = a su derecha
        move("pelvis_pos", -3, 11 * sign, -7)
        turn("pelvis_rot", 14 * sign, -2, 7 * sign)
        turn("spine_rot", 26 * sign, -6, 20 * sign)
        turn("head_rot", 24 * sign, -4, 20 * sign)
        move("hand_l", 4, -14 if sign > 0 else 10, 10)
        move("hand_r", 4, 14 if sign < 0 else 18, 6)
        if k > 0.8:
            move("foot_r" if sign > 0 else "foot_l", 0, 14 * sign, 0)
    return p


def _react(name, base, side, k, length):
    end = dict(base)
    peak, more = _struck(base, side, k), _struck(base, side, k * 1.22)
    back = {n: _mix(peak[n], base[n], 0.72) for n in ("pelvis_pos", "pelvis_rot", "spine_rot", "head_rot", "hand_l", "hand_r",
                                                       "foot_l", "foot_r", "clav_l", "clav_r")}
    return {"name": name, "length": length, "contact": 0.0, "weapon": 75, "keys": [
        (0.0, dict(peak, _snap=True)),
        (0.05, more),
        (length * 0.36, _struck(base, side, k * 0.8)),
        (length * 0.70, dict(end, **back)),
        (length, end),
    ]}


def reactions():
    """Las dieciséis reacciones: dos pesos, dos fuerzas y cuatro lados."""
    sides = (("front", "Delante"), ("back", "Detras"), ("left", "Izquierda"), ("right", "Derecha"))
    out = []
    for prefix, base, scale in (("EA_", STANCE, 1.0), ("EA_Bruto", BRUTE, 0.5)):
        for word, k, length in (("Golpe", 0.55, 0.40), ("Golpazo", 1.0, 0.62)):
            for side, title in sides:
                out.append(_react(prefix + word + title, base, side, k * scale, length * (1.15 if scale < 1 else 1.0)))
    return out


# Aturdido: rodillas flojas, arma colgando y la cabeza dando vueltas. Roto dura unos 2 s; el juego la repite desde STUN_LOOP.
STUN_LOOP = 0.60


def stunned():
    sag = s(pelvis_pos=V(-4, 3, -17), pelvis_rot=(10, 10, 4), spine_rot=(6, 26, 6), head_rot=(-6, 46, 10),
            hand_l=V(10, -30, 84), hand_l_frame=1.0, elbow_l=V(-0.6, -0.6, -1), fist_l=0.2,
            hand_r=V(14, 32, 80), hand_r_frame=1.0, elbow_r=V(-0.6, 0.6, -1), knuckle_r=V(0.5, 0.2, -1), fist_r=1.0,
            foot_l=V(14, -20, 8.2), foot_r=V(-16, 22, 8.2), foot_l_rot=(-14, 0, 0), foot_r_rot=(34, 0, 0),
            knee_l=V(1, 0.3, 0), knee_r=V(1, 0.2, 0))
    sway = dict(sag, pelvis_pos=V(-1, -5, -20), pelvis_rot=(12, 12, -5), spine_rot=(-4, 28, -7), head_rot=(8, 50, -12),
                hand_l=V(16, -28, 80), hand_r=V(18, 26, 78))
    return {"name": "EA_Aturdido", "length": 2.60, "contact": 0.0, "weapon": 75, "keys": [
        (0.0, dict(_struck(STANCE, "front", 1.1), _snap=True)),
        (0.07, _struck(STANCE, "front", 1.35)),
        (0.30, dict(sag, pelvis_pos=V(-12, 2, -12), pelvis_rot=(10, 0, 0), spine_rot=(6, 6, 2), head_rot=(-6, -6, 4))),
        (STUN_LOOP, sag), (STUN_LOOP + 0.5, sway), (STUN_LOOP + 1.0, sag), (STUN_LOOP + 1.5, sway), (2.60, sag),
    ]}


# Tumbado de espaldas: la cabeza queda detrás de donde miraba y los pies delante.
LYING = s(pelvis_pos=V(-6, 0, -83), pelvis_rot=(6, -86, 0), spine_rot=(0, -4, 0), head_rot=(-16, 4, 0),
          hand_l=V(-34, -50, 9), hand_l_frame=1.0, elbow_l=V(0, -1, 0.1), palm_l=V(0, 0, 1), fist_l=0.2, knuckle_l=None,
          hand_r=V(-30, 52, 9), hand_r_frame=1.0, elbow_r=V(0, 1, 0.1), palm_r=V(0, 0, 1), fist_r=0.6, knuckle_r=None,
          foot_l=V(70, -18, 9), foot_r=V(58, 20, 9), foot_l_rot=(-16, 72, 0), foot_r_rot=(24, 60, 0),
          knee_l=V(0, -0.3, 1), knee_r=V(0, 0.5, 1))


def thrown():
    """Por el aire: sale de espaldas con el pecho por delante y brazos y piernas colgando hacia quien le ha pegado."""
    fly = s(pelvis_pos=V(-8, 0, -4), pelvis_rot=(8, -46, 4), spine_rot=(6, 14, 2), head_rot=(-6, 26, 0),
            hand_l=V(44, -30, 126), hand_l_frame=1.0, elbow_l=V(0, -1, -0.3), fist_l=0.1,
            hand_r=V(38, 36, 118), hand_r_frame=1.0, elbow_r=V(0, 1, -0.3), knuckle_r=V(1, 0, 0),
            foot_l=V(46, -16, 48), foot_l_frame=1.0, foot_r=V(30, 18, 38), foot_r_frame=1.0,
            foot_l_rot=(0, 10, 0), foot_r_rot=(10, -10, 0), knee_l=V(0.6, -0.1, 1), knee_r=V(0.6, 0.3, 1))
    tip = dict(fly, pelvis_rot=(8, -70, 2), pelvis_pos=V(-10, 0, -14), hand_l=V(38, -40, 112), hand_r=V(30, 46, 104),
               foot_l=V(58, -16, 70), foot_r=V(48, 18, 58))
    return {"name": "EA_Volar", "length": 2.40, "contact": 0.0, "weapon": 75, "keys": [
        (0.0, dict(_struck(STANCE, "front", 1.5), _snap=True)),
        (0.10, fly), (0.55, tip), (1.10, dict(tip, pelvis_rot=(8, -78, 0))), (2.40, dict(tip, pelvis_rot=(8, -80, 0))),
    ]}


def get_up():
    """Cae de espaldas, rebota un poco, rueda sobre el codo y se pone en pie con el arma por delante."""
    knee = s(pelvis_pos=V(-10, 2, -46), pelvis_rot=(14, 22, 4), spine_rot=(-6, 16, 2), head_rot=(-8, -26, 0),
             hand_l=V(18, -28, 30), hand_l_frame=1.0, elbow_l=V(-0.6, -0.8, 0.2), fist_l=0.2, palm_l=V(0, 0, -1),
             hand_r=V(20, 30, 62), hand_r_frame=1.0, foot_l=V(18, -16, 8.2), foot_r=V(-34, 18, 10), foot_r_rot=(30, -45, 0),
             foot_l_rot=(-8, 0, 0), knee_r=V(0.6, 0.3, -0.6))
    return {"name": "EA_Levantarse", "length": 1.0, "contact": 0.0, "weapon": 75, "keys": [
        (0.0, dict(LYING, _snap=True)),
        (0.07, dict(LYING, pelvis_pos=V(-7, 0, -76), foot_l=V(66, -18, 20), foot_r=V(54, 20, 18), head_rot=(-16, 18, 0))),
        (0.16, LYING),
        (0.34, dict(LYING, pelvis_pos=V(-4, 4, -80), pelvis_rot=(30, -52, 16), spine_rot=(10, 30, 8), head_rot=(-20, 24, 0),
                    hand_l=V(-22, -34, 9), foot_l=V(34, -16, 9), foot_l_rot=(-8, 20, 0), foot_r=V(28, 22, 9),
                    hand_r=V(18, 40, 34))),
        (0.60, knee),
        (0.82, s(pelvis_pos=V(-2, 0, -16), pelvis_rot=(12, 6, 0), spine_rot=(-4, 14, 0), head_rot=(-8, -14, 0))),
        (1.0, STANCE),
    ]}


def death():
    """Cae: las rodillas ceden hacia atrás, da con la espalda en el suelo, rebota y se queda. Se aguanta tumbado hasta la ceniza."""
    return {"name": "EA_Morir", "length": 4.20, "contact": 0.0, "weapon": 75, "keys": [
        (0.0, dict(_struck(STANCE, "front", 1.3), _snap=True)),
        (0.10, _struck(STANCE, "front", 1.6)),
        (0.30, s(pelvis_pos=V(-16, 0, -38), pelvis_rot=(8, -34, 3), spine_rot=(6, -8, 2), head_rot=(-8, 10, 0),
                 hand_l=V(30, -40, 96), hand_l_frame=1.0, fist_l=0.1, hand_r=V(24, 44, 84), hand_r_frame=1.0,
                 foot_l=V(30, -16, 8.2), foot_l_rot=(-10, 20, 0), foot_r=V(14, 20, 8.2), foot_r_rot=(28, 0, 0),
                 knee_l=V(1, -0.2, 0.6), knee_r=V(1, 0.4, 0.6))),
        (0.50, dict(LYING, hand_l=V(0, -52, 46), hand_r=V(-4, 54, 40), foot_l=V(64, -18, 16), _snap=True)),
        (0.60, dict(LYING, pelvis_pos=V(-7, 0, -77), head_rot=(-16, 16, 0), foot_l=V(68, -18, 13))),
        (0.74, LYING),
        (4.20, LYING),
    ]}


ALL = [raider_chop, duelist_quick, duelist_thrust, wallbreaker_hook, wallbreaker_slam, javelin_throw, stunned, thrown, get_up, death]

FPS = 60


def all_anims():
    import fist_anims
    return [fist_anims._snap_to_frames(a) for a in [f() for f in ALL] + reactions()]
