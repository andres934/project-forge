"""Material de metal del equipo que se lleva puesto (22 dic), sin texturas ni assets de terceros.

Crea en /Game/Local/Equipo (no se sube al repositorio):
- M_Metal: parámetros «Color» y «Rugosidad». El color de vértice dice cuánto brilla cada zona: 0 hueco oscuro, 1 canto
  gastado; un ruido fino rompe el brillo para que parezca forjado.
Lo borra y lo vuelve a crear en cada ejecución. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_gear_assets.py"
"""
import unreal

FOLDER = "/Game/Local/Equipo"
NAME = "M_Metal"
mel = unreal.MaterialEditingLibrary

path = f"{FOLDER}/{NAME}"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
if not mat:
    raise RuntimeError(f"No se pudo crear {path}")


def node(cls, x, y, **values):
    made = mel.create_material_expression(mat, cls, x, y)
    for key, value in values.items():
        made.set_editor_property(key, value)
    return made


def link(source, target, pin, output=""):
    if not mel.connect_material_expressions(source, output, target, pin):
        raise RuntimeError(f"No se pudo conectar la entrada {pin}")


def result(source, prop):
    if not mel.connect_material_property(source, "", prop):
        raise RuntimeError(f"No se pudo conectar la salida {prop}")


color = node(unreal.MaterialExpressionVectorParameter, -1000, -250, parameter_name="Color",
             default_value=unreal.LinearColor(0.6, 0.28, 0.1, 1.0))
rough = node(unreal.MaterialExpressionScalarParameter, -1000, 250, parameter_name="Rugosidad", default_value=0.38)
wear = node(unreal.MaterialExpressionVertexColor, -1000, 0)

# Color: los huecos se oscurecen y los cantos se aclaran.
tone = node(unreal.MaterialExpressionLinearInterpolate, -700, -50, const_a=0.22, const_b=1.25)
link(wear, tone, "Alpha", "R")
base = node(unreal.MaterialExpressionMultiply, -400, -150)
link(color, base, "A")
link(tone, base, "B")
result(base, unreal.MaterialProperty.MP_BASE_COLOR)

# Rugosidad: algo menor en los cantos y con ruido pequeño en espacio local (no se arrastra al moverse).
local = node(unreal.MaterialExpressionLocalPosition, -1250, 450)
grain = node(unreal.MaterialExpressionNoise, -1000, 450, scale=6.0, output_min=0.92, output_max=1.1, levels=3)
link(local, grain, "")  # La primera entrada; su nombre cambia según la versión del motor
polish = node(unreal.MaterialExpressionLinearInterpolate, -700, 200, const_a=1.35, const_b=0.75)
link(wear, polish, "Alpha", "R")
spread = node(unreal.MaterialExpressionMultiply, -550, 350)
link(polish, spread, "A")
link(grain, spread, "B")
final = node(unreal.MaterialExpressionMultiply, -300, 250)
link(rough, final, "A")
link(spread, final, "B")
result(final, unreal.MaterialProperty.MP_ROUGHNESS)

# No del todo metálico: con 0,95 las caras a la sombra quedaban negras (sin reflejos de Lumen).
result(node(unreal.MaterialExpressionConstant, -300, 100, r=0.7), unreal.MaterialProperty.MP_METALLIC)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log(f"[Equipo] Creado {mat.get_path_name()}")
