"""Combo y remate del golpeador con ritmo de anime (24 dic): mismas duraciones e impactos que el combo aprobado, otro reparto.

La diferencia está en CUÁNDO se mueve el cuerpo, no en cuánto dura el golpe:
  1. Carga: en 3–5 fotogramas llega a una pose exagerada y muy legible (peso atrás, hombro escondido, línea del cuerpo clara).
  2. Quietud: se queda casi parado en ella (deriva un poco, nunca congelado del todo).
  3. Latigazo: de la carga al brazo estirado en 2–3 fotogramas, sin poses intermedias.
  4. Pose de impacto: la sostiene hasta que sale el golpe siguiente; solo sin más clics vuelve a la guardia.
Los pies y el avance son los del plan de pasos aprobado (flow_anims.STEP_PLANS, clave «steps»). Las originales no se tocan:
ForgeAnime 0 vuelve a ellas. Los tiempos son los del núcleo (Combat.cpp, y Drama.h para el remate) por TIME_SCALE.
"""
from fist_anims import GUARD, T
from flow_anims import ARMS_GUARD
from forge_pose import V

F = 1.0 / 60.0  # Un fotograma

_BACK = dict(ARMS_GUARD, pelvis_pos=GUARD["pelvis_pos"], pelvis_rot=GUARD["pelvis_rot"], spine_rot=GUARD["spine_rot"],
             head_rot=GUARD["head_rot"])


def jab():
    hit = T(0.10)
    coil = {"pelvis_pos": V(-4, 0, -13), "pelvis_rot": (4, 4, 0), "spine_rot": (-24, 14, 3), "head_rot": (20, -14, 0),
            "clav_l": (-10, 2), "hand_l": V(12, -17, 141), "elbow_l": V(-0.9, -0.6, -0.6), "palm_l": V(0, 0.8, 0.4),
            "hand_r": V(27, 7, 154)}
    strike = {"_snap": True, "extend_l": 1.0, "pelvis_pos": V(15, 0, -13), "pelvis_rot": (38, 5, 0), "spine_rot": (16, 9, -3),
              "head_rot": (-54, -10, 0), "clav_l": (24, 3), "hand_l": V(74, -2, 147), "hand_l_frame": 1.0,
              "elbow_l": V(0, -1, -0.4), "palm_l": V(0, 0, -1), "clav_r": (-6, 0), "hand_r": V(14, 14, 150)}
    return {"name": "FA_A_Jab", "steps": "FA_Jab", "length": T(0.28), "contact": hit, "keys": [
        (0.0, GUARD),
        (3 * F, coil),
        (6 * F, dict(coil, pelvis_pos=V(-5, 0, -14), hand_l=V(10, -18, 140))),
        (hit, strike),
        (hit + 0.05, {"hand_l": V(76, -2, 146.5), "pelvis_pos": V(16, 0, -13.5)}),
        (T(0.19), {"extend_l": 0.9, "hand_l": V(73, -3, 147), "pelvis_pos": V(14, 0, -12)}),
        (T(0.28), _BACK),
    ]}


def directo_cuerpo():
    hit = T(0.10)
    coil = {"pelvis_pos": V(-3, 0, -26), "pelvis_rot": (40, 6, 0), "spine_rot": (14, 24, -4), "head_rot": (-50, -24, 0),
            "clav_r": (-12, 0), "hand_r": V(-4, 23, 112), "hand_r_frame": 0.6, "elbow_r": V(-1, 0.5, -0.1),
            "palm_r": V(0, -0.4, 1), "hand_l": V(34, -6, 158)}
    strike = {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(13, 0, -30), "pelvis_rot": (-24, 8, 0), "spine_rot": (-34, 24, 4),
              "head_rot": (54, -28, 0), "clav_r": (24, 2), "hand_r": V(80, 4, 110), "hand_r_frame": 1.0,
              "elbow_r": V(0, 1, -0.3), "palm_r": V(0, 0, -1), "hand_l": V(20, -15, 160)}
    return {"name": "FA_A_DirectoCuerpo", "steps": "FA_DirectoCuerpo", "length": T(0.30), "contact": hit, "keys": [
        (0.0, GUARD),
        (3 * F, coil),
        (6 * F, dict(coil, pelvis_pos=V(-4, 0, -28), hand_r=V(-7, 24, 111))),
        (hit, strike),
        (hit + 0.05, {"hand_r": V(82, 4, 109), "pelvis_pos": V(14, 0, -31)}),
        (T(0.20), {"extend_r": 0.9, "hand_r": V(78, 4, 111), "pelvis_pos": V(12, 0, -28)}),
        (T(0.30), _BACK),
    ]}


def gancho():
    hit = T(0.14)
    coil = {"pelvis_pos": V(-2, -3, -20), "pelvis_rot": (-6, 6, -4), "spine_rot": (-38, 14, -8), "head_rot": (42, -14, 6),
            "clav_l": (-14, 4), "hand_l": V(2, -44, 134), "hand_l_frame": 0.7, "elbow_l": V(-1, -0.8, 0.2),
            "palm_l": V(0.3, 0.6, -0.6), "hand_r": V(27, 6, 158)}
    strike = {"_snap": True, "extend_l": 0.5, "pelvis_pos": V(15, 2, -12), "pelvis_rot": (46, 5, 4), "spine_rot": (34, 10, 8),
              "head_rot": (-74, -12, -6), "clav_l": (22, 10), "hand_l": V(70, 8, 152), "hand_l_frame": 1.0,
              "elbow_l": V(0.1, -1, 0.7), "palm_l": V(0, 0, -1), "clav_r": (-10, 0), "hand_r": V(12, 18, 146)}
    return {"name": "FA_A_Gancho", "steps": "FA_Gancho", "length": T(0.38), "contact": hit, "keys": [
        (0.0, GUARD),
        (4 * F, coil),
        (8.5 * F, dict(coil, pelvis_pos=V(-3, -4, -22), spine_rot=(-42, 14, -9), head_rot=(46, -14, 7), hand_l=V(-2, -46, 133))),
        (hit, strike),
        # El gancho no se para en seco: el puño sigue cruzando y el cuerpo acaba retorcido.
        (hit + 0.05, {"extend_l": 0.2, "hand_l": V(58, 26, 152), "pelvis_rot": (52, 4, 4), "spine_rot": (40, 8, 8), "head_rot": (-84, -10, -6)}),
        (T(0.27), {"hand_l": V(54, 30, 150), "pelvis_pos": V(13, 2, -12)}),
        (T(0.38), _BACK),
    ]}


def directo_diagonal():
    hit = T(0.19)
    coil = {"pelvis_pos": V(-8, 2, -36), "pelvis_rot": (46, 8, 4), "spine_rot": (30, 26, 6), "head_rot": (-70, -30, 0),
            "clav_r": (-14, -4), "hand_r": V(-16, 27, 88), "hand_r_frame": 0.8, "elbow_r": V(-1, 0.5, 0.2),
            "palm_r": V(0, -0.4, 1), "clav_l": (12, 2), "hand_l": V(46, -4, 142), "hand_l_frame": 1.0,
            "elbow_l": V(-0.1, -1, -0.5), "palm_l": V(0.4, 0, -1)}
    strike = {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(17, 0, 0), "pelvis_rot": (-26, -6, 0), "spine_rot": (-36, -12, 4),
              "head_rot": (60, 6, 0), "clav_r": (24, 14), "hand_r": V(84, 5, 184), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.5),
              "palm_r": V(0, 0, -1), "clav_l": (-10, 0), "hand_l": V(-16, -30, 112), "hand_l_frame": 0.6,
              "elbow_l": V(-1, -0.5, 0), "palm_l": V(0, 0.6, 0.6)}
    return {"name": "FA_A_DirectoDiagonal", "steps": "FA_DirectoDiagonal", "length": T(0.59), "contact": hit, "keys": [
        (0.0, GUARD),
        (5 * F, coil),
        (12.5 * F, dict(coil, pelvis_pos=V(-10, 2, -40), hand_r=V(-20, 28, 86), spine_rot=(34, 28, 6), head_rot=(-74, -32, 0))),
        (hit, strike),
        (hit + 0.06, {"hand_r": V(85, 5, 188), "pelvis_pos": V(18, 0, 1.5)}),
        (T(0.40), {"extend_r": 0.95, "hand_r": V(82, 5, 183), "pelvis_pos": V(16, 0, -1)}),
        (T(0.49), {"extend_r": 0.0, "pelvis_pos": V(6, 0, -8), "pelvis_rot": (4, 1, 0), "spine_rot": (-18, 8, 0),
                   "head_rot": (14, -8, 0), "clav_r": (6, 2), "hand_r": V(44, 9, 158), "hand_r_frame": 0.5,
                   "elbow_r": GUARD["elbow_r"], "palm_r": GUARD["palm_r"], "clav_l": (0, 0), "hand_l": V(10, -18, 138),
                   "hand_l_frame": 0.0}),
        (T(0.59), _BACK),
    ]}


# Remate: tiempos de forge::FinisherStaging (preparación y recuperación en segundos del núcleo).
FINISHER_WINDUP, FINISHER_RECOVERY = 0.24, 0.46


def remate():
    """Golpe final a un enemigo roto: se hunde con el puño escondido atrás y la palma por delante midiéndolo, un instante de
    calma, y el cuerpo entero sale en una sola línea del talón de atrás al puño."""
    hit = T(FINISHER_WINDUP)
    end = T(FINISHER_WINDUP + FINISHER_RECOVERY)
    coil = {"pelvis_pos": V(-14, 3, -36), "pelvis_rot": (58, 6, 0), "spine_rot": (26, 12, 6), "head_rot": (-78, -16, 0),
            "clav_r": (-18, 0), "hand_r": V(-30, 25, 108), "hand_r_frame": 1.0, "elbow_r": V(-1, 0.3, 0.3), "palm_r": V(0, -0.3, 1),
            "clav_l": (18, 4), "hand_l": V(58, -4, 140), "hand_l_frame": 1.0, "elbow_l": V(-0.1, -1, -0.5), "fist_l": 0.0,
            "palm_l": V(1, 0, 0), "knuckle_l": V(0.15, 0, 1),
            "foot_l": V(30, -12, 8.2), "foot_l_rot": (0, 0, 0), "foot_r": V(-44, 18, 8.2), "foot_r_rot": (60, 0, 0),
            "knee_l": V(1, -0.1, 0), "knee_r": V(0.7, 0.8, 0)}
    strike = {"_snap": True, "extend_r": 1.0, "pelvis_pos": V(24, 0, -26), "pelvis_rot": (-34, 14, 0), "spine_rot": (-34, 14, 0),
              "head_rot": (68, -24, 0), "clav_r": (28, 2), "hand_r": V(108, 3, 134), "hand_r_frame": 1.0, "elbow_r": V(0, 1, -0.3),
              "palm_r": V(0, 0, -1), "clav_l": (-16, 0), "hand_l": V(-26, -34, 116), "hand_l_frame": 0.7, "fist_l": 1.0,
              "elbow_l": V(-1, -0.5, 0.2), "palm_l": V(0, 0.6, 0.6), "knuckle_l": None,
              "foot_l": V(50, -12, 8.2), "foot_r": V(-48, 16, 15), "foot_r_rot": (8, -50, 0), "knee_r": V(1, 0.1, 0)}
    return {"name": "FA_A_Remate", "length": end, "contact": hit, "keys": [
        (0.0, GUARD),
        (6 * F, dict(coil, foot_l=V(24, -12, 16), foot_l_rot=(0, 8, 0))),
        (9 * F, dict(coil, pelvis_pos=V(-15, 3, -39))),
        (17 * F, dict(coil, pelvis_pos=V(-17, 3, -43), hand_r=V(-33, 26, 106), hand_l=V(61, -4, 139))),
        (hit, strike),
        (hit + 0.08, {"hand_r": V(111, 3, 133), "pelvis_pos": V(26, 0, -27)}),
        (hit + 0.36, {"hand_r": V(108, 3, 134), "pelvis_pos": V(24, 0, -26)}),
        (hit + 0.50, {"extend_r": 0.0, "pelvis_pos": V(12, 0, -16), "pelvis_rot": (0, 5, 0), "spine_rot": (-14, 12, 0),
                      "head_rot": (14, -12, 0), "clav_r": (6, 0), "hand_r": V(42, 9, 150), "hand_r_frame": 0.5,
                      "elbow_r": GUARD["elbow_r"], "palm_r": GUARD["palm_r"], "clav_l": (0, 0), "hand_l": V(14, -16, 138),
                      "hand_l_frame": 0.0, "elbow_l": GUARD["elbow_l"], "palm_l": GUARD["palm_l"],
                      "foot_l": V(30, -12, 8.2), "foot_r": V(-26, 15, 14), "foot_r_rot": (30, -12, 0)}),
        (end, GUARD),
    ]}


ALL = [jab, directo_cuerpo, gancho, directo_diagonal, remate]
