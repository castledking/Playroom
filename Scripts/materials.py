"""Run inside Unreal Editor. Existing authored assets are never overwritten."""
import unreal

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
folder = "/Game/Playroom"


def create(name, preview=False, track=False):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        return
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError(f"Could not create {path}")
    material.set_editor_property("used_with_instanced_static_meshes", True)
    if track:
        tint = library.create_material_expression(material, unreal.MaterialExpressionVertexColor, -430, -80)
    else:
        tint = library.create_material_expression(
            material, unreal.MaterialExpressionVectorParameter, -430, -80)
        tint.set_editor_property("parameter_name", "Color")
        tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    if preview:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        # Keep placement cues legible on the sunlit floor and in the dark cupboard.
        compensated = library.create_material_expression(
            material, unreal.MaterialExpressionEyeAdaptationInverse, -210, -80)
        if not library.connect_material_expressions(tint, "", compensated, ""):
            raise RuntimeError("Could not compensate preview exposure")
        tint = compensated
        color_input = unreal.MaterialProperty.MP_EMISSIVE_COLOR
        scalar_input = unreal.MaterialProperty.MP_OPACITY
    else:
        color_input = unreal.MaterialProperty.MP_BASE_COLOR
        scalar_input = unreal.MaterialProperty.MP_ROUGHNESS
    scalar = library.create_material_expression(
        material, unreal.MaterialExpressionConstant, -430, 160)
    scalar.set_editor_property("r", 0.46 if preview else (0.39 if track else 0.62))
    if not (library.connect_material_property(tint, "", color_input)
            and library.connect_material_property(scalar, "", scalar_input)):
        raise RuntimeError(f"Could not connect {path}")
    library.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {path}")


create("M_Surface", False)
create("M_Preview", True)
create("M_Track", track=True)


def create_lamp(name, glass=False):
    """UV0 supplies glow and metallic weight. Only glass uses vertex opacity."""
    if assets.does_asset_exist(f"{folder}/{name}"):
        return
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Cannot create desk lamp material")
    mat.set_editor_property("two_sided", True)
    if glass:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("translucency_lighting_mode",
                                unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    def node(kind, x, y, **kwargs):
        result = library.create_material_expression(mat, kind, x, y)
        for key, value in kwargs.items():
            result.set_editor_property(key, value)
        return result

    def connect(source, target, pin=""):
        if not library.connect_material_expressions(source, "", target, pin):
            raise RuntimeError(f"Failed to connect {source} to {target}")

    tint = node(unreal.MaterialExpressionVertexColor, -850, -260)
    if glass and not library.connect_material_property(tint, "A", unreal.MaterialProperty.MP_OPACITY):
        raise RuntimeError("Cannot connect glass opacity")
    props = node(unreal.MaterialExpressionTextureCoordinate, -850, 30)
    glow = node(unreal.MaterialExpressionComponentMask, -625, 30, r=True, g=False, b=False, a=False)
    metal = node(unreal.MaterialExpressionComponentMask, -625, 190, r=False, g=True, b=False, a=False)
    multiply = node(unreal.MaterialExpressionMultiply, -430, -60)
    emission = node(unreal.MaterialExpressionEyeAdaptationInverse, -220, -60)
    rough = node(unreal.MaterialExpressionConstant, -230, 220, r=.37)
    connect(props, glow)
    connect(props, metal)
    connect(tint, multiply, "A")
    connect(glow, multiply, "B")
    connect(multiply, emission)
    for output, prop in [(tint, unreal.MaterialProperty.MP_BASE_COLOR),
                         (emission, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                         (metal, unreal.MaterialProperty.MP_METALLIC),
                         (rough, unreal.MaterialProperty.MP_ROUGHNESS)]:
        if not library.connect_material_property(output, "", prop):
            raise RuntimeError(f"Cannot set lamp property {prop}")
    library.recompile_material(mat)
    if not assets.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError("Cannot save desk lamp material")


create_lamp("M_Lamp")
create_lamp("M_JadeGlass", glass=True)
