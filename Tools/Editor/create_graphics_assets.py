"""Pone los ajustes gráficos (25 dic) en los materiales propios: interruptores, relieve, rugosidad, contorno y paso de luz.

Rehace por dentro los materiales que ya usan el mapa y el juego; no toca el mapa ni las mallas. Cada PC lo ejecuta una vez
(y otra si cambian estos materiales), después de create_painterly_zone.py y rebuild_village.py. Con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_graphics_assets.py"
"""
import os
import runpy
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import graphics_params  # noqa: E402
import painterly_materials  # noqa: E402
import village_life  # noqa: E402
import zone_buildings  # noqa: E402
import zone_ground  # noqa: E402

assets = unreal.EditorAssetLibrary
graphics_params.ensure()

if assets.does_asset_exist(f"{painterly_materials.FOLDER}/M_Suelo_Pictorico"):
    zone_ground.ground_material()
    painterly_materials.grass_material()
    rock = unreal.load_asset(f"{painterly_materials.FOLDER}/M_Roca_Pictorica")
    # Las texturas de serie se leen antes de vaciarlo; cada roca del mapa pone luego las suyas.
    default = unreal.MaterialEditingLibrary.get_material_default_texture_parameter_value
    textures = [default(rock, name) for name in ("Color", "Relieve")]
    if not all(textures):
        raise RuntimeError("M_Roca_Pictorica no tiene sus texturas: ejecuta antes create_painterly_zone.py")
    painterly_materials.rock_material(*textures)
else:
    unreal.log_warning("[Grafica] Falta el estilo de la zona: ejecuta create_painterly_zone.py")
if assets.does_asset_exist(f"{zone_buildings.FOLDER}/M_Pueblo_Pictorico"):
    zone_buildings.village_material()
    village_life.wind_material()
else:
    unreal.log_warning("[Grafica] Falta el pueblo: ejecuta rebuild_village.py")
for script in ("create_dungeon_assets.py", "create_enemy_assets.py", "create_gear_assets.py"):
    runpy.run_path(os.path.join(HERE, script), run_name="__main__")
unreal.log("[Grafica] Listo")
