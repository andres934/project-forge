"""Dibuja en PNG las animaciones de fist_anims.py como figuras de palos, para revisarlas sin abrir Unreal.

Necesita el esqueleto de referencia volcado del maniquí (create_fist_anims.py --dump lo escribe en
Saved/Forge/skeleton_manny.json; no se sube porque son datos de Epic) y Pillow. Uso (Python de escritorio):
  python Tools/Editor/preview_anims.py <skeleton.json> <carpeta de salida> [nombre de animación | enemigos | recoleccion | fabricacion | objetos]
Cada imagen: tres vistas (lateral derecha, frontal, cenital) en columnas de tiempo; la columna del contacto va en
rojo. Se dibujan el círculo de la cápsula del enemigo a su distancia y las esferas de las hitboxes de manos y pies.
"""
import json
import os
import sys

from PIL import Image, ImageDraw

import craft_anims
import enemy_anims
import fist_anims
import forge_pose as fp
import gather_anims
import item_anims

LINKS = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head",
         "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l", "middle_01_l", "middle_03_l", "thumb_03_l",
         "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r", "middle_01_r", "middle_03_r", "thumb_03_r",
         "thigh_l", "calf_l", "foot_l", "ball_l", "thigh_r", "calf_r", "foot_r", "ball_r"]

# Distancia al enemigo (centro a centro) por animación: 0.75 × alcance del golpe (mínimo 110 cm).
ENEMY = {"FA_Jab": 120, "FA_Directo": 127.5, "FA_Gancho": 127.5, "FA_PatadaGiratoria": 157.5, "FA_Uppercut": 142.5,
         "FA_PunetazoCargado": 142.5, "FA_CargaPose": 142.5, "FA_GolpePalma": 135, "FA_OndaKi": 0, "FA_LluviaPunos": 135,
         "FA_TormentaGolpes": 0, "FA_PatadaAscendente": 135,
         "FA_Embestida": 127.5, "FA_GolpeAlAire": 0, "FA_LecturaContra": 135, "FA_RafagaBucle": 135, "FA_RafagaRemate": 142.5,
         "FA_HachaInvertida": 135, "FA_DoblePalma": 135, "FA_MilDirecciones": 0, "FA_RemateMarcial": 0,
         "FA_DirectoCuerpo": 127.5, "FA_DirectoDiagonal": 131}
HIT_BONES = ("hand_l", "hand_r", "foot_l", "foot_r")
HIT_RADIUS = 23.0
ENEMY_RADIUS = 40.0

CELL = 230
SCALE = 0.95  # px por cm


def project(view, p):
    fwd, right, up = p[1], -p[0], p[2]
    if view == 0:      # Lateral desde la derecha: delante a la derecha de la imagen
        return fwd, up
    if view == 1:      # Frontal, mirando al personaje: su derecha queda a la izquierda
        return -right, up
    return right, fwd  # Cenital: delante hacia arriba


def draw_pose(d, ox, oy, view, comp, skel, enemy, red, weapon=0):
    def px(p):
        a, b = project(view, p)
        if view == 2:
            return ox + CELL / 2 + a * SCALE, oy + CELL * 0.82 - b * SCALE
        return ox + CELL * (0.3 if view == 0 else 0.5) + a * SCALE, oy + CELL - 6 - b * SCALE

    # Suelo y enemigo.
    if view != 2:
        d.line([ox, oy + CELL - 6, ox + CELL, oy + CELL - 6], fill=(150, 150, 150))
    if enemy:
        e = fp.V(enemy, 0, 0)
        if view == 2:
            cx, cy = px(e)
            r = ENEMY_RADIUS * SCALE
            d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(120, 120, 120))
        elif view == 0:
            x0, _ = px(fp.V(enemy - ENEMY_RADIUS, 0, 0))
            d.rectangle([x0, oy + CELL - 6 - 180 * SCALE, x0 + 2 * ENEMY_RADIUS * SCALE, oy + CELL - 6], outline=(120, 120, 120))
    for n in LINKS:
        if n not in comp:
            continue
        par = skel.parent[n]
        if n.startswith("middle_03") or n.startswith("thumb_03"):
            par = "middle_01_" + n[-1] if n.startswith("middle") else "hand_" + n[-1]
        if par is None or par == "root" or par not in comp:
            continue
        if n.startswith("middle_01"):
            par = "hand_" + n[-1]
        col = (40, 90, 220) if n.endswith("_l") else (220, 60, 40) if n.endswith("_r") else (30, 30, 30)
        d.line([px(comp[par][0]), px(comp[n][0])], fill=col, width=2)
    if weapon:
        # Hoja del arma de la mano derecha (como ForgeHandPose): del meñique hacia el índice, desde los nudillos.
        hand, index, pinky = comp["hand_r"][0], comp["index_01_r"][0], comp["pinky_01_r"][0]
        blade = fp.norm(fp.sub(index, pinky))
        grip = fp.lerp(hand, fp.lerp(index, pinky, 0.5), 0.6)
        start = fp.sub(grip, fp.mul(blade, fp.length(fp.sub(index, pinky)) * 0.9 + 4))
        d.line([px(start), px(fp.add(start, fp.mul(blade, weapon)))], fill=(120, 120, 120), width=4)
    hx, hy = px(comp["head"][0])
    d.ellipse([hx - 5, hy - 9, hx + 5, hy + 1], outline=(30, 30, 30))
    for b in HIT_BONES:
        x, y = px(comp[b][0])
        r = HIT_RADIUS * SCALE
        d.ellipse([x - r, y - r, x + r, y + r], outline=(0, 160, 0) if not red else (230, 0, 0))


def render(rig, anim, out_dir, columns=10, times=None, labels=None, suffix=""):
    """Una columna por instante; con times se eligen los instantes y con labels el rótulo de cada columna."""
    skel = rig.s
    if times:
        columns = len(times)
    else:
        times = [anim["length"] * i / (columns - 1) for i in range(columns)]
    if anim["contact"] > 0 and anim["contact"] not in times:
        best = min(range(columns), key=lambda i: abs(times[i] - anim["contact"]))
        times[best] = anim["contact"]
    img = Image.new("RGB", (CELL * columns, CELL * 3 + 18), (255, 255, 255))
    d = ImageDraw.Draw(img)
    d.text((4, 2), "%s  %.2fs  contacto %.2fs" % (anim["name"], anim["length"], anim["contact"]), fill=(0, 0, 0))
    enemy = ENEMY.get(anim["name"], 0)
    reach = []
    for c, t in enumerate(times):
        comp = fp.solve(rig, fp.sample(anim["keys"], t))
        red = abs(t - anim["contact"]) < 1e-6 and anim["contact"] > 0
        label = labels[c] if labels else "%.2f" % t
        d.text((c * CELL + 4, 14), label, fill=(200, 0, 0) if red else (0, 0, 0))
        for v in range(3):
            draw_pose(d, c * CELL, 18 + v * CELL, v, comp, skel, enemy, red, anim.get("weapon", 0))
        if red:
            reach = [(b, round(comp[b][0][1], 1), round(-comp[b][0][0], 1), round(comp[b][0][2], 1)) for b in HIT_BONES]
    path = os.path.join(out_dir, anim["name"] + suffix + ".png")
    img.save(path)
    return path, reach


def render_charge(rig, out_dir):
    """Maqueta del puñetazo cargado: la pose al 0, 25, 50, 75 y 100 % de carga y la descarga fotograma a fotograma."""
    pose = fist_anims.charge_pose()
    fracs = [0.0, 0.25, 0.5, 0.75, 1.0]
    a, _ = render(rig, pose, out_dir, times=fracs, labels=["carga %d %%" % (f * 100) for f in fracs], suffix="_maqueta")
    hit = fist_anims.charged_punch()
    c = hit["contact"]
    times = [0.0, 0.025, 0.05, 0.075, 0.095, c, c + 0.035, c + 0.12, fist_anims.T(0.30), fist_anims.T(0.40), hit["length"]]
    labels = ["%.3f s" % t for t in times]
    labels[0] = "suelta 0.000 s"
    labels[5] = "IMPACTO %.3f s" % c
    b, reach = render(rig, hit, out_dir, times=times, labels=labels, suffix="_maqueta")
    return [a, b], reach


def main():
    skel = fp.Skeleton(json.load(open(sys.argv[1]))["bones"])
    rig = fp.Rig(skel)
    out_dir = sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    only = sys.argv[3] if len(sys.argv) > 3 else None
    if only == "maqueta_carga":
        print(render_charge(rig, out_dir))
        return
    # «enemigos» como nombre: las de enemy_anims.py (hito 8); «recoleccion»: las de gather_anims.py (hito 9);
    # «fabricacion»: las de craft_anims.py (hito 10); «objetos»: las de item_anims.py (hito 11).
    groups = {"enemigos": enemy_anims, "recoleccion": gather_anims, "fabricacion": craft_anims, "objetos": item_anims}
    anims = groups.get(only, fist_anims).all_anims()
    if only in groups:
        only = None
    for anim in anims:
        if only and only not in anim["name"]:
            continue
        path, reach = render(rig, anim, out_dir)
        need = ENEMY.get(anim["name"], 0) - ENEMY_RADIUS - HIT_RADIUS
        print(path, "| necesita delante >= %.0f" % need if need > 0 else "", reach)


if __name__ == "__main__":
    main()
