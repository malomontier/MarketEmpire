"""Run in an isolated Unreal Editor 5.8 project containing the current Reassort assets.

Set MARKET_TERMINAL_STAGE to an intermediate directory. With MARKET_TERMINAL_ATLAS
set to the assembled PNG instead, the second run imports the finished UI texture.
"""
from pathlib import Path
import os

import unreal as u

ROOT = '/Game/MarketEmpire/Art/Reassort/'
NAMES = ['SM_ME_Cereales', 'SM_ME_Cola_Archive', 'SM_ME_Orange_Archive',
         'SM_ME_CitronVert_Archive', 'SM_ME_EauSourceV2', 'SM_ME_ThePeche_Archive',
         'SM_ME_EauMinerale_Archive', 'SM_ME_EauSourcePack6', 'SM_ME_EauMineralePack6']
OUT = Path(os.environ.get('MARKET_TERMINAL_STAGE', u.Paths.project_saved_dir() + 'TerminalStudio')).resolve()
OUT.mkdir(parents=True, exist_ok=True)
SIZE = 640


def import_atlas(filename):
    task = u.AssetImportTask()
    for key, value in dict(filename=filename, destination_name='T_TerminalCatalogue',
                           destination_path=ROOT.rstrip('/'), automated=True,
                           replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = u.EditorAssetLibrary.load_asset(ROOT + 'T_TerminalCatalogue')
    if not tex or tex.blueprint_get_size_x() != 1536 or tex.blueprint_get_size_y() != 768:
        raise RuntimeError('Invalid terminal atlas')
    for key, value in dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                           lod_group=u.TextureGroup.TEXTUREGROUP_UI, srgb=True,
                           mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           never_stream=True).items():
        tex.set_editor_property(key, value)
    if not u.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False):
        raise RuntimeError('Could not save terminal atlas')
    u.log('MARKET_TERMINAL_ATLAS_IMPORTED')


def studio_material(name, wire=False, value=1.):
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/_TerminalArtStage',
                                                             u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('wireframe', wire)
    mat.set_editor_property('two_sided', False)
    node = u.MaterialEditingLibrary.create_material_expression(mat, u.MaterialExpressionConstant3Vector)
    node.set_editor_property('constant', u.LinearColor(value, value, value, 1))
    u.MaterialEditingLibrary.connect_material_property(node, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    u.MaterialEditingLibrary.recompile_material(mat)
    return mat


def printed_film(name, color, opacity):
    # SceneCapture does not have the live store's refraction buffer. Composite the two archive film maps on their actual UVs.
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/_TerminalArtStage',
                                                             u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    for texture, sampler, channel, prop in (
            (color, u.MaterialSamplerType.SAMPLERTYPE_COLOR, 'RGB', u.MaterialProperty.MP_EMISSIVE_COLOR),
            (opacity, u.MaterialSamplerType.SAMPLERTYPE_MASKS, 'R', u.MaterialProperty.MP_OPACITY)):
        node = u.MaterialEditingLibrary.create_material_expression(mat, u.MaterialExpressionTextureSample)
        asset = u.EditorAssetLibrary.load_asset(ROOT + texture)
        # Preserve small print during the orthographic capture. Only the isolated studio copy is loaded.
        asset.set_editor_property('never_stream', True)
        asset.set_editor_property('mip_gen_settings', u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        asset.set_force_mip_levels_to_be_resident(90.)
        node.set_editor_property('texture', asset)
        node.set_editor_property('mip_value_mode', u.TextureMipValueMode.TMVM_MIP_LEVEL)
        node.set_editor_property('const_mip_value', 0)
        node.set_editor_property('sampler_type', sampler)
        u.MaterialEditingLibrary.connect_material_property(node, channel, prop)
    u.MaterialEditingLibrary.recompile_material(mat)
    return mat


def render():
    world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    spawn = actors.spawn_actor_from_class
    def command(text):
        u.SystemLibrary.execute_console_command(world, text)
    for var in ['r.TextureStreaming 0', 'r.EyeAdaptationQuality 0', 'r.MotionBlurQuality 0',
                'r.BloomQuality 0', 'r.DepthOfFieldQuality 0', 'r.RayTracing.ForceAllRayTracingEffects 0',
                'r.DynamicGlobalIlluminationMethod 0', 'r.ReflectionMethod 0']:
        command(var)
    camera = spawn(u.SceneCapture2D, u.Vector())
    cap = camera.get_editor_property('capture_component2d')
    for key, value in dict(capture_every_frame=False, capture_on_movement=False,
                           projection_type=u.CameraProjectionMode.ORTHOGRAPHIC, ortho_width=29.0,
                           capture_source=u.SceneCaptureSource.SCS_FINAL_COLOR_LDR).items():
        cap.set_editor_property(key, value)
    rt = u.RenderingLibrary.create_render_target2d(world, SIZE, SIZE, u.TextureRenderTargetFormat.RTF_RGBA8)
    cap.set_editor_property('texture_target', rt)
    def light(loc, intensity, size, tint):
        a = spawn(u.RectLight, u.Vector(*loc))
        a.set_actor_rotation(u.MathLibrary.find_look_at_rotation(a.get_actor_location(), u.Vector(0,0,10)), False)
        c = a.get_editor_property('rect_light_component')
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_intensity(intensity)
        c.set_light_color(u.LinearColor(*tint, 1))
        c.set_source_width(size)
        c.set_source_height(size * 1.7)
        c.set_attenuation_radius(350)
    light((-40, 42, 67), 4.5, 34., (1., .94, .86))
    light((40, 28, 37), 2.0, 34., (.80, .90, 1.))
    light((26, -34, 54), 6.5, 22., (.90, .95, 1.))
    sky = spawn(u.SkyLight, u.Vector(0,0,50)).get_editor_property('light_component')
    sky.set_mobility(u.ComponentMobility.MOVABLE)
    sky.set_editor_property('source_type', u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sky.set_cubemap(u.load_asset('/Engine/EditorMaterials/AssetViewer/EpicQuadPanorama_CC+EV1'))
    sky.set_intensity(.27)
    matte = studio_material('M_TerminalMatte')
    wire = studio_material('M_TerminalWire', True)
    films = {
        7: printed_film('M_TerminalFilmSource', 'T_ME_EauSourcePack_Film', 'T_ME_EauSourcePack_Opacity'),
        8: printed_film('M_TerminalFilmMineral', 'T_Archive_MineralePack_Film', 'T_Archive_MineralePack_Opacity'),
    }
    back = spawn(u.StaticMeshActor, u.Vector()).static_mesh_component
    back.set_mobility(u.ComponentMobility.MOVABLE)
    back.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube'))
    back.set_material(0, studio_material('M_TerminalBackdrop', value=.56))
    back.set_cast_shadow(False)
    back.set_world_scale3d(u.Vector(.65,.65,.65))
    lines = spawn(u.DynamicMeshActor, u.Vector()).dynamic_mesh_component
    lines.set_visibility(False)
    prop = spawn(u.StaticMeshActor, u.Vector())
    comp = prop.static_mesh_component
    comp.set_mobility(u.ComponentMobility.MOVABLE)
    layers = []
    for priority in (-1, 1, 2):
        layer = spawn(u.StaticMeshActor, u.Vector()).static_mesh_component
        layer.set_mobility(u.ComponentMobility.MOVABLE)
        layer.set_translucent_sort_priority(priority)
        layer.set_visibility(False)
        layers.append(layer)
    cmd = os.environ.get('MARKET_TERMINAL_PRODUCT', '')
    def capture(filename):
        cap.capture_scene()
        u.RenderingLibrary.export_render_target(world, rt, str(OUT), filename)
    for i, name in enumerate(NAMES):
        if cmd and str(i) not in cmd.split(','):
            continue
        mesh = u.EditorAssetLibrary.load_asset(ROOT + name)
        if not mesh: raise RuntimeError(name)
        comp.set_static_mesh(mesh)
        for k in range(comp.get_num_materials()): comp.set_material(k, mesh.get_material(k))
        b = mesh.get_bounds()
        center = b.origin
        direction = u.Vector(-.10, .995, .10)
        if i == 0: direction = u.Vector(-.32, .95, .13)
        if i in (7, 8): direction = u.Vector(-.37, .93, .22)
        camera.set_actor_location(center + direction * 92., False, True)
        camera.set_actor_rotation(u.MathLibrary.find_look_at_rotation(camera.get_actor_location(), center), False)
        cap.set_editor_property('ortho_width', b.box_extent.z * (2.65 if i >= 7 else 2.44))
        if i:
            # Match the store's split PET/liquid/film sort order when sections overlap.
            body = u.EditorAssetLibrary.load_asset(f'{ROOT}{name}_CorpsRayon')
            if not body:
                raise RuntimeError(f'{name}_CorpsRayon')
            comp.set_static_mesh(body)
            for k in range(comp.get_num_materials()):
                comp.set_material(k, None)
            suffixes = ['LiquideRayon', 'FilmRayon', 'PoigneeRayon'] if i >= 7 else ['LiquideRayon']
            for layer, suffix in zip(layers, suffixes):
                layer_mesh = u.EditorAssetLibrary.load_asset(f'{ROOT}{name}_{suffix}')
                if not layer_mesh:
                    raise RuntimeError(f'{name}_{suffix}')
                layer.set_static_mesh(layer_mesh)
                # The project's studio-readable opaque liquid variant retains its source tint.
                tint = {1: 'Cola', 2: 'Orange', 5: 'ThePeche'}.get(i) if suffix == 'LiquideRayon' else None
                override = u.EditorAssetLibrary.load_asset(f'{ROOT}M_ME_LiquideRayon_{tint}') if tint else None
                layer.set_material(0, films[i] if suffix == 'FilmRayon' else override)
                layer.set_visibility(True)
        command('Editor.AsyncAssetCompilationFinishAll')
        comp.set_visibility(True)
        back.set_world_location(center-direction*64., False, True)
        back.set_visibility(True)
        capture(f'{i}-lit.png')
        back.set_visibility(False)
        for layer in layers: layer.set_visibility(False)
        comp.set_static_mesh(mesh)
        for k in range(comp.get_num_materials()): comp.set_material(k, matte)
        capture(f'{i}-matte.png')
        comp.set_visibility(False)
        dm=lines.get_dynamic_mesh()
        u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(mesh, dm, u.GeometryScriptCopyMeshFromAssetOptions(),
                                                                  u.GeometryScriptMeshReadLOD())
        dm.apply_simplify_to_triangle_count(430 if i>=7 else 170, u.GeometryScriptSimplifyMeshOptions())
        for k in range(comp.get_num_materials()): lines.set_material(k, wire)
        lines.set_visibility(True)
        capture(f'{i}-wire.png')
        lines.set_visibility(False)
        u.log(f'MARKET_TERMINAL_TILE {i}: {name} {b.box_extent}')
    u.log('MARKET_TERMINAL_STUDIO_COMPLETE')


if os.environ.get('MARKET_TERMINAL_ATLAS'):
    import_atlas(os.environ['MARKET_TERMINAL_ATLAS'])
else:
    render()
