"""Inventario de materiales de la zona de pruebas: qué malla usa qué material, con sus texturas y parámetros.

Solo lee: no guarda nada en el mapa. Sirve para preparar la versión pictórica (create_painterly_zone.py).
Escribe Saved/Estilo/inventario.json. Uso, con el editor cerrado:
UnrealEditor-Cmd.exe ProjectForge.uproject -run=pythonscript -script="Tools/Editor/list_zone_materials.py"
"""
import json
import os

import unreal

MAP_PATH = "/Game/Maps/ZonaPruebas"
mel = unreal.MaterialEditingLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()

if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP_PATH):
    raise RuntimeError(f"No se pudo abrir {MAP_PATH}")


def texture_info(texture):
    if not texture:
        return None
    info = {"ruta": texture.get_path_name()}
    for prop in ("srgb", "virtual_texture_streaming", "compression_settings", "lod_group"):
        try:
            info[prop] = str(texture.get_editor_property(prop))
        except Exception:  # noqa: BLE001  No todas las texturas tienen todas las propiedades
            pass
    if isinstance(texture, unreal.Texture2D):
        info["lado"] = [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()]
    return info


def material_info(material):
    base = material.get_base_material()
    info = {"base": base.get_path_name(), "mezcla": str(base.get_editor_property("blend_mode")),
            "sombreado": str(base.get_editor_property("shading_model")), "texturas": {}, "escalares": {}, "vectores": {}}
    instance = isinstance(material, unreal.MaterialInstanceConstant)
    for name in mel.get_texture_parameter_names(material):
        value = (mel.get_material_instance_texture_parameter_value(material, name) if instance
                 else mel.get_material_default_texture_parameter_value(material, name))
        info["texturas"][str(name)] = texture_info(value)
    for name in mel.get_scalar_parameter_names(material):
        info["escalares"][str(name)] = (mel.get_material_instance_scalar_parameter_value(material, name) if instance
                                        else mel.get_material_default_scalar_parameter_value(material, name))
    for name in mel.get_vector_parameter_names(material):
        value = (mel.get_material_instance_vector_parameter_value(material, name) if instance
                 else mel.get_material_default_vector_parameter_value(material, name))
        info["vectores"][str(name)] = [round(v, 3) for v in (value.r, value.g, value.b, value.a)]
    # Texturas fijas (sin parámetro): get_used_textures sale vacío sin render, así que se miran las dependencias del asset
    packages = registry.get_dependencies(base.get_outermost().get_name(), unreal.AssetRegistryDependencyOptions()) or []
    assets = [a for p in packages for a in registry.get_assets_by_package_name(p)]
    info["usadas"] = [f"{a.package_name}.{a.asset_name}" for a in assets if str(a.asset_class_path.asset_name).startswith("Texture")]
    return info


meshes, materials, lights = {}, {}, []
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(actor, (unreal.Light, unreal.SkyLight, unreal.ExponentialHeightFog, unreal.PostProcessVolume, unreal.SkyAtmosphere)):
        lights.append(f"{actor.get_actor_label()} [{actor.get_class().get_name()}] {actor.get_actor_rotation()}")
    for component in actor.get_components_by_class(unreal.MeshComponent):
        if isinstance(component, unreal.StaticMeshComponent):
            mesh = component.get_editor_property("static_mesh")
        elif isinstance(component, unreal.SkeletalMeshComponent):
            mesh = component.get_skeletal_mesh_asset()
        else:
            continue
        if not mesh:
            continue
        entry = meshes.setdefault(mesh.get_path_name(), {"componente": component.get_class().get_name(), "usos": 0, "materiales": []})
        entry["usos"] += component.get_instance_count() if isinstance(component, unreal.InstancedStaticMeshComponent) else 1
        slots = [m.get_path_name() if m else None for m in component.get_materials()]
        if slots not in entry["materiales"]:
            entry["materiales"].append(slots)
        for material in component.get_materials():
            if material and material.get_path_name() not in materials:
                try:
                    materials[material.get_path_name()] = material_info(material)
                except Exception as error:  # noqa: BLE001
                    materials[material.get_path_name()] = {"error": str(error)}

folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Estilo")
os.makedirs(folder, exist_ok=True)
with open(os.path.join(folder, "inventario.json"), "w", encoding="utf-8") as out:
    json.dump({"luces": lights, "mallas": meshes, "materiales": materials}, out, ensure_ascii=False, indent=1)
unreal.log(f"[Estilo] Inventario: {len(meshes)} mallas, {len(materials)} materiales")
