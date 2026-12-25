"""Interruptores de los materiales para los ajustes gráficos (25 dic): la colección MPC_Grafica y sus nodos.

AForgeGraphics (Source/ProjectForge/ForgeGraphics.cpp) los cambia desde el menú de pausa. Aquí, sus valores en el editor.
"""
import unreal

from material_builder import FLOAT1, FLOAT3

FOLDER, NAME = "/Game/Local/Grafica", "MPC_Grafica"
SCALARS = {
    "Pinceladas": 1.0,      # Ruido procedural
    "Relieve": 1.0,
    "Rugosidad": 1.0,
    "PasoDeLuz": 1.0,       # Subsurface de hojas y telas
    "Contorno": 0.55,       # Fuerza de la luz de contorno
    "Decorado": 1.0,        # Brillo de ventanas y adornos
    "RellenoSombra": 1.0,   # Luz a mano en la sombra del pueblo: baja cuando hay luz rebotada
}
VECTORS = {"ContornoDesde": (-0.16, -0.77, 0.62), "ContornoColor": (1.0, 0.80, 0.55)}


def ensure():
    """La colección, creada si falta. No rehace lo que ya hay: cambiaría sus identificadores y rompería los materiales."""
    path = f"{FOLDER}/{NAME}"
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        made = unreal.load_asset(path)
    else:
        made = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if not made:
        raise RuntimeError(f"No se pudo crear {path}")
    changed = False
    for prop, cls, wanted in (("scalar_parameters", unreal.CollectionScalarParameter, SCALARS),
                              ("vector_parameters", unreal.CollectionVectorParameter, {k: unreal.LinearColor(*v, 0.0) for k, v in VECTORS.items()})):
        params = list(made.get_editor_property(prop))
        known = {str(p.get_editor_property("parameter_name")) for p in params}
        for name, value in wanted.items():
            if name not in known:
                new = cls()
                new.set_editor_property("parameter_name", name)
                new.set_editor_property("default_value", value)
                params.append(new)
                changed = True
        if changed:
            made.set_editor_property(prop, params)
    if changed:
        assets.save_loaded_asset(made)
    return made


def node(make, name):
    """Nodo que lee un interruptor. make(clase, **valores) crea nodos en el material."""
    return make(unreal.MaterialExpressionCollectionParameter, collection=ensure(), parameter_name=name)


# Luz de contorno: fina, solo por el lado de la luz y teñida por el color de la pieza. No es un trazo de dibujo.
RIM = """
if (Fuerza < 0.01) return float3(0.0, 0.0, 0.0);
float3 n = normalize(N);
float borde = 1.0 - saturate(dot(n, normalize(V)));
float lado = smoothstep(-0.25, 0.7, dot(n, normalize(Desde.xyz)));
return Tinte.rgb * (0.12 + 0.88 * Base.rgb) * borde * borde * borde * lado * Fuerza;
"""


def rim_inputs(make):
    """Entradas de RIM, menos Base (el color de la pieza)."""
    return {"N": make(unreal.MaterialExpressionVertexNormalWS), "V": make(unreal.MaterialExpressionCameraVectorWS),
            "Fuerza": node(make, "Contorno"), "Desde": node(make, "ContornoDesde"), "Tinte": node(make, "ContornoColor")}


# Salidas de más de un nodo Custom: color, relieve, rugosidad y brillo salen de una sola cuenta.
SURFACE = {"Normal": FLOAT3, "Rugoso": FLOAT1, "Brillo": FLOAT1}
FAR = 3000.0  # cm: más allá el relieve fino no se distingue y se deja de calcular


def slopes(height, step):
    """HLSL: float2 cuesta = pendiente de «height», una altura en metros en función de {q} (también metros)."""
    at = ["(" + height.replace("{q}", q) + ")" for q in ("(q0)", f"(q0 + float2({step}, 0.0))", f"(q0 + float2(0.0, {step}))")]
    return f"{{ float alto0 = {at[0]}; cuesta = float2({at[1]} - alto0, {at[2]} - alto0) / {step}; }}"
