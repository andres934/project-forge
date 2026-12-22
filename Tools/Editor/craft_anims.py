"""Animaciones de fabricación (hito 10): forjar, fundir, serrar y tallar. Diseñadas a mano por claves, sin terceros.

Mismo formato que gather_anims.py. En forjar y tallar el juego reproduce una pasada por golpe y el contacto tiene que
caer en el impacto del núcleo (contact / length = 0.6). Fundir y serrar duran lo que una unidad procesada (3 s).

La mano derecha lleva la herramienta: handle es la dirección del mango (hacia la cabeza) y edge la de los nudillos,
que es hacia donde pega el martillo o apunta la sierra (ver ShowCraftTool en ForgeCharacterGathering.cpp).
"""
from forge_pose import V, cross, dot, mul, norm, sub

CONTACT = 0.6


def tool(hand, handle, edge):
    b = norm(handle)
    k = norm(sub(edge, mul(b, dot(edge, b))))
    return {"hand_r": hand, "palm_r": cross(k, b), "knuckle_r": k}


def left(hand, palm, knuckle):
    return {"hand_l": hand, "palm_l": palm, "knuckle_l": knuckle}


BASE = {
    "pelvis_pos": V(0, 0, -6), "pelvis_rot": (6.0, 3.0, 0.0), "spine_rot": (0.0, 16.0, 0.0), "head_rot": (-4.0, 12.0, 0.0),
    "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0),
    "hand_l_frame": 1.0, "hand_r_frame": 1.0,
    "elbow_l": V(-0.4, -1, -0.6), "elbow_r": V(-0.5, 1, -0.6),
    "fist_l": 1.0, "fist_r": 1.0, "extend_l": 0.0, "extend_r": 0.0,
    "foot_l": V(16, -16, 8.2), "foot_r": V(-12, 18, 8.2), "foot_l_frame": 0.0, "foot_r_frame": 0.0,
    "foot_l_rot": (-5.0, 0.0, 0.0), "foot_r_rot": (30.0, 0.0, 0.0),
    "knee_l": V(1, -0.2, 0), "knee_r": V(1, 0.4, 0),
}


def pose(*parts, **changes):
    d = dict(BASE)
    for p in parts:
        d.update(p)
    d.update(changes)
    return d


def key(*parts, **changes):
    d = {}
    for p in parts:
        d.update(p)
    d.update(changes)
    return d


def forge():
    # Martillazo sobre el yunque (80 cm de alto): la izquierda sujeta la pieza, la derecha sube junto a la oreja y cae.
    length = 1.1
    hit = length * CONTACT
    hold = left(V(40, -20, 97), V(0.1, 0.9, -0.4), V(0.9, -0.1, -0.35))
    rest = pose(tool(V(36, 18, 116), V(0.75, -0.1, 0.65), V(0.65, 0, -0.75)), hold)
    return {"name": "CA_Forjar", "length": length, "contact": hit, "weapon": 32, "keys": [
        (0.0, rest),
        (0.20, key(tool(V(24, 26, 138), V(0.25, 0.0, 1), V(1, 0, -0.25)), pelvis_pos=V(-1, 0, -5), spine_rot=(6, 11, 0),
                   head_rot=(-8, 16, 0), clav_r=(0, 6))),
        (0.42, key(tool(V(6, 30, 160), V(-0.55, 0.05, 0.85), V(0.85, 0, 0.55)), pelvis_pos=V(-3, 0, -4), pelvis_rot=(12, 1, 0),
                   spine_rot=(16, 4, 2), head_rot=(-20, 20, 0), clav_r=(-4, 12), elbow_r=V(-0.3, 1, 0.1))),
        (0.50, key(tool(V(5, 31, 162), V(-0.7, 0.05, 0.7), V(0.7, 0, 0.7)), spine_rot=(17, 3, 2))),
        (hit, dict(key(tool(V(42, 8, 94), V(0.97, -0.12, -0.05), V(-0.05, 0, -1)), pelvis_pos=V(3, 0, -12), pelvis_rot=(-2, 7, 0),
                       spine_rot=(-7, 24, 0), head_rot=(2, 8, 0), clav_r=(12, 0), elbow_r=V(-0.4, 1, -0.6)), _snap=True)),
        (hit + 0.07, key(tool(V(41, 9, 101), V(0.93, -0.1, 0.25), V(0.25, 0, -1)), pelvis_pos=V(2, 0, -11))),
        (0.90, key(tool(V(38, 14, 110), V(0.85, -0.1, 0.45), V(0.45, 0, -0.85)), pelvis_pos=V(1, 0, -8), pelvis_rot=(3, 4, 0),
                   spine_rot=(-2, 18, 0), head_rot=(-2, 11, 0), clav_r=(3, 0))),
        (length, rest),
    ]}


def smelt():
    # Fuelle del horno: las dos manos sobre el mismo mango, abajo con el peso del cuerpo y arriba más despacio.
    length = 3.0

    def bar(fwd, up):
        return key(tool(V(fwd, 13, up), V(0.1, -1, 0), V(1, 0.1, -0.2)), left(V(fwd, -13, up), V(0, 0, -1), V(1, 0, -0.2)))

    up = dict(pelvis_pos=V(-2, 0, -5), pelvis_rot=(4, 0, 0), spine_rot=(2, 4, 0), head_rot=(-4, 4, 0), clav_l=(0, 6), clav_r=(0, 6))
    down = dict(pelvis_pos=V(4, 0, -18), pelvis_rot=(6, 10, 0), spine_rot=(-2, 26, 0), head_rot=(0, -14, 0), clav_l=(6, -2), clav_r=(6, -2))
    rest = pose(bar(40, 120), **up)
    keys = [(0.0, rest)]
    for i in range(3):
        t = float(i)
        keys += [(t + 0.38, key(bar(44, 84), **down)), (t + 0.50, key(bar(44, 83)))]
        keys += [(t + 0.95, key(bar(40, 119), **up))] if i < 2 else [(length, rest)]
    return {"name": "CA_Fundir", "length": length, "contact": 0.0, "keys": keys}


def saw():
    # Sierra: la izquierda aprieta el tablón contra el banco; tira larga hacia delante y vuelta, cuatro veces.
    # La mano va siempre a la misma altura y con la hoja tumbada: los dientes corren a ras del tablero (95 cm) sin hundirse.
    length = 3.0
    hold = left(V(42, -24, 96), V(0, 0.1, -1), V(1, 0.2, 0))

    def at(fwd, up):
        return tool(V(fwd, 15, up), V(-0.21, 0, 0.98), V(0.98, 0, 0.21))

    back = dict(spine_rot=(12, 24, 0), pelvis_pos=V(-2, 0, -11), pelvis_rot=(12, 6, 0), head_rot=(-16, 0, 0), clav_r=(-6, 0),
                elbow_r=V(-1, 0.5, 0.1))
    front = dict(spine_rot=(-6, 32, 0), pelvis_pos=V(4, 0, -13), pelvis_rot=(4, 8, 0), head_rot=(8, -6, 0), clav_r=(12, 0),
                 elbow_r=V(-0.8, 0.8, -0.2))
    rest = pose(at(20, 112.5), hold, **back)
    keys = [(0.0, rest)]
    for i in range(4):
        t = i * length / 4
        keys.append((t + 0.34, key(at(46, 112.5), **front)))
        keys.append((t + 0.75, rest if i == 3 else key(at(18, 112.5), **back)))
    return {"name": "CA_Serrar", "length": length, "contact": 0.0, "weapon": 0, "keys": keys}


def carve():
    # Maza y formón: golpe corto desde el codo sobre el formón que sostiene la izquierda.
    length = 1.1
    hit = length * CONTACT
    chisel = left(V(44, -7, 104), V(0.3, 0.9, 0), V(0.9, -0.3, -0.25))
    rest = pose(tool(V(32, 20, 122), V(0.8, -0.2, 0.55), V(0.55, 0, -0.8)), chisel, spine_rot=(0, 22, 0), head_rot=(-4, 4, 0))
    return {"name": "CA_Tallar", "length": length, "contact": hit, "weapon": 32, "keys": [
        (0.0, rest),
        (0.40, key(tool(V(18, 25, 142), V(0.0, 0.0, 1), V(1, 0, 0)), pelvis_pos=V(-1, 0, -6), spine_rot=(8, 16, 0),
                   head_rot=(-12, 10, 0), clav_r=(-2, 8))),
        (0.50, key(tool(V(17, 25, 143), V(-0.15, 0.0, 1), V(1, 0, 0.15)))),
        (hit, dict(key(tool(V(26, 8, 122), V(0.97, -0.25, 0.0), V(0, 0, -1)), pelvis_pos=V(1, 0, -9), spine_rot=(-4, 25, 0),
                       head_rot=(2, 2, 0), clav_r=(6, 0)), _snap=True)),
        (hit + 0.07, key(tool(V(26, 9, 127), V(0.95, -0.25, 0.25), V(0.25, 0, -0.95)))),
        (length, rest),
    ]}


ALL = [forge, smelt, saw, carve]


def all_anims():
    import fist_anims
    return [fist_anims._snap_to_frames(f()) for f in ALL]
