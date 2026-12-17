"""Pasa al maniquí (SKM_Manny_Simple) las animaciones de espada y reacciones de Paragon: Kwang.

Crea (o reutiliza) los IK Rig de Kwang y del maniquí y un IK Retargeter, y duplica las animaciones elegidas en
/Game/Local/Anims/Kwang (Content/Local no se sube: son derivadas de un asset de Fab). Se puede repetir: borra y
vuelve a crear la carpeta de salida. Uso:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/retarget_kwang.py
"""
import unreal

KWANG = "/Game/ParagonKwang/Characters/Heroes/Kwang"
SOURCE_MESH = f"{KWANG}/Meshes/Kwang_GDC.Kwang_GDC"
TARGET_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"
RIG_DIR = "/Game/Local/Rigs"
OUT_DIR = "/Game/Local/Anims/Kwang"
SUFFIX = "_Manny"

# Animaciones que usa el juego (ver DefaultGame.ini): combo y habilidades de espada, reacciones y aturdimiento.
ANIMS = [
    "PrimaryAttack_A_Slow", "PrimaryAttack_B_Slow", "PrimaryAttack_C_Slow", "PrimaryAttack_D_Slow",
    "PrimaryAttack_Air", "Ability_RMB", "Ability_R", "Ability_Q_Throw", "Cast",
    "Hitreact_Fwd", "Hitreact_Bwd", "Hitreact_Left", "Hitreact_Right",
    "Knockback_Fwd", "Knockback_Bwd", "Stun_Start", "Stun_Loop", "Death_Bwd",
]

tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary


def log(text):
    unreal.log("[rtg] " + text)


def make_rig(name, mesh_path, existing=()):
    """IK Rig con cadenas de retargeting y FBIK generados automáticamente (o uno ya existente del maniquí)."""
    for path in existing:
        if lib.does_asset_exist(path):
            log(f"uso el IK Rig existente {path}")
            return unreal.load_asset(path)
    path = f"{RIG_DIR}/{name}"
    # Si ya existe se reutiliza y se regenera (borrar y crear con el mismo nombre falla sin interfaz).
    if lib.does_asset_exist(path):
        rig = unreal.load_asset(path)
    else:
        rig = tools.create_asset(name, RIG_DIR, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    ctrl = unreal.IKRigController.get_controller(rig)
    ctrl.set_skeletal_mesh(unreal.load_asset(mesh_path))
    ok = ctrl.apply_auto_generated_retarget_definition()
    log(f"{name}: cadenas automáticas={ok}, cadenas={[str(c.chain_name) for c in ctrl.get_retarget_chains()]}")
    if hasattr(ctrl, "apply_auto_fbik"):
        log(f"{name}: FBIK automático={ctrl.apply_auto_fbik()}")
    lib.save_loaded_asset(rig)
    return rig


source_rig = make_rig("IK_Kwang", SOURCE_MESH)
target_rig = make_rig("IK_Manny", TARGET_MESH, existing=(
    "/Game/Characters/Mannequins/Rigs/IK_Mannequin",
    "/Game/Characters/Mannequins/Rigs/IK_Manny",
))

rtg_path = f"{RIG_DIR}/RTG_Kwang_a_Manny"
if lib.does_asset_exist(rtg_path):
    rtg = unreal.load_asset(rtg_path)
    rc = unreal.IKRetargeterController.get_controller(rtg)
else:
    rtg = tools.create_asset("RTG_Kwang_a_Manny", RIG_DIR, unreal.IKRetargeter, unreal.IKRetargetFactory())
    rc = unreal.IKRetargeterController.get_controller(rtg)
    if hasattr(rc, "add_default_ops"):
        rc.add_default_ops()
rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, unreal.load_asset(SOURCE_MESH))
rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, unreal.load_asset(TARGET_MESH))
rc.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
# Kwang está en pose de referencia distinta (brazos más abiertos): se alinea el maniquí con él.
rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
log(f"ops del retargeter: {rc.get_num_retarget_ops() if hasattr(rc, 'get_num_retarget_ops') else '-'}")
lib.save_loaded_asset(rtg)

lib.make_directory(OUT_DIR)  # overwrite_existing_files sustituye las de una ejecución anterior
assets = []
for name in ANIMS:
    path = f"{KWANG}/Animations/{name}"
    if not lib.does_asset_exist(path):
        log(f"falta {path}")
        continue
    assets.append(unreal.get_editor_subsystem(unreal.EditorAssetSubsystem).find_asset_data(path))
created = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
    assets, unreal.load_asset(SOURCE_MESH), unreal.load_asset(TARGET_MESH), rtg,
    search="", replace="", prefix="", suffix=SUFFIX, target_path=OUT_DIR, use_source_path=False,
    include_referenced_assets=False, overwrite_existing_files=True)
for data in created:
    log(f"creada {data.package_name}.{data.asset_name}")
lib.save_directory(OUT_DIR)
lib.save_directory(RIG_DIR)
log(f"hecho: {len(created)} animaciones")
