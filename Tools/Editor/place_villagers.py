"""Coloca en ZonaPruebas a los cinco vecinos del pueblo (Paola, 23 dic) y quita los cilindros grises del herrero y del
comerciante. No toca nada más del mapa. Se puede repetir: borra y vuelve a poner solo a los vecinos.

create_test_zone.py usa el mismo place() al rehacer la zona. Uso suelto, con el editor cerrado y el proyecto compilado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/place_villagers.py"
"""
import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
PREFIX = "Zona_"
M = 100.0
OLD_BODIES = (PREFIX + "Herrero", PREFIX + "Mostrador_comerciante_Cuerpo")

# Quién, x, y (m) y hacia dónde mira en reposo (grados: 90 = +Y). Hay sitio libre 1,7 m por delante. PROVISIONAL.
VILLAGERS = [
    ("herrero", -7.3, 3.4, -25),
    ("comerciante", 0, -10, 90),      # Detrás de su mostrador
    ("almacen", 3.2, -3.4, 90),       # A un lado de la entrada del almacén
    ("carpintero", 10, 8.15, -90),    # Al otro lado del banco
    ("vigia", 14, 2.4, 180),          # Junto al camino del este, el de la grieta
]
# Lo que cambia en la zona gris, sin el pack de casas.
GRAY = {"herrero": (-6.5, 6.5, -45), "comerciante": (2.6, -9.4, 90), "carpintero": (10, 7.4, -90)}


def place(actors, gray=False):
    smith_class = unreal.load_class(None, "/Script/ProjectForge.ForgeSmith")
    villager_class = unreal.load_class(None, "/Script/ProjectForge.ForgeVillager")
    if not smith_class or not villager_class:
        raise RuntimeError("Falta la clase ForgeVillager: compila antes con Tools/Build.ps1")
    for actor in actors.get_all_level_actors():
        # El herrero también es un ForgeVillager: se quita el antiguo y se pone de nuevo.
        if isinstance(actor, unreal.ForgeVillager) or actor.get_actor_label() in OLD_BODIES:
            actors.destroy_actor(actor)
    for villager_id, x, y, yaw in VILLAGERS:
        if gray:
            x, y, yaw = GRAY.get(villager_id, (x, y, yaw))
        actor = actors.spawn_actor_from_class(smith_class if villager_id == "herrero" else villager_class,
                                              unreal.Vector(x * M, y * M, 0), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
        if not actor:
            raise RuntimeError(f"No se pudo colocar a {villager_id}")
        actor.set_actor_label(f"{PREFIX}Vecino_{villager_id}")
        actor.set_editor_property("villager_id", villager_id)
        unreal.log(f"[Vecinos] {villager_id} en ({x}, {y}) m")


if __name__ == "__main__":
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(MAP_PATH):
        raise RuntimeError(f"No se pudo abrir {MAP_PATH}")
    place(unreal.get_editor_subsystem(unreal.EditorActorSubsystem))
    if not levels.save_current_level():
        raise RuntimeError("No se pudo guardar el mapa")
