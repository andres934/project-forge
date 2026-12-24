"""Remate del golpeador con ritmo de anime (24 dic). El combo vive en combo_chains.py.

La diferencia está en CUÁNDO se mueve el cuerpo:
  1. Carga: en pocos fotogramas llega a una pose exagerada y muy legible (peso atrás, hombro escondido, línea del cuerpo clara).
  2. Quietud: se queda casi parado en ella (deriva un poco, nunca congelado del todo).
  3. Latigazo: de la carga al brazo estirado en 2–3 fotogramas, sin poses intermedias.
  4. Pose de impacto: la sostiene.
"""
from fist_anims import GUARD, T
from forge_pose import V

F = 1.0 / 60.0  # Un fotograma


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


ALL = [remate]
