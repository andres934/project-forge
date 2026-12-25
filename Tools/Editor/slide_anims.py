"""Esquive a ras de suelo (Paola, 25 dic): el cuerpo se deja caer, se desliza rozando el suelo y se levanta frenando.

Vale para cualquier personaje: ni puños ni elemento. Hay uno por dirección respecto a donde mira, que con un enemigo fijado
es siempre él. La cápsula la mueve el código (forge/Dodge.h): los primeros TRAVEL segundos son el recorrido y el resto, la
frenada, que se corta en cuanto se hace otra cosa.
"""
from fist_anims import GUARD
from forge_pose import V

F = 1.0 / 60.0
TRAVEL = 12 * F   # Lo mismo que SlideTravelSeconds en ForgeCharacter.h: la animación se ajusta a lo que dure el esquive
LENGTH = 42 * F
HOME = dict(GUARD, extend_l=0.0, extend_r=0.0)


def _feet(left, right, left_rot=(10, 0, 0), right_rot=(40, 0, 0)):
    return {"foot_l": V(*left), "foot_r": V(*right), "foot_l_rot": left_rot, "foot_r_rot": right_rot}


def _mirror(pose):
    """La misma pose vista en un espejo: izquierda por derecha."""
    swap = {"_l": "_r", "_r": "_l"}
    out = {}
    for key, value in pose.items():
        head, side, tail = key, "", ""
        for mark in swap:
            if key.endswith(mark) or mark + "_" in key and not key.startswith(("pelvis", "spine", "head")):
                head, _, tail = key.partition(mark)
                side = swap[mark]
                break
        if isinstance(value, tuple) and len(value) == 3:
            value = (-value[0], value[1], -value[2] if key.endswith("_rot") else value[2])
        out[head + side + tail] = value
    return out


# Frenada: baja, un pie delante y otro atrás, la mano casi en el suelo y la vista en el enemigo.
BRAKE = dict(HOME, pelvis_pos=V(-4, 0, -42), pelvis_rot=(34, 20, 0), spine_rot=(4, 24, 0), head_rot=(-38, -38, 0),
             hand_r=V(36, 26, 42), hand_r_frame=1.0, elbow_r=V(-.4, 1, .2), hand_l=V(-30, -40, 114), hand_l_frame=1.0, elbow_l=V(-1, -.5, .6),
             **_feet((42, -16, 8.2), (-48, 18, 8.2), (10, 0, 0), (60, 0, 0)))

# Hacia atrás: se deja caer de espaldas y la mano de atrás abre camino.
BACK = dict(HOME, pelvis_pos=V(-30, 0, -62), pelvis_rot=(16, -44, 0), spine_rot=(-6, -20, 0), head_rot=(-10, 46, 0),
            hand_r=V(-72, 30, 22), hand_r_frame=1.0, elbow_r=V(-.6, 1, .3), hand_l=V(20, -34, 92), hand_l_frame=1.0, elbow_l=V(-.3, -1, -.2),
            **_feet((62, -10, 8.2), (-16, 18, 8.2), (10, 30, 0), (50, 0, 0)))

# Hacia delante: los pies por delante, tumbado hacia atrás, por debajo del golpe.
FORWARD = dict(HOME, pelvis_pos=V(-16, 0, -64), pelvis_rot=(24, -34, 0), spine_rot=(-10, -14, 0), head_rot=(-14, 38, 0),
               hand_r=V(-62, 34, 20), hand_r_frame=1.0, elbow_r=V(-.6, 1, .3), hand_l=V(26, -40, 84), hand_l_frame=1.0, elbow_l=V(-.2, -1, 0),
               **_feet((74, -8, 9), (10, 22, 8.2), (6, 28, 0), (60, 0, 0)))

# De lado (izquierda): una pierna estirada hacia donde va, la otra doblada debajo y la mano contraria rozando el suelo.
LEFT = dict(HOME, pelvis_pos=V(-6, 6, -63), pelvis_rot=(6, 10, 28), spine_rot=(6, 12, 20), head_rot=(-12, -18, -42),
            hand_r=V(2, 80, 20), hand_r_frame=1.0, elbow_r=V(-.6, 1, .5), hand_l=V(34, -34, 104), hand_l_frame=1.0, elbow_l=V(-.2, -1, 0),
            **_feet((8, -70, 8.2), (-10, 18, 8.2), (-30, 0, 0), (40, 0, 0)))
RIGHT = _mirror(LEFT)


def _slide(name, low):
    def toward(share, up=0.0):
        """Camino de la guardia al fondo del deslizamiento."""
        pose = dict(low)
        for part in ("pelvis_pos", "pelvis_rot", "spine_rot", "head_rot", "foot_l", "foot_r"):
            pose[part] = tuple(a + (b - a) * share for a, b in zip(HOME[part], low[part]))
        pose["pelvis_pos"] = tuple(a + b for a, b in zip(pose["pelvis_pos"], V(0, 0, up)))
        return pose

    rise = dict(BRAKE)
    for part in ("foot_l", "foot_r"):
        rise[part] = tuple((a + b) / 2 + c for a, b, c in zip(low[part], BRAKE[part], V(0, 0, 5)))
    rise["pelvis_pos"] = tuple((a + b) / 2 for a, b in zip(low["pelvis_pos"], BRAKE["pelvis_pos"]))
    return {"name": name, "length": LENGTH, "contact": 0.0, "keys": [
        (0.0, HOME),
        (3 * F, toward(0.7)),
        (6 * F, low),
        (TRAVEL, dict(low, pelvis_pos=tuple(a + b for a, b in zip(low["pelvis_pos"], V(0, 0, 2))))),
        (16 * F, rise),
        (20 * F, BRAKE),
        (27 * F, dict(BRAKE, pelvis_pos=V(-5, 0, -44))),
        (35 * F, dict(HOME, pelvis_pos=V(0, 0, -18), foot_r=V(-34, 16, 13), foot_l=V(26, -14, 8.2))),
        (LENGTH, HOME),
    ]}


def slide_forward():
    return _slide("FA_S_Delante", FORWARD)


def slide_back():
    return _slide("FA_S_Atras", BACK)


def slide_left():
    return _slide("FA_S_Izquierda", LEFT)


def slide_right():
    return _slide("FA_S_Derecha", RIGHT)


ALL = [slide_forward, slide_back, slide_left, slide_right]
