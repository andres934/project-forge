"""Luz de la zona de pruebas (23 dic): la exposición es fija y, con el sol de serie, casi todo salía quemado (hierba
fluorescente, colores lavados). Solo cambia la intensidad del sol y del cielo, no mueve ni borra nada.

SUSTITUIDO el 23 dic por create_painterly_zone.py, que pone la luz del estilo aprobado: no ejecutarlo después de él.

Se puede repetir: pone valores, no los multiplica. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/set_zone_light.py"
"""
import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
SUN = 3.0   # lux; el de serie es 10. Elegido comparando 10, 6, 4 y 3 (23 dic)
SKY = 1.0   # La luz del cielo se captura en directo: baja sola con el sol

if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP_PATH):
    raise RuntimeError(f"No se pudo abrir {MAP_PATH}")
done = 0
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    for cls, value in ((unreal.DirectionalLight, SUN), (unreal.SkyLight, SKY)):
        if isinstance(actor, cls):
            light = actor.light_component
            unreal.log(f"[Luz] {actor.get_actor_label()}: {light.get_editor_property('intensity')} -> {value}")
            actor.modify()
            light.set_editor_property("intensity", value)
            done += 1
if not done:
    raise RuntimeError("El mapa no tiene sol ni luz de cielo")
if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
    raise RuntimeError("No se pudo guardar el mapa")
