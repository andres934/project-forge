"""Roca y hierba del estilo pictórico. Los usan create_painterly_zone.py (zona entera) y create_graphics_assets.py (los
rehace por dentro, sin tocar el mapa ni las mallas que ya los usan)."""
import unreal

import graphics_params as gp
from material_builder import FLOAT1, FLOAT3, Builder
from pincel import PINCEL, STONE
from zone_ground import ground_code

FOLDER = "/Game/Local/Estilo"
MP = unreal.MaterialProperty
ROCA = {
    "suavizado": 4.5,      # Niveles de mip de más: cuánto se ablandan las texturas de roca
    "relieve": 0.45,       # 1 = relieve original de la roca, 0 = liso (0,28 hasta el 25 dic)
    "paleta": 0.9,         # 1 = solo la paleta, 0 = el color original de la textura
    "pincelada_roca": 0.30,  # Cuánto se notan las pinceladas en rocas y acantilados
    "variedad": 1.4,       # Cambios lentos de tono y vetas en la roca; 0 = todas las paredes iguales
}


def grass_material():
    """Matas: en la base, el color exacto del suelo; en la punta, más claro y cálido. Se mecen un poco."""
    b = Builder(FOLDER, "M_Hierba_Pictorica", keep=True, two_sided=True, used_with_instanced_static_meshes=True, tangent_space_normal=False,
                shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    where, uv = b.position(), b.node(unreal.MaterialExpressionTextureCoordinate)
    color = b.custom(FLOAT3, ground_code(False) + """
color = lerp(hierba, suelo, tierra * 0.25);  // Una mata sobre la tierra sigue siendo verde
float alto = saturate(1.0 - UV.y);
float tono = 0.92 + 0.22 * k.h2(floor(p * 2.0)).x;
return lerp(color * 0.94, color * float3(1.62, 1.48, 1.22) * tono, alto * alto);""", P=where, UV=uv, Pinceladas=gp.node(b.node, "Pinceladas"))
    b.out(color, MP.MP_BASE_COLOR)
    b.out(b.custom(FLOAT3, "return C * 0.45 * Deja;", C=color, Deja=gp.node(b.node, "PasoDeLuz")), MP.MP_SUBSURFACE_COLOR)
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
    b = Builder(FOLDER, "M_Roca_Pictorica", keep=True, used_with_instanced_static_meshes=True, used_with_nanite=True, tangent_space_normal=True)
    bias = unreal.TextureMipValueMode.TMVM_MIP_BIAS
    level = unreal.TextureMipValueMode.TMVM_MIP_LEVEL
    sample = unreal.MaterialExpressionTextureSampleParameter2D
    soft = b.node(sample, parameter_name="Color", texture=base_texture, mip_value_mode=bias)
    average = b.node(sample, parameter_name="Color", texture=base_texture, mip_value_mode=level)
    bump = b.node(sample, parameter_name="Relieve", texture=normal_texture, mip_value_mode=bias,
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    softness = b.scalar("Suavizado", ROCA["suavizado"])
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
float trazo = 0.5;
[branch] if (Pinceladas > 0.5) trazo = k.mancha(s * float2(0.30, 0.95)) * 0.6 + k.mancha(s * float2(1.1, 3.2) + 13.0) * 0.4;
float t = 0.46 + (propio - 1.0) * 0.55 + (trazo - 0.5) * Pincelada * 2.4 + N.z * 0.10;
// Vetas horizontales anchas y cambio lento de tono: dos paredes con la misma roca no salen iguales.
float lento = k.n(q.xy * 0.030 + q.z * 0.020);
t += ((k.n(float2(q.z * 0.42 + lento * 3.0, lento * 5.0)) - 0.5) * 0.30 + (lento - 0.5) * 0.24) * Variedad;
float3 pintado = k.tonos(t, C0.rgb, C1.rgb, C2.rgb);
pintado *= lerp(1.0, lerp(float3(0.88, 0.97, 1.10), float3(1.12, 1.01, 0.86), k.n(q.xy * 0.022 + 40.0)), Variedad);
// Los salientes y las caras de arriba, algo más pulidos.
Rugoso = lerp(0.92, 0.94 - 0.20 * trazo * saturate(0.4 + N.z), Rugosidad);
Brillo = lerp(0.2, 0.3, Rugosidad);
return lerp(Suave.rgb, pintado, Paleta);""", {"Rugoso": FLOAT1, "Brillo": FLOAT1}, P=b.position(), N=b.node(unreal.MaterialExpressionVertexNormalWS),
                     Suave=(soft, "RGB"), Media=(average, "RGB"), Pincelada=b.scalar("Pincelada", ROCA["pincelada_roca"]),
                     Paleta=b.scalar("Paleta", ROCA["paleta"]), Variedad=b.scalar("Variedad", ROCA["variedad"]),
                     Pinceladas=gp.node(b.node, "Pinceladas"), Rugosidad=gp.node(b.node, "Rugosidad"), **tones)
    b.out(color, MP.MP_BASE_COLOR)
    b.out(b.custom(FLOAT3, "return normalize(float3(B.xy * F * Relieve, max(B.z, 0.2)));", B=(bump, "RGB"), Relieve=gp.node(b.node, "Relieve"),
                   F=b.scalar("FuerzaRelieve", ROCA["relieve"])), MP.MP_NORMAL)
    b.out(color, MP.MP_ROUGHNESS, "Rugoso")
    b.out(color, MP.MP_SPECULAR, "Brillo")
    return b.done()
