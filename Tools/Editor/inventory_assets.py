"""Inventario de assets de terceros para preparar casas, rocas y animaciones (líneas «[inv]» en el log).

Uso:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/inventory_assets.py
"""
import unreal

registry = unreal.AssetRegistryHelpers.get_asset_registry()
SKIP = ("/Game/Maps", "/Game/Characters", "/Game/Collections", "/Game/Developers", "/Game/Local")


def log(text):
    unreal.log("[inv] " + text)


for path in unreal.EditorAssetLibrary.list_assets("/Game", recursive=False, include_folder=True):
    log("carpeta " + path)

roots = [p.rstrip("/") for p in unreal.EditorAssetLibrary.list_assets("/Game", recursive=False, include_folder=True)
         if p.endswith("/") and not p.rstrip("/").startswith(SKIP)]
for root in roots:
    if "Megaplant" in root:
        continue
    for data in registry.get_assets_by_path(root, recursive=True):
        kind = str(data.asset_class_path.asset_name)
        full = f"{data.package_name}.{data.asset_name}"
        if kind == "StaticMesh":
            if "Paragon" in root:
                continue
            mesh = unreal.load_asset(full)
            box = mesh.get_bounding_box()
            size = box.max - box.min
            log(f"SM {full} tam={size.x:.0f}x{size.y:.0f}x{size.z:.0f} min={box.min.x:.0f},{box.min.y:.0f},{box.min.z:.0f}"
                f" mats={mesh.get_num_sections(0)}")
        elif kind in ("MaterialInstanceConstant", "Material") and "Paragon" not in root and "/Megascans/" not in str(data.package_name) or kind == "Blueprint" and "Paragon" not in root:
            log(f"{kind} {full}")
        elif kind == "AnimSequence":
            anim = unreal.load_asset(full)
            skel = anim.get_editor_property("skeleton")
            log(f"ANIM {full} dur={anim.get_play_length():.2f} esq={skel.get_path_name() if skel else '-'}")
        elif kind in ("SkeletalMesh", "Skeleton", "AnimMontage", "IKRigDefinition", "IKRetargeter"):
            log(f"{kind} {full}")

# Huesos de Kwang y del maniquí (pistas de una animación de cada uno) y sockets, para el retargeting y el arma.
for mesh_path, anim_path in (
        ("/Game/ParagonKwang/Characters/Heroes/Kwang/Meshes/Kwang_GDC.Kwang_GDC",
         "/Game/ParagonKwang/Characters/Heroes/Kwang/Animations/Idle.Idle"),
        ("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple",
         "/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01")):
    mesh = unreal.load_asset(mesh_path)
    if not mesh:
        log("no existe " + mesh_path)
        continue
    log(f"esqueleto de {mesh_path}: {mesh.get_editor_property('skeleton').get_path_name()}")
    anim = unreal.load_asset(anim_path)
    if anim:
        log(f"huesos de {mesh_path}: {[str(n) for n in unreal.AnimationLibrary.get_animation_track_names(anim)]}")
    log(f"sockets de {mesh_path}: {[str(s.get_editor_property('socket_name')) for s in mesh.get_editor_property('sockets')]}")

# API de retargeting disponible en esta versión.
for name in ("IKRigController", "IKRetargeterController", "IKRetargetBatchOperation", "IKRigDefinitionFactory",
             "IKRetargetFactory", "SkeletonModifier", "GeometryScript_Mesh"):
    log(f"api {name}={hasattr(unreal, name)}")
