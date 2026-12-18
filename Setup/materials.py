import unreal

assets = unreal.EditorAssetLibrary
path = "/Game/Lab/M_LabFinish"
if not assets.does_asset_exist(path):
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_LabFinish", "/Game/Lab", unreal.Material, unreal.MaterialFactoryNew())
    editor = unreal.MaterialEditingLibrary
    tint = editor.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -320, 0)
    tint.set_editor_property("parameter_name", "Color")
    tint.set_editor_property("default_value", unreal.LinearColor(0.12, 0.36, 0.42, 1))
    assert editor.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    editor.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    editor.recompile_material(material)
    assert assets.save_loaded_asset(material)
unreal.log("LAB_FINISH_READY " + path)
import unreal

path = "/Game/Lab/M_InjuryOverlay"
assets = unreal.EditorAssetLibrary
tools = unreal.MaterialEditingLibrary
if not assets.does_asset_exist(path):
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_InjuryOverlay", "/Game/Lab", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    tools.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    def node(kind, x, y):
        return tools.create_material_expression(mat, kind, x, y)

    def param(name, value, x, y):
        obj = node(unreal.MaterialExpressionVectorParameter, x, y)
        obj.set_editor_property("parameter_name", name)
        obj.set_editor_property("default_value", unreal.LinearColor(*value, 1))
        return obj

    def scalar(name, default, x, y):
        obj = node(unreal.MaterialExpressionScalarParameter, x, y)
        obj.set_editor_property("parameter_name", name)
        obj.set_editor_property("default_value", default)
        return obj

    def wire(src, target, slot):
        assert tools.connect_material_expressions(src, "", target, slot), slot

    def combine(kind, a, b, x, y):
        value = node(kind, x, y)
        wire(a, value, "A")
        wire(b, value, "B")
        return value

    # Project each skinned surface point onto the segment between two live anatomical anchors.
    start = param("SegmentStart", (0, 0, 0), -2100, -280)
    end = param("SegmentEnd", (1, 0, 0), -2100, 0)
    world = node(unreal.MaterialExpressionWorldPosition, -2100, -500)
    delta = combine(unreal.MaterialExpressionSubtract, world, start, -1790, -400)
    axis = combine(unreal.MaterialExpressionSubtract, end, start, -1790, 0)
    proj = combine(unreal.MaterialExpressionDotProduct, delta, axis, -1540, -260)
    length2 = combine(unreal.MaterialExpressionDotProduct, axis, axis, -1540, 10)
    fraction = combine(unreal.MaterialExpressionDivide, proj, length2, -1360, -100)
    clamp = node(unreal.MaterialExpressionSaturate, -1180, -100)
    wire(fraction, clamp, "")
    closest = combine(unreal.MaterialExpressionMultiply, clamp, axis, -1010, 0)
    offset = combine(unreal.MaterialExpressionSubtract, delta, closest, -810, -220)
    radius = scalar("Radius", 14.0, -840, 150)
    radius2 = combine(unreal.MaterialExpressionMultiply, radius, radius, -630, 130)
    distance2 = combine(unreal.MaterialExpressionDotProduct, offset, offset, -630, -220)
    norm = combine(unreal.MaterialExpressionDivide, distance2, radius2, -450, -100)
    inverse = node(unreal.MaterialExpressionOneMinus, -300, -100)
    wire(norm, inverse, "")
    falloff = node(unreal.MaterialExpressionSaturate, -130, -100)
    wire(inverse, falloff, "")
    intensity = scalar("Strength", 0.75, -180, 110)
    alpha = combine(unreal.MaterialExpressionMultiply, intensity, falloff, 80, -40)
    tint = param("Emission", (3.4, 0.015, 0.005), 30, -420)
    normals = node(unreal.MaterialExpressionVertexNormalWS, -420, 410)
    lift = scalar("SurfaceLift", 0.18, -420, 590)
    shell = combine(unreal.MaterialExpressionMultiply, normals, lift, 40, 410)
    assert tools.connect_material_property(tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert tools.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    assert tools.connect_material_property(shell, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    tools.recompile_material(mat)
    assert assets.save_loaded_asset(mat)
unreal.log("LAB_FINISH_READY " + path)
