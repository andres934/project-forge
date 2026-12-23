"""Gira los rótulos de las zonas para que se lean viniendo del pueblo (23 dic): estaban todos mirando al mismo lado y casi
siempre se veían del revés. Solo cambia el giro de los rótulos alejados del centro; no mueve ni borra nada.

Se puede repetir. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/face_zone_signs.py"
"""
import math

import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
TOWN_CM = 2500.0  # Los del propio pueblo se quedan como están

if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP_PATH):
    raise RuntimeError(f"No se pudo abrir {MAP_PATH}")
done = 0
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if not isinstance(actor, unreal.TextRenderActor):
        continue
    at = actor.get_actor_location()
    if math.hypot(at.x, at.y) <= TOWN_CM:
        continue
    yaw = math.degrees(math.atan2(-at.y, -at.x))
    unreal.log(f"[Rotulos] {actor.get_actor_label()}: {actor.get_actor_rotation().yaw:.0f} -> {yaw:.0f}")
    actor.modify()
    actor.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=yaw), False)
    done += 1
if not done:
    raise RuntimeError("No se encontró ningún rótulo")
if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
    raise RuntimeError("No se pudo guardar el mapa")
