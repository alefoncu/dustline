# Reimporta solo T_Rain (lluvia) sin regenerar el resto del clima
import unreal
at = unreal.AssetToolsHelpers.get_asset_tools(); EAL = unreal.EditorAssetLibrary
t = unreal.AssetImportTask()
t.filename = "/Volumes/SSD/Weather-Setup/T_Rain.png"; t.destination_path = "/Game/Weather"; t.destination_name = "T_Rain"
t.automated = True; t.save = False; t.replace_existing = True
at.import_asset_tasks([t])
tex = EAL.load_asset("/Game/Weather/T_Rain"); tex.set_editor_property("srgb", False)
EAL.save_loaded_asset(tex); print("T_Rain reimportada")
