"""Animaciones de objetos (hito 11): beber una poción. Diseñada a mano por claves, sin terceros.

Mismo formato que craft_anims.py. El juego la mezcla sobre la locomoción (solo el torso y los brazos, ver
GetChargePose en ForgeCharacterCombat.cpp) y la estira a lo que dure beber (PotionDrinkSeconds). Bebe la izquierda:
la derecha sigue con la espada en la mano.
"""
from craft_anims import key, left, pose, tool
from forge_pose import V


def drink():
    length = 0.8
    guard = tool(V(20, 24, 100), V(0.75, 0, 0.65), V(0.65, 0, -0.75))
    # Las posiciones son de la muñeca: el puño queda unos 8 cm por encima, a la altura de la boca.
    # La mano sale de la cadera, sube con el frasco a la boca, lo inclina con la cabeza atrás y vuelve.
    hip = left(V(14, -24, 96), V(0.1, 1, 0), V(1, 0, -0.3))
    mouth = left(V(19, -8, 146), V(-0.25, 0.95, 0), V(0.85, 0.2, 0.45))
    tilt = left(V(18, -7, 151), V(-0.15, 0.95, -0.2), V(0.45, 0.1, 0.9))
    rest = pose(guard, hip, spine_rot=(2.0, 6.0, 0.0), head_rot=(-2.0, 4.0, 0.0), elbow_l=V(-0.2, -1, -0.7))
    return {"name": "SA_Beber", "length": length, "contact": 0.0, "weapon": 0, "keys": [
        (0.0, rest),
        (0.24, key(mouth, spine_rot=(3, 2, 0), head_rot=(2, 0, 0), clav_l=(4, 6), elbow_l=V(0.1, -1, -0.5))),
        (0.36, key(tilt, spine_rot=(8, 0, 0), head_rot=(18, 0, 0), clav_l=(4, 10), elbow_l=V(0.2, -1, -0.1))),
        (0.58, key(tilt, spine_rot=(10, 0, 0), head_rot=(22, 0, 0))),
        (length, rest),
    ]}


def all_anims():
    import fist_anims
    return [fist_anims._snap_to_frames(drink())]
