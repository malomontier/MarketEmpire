from pathlib import Path
import unreal as u

FOLDER = '/Game/MarketEmpire/Art/AfterRain/Sky'
TAG = u.Name('ME_AfterRainSky')
M = u.MaterialEditingLibrary
A = u.EditorAssetLibrary
CODE = """
float3 d = normalize(-CameraDir);
float h = max(0.0, d.z);
float3 horizon = float3(0.42, 0.53, 0.65);
float3 zenith = float3(0.045, 0.085, 0.17);
float3 base = lerp(horizon, zenith, smoothstep(0.0, 0.82, h));
float2 p = d.xy / max(0.14, h + 0.23);
float rolls = sin(p.x*3.1 + p.y*5.7 + 1.15*sin(p.x*4.4-p.y*2.7));
float fray = sin(p.x*12.7 + p.y*14.4) * sin(p.x*15.3-p.y*8.15);
float cover = smoothstep(0.04, 0.85, rolls + 0.23*fray);
float cloud = cover * smoothstep(0.03,0.14,h) * (1-smoothstep(0.4,0.68,h));
float glow = pow(saturate(dot(d,normalize(float3(0.22,-0.97,0.08)))),7);
base += cloud*float3(0.065,0.075,0.086) + (1-smoothstep(0.0,0.32,h))*glow*float3(0.26,0.11,0.045);
return base * 2.4 * lerp(0.45,1.0,smoothstep(-0.2,0.015,d.z));
"""

def install():
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    prior = [a for a in actors.get_all_level_actors() if a.actor_has_tag(TAG)]
    if len(prior)>1:
        raise RuntimeError('Duplicate dusk skyline')
    A.make_directory(FOLDER)
    name = 'M_ME_ApresPluie_Ciel'
    mat = A.load_asset(FOLDER+'/'+name) if A.does_asset_exist(FOLDER+'/'+name) else None
    if not mat:
        mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER,u.Material,u.MaterialFactoryNew())
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('is_sky',False)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        direction=M.create_material_expression(mat,u.MaterialExpressionCameraVectorWS,-400,0)
        shader=M.create_material_expression(mat,u.MaterialExpressionCustom,-175,0)
        shader.set_editor_property('code',CODE)
        shader.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
        param=u.CustomInput()
        param.set_editor_property('input_name',u.Name('CameraDir'))
        shader.set_editor_property('inputs',[param])
        if not M.connect_material_expressions(direction,'',shader,'CameraDir'):
            raise RuntimeError('Sky directional input')
        if not M.connect_material_property(shader,'',u.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError('Sky emissive output')
        M.recompile_material(mat)
        if not A.save_loaded_asset(mat,False):
            raise RuntimeError('Save sky material')
    mat.set_editor_property('is_sky',False)
    node=M.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR)
    if not node:
        raise RuntimeError('Sky material has no emissive input')
    node.set_editor_property('code',CODE)
    M.recompile_material(mat)
    if not A.save_loaded_asset(mat,False):
        raise RuntimeError('Save sky material settings')
    sphere = A.load_asset('/Engine/BasicShapes/Sphere.Sphere')
    if not sphere:
        raise RuntimeError('Engine sphere missing')
    actor = prior[0] if prior else actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
    actor.set_actor_label('Ciel couvert de fin de journee')
    actor.set_editor_property('tags',[TAG])
    c=actor.get_component_by_class(u.StaticMeshComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_static_mesh(sphere)
    c.set_material(0,mat)
    c.set_collision_profile_name('NoCollision')
    c.set_cast_shadow(False)
    c.set_editor_property('affect_distance_field_lighting',False)
    c.set_editor_property('visible_in_ray_tracing',False)
    c.set_editor_property('visible_in_real_time_sky_captures',False)
    scale = 18000.0 / sphere.get_bounds().sphere_radius
    actor.set_actor_scale3d(u.Vector(scale,scale,scale))
    c.set_mobility(u.ComponentMobility.STATIC)
    return {'material':mat.get_path_name(),'sky_lighting_global_overrides':False,'collision':False}
