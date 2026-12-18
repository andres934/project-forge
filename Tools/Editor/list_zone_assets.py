"""Lista las mallas estáticas y materiales de terceros importados, para rellenar zone_assets.py.

Uso:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/list_zone_assets.py
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from zone_assets import ROOTS  # noqa: E402

registry = unreal.AssetRegistryHelpers.get_asset_registry()
for root in ROOTS:
    if not unreal.EditorAssetLibrary.does_directory_exist(root):
        continue
    for data in registry.get_assets_by_path(root, recursive=True):
        kind = str(data.asset_class_path.asset_name)
        if kind in ("StaticMesh", "SkeletalMesh", "MaterialInstanceConstant", "Blueprint"):
            unreal.log(f"[zona] {kind}: {data.package_name}.{data.asset_name}")
# Packs de Fab que se instalan en su propia carpeta de /Game: se listan las carpetas de primer nivel.
for path in unreal.EditorAssetLibrary.list_assets("/Game", recursive=False, include_folder=True):
    unreal.log(f"[zona] carpeta: {path}")
