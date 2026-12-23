"""Vida del pueblo sobre el mapa (Paola, 23 dic): plaza, calles, arco, vallas, torres, taberna, patios, señales, humo,
banderines, animales y sonidos. No mueve ni cambia edificios, vecinos, estaciones ni la luz general.

Dónde va cada cosa está en village_plan.py, y sus formas, en village_props.py. Lo llaman rebuild_village.py y
create_test_zone.py. Se puede repetir: quita lo suyo (etiquetas «Zona_Vida_…») y lo vuelve a poner. Los assets van a
/Game/Local/Pueblo, que no se sube. Cifras PROVISIONALES.
"""
import glob
import math
import os

import unreal

import craft_tools
import village_plan as plan
import village_props as props
import zone_buildings as zb
from material_builder import FLOAT1, FLOAT3, Builder
from pincel import PINCEL
from village_geometry import HOJA, Mesh

M = 100.0
TAG = "Vida_"
SOUNDS = "/Game/Local/Combate/Sonidos"
WAVS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Audio", "wav")
# Rótulos flotantes que sustituyen los carteles. Los de fuera del pueblo se quedan.
OLD_LABELS = ("Rotulo_Pueblo", "Rotulo_Forja", "Rotulo_Carpinteria", "Rotulo_Comerciante", "Rotulo_Almacen", "Rotulo_Punto_seguro")
WIND_REACH = 6000.0       # cm: más lejos, las telas dejan de moverse (y de costar)
# Farolas con luz de verdad: corta, sin sombras y apagada de lejos. Las demás solo tienen el cristal encendido.
LIT = {"Farol_1", "Farol_3", "Farol_4", "Farol_5", "Farol_6"}
LIGHT_POWER, LIGHT_REACH, LIGHT_FADE = 2.2, 3.6, 3500.0   # candelas, metros y cm
# Bocas de chimenea (x, y, z en metros del mundo) y fuerza del humo.
SMOKE = [("Cabana", -14.64, 18.0, 6.45, 0.8), ("Piedra", -19.55, -19.15, 5.95, 0.7), ("Huerto", 16.8, -18.9, 5.75, 0.6), ("Forja", -11.6, 7.36, 6.45, 1.25), ("Taberna", 5.22, 19.6, 10.45, 1.1)]
SMOKE_HIGH, SMOKE_DRIFT, SMOKE_SECONDS, PUFFS = 6.5, 3.2, 11.0, 20    # metros que sube, metros que se va de lado, lo que dura y bocanadas
# Sonidos: qué, x, y, z (m), espera mínima y máxima (s), primera vez (s) y volumen.
SPOTS = [
    ("fuego", -11.6, 7.2, 1.1, 4.0, 5.0, 0.0, 1.0), ("gallina", -23.6, 12.4, 0.4, 5.0, 14.0, 2.0, 1.0), ("taberna_murmullo", 0.0, 16.0, 1.6, 4.4, 6.0, 0.0, 1.0),
    ("taberna_crujido", -1.5, 15.0, 3.8, 14.0, 38.0, 8.0, 1.0), ("campana", -18.2, 3.6, 10.8, 240.0, 420.0, 45.0, 1.0),
]
# Gallinas: x, y dentro del corral (m), hasta dónde anda y color.
HENS = [(-0.95, -1.15, 0.65, 0), (0.55, -0.70, 0.70, 1), (1.15, 0.45, 0.60, 0), (0.45, 1.25, 0.45, 2), (-1.35, -0.05, 0.40, 1)]
CAT = (3.7 + 0.35, 3.5 - 1.14, 0.46, -75)     # En el banco del árbol
BIRDS = [(-18.2, 3.6, 17.5, 8.5, 0.0), (-18.2, 3.6, 18.6, 8.8, 0.9), (-18.2, 3.6, 16.6, 9.4, 1.7)]


# ---- Materiales -----------------------------------------------------------------------------------------------------

def wind_material():
    """El material del pueblo, con las telas movidas por el viento. Cuánto se mueve cada punto va en el alfa (loose())."""
    return zb.village_material(name="M_Pueblo_Viento", wind="""
float suelto = saturate((A * 7.0 - round(A * 7.0)) / 0.45);
float2 p = P.xy / 100.0;
float racha = 0.65 + 0.35 * sin(T * 0.43 + p.x * 0.08 + p.y * 0.05);
float ola = sin(T * 2.6 + p.x * 1.9 + p.y * 1.5 + P.z * 0.012);
float temblor = sin(T * 6.1 + p.x * 4.7 - p.y * 3.9 + P.z * 0.05);
float fuerza = suelto * racha;
return float3(0.80, 0.60, 0.0) * fuerza * (6.0 + 10.0 * ola + 2.5 * temblor) + float3(0.0, 0.0, 1.0) * fuerza * (1.5 + 2.0 * ola);""")


def smoke_material():
    """Bocanadas que salen de la chimenea, crecen, se van con el viento y se deshacen. Todo en el material: no hay física."""
    b = Builder(zb.FOLDER, "M_Pueblo_Humo", keep=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    actor = b.node(unreal.MaterialExpressionActorPositionWS)
    place = b.node(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    away = b.node(unreal.MaterialExpressionSubtract)
    b.link(place, away, "A")
    b.link(actor, away, "B")
    local, seed = b.node(unreal.MaterialExpressionTruncateLWC), b.node(unreal.MaterialExpressionTruncateLWC)
    b.link(away, local)
    b.link(actor, seed)
    data, time = b.node(unreal.MaterialExpressionVertexColor), b.node(unreal.MaterialExpressionTime)
    age = f"float t = frac(T / {SMOKE_SECONDS:.2f} + V.r + frac(S.x * 0.0137 + S.y * 0.0071));"
    b.out(b.custom(FLOAT3, age + f"""
float sube = {SMOKE_HIGH * M:.1f} * (t * 1.25 - 0.25 * t * t);
float lado = {SMOKE_DRIFT * M:.1f} * t * t;
float2 vaiven = float2(sin(T * 0.7 + V.g * 6.28), cos(T * 0.6 + V.g * 9.0)) * 28.0 * t;
return float3(float2(0.80, 0.60) * lado + vaiven, sube) + L * (0.55 + 4.2 * t - 1.0);""", T=time, V=data, S=seed, L=local), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    normal, view = b.node(unreal.MaterialExpressionVertexNormalWS), b.node(unreal.MaterialExpressionCameraVectorWS)
    b.out(b.custom(FLOAT3, "return lerp(float3(0.44, 0.44, 0.47), float3(0.66, 0.63, 0.58), smoothstep(-0.6, 0.9, N.z));", N=normal), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    where = b.position()
    b.out(b.custom(FLOAT1, PINCEL + age + """
float borde = saturate(dot(normalize(N), normalize(C)));
float2 q = float2(P.x + P.y, P.z) / 90.0;
float roto = k.n(q) * 0.6 + k.n(q * 2.7 + 7.0) * 0.4;
return saturate(borde * borde * (0.25 + 1.2 * roto)) * smoothstep(0.0, 0.10, t) * pow(1.0 - t, 1.5) * 0.30;""", T=time, V=data, S=seed, N=normal, C=view, P=where), unreal.MaterialProperty.MP_OPACITY)
    return b.done()


def floor_material():
    """Solo para el nombre: el sonido de los pasos sale de él (forge::surfaceFromName). No se ve."""
    b = Builder(zb.FOLDER, "M_Pueblo_Suelo_Piedra", keep=True)
    b.out(0.9, unreal.MaterialProperty.MP_ROUGHNESS)
    return b.done()


# ---- Mallas ---------------------------------------------------------------------------------------------------------

class Ground(Mesh):
    """Malla de calles: recuerda las losas puestas, para que no se monten."""

    def __init__(self, seed):
        super().__init__(seed)
        self.laid = []

    @staticmethod
    def on_street(x, y):
        return plan.on_street(x, y, -0.02)


def near_wall(x, y):
    return any(plan.to_line((x, y), line) < 0.35 for line in plan.WALLS + plan.FENCES)


def streets():
    m = Ground(7)
    m.laid = [(x, y, max(rx, ry) + 0.12) for x, y, rx, ry, _ in plan.PUDDLES]  # Ninguna losa sobre un charco

    def closed(x, y):
        return plan.blocked(x, y) or near_wall(x, y) or not (-45 < x < 45)

    for _, points, half in plan.STREETS:
        props.calle(m, points, half, lambda x, y: closed(x, y) or plan.in_plaza(x, y, 0.93), 0.46)
    for _, points, half in plan.OLD_PATHS:  # A los caminos de siempre solo se les visten las orillas, dentro del pueblo
        near = [(points[0][0] + (points[-1][0] - points[0][0]) * t / 20, points[0][1] + (points[-1][1] - points[0][1]) * t / 20) for t in range(21)]
        near = [p for p in near if abs(p[0]) < 32 and abs(p[1]) < 32]
        if len(near) > 1:
            props.calle(m, near, half, closed, 0.0)
    for x, y, rx, ry, turn in plan.PUDDLES:
        props.charco(m, x, y, rx, ry, turn)
    return m


def plaza():
    m = Mesh(11)
    props.empedrado(m, *plan.PLAZA, lambda x, y: plan.blocked(x, y, 0.10))
    return m


def bounds():
    m = Mesh(13)
    for line in plan.WALLS:
        props.murete(m, line)
    for line in plan.FENCES:
        props.valla(m, line)
    return m


def shape(kind, x, y, extra, seed):
    """Malla fija y malla suelta de una pieza."""
    m, w = Mesh(seed), Mesh(seed + 1)
    make = getattr(props, kind)
    if kind == "poste":
        make(m, w, plan.arrows(x, y, extra["to"]))
    else:
        make(m, w, **extra)
    return m, w


def puffs():
    m = Mesh(3)
    for i in range(PUFFS):
        first = len(m.colors)
        props.ball(m, 0, 0, 0, 0.30, (1, 1, 1), HOJA, 16, 0.12)
        for k in range(first, len(m.colors)):
            m.colors[k] = (i / PUFFS, (i * 0.37) % 1.0, 0.0, 1.0)
    return m


def import_sounds():
    """Los sonidos del pueblo que falten (create_combat_fx.py los importa todos)."""
    names = {s[0] for s in SPOTS} | {"yunque_golpe", "sierra"}
    tasks = []
    for path in sorted(glob.glob(os.path.join(WAVS, "S_*.wav"))):
        name = os.path.splitext(os.path.basename(path))[0]
        if name[2:].rsplit("_", 1)[0] not in names or zb.assets.does_asset_exist(f"{SOUNDS}/{name}"):
            continue
        task = unreal.AssetImportTask()
        for key, value in (("filename", path), ("destination_path", SOUNDS), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
            task.set_editor_property(key, value)
        tasks.append(task)
    if not tasks:
        return
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        sound = unreal.load_asset(f"{SOUNDS}/{task.get_editor_property('destination_name')}")
        sound.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
        zb.assets.save_loaded_asset(sound)
    unreal.log(f"[Vida] {len(tasks)} sonidos importados")


# ---- En el mapa -----------------------------------------------------------------------------------------------------

def covers(x, y):
    """Sitio ocupado por algo del pueblo: ahí no se planta la hierba del campo."""
    return abs(x) < 46 and abs(y) < 46 and (plan.on_street(x, y, 0.1) or near_wall(x, y) or plan.blocked(x, y, 0.3))


def remove_old(actors, prefix, only=None):
    """only: etiquetas de build_life() que se van a rehacer; si no se dice, todo."""
    gone, labels = 0, not only
    groups = {"Humo": "Humo_", "Animales": ("Gallina_", "Gato", "Pajaro_"), "Sonidos": "Sonido_", "Suelo": "Plaza_Suelo", "Banderines": "Banderines_"}
    ours = [groups.get(o, o) for o in only or ()]
    for actor in actors.get_all_level_actors():
        name = actor.get_actor_label()
        rest = name[len(prefix + TAG):] if name.startswith(prefix + TAG) else None
        mine = rest is not None and (not only or any(rest == o or (rest.startswith(o) and o[-1:] == "_") or rest in (f"{o}_Choque", f"{o}_Tela", f"{o}_Luz") for g in ours for o in ([g] if isinstance(g, str) else g)))
        if mine or (labels and name in [prefix + n for n in OLD_LABELS]):
            actors.destroy_actor(actor)
            gone += 1
    return gone


def clear_grass(actors):
    """Quita solo las matas que pisan calles, vallas o edificios nuevos. Las demás no cambian."""
    gone = 0
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label() != "Estilo_Hierba":
            continue
        for group in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            out = []
            for i in range(group.get_instance_count()):
                at = group.get_instance_transform(i, True).translation
                if covers(at.x / M, at.y / M):
                    out.append(i)
            if out:
                group.remove_instances(out)
                gone += len(out)
    return gone


def build_life(actors, prefix, only=None):
    """only: etiquetas a rehacer (todas si no se dice). Las especiales son Herramientas, Plaza, Calles, Limites, Banderines, Humo, Animales, Sonidos y Suelo."""
    problems = plan.check()
    if problems:
        raise RuntimeError("El plano no cabe: " + "; ".join(problems))
    paint, wind = zb.village_material(), wind_material()
    done = {}
    if not only or "Herramientas" in only:
        craft_tools.bake(zb, paint)

    def wants(label):
        return not only or label in only

    def mesh_actor(static, label, x=0.0, y=0.0, z=0.0, yaw=0.0):
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0, 0, yaw))
        actor.set_actor_label(prefix + TAG + label)
        actor.static_mesh_component.set_static_mesh(static)
        return actor

    def place(meshes, name, label, x=0.0, y=0.0, yaw=0.0, key=None):
        """Pone la pieza: malla visible, su choque y las telas. key: piezas iguales comparten mallas."""
        if key not in done or key is None:
            fixed, loose = meshes()
            made = [zb.bake(fixed, name, paint), None, None]
            if fixed.solids:
                made[1] = zb.bake(fixed.collision(), name + "_Choque_Madera", paint, True)
            if loose and loose.points:
                made[2] = zb.bake(loose, name + "_Tela", wind, nanite=False)
            done[key or name] = made
            unreal.log(f"[Vida] {label}: {len(fixed.triangles)} triángulos, {len(fixed.solids)} cajas de choque")
        fixed, solid, cloth = done[key or name]
        actor = mesh_actor(fixed, label, x, y, 0, yaw)
        actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        actor.set_actor_enable_collision(False)
        if solid:
            actor = mesh_actor(solid, label + "_Choque", x, y, 0, yaw)
            actor.static_mesh_component.set_visibility(False)
            actor.static_mesh_component.set_editor_property("cast_shadow", False)
        if cloth:
            actor = mesh_actor(cloth, label + "_Tela", x, y, 0, yaw)
            component = actor.static_mesh_component
            component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            actor.set_actor_enable_collision(False)
            component.set_editor_property("world_position_offset_disable_distance", int(WIND_REACH))

    shared = {"farol", "poste_puerta"}
    for i, (label, kind, x, y, yaw, _, _, extra) in enumerate(plan.LIFE):
        if wants(label):
            key = kind if kind in shared else None
            place(lambda: shape(kind, x, y, extra, 300 + 2 * i), "SM_Vida_" + (kind if key else label), label, x, y, yaw, key)
        if label in LIT and wants(label):
            a = math.radians(yaw)
            lamp = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector((x + 0.56 * math.sin(a)) * M, (y - 0.56 * math.cos(a)) * M, 2.1 * M))
            lamp.set_actor_label(f"{prefix}{TAG}{label}_Luz")
            light = lamp.point_light_component
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            for key_, value in (("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", LIGHT_POWER), ("attenuation_radius", LIGHT_REACH * M), ("light_color", unreal.Color(r=255, g=196, b=124, a=255)),
                                ("cast_shadows", False), ("source_radius", 8.0), ("specular_scale", 0.2), ("max_draw_distance", LIGHT_FADE), ("max_distance_fade_range", 800.0)):
                light.set_editor_property(key_, value)
    for label, make in (("Plaza", plaza), ("Calles", streets), ("Limites", bounds)):
        if wants(label):
            place(lambda: (make(), None), "SM_Vida_" + label, label)
    if wants("Banderines"):
        for i, points in enumerate(plan.BUNTING):
            m, w = Mesh(900 + i), Mesh(950 + i)
            props.banderines(m, w, points)
            place(lambda: (m, w), f"SM_Vida_Banderines_{i + 1}", f"Banderines_{i + 1}")

    if wants("Suelo"):  # Losa invisible bajo el empedrado: hace que los pasos suenen a piedra (AForgeFeel::FindPaintedGround)
        (cx, cy), (rx, ry) = plan.PLAZA
        actor = mesh_actor(unreal.load_asset("/Engine/BasicShapes/Cylinder"), "Plaza_Suelo", cx, cy, 0.0)
        actor.set_actor_scale3d(unreal.Vector(rx * 2, ry * 2, 0.02))
        component = actor.static_mesh_component
        component.set_material(0, floor_material())
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        actor.set_actor_enable_collision(False)
        component.set_visibility(False)
        component.set_editor_property("cast_shadow", False)

    if wants("Humo"):
        cloud = zb.bake(puffs(), "SM_Vida_Humo", smoke_material(), nanite=False)
        for name, x, y, z, power in SMOKE:
            actor = mesh_actor(cloud, "Humo_" + name, x, y, z)
            actor.set_actor_scale3d(unreal.Vector(power, power, power))
            component = actor.static_mesh_component
            component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            actor.set_actor_enable_collision(False)
            component.set_editor_property("cast_shadow", False)
            component.set_editor_property("bounds_scale", 30.0)  # El material lo lleva lejos de su sitio

    if wants("Animales"):
        def critter(kind, label, x, y, z, yaw, meshes, head, limb, roam, phase=0.0):
            actor = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeCritter"), unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0, 0, yaw))
            actor.set_actor_label(prefix + TAG + label)
            for key, value in (("kind", kind), ("body_mesh", meshes[0]), ("head_mesh", meshes[1]), ("limb_mesh", meshes[2]), ("head_at", unreal.Vector(*(c * M for c in head))),
                               ("limb_at", unreal.Vector(*(c * M for c in limb))), ("roam", roam), ("phase", phase)):
                actor.set_editor_property(key, value)

        def bake_all(parts, name):
            return [zb.bake(p, f"SM_Vida_{name}_{n}", paint) if p else None for p, n in zip(parts, ("Cuerpo", "Cabeza", "Miembro"))]

        home = next(item for item in plan.LIFE if item[0] == "Gallinero")
        hens = [bake_all(props.gallina(k), f"Gallina_{k + 1}") for k in range(3)]
        for i, (x, y, roam, color) in enumerate(HENS):
            critter(unreal.ForgeCritterKind.HEN, f"Gallina_{i + 1}", home[2] + x, home[3] + y, 0, 0, hens[color], props.HEN_HEAD, props.HEN_LEG, roam * M)
        critter(unreal.ForgeCritterKind.CAT, "Gato", *CAT[:3], CAT[3], bake_all(props.gato(), "Gato"), props.CAT_HEAD, props.CAT_TAIL, 0.0)
        bird = bake_all(props.pajaro(), "Pajaro")
        for i, (x, y, z, roam, phase) in enumerate(BIRDS):
            critter(unreal.ForgeCritterKind.BIRD, f"Pajaro_{i + 1}", x, y, z, 0, bird, (0, 0, 0), props.BIRD_WING, roam * M, phase)

    if wants("Sonidos"):
        import_sounds()
        for i, (sound, x, y, z, low, high, first, volume) in enumerate(SPOTS):
            actor = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeSoundSpot"), unreal.Vector(x * M, y * M, z * M))
            actor.set_actor_label(f"{prefix}{TAG}Sonido_{sound}")
            for key, value in (("sound_id", sound), ("min_gap", low), ("max_gap", high), ("first_delay", first), ("volume", volume)):
                actor.set_editor_property(key, value)
