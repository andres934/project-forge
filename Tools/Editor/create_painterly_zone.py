"""Estilo «estilizado pictórico» de la zona de pruebas (aprobado por Paola el 23 dic): paleta, texturas suaves y luz.

Es un punto intermedio a propósito: ni realismo de foto ni anime. Sin contornos y sin luz a escalones; la sombra sigue
siendo gradual y solo se simplifican el color, el detalle y las formas pequeñas.

Se aplica sobre ZonaPruebas, DESPUÉS de create_test_zone.py (y en lugar de set_zone_light.py). Se puede repetir: quita lo
que puso la vez anterior (etiqueta «Estilo_») y parte siempre de los materiales originales. Crea sus materiales en
/Game/Local/Estilo, que no se sube y se vacía en cada ejecución: no guardar nada a mano ahí. Los acantilados
simplificados quedan en /Game/Local/EstiloMallas.

Con la variable de entorno FORGE_ESTILO_COPIA=1 no toca el mapa: trabaja en la copia /Game/Local/Estilo/ZonaPictorica.

Qué cambia, y con qué cifras se ajusta (todas en ESTILO):
- Rocas y acantilados: la textura se ablanda y su color se lleva a tres tonos por familia, con pinceladas anchas. Los
  acantilados usan además una malla con menos triángulos: el aire de foto venía de su relieve fino.
- Suelo y hierba: un solo material que pinta césped, tierra y caminos de losas; matas propias del mismo color que el suelo.
- Árboles: instancias de sus materiales, con menos relieve y un verde de la misma paleta.
- Luz: sol más bajo y cálido, relleno neutro del cielo y bruma que separa los planos.
- Imagen: filtro de pincel (Kuwahara) solo a partir de 15 m y muy leve.
- Casas: yeso, piedra, madera y tejas con el mismo material que la roca.
- Cielo: algo más luminoso y con nubes de borde difuso.

Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_painterly_zone.py"
"""
import math
import os
import random

import unreal

SOURCE_MAP = "/Game/Maps/ZonaPruebas"
FOLDER = "/Game/Local/Estilo"
SIMPLE_FOLDER = "/Game/Local/EstiloMallas"
ON_COPY = os.environ.get("FORGE_ESTILO_COPIA") == "1"
MAP_PATH = f"{FOLDER}/ZonaPictorica" if ON_COPY else SOURCE_MAP
PREFIX = "Estilo_"
M = 100.0

ESTILO = {
    "suavizado": 4.5,      # Niveles de mip de más: cuánto se ablandan las texturas de roca
    "relieve": 0.28,       # 1 = relieve original de la roca, 0 = liso
    "paleta": 0.9,         # 1 = solo la paleta, 0 = el color original de la textura
    "pincelada": 0.22,     # Cuánto se notan las pinceladas en el color del suelo
    "pincelada_roca": 0.30,  # Lo mismo en rocas y acantilados
    "variedad": 1.4,       # Cambios lentos de tono y vetas en la roca; 0 = todas las paredes iguales
    "triangulos_acantilado": 0.02,  # Parte de los triángulos que conserva un acantilado; 1 = malla original
    "trazo_cerca": 0.0,    # Filtro de pincel, radio en píxeles a 15 m o menos (así no se borran ojos ni runas)
    "trazo_lejos": 1.2,    # Lo mismo a partir de 60 m. Con 3, los acantilados salían en bloquecitos y las copas borrosas
    "sol": 3.4,            # Lux (el mapa aprobado usa 3)
    "cielo": 1.1,          # Relleno del cielo. Con 1,35 y tinte azul, las sombras y el metal oscuro salían azules
    "azul_cielo": 1.4,     # Brillo del cielo de fondo (1 = el del mapa aprobado, que queda apagado)
}
# Paletas: sombra, medio y luz (lineales). Pocas y emparentadas: es lo que da unidad a la imagen.
CLIFF = ((0.062, 0.050, 0.058), (0.180, 0.130, 0.098), (0.340, 0.255, 0.175))       # Cantera: ocre tostado
COAST = ((0.058, 0.060, 0.074), (0.155, 0.142, 0.128), (0.300, 0.265, 0.210))       # Costa: gris cálido
STONE = ((0.066, 0.065, 0.072), (0.150, 0.140, 0.124), (0.285, 0.260, 0.212))
PAVING = ((0.105, 0.088, 0.070), (0.195, 0.168, 0.132), (0.300, 0.262, 0.205))      # Losas del camino
PLASTER = ((0.170, 0.135, 0.100), (0.300, 0.245, 0.180), (0.410, 0.345, 0.255))
ROOF = ((0.070, 0.032, 0.024), (0.165, 0.072, 0.048), (0.250, 0.122, 0.082))        # Teja apagada, sin manchas naranjas
WOOD = ((0.045, 0.030, 0.024), (0.120, 0.078, 0.050), (0.215, 0.150, 0.098))
GRASS = ((0.050, 0.092, 0.034), (0.098, 0.160, 0.047), (0.180, 0.225, 0.072))
EARTH = ((0.105, 0.070, 0.048), (0.185, 0.128, 0.082), (0.275, 0.205, 0.132))
ROCKS = {  # Trozo del nombre de la malla: paleta
    "vefkehbva": COAST, "veqnci0db": COAST, "uchoab3fa": CLIFF, "uchwaffda": CLIFF,
    "wfcpbds": STONE, "tbiwO": STONE, "pkjsG": STONE, "vixtbbtdw": STONE,
}
# Casas: sus materiales llevan las texturas fijas, así que se pintan con el de la roca y esas mismas texturas.
HOUSES = {  # Material: (textura sin sufijo, paleta)
    "M_Wall_Plaster": ("T_Plaster", PLASTER), "M_Wall_Stone": ("T_StoneWall", STONE), "MI_Stone_Trim": ("T_Stone", STONE),
    "M_Wood": ("T_Wood", WOOD), "M_Wood_Trim": ("T_Wood_Trim", WOOD), "MI_Wood_Trim": ("T_Wood_Trim", WOOD),
    "M_Wall_Frame": ("T_Wood_Frame", WOOD), "MI_Roof": ("T_Roof", ROOF),
}
HOUSE_TEXTURES = "/Game/Medieval/Textures/Building_Textures"
# Claros de tierra (x, y, radio en m) y caminos de losas (x0, y0, x1, y1, medio ancho), los de create_test_zone.py.
EARTH_SPOTS = [(0, 0, 49), (40, 88, 8.6), (45, 0, 12.6), (-102, -8, 7.6)]
EARTH_PATHS = [(8, 12, 35, 78, 1.5), (0, -12, 0, -30, 1.5), (12, 0, 33, 0, 1.5)]
VILLAGE_CLEAR = (10, 21)   # Desde el centro del pueblo (m): dónde empiezan y dónde ya salen del todo las islas de césped
CAMP, CAMP_RADIUS, CAMP_GRASS = (40, 88), 42.0, 9000   # Alrededor del campamento, más hierba
FIELD_HALF, FIELD_GRASS = 146.0, 100000                # Intentos en toda la zona: las calvas y la tierra descartan muchos
# Sin matas (x, y, radio en m): edificios del pueblo, montañas y grieta.
NO_GRASS = [(-18, 18, 7), (18, 18, 7), (-18, -18, 7), (18, -18, 8), (-10, 7, 6), (10, 7, 5), (0, -10, 5), (5, -5, 4),
            (-85, -68, 31), (82, -80, 46), (112, 10, 6)]

mel = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
FLOAT1, FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
MP = unreal.MaterialProperty


# ---- El mapa ----
# Lo generado la vez anterior se quita del disco antes de cargar nada: en modo comando, delete_asset no borra el mapa.
disk = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Local", "Estilo")
stale = [os.path.join(disk, f) for f in os.listdir(disk) if f.endswith((".uasset", ".umap"))] if os.path.isdir(disk) else []
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.wait_for_completion()
for old in stale:
    os.remove(old)
registry.scan_modified_asset_files(stale)  # Para que el registro olvide lo borrado
if not levels.load_level(SOURCE_MAP):
    raise RuntimeError(f"No se pudo abrir {SOURCE_MAP}")
if ON_COPY and not levels.new_level_from_template(MAP_PATH, SOURCE_MAP):
    raise RuntimeError("No se pudo crear la copia del mapa")
world_path = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name()
if not world_path.startswith(MAP_PATH):
    raise RuntimeError(f"El mapa abierto es {world_path}, no {MAP_PATH}: no sigo")
for actor in actors.get_all_level_actors():  # Lo que puso la vez anterior
    if actor.get_actor_label().startswith(PREFIX):
        actors.destroy_actor(actor)


# ---- Materiales ----
# Ruido y pinceladas propios. «mancha» da un tono por pincelada, con los bordes fundidos.
PINCEL = """
struct Pincel
{
    float2 h2(float2 p) { float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.xx + q.yz) * q.zy); }
    float n(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h2(i).x, h2(i + float2(1,0)).x, f.x), lerp(h2(i + float2(0,1)).x, h2(i + float2(1,1)).x, f.x), f.y);
    }
    float mancha(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        float total = 0.0, peso = 0.0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
        {
            float2 g = float2(x, y), r = h2(i + g), d = g + r - f;
            float w = exp(-9.0 * dot(d, d));
            total += w * h2(i + g + 57.0).y;
            peso += w;
        }
        return total / max(peso, 1e-4);
    }
    float2 losa(float2 p)  // x: distancia a la junta (0 = en la junta); y: número al azar de la losa
    {
        float2 i = floor(p), f = frac(p);
        float a = 8.0, b = 8.0, quien = 0.0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
        {
            float2 g = float2(x, y);
            float d = length(g + 0.15 + 0.7 * h2(i + g) - f);
            if (d < a) { b = a; a = d; quien = h2(i + g + 91.0).x; } else if (d < b) b = d;
        }
        return float2(b - a, quien);
    }
    float3 tonos(float t, float3 a, float3 b, float3 c)
    {
        t = saturate(t);
        return t < 0.5 ? lerp(a, b, smoothstep(0.0, 0.5, t)) : lerp(b, c, smoothstep(0.5, 1.0, t));
    }
} k;
"""


def f3(color):
    return "float3(%.4f, %.4f, %.4f)" % tuple(color)


def ground_code(slabs):
    """Color del suelo en un punto del mundo (P, cm). Lo usan el suelo y las matas: por eso se funden.

    slabs: pinta también las losas del camino (las matas no las necesitan). earth_at() repite la tierra en Python.
    """
    lines = [PINCEL, "float2 p = P.xy / 100.0;",
             "float rasgo = (k.n(p * 0.9) - 0.5) * 2.2 + (k.n(p * 3.1) - 0.5) * 0.7;",
             "float tierra = 0.0;"]
    for x, y, radius in EARTH_SPOTS:
        lines.append(f"tierra = max(tierra, smoothstep(0.5, -0.5, length(p - float2({x:.2f}, {y:.2f})) - {radius:.2f} + rasgo));")
        if (x, y) == (0, 0):  # El pueblo no es una explanada vacía: islas de césped entre las casas y hacia fuera
            lines.append("tierra *= 1.0 - smoothstep(0.52, 0.64, k.n(p * 0.14 + 70.0)) * smoothstep(%.1f, %.1f, length(p));" % VILLAGE_CLEAR)
    lines.append("float senda = 0.0;")
    for x0, y0, x1, y1, half in EARTH_PATHS:
        lines.append("{ float2 a = float2(%.2f, %.2f), b = float2(%.2f, %.2f) - a; "
                     "float d = length(p - a - b * saturate(dot(p - a, b) / dot(b, b))); "
                     "tierra = max(tierra, smoothstep(0.4, -0.4, d - %.2f + rasgo * 0.6)); "
                     "senda = max(senda, smoothstep(0.15, -0.15, d - %.2f + rasgo * 0.35)); }" % (x0, y0, x1, y1, half, half - 0.35))
    lines += [
        "float2 giro = float2(dot(p, float2(0.82, 0.57)), dot(p, float2(-0.57, 0.82)));",
        "float trazo = k.mancha(giro * float2(0.55, 1.5)) * 0.6 + k.mancha(giro * float2(1.7, 4.2) + 9.0) * 0.4;",
        "float grande = k.n(p * 0.085) * 0.65 + k.n(p * 0.27 + 31.0) * 0.35;",
        "float t = saturate((grande - 0.5) * 1.3 + 0.48 + (trazo - 0.5) * %.3f);" % (ESTILO["pincelada"] * 2.2),
        f"float3 hierba = k.tonos(t, {f3(GRASS[0])}, {f3(GRASS[1])}, {f3(GRASS[2])});",
        f"float3 suelo = k.tonos(t, {f3(EARTH[0])}, {f3(EARTH[1])}, {f3(EARTH[2])});",
        "float3 color = lerp(hierba, suelo, tierra);",
    ]
    if slabs:
        lines += [
            "float2 losa = k.losa(p * 1.25);",
            "float piedra = senda * smoothstep(0.05, 0.16, losa.x) * step(0.14, losa.y);",
            f"float3 tono = k.tonos(0.30 + losa.y * 0.35 + (trazo - 0.5) * 0.5, {f3(PAVING[0])}, {f3(PAVING[1])}, {f3(PAVING[2])});",
            "color = lerp(color * (1.0 - 0.18 * senda), tono, piedra);",
        ]
    return "\n".join(lines)


class Builder:
    """Crea un material y ayuda a unir sus nodos; avisa si una unión falla."""

    def __init__(self, name, **properties):
        path = f"{FOLDER}/{name}"
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        self.mat = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        if not self.mat:
            raise RuntimeError(f"No se pudo crear {path}")
        for key, value in properties.items():
            self.mat.set_editor_property(key, value)
        self.y = 0

    def node(self, cls, **values):
        self.y += 160
        made = mel.create_material_expression(self.mat, cls, -900, self.y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made

    def link(self, source, target, pin="", output=""):
        if not mel.connect_material_expressions(source, output, target, pin):
            raise RuntimeError(f"{self.mat.get_name()}: no se pudo conectar la entrada «{pin}»")

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, value):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 1.0))

    def position(self):
        near = self.node(unreal.MaterialExpressionTruncateLWC)
        self.link(self.node(unreal.MaterialExpressionWorldPosition), near)
        return near

    def custom(self, kind, code, **inputs):
        made = self.node(unreal.MaterialExpressionCustom, output_type=kind, code=code)
        pins = []
        for label in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        for label, source in inputs.items():
            source, output = source if isinstance(source, tuple) else (source, "")
            self.link(source, made, label, output)
        return made

    def out(self, source, prop):
        if isinstance(source, float):
            source = self.node(unreal.MaterialExpressionConstant, r=source)
        if not mel.connect_material_property(source, "", prop):
            raise RuntimeError(f"{self.mat.get_name()}: no se pudo conectar la salida {prop}")

    def done(self):
        mel.recompile_material(self.mat)
        assets.save_loaded_asset(self.mat)
        unreal.log(f"[Estilo] Material {self.mat.get_name()}")
        return self.mat


def ground_material():
    b = Builder("M_Suelo_Pictorico")
    b.out(b.custom(FLOAT3, ground_code(True) + "\nreturn color;", P=b.position()), MP.MP_BASE_COLOR)
    b.out(0.95, MP.MP_ROUGHNESS)
    b.out(0.15, MP.MP_SPECULAR)
    return b.done()


def grass_material():
    """Matas: en la base, el color exacto del suelo; en la punta, más claro y cálido. Se mecen un poco."""
    b = Builder("M_Hierba_Pictorica", two_sided=True, used_with_instanced_static_meshes=True, tangent_space_normal=False,
                shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    where, uv = b.position(), b.node(unreal.MaterialExpressionTextureCoordinate)
    color = b.custom(FLOAT3, ground_code(False) + """
color = lerp(hierba, suelo, tierra * 0.25);  // Una mata sobre la tierra sigue siendo verde
float alto = saturate(1.0 - UV.y);
float tono = 0.92 + 0.22 * k.h2(floor(p * 2.0)).x;
return lerp(color * 0.94, color * float3(1.62, 1.48, 1.22) * tono, alto * alto);""", P=where, UV=uv)
    b.out(color, MP.MP_BASE_COLOR)
    b.out(b.custom(FLOAT3, "return C * 0.45;", C=color), MP.MP_SUBSURFACE_COLOR)
    # Normal hacia arriba: la mata recibe la misma luz que el suelo y no salen briznas negras.
    b.out(b.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1)), MP.MP_NORMAL)
    b.out(0.95, MP.MP_ROUGHNESS)
    b.out(0.1, MP.MP_SPECULAR)
    sway = b.custom(FLOAT3, """
float alto = saturate(1.0 - UV.y);
float2 p = P.xy / 100.0;
float ola = sin(T * 1.3 + p.x * 0.35 + p.y * 0.22) + 0.5 * sin(T * 2.9 + p.x * 1.7);
return float3(0.8, 0.5, 0.0) * ola * 3.0 * alto * alto;""", P=where, UV=uv, T=b.node(unreal.MaterialExpressionTime))
    b.out(sway, MP.MP_WORLD_POSITION_OFFSET)
    return b.done()


def rock_material(base_texture, normal_texture):
    """Roca: textura ablandada, llevada a tres tonos, con pinceladas anchas y la cara de arriba más clara."""
    b = Builder("M_Roca_Pictorica", used_with_instanced_static_meshes=True, used_with_nanite=True, tangent_space_normal=True)
    bias = unreal.TextureMipValueMode.TMVM_MIP_BIAS
    level = unreal.TextureMipValueMode.TMVM_MIP_LEVEL
    sample = unreal.MaterialExpressionTextureSampleParameter2D
    soft = b.node(sample, parameter_name="Color", texture=base_texture, mip_value_mode=bias)
    average = b.node(sample, parameter_name="Color", texture=base_texture, mip_value_mode=level)
    bump = b.node(sample, parameter_name="Relieve", texture=normal_texture, mip_value_mode=bias,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    softness = b.scalar("Suavizado", ESTILO["suavizado"])
    b.link(softness, soft, "Bias")
    b.link(softness, bump, "Bias")
    b.link(b.node(unreal.MaterialExpressionConstant, r=11.0), average, "Level")
    tones = {f"C{i}": (b.vector(name, STONE[i]), "") for i, name in enumerate(("Sombra", "Medio", "Luz"))}
    color = b.custom(FLOAT3, PINCEL + """
float3 peso = float3(0.3, 0.59, 0.11);
float propio = dot(Suave.rgb, peso) / max(dot(Media.rgb, peso), 0.01);
float3 a = abs(N), q = P / 100.0;
// Pinceladas sobre el plano que más mira a la superficie; en las paredes van algo inclinadas.
float2 s = a.z > max(a.x, a.y) ? q.xy : (a.x > a.y ? q.yz : q.xz);
s = float2(dot(s, float2(0.94, 0.34)), dot(s, float2(-0.34, 0.94)));
float trazo = k.mancha(s * float2(0.30, 0.95)) * 0.6 + k.mancha(s * float2(1.1, 3.2) + 13.0) * 0.4;
float t = 0.46 + (propio - 1.0) * 0.55 + (trazo - 0.5) * Pincelada * 2.4 + N.z * 0.10;
// Vetas horizontales anchas y cambio lento de tono: dos paredes con la misma roca no salen iguales.
float lento = k.n(q.xy * 0.030 + q.z * 0.020);
t += ((k.n(float2(q.z * 0.42 + lento * 3.0, lento * 5.0)) - 0.5) * 0.30 + (lento - 0.5) * 0.24) * Variedad;
float3 pintado = k.tonos(t, C0.rgb, C1.rgb, C2.rgb);
pintado *= lerp(1.0, lerp(float3(0.88, 0.97, 1.10), float3(1.12, 1.01, 0.86), k.n(q.xy * 0.022 + 40.0)), Variedad);
return lerp(Suave.rgb, pintado, Paleta);""", P=b.position(), N=b.node(unreal.MaterialExpressionVertexNormalWS),
                     Suave=(soft, "RGB"), Media=(average, "RGB"), Pincelada=b.scalar("Pincelada", ESTILO["pincelada_roca"]),
                     Paleta=b.scalar("Paleta", ESTILO["paleta"]), Variedad=b.scalar("Variedad", ESTILO["variedad"]), **tones)
    b.out(color, MP.MP_BASE_COLOR)
    b.out(b.custom(FLOAT3, "return normalize(float3(B.xy * F, max(B.z, 0.2)));", B=(bump, "RGB"),
                   F=b.scalar("FuerzaRelieve", ESTILO["relieve"])), MP.MP_NORMAL)
    b.out(0.92, MP.MP_ROUGHNESS)
    b.out(0.2, MP.MP_SPECULAR)
    return b.done()


def brush_material():
    """Filtro de Kuwahara de cuatro sectores: cada píxel toma el color del lado más liso. Junta el detalle fino en
    manchas sin emborronar los bordes. Va antes del reescalado temporal, que le quita el parpadeo."""
    b = Builder("M_Pincel", material_domain=unreal.MaterialDomain.MD_POST_PROCESS,
                blendable_location=unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)
    scene = b.node(unreal.MaterialExpressionSceneTexture, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    depth = b.node(unreal.MaterialExpressionSceneTexture, scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH)
    code = """
float2 uv = GetDefaultSceneTextureUV(Parameters, 14);
float2 px = GetSceneTextureViewSize(14).zw;
float lejos = saturate((Fondo.r - 1500.0) / 4500.0);
float radio = lerp(Cerca, Lejos, sqrt(lejos));
if (radio < 0.05 || Fondo.r > 2000000.0) return Escena.rgb;
float3 mejor = Escena.rgb, suma = 0.0;
float total = 0.0;
for (int s = 0; s < 4; s++)
{
    float2 lado = float2((s & 1) ? 1.0 : -1.0, (s & 2) ? 1.0 : -1.0);
    float3 m = 0.0, c2 = 0.0;
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++)
    {
        float2 q = ClampSceneTextureUV(uv + lado * float2(x, y) / 3.0 * radio * px, 14);
        float3 c = SceneTextureLookup(Parameters, q, 14, false).rgb;
        c = c / (1.0 + c);
        m += c;
        c2 += c * c;
    }
    m /= 16.0;
    float v = dot(max(c2 / 16.0 - m * m, 0.0), 1.0);
    float w = 1.0 / (1e-5 + v * v * 4000.0 + v * 0.05);
    suma += m * w;
    total += w;
}
mejor = min(suma / total, 0.999);
return mejor / (1.0 - mejor);
"""
    b.out(b.custom(FLOAT3, code, Escena=(scene, "Color"), Fondo=(depth, "Color"),
                   Cerca=b.scalar("TrazoCerca", ESTILO["trazo_cerca"]), Lejos=b.scalar("TrazoLejos", ESTILO["trazo_lejos"])),
          MP.MP_EMISSIVE_COLOR)
    return b.done()


def cloud_material():
    """Nube de borde difuso: cada bola se desvanece hacia su contorno, así que varias juntas forman una sola masa."""
    b = Builder("M_Nube_Pictorica", used_with_instanced_static_meshes=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
                shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    normal, view = b.node(unreal.MaterialExpressionVertexNormalWS), b.node(unreal.MaterialExpressionCameraVectorWS)
    b.out(b.custom(FLOAT3, "return lerp(float3(0.50, 0.56, 0.68), float3(1.00, 0.95, 0.87), smoothstep(-0.5, 0.8, N.z));", N=normal),
          MP.MP_EMISSIVE_COLOR)
    b.out(b.custom(FLOAT1, PINCEL + """
float borde = saturate(dot(normalize(N), normalize(V)));
float2 p = float2(P.x + P.y, P.z * 1.6) / 1400.0;
float roto = k.n(p) * 0.35 + k.n(p * 3.1 + 7.0) * 0.18;
return saturate(borde * borde * borde * 1.25 - 0.08 - roto) * 0.85;""", N=normal, V=view, P=b.position()), MP.MP_OPACITY)
    return b.done()


def instance_of(parent, name):
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    made = tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(made, parent)
    return made


def texture_of(material, name):
    texture = mel.get_material_instance_texture_parameter_value(material, name)
    if not texture:
        raise RuntimeError(f"{material.get_name()} no tiene la textura «{name}»")
    return texture


rock_parent = None
rock_done, tree_done = {}, {}


def rock_instance(material, palette, textures=None, **scalars):
    """textures: (color, relieve) si el material original no las expone como parámetros."""
    global rock_parent
    key = material.get_path_name()
    if key not in rock_done:
        color, bump = textures or (texture_of(material, "BaseColorTexture"), texture_of(material, "NormalTexture"))
        rock_parent = rock_parent or rock_material(color, bump)
        made = instance_of(rock_parent, "MI_Pictorica_" + material.get_name())
        mel.set_material_instance_texture_parameter_value(made, "Color", color)
        mel.set_material_instance_texture_parameter_value(made, "Relieve", bump)
        for name, tone in zip(("Sombra", "Medio", "Luz"), palette):
            mel.set_material_instance_vector_parameter_value(made, name, unreal.LinearColor(*tone, 1.0))
        for name, value in scalars.items():
            mel.set_material_instance_scalar_parameter_value(made, name, value)
        assets.save_loaded_asset(made)
        rock_done[key] = made
    return rock_done[key]


def house_material(material):
    """Versión pintada de un material de las casas, o None si no se toca (ventanas, metal, suelos)."""
    name = material.get_name() if material else ""
    if name not in HOUSES:
        return None
    prefix, palette = HOUSES[name]
    textures = [unreal.load_asset(f"{HOUSE_TEXTURES}/{prefix}{suffix}") for suffix in ("_BS", "_N")]
    if not all(textures) or any(t.get_editor_property("virtual_texture_streaming") for t in textures):
        unreal.log_warning(f"[Estilo] {name}: sus texturas faltan o son virtuales; se queda como está")
        return None
    return rock_instance(material, palette, textures, Suavizado=1.5, Variedad=0.0, Pincelada=0.12)


# Verdes emparentados con los del césped; en estos materiales 0,5 es «sin tinte».
LEAF_TINT = {"Spruce": (0.40, 0.52, 0.42), "Oak": (0.50, 0.56, 0.36), "Ash": (0.55, 0.58, 0.34)}


def tree_instance(material):
    key = material.get_path_name()
    if key not in tree_done:
        made = instance_of(material, "MI_Pictorica_" + material.get_name())
        mel.set_material_instance_scalar_parameter_value(made, "Normal Strength", 0.4)
        mel.set_material_instance_scalar_parameter_value(made, "Roughness Min", 0.8)
        if "Foliage" in key:
            tint = unreal.LinearColor(*next(v for k, v in LEAF_TINT.items() if k in key), 1.0)
            for name in ("BaseColor Tint", "BaseColor Tint Leaves"):
                if name in [str(n) for n in mel.get_vector_parameter_names(made)]:
                    mel.set_material_instance_vector_parameter_value(made, name, tint)
        assets.save_loaded_asset(made)
        tree_done[key] = made
    return tree_done[key]


# ---- Matas de hierba propias ----
def tuft_mesh(name, seed, material):
    """Mata de briznas anchas en punta (formas simples, sin textura). UV.y = 1 en la base y 0 en la punta."""
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    rng = random.Random(seed)
    vertices, normals, uvs, triangles = [], [], [], []
    for _ in range(24):
        angle, reach = rng.uniform(0, 2 * math.pi), 32 * rng.uniform(0, 1) ** 0.5
        x, y = reach * math.cos(angle), reach * math.sin(angle)
        lean = angle + rng.uniform(-0.8, 0.8)
        height, bend, width = rng.uniform(16, 34), rng.uniform(4, 14), rng.uniform(1.6, 2.6)
        side = lean + math.pi / 2 + rng.uniform(-0.5, 0.5)
        first = len(vertices)
        for t in (0.0, 0.4, 0.75, 1.0):
            cx, cy = x + math.cos(lean) * bend * t * t, y + math.sin(lean) * bend * t * t
            half = width * (1 - t ** 1.6)
            for sign in ((-1, 1) if t < 1.0 else (0,)):
                vertices.append(unreal.Vector(cx + sign * half * math.cos(side), cy + sign * half * math.sin(side), height * t - 1))
                normals.append(unreal.Vector(0, 0, 1))
                uvs.append(unreal.Vector2D(0.5 + 0.5 * sign, 1 - t))
        for a, b, c in ((0, 1, 2), (1, 3, 2), (2, 3, 4), (3, 5, 4), (4, 5, 6)):
            triangles.append(unreal.IntVector(first + a, first + b, first + c))
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    for key, value in (("vertices", vertices), ("normals", normals), ("uv0", uvs), ("triangles", triangles)):
        buffers.set_editor_property(key, value)
    dyn = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dyn, buffers, 0)
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property("enable_collision", False)
    options.set_editor_property("enable_recompute_normals", False)
    static, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn, path, options)
    if not static:
        raise RuntimeError(f"No se pudo crear {path}")
    static.set_material(0, material)
    assets.save_loaded_asset(static)
    return static


def simple_mesh(mesh):
    """Copia de un acantilado con menos triángulos: conserva la silueta y pierde el relieve fino, que delataba la foto."""
    if ESTILO["triangulos_acantilado"] >= 1.0 and not mesh.get_name().startswith("SM_Simple_"):
        return mesh
    if mesh.get_name().startswith("SM_Simple_"):
        copy = mesh
    else:
        path = f"{SIMPLE_FOLDER}/SM_Simple_{mesh.get_name()}"
        copy = unreal.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(mesh.get_path_name().split(".")[0], path)
        if not copy:
            raise RuntimeError(f"No se pudo copiar {mesh.get_name()}")
    settings = copy.get_editor_property("nanite_settings")
    if abs(settings.get_editor_property("keep_percent_triangles") - ESTILO["triangulos_acantilado"]) > 1e-4:
        settings.set_editor_property("enabled", True)
        settings.set_editor_property("keep_percent_triangles", ESTILO["triangulos_acantilado"])
        copy.set_editor_property("nanite_settings", settings)
        assets.save_loaded_asset(copy)
    return copy


# El mismo ruido que el material (PINCEL), para saber desde aquí dónde pinta tierra.
def _hash(x, y):
    q = [v - math.floor(v) for v in (x * 0.1031, y * 0.1030, x * 0.0973)]
    d = q[0] * (q[1] + 33.33) + q[1] * (q[2] + 33.33) + q[2] * (q[0] + 33.33)
    q = [v + d for v in q]
    return ((q[0] + q[1]) * q[2]) % 1.0


def noise(x, y):
    i, j = math.floor(x), math.floor(y)
    u, v = x - i, y - j
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    return (_hash(i, j) * (1 - u) + _hash(i + 1, j) * u) * (1 - v) + (_hash(i, j + 1) * (1 - u) + _hash(i + 1, j + 1) * u) * v


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def earth_at(x, y):
    """Cuánta tierra pinta el suelo en (x, y), de 0 (césped) a 1. Igual que ground_code()."""
    rough = (noise(x * 0.9, y * 0.9) - 0.5) * 2.2 + (noise(x * 3.1, y * 3.1) - 0.5) * 0.7
    earth = 0.0
    for ex, ey, radius in EARTH_SPOTS:
        earth = max(earth, smoothstep(0.5, -0.5, math.dist((x, y), (ex, ey)) - radius + rough))
        if (ex, ey) == (0, 0):
            earth *= 1 - smoothstep(0.52, 0.64, noise(x * 0.14 + 70, y * 0.14 + 70)) * smoothstep(*VILLAGE_CLEAR, math.hypot(x, y))
    for x0, y0, x1, y1, half in EARTH_PATHS:
        dx, dy = x1 - x0, y1 - y0
        t = min(1.0, max(0.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        earth = max(earth, smoothstep(0.4, -0.4, math.dist((x, y), (x0 + dx * t, y0 + dy * t)) - half + rough * 0.6))
    return earth


def plant_grass():
    material = grass_material()
    tufts = [tuft_mesh(f"SM_Mata_{i + 1}", 40 + i, material) for i in range(3)]
    group = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeInstanceGroup"), unreal.Vector(0, 0, 0))
    group.set_actor_label(PREFIX + "Hierba")
    group.set_cull_distance(90 * M)
    group.set_cast_shadows(False)
    rng = random.Random(5)
    spots = [(rng.uniform(-FIELD_HALF, FIELD_HALF), rng.uniform(-FIELD_HALF, FIELD_HALF)) for _ in range(FIELD_GRASS)]
    for _ in range(CAMP_GRASS):
        angle, reach = rng.uniform(0, 2 * math.pi), CAMP_RADIUS * rng.uniform(0, 1) ** 0.5
        spots.append((CAMP[0] + reach * math.cos(angle), CAMP[1] + reach * math.sin(angle)))
    planted = 0
    for x, y in spots:
        # Manchas densas y calvas, en vez de un reparto parejo.
        if noise(x * 0.22 + 200, y * 0.22 + 200) < rng.uniform(0.2, 0.8):
            continue
        if any(math.dist((x, y), (cx, cy)) < r for cx, cy, r in NO_GRASS) or earth_at(x, y) > 0.3:
            continue
        size = rng.uniform(0.75, 1.5)
        group.add_mesh_instance(rng.choice(tufts), unreal.Transform(unreal.Vector(x * M, y * M, 0), unreal.Rotator(0, 0, rng.uniform(0, 360)),
                                                                   unreal.Vector(size, size, size * rng.uniform(0.8, 1.2))), False, True)
        planted += 1
    unreal.log(f"[Estilo] {planted} matas de hierba")


# ---- Aplicarlo al mapa ----
ground, puffs = ground_material(), cloud_material()
DIRT = unreal.load_asset("/Game/Local/Zona/M_Suelo_Tierra")
count = {"rocas": 0, "arboles": 0, "suelos": 0, "casas": 0}
GROUND_ACTORS = ("Suelo", "Zona_Suelo_Exterior")
FLAT_DISCS = ("Zona_Suelo_Pueblo", "Zona_Campamento_Saqueadores", "Zona_Arena", "Zona_Cantera_Suelo")
for actor in actors.get_all_level_actors():
    label = actor.get_actor_label()
    for component in actor.get_components_by_class(unreal.MeshComponent):
        if isinstance(component, unreal.StaticMeshComponent):
            mesh = component.get_editor_property("static_mesh")
            name = mesh.get_name() if mesh else ""
            palette = next((p for key, p in ROCKS.items() if key in name), None)
            if label in FLAT_DISCS:
                # La tierra ya la pinta el suelo general: sin la plataforma desaparece la línea de su canto. Queda
                # invisible y con el material de tierra, porque AForgeFeel saca de ahí el sonido de las pisadas.
                component.set_material(0, DIRT)
                component.set_visibility(False)
                actor.set_actor_enable_collision(False)  # La del componente no se guarda: se andaba 5 cm por encima
            elif label in GROUND_ACTORS:
                component.set_material(0, ground)
                count["suelos"] += 1
            elif palette:
                if palette in (CLIFF, COAST):
                    mesh = simple_mesh(mesh)
                    component.set_static_mesh(mesh)
                component.set_material(0, rock_instance(mesh.get_material(0), palette))
                count["rocas"] += 1
            elif name == "SM_Nube":
                component.set_material(0, puffs)
            elif "rbojr" in name or name == "SM_Grass_1" or "vbhsfesga" in name:
                # Hierba y losas de foto: las sustituyen las matas propias y el camino pintado. Las losas siguen en el
                # mapa, invisibles, para que se sigan oyendo pisadas de piedra.
                component.set_visibility(False)
                component.set_hidden_in_game(True)
            elif mesh:
                for slot in range(component.get_num_materials()):
                    painted = house_material(mesh.get_material(slot))
                    if painted:
                        component.set_material(slot, painted)
                        count["casas"] += 1
        elif isinstance(component, unreal.SkeletalMeshComponent):
            mesh = component.get_skeletal_mesh_asset()
            if mesh and mesh.get_name().startswith("Tree_"):
                for slot, source in enumerate(mesh.get_editor_property("materials")):
                    component.set_material(slot, tree_instance(source.material_interface))
                count["arboles"] += 1
unreal.log(f"[Estilo] Cambiados: {count}")
plant_grass()

# ---- Luz, bruma e imagen ----
for actor in actors.get_all_level_actors():
    if isinstance(actor, unreal.DirectionalLight):
        actor.set_actor_rotation(unreal.Rotator(roll=0, pitch=-38, yaw=78), False)
        for key, value in (("intensity", ESTILO["sol"]), ("light_color", unreal.Color(r=255, g=232, b=200, a=255)), ("light_source_angle", 1.5)):
            actor.light_component.set_editor_property(key, value)
    elif isinstance(actor, unreal.SkyLight):
        # Sin luz desde abajo: fuera no se nota y aclaraba los techos de la mazmorra, que está en este mismo mapa.
        for key, value in (("intensity", ESTILO["cielo"]), ("light_color", unreal.Color(r=255, g=247, b=236, a=255))):
            actor.light_component.set_editor_property(key, value)
    elif isinstance(actor, unreal.SkyAtmosphere):
        blue = ESTILO["azul_cielo"]
        actor.get_component_by_class(unreal.SkyAtmosphereComponent).set_editor_property("sky_luminance_factor", unreal.LinearColor(blue, blue, blue, 1))
    elif isinstance(actor, unreal.ExponentialHeightFog):
        fog = actor.get_component_by_class(unreal.ExponentialHeightFogComponent)
        for key, value in (("fog_density", 0.010), ("start_distance", 3500.0), ("fog_max_opacity", 0.8),
                           ("fog_inscattering_luminance", unreal.LinearColor(0.055, 0.085, 0.13, 1))):
            fog.set_editor_property(key, value)

# Nubes bajas sobre los acantilados, con la misma bola que las aprobadas: las de siempre quedan casi encima de la cabeza
# y el horizonte salía liso.
CLOUD = unreal.load_asset("/Game/Local/Zona/SM_Nube")
if CLOUD:
    clouds = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/ProjectForge.ForgeInstanceGroup"), unreal.Vector(0, 0, 0))
    clouds.set_actor_label(PREFIX + "Nubes")
    clouds.set_cast_shadows(False)
    rng = random.Random(31)
    ball = CLOUD.get_bounds().box_extent.x * 2 / M
    for i in range(14):
        angle = 2 * math.pi * i / 14 + rng.uniform(-0.15, 0.15)
        reach, length = rng.uniform(650, 950), rng.uniform(120, 210)
        height = reach * rng.uniform(0.28, 0.44)
        for part in range(18):
            along = rng.uniform(-0.5, 0.5)
            puff = length * (0.40 - 0.50 * abs(along)) * rng.uniform(0.6, 1.3)
            x = math.cos(angle) * reach - math.sin(angle) * along * length
            y = math.sin(angle) * reach + math.cos(angle) * along * length
            size = puff / ball
            clouds.add_mesh_instance(CLOUD, unreal.Transform(unreal.Vector(x * M, y * M, (height + puff * 0.18) * M), unreal.Rotator(0, 0, math.degrees(angle)),
                                                             unreal.Vector(size, size * 1.2, size * 0.55)), False, True)

# Solo en la superficie (de -100 m a 900 m de altura): la mazmorra está a -200 m y con este ajuste se veía lavada.
volume = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 400 * M))
volume.set_actor_label(PREFIX + "Imagen")
volume.set_editor_property("unbound", False)
volume.set_actor_scale3d(unreal.Vector(3000, 3000, 500))  # La caja de serie mide 2 m
settings = volume.get_editor_property("settings")
for key, value in (("color_saturation", unreal.Vector4(1, 1, 1, 0.96)), ("color_contrast", unreal.Vector4(1, 1, 1, 0.94)),
                   ("color_gain_shadows", unreal.Vector4(1.0, 1.0, 1.04, 1.06)), ("color_gain_highlights", unreal.Vector4(1.04, 1.0, 0.94, 1.0)),
                   ("film_toe", 0.42), ("ambient_occlusion_intensity", 0.35), ("vignette_intensity", 0.25), ("bloom_intensity", 0.5)):
    settings.set_editor_property("override_" + key, True)
    settings.set_editor_property(key, value)
if CLOUD:
    for component in clouds.get_components_by_class(unreal.StaticMeshComponent):
        component.set_material(0, puffs)
blendable = unreal.WeightedBlendable()
blendable.set_editor_property("weight", 1.0)
blendable.set_editor_property("object", brush_material())
blendables = unreal.WeightedBlendables()
blendables.set_editor_property("array", [blendable])
settings.set_editor_property("weighted_blendables", blendables)
volume.set_editor_property("settings", settings)

if not levels.save_current_level():
    raise RuntimeError(f"No se pudo guardar {MAP_PATH}")
unreal.log(f"[Estilo] Listo: {MAP_PATH}")
