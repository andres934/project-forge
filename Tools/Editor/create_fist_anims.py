"""Crea las animaciones de combate a puños (fist_anims.py) para el maniquí de Epic, sin partir de otras animaciones.
Desde el hito 8 crea también las de ataque de los enemigos humanoides (enemy_anims.py) en /Game/Local/Anims/Enemigos
desde el hito 9 las de recolección (gather_anims.py) en /Game/Local/Anims/Recoleccion y desde el hito 10 las de
fabricación (craft_anims.py) en /Game/Local/Anims/Fabricacion y las de objetos (item_anims.py) en /Game/Local/Anims/Objetos.

Lee la pose de referencia del esqueleto instalado, calcula cada fotograma con forge_pose.py (IK y FK propios) y
escribe las pistas en /Game/Local/Anims/Forge. Content/Local no se sube: lo que se sube es este script y las
definiciones; cada PC regenera las animaciones. Se puede repetir (sobrescribe). Con Unreal cerrado:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script="<ruta>/Tools/Editor/create_fist_anims.py"
Escribe también Saved/Forge/skeleton_manny.json para preview_anims.py (vistas previas sin Unreal).
"""
import json
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import importlib  # noqa: E402

import craft_anims  # noqa: E402
import item_anims  # noqa: E402
import enemy_anims  # noqa: E402
import fist_anims  # noqa: E402
import forge_pose as fp  # noqa: E402
import gather_anims  # noqa: E402

importlib.reload(fp)
importlib.reload(fist_anims)
importlib.reload(enemy_anims)
importlib.reload(gather_anims)
importlib.reload(craft_anims)
importlib.reload(item_anims)

MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"
OUT_DIR = "/Game/Local/Anims/Forge"
ENEMY_DIR = "/Game/Local/Anims/Enemigos"
GATHER_DIR = "/Game/Local/Anims/Recoleccion"
CRAFT_DIR = "/Game/Local/Anims/Fabricacion"
ITEM_DIR = "/Game/Local/Anims/Objetos"

lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
EAP = unreal.AnimPoseExtensions


def log(text):
    unreal.log("[puños] " + text)


def read_skeleton(mesh):
    skel = mesh.skeleton
    pose = EAP.get_reference_pose(skel)
    mod = unreal.SkeletonModifier()
    mod.set_skeletal_mesh(mesh)
    bones = []
    for n in EAP.get_bone_names(pose):
        loc = EAP.get_ref_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL)
        wor = EAP.get_ref_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)

        def tr(t):
            q = t.rotation
            return {"t": [t.translation.x, t.translation.y, t.translation.z], "q": [q.x, q.y, q.z, q.w]}
        bones.append({"name": str(n), "parent": str(mod.get_parent_name(n)), "local": tr(loc), "world": tr(wor)})
    return skel, bones


def write_anim(skel, rig, anim, out_dir=OUT_DIR):
    fps = anim.get("fps", 60)
    frames, tracks = fp.bake(rig, anim, fps)
    name = anim["name"]
    path = f"{out_dir}/{name}"
    seq = None
    if lib.does_asset_exist(path):
        seq = unreal.load_asset(path)
        # La frecuencia de muestreo del motor sale de AnimationSettings (DefaultEngine.ini) al crear el recurso y
        # no se puede cambiar desde Python: si el recurso es de antes (30 fps), se borra y se crea de nuevo.
        # Si no coincide con fps, el motor remuestrea y, con fotogramas impares, la compresión falla.
        rate = seq.get_editor_property("platform_target_frame_rate").get_editor_property("default")
        if rate.numerator != fps * rate.denominator:
            log(f"{name}: recreada (estaba a {rate.numerator}/{rate.denominator} fps)")
            lib.delete_asset(path)
            seq = None
    if seq is None:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", skel)
        seq = tools.create_asset(name, out_dir, unreal.AnimSequence, factory)
    ctrl = seq.get_editor_property("controller")
    ctrl.open_bracket(unreal.Text("Forge: " + name), False)
    ctrl.remove_all_bone_tracks(False)
    ctrl.set_frame_rate(unreal.FrameRate(fps, 1), False)
    ctrl.set_number_of_frames(unreal.FrameNumber(frames), False)
    for bone, keys in tracks.items():
        ctrl.add_bone_curve(bone, False)
        pos = [unreal.Vector(*p) for p, _ in keys]
        rot = [unreal.Quat(*q) for _, q in keys]
        scl = [unreal.Vector(1, 1, 1)] * len(keys)
        if not ctrl.set_bone_track_keys(bone, pos, rot, scl, False):
            log(f"{name}: no pude escribir {bone}")
    ctrl.close_bracket(False)
    # Movimiento raíz solo en las que lo piden (pasos del combo, 20 dic): el avance sale de los pasos y el pie
    # apoyado no patina. El resto no lo lleva: la cápsula la mueve el código del golpe.
    seq.set_editor_property("enable_root_motion", bool(anim.get("root_motion", False)))
    lib.save_loaded_asset(seq)
    return seq, frames, fps


def check(seq, rig, anim):
    """Compara la mano o el pie que golpea en el contacto con lo calculado (valida la convención con el motor)."""
    if anim["contact"] <= 0:
        return
    opts = unreal.AnimPoseEvaluationOptions()
    pose = EAP.get_anim_pose_at_time(seq, anim["contact"], opts)
    want = fp.solve(rig, fp.sample(anim["keys"], anim["contact"]))
    worst = 0.0
    for b in ("hand_l", "hand_r", "foot_l", "foot_r", "head"):
        t = EAP.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD).translation
        worst = max(worst, fp.length(fp.sub((t.x, t.y, t.z), want[b][0])))
    log(f"{anim['name']}: diferencia en el contacto {worst:.1f} cm")


def main():
    mesh = unreal.load_asset(MESH)
    if not mesh:
        log("falta el maniquí: ejecuta antes Tools/ImportEngineContent.ps1")
        return
    skel, bones = read_skeleton(mesh)
    saved = os.path.join(unreal.Paths.project_saved_dir(), "Forge")
    os.makedirs(saved, exist_ok=True)
    with open(os.path.join(saved, "skeleton_manny.json"), "w") as f:
        json.dump({"skeleton": skel.get_path_name(), "bones": bones}, f)
    s = fp.Skeleton(bones)
    log(f"esqueleto: {len(s.names)} huesos, error de FK {s.check_fk():.4f} cm")
    rig = fp.Rig(s)
    for out_dir, anims in ((OUT_DIR, fist_anims.all_anims()), (ENEMY_DIR, enemy_anims.all_anims()),
                           (GATHER_DIR, gather_anims.all_anims()), (CRAFT_DIR, craft_anims.all_anims()),
                           (ITEM_DIR, item_anims.all_anims())):
        lib.make_directory(out_dir)
        for anim in anims:
            seq, frames, fps = write_anim(skel, rig, anim, out_dir)
            log(f"creada {anim['name']}: {frames} fotogramas a {fps} fps ({anim['length']:.2f} s)")
            check(seq, rig, anim)
        lib.save_directory(out_dir)
    log("hecho")


main()
