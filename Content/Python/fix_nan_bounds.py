import unreal
lib = unreal.EditorStaticMeshLibrary
for p in ["/Game/Vegetation/Grass/SM_TallGrass_0","/Game/Water/Rivers/SM_Water_04_05"]:
    sm = unreal.load_asset(p)
    bs = lib.get_lod_build_settings(sm, 0)
    unreal.log("NANFIX antes %s dfscale=%s" % (p, bs.distance_field_resolution_scale))
    bs.distance_field_resolution_scale = 0.0
    lib.set_lod_build_settings(sm, 0, bs)
    unreal.EditorAssetLibrary.save_loaded_asset(sm)
    unreal.log("NANFIX hecho %s" % p)
