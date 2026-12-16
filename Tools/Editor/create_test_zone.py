"""Construye en gris la zona de pruebas del núcleo dentro del mapa ZonaPruebas (hito 2).

Se puede ejecutar las veces que haga falta: borra y vuelve a crear todo lo que lleva la etiqueta
«Zona_». Uso:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/create_test_zone.py

Medidas en metros y PROVISIONALES (documento «Zona de pruebas del núcleo»). Origen = centro del pueblo.
"""
import random

import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
PREFIX = "Zona_"
M = 100.0  # centímetros por metro

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if not unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    raise RuntimeError("Falta el mapa; ejecuta antes create_test_map.py")
level_subsystem.load_level(MAP_PATH)

for actor in actors.get_all_level_actors():
    if actor.get_actor_label().startswith(PREFIX):
        actors.destroy_actor(actor)

MESHES = {
    "cube": unreal.load_asset("/Engine/BasicShapes/Cube"),
    "cylinder": unreal.load_asset("/Engine/BasicShapes/Cylinder"),
    "cone": unreal.load_asset("/Engine/BasicShapes/Cone"),
    "sphere": unreal.load_asset("/Engine/BasicShapes/Sphere"),
}


def shape(kind, label, x, y, size, base_z=0.0, yaw=0.0):
    """Coloca una forma básica con su base a base_z metros. size = (ancho, fondo, alto) en metros."""
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, 0))
    actor.set_actor_label(PREFIX + label)
    actor.static_mesh_component.set_static_mesh(MESHES[kind])
    # Las formas básicas miden 1 m: la escala es directamente el tamaño en metros.
    actor.set_actor_scale3d(unreal.Vector(*size))
    actor.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    origin, extent = actor.get_actor_bounds(False)
    actor.add_actor_world_offset(unreal.Vector(0, 0, base_z * M - (origin.z - extent.z)), False, False)
    return actor


def label(text, x, y, z=6.0):
    actor = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x * M, y * M, z * M))
    actor.set_actor_label(PREFIX + "Rotulo_" + text.replace(" ", "_"))
    comp = actor.text_render
    comp.set_text(unreal.Text(text))
    comp.set_world_size(140)
    comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_text_render_color(unreal.Color(255, 220, 120, 255))
    return actor


rng = random.Random(7)  # Misma zona en cada ejecución

# ---- Pueblo (0, 0) ----
label("Pueblo", 0, 0, 9)
for i, (hx, hy) in enumerate([(-18, 18), (18, 18), (-18, -18), (18, -18)]):
    shape("cube", f"Casa_{i + 1}", hx, hy, (8, 6, 5))
    shape("cone", f"Tejado_{i + 1}", hx, hy, (9, 7, 2.5), base_z=5)
shape("cube", "Forja", -10, 6, (5, 4, 3))
shape("cylinder", "Forja_Chimenea", -11.5, 7.2, (1, 1, 3), base_z=3)
shape("cube", "Forja_Yunque", -6.5, 4, (1, 0.5, 0.8))
shape("cylinder", "Herrero", -6.5, 6.5, (0.6, 0.6, 1.8))
label("Forja", -10, 6, 7)
shape("cube", "Banco_Carpintero", 10, 6, (3, 1.5, 1))
label("Carpinteria", 10, 6, 4)
shape("cube", "Comerciante", 0, -10, (4, 2, 2.5))
label("Comerciante", 0, -10, 5)
shape("cube", "Almacen", 4, -4, (1, 0.7, 0.7))
label("Almacen", 4, -4, 2.5)

# ---- Campo de entrenamiento (45, 0) ----
label("Campo de entrenamiento", 45, 0, 8)
shape("cylinder", "Arena", 45, 0, (24, 24, 0.05))
for i, (dx, dy) in enumerate([(-5, 5), (5, 5), (0, -5)]):
    dummy = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.TargetDummy"),
                                          unreal.Vector((45 + dx) * M, dy * M, 80))
    dummy.set_actor_label(PREFIX + f"Muneco_{i + 1}")
shape("cube", "Muro_Escalada", 62, -14, (1, 8, 12))
label("Muro de escalada", 62, -14, 14)

# ---- Bosquecillo de pinos (-55, 45) ----
label("Bosquecillo (pino T1)", -55, 45, 14)
for i in range(14):
    px, py = -55 + rng.uniform(-14, 14), 45 + rng.uniform(-12, 12)
    shape("cylinder", f"Pino_{i + 1}_Tronco", px, py, (0.5, 0.5, 6))
    shape("cone", f"Pino_{i + 1}_Copa", px, py, (3, 3, 5), base_z=4)

# ---- Montaña baja (-90, -70): cobre, estaño y carbón ----
shape("cone", "Montana_Baja", -90, -70, (60, 60, 40))
label("Montana baja (40 m)", -90, -70, 44)
for i, (vx, vy, name) in enumerate([(-62, -62, "Cobre"), (-64, -78, "Estano"), (-72, -46, "Carbon")]):
    shape("cube", f"Veta_{name}", vx, vy, (1.5, 1.5, 1.2))
    label(f"Veta de {name.lower()}", vx, vy, 3)

# ---- Montaña alta (90, -90): hierro, con robles al pie ----
shape("cone", "Montana_Alta", 90, -90, (90, 90, 80))
label("Montana alta (80 m)", 90, -90, 84)
shape("cube", "Veta_Hierro", 52, -70, (1.5, 1.5, 1.2))
label("Veta de hierro (T2)", 52, -70, 3)
for i in range(5):
    ox, oy = 45 + rng.uniform(-8, 8), -100 + rng.uniform(-10, 10)
    shape("cylinder", f"Roble_{i + 1}_Tronco", ox, oy, (0.9, 0.9, 5))
    shape("sphere", f"Roble_{i + 1}_Copa", ox, oy, (5, 5, 4), base_z=4)
label("Robles (T2)", 45, -100, 11)

# ---- Pradera de enemigos (40, 100) ----
shape("cylinder", "Campamento_Saqueadores", 40, 100, (16, 16, 0.05))
label("Pradera: campamento de saqueadores", 40, 100, 6)
# Enemigos con IA (hito 5): un grupo de 4 saqueadores rasos en el campamento y un duelista solo al este.
# Miran hacia el pueblo (sur). Se colocan a 1 m del suelo; la cápsula cae sola.
raider_class = unreal.load_class(None, "/Script/ProjectForge.ForgeRaider")
duelist_class = unreal.load_class(None, "/Script/ProjectForge.ForgeDuelist")
for i, (dx, dy) in enumerate([(-3, -2), (3, -2), (-3, 3), (3, 3)]):
    raider = actors.spawn_actor_from_class(raider_class, unreal.Vector((40 + dx) * M, (100 + dy) * M, 100),
                                           unreal.Rotator(0, 0, -90))
    raider.set_actor_label(PREFIX + f"Saqueador_raso_{i + 1}")
duelist = actors.spawn_actor_from_class(duelist_class, unreal.Vector(78 * M, 72 * M, 100), unreal.Rotator(0, 0, -120))
duelist.set_actor_label(PREFIX + "Duelista_saqueador")
label("Duelista", 78, 72, 4)
label("Lobos", 80, 120, 4)
label("Jabali", 10, 140, 4)

# ---- Grieta de anomalía (120, 10) ----
shape("cube", "Grieta_Anomalia", 120, 10, (1, 6, 9), yaw=20)
label("Grieta de anomalia (mazmorra)", 120, 10, 12)

# Punto de inicio en la entrada del pueblo: también es el punto seguro donde se reaparece (hito 5).
label("Punto seguro", 0, -25, 4)
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.PlayerStart):
        actor.set_actor_location(unreal.Vector(0, -25 * M, 120), False, False)
        actor.set_actor_rotation(unreal.Rotator(0, 0, 90), False)

level_subsystem.save_current_level()
unreal.log("Zona de pruebas construida")
