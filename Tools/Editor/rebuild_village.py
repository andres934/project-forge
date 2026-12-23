"""Rehace solo el pueblo sobre el ZonaPruebas que haya: los edificios (zone_buildings.py), su vida (village_life.py) y la
pintura del suelo (zone_ground.py).

No toca vecinos, estaciones, mostradores ni el resto del mapa; del césped, solo quita las matas que pisa lo nuevo, y de los
rótulos flotantes, los cinco del pueblo y el del punto seguro. Se puede repetir. Con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/rebuild_village.py"
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import village_life  # noqa: E402
import zone_buildings  # noqa: E402
import zone_ground  # noqa: E402

MAP_PATH = "/Game/Maps/ZonaPruebas"
PREFIX = "Zona_"

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not levels.load_level(MAP_PATH):
    raise RuntimeError(f"No se pudo abrir {MAP_PATH}")
unreal.log(f"[Pueblo] Quitadas {len(zone_buildings.remove_old(actors, PREFIX))} piezas")
zone_buildings.build_village(actors, PREFIX)
village_life.remove_old(actors, PREFIX)
village_life.build_life(actors, PREFIX)
zone_ground.ground_material()
unreal.log(f"[Pueblo] {village_life.clear_grass(actors)} matas de hierba quitadas")
if not levels.save_current_level():
    raise RuntimeError("No se pudo guardar el mapa")
unreal.log("[Pueblo] Listo")
