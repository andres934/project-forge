"""Material de la ropa y del cuerpo de los enemigos (23 dic), sin texturas ni assets de terceros.

Crea en /Game/Local/Enemigos (no se sube al repositorio):
- M_Ropa: con «Detalle» a 1 (ropa) toma de cada vértice el color, el desgaste (alfa), la rugosidad (U) y el resplandor (V);
  con 0 (maniquí) usa solo «Color». «Aviso» y «FuerzaAviso» lo tiñen al avisar de un golpe, tambalearse o romperse.
Lo borra y lo vuelve a crear en cada ejecución. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_enemy_assets.py"
"""
import unreal

FOLDER = "/Game/Local/Enemigos"
NAME = "M_Ropa"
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


# El maniquí tiene esqueleto: sin este permiso Unreal lo pinta con su gris por defecto.
mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
if not mat.get_editor_property("used_with_skeletal_mesh"):
    raise RuntimeError("M_Ropa no admite mallas con esqueleto")


def scalar(name, y, value):
    return node(unreal.MaterialExpressionScalarParameter, -1400, y, parameter_name=name, default_value=value)


def vector(name, y, value):
    return node(unreal.MaterialExpressionVectorParameter, -1400, y, parameter_name=name, default_value=value)


def mix(x, y, a, b, alpha, a_out="", b_out="", alpha_out=""):
    made = node(unreal.MaterialExpressionLinearInterpolate, x, y)
    for value, pin, out in ((a, "A", a_out), (b, "B", b_out), (alpha, "Alpha", alpha_out)):
        if isinstance(value, float):
            made.set_editor_property("const_" + pin.lower(), value)
        else:
            link(value, made, pin, out)
    return made


def times(x, y, a, b, b_out=""):
    made = node(unreal.MaterialExpressionMultiply, x, y)
    link(a, made, "A")
    if isinstance(b, float):
        made.set_editor_property("const_b", b)
    else:
        link(b, made, "B", b_out)
    return made


tint = vector("Color", -500, unreal.LinearColor(1, 1, 1, 1))
signal = vector("Aviso", -250, unreal.LinearColor(1, 0.55, 0, 1))
detail = scalar("Detalle", 0, 1.0)
strength = scalar("FuerzaAviso", 120, 0.0)
vertex = node(unreal.MaterialExpressionVertexColor, -1400, 260)
uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 480)
rough = node(unreal.MaterialExpressionComponentMask, -1200, 440, r=True, g=False, b=False, a=False)
glow = node(unreal.MaterialExpressionComponentMask, -1200, 540, r=False, g=True, b=False, a=False)
link(uv, rough, "")
link(uv, glow, "")

# Color: el del vértice, más oscuro en los pliegues y más claro en los cantos; encima, el aviso.
white = node(unreal.MaterialExpressionConstant3Vector, -1400, 640, constant=unreal.LinearColor(1, 1, 1, 1))
wear = mix(-1000, 300, 0.55, 1.15, vertex, alpha_out="A")
dyed = node(unreal.MaterialExpressionMultiply, -800, 200)
link(vertex, dyed, "A")
link(wear, dyed, "B")
surface = times(-450, -200, mix(-620, 0, white, dyed, detail), tint)
result(mix(-250, -200, surface, signal, strength), unreal.MaterialProperty.MP_BASE_COLOR)

result(mix(-450, 400, 0.75, rough, detail), unreal.MaterialProperty.MP_ROUGHNESS)

# Resplandor: ojos y runas; el aviso también brilla un poco, para leerse a la sombra.
shine = times(-450, 650, times(-620, 650, vertex, glow), detail)
warning = times(-450, 820, times(-620, 820, signal, strength), 0.12)
total = node(unreal.MaterialExpressionAdd, -250, 700)
link(times(-350, 650, shine, 4.0), total, "A")
link(warning, total, "B")
result(total, unreal.MaterialProperty.MP_EMISSIVE_COLOR)

mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log(f"[Enemigos] Creado {mat.get_path_name()}")
