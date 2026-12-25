"""Materiales propios de la mazmorra y la grieta de anomalía (hito 13), sin texturas ni assets de terceros.

Crea en /Game/Local/Mazmorra (no se sube al repositorio):
- M_MazmorraPiedra: parámetro «Color» pintado con las pinceladas de la zona; losas en suelo y techo, sillares en las
  paredes y manchas de humedad que brillan.
- M_MazmorraBrillo: parámetros «Color» y «Fuerza», brilla por sí mismo (grieta, sellos, cristales, trampas).
Los rehace en cada ejecución. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/create_dungeon_assets.py"
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import graphics_params as gp  # noqa: E402
from material_builder import FLOAT3, Builder  # noqa: E402
from pincel import PINCEL  # noqa: E402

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


# Metros sobre el plano que más mira a la superficie: piedra igual de grande en un muro largo que en un escalón.
STONE = PINCEL + """
float3 a = abs(N), q = P / 100.0;
bool llano = a.z > max(a.x, a.y);
bool canto = a.x > a.y;
float2 s = llano ? q.xy : (canto ? q.yz : q.xz);
float trazo = 0.5;
[branch] if (Pinceladas > 0.5) trazo = k.mancha(float2(dot(s, float2(0.94, 0.34)), dot(s, float2(-0.34, 0.94))) * float2(0.7, 2.0)) * 0.6 + k.mancha(s * float2(3.6, 2.2) + 13.0) * 0.4;
float lento = k.n(s * 0.35 + 11.0);

// Junta: 0 en el hueco, 1 en la piedra. «quien» cambia de una piedra a otra.
float2 pieza = llano ? k.losa(s * 0.75) : k.sillar(s, float2(1.15, 0.52));
float junta = llano ? smoothstep(0.02, 0.09, pieza.x) : smoothstep(0.008, 0.045, pieza.x);
float quien = pieza.y;
float humedo = smoothstep(0.56, 0.74, lento) * (llano ? 1.0 : 0.6) * Rugosidad;
float tono = 1.0 + (trazo - 0.5) * 0.75 + (quien - 0.5) * 0.34 + (lento - 0.5) * 0.35;
float3 color = Color.rgb * tono * lerp(0.45, 1.0, junta) * lerp(float3(0.90, 0.96, 1.10), float3(1.08, 1.0, 0.92), saturate(tono - 0.5));
color *= 1.0 - 0.28 * humedo;

Normal = N;
[branch] if (Relieve > 0.01 && Lejos < %.0f)
{
    float2 q0 = s, cuesta;
    %s
    float3 u = llano ? float3(1.0, 0.0, 0.0) : (canto ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0));
    float3 v = llano ? float3(0.0, 1.0, 0.0) : float3(0.0, 0.0, 1.0);
    Normal = normalize(N - (u * cuesta.x + v * cuesta.y) * Relieve * smoothstep(%.0f, 1000.0, Lejos));
}
Rugoso = lerp(0.90, lerp(0.92 - 0.14 * trazo, 0.30, humedo), Rugosidad);
Brillo = lerp(0.35, 0.55, humedo);
return saturate(color);""" % (gp.FAR, gp.slopes("""(k.mancha({q} * float2(3.6, 2.2) + 13.0) * 0.016
        + (llano ? smoothstep(0.02, 0.16, k.losa({q} * 0.75).x) * 0.030 : smoothstep(0.0, 0.06, k.sillar({q}, float2(1.15, 0.52)).x) * 0.018))""", "0.02"), gp.FAR)

stone = Builder(FOLDER, "M_MazmorraPiedra", keep=True, used_with_instanced_static_meshes=True, tangent_space_normal=False)
paint = stone.custom(FLOAT3, STONE, gp.SURFACE, P=stone.position(), N=stone.node(unreal.MaterialExpressionVertexNormalWS),
                     Lejos=stone.node(unreal.MaterialExpressionPixelDepth), Color=stone.vector("Color", (0.24, 0.22, 0.27)),
                     **{name: gp.node(stone.node, name) for name in ("Pinceladas", "Relieve", "Rugosidad")})
stone.out(paint, unreal.MaterialProperty.MP_BASE_COLOR)
for output, prop in (("Normal", unreal.MaterialProperty.MP_NORMAL), ("Rugoso", unreal.MaterialProperty.MP_ROUGHNESS),
                     ("Brillo", unreal.MaterialProperty.MP_SPECULAR)):
    stone.out(paint, prop, output)
stone.done()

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
