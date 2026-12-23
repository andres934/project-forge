"""Rehace solo los edificios del pueblo sobre el ZonaPruebas que haya: quita los anteriores y pone los de zone_buildings.py.

No toca vecinos, estaciones, mostradores, rótulos ni el resto del mapa. Se puede repetir. Con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/rebuild_village.py"
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zone_buildings  # noqa: E402

MAP_PATH = "/Game/Maps/ZonaPruebas"
PREFIX = "Zona_"

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not levels.load_level(MAP_PATH):
    raise RuntimeError(f"No se pudo abrir {MAP_PATH}")
unreal.log(f"[Pueblo] Quitadas {len(zone_buildings.remove_old(actors, PREFIX))} piezas")
zone_buildings.build_village(actors, PREFIX)
if not levels.save_current_level():
    raise RuntimeError("No se pudo guardar el mapa")
unreal.log("[Pueblo] Listo")
