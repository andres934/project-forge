"""Contraataques del golpeador con ritmo de anime (Paola, 25 dic): la respuesta a un parry o a un esquive perfecto.

El contraataque no empieza en la guardia: empieza donde acaba la defensa. El parry deja el brazo izquierdo arriba y el cuerpo ya
girado, y el esquive deja el cuerpo pegado al suelo; de ahí sale cada golpe, sin recolocarse. Los tiempos van con
forge::answerAction (Combat.cpp): si cambian aquí, cambian allí. El cruce hasta el enemigo lo lleva el código.
"""
from fist_anims import GUARD
from forge_pose import V

F = 1.0 / 60.0
HOME = dict(GUARD, extend_l=0.0, extend_r=0.0)

# Fotogramas: preparación, recuperación y lo que aguanta la pose (forge::answerAction).
RISE = (18, 30, 14)
THRUST = (13, 28, 14)

# El desvío: el antebrazo izquierdo barre hacia fuera y arriba, y el cuerpo gira cargando el puño derecho.
DEFLECT = dict(HOME, pelvis_pos=V(-6, 2, -20), pelvis_rot=(44, 2, 0), spine_rot=(16, 6, 4), head_rot=(-54, -6, 0),
               clav_l=(10, 12), hand_l=V(38, -24, 163), hand_l_frame=1.0, elbow_l=V(-.1, -1, -.5), palm_l=V(.6, -.8, 0), fist_l=0.0,
               clav_r=(-10, 0), hand_r=V(-10, 26, 118), hand_r_frame=1.0, elbow_r=V(-1, .4, -.1), palm_r=V(0, -.3, 1),
               foot_l=V(22, -14, 8.2), foot_r=V(-34, 18, 8.2), foot_r_rot=(58, 0, 0))


def parry():
    return {"name": "FA_A_Parry", "length": 26 * F, "contact": 0.0, "keys": [
        (0.0, HOME),
        (2 * F, dict(DEFLECT, hand_l=V(44, 10, 150), pelvis_rot=(28, 2, 0), spine_rot=(0, 10, 0), head_rot=(-24, -10, 0))),
        (5 * F, dict(DEFLECT, _snap=True)),
        (14 * F, dict(DEFLECT, hand_l=V(37, -27, 165), pelvis_pos=V(-7, 2, -22))),
        (26 * F, HOME),
    ]}


def thrust():
    """Tras el parry: la mano izquierda se queda arriba con el arma del otro y el puño derecho entra por debajo, al estómago."""
    hit, end = THRUST[0] * F, sum(THRUST) * F
    coil = dict(DEFLECT, pelvis_pos=V(-14, 3, -34), pelvis_rot=(60, 6, 0), spine_rot=(24, 12, 4), head_rot=(-76, -14, 0),
                hand_l=V(33, -29, 168), hand_r=V(-28, 26, 104), foot_l=V(26, -14, 8.2), foot_r=V(-42, 18, 8.2))
    strike = dict(HOME, _snap=True, extend_r=1.0, pelvis_pos=V(26, 0, -36), pelvis_rot=(-30, 16, 0), spine_rot=(-30, 14, 0),
                  head_rot=(60, -28, 0), clav_r=(28, -2), hand_r=V(106, 4, 112), hand_r_frame=1.0, elbow_r=V(0, 1, -.2), palm_r=V(0, 0, -1),
                  clav_l=(-6, 14), hand_l=V(4, -40, 172), hand_l_frame=1.0, elbow_l=V(-.6, -1, -.1), palm_l=V(.6, -.8, 0), fist_l=0.0,
                  foot_l=V(56, -13, 8.2), foot_r=V(-46, 16, 14), foot_r_rot=(8, -48, 0), knee_r=V(1, .1, 0))
    return {"name": "FA_A_ContraParry", "length": end, "contact": hit, "keys": [
        (0.0, DEFLECT),
        (5 * F, coil),
        (9 * F, dict(coil, pelvis_pos=V(-16, 3, -38), hand_r=V(-31, 27, 103))),
        (hit, strike),
        (hit + 4 * F, dict(strike, _snap=False, hand_r=V(109, 4, 112), pelvis_pos=V(28, 0, -37))),
        (hit + 20 * F, dict(strike, _snap=False)),
        (hit + 31 * F, dict(HOME, pelvis_pos=V(12, 0, -18), foot_l=V(32, -12, 8.2), foot_r=V(-26, 15, 13), hand_r=V(44, 10, 146), hand_l=V(16, -18, 154))),
        (end, HOME),
    ]}


def rise():
    """Tras el esquive perfecto: sale agazapado desde el suelo, cruza rozándolo con el puño atrás y sube entero en un gancho."""
    hit, end = RISE[0] * F, sum(RISE) * F
    crouch = dict(HOME, pelvis_pos=V(-10, 3, -52), pelvis_rot=(56, 22, 0), spine_rot=(18, 24, 6), head_rot=(-74, -34, 0),
                  clav_r=(-14, -4), hand_r=V(-34, 30, 58), hand_r_frame=1.0, elbow_r=V(-1, .5, .4), palm_r=V(0, -.4, 1),
                  hand_l=V(44, -14, 96), hand_l_frame=1.0, elbow_l=V(-.1, -1, -.2), palm_l=V(.8, 0, -.5), fist_l=0.0,
                  foot_l=V(34, -14, 8.2), foot_l_rot=(4, 0, 0), foot_r=V(-46, 18, 11), foot_r_rot=(54, -24, 0))
    skim = dict(crouch, pelvis_pos=V(8, 2, -50), pelvis_rot=(40, 34, 0), spine_rot=(10, 28, 4), head_rot=(-50, -50, 0),
                hand_r=V(-22, 30, 44), hand_l=V(58, -20, 92), foot_l=V(48, -12, 8.2), foot_r=V(-58, 16, 18), foot_r_rot=(20, -58, 0))
    strike = dict(HOME, _snap=True, extend_r=0.62, pelvis_pos=V(34, 0, -4), pelvis_rot=(-22, -6, -4), spine_rot=(-30, -4, -8), head_rot=(50, 18, 0),
                  clav_r=(16, 22), hand_r=V(80, 3, 164), hand_r_frame=1.0, elbow_r=V(-.1, .3, -1), palm_r=V(-1, 0, .3), knuckle_r=V(.3, 0, 1),
                  clav_l=(-14, 0), hand_l=V(-6, -32, 104), hand_l_frame=1.0, elbow_l=V(-1, -.5, .1), fist_l=1.0,
                  foot_l=V(42, -12, 9.5), foot_l_rot=(0, -8, 0), foot_r=V(8, 14, 16), foot_r_rot=(8, -38, 0))
    high = dict(strike, _snap=False, extend_r=0.75, pelvis_pos=V(35, 0, 1), hand_r=V(62, 4, 190), spine_rot=(-34, -14, -8), head_rot=(56, 26, 0))
    return {"name": "FA_A_ContraEsquive", "length": end, "contact": hit, "keys": [
        (0.0, dict(crouch, pelvis_pos=V(-6, 2, -44))),
        (6 * F, crouch),
        (11 * F, skim),
        (15 * F, dict(skim, pelvis_pos=V(18, 1, -44), hand_r=V(6, 24, 52))),
        (hit, strike),
        (hit + 4 * F, high),
        (hit + 18 * F, dict(high, pelvis_pos=V(34, 0, -2), hand_r=V(60, 5, 187))),
        (hit + 31 * F, dict(HOME, pelvis_pos=V(14, 0, -14), foot_l=V(28, -12, 8.2), foot_r=V(-18, 14, 12), hand_r=V(38, 10, 166), hand_l=V(18, -16, 146))),
        (end, HOME),
    ]}


ALL = [parry, thrust, rise]
