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
    elif isinstance(actor, unreal.DirectionalLight):
        # Sol móvil (hito 13): estacionario y sin iluminación construida, el editor escribe «Preview» en todo lo que está
        # a la sombra, y la mazmorra entera lo está.
        actor.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)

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
    if _is_nanite_assembly(mesh):
        # Los Megaplants de UE 5.8 son ensamblajes Nanite: el follaje son miles de ramas aparte (SKM_*_Branch_*,
        # unas 2 800 en un fresno, de ~75 000 triángulos cada una) colocadas sobre el tronco. Copiar solo el tronco
        # deja el árbol pelado, y hornear todas las ramas en una malla daría ~200 millones de triángulos por
        # árbol. Así que se usa la malla esquelética tal cual (actor con el tick apagado, ver model()).
        unreal.log(f"[zona] {mesh.get_name()} es un ensamblaje Nanite: se coloca como malla esquelética")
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


def _is_nanite_assembly(mesh):
    """Si la malla monta piezas de un ensamblaje Nanite (la API de Python no expone los nodos: se mira el texto)."""
    return "NaniteAssemblyData=(Parts=(" in mesh.get_editor_property("nanite_settings").export_text()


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
TRUNK_ROLES = ("pine", "oak", "ash")  # Llevan tronco invisible con colisión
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
        component = actor.skeletal_mesh_component
        component.set_skeletal_mesh_asset(mesh)
        if role in TRUNK_ROLES:
            # Árbol quieto: sin tick ni colisión propia (la da el tronco invisible), para que salga barato.
            component.set_collision_profile_name("NoCollision")
            # Con no_skeleton_update desde el principio los huesos no llegan a calcularse y el árbol sale
            # emborronado en Play. Se deja en False y el modo de juego lo congela tras el primer fotograma
            # (AForgeGameMode::BeginPlay busca esta etiqueta).
            component.set_editor_property("no_skeleton_update", False)
            actor.tags = list(actor.tags) + ["ArbolQuieto"]
            component.set_editor_property("visibility_based_anim_tick_option",
                                          unreal.VisibilityBasedAnimTickOption.ONLY_TICK_POSE_WHEN_RENDERED)
            component.set_component_tick_enabled(False)
            actor.set_actor_tick_enabled(False)
            collision = False
        else:
            component.set_collision_profile_name("BlockAll")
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
        TRUNKS[actor.get_actor_label()] = trunk
    return actor


# ---- Recolección (hito 9): la regla la pone un AForgeResourceNode junto al modelo que ya se ve ----
TRUNKS = {}  # Etiqueta del árbol → su tronco invisible con colisión
GATHER_TREES = {"pine": "arbol_pino", "oak": "arbol_roble"}  # Los fresnos son decorado (PROVISIONAL)
_node_class = unreal.load_class(None, "/Script/ProjectForge.ForgeResourceNode")
node_count = {}


def movable(actor):
    """El árbol cae y la roca tiembla: los actores estáticos no se pueden mover en juego."""
    if isinstance(actor, unreal.StaticMeshActor):
        actor.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)


def resource_node(resource_id, x, y, visual, trunk=None, height_m=10.0):
    """Hace recolectable un modelo ya colocado (roca o árbol) con su base en (x, y)."""
    movable(visual)
    node = actors.spawn_actor_from_class(_node_class, unreal.Vector(x * M, y * M, 0))
    node_count[resource_id] = node_count.get(resource_id, 0) + 1
    node.set_actor_label(f"{PREFIX}Recurso_{resource_id}_{node_count[resource_id]}")
    node.set_editor_property("resource_id", resource_id)
    node.set_editor_property("model", visual)
    if trunk:
        node.set_editor_property("trunk", trunk)
    node.set_editor_property("tree_height", height_m * M)
    return node


def tree(role, label, x, y, size):
    """Árbol de terceros; si su especie se tala, como actor suelto (para poder caer) y con su recurso."""
    if role not in GATHER_TREES:
        return model(role, label, x, y, size)
    actor = model(role, label, x, y, size, instanced=False)
    resource_node(GATHER_TREES[role], x, y, actor, TRUNKS[actor.get_actor_label()], size[2])
    return actor


def gray_tree(resource_id, label, x, y, trunk_size, crown_kind, crown_size, crown_base):
    """Árbol gris: el tronco es el modelo y la colisión; la copa va enganchada y cae con él."""
    trunk = shape("cylinder", label + "_Tronco", x, y, trunk_size)
    crown = shape(crown_kind, label + "_Copa", x, y, crown_size, base_z=crown_base)
    movable(trunk)
    movable(crown)
    keep = unreal.AttachmentRule.KEEP_WORLD
    crown.attach_to_actor(trunk, "", keep, keep, keep, False)
    resource_node(resource_id, x, y, trunk, trunk, crown_base + crown_size[2])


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


def sign_yaw(x, y):
    """Los rótulos se leen viniendo del pueblo, que está en el centro. Igual que en face_zone_signs.py."""
    return math.degrees(math.atan2(-y, -x)) if math.hypot(x, y) > 25 else 0.0


def label(text, x, y, z=6.0):
    actor = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x * M, y * M, z * M))
    actor.set_actor_label(PREFIX + "Rotulo_" + text.replace(" ", "_"))
    actor.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=sign_yaw(x, y)), False)
    comp = actor.text_render
    comp.set_text(unreal.Text(text))
    comp.set_world_size(140)
    comp.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    comp.set_text_render_color(unreal.Color(255, 220, 120, 255))
    return actor


def mountain(name, x, y, size, foot_rocks=True):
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
    # Rocas sueltas al pie (no en las montañas del cerco, que quedan detrás del muro).
    for i in range(14 if foot_rocks else 0):
        angle = pick_rng.uniform(0, 2 * math.pi)
        dist = radius * pick_rng.uniform(1.0, 1.25)
        if has_model("rock"):
            model("rock", f"{name}_Roca_{i + 1}", x + math.cos(angle) * dist, y + math.sin(angle) * dist,
                  (3, 3, pick_rng.uniform(1.2, 3.5)))


def _pick_role(roles):
    """Elige una especie según los pesos [(papel, peso)]."""
    pick = pick_rng.uniform(0, sum(w for _, w in roles))
    for role, w in roles:
        pick -= w
        if pick <= 0:
            return role
    return roles[-1][0]


def groves(name, role_weights, x0, x1, y0, y1, heights, radius_m=(8, 13), gap_m=(5, 9), tree_m=4.5, avoid=()):
    """Bosque hecho de arboledas: manchas de árboles seguidos con pasillos libres entre ellas (20 dic, Paola).

    Cada arboleda es una mancha irregular de radio radius_m con los troncos a tree_m metros como mínimo; entre una
    arboleda y la siguiente quedan gap_m metros sin árboles, que se leen como senderos que serpentean por el bosque.
    role_weights: [(papel, peso)] para mezclar especies. avoid: [(x, y, radio)] sin árboles (claros, montañas).
    Devuelve el número de árboles.
    """
    roles = [(r, w) for r, w in role_weights if has_model(r)]
    if not roles:
        return 0
    # 1) Centros de las arboledas: al azar, sin solaparse y dejando el pasillo entre bordes.
    centers = []
    for _ in range(int((x1 - x0) * (y1 - y0) / (radius_m[0] ** 2) * 2)):
        cx, cy = pick_rng.uniform(x0, x1), pick_rng.uniform(y0, y1)
        r = pick_rng.uniform(*radius_m)
        if any(math.dist((cx, cy), (ax, ay)) < ar + r * 0.6 for ax, ay, ar in avoid):
            continue
        if all(math.dist((cx, cy), (ox, oy)) >= r + orr + pick_rng.uniform(*gap_m) for ox, oy, orr, _ in centers):
            # Borde ondulado: dos armónicos con fase al azar, para que no parezcan círculos.
            centers.append((cx, cy, r, (pick_rng.uniform(0, 6.3), pick_rng.uniform(0, 6.3))))
    # 2) Árboles dentro de cada mancha, apretados pero sin que se toquen los troncos.
    count = 0
    for g, (cx, cy, r, (p2, p3)) in enumerate(centers):
        placed = []
        for _ in range(int(r * r / (tree_m * tree_m) * 8)):
            angle, dist = pick_rng.uniform(0, 2 * math.pi), r * pick_rng.uniform(0, 1) ** 0.5
            edge = r * (1 + 0.18 * math.sin(2 * angle + p2) + 0.12 * math.sin(3 * angle + p3))
            if dist > edge:
                continue
            px, py = cx + dist * math.cos(angle), cy + dist * math.sin(angle)
            if any(math.dist((px, py), q) < tree_m for q in placed):
                continue
            if any(math.dist((px, py), (ax, ay)) < ar for ax, ay, ar in avoid):
                continue
            placed.append((px, py))
        for i, (px, py) in enumerate(placed):
            # Los del centro de la mancha, algo más altos: la arboleda se ve como un bulto con forma.
            lift = 1.0 + 0.15 * (1 - math.dist((px, py), (cx, cy)) / r)
            placed_tree = tree(_pick_role(roles), f"{name}_{g + 1}_{i + 1}", px, py,
                               (4, 4, pick_rng.uniform(*heights) * lift))
            if isinstance(placed_tree, unreal.SkeletalMeshActor):  # Solo si no se pudo pasar a malla estática
                placed_tree.skeletal_mesh_component.set_component_tick_enabled(False)
        count += len(placed)
    return count


def procedural_ground(name, color_a, color_b, patch_m, grain_m, two_sided=False):
    """Material de suelo propio (sin texturas): dos colores mezclados con ruido grande y grano fino.

    two_sided: para las colinas, cuya malla generada podría salir con las caras hacia dentro.
    """
    path = f"/Game/Local/Zona/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, "/Game/Local/Zona", unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    mat.set_editor_property("two_sided", two_sided)
    mat.set_editor_property("used_with_instanced_static_meshes", True)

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
# Zona de 7 × 7 casillas de 44,5 m (20 dic, Paola; antes 8 × 8 = 356 m): 312 m de lado, centrada en el pueblo.
# Las colinas del borde ocupan la última franja, así que la parte llana jugable es de unos 270 m.
ZONE_SIZE_M = 312
HALF_M = ZONE_SIZE_M / 2
GRASS = procedural_ground("M_Suelo_Cesped", (0.16, 0.30, 0.07), (0.24, 0.36, 0.10), 14.0, 0.6)
DIRT = procedural_ground("M_Suelo_Tierra", (0.26, 0.18, 0.11), (0.33, 0.25, 0.15), 6.0, 0.3)
for actor in actors.get_all_level_actors():
    if actor.get_actor_label() == "Suelo" and isinstance(actor, unreal.StaticMeshActor):
        actor.set_actor_scale3d(unreal.Vector(ZONE_SIZE_M, ZONE_SIZE_M, 1))
        actor.static_mesh_component.set_material(0, GRASS)
        surface("ground", actor, ZONE_SIZE_M)  # Superficie de Megascans si algún día se apunta en zone_assets
# Suelo exterior, un poco por debajo, bajo las colinas del borde y más allá: desde lo alto de una montaña
# no se ve el final del mundo. Sin colisión (no se puede llegar: lo impiden las colinas y el muro invisible).
outer = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -5))
outer.set_actor_label(PREFIX + "Suelo_Exterior")
outer.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
outer.set_actor_scale3d(unreal.Vector(8000, 8000, 1))  # 8 km: la niebla se come el borde mucho antes
outer.static_mesh_component.set_material(0, GRASS)
outer.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
# Todo el pueblo (círculo de 50 m) con suelo de tierra; también el campamento de la pradera.
village = shape("cylinder", "Suelo_Pueblo", 0, 0, (100, 100, 0.02), base_z=0.01)
village.static_mesh_component.set_material(0, DIRT)
village.set_actor_enable_collision(False)
# Matas de hierba de Megascans en las zonas abiertas (si están importadas).
scatter("grass", "Hierba_Campo", 45, 0, 22, 25, 0.5)
scatter("grass", "Hierba_Pradera", 40, 88, 38, 80, 0.6)
scatter("grass", "Hierba_Norte", -90, -10, 32, 60, 0.5)
scatter("grass", "Hierba_Oeste", 60, 55, 35, 60, 0.5)

def vein(resource_id, name, x, y):
    """Veta de mineral: roca de Megascans si está importada; si no, el cubo gris. El recurso le añade el mineral."""
    if has_model("rock"):
        rock = model("rock", f"Veta_{name}", x, y, (2, 2, 1.4), instanced=False)
    else:
        rock = shape("cube", f"Veta_{name}", x, y, (1.5, 1.5, 1.2))
    resource_node(resource_id, x, y, rock)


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


def station(station_id, x, y, stand_cm, glow_cm=(0, 0, 90), ember_cm=(60, 60, 12), yaw=-90.0):
    """Hace usable con E una estación de fabricación ya dibujada (hito 10): horno, yunque o banco.
    yaw es hacia dónde queda quien trabaja (-90 = delante, hacia -Y); stand_cm, a qué distancia del centro."""
    actor = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeStation"),
                                          unreal.Vector(x * M, y * M, 0), unreal.Rotator(0, 0, yaw))
    actor.set_actor_label(f"{PREFIX}Estacion_{station_id}")
    actor.set_editor_property("station_id", station_id)
    actor.set_editor_property("stand_distance", stand_cm)
    actor.set_editor_property("glow_offset", unreal.Vector(*glow_cm))
    actor.set_editor_property("ember_size", unreal.Vector(*ember_cm))


def smith(x, y):
    """Herrero: cuerpo gris provisional (hito 15) y el actor que da el encargo con E."""
    shape("cylinder", "Herrero", x, y, (0.6, 0.6, 1.8))
    actor = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeSmith"),
                                          unreal.Vector(x * M, y * M, 0))
    actor.set_actor_label(PREFIX + "Herrero_Encargo")


def counter(counter_id, x, y, body=None):
    """Mostrador que se usa con E (hito 11): comerciante o almacen. Se atiende desde +Y (la plaza). body es dónde
    queda el cuerpo gris de quien atiende, si lo hay (provisional, hito 15)."""
    if body:
        shape("cylinder", f"Mostrador_{counter_id}_Cuerpo", *body, (0.6, 0.6, 1.8))
    actor = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeCounter"),
                                          unreal.Vector(x * M, y * M, 0), unreal.Rotator(0, 0, 90))
    actor.set_actor_label(f"{PREFIX}Mostrador_{counter_id}")
    actor.set_editor_property("counter_id", counter_id)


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
    shape("cube", "Forja_Horno", -11.6, 7.0, (1.3, 1.1, 1.1))
    smith(-7.3, 3.4)
    station("horno", -11.6, 7.0, 105, (0, 0, 112), (80, 100, 12))
    station("yunque", -9, 3.2, 72)
    zone_buildings.build(actors, PREFIX, "carpinteria", "Carpinteria", 10, 7, 0)
    station("banco", 10, 7.3, 85)
    zone_buildings.build(actors, PREFIX, "comerciante", "Comerciante", 0, -10, 180)
    zone_buildings.build(actors, PREFIX, "almacen", "Almacen", 5, -5, 180)
    counter("comerciante", 0, -9.2, body=(0, -10))
    counter("almacen", 4.1, -4.2)
else:
    for i, (hx, hy) in enumerate([(-18, 18), (18, 18), (-18, -18), (18, -18)]):
        shape("cube", f"Casa_{i + 1}", hx, hy, (8, 6, 5))
        shape("cone", f"Tejado_{i + 1}", hx, hy, (9, 7, 2.5), base_z=5)
    shape("cube", "Forja", -10, 6, (5, 4, 3))
    shape("cylinder", "Forja_Chimenea", -11.5, 7.2, (1, 1, 3), base_z=3)
    shape("cube", "Forja_Yunque", -6.5, 4, (1, 0.5, 0.8))
    shape("cube", "Forja_Horno", -10, 3.3, (1.3, 1.1, 1.1))
    smith(-6.5, 6.5)
    shape("cube", "Banco_Carpintero", 10, 6, (3, 1.5, 1))
    station("horno", -10, 3.3, 105, (0, 0, 112), (80, 100, 12))
    station("yunque", -6.5, 4, 72)
    station("banco", 10, 6, 122)
    shape("cube", "Comerciante", 0, -10, (4, 2, 2.5))
    shape("cube", "Almacen", 4, -4, (1, 0.7, 0.7))
    counter("comerciante", 0, -9.2, body=(2.6, -9.4))
    counter("almacen", 4, -4)
label("Forja", -10, 6, 7)
label("Carpinteria", 10, 6, 5)
label("Comerciante", 0, -10, 5)
label("Almacen", 4, -4, 4)
# Caminos de piedra (Megascans) del pueblo al punto seguro, al campo de entrenamiento y a la pradera.
path_tiles("Camino_Sur", (0, -12), (0, -30))
path_tiles("Camino_Campo", (12, 0), (33, 0))
path_tiles("Camino_Pradera", (8, 12), (35, 78))

# ---- Campo de entrenamiento (45, 0) ----
label("Campo de entrenamiento", 45, 0, 8)
shape("cylinder", "Arena", 45, 0, (24, 24, 0.05))
for i, (dx, dy) in enumerate([(-5, 5), (5, 5), (0, -5)]):
    dummy = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.TargetDummy"),
                                          unreal.Vector((45 + dx) * M, dy * M, 80))
    dummy.set_actor_label(PREFIX + f"Muneco_{i + 1}")

# ---- Posiciones de la zona 7 × 7 (20 dic): todo un poco más cerca del pueblo que en la de 8 × 8 ----
LOW_PEAK = (-85, -68)    # Montaña baja: cobre, estaño y carbón
HIGH_PEAK = (82, -80)    # Montaña alta: hierro, con robles al pie
CAMP = (40, 88)          # Campamento de saqueadores en la pradera
RIFT = (112, 10)         # Grieta de anomalía (mazmorra)

# ---- Zonas de enemigos (hito 8, 21 dic, Paola): cada tipo en su zona, lejos del pueblo, donde reaparece ----
# Posiciones PROVISIONALES (m), todas a 95–130 m del pueblo. (clase, nombre, x, y, miembros, separación, extras)
ZONES = [
    ("ForgeRaider", "Campamento de saqueadores", *CAMP, 5, 5, dict(elite_count=1, elite_traits="Caudillo")),
    ("ForgeJavelineer", "Lanzadores", 5, 112, 3, 6, {}),
    ("ForgeDuelist", "Duelistas", 76, 62, 2, 3, {}),
    ("ForgeWallbreaker", "Cantera de rompemuros", -102, -8, 2, 5, {}),
    ("ForgeBoar", "Jabalies del robledal", -5, -102, 2, 6, {}),
    ("ForgeWolf", "Lobos", 78, 108, 3, 4, dict(first_distracts=True)),
    ("ForgeDeer", "Ciervos del pinar", -85, 72, 3, 5, {}),
    ("ForgeLarva", "Larvas de la grieta", 103, 2, 5, 5,
     dict(waves=3, wave_delay=6.0, activation_radius=2500.0, respawn_seconds=240.0)),
    # Fuera de rango (5.2): un rompemuros élite muy por encima del nivel de la zona, apartado de los caminos.
    ("ForgeWallbreaker", "Fuera de rango", -120, -114, 1, 0,
     dict(level_override=18, elite_count=1, elite_traits="Acorazado, Inamovible", respawn_seconds=600.0)),
]
# ---- Vetas (hito 9): en arco al pie de cada montaña, por fuera de las rocas sueltas. PROVISIONAL ----
# (recurso, nombre, montaña, radio en m, ángulos en grados). Cobre y estaño se alternan en la cara del pueblo.
VEIN_ARCS = [
    ("veta_cobre", "Cobre", LOW_PEAK, 41, (75, 45, 15)),
    ("veta_estano", "Estano", LOW_PEAK, 41, (60, 30, 0)),
    ("veta_carbon", "Carbon", LOW_PEAK, 41, (90, -18, -36)),
    ("veta_hierro", "Hierro", HIGH_PEAK, 59, (150, 170, 190, 205)),
]
VEINS = [(rid, f"{name}_{i + 1}", peak[0] + radius * math.cos(math.radians(a)), peak[1] + radius * math.sin(math.radians(a)))
         for rid, name, peak, radius, angles in VEIN_ARCS for i, a in enumerate(angles)]
VEIN_CLEAR = [(x, y, 4) for _, _, x, y in VEINS]  # Ningún árbol encima de una veta

ZONE_CLEAR = {name: (x, y, 14) for _, name, x, y, *_ in ZONES}  # Claros sin árboles alrededor de cada zona

# ---- Bosques en arboledas (20 dic, Paola): manchas de árboles seguidos con senderos entre medias ----
# Noroeste: pinar T1 con algún fresno. Este: bosque mixto de fresnos con claro en la grieta.
# Entre las dos montañas: robledal T2. Los fresnos europeos (nuevos) se mezclan en los tres.
if has_model("pine") or has_model("oak") or has_model("ash"):
    n1 = groves("Pinar", [("pine", 3), ("ash", 1)], -124, -40, 15, 120, (13, 20),
                avoid=[ZONE_CLEAR["Ciervos del pinar"], ZONE_CLEAR["Cantera de rompemuros"]])
    n2 = groves("Bosque_Mixto", [("ash", 3), ("pine", 1), ("oak", 1)], 92, 124, -5, 120, (12, 19),
                avoid=[(*RIFT, 16), ZONE_CLEAR["Lobos"], ZONE_CLEAR["Larvas de la grieta"]])
    n3 = groves("Robledal", [("oak", 3), ("ash", 1), ("pine", 1)], -45, 30, -124, -82, (12, 18),
                avoid=[(*LOW_PEAK, 38), (*HIGH_PEAK, 52), ZONE_CLEAR["Jabalies del robledal"], *VEIN_CLEAR])
    unreal.log(f"Arboledas: {n1} + {n2} + {n3} árboles")
else:
    for i in range(14):
        px, py = -55 + rng.uniform(-14, 14), 45 + rng.uniform(-12, 12)
        gray_tree("arbol_pino", f"Pino_{i + 1}", px, py, (0.5, 0.5, 6), "cone", (3, 3, 5), 4)
label("Bosque de pinos (T1)", -86, 72, 24)
label("Bosque mixto", 113, 70, 24)
label("Robledal (T2)", -8, -108, 22)

# ---- Montaña baja: cobre, estaño y carbón ----
mountain("Montana_Baja", *LOW_PEAK, (60, 60, 40))
label("Montana baja (40 m)", *LOW_PEAK, 44)

# ---- Montaña alta: hierro, con robles al pie ----
mountain("Montana_Alta", *HIGH_PEAK, (90, 90, 80))
label("Montana alta (80 m)", *HIGH_PEAK, 84)
OAKS = (HIGH_PEAK[0] - 45, HIGH_PEAK[1] - 10)
for i in range(5):
    ox, oy = OAKS[0] + rng.uniform(-8, 8), OAKS[1] + rng.uniform(-10, 10)
    if has_model("oak"):
        tree("oak", f"Roble_{i + 1}", ox, oy, (5, 5, rng.uniform(9, 12)))
    else:
        gray_tree("arbol_roble", f"Roble_{i + 1}", ox, oy, (0.9, 0.9, 5), "sphere", (5, 5, 4), 4)
label("Robles (T2)", *OAKS, 11)

# ---- Vetas de mineral (hito 9) ----
for rid, name, vx, vy in VEINS:
    vein(rid, name, vx, vy)
    label({"veta_cobre": "Cobre", "veta_estano": "Estano", "veta_carbon": "Carbon (Mineria 10)",
           "veta_hierro": "Hierro (T2)"}[rid], vx, vy, 2.6).text_render.set_world_size(60)

# ---- Zonas de enemigos (hito 8) ----
# Cada zona es un AForgeEnemyCamp: saca a sus miembros al empezar la partida y los repone tras un tiempo de juego,
# con el jugador lejos y sin que lo vea (5.1). Las larvas salen en oleadas al acercarte a la grieta.
shape("cylinder", "Campamento_Saqueadores", *CAMP, (16, 16, 0.05))
shape("cylinder", "Cantera_Suelo", -102, -8, (14, 14, 0.05))
for i, (dx, dy, h) in enumerate([(-6, 4, 2.5), (5, 6, 1.6), (7, -4, 3.2), (-4, -6, 1.2)]):
    shape("cube", f"Cantera_Bloque_{i + 1}", -102 + dx, -8 + dy, (2.2, 1.8, h), yaw=17 * i)
camp_class = unreal.load_class(None, "/Script/ProjectForge.ForgeEnemyCamp")
for class_name, zone, zx, zy, count, spread, extra in ZONES:
    enemy_class = unreal.load_class(None, f"/Script/ProjectForge.{class_name}")
    # Miran hacia el pueblo, que está en el origen.
    yaw = math.degrees(math.atan2(-zy, -zx))
    camp = actors.spawn_actor_from_class(camp_class, unreal.Vector(zx * M, zy * M, 50), unreal.Rotator(0, 0, yaw))
    camp.set_actor_label(PREFIX + "Enemigos_" + zone.replace(" ", "_"))
    camp.set_editor_property("zone_name", zone)
    camp.set_editor_property("enemy_class", enemy_class)
    camp.set_editor_property("count", count)
    camp.set_editor_property("spread_radius", spread * M)
    for key, value in extra.items():
        camp.set_editor_property(key, value)
    label(zone, zx, zy, 5)
# ---- Grieta de anomalía: el acceso a la mazmorra (hito 13) ----
# El muro del 20 dic deja un hueco y dentro está la grieta (AForgeRift), que se usa con E. Medidas PROVISIONALES.
RIFT_YAW = 20
RIFT_WALL = (1, 9, 9)        # Fondo, ancho y alto del muro (m)
RIFT_GAP = (4.2, 4.8)        # Hueco para la grieta y su marco de piedra (m)


def rift_offset(along):
    """Punto a `along` metros del centro del muro, a lo largo de su cara (eje Y local girado RIFT_YAW)."""
    a = math.radians(RIFT_YAW)
    return RIFT[0] - along * math.sin(a), RIFT[1] + along * math.cos(a)


side_w = (RIFT_WALL[1] - RIFT_GAP[0]) / 2
for name, sign in (("Izquierda", -1), ("Derecha", 1)):
    shape("cube", f"Grieta_Anomalia_{name}", *rift_offset(sign * (RIFT_GAP[0] + side_w) / 2),
          (RIFT_WALL[0], side_w, RIFT_WALL[2]), yaw=RIFT_YAW)
shape("cube", "Grieta_Anomalia_Dintel", *RIFT, (RIFT_WALL[0], RIFT_GAP[0], RIFT_WALL[2] - RIFT_GAP[1]),
      base_z=RIFT_GAP[1], yaw=RIFT_YAW)
rift = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeRift"),
                                     unreal.Vector(RIFT[0] * M, RIFT[1] * M, 0), unreal.Rotator(0, 0, RIFT_YAW))
rift.set_actor_label(PREFIX + "Grieta_Anomalia_Acceso")
label("Grieta de anomalia (mazmorra)", *RIFT, 12)


# ---- Cerco de montañas que cierra la zona (20 dic, Paola): sin fronteras infinitas ----
# Primera fila: acantilados de Megascans con la cara hacia el pueblo, uno junto a otro y solapados.
# Detrás, montañas de roca como las de dentro (mountain()), que tapan la espalda abierta de los acantilados
# y dan siluetas de picos desde lejos. Sin acantilados importados, solo quedan las montañas de roca.
def cliff_face_yaw(mesh):
    """Hacia dónde mira la cara del acantilado, en grados en el espacio de la malla.

    Primero zone_assets.CLIFF_FACE_YAW (si se apuntó a mano). Si no, se calcula: los acantilados son fachadas
    abiertas por detrás, así que la suma de las normales de sus triángulos (por área) apunta hacia fuera de la cara.
    """
    name = mesh.get_name()
    if name in zone_assets.CLIFF_FACE_YAW:
        return zone_assets.CLIFF_FACE_YAW[name]
    try:
        dyn = unreal.DynamicMesh()
        unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
            mesh, dyn, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        total = unreal.GeometryScript_MeshQueries.get_num_triangle_i_ds(dyn)
        nx = ny = 0.0
        for tid in range(0, total, max(1, total // 4000)):  # Unos 4 000 triángulos de muestra bastan
            result = unreal.GeometryScript_MeshQueries.get_triangle_positions(dyn, tid)
            vertices = [v for v in result if isinstance(v, unreal.Vector)]  # El orden de salida varía
            if len(vertices) != 3:
                continue
            a, b, c = vertices
            ux, uy, uz = b.x - a.x, b.y - a.y, b.z - a.z
            vx, vy, vz = c.x - a.x, c.y - a.y, c.z - a.z
            nx += uy * vz - uz * vy
            ny += uz * vx - ux * vz
        # Unreal usa ejes de mano izquierda: con este orden de vértices el producto vectorial sale hacia la
        # espalda de la cara, así que se invierte (sin esto los acantilados se veían de espaldas, 20 dic).
        yaw = math.degrees(math.atan2(-ny, -nx))
        unreal.log(f"[zona] Cara del acantilado {name}: {yaw:.0f}° (apúntalo en CLIFF_FACE_YAW si no acierta)")
        return yaw
    except Exception as error:  # noqa: BLE001  API de Geometry Script distinta
        unreal.log_warning(f"[zona] No puedo calcular la cara de {name} ({error}); uso 0°")
        return 0.0


def place_cliff(name, mesh, face_yaw, px, py, inward, height):
    """Acantilado con la cara hacia `inward` (radianes) y el centro de su caja en (px, py). Devuelve su ancho (m)."""
    bounds = mesh.get_bounds()
    k = height * M / max(1.0, bounds.box_extent.z * 2)
    yaw = math.degrees(inward) - face_yaw
    a = math.radians(yaw)
    # El pivote de la malla no está en el centro de su caja: se corrige para que el centro caiga en (px, py).
    ox, oy = bounds.origin.x * k, bounds.origin.y * k
    cx, cy = px * M - (ox * math.cos(a) - oy * math.sin(a)), py * M - (ox * math.sin(a) + oy * math.cos(a))
    z = -3.0 * M - (bounds.origin.z - bounds.box_extent.z) * k  # Hundido 3 m: sin huecos con el suelo
    INSTANCES.add_mesh_instance(mesh, unreal.Transform(unreal.Vector(cx, cy, z), unreal.Rotator(0, 0, yaw),
                                                       unreal.Vector(k, k, k)), True, True)
    f = math.radians(face_yaw + 90)  # Dirección a lo largo de la cara, en el espacio de la malla
    return 2 * (abs(bounds.box_extent.x * math.cos(f)) + abs(bounds.box_extent.y * math.sin(f))) * k / M


def border_ring():
    """Acantilados en los cuatro lados (y alargados para cerrar las esquinas) y montañas de roca detrás."""
    cliffs = [(m, cliff_face_yaw(m)) for m in REAL_MESHES.get("cliff", [])]
    count = 0
    for side in range(4):
        # Ejes del lado: «along» recorre el borde y «across» sale hacia fuera.
        def at(along, across, side=side):
            return [(along, across), (across, -along), (-along, -across), (-across, along)][side]

        inward = math.atan2(-at(0, 1)[1], -at(0, 1)[0])
        t = -HALF_M - 50
        while cliffs and t <= HALF_M + 50:
            mesh, face_yaw = pick_rng.choice(cliffs)
            height = pick_rng.uniform(32, 55)
            # La cara queda en el borde; el centro de la caja, un poco más afuera según el fondo de la malla.
            px, py = at(t, HALF_M + 6 + pick_rng.uniform(-3, 4))
            width = place_cliff(f"Acantilado_{side + 1}_{count + 1}", mesh, face_yaw, px, py,
                                inward + math.radians(pick_rng.uniform(-10, 10)), height)
            t += max(12.0, width * 0.6)  # Se solapan: nada de rendijas entre uno y otro
            count += 1
        t = -HALF_M - 40
        while t <= HALF_M + 40:
            px, py = at(t + pick_rng.uniform(-6, 6), HALF_M + 50 + pick_rng.uniform(-5, 10))
            w = pick_rng.uniform(65, 90)
            mountain(f"Cerco_{side + 1}_{count + 1}", px, py, (w, w, pick_rng.uniform(60, 100)), foot_rocks=False)
            t += 55
            count += 1
    return count


unreal.log(f"Cerco de montañas: {border_ring()} piezas")
# Muro invisible justo detrás de la cara de los acantilados: no se sale de la zona aunque se escale.
WALL_M = HALF_M + 8
for i, (wx, wy, sx, sy) in enumerate([(0, WALL_M, 2 * WALL_M + 4, 2), (0, -WALL_M, 2 * WALL_M + 4, 2),
                                      (WALL_M, 0, 2, 2 * WALL_M + 4), (-WALL_M, 0, 2, 2 * WALL_M + 4)]):
    wall = shape("cube", f"Muro_Invisible_{i + 1}", wx, wy, (sx, sy, 150), base_z=-2)
    wall.set_actor_hidden_in_game(True)
    wall.static_mesh_component.set_visibility(False)
    wall.static_mesh_component.set_cast_shadow(False)

# Niebla de altura suave: funde las montañas del fondo y el suelo lejano con el cielo (desde la montaña alta
# se veía el borde del suelo exterior, 20 dic).
# Solo si el mapa no tiene ya una niebla puesta a mano.
if not any(isinstance(a, unreal.ExponentialHeightFog) for a in actors.get_all_level_actors()):
    fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    fog.set_actor_label(PREFIX + "Niebla")
    fog_comp = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fog_comp.set_editor_property("fog_density", 0.012)
    fog_comp.set_editor_property("fog_height_falloff", 0.02)  # Llega también a lo alto de las montañas
    fog_comp.set_editor_property("start_distance", 15000.0)


# ---- Nubes (20 dic, Paola): sencillas, para que el cielo no se vea vacío ----
def cloud_mesh():
    """Bola de nube: copia de la esfera básica con un material propio, blanco y mate, con la panza algo gris.

    Iluminado (el sol la tiñe al atardecer) con un poco de emisión para que la sombra propia no salga negra.
    """
    path = "/Game/Local/Zona/SM_Nube"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat_path = "/Game/Local/Zona/M_Nube"
    if unreal.EditorAssetLibrary.does_asset_exist(mat_path):
        mat = unreal.load_asset(mat_path)
    else:
        mel = unreal.MaterialEditingLibrary
        mat = tools.create_asset("M_Nube", "/Game/Local/Zona", unreal.Material, unreal.MaterialFactoryNew())
        mat.set_editor_property("used_with_instanced_static_meshes", True)
        white = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, -200)
        white.set_editor_property("constant", unreal.LinearColor(0.92, 0.93, 0.96, 1.0))
        mel.connect_material_property(white, "", unreal.MaterialProperty.MP_BASE_COLOR)
        rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 0)
        rough.set_editor_property("r", 1.0)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        # Emisión: más clara arriba que abajo, según hacia dónde mira la superficie.
        normal = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -900, 200)
        up = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -750, 200)
        up.set_editor_property("r", False)
        up.set_editor_property("g", False)
        up.set_editor_property("b", True)
        mel.connect_material_expressions(normal, "", up, "")
        remap = mel.create_material_expression(mat, unreal.MaterialExpressionConstantBiasScale, -600, 200)
        remap.set_editor_property("bias", 1.0)
        remap.set_editor_property("scale", 0.5)
        mel.connect_material_expressions(up, "", remap, "")
        belly = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, 350)
        belly.set_editor_property("constant", unreal.LinearColor(0.10, 0.11, 0.14, 1.0))
        top = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, 450)
        top.set_editor_property("constant", unreal.LinearColor(0.30, 0.30, 0.32, 1.0))
        glow = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -350, 300)
        mel.connect_material_expressions(belly, "", glow, "A")
        mel.connect_material_expressions(top, "", glow, "B")
        mel.connect_material_expressions(remap, "", glow, "Alpha")
        mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        mel.recompile_material(mat)
        unreal.EditorAssetLibrary.save_loaded_asset(mat)
    static = unreal.EditorAssetLibrary.duplicate_asset("/Engine/BasicShapes/Sphere", path)
    static.set_material(0, mat)
    unreal.EditorAssetLibrary.save_loaded_asset(static, False)
    return static


CLOUDS = _group("Nubes")
CLOUDS.set_cast_shadows(False)  # Más barato y sin manchas oscuras que se queden quietas en el suelo
CLOUD = cloud_mesh()
cloud_rng = random.Random(23)


def cloud(x, y, z, length):
    """Una nube de cúmulo: base plana de bolas anchas y aplastadas, y encima unas pocas más redondas."""
    yaw = cloud_rng.uniform(0, 360)
    a = math.radians(yaw)
    for i in range(cloud_rng.randint(3, 5)):     # Base
        u = cloud_rng.uniform(-0.5, 0.5) * length
        v = cloud_rng.uniform(-0.15, 0.15) * length
        w = length * cloud_rng.uniform(0.35, 0.55)
        instance(CLOUDS, CLOUD, x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a),
                 _fit(CLOUD, (w, w * 0.7, w * 0.28), False), z, yaw, False)
    for i in range(cloud_rng.randint(2, 4)):     # Copete
        u = cloud_rng.uniform(-0.3, 0.3) * length
        v = cloud_rng.uniform(-0.1, 0.1) * length
        w = length * cloud_rng.uniform(0.22, 0.38)
        instance(CLOUDS, CLOUD, x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a),
                 _fit(CLOUD, (w, w, w * 0.7), False), z + length * 0.05, yaw, False)


# Unas 24 nubes en un anillo amplio alrededor de la zona, a 250–400 m de altura: se ven desde el suelo
# hacia cualquier lado sin taparse unas a otras.
for i in range(24):
    ang = 2 * math.pi * i / 24 + cloud_rng.uniform(-0.12, 0.12)
    dist = cloud_rng.uniform(120, 650)
    cloud(math.cos(ang) * dist, math.sin(ang) * dist, cloud_rng.uniform(250, 400), cloud_rng.uniform(50, 110))

# Punto de inicio en la entrada del pueblo: también es el punto seguro donde se reaparece (hito 5).
label("Punto seguro", 0, -25, 4)
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.PlayerStart):
        actor.set_actor_location(unreal.Vector(0, -25 * M, 120), False, False)
        actor.set_actor_rotation(unreal.Rotator(0, 0, 90), False)

unreal.log(f"Recursos recolectables: {node_count}")
level_subsystem.save_current_level()
unreal.log("Zona de pruebas construida")
