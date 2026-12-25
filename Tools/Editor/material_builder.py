"""Ayuda para crear materiales desde los scripts: une nodos y avisa si una unión falla."""
import unreal

mel = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
FLOAT1, FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


class Builder:
    """Crea un material en «folder». keep: si ya existe, lo rehace por dentro y quien lo use no lo pierde."""

    def __init__(self, folder, name, keep=False, **properties):
        path = f"{folder}/{name}"
        if keep and assets.does_asset_exist(path):
            self.mat = unreal.load_asset(path)
            mel.delete_all_material_expressions(self.mat)
        else:
            if assets.does_asset_exist(path):
                assets.delete_asset(path)
            self.mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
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

    def wire(self, target, pins, source, output=""):
        """Como link, cuando el nombre de la entrada cambia según la versión del motor."""
        if not any(mel.connect_material_expressions(source, output, target, pin) for pin in pins):
            raise RuntimeError(f"{self.mat.get_name()}: ninguna entrada se llama {pins}")

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, value):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*value, 1.0))

    def position(self):
        near = self.node(unreal.MaterialExpressionTruncateLWC)
        self.link(self.node(unreal.MaterialExpressionWorldPosition), near)
        return near

    def custom(self, kind, code, extra=None, **inputs):
        """extra: {nombre: tipo} de más salidas, que el código rellena además de devolver la principal."""
        made = self.node(unreal.MaterialExpressionCustom, output_type=kind, code=code)
        if extra:
            outputs = []
            for name, extra_kind in extra.items():
                output = unreal.CustomOutput()
                output.set_editor_property("output_name", name)
                output.set_editor_property("output_type", extra_kind)
                outputs.append(output)
            made.set_editor_property("additional_outputs", outputs)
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

    def out(self, source, prop, output=""):
        if isinstance(source, float):
            source = self.node(unreal.MaterialExpressionConstant, r=source)
        if not mel.connect_material_property(source, output, prop):
            raise RuntimeError(f"{self.mat.get_name()}: no se pudo conectar la salida {prop}")

    def done(self):
        mel.recompile_material(self.mat)
        assets.save_loaded_asset(self.mat)
        unreal.log(f"[Material] {self.mat.get_name()}")
        return self.mat
