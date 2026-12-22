"""Animaciones de recolección (hito 9): picar, talar y procesar un tronco. Diseñadas a mano por claves, sin terceros.

Mismo formato que fist_anims.py. El juego reproduce una pasada por golpe y ajusta la velocidad para que el contacto
caiga en el impacto del núcleo (GatheringConfig::impactFraction = 0.6): contact / length tiene que ser 0.6.

La herramienta se agarra con las dos manos. Se define por la dirección del mango (de la mano izquierda a la cabeza) y
la del filo; grip() saca de ahí las dos manos. Todo en el marco del personaje (hand_*_frame = 1), para que las manos no
se separen del mango al girar el tronco.
"""
import math

from forge_pose import (DEFAULTS, V, _lerp_value, _qslerp, add, cross, dot, frame, lerp, mul, norm, qframes, qrot, sub)

HAND_GAP = 26.0   # cm entre las dos manos a lo largo del mango
CONTACT = 0.6     # Fracción de la animación en la que llega el golpe


def grip(hand, handle, edge):
    """Manos sobre el mango. hand: muñeca derecha; handle: hacia la cabeza de la herramienta; edge: hacia el filo."""
    b = norm(handle)
    k = norm(sub(edge, mul(b, dot(edge, b))))  # Nudillos: hacia el filo, perpendiculares al mango
    palm = cross(k, b)                         # palma × nudillos = mango (ver enemy_anims.py)
    return {"_grip": (hand, b, k), "hand_r": hand, "palm_r": palm, "knuckle_r": k,
            "hand_l": add(hand, mul(b, -HAND_GAP)), "palm_l": mul(palm, -1.0), "knuckle_l": k}


BASE = {
    "pelvis_pos": V(0, 0, -7), "pelvis_rot": (8.0, 0.0, 0.0), "spine_rot": (0.0, 8.0, 0.0), "head_rot": (-6.0, 0.0, 0.0),
    "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0),
    "hand_l_frame": 1.0, "hand_r_frame": 1.0,
    "elbow_l": V(-0.3, -1, -0.8), "elbow_r": V(-0.3, 1, -0.8),
    "fist_l": 1.0, "fist_r": 1.0, "extend_l": 0.0, "extend_r": 0.0,
    "foot_l": V(18, -16, 8.2), "foot_r": V(-14, 18, 8.2), "foot_l_frame": 0.0, "foot_r_frame": 0.0,
    "foot_l_rot": (-5.0, 0.0, 0.0), "foot_r_rot": (30.0, 0.0, 0.0),
    "knee_l": V(1, -0.2, 0), "knee_r": V(1, 0.4, 0),
}


def pose(hand, handle, edge, **changes):
    d = dict(BASE)
    d.update(grip(hand, handle, edge))
    d.update(changes)
    return d


def key(hand, handle, edge, **changes):
    d = grip(hand, handle, edge)
    d.update(changes)
    return d


def mine(name="GA_Picar", low=0.0):
    # Pico: sube por encima del hombro derecho con la espalda arqueada y cae delante doblando las rodillas.
    # low: cm que baja el golpe (rocas anchas, bajas por el borde); se agacha más para llegar. Sin bajar, la punta
    # queda a 60 cm del suelo y 70 cm por delante (PickTipHeights y PickTipForward en DefaultGame.ini).
    length = 1.1
    hit = length * CONTACT
    rest = pose(V(36, 8, 112), V(0.6, 0.05, 0.8), V(0.8, 0, -0.6))
    return {"name": name, "length": length, "contact": hit, "weapon": 62, "keys": [
        (0.0, rest),
        (0.18, key(V(30, 12, 142), V(0.1, 0.1, 1), V(1, 0, 0), spine_rot=(6, -2, 0), pelvis_pos=V(-2, 0, -6))),
        (0.40, key(V(10, 14, 174), V(-0.75, 0.1, 0.65), V(0.65, 0, 0.75), pelvis_pos=V(-5, 0, -4), pelvis_rot=(16, -3, 0),
                   spine_rot=(12, -14, 0), head_rot=(-20, 4, 0), clav_r=(0, 10), clav_l=(6, 8),
                   elbow_l=V(0.2, -1, -0.2), elbow_r=V(0, 1, -0.1))),
        (0.50, key(V(12, 14, 176), V(-0.85, 0.1, 0.5), V(0.5, 0, 0.85), spine_rot=(12, -16, 0))),
        (hit, dict(key(V(50, 5, 112 - low), V(0.96, 0, -0.28), V(-0.28, 0, -0.96), pelvis_pos=V(5, 0, -17 - low * 0.5),
                       pelvis_rot=(2, 10 + low * 0.2, 0), spine_rot=(-4, 26 + low * 0.4, 0), head_rot=(2, -14, 0), clav_r=(12, 0), clav_l=(8, 0),
                       elbow_l=V(-0.3, -1, -0.6), elbow_r=V(-0.2, 1, -0.6)), _snap=True)),
        (hit + 0.06, key(V(49, 5, 109 - low), V(0.95, 0, -0.32), V(-0.32, 0, -0.95), pelvis_pos=V(5, 0, -18 - low * 0.5))),
        (0.88, key(V(44, 6, 114 - low * 0.4), V(0.85, 0, 0.3), V(0.3, 0, -0.85), pelvis_pos=V(3, 0, -12 - low * 0.2), pelvis_rot=(5, 4, 0),
                   spine_rot=(0, 16, 0), head_rot=(-4, -6, 0), clav_r=(4, 0), clav_l=(3, 0))),
        (length, rest),
    ]}


def mine_mid():
    return mine("GA_PicarMedio", 20.0)


def mine_low():
    return mine("GA_PicarBajo", 40.0)


def chop():
    # Hacha: se carga atrás a la derecha girando la cadera y corta de lado, a la altura de la cintura.
    length = 1.1
    hit = length * CONTACT
    rest = pose(V(36, 14, 112), V(0.5, 0.4, 0.75), V(0.5, -0.8, 0.1))
    return {"name": "GA_Talar", "length": length, "contact": hit, "weapon": 62, "keys": [
        (0.0, rest),
        (0.20, key(V(28, 26, 122), V(0.0, 0.7, 0.7), V(0.9, -0.3, 0.3), pelvis_rot=(24, 0, 0), spine_rot=(16, 4, 0),
                   head_rot=(-30, 0, 0))),
        (0.42, key(V(12, 36, 134), V(-0.55, 0.6, 0.6), V(0.8, 0.5, 0.2), pelvis_pos=V(-4, 3, -9), pelvis_rot=(38, 0, 0),
                   spine_rot=(28, 0, 2), head_rot=(-52, 2, 0), clav_l=(14, 2), clav_r=(-4, 4),
                   elbow_l=V(0.1, -0.8, -0.8), elbow_r=V(-0.6, 1, 0), foot_l_rot=(8, -8, 0))),
        (0.50, key(V(10, 37, 135), V(-0.65, 0.55, 0.5), V(0.7, 0.65, 0.2), spine_rot=(30, 0, 2))),
        (hit, dict(key(V(47, 6, 106), V(0.97, 0.2, -0.1), V(0.2, -0.97, 0), pelvis_pos=V(5, -2, -13), pelvis_rot=(-14, 4, 0),
                       spine_rot=(-14, 16, 0), head_rot=(22, -8, 0), clav_l=(4, 0), clav_r=(14, 0),
                       elbow_l=V(-0.6, -1, -0.2), elbow_r=V(-0.1, 0.8, -0.8), foot_l_rot=(-5, 0, 0),
                       foot_r_rot=(12, -12, 0), foot_r=V(-12, 17, 10)), _snap=True)),
        (hit + 0.06, key(V(46, 3, 105), V(0.98, 0.12, -0.1), V(0.12, -0.98, 0), pelvis_rot=(-16, 4, 0))),
        (0.88, key(V(41, 10, 110), V(0.85, 0.35, 0.35), V(0.35, -0.9, 0), pelvis_pos=V(2, 0, -9), pelvis_rot=(0, 2, 0),
                   spine_rot=(-4, 11, 0), head_rot=(4, -4, 0), clav_r=(5, 0), clav_l=(1, 0), foot_r=V(-14, 18, 8.2),
                   foot_r_rot=(30, 0, 0))),
        (length, rest),
    ]}


def process():
    # Procesar el tronco: dos hachazos cortos hacia abajo, con las piernas abiertas y el cuerpo inclinado.
    length = 1.5
    down = dict(pelvis_pos=V(4, 0, -26), pelvis_rot=(4, 16, 0), spine_rot=(0, 34, 0), head_rot=(0, -12, 0),
                clav_r=(12, 0), clav_l=(10, 0))
    up = dict(pelvis_pos=V(-1, 0, -14), pelvis_rot=(10, 4, 0), spine_rot=(6, 6, 0), head_rot=(-12, 10, 0),
              clav_r=(0, 4), clav_l=(4, 4))
    rest = pose(V(36, 8, 108), V(0.7, 0.05, 0.7), V(0.7, 0, -0.7))
    hit_pose = (V(48, 5, 74), V(0.88, 0, -0.47), V(-0.47, 0, -0.88))
    up_pose = (V(24, 12, 142), V(-0.2, 0.1, 1), V(1, 0, 0.2))
    return {"name": "GA_Procesar", "length": length, "contact": 0.5, "weapon": 62, "keys": [
        (0.0, rest),
        (0.32, key(*up_pose, **up)),
        (0.5, dict(key(*hit_pose, **down), _snap=True)),
        (0.58, key(*hit_pose)),
        (0.86, key(*up_pose, **up)),
        (1.04, dict(key(*hit_pose, **down), _snap=True)),
        (1.14, key(*hit_pose)),
        (length, rest),
    ]}


def follow_arc(anim):
    """Añade claves intermedias donde el mango gira mucho: entre dos claves lejanas la interpolación acercaría las
    manos (cada una va por su cuenta en línea recta); aquí el mango gira como una pieza y las manos lo siguen."""
    out, cur = [], dict(DEFAULTS)
    for time, k in anim["keys"]:
        prev, cur = cur, dict(cur)
        cur.pop("_snap", None)
        cur.update(k)
        if out:
            (h0, b0, k0), (h1, b1, k1) = prev["_grip"], cur["_grip"]
            turn = qframes(frame(b0, k0), frame(b1, k1))
            angle = 2 * math.degrees(math.acos(min(1.0, abs(turn[3]))))
            steps = int(angle / 22) + 1
            t0 = out[-1][0]
            for i in range(1, steps):
                u = i / steps
                # Hacia el golpe se acelera: las claves se juntan al final.
                when = u ** 0.6 if k.get("_snap") else u
                q = _qslerp((0.0, 0.0, 0.0, 1.0), turn, u)
                mid = {n: _lerp_value(prev[n], cur[n], u) for n in DEFAULTS}
                mid.update(grip(lerp(h0, h1, u), qrot(q, b0), qrot(q, k0)))
                out.append((t0 + (time - t0) * when, mid))
        out.append((time, dict(cur)))
    return dict(anim, keys=out)


ALL = [mine, mine_mid, mine_low, chop, process]


def all_anims():
    import fist_anims
    return [fist_anims._snap_to_frames(follow_arc(f())) for f in ALL]
