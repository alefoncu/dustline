# M_RutRelief: material con luz para el relieve de las rodadas (paredes y bordes de tierra removida).
# Color de vértice RGB = albedo del suelo, A = máscara (los bordes se funden con el terreno). R de T_Rut = dibujo de los tacos.
import unreal
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary

def N(mat, cls, x=0, y=0): return mel.create_material_expression(mat, cls, x, y)

path, name = "/Game/Weather", "M_RutRelief"
if EAL.does_asset_exist(path + "/" + name): EAL.delete_asset(path + "/" + name)
m = at.create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.35)

vc = N(m, unreal.MaterialExpressionVertexColor)
rt = N(m, unreal.MaterialExpressionTextureSample)
rt.set_editor_property("texture", EAL.load_asset("/Game/Weather/T_Rut"))
rt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
mel.connect_material_expressions(N(m, unreal.MaterialExpressionTextureCoordinate), "", rt, "Coordinates")
# los tacos marcan el fondo: 0.7..1.0 de brillo
k = N(m, unreal.MaterialExpressionLinearInterpolate)
a = N(m, unreal.MaterialExpressionConstant); a.set_editor_property("r", 0.7)
b = N(m, unreal.MaterialExpressionConstant); b.set_editor_property("r", 1.0)
mel.connect_material_expressions(a, "", k, "A"); mel.connect_material_expressions(b, "", k, "B"); mel.connect_material_expressions(rt, "R", k, "Alpha")
col = N(m, unreal.MaterialExpressionMultiply)
mel.connect_material_expressions(vc, "", col, "A"); mel.connect_material_expressions(k, "", col, "B")
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = N(m, unreal.MaterialExpressionConstant); rough.set_editor_property("r", 0.95)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(vc, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(m); EAL.save_loaded_asset(m)
print("RUTRELIEF_DONE")
