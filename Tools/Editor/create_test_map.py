"""Crea el mapa gris inicial de la zona de pruebas (hito 0).

Se ejecuta dentro del editor de Unreal:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/create_test_map.py

Solo pone suelo, luz, cielo y un punto de inicio. Las áreas de la zona
(pueblo, bosquecillo, montañas...) se añaden en el hito 2.
"""
import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
ZONE_SIZE_M = 400  # Zona de unos 400 x 400 m (PROVISIONAL)

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.log_warning(f"{MAP_PATH} ya existe; no se toca.")
else:
    level_subsystem.new_level(MAP_PATH)

    floor = actor_subsystem.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    floor.set_actor_label("Suelo")
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    # El plano básico mide 1 m (100 unidades): se escala hasta el tamaño de la zona.
    floor.set_actor_scale3d(unreal.Vector(ZONE_SIZE_M, ZONE_SIZE_M, 1))

    sun = actor_subsystem.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000))
    sun.set_actor_label("Sol")
    sun.set_actor_rotation(unreal.Rotator(0, -50, 30), False)
    sun.light_component.set_atmosphere_sun_light(True)
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)

    actor_subsystem.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("Atmosfera")
    sky = actor_subsystem.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.set_actor_label("LuzCielo")
    sky.light_component.set_editor_property("real_time_capture", True)

    actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 150)).set_actor_label("Inicio")

    level_subsystem.save_current_level()
    unreal.log(f"Mapa creado: {MAP_PATH}")
