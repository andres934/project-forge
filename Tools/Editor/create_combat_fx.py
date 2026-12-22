"""Efectos y sonidos del combate: importa las texturas y los sonidos propios y crea los materiales.

Todo es nuestro y sale de Tools/Arte (make_fx_textures.py) y Tools/Audio (make_sounds.py). Crea en /Game/Local/Combate
(no se sube al repositorio, cada PC lo genera):
- T_EfectosCombate y T_Vineta.
- M_EfectoLuz (se suma, sin iluminar) y M_EfectoMateria (polvo y esquirlas, tapa): los dibuja AForgeFeel con instancias.
  Datos por instancia: 0–2 color, 3 opacidad, 4 casilla de la rejilla de 4 x 4, 5 cuánto está deshecha.
- M_Aura: capa sobre un cuerpo; parámetros «Color», «Fuerza» y «Borde» (0 = todo el cuerpo, 1 = solo la silueta).
- Sonidos/S_<id>_<n>.
Se puede repetir las veces que haga falta. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_combat_fx.py"
"""
import glob
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FOLDER = "/Game/Local/Combate"
SOUNDS = FOLDER + "/Sonidos"
mel = unreal.MaterialEditingLibrary
library = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


# ---------------------------------------------------------------- Importar
def import_files(files, folder):
    tasks = []
    for path in files:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", folder)
        task.set_editor_property("destination_name", os.path.splitext(os.path.basename(path))[0])
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    found = []
    for path in files:
        asset = library.load_asset(f"{folder}/{os.path.splitext(os.path.basename(path))[0]}")
        if not asset:
            raise RuntimeError(f"No se pudo importar {path}")
        found.append(asset)
    return found


def try_set(asset, name, value):
    """Propiedades que cambian de nombre entre versiones: si no está, se avisa y se sigue."""
    try:
        asset.set_editor_property(name, value)
    except Exception as error:  # noqa: BLE001
        unreal.log_warning(f"[Combate] {asset.get_name()}: sin «{name}» ({error})")


atlas, vignette = import_files([os.path.join(ROOT, "Tools", "Arte", n) for n in ("T_EfectosCombate.png", "T_Vineta.png")], FOLDER)
atlas.set_editor_property("srgb", False)
atlas.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
for texture in (atlas, vignette):
    try_set(texture, "address_x", unreal.TextureAddress.TA_CLAMP)
    try_set(texture, "address_y", unreal.TextureAddress.TA_CLAMP)
    try_set(texture, "never_stream", True)  # El primer golpe no puede salir borroso
vignette.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
try_set(vignette, "lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
for texture in (atlas, vignette):
    library.save_loaded_asset(texture)

waves = import_files(sorted(glob.glob(os.path.join(ROOT, "Tools", "Audio", "wav", "S_*.wav"))), SOUNDS)
for sound in waves:
    try_set(sound, "loading_behavior", unreal.SoundWaveLoadingBehavior.FORCE_INLINE)  # Suena en el fotograma del golpe
    library.save_loaded_asset(sound)


# ---------------------------------------------------------------- Materiales
def new_material(name, blend, **flags):
    path = f"{FOLDER}/{name}"
    if library.does_asset_exist(path):
        library.delete_asset(path)
    mat = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"No se pudo crear {path}")
    mat.set_editor_property("blend_mode", blend)
    for key, value in flags.items():
        mat.set_editor_property(key, value)
    return mat


def node(mat, cls, x, y, **values):
    made = mel.create_material_expression(mat, cls, x, y)
    for key, value in values.items():
        made.set_editor_property(key, value)
    return made


def link(source, target, *pins, output=""):
    """Conecta por el primer nombre de entrada que exista (algunos cambian entre versiones)."""
    for pin in pins:
        if mel.connect_material_expressions(source, output, target, pin):
            return
    raise RuntimeError(f"No se pudo conectar {source.get_name()} con {target.get_name()} ({pins})")


def output(source, prop):
    if not mel.connect_material_property(source, "", prop):
        raise RuntimeError(f"No se pudo conectar la salida {prop}")


def instance_data(mat, index, y, vector=False):
    """Dato por instancia, leído en los vértices y llevado al píxel."""
    cls = unreal.MaterialExpressionPerInstanceCustomData3Vector if vector else unreal.MaterialExpressionPerInstanceCustomData
    data = node(mat, cls, -1500, y, data_index=index)
    carry = node(mat, unreal.MaterialExpressionVertexInterpolator, -1250, y)
    link(data, carry, "VS", "Input", "")
    return carry


def custom(mat, x, y, kind, code, **inputs):
    made = node(mat, unreal.MaterialExpressionCustom, x, y, output_type=kind, code=code)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        source, pin = source if isinstance(source, tuple) else (source, "")
        link(source, made, name, output=pin)
    return made


def finish(mat):
    mel.recompile_material(mat)
    library.save_loaded_asset(mat)
    unreal.log(f"[Combate] Creado {mat.get_path_name()}")


FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
FLOAT2 = unreal.CustomMaterialOutputType.CMOT_FLOAT2


def particle_material(name, blend, **flags):
    mat = new_material(name, blend, two_sided=True, used_with_instanced_static_meshes=True, **flags)
    color = instance_data(mat, 0, -300, vector=True)
    opacity = instance_data(mat, 3, -100)
    cell = instance_data(mat, 4, 100)
    erosion = instance_data(mat, 5, 300)
    uv = custom(mat, -950, 100, FLOAT2, "float c = round(Cell); return (float2(fmod(c, 4.0), floor(c / 4.0)) + clamp(UV, 0.004, 0.996)) / 4.0;",
                UV=node(mat, unreal.MaterialExpressionTextureCoordinate, -1250, 500), Cell=cell)
    sample = node(mat, unreal.MaterialExpressionTextureSample, -700, 100, texture=atlas,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(uv, sample, "UVs", "Coordinates")
    # Misma cuenta que Tools/Editor/preview_fx.py: la forma se deshace desde lo más tenue.
    alpha = custom(mat, -400, 100, FLOAT1, "return saturate((T - E) * (1.0 + 3.0 * E)) * saturate(O);",
                   T=(sample, "R"), E=erosion, O=opacity)
    output(alpha, unreal.MaterialProperty.MP_OPACITY)
    return mat, color


light, tint = particle_material("M_EfectoLuz", unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
output(tint, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
finish(light)

matter, tint = particle_material("M_EfectoMateria", unreal.BlendMode.BLEND_TRANSLUCENT,
                                 translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
output(tint, unreal.MaterialProperty.MP_BASE_COLOR)
output(node(matter, unreal.MaterialExpressionConstant, -400, 350, r=1.0), unreal.MaterialProperty.MP_ROUGHNESS)
output(node(matter, unreal.MaterialExpressionConstant, -400, 450, r=0.0), unreal.MaterialProperty.MP_SPECULAR)
finish(matter)

aura = new_material("M_Aura", unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
                    used_with_skeletal_mesh=True, used_with_instanced_static_meshes=True)
shade = node(aura, unreal.MaterialExpressionVectorParameter, -700, -200, parameter_name="Color",
             default_value=unreal.LinearColor(0.1, 0.72, 1.0, 1.0))
output(shade, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
rim = node(aura, unreal.MaterialExpressionFresnel, -700, 100, exponent=2.6, base_reflect_fraction=0.02)
edge = node(aura, unreal.MaterialExpressionScalarParameter, -700, 250, parameter_name="Borde", default_value=1.0)
power = node(aura, unreal.MaterialExpressionScalarParameter, -700, 350, parameter_name="Fuerza", default_value=0.0)
cover = custom(aura, -400, 150, FLOAT1, "return saturate(lerp(1.0, Rim, Edge) * Power);", Rim=rim, Edge=edge, Power=power)
output(cover, unreal.MaterialProperty.MP_OPACITY)
finish(aura)

unreal.log(f"[Combate] Listo: 2 texturas, {len(waves)} sonidos y 3 materiales en {FOLDER}")
