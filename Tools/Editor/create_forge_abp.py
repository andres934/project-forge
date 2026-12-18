"""Crea /Game/Local/Anims/ABP_Forge: copia del Animation Blueprint del maniquí (ABP_Unarmed) con UForgeAnimInstance
de padre, que añade la pose de carga del puñetazo cargado sobre la locomoción (ForgeAnimInstance.cpp).

El original es de Epic y no se sube; cada PC genera la copia con este script (se puede repetir: la rehace).
Con Unreal cerrado y el proyecto compilado:
  UnrealEditor-Cmd.exe <ruta>/ProjectForge.uproject -run=pythonscript -script="<ruta>/Tools/Editor/create_forge_abp.py"
"""
import unreal

SOURCE = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"
TARGET_DIR = "/Game/Local/Anims"
TARGET = TARGET_DIR + "/ABP_Forge"
PARENT = "/Script/ProjectForge.ForgeAnimInstance"

lib = unreal.EditorAssetLibrary


def log(text):
    unreal.log("[ABP_Forge] " + text)


def main():
    if not lib.does_asset_exist(SOURCE):
        log("falta ABP_Unarmed: ejecuta antes Tools/ImportEngineContent.ps1")
        return
    parent = unreal.load_class(None, PARENT)
    if not parent:
        log("no encuentro UForgeAnimInstance: compila el proyecto antes (Tools/Build.ps1)")
        return
    lib.make_directory(TARGET_DIR)
    if lib.does_asset_exist(TARGET):
        lib.delete_asset(TARGET)
    if not lib.duplicate_asset(SOURCE, TARGET):
        log("no pude copiar ABP_Unarmed")
        return
    bp = unreal.load_asset(TARGET)
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    lib.save_loaded_asset(bp)
    log("creado %s con padre %s" % (TARGET, PARENT))


main()
