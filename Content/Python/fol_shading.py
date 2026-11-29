# Aplica a M_VegFoliage (abetos y matorrales) el sombreado de follaje de doble cara sin rehacer las texturas
import unreal
mel = unreal.MaterialEditingLibrary
m = unreal.EditorAssetLibrary.load_asset("/Game/Vegetation/M_VegFoliage")
base = mel.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)
ss = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, -250)
mel.connect_material_expressions(base, "", ss, "A"); ss.set_editor_property("const_b", 0.9)
mel.connect_material_property(ss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
mel.recompile_material(m)
print("FOL_OK", unreal.EditorAssetLibrary.save_loaded_asset(m), m.get_editor_property("shading_model"))
