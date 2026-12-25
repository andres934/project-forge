"""Materiales de la ropa y del cuerpo de los enemigos (23 dic), sin texturas ni assets de terceros.

Crea en /Game/Local/Enemigos (no se sube al repositorio):
- M_Ropa: con «Detalle» a 1 (ropa) toma de cada vértice el color, el desgaste (alfa), la rugosidad (U) y el resplandor (V);
  con 0 (maniquí) usa solo «Color». «Aviso» y «FuerzaAviso» lo tiñen al avisar de un golpe, tambalearse o romperse.
- M_Ceniza: el mismo, pero se deshace. Lo pone FForgeAsh al morir un enemigo. «Ceniza» 0 = entero, 1 = nada; el frente sale
  de «Desde» y avanza por «Rumbo» (dirección partida por el largo del cuerpo); «Grano» = cm de los trozos; «Fuerza» =
  brillo de las piezas que ya brillaban (los cristales del jefe).
Los dos llevan luz de contorno (graphics_params.py), que se apaga con el aviso. Los rehace en cada ejecución. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_enemy_assets.py"
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import graphics_params as gp  # noqa: E402

FOLDER = "/Game/Local/Enemigos"
MEZCLA = 0.4  # Cuánto manda el ruido frente al avance recto: el mismo valor que AshNoiseShare en ForgeAsh.cpp
mel = unreal.MaterialEditingLibrary
FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# Ruido propio, sin texturas: manchas grandes y láminas pequeñas. Devuelve cuánto le falta al frente para llegar (< 0: ya no está).
FRENTE = f"""
struct Ruido
{{
    float h(float3 p) {{ p = frac(p * 0.1031); p += dot(p, p.yzx + 33.33); return frac((p.x + p.y) * p.z); }}
    float n(float3 p)
    {{
        float3 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
                    lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z);
    }}
}} r;
float3 q = P / max(Grain, 1.0) + 100.0;
float ruido = r.n(q) * 0.6 + r.n(q * 3.7) * 0.4;
float lugar = lerp(saturate(dot(P, Dir)), ruido, {MEZCLA});
return lugar - lerp(-0.02, 1.02, T);
"""


def build(name, dissolves):
    path = f"{FOLDER}/{name}"
    # Por dentro, sin borrarlo: así lo que ya lo usa no se queda sin material.
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mat = unreal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"No se pudo crear {path}")
    # El maniquí tiene esqueleto: sin este permiso Unreal lo pinta con su gris por defecto.
    mat.set_editor_property("used_with_skeletal_mesh", True)
    if dissolves:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)  # Por los huecos se ve el interior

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

    def scalar(label, y, value):
        return node(unreal.MaterialExpressionScalarParameter, -1400, y, parameter_name=label, default_value=value)

    def vector(label, y, value):
        return node(unreal.MaterialExpressionVectorParameter, -1400, y, parameter_name=label, default_value=value)

    def binary(cls, x, y, a, b):
        made = node(cls, x, y)
        for value, pin in ((a, "A"), (b, "B")):
            if isinstance(value, float):
                made.set_editor_property("const_" + pin.lower(), value)
            else:
                link(value, made, pin)
        return made

    def times(x, y, a, b):
        return binary(unreal.MaterialExpressionMultiply, x, y, a, b)

    def plus(x, y, a, b):
        return binary(unreal.MaterialExpressionAdd, x, y, a, b)

    def mix(x, y, a, b, alpha, output=""):
        made = binary(unreal.MaterialExpressionLinearInterpolate, x, y, a, b)
        link(alpha, made, "Alpha", output)
        return made

    def custom(x, y, kind, code, **inputs):
        made = node(unreal.MaterialExpressionCustom, x, y, output_type=kind, code=code)
        pins = []
        for label in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", label)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        for label, source in inputs.items():
            link(source, made, label)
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
    wear = mix(-1000, 300, 0.55, 1.15, vertex, "A")
    surface = times(-450, -200, mix(-620, 0, white, times(-800, 200, vertex, wear), detail), tint)
    color = mix(-250, -200, surface, signal, strength)
    # Apagada, toda la ropa brilla igual; encendida, cuero, tela y metal se distinguen.
    varied = times(-600, 500, detail, gp.node(lambda cls, **values: node(cls, -1400, 1700, **values), "Rugosidad"))
    shell = mix(-450, 400, 0.75, rough, varied)

    # Resplandor: ojos y runas; el aviso también brilla un poco, para leerse a la sombra.
    shine = times(-350, 650, times(-450, 650, times(-620, 650, vertex, glow), detail), 4.0)
    light = plus(-250, 700, shine, times(-450, 820, times(-620, 820, signal, strength), 0.12))

    # Contorno: el aviso manda, así que con él desaparece.
    rim = gp.rim_inputs(lambda cls, **values: node(cls, -1400, 1800, **values))
    light = plus(-200, 740, light, times(-300, 900, custom(-600, 1800, FLOAT3, gp.RIM, Base=surface, **rim),
                                         custom(-450, 1900, FLOAT1, "return 1.0 - saturate(S);", S=strength)))

    if dissolves:
        light = plus(-150, 760, light, times(-450, 950, tint, scalar("Fuerza", 1000, 0.0)))
        # Posición respecto al arranque del frente; restar primero mantiene la precisión lejos del origen del mundo.
        away = node(unreal.MaterialExpressionSubtract, -1100, 1150)
        link(node(unreal.MaterialExpressionWorldPosition, -1400, 1150), away, "A")
        link(vector("Desde", 1250, unreal.LinearColor(0, 0, 0, 0)), away, "B")
        near = node(unreal.MaterialExpressionTruncateLWC, -950, 1150)
        link(away, near, "")
        left = custom(-750, 1150, FLOAT1, FRENTE, P=near, Dir=vector("Rumbo", 1400, unreal.LinearColor(0, 0, 0.01, 0)),
                      Grain=scalar("Grano", 1550, 13.0), T=scalar("Ceniza", 1650, 0.0))
        result(custom(-450, 1150, FLOAT1, "return D * 60.0 + 0.5;", D=left), unreal.MaterialProperty.MP_OPACITY_MASK)
        # Por delante del frente el cuerpo ya se vuelve ceniza, más clara justo en el borde que se desprende.
        turned = custom(-450, 1250, FLOAT1, "return smoothstep(0.24, 0.05, D) * saturate(T * 12.0);", D=left, T=scalar("Ceniza", 1650, 0.0))
        ash = custom(-450, 1350, FLOAT3, "return lerp(float3(0.17, 0.155, 0.14), float3(0.055, 0.047, 0.042), saturate(D / 0.07));", D=left)
        color = mix(-100, 0, color, ash, turned)
        shell = mix(-100, 400, shell, 1.0, turned)
        light = mix(-50, 760, light, node(unreal.MaterialExpressionConstant3Vector, -250, 900), turned)

    result(color, unreal.MaterialProperty.MP_BASE_COLOR)
    result(shell, unreal.MaterialProperty.MP_ROUGHNESS)
    result(light, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log(f"[Enemigos] Creado {mat.get_path_name()}")


build("M_Ropa", False)
build("M_Ceniza", True)
