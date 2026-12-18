"""Construye en gris la zona de pruebas del núcleo dentro del mapa ZonaPruebas (hito 2).

Se puede ejecutar las veces que haga falta: borra y vuelve a crear todo lo que lleva la etiqueta
«Zona_». Uso:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script=<ruta>/Tools/Editor/create_test_zone.py

Medidas en metros y PROVISIONALES (documento «Zona de pruebas del núcleo»). Origen = centro del pueblo.
"""
import math
import os
import random
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zone_assets  # noqa: E402  Modelos de terceros opcionales (hito 6+, provisional)
import zone_buildings  # noqa: E402  Casas con el pack Modular Medieval House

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


THIRD_PARTY_ROOTS = zone_assets.ROOTS


def _find_by_name(name):
    """Busca un asset por su nombre (sin ruta) en las carpetas de terceros."""
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for root in THIRD_PARTY_ROOTS:
        if not unreal.EditorAssetLibrary.does_directory_exist(root):
            continue
        for data in registry.get_assets_by_path(root, recursive=True):
            if str(data.asset_name) == name:
                return unreal.load_asset(f"{data.package_name}.{data.asset_name}")
    return None


def _load(entry):
    """Una entrada de zone_assets: ruta completa «/Game/...» o solo el nombre del asset."""
    if not entry:
        return None
    if entry.startswith("/"):
        if unreal.EditorAssetLibrary.does_asset_exist(entry.split(".")[0]):
            return unreal.load_asset(entry)
        return None
    return _find_by_name(entry)


def _load_all(entries):
    found = []
    for entry in entries:
        asset = _load(entry)
        if isinstance(asset, (unreal.StaticMesh, unreal.SkeletalMesh)):
            found.append(asset)
        elif entry:
            unreal.log_warning(f"[zona] No encuentro la malla «{entry}»; se usa la forma gris.")
    return found


TREE_DIR = "/Game/Local/Zona/Arboles"


def as_static(mesh):
    """Versión estática de un árbol esquelético de Megaplants (sin viento), para poder instanciarlo.

    Se genera una vez con Geometry Script en Content/Local (no se sube) y se reutiliza. Si falla, se queda la
    malla esquelética y el árbol se coloca como actor suelto (más caro, pero se ve igual).
    """
    if not isinstance(mesh, unreal.SkeletalMesh):
        return mesh
    path = f"{TREE_DIR}/SM_{mesh.get_name()}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return _with_nanite(unreal.load_asset(path))
    try:
        dyn = unreal.DynamicMesh()
        _, ok = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
            mesh, dyn, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        opts = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opts.set_editor_property("enable_collision", False)  # La colisión la da el tronco invisible
        opts.set_editor_property("enable_nanite", True)
        static, ok2 = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn, path, opts)
    except Exception as error:  # noqa: BLE001  API de Geometry Script ausente o distinta
        unreal.log_warning(f"[zona] No puedo pasar {mesh.get_name()} a malla estática: {error}")
        return mesh
    if ok != unreal.GeometryScriptOutcomePins.SUCCESS or ok2 != unreal.GeometryScriptOutcomePins.SUCCESS or not static:
        unreal.log_warning(f"[zona] No puedo pasar {mesh.get_name()} a malla estática")
        return mesh
    slots = []
    for source in mesh.get_editor_property("materials"):
        slot = unreal.StaticMaterial()
        slot.set_editor_property("material_interface", source.material_interface)
        slot.set_editor_property("material_slot_name", source.material_slot_name)
        slots.append(slot)
        base = source.material_interface.get_base_material() if source.material_interface else None
        if base and not base.get_editor_property("used_with_instanced_static_meshes"):
            base.set_editor_property("used_with_instanced_static_meshes", True)
            unreal.EditorAssetLibrary.save_loaded_asset(base, False)
    static.set_editor_property("static_materials", slots)
    unreal.log(f"[zona] Árbol estático creado: {path}")
    return _with_nanite(static, force_save=True)


def _with_nanite(static, force_save=False):
    """Nanite activado (cada árbol tiene ~140 000 triángulos): la opción de Geometry Script no basta."""
    settings = static.get_editor_property("nanite_settings")
    if not settings.get_editor_property("enabled"):
        settings.set_editor_property("enabled", True)
        static.set_editor_property("nanite_settings", settings)  # Reconstruye la malla con Nanite
        force_save = True
    if force_save:
        unreal.EditorAssetLibrary.save_loaded_asset(static, False)
    return static


REAL_MESHES = {role: [as_static(m) for m in _load_all(entries)] for role, entries in zone_assets.MESHES.items()}
pick_rng = random.Random(11)  # Qué variante sale en cada sitio: siempre la misma

# Decorado instanciado (árboles, hierba, rocas, losas): un actor por grupo en vez de miles de actores.
_group_class = unreal.load_class(None, "/Script/ProjectForge.ForgeInstanceGroup")


def _group(label, cull_m=0.0):
    group = actors.spawn_actor_from_class(_group_class, unreal.Vector(0, 0, 0))
    group.set_actor_label(PREFIX + label)
    group.set_cull_distance(cull_m * M)
    return group


INSTANCES = _group("Instancias")
GRASS_INSTANCES = _group("Instancias_Hierba", cull_m=90.0)  # La hierba lejana no se dibuja
TRUNK_ROLES = ("pine", "oak")  # Llevan tronco invisible con colisión
TRUNK_MESH = MESHES["cylinder"]


def has_model(role):
    return bool(REAL_MESHES.get(role))


def _fit(mesh, size, keep_ratio):
    """Escala para que la malla ocupe size = (ancho, fondo, alto) en metros."""
    extent = mesh.get_bounds().box_extent  # Mitad del tamaño, en cm
    w, d, h = (max(1.0, extent.x * 2), max(1.0, extent.y * 2), max(1.0, extent.z * 2))
    if keep_ratio:
        k = size[2] * M / h
        return unreal.Vector(k, k, k)
    return unreal.Vector(size[0] * M / w, size[1] * M / d, size[2] * M / h)


def instance(group, mesh, x, y, scale, base_z, yaw, collision, visible=True):
    """Añade una instancia con la base de la malla a base_z metros (solo gira en el eje vertical)."""
    bounds = mesh.get_bounds()
    z = base_z * M - (bounds.origin.z - bounds.box_extent.z) * scale.z
    transform = unreal.Transform(unreal.Vector(x * M, y * M, z), unreal.Rotator(0, 0, yaw), scale)
    group.add_mesh_instance(mesh, transform, collision, visible)


def model(role, label, x, y, size, base_z=0.0, yaw=None, keep_ratio=True, instanced=True, collision=True):
    """Coloca un modelo de terceros ajustado a size = (ancho, fondo, alto) en metros, con la base en base_z.

    keep_ratio: escala uniforme por la altura (árboles, casas); si no, se estira a la caja (montañas).
    instanced: se añade como instancia (barato) y no devuelve actor; si no, se crea un actor con la etiqueta.
    Los árboles llevan además un tronco invisible con colisión, para no atravesarlos.
    """
    mesh = pick_rng.choice(REAL_MESHES[role])
    yaw = pick_rng.uniform(0, 360) if yaw is None else yaw
    if instanced and isinstance(mesh, unreal.StaticMesh):
        group = GRASS_INSTANCES if role == "grass" else INSTANCES
        instance(group, mesh, x, y, _fit(mesh, size, keep_ratio), base_z, yaw, collision)
        if role in TRUNK_ROLES:
            instance(INSTANCES, TRUNK_MESH, x, y, unreal.Vector(0.8, 0.8, size[2] * 0.6), base_z, 0, True, False)
        return None
    location = unreal.Vector(x * M, y * M, 0)
    if isinstance(mesh, unreal.SkeletalMesh):
        actor = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, location)
        actor.skeletal_mesh_component.set_skeletal_mesh_asset(mesh)
        actor.skeletal_mesh_component.set_collision_profile_name("BlockAll")
    else:
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, location)
        actor.static_mesh_component.set_static_mesh(mesh)
    actor.set_actor_label(PREFIX + label)
    actor.set_actor_scale3d(_fit(mesh, size, keep_ratio))
    actor.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    origin, ext = actor.get_actor_bounds(False)
    actor.add_actor_world_offset(unreal.Vector(0, 0, base_z * M - (origin.z - ext.z)), False, False)
    actor.set_actor_enable_collision(collision)
    if role in TRUNK_ROLES:
        # Los árboles no traen colisión fiable: tronco invisible para no atravesarlos.
        trunk = shape("cylinder", label + "_Colision", x, y, (0.8, 0.8, size[2] * 0.6), base_z=base_z)
        trunk.set_actor_hidden_in_game(True)
        trunk.static_mesh_component.set_visibility(False)
    return actor


# Sitios sin hierba (x, y, radio en m): edificios del pueblo, plaza y caminos principales.
NO_GRASS = [(-18, 18, 6), (18, 18, 6), (-18, -18, 6), (18, -18, 7), (-10, 7, 5), (10, 7, 4), (0, -10, 4),
            (5, -5, 3), (0, 0, 6)]


def scatter(role, label, cx, cy, radius, count, height):
    """Siembra mallas pequeñas (hierba) alrededor de un punto, sin colisión y fuera de los edificios."""
    if not has_model(role):
        return
    for i in range(count):
        angle, dist = pick_rng.uniform(0, 2 * math.pi), radius * pick_rng.uniform(0.1, 1.0) ** 0.5
        px, py = cx + dist * math.cos(angle), cy + dist * math.sin(angle)
        if any(math.dist((px, py), (ax, ay)) < r for ax, ay, r in NO_GRASS):
            continue
        model(role, f"{label}_{i + 1}", px, py, (1, 1, height * pick_rng.uniform(0.7, 1.3)), collision=False)


def surface(role, actor, size_m):
    """Pone un material de superficie de Megascans repetido cada TILE_M metros (si el material lo permite)."""
    path = zone_assets.MATERIALS.get(role, "")
    if not path or not unreal.EditorAssetLibrary.does_asset_exist(path.split(".")[0]):
        return
    parent = unreal.load_asset(path)
    target = f"/Game/Local/Zona/MI_{role}"
    if unreal.EditorAssetLibrary.does_asset_exist(target):
        unreal.EditorAssetLibrary.delete_asset(target)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mi = tools.create_asset(f"MI_{role}", "/Game/Local/Zona", unreal.MaterialInstanceConstant,
                            unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
    # Los materiales de Megascans usan nombres distintos según la versión; se prueban los habituales.
    tiles = size_m / zone_assets.TILE_M
    for name in ("Tiling", "Tiling X", "Tiling Y", "UV Tiling", "Texture Tiling"):
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, name, tiles)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    actor.static_mesh_component.set_material(0, mi)


def ground_patch(role, label, x, y, size_m):
    """Parche de suelo apenas por encima del suelo general, con su propia superficie."""
    if not zone_assets.MATERIALS.get(role):
        return
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, 2))
    actor.set_actor_label(PREFIX + label)
    actor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    actor.set_actor_scale3d(unreal.Vector(size_m, size_m, 1))
    actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    surface(role, actor, size_m)


def label(text, x, y, z=6.0):
    actor = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x * M, y * M, z * M))
    actor.set_actor_label(PREFIX + "Rotulo_" + text.replace(" ", "_"))
    comp = actor.text_render
    comp.set_text(unreal.Text(text))
    comp.set_world_size(140)
    comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_text_render_color(unreal.Color(255, 220, 120, 255))
    return actor


def mountain(name, x, y, size):
    """Montaña de roca: pisos de rocas enormes que se estrechan hacia la cima (Megascans).

    Un cono invisible da la colisión de la ladera (para andar y escalar); las rocas, con su propia colisión,
    lo tapan por completo. Sin rocas importadas se ve el cono gris de siempre.
    """
    core = shape("cone", name, x, y, (size[0] * 0.9, size[1] * 0.9, size[2] * 0.95))
    if not has_model("mountain"):
        return
    core.set_actor_hidden_in_game(True)
    core.static_mesh_component.set_visibility(False)
    radius, height = size[0] / 2, size[2]
    levels = 6
    for k in range(levels):
        f = k / levels
        r = radius * (1 - f)              # Radio del cono a esta altura
        piece = max(6.0, r * 0.75)        # Ancho de cada roca del anillo
        tall = height / levels * 1.9      # Se solapan con el piso de arriba
        base = f * height - tall * 0.3
        # Relleno central del piso: nada de huecos vistos desde arriba.
        model("mountain", f"{name}_Nucleo_{k + 1}", x, y, (r * 1.5, r * 1.5, tall), base_z=base, keep_ratio=False)
        count = max(3, math.ceil(2 * math.pi * r * 0.8 / (piece * 0.75)))
        for i in range(count):
            angle = 2 * math.pi * i / count + pick_rng.uniform(-0.12, 0.12)
            dist = r * pick_rng.uniform(0.72, 0.85)
            model("mountain", f"{name}_Ladera_{k + 1}_{i + 1}", x + math.cos(angle) * dist, y + math.sin(angle) * dist,
                  (piece, piece * pick_rng.uniform(0.7, 1.0), tall * pick_rng.uniform(0.8, 1.15)),
                  base_z=base, keep_ratio=False)
    model("mountain", f"{name}_Cima", x, y, (radius * 0.3, radius * 0.3, height * 0.22), base_z=height * 0.82,
          keep_ratio=False)
    # Rocas sueltas al pie.
    for i in range(14):
        angle = pick_rng.uniform(0, 2 * math.pi)
        dist = radius * pick_rng.uniform(1.0, 1.25)
        if has_model("rock"):
            model("rock", f"{name}_Roca_{i + 1}", x + math.cos(angle) * dist, y + math.sin(angle) * dist,
                  (3, 3, pick_rng.uniform(1.2, 3.5)))


def forest(name, role_weights, x0, x1, y0, y1, spacing, heights, clearings=()):
    """Bosque denso pero transitable: árboles al azar con una separación mínima entre troncos (m).

    role_weights: [(papel, peso)] para mezclar especies. clearings: [(x, y, radio)] sin árboles.
    """
    roles = [(r, w) for r, w in role_weights if has_model(r)]
    if not roles:
        return 0
    total = sum(w for _, w in roles)
    cell = spacing / math.sqrt(2)
    grid = {}
    placed = []
    tries = int((x1 - x0) * (y1 - y0) / (spacing * spacing) * 6)
    for _ in range(tries):
        px, py = pick_rng.uniform(x0, x1), pick_rng.uniform(y0, y1)
        if any(math.dist((px, py), (cx, cy)) < cr for cx, cy, cr in clearings):
            continue
        gx, gy = int((px - x0) / cell), int((py - y0) / cell)
        near = False
        for ix in range(gx - 2, gx + 3):
            for iy in range(gy - 2, gy + 3):
                q = grid.get((ix, iy))
                if q and math.dist(q, (px, py)) < spacing:
                    near = True
                    break
            if near:
                break
        if near:
            continue
        grid[(gx, gy)] = (px, py)
        placed.append((px, py))
    for i, (px, py) in enumerate(placed):
        pick = pick_rng.uniform(0, total)
        for role, w in roles:
            pick -= w
            if pick <= 0:
                break
        tree = model(role, f"{name}_{i + 1}", px, py, (4, 4, pick_rng.uniform(*heights)))
        if isinstance(tree, unreal.SkeletalMeshActor):  # Solo si no se pudo pasar a malla estática
            # Sin animación propia: ahorra el coste de cientos de mallas esqueléticas.
            tree.skeletal_mesh_component.set_component_tick_enabled(False)
    return len(placed)


def procedural_ground(name, color_a, color_b, patch_m, grain_m):
    """Material de suelo propio (sin texturas): dos colores mezclados con ruido grande y grano fino."""
    path = f"/Game/Local/Zona/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, "/Game/Local/Zona", unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary

    def node(cls, px, py):
        return mel.create_material_expression(mat, cls, px, py)

    def noise(scale_m, py):
        n = node(unreal.MaterialExpressionNoise, -900, py)
        n.set_editor_property("scale", 1.0 / (scale_m * M))
        n.set_editor_property("output_min", 0.0)
        n.set_editor_property("output_max", 1.0)
        n.set_editor_property("levels", 4)
        return n

    a = node(unreal.MaterialExpressionConstant3Vector, -900, -300)
    a.set_editor_property("constant", unreal.LinearColor(*color_a, 1.0))
    b = node(unreal.MaterialExpressionConstant3Vector, -900, -150)
    b.set_editor_property("constant", unreal.LinearColor(*color_b, 1.0))
    mix = node(unreal.MaterialExpressionLinearInterpolate, -500, -200)
    mel.connect_material_expressions(a, "", mix, "A")
    mel.connect_material_expressions(b, "", mix, "B")
    mel.connect_material_expressions(noise(patch_m, 0), "", mix, "Alpha")
    dark = node(unreal.MaterialExpressionConstant, -700, 300)
    dark.set_editor_property("r", 0.75)
    grain = node(unreal.MaterialExpressionLinearInterpolate, -500, 200)
    mel.connect_material_expressions(dark, "", grain, "A")
    one = node(unreal.MaterialExpressionConstant, -700, 400)
    one.set_editor_property("r", 1.1)
    mel.connect_material_expressions(one, "", grain, "B")
    mel.connect_material_expressions(noise(grain_m, 200), "", grain, "Alpha")
    mult = node(unreal.MaterialExpressionMultiply, -250, 0)
    mel.connect_material_expressions(mix, "", mult, "A")
    mel.connect_material_expressions(grain, "", mult, "B")
    mel.connect_material_property(mult, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = node(unreal.MaterialExpressionConstant, -250, 300)
    rough.set_editor_property("r", 0.95)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


rng = random.Random(7)  # Misma zona en cada ejecución

# ---- Suelo general (lo crea create_test_map.py): hierba de Megascans si está importada ----
# Zona de 8 × 8 casillas (18 dic, Paola): el suelo pasa de 400 a 356 m de lado, centrado.
ZONE_SIZE_M = 356
GRASS = procedural_ground("M_Suelo_Cesped", (0.16, 0.30, 0.07), (0.24, 0.36, 0.10), 14.0, 0.6)
DIRT = procedural_ground("M_Suelo_Tierra", (0.26, 0.18, 0.11), (0.33, 0.25, 0.15), 6.0, 0.3)
for actor in actors.get_all_level_actors():
    if actor.get_actor_label() == "Suelo" and isinstance(actor, unreal.StaticMeshActor):
        actor.set_actor_scale3d(unreal.Vector(ZONE_SIZE_M, ZONE_SIZE_M, 1))
        actor.static_mesh_component.set_material(0, GRASS)
        surface("ground", actor, ZONE_SIZE_M)  # Superficie de Megascans si algún día se apunta en zone_assets
# Todo el pueblo (círculo de 50 m) con suelo de tierra; también el campamento de la pradera.
village = shape("cylinder", "Suelo_Pueblo", 0, 0, (100, 100, 0.02), base_z=0.01)
village.static_mesh_component.set_material(0, DIRT)
village.set_actor_enable_collision(False)
# Matas de hierba de Megascans en las zonas abiertas (si están importadas).
scatter("grass", "Hierba_Campo", 45, 0, 22, 25, 0.5)
scatter("grass", "Hierba_Pradera", 40, 100, 45, 90, 0.6)
scatter("grass", "Hierba_Norte", -100, -10, 40, 70, 0.5)
scatter("grass", "Hierba_Oeste", 60, 60, 40, 70, 0.5)

def vein(name, x, y):
    """Veta de mineral: roca de Megascans si está importada (se distingue por el rótulo); si no, el cubo gris."""
    if has_model("rock"):
        return model("rock", f"Veta_{name}", x, y, (2, 2, 1.4), instanced=False)
    return shape("cube", f"Veta_{name}", x, y, (1.5, 1.5, 1.2))


def path_tiles(name, start, end):
    """Camino de losas de piedra entre dos puntos (m), si hay malla de camino importada."""
    if not has_model("path_tile"):
        return
    length = math.dist(start, end)
    yaw = math.degrees(math.atan2(end[1] - start[1], end[0] - start[0]))
    steps = max(1, int(length / 3.0))
    for i in range(steps + 1):
        t = i / steps
        px, py = start[0] + (end[0] - start[0]) * t, start[1] + (end[1] - start[1]) * t
        model("path_tile", f"{name}_{i + 1}", px, py, (3.5, 1.4, 0.12),
              yaw=yaw + pick_rng.uniform(-8, 8), keep_ratio=False, collision=False)


# ---- Pueblo (0, 0) ----
label("Pueblo", 0, 0, 9)
if zone_buildings.available():
    # Un tipo de edificio distinto para cada uno, pequeños y con el frente hacia la plaza (PROVISIONAL).
    HOUSES = [("cabana_yeso", -18, 18, 0), ("casa_entramado", 18, 18, 0),
              ("casa_piedra", -18, -18, 180), ("casita_huerto", 18, -18, 180)]
    for i, (kind, hx, hy, yaw) in enumerate(HOUSES):
        zone_buildings.build(actors, PREFIX, kind, f"Casa_{i + 1}", hx, hy, yaw)
    zone_buildings.build(actors, PREFIX, "forja", "Forja", -10, 7, 0)
    shape("cube", "Forja_Yunque", -9, 3.2, (1, 0.5, 0.8))
    shape("cylinder", "Herrero", -7.3, 3.4, (0.6, 0.6, 1.8))
    zone_buildings.build(actors, PREFIX, "carpinteria", "Carpinteria", 10, 7, 0)
    zone_buildings.build(actors, PREFIX, "comerciante", "Comerciante", 0, -10, 180)
    zone_buildings.build(actors, PREFIX, "almacen", "Almacen", 5, -5, 180)
else:
    for i, (hx, hy) in enumerate([(-18, 18), (18, 18), (-18, -18), (18, -18)]):
        shape("cube", f"Casa_{i + 1}", hx, hy, (8, 6, 5))
        shape("cone", f"Tejado_{i + 1}", hx, hy, (9, 7, 2.5), base_z=5)
    shape("cube", "Forja", -10, 6, (5, 4, 3))
    shape("cylinder", "Forja_Chimenea", -11.5, 7.2, (1, 1, 3), base_z=3)
    shape("cube", "Forja_Yunque", -6.5, 4, (1, 0.5, 0.8))
    shape("cylinder", "Herrero", -6.5, 6.5, (0.6, 0.6, 1.8))
    shape("cube", "Banco_Carpintero", 10, 6, (3, 1.5, 1))
    shape("cube", "Comerciante", 0, -10, (4, 2, 2.5))
    shape("cube", "Almacen", 4, -4, (1, 0.7, 0.7))
label("Forja", -10, 6, 7)
label("Carpinteria", 10, 6, 5)
label("Comerciante", 0, -10, 5)
label("Almacen", 4, -4, 4)
# Caminos de piedra (Megascans) del pueblo al punto seguro, al campo de entrenamiento y a la pradera.
path_tiles("Camino_Sur", (0, -12), (0, -30))
path_tiles("Camino_Campo", (12, 0), (33, 0))
path_tiles("Camino_Pradera", (8, 12), (35, 88))

# ---- Campo de entrenamiento (45, 0) ----
label("Campo de entrenamiento", 45, 0, 8)
shape("cylinder", "Arena", 45, 0, (24, 24, 0.05))
for i, (dx, dy) in enumerate([(-5, 5), (5, 5), (0, -5)]):
    dummy = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.TargetDummy"),
                                          unreal.Vector((45 + dx) * M, dy * M, 80))
    dummy.set_actor_label(PREFIX + f"Muneco_{i + 1}")

# ---- Bosques (plano de Paola, 18 dic): densos pero se puede andar entre los árboles ----
# Norte-oeste: pinar T1 (antes el bosquecillo). Sur-oeste: bosque mixto con claro en la grieta.
# Entre las dos montañas: robledal T2. Separación mínima entre troncos: 5,5 m.
if has_model("pine") or has_model("oak"):
    n1 = forest("Pino_Bosque", [("pine", 3), ("oak", 1)], -148, -42, 17, 139, 5.5, (13, 20))
    n2 = forest("Bosque_Sur", [("pine", 1), ("oak", 1)], 103, 175, -7, 150, 5.5, (12, 19),
                clearings=[(120, 10, 15), (80, 120, 8)])
    n3 = forest("Roble_Bosque", [("oak", 3), ("pine", 1)], -41, 33, -167, -86, 5.5, (12, 18))
    unreal.log(f"Bosques: {n1} + {n2} + {n3} árboles")
else:
    for i in range(14):
        px, py = -55 + rng.uniform(-14, 14), 45 + rng.uniform(-12, 12)
        shape("cylinder", f"Pino_{i + 1}_Tronco", px, py, (0.5, 0.5, 6))
        shape("cone", f"Pino_{i + 1}_Copa", px, py, (3, 3, 5), base_z=4)
label("Bosque de pinos (T1)", -95, 78, 24)
label("Bosque mixto", 140, 70, 24)
label("Robledal (T2)", -4, -126, 22)

# ---- Montaña baja (-90, -70): cobre, estaño y carbón ----
mountain("Montana_Baja", -90, -70, (60, 60, 40))
label("Montana baja (40 m)", -90, -70, 44)
for i, (vx, vy, name) in enumerate([(-62, -62, "Cobre"), (-64, -78, "Estano"), (-72, -46, "Carbon")]):
    vein(name, vx, vy)
    label(f"Veta de {name.lower()}", vx, vy, 3)

# ---- Montaña alta (90, -90): hierro, con robles al pie ----
mountain("Montana_Alta", 90, -90, (90, 90, 80))
label("Montana alta (80 m)", 90, -90, 84)
vein("Hierro", 52, -70)
label("Veta de hierro (T2)", 52, -70, 3)
for i in range(5):
    ox, oy = 45 + rng.uniform(-8, 8), -100 + rng.uniform(-10, 10)
    if has_model("oak"):
        model("oak", f"Roble_{i + 1}", ox, oy, (5, 5, rng.uniform(9, 12)))
    else:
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
