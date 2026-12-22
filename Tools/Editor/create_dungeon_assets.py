"""Materiales propios de la mazmorra y la grieta de anomalía (hito 13), sin texturas ni assets de terceros.

Crea en /Game/Local/Mazmorra (no se sube al repositorio):
- M_MazmorraPiedra: parámetro «Color» oscurecido y aclarado con ruido, rugoso.
- M_MazmorraBrillo: parámetros «Color» y «Fuerza», brilla por sí mismo (grieta, sellos, cristales, trampas).
Los borra y los vuelve a crear en cada ejecución. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_dungeon_assets.py"
"""
import unreal

FOLDER = "/Game/Local/Mazmorra"
mel = unreal.MaterialEditingLibrary


def new_material(name):
    path = f"{FOLDER}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"No se pudo crear {path}")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    return mat


def node(mat, cls, x, y, **values):
    made = mel.create_material_expression(mat, cls, x, y)
    for key, value in values.items():
        made.set_editor_property(key, value)
    return made


def link(source, target, pin):
    if not mel.connect_material_expressions(source, "", target, pin):
        raise RuntimeError(f"No se pudo conectar la entrada {pin}")


def finish(mat):
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log(f"[Mazmorra] Creado {mat.get_path_name()}")


def color_param(mat, value):
    return node(mat, unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name="Color",
                default_value=unreal.LinearColor(*value, 1.0))


def noise(mat, size_cm, y, low, high):
    return node(mat, unreal.MaterialExpressionNoise, -900, y, scale=1.0 / size_cm, output_min=low, output_max=high, levels=4)


stone = new_material("M_MazmorraPiedra")
blotches = node(stone, unreal.MaterialExpressionMultiply, -500, -100)
link(color_param(stone, (0.24, 0.22, 0.27)), blotches, "A")
link(noise(stone, 260.0, 100, 0.55, 1.35), blotches, "B")
grain = node(stone, unreal.MaterialExpressionMultiply, -250, 0)
link(blotches, grain, "A")
link(noise(stone, 22.0, 350, 0.75, 1.2), grain, "B")
mel.connect_material_property(grain, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(stone, unreal.MaterialExpressionConstant, -250, 250, r=0.9)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
finish(stone)

glow = new_material("M_MazmorraBrillo")
tint = color_param(glow, (0.45, 0.12, 0.95))
mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
light = node(glow, unreal.MaterialExpressionMultiply, -400, 100)
link(tint, light, "A")
link(node(glow, unreal.MaterialExpressionScalarParameter, -900, 150, parameter_name="Fuerza", default_value=2.0), light, "B")
veins = node(glow, unreal.MaterialExpressionMultiply, -200, 150)
link(light, veins, "A")
link(noise(glow, 60.0, 400, 0.3, 1.4), veins, "B")
mel.connect_material_property(veins, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
finish(glow)
