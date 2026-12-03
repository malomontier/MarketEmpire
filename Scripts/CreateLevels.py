import json
import sys
from pathlib import Path
import unreal

ROOT='/Game/MarketEmpire'
ART=f'{ROOT}/Art/Generated'
REPORT=Path(unreal.Paths.project_saved_dir()).resolve()/'MarketBootstrap.json'
PENDING=REPORT.parent/'MarketV02Pending.json'
PROJECT=Path(unreal.Paths.project_dir()).resolve()
sys.path.insert(0, str(PROJECT / 'Scripts'))
from StoreRenderProfile import apply_to_volume
LAYOUT=json.loads((PROJECT/'Scripts/Data/StoreLayout.json').read_text(encoding='utf-8'))
SOURCE=PROJECT/'ArtDirection/source3d'
AUDIO=PROJECT/'ArtDirection/sourceaudio'
GENERATED='MarketV02Generated'
READY='MarketV02Ready'
assets=unreal.EditorAssetLibrary
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
tools=unreal.AssetToolsHelpers.get_asset_tools()
mel=unreal.MaterialEditingLibrary

def require(value,message):
    if not value:
        raise RuntimeError(message)
    return value

def save(asset):
    require(assets.save_loaded_asset(asset,only_if_is_dirty=False),f'Impossible de sauvegarder {asset.get_path_name()}')

def vec(v):
    return unreal.Vector(*v)

def rot(v):
    return unreal.Rotator(pitch=v[0],yaw=v[1],roll=v[2])

def spawn(cls,name,at,rotation=(0,0,0)):
    actor=require(actors.spawn_actor_from_class(cls,vec(at),rot(rotation)),f'Création impossible : {name}')
    actor.set_editor_property('tags',[unreal.Name(GENERATED)])
    actor.set_actor_label(name)
    return actor

def import_file(file,folder,expected_class):
    name=file.stem
    dest=f'{folder}/{name}'
    if assets.does_asset_exist(dest):
        item=assets.load_asset(dest)
        return item if isinstance(item,expected_class) else None
    if not file.is_file():
        unreal.log_warning(f'Source manquante : {file}')
        return None
    assets.make_directory(folder)
    # Separate GLB staging directories avoid collisions between automatically named materials.
    is_model=file.suffix.lower()=='.glb'
    staging=f'{folder}/Imported/{name}' if is_model else folder
    assets.make_directory(staging)
    try:
        candidates=[]
        if is_model:
            for path in assets.list_assets(staging,recursive=True,include_folder=False):
                item=assets.load_asset(path)
                if isinstance(item,expected_class): candidates.append(item)
        if not candidates:
            task=unreal.AssetImportTask()
            for key,value in {'filename':str(file),'destination_path':staging,'destination_name':name,'automated':True,'replace_existing':False,'save':True}.items():
                task.set_editor_property(key,value)
            tools.import_asset_tasks([task])
            candidates=[item for item in task.get_objects() if isinstance(item,expected_class)]
            if not candidates:
                for path in task.get_editor_property('imported_object_paths'):
                    item=assets.load_asset(path)
                    if isinstance(item,expected_class):candidates.append(item)
        unique={item.get_path_name():item for item in candidates}
        if len(unique)!=1:
            unreal.log_warning(f'{file.name}: {len(unique)} assets du type attendu, remplacement procédural utilisé.')
            return None
        item=next(iter(unique.values()))
        current=item.get_path_name().split('.')[0]
        if current!=dest:
            if assets.does_asset_exist(dest): return assets.load_asset(dest)
            require(assets.rename_asset(current,dest),f'Renommage impossible : {current}')
            item=require(assets.load_asset(dest),f'Asset importé introuvable : {dest}')
        save(item)
        return item
    except Exception as exc:
        unreal.log_warning(f'Import non validé {file.name}: {exc}')
        return None

def linear(hexcolor,scale=1):
    vals=[int(hexcolor[i:i+2],16)/255 for i in (1,3,5)]
    vals=[(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4)*scale for v in vals]
    return unreal.LinearColor(*vals,1)

def constant(material,prop,value,pos_y):
    e=mel.create_material_expression(material,unreal.MaterialExpressionConstant,-320,pos_y)
    e.set_editor_property('r',float(value))
    require(mel.connect_material_property(e,'',prop),f'Connexion matériau impossible : {prop}')

def vector(material,prop,value,pos_y):
    e=mel.create_material_expression(material,unreal.MaterialExpressionConstant3Vector,-320,pos_y)
    e.set_editor_property('constant',value)
    require(mel.connect_material_property(e,'',prop),f'Connexion matériau impossible : {prop}')

def floor_contrast(material,sample):
    strength=mel.create_material_expression(material,unreal.MaterialExpressionConstant,-400,-70)
    strength.set_editor_property('r',0.48)
    mix=mel.create_material_expression(material,unreal.MaterialExpressionMultiply,-140,-150)
    require(mel.connect_material_expressions(sample,'',mix,'A'),'Échantillon du carrelage non connecté')
    require(mel.connect_material_expressions(strength,'',mix,'B'),'Contraste du carrelage non connecté')
    require(mel.connect_material_property(mix,'',unreal.MaterialProperty.MP_BASE_COLOR),'Couleur du carrelage non connectée')

def make_material(name,definition,textures):
    folder=f'{ART}/Materials'; path=f'{folder}/M_{name}'
    if assets.does_asset_exist(path):
        return require(assets.load_asset(path),f'Matériau introuvable : {path}')
    material=require(tools.create_asset(f'M_{name}',folder,unreal.Material,unreal.MaterialFactoryNew()),f'Création matériau : {name}')
    if 'opacity' in definition:
        material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property('two_sided',True)
    # Mark the simple project materials as compatible with instanced product meshes.
    if name in ('Blue','Paper','Orange','Kraft'):
        mel.set_base_material_usage(material,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
    texture=textures.get(definition.get('texture'))
    if texture:
        sample=mel.create_material_expression(material,unreal.MaterialExpressionTextureSample,-400,-180)
        sample.set_editor_property('texture',texture)
        require(mel.connect_material_property(sample,'',unreal.MaterialProperty.MP_BASE_COLOR),f'Texture non connectée : {name}')
        if definition.get('uv',1)!=1:
            uv=mel.create_material_expression(material,unreal.MaterialExpressionTextureCoordinate,-650,-180)
            uv.set_editor_property('u_tiling',float(definition['uv']))
            uv.set_editor_property('v_tiling',float(definition['uv']))
            if not mel.connect_material_expressions(uv,'',sample,'UVs'):
                unreal.log_warning(f'{name}: texture conservée sans répétition UV.')
        if name in ('Floor','FloorWarm'): floor_contrast(material,sample)
    else:
        vector(material,unreal.MaterialProperty.MP_BASE_COLOR,linear(definition['color']),-180)
    constant(material,unreal.MaterialProperty.MP_ROUGHNESS,definition.get('roughness',.5),0)
    constant(material,unreal.MaterialProperty.MP_METALLIC,definition.get('metallic',0),100)
    if 'opacity' in definition:constant(material,unreal.MaterialProperty.MP_OPACITY,definition['opacity'],200)
    if 'emissive' in definition:vector(material,unreal.MaterialProperty.MP_EMISSIVE_COLOR,linear(definition['color'],definition['emissive']),300)
    errors=mel.recompile_material(material)
    if errors: raise RuntimeError(f'Matériau {name}: {errors}')
    save(material)
    return material

def configure_basket():
    mesh=require(assets.load_asset(f'{ART}/Models/SM_Panier'),'Panier introuvable')
    subsystem=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings=subsystem.get_nanite_settings(mesh)
    if settings.get_editor_property('enabled'):
        settings.set_editor_property('enabled',False)
        subsystem.set_nanite_settings(mesh,settings,True)
        save(mesh)
    require(not subsystem.get_nanite_settings(mesh).get_editor_property('enabled'),'Le panier conserve Nanite')
    return True

def prepare_art():
    for folder in ('Materials','Textures','Models','Audio'):
        assets.make_directory(f'{ART}/{folder}')
    tex={}
    for name in ('Carrelage','Beton','Asphalte','Bois','Kraft'):
        item=import_file(SOURCE/f'T_{name}.png',f'{ART}/Textures',unreal.Texture2D)
        if item:tex[name]=item
    mats={name:make_material(name,definition,tex) for name,definition in LAYOUT['materials'].items()}
    models={}
    for name in ('SM_Bouteille','SM_Brique','SM_Conserve','SM_Panier','SM_CartonLivraison'):
        model=import_file(SOURCE/f'{name}.glb',f'{ART}/Models',unreal.StaticMesh)
        if model:models[name]=model
    sounds={}
    for file in sorted(AUDIO.glob('S_*.wav')):
        sound=import_file(file,f'{ART}/Audio',unreal.SoundWave)
        if sound:
            if file.stem=='S_Ambiance':
                try:
                    sound.set_editor_property('looping',True); save(sound)
                except Exception as exc: unreal.log_warning(f'Boucle audio non configurée : {exc}')
            sounds[file.stem]=sound
    return mats,{'models':list(models),'textures':list(tex),'materials':list(mats),'sounds':list(sounds)}

def native_block(item,mats,shapes):
    actor=spawn(unreal.StaticMeshActor,item['name'],item['at'],item['rotation'])
    if item['name'] in ('Dalle principale','Sol extérieur'):
        actor.set_editor_property('tags',[unreal.Name(GENERATED),unreal.Name('MarketPlacementFloor')])
    component=require(actor.get_component_by_class(unreal.StaticMeshComponent),'Composant StaticMesh absent')
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_static_mesh(shapes[item['shape']])
    component.set_material(0,mats[item['material']])
    component.set_collision_profile_name('BlockAll' if item['collision'] else 'NoCollision')
    actor.set_actor_scale3d(vec([x/100 for x in item['size']]))
    if item['material']=='Glass':component.set_cast_shadow(False)
    component.set_mobility(unreal.ComponentMobility.STATIC)
    return actor

LIGHTING_TAG='MarketV02LightingR1'
SUN_LUX=12.0
INTERIOR_SCALE=0.32
SKY_INTENSITY=0.65
FIXED_EV100=9.0

def apply_exposure(volume, store):
    volume.set_editor_property('unbound',True)
    settings=volume.get_editor_property('settings')
    for key,value in {
        'override_auto_exposure_min_brightness':True,
        'override_auto_exposure_max_brightness':True,
        'override_auto_exposure_bias':True,
        'override_bloom_intensity':True,
        'auto_exposure_min_brightness':FIXED_EV100,
        'auto_exposure_max_brightness':FIXED_EV100,
        'auto_exposure_bias':-2.5,
        'bloom_intensity':0.2
    }.items(): settings.set_editor_property(key,value)
    volume.set_editor_property('settings',settings)
    if store:
        apply_to_volume(volume)

def level_exposure():
    found=[a for a in actors.get_all_level_actors()
           if isinstance(a,unreal.PostProcessVolume) and tagged(a,LIGHTING_TAG)]
    require(len(found)<=1,'Plusieurs volumes MarketEmpire pour le même niveau')
    if found:
        return found[0]
    volume=spawn(unreal.PostProcessVolume,'Exposition boutique',(0,0,200))
    volume.set_editor_property('tags',[unreal.Name(GENERATED),unreal.Name(LIGHTING_TAG)])
    return volume

def light_setup(store):
    sun=spawn(unreal.DirectionalLight,'Soleil',(-950,0,650),(-38,32,0))
    c=require(sun.get_component_by_class(unreal.DirectionalLightComponent),'Soleil sans composant')
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_intensity(SUN_LUX)
    c.set_editor_property('atmosphere_sun_light',True)
    spawn(unreal.SkyAtmosphere,'Atmosphère',(0,0,0))
    sky=spawn(unreal.SkyLight,'Lumière du ciel',(0,0,450))
    c=require(sky.get_component_by_class(unreal.SkyLightComponent),'SkyLight sans composant')
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property('real_time_capture',True)
    c.set_intensity(SKY_INTENSITY)
    for i,light in enumerate(LAYOUT['lights']):
        actor=spawn(unreal.RectLight,f'Éclairage intérieur {i+1}',light['at'],(-90,0,0))
        c=require(actor.get_component_by_class(unreal.RectLightComponent),'Éclairage sans composant')
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_intensity(light['intensity']*INTERIOR_SCALE)
        c.set_source_width(light['width']); c.set_source_height(light['height'])
        c.set_attenuation_radius(light['radius'])
        c.set_light_color(unreal.LinearColor(1,.94,.85,1))

    apply_exposure(level_exposure(), store)

def native_sign(item):
    actor=spawn(unreal.TextRenderActor,f"Enseigne - {item['label']}",item['at'],item['rotation'])
    c=require(actor.get_component_by_class(unreal.TextRenderComponent),'Texte sans composant')
    c.set_text(item['label']); c.set_world_size(item['size'])
    c.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    c.set_vertical_alignment(unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    c.set_text_render_color(unreal.Color(*item['color'],255))

def tagged(actor,tag):
    return actor.actor_has_tag(unreal.Name(tag))

def validate_native(name):
    all_actors=actors.get_all_level_actors()
    fixtures=[a for a in all_actors if isinstance(a,unreal.MarketFixture)]
    starts=[a for a in all_actors if isinstance(a,unreal.PlayerStart) and tagged(a,READY)]
    doors=[a for a in all_actors if isinstance(a,unreal.MarketDoor)]
    require({entry["name"] for entry in LAYOUT["stations"]}.issubset({actor.get_actor_label() for actor in fixtures}) and len(starts)==1 and len(doors)==1,f'{name} : niveau incomplet ({len(fixtures)} stations, {len(starts)} départs, {len(doors)} entrées).')
    return len([a for a in all_actors if tagged(a,GENERATED)])

def create_native(name,mats,menu=False):
    path=f'{ROOT}/Maps/{name}'
    pending={}
    if PENDING.exists():pending=json.loads(PENDING.read_text(encoding='utf-8'))
    if assets.does_asset_exist(path):
        require(levels.load_level(path),f'Impossible de charger {path}')
        if any(tagged(a,READY) for a in actors.get_all_level_actors()):
            return validate_native(name),False
        if pending.get('path')!=path:
            raise RuntimeError(f'{path} existe sans marqueur de génération. Aucune modification effectuée.')
        all_actors=actors.get_all_level_actors()
        generated=[a for a in all_actors if tagged(a,GENERATED)]
        foreign=[a for a in all_actors if not tagged(a,GENERATED) and a.get_class().get_name() not in ('WorldSettings','Brush','LevelScriptActor','DefaultPhysicsVolume')]
        if foreign:raise RuntimeError(f'{path} contient du travail non généré. Aucune suppression effectuée.')
        for actor in generated:require(actors.destroy_actor(actor),'Nettoyage incomplet du niveau généré')
    else:
        PENDING.write_text(json.dumps({'path':path}),encoding='utf-8')
        require(levels.new_level(path,False),f'Impossible de créer {path}')
    shapes={name:require(assets.load_asset(f'/Engine/BasicShapes/{name}.{name}'),f'Primitive absente : {name}') for name in ('Cube','Cylinder','Sphere')}
    for item in LAYOUT['blocks']:native_block(item,mats,shapes)
    light_setup(store=not menu)
    spawn(unreal.MarketDoor,'Portes automatiques',LAYOUT['door'])
    for item in LAYOUT['signs']:native_sign(item)
    for item in LAYOUT['stations']:
        fixture=spawn(unreal.MarketFixture,item['name'],item['at'])
        fixture.modify()
        fixture.configure_station(item['kind'])
    start=spawn(unreal.PlayerStart,'Départ joueur',LAYOUT['menu_start' if menu else 'player_start'],(0,10 if menu else 0,0))
    start.set_editor_property('tags',[unreal.Name(GENERATED),unreal.Name(READY)])
    count=validate_native(name)
    require(levels.save_current_level(),f'Échec de sauvegarde du niveau {path}')
    if PENDING.exists():PENDING.unlink()
    return count,True

def bootstrap():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT], True)
    REPORT.parent.mkdir(parents=True,exist_ok=True)
    if REPORT.exists():REPORT.unlink()
    for folder in ('Maps','Data'):
        assets.make_directory(f'{ROOT}/{folder}')
    tuning_path=f'{ROOT}/Data/DA_MarketTuning'
    if not unreal.load_asset(tuning_path+ '.DA_MarketTuning'):
        factory=unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class',unreal.MarketTuning)
        asset=require(tools.create_asset('DA_MarketTuning',f'{ROOT}/Data',unreal.MarketTuning,factory),'Data Asset non créé')
        save(asset)
    boot_path=f'{ROOT}/Maps/Boot'
    if not unreal.load_asset(boot_path+ '.Boot'):
        require(levels.new_level(boot_path,False),'Boot non créé')
        spawn(unreal.PlayerStart,'Départ Boot',(0,0,100))
        require(levels.save_current_level(),'Boot non sauvegardé')
    mats,art=prepare_art()
    if "SM_Panier" in art["models"]: configure_basket()
    counts={}; created=[]
    for name,menu in (('MainMenuV02',True),('StoreV02',False)):
        count,was_created=create_native(name,mats,menu)
        counts[name]=count
        if was_created:created.append(name)
    maps=['Boot','MainMenuV02','StoreV02']
    for name in maps:require(assets.does_asset_exist(f'{ROOT}/Maps/{name}'),f'Carte absente : {name}')
    expected_sounds = json.loads((AUDIO / 'sample_rates_hz.json').read_text(encoding='utf-8'))
    missing_sounds = expected_sounds.keys() - set(art['sounds'])
    result={'status':'ok','version':'0.0.2','maps':maps,'created':created,'actor_counts':counts,'art':art,'data_asset':tuning_path,'missing_models':5-len(art['models']),'missing_sounds':len(missing_sounds)}
    REPORT.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.log(f'MARKET_BOOTSTRAP_V02_OK : {json.dumps(result,ensure_ascii=False)}')

def repair_lighting():
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT],True)
    evidence={}
    for material_name,texture_name in {'Floor':'Carrelage','FloorWarm':'Carrelage','Concrete':'Beton','Asphalt':'Asphalte','Wood':'Bois','Kraft':'Kraft'}.items():
        mat=require(assets.load_asset(f'{ART}/Materials/M_{material_name}'),material_name)
        node=mel.get_material_property_input_node(mat,unreal.MaterialProperty.MP_BASE_COLOR)
        if material_name in ('Floor','FloorWarm') and isinstance(node,unreal.MaterialExpressionMultiply):
            evidence[material_name]=f'T_{texture_name} (contraste appliqué)'; continue
        require(isinstance(node,unreal.MaterialExpressionTextureSample),f'{material_name}: échantillon de texture absent')
        texture=node.get_editor_property('texture')
        require(texture and texture.get_name()==f'T_{texture_name}',f'{material_name}: texture non raccordée')
        evidence[material_name]=texture.get_name()
        if material_name in ('Floor','FloorWarm'):
            mat.modify()
            floor_contrast(mat,node)
            require(not mel.recompile_material(mat),f'{material_name}: erreur de compilation')
            save(mat)
    basket_ok=configure_basket()
    results={}
    for name in ('MainMenuV02','StoreV02'):
        path=f'{ROOT}/Maps/{name}'
        require(levels.load_level(path),path)
        native=validate_native(name)
        generated=[a for a in actors.get_all_level_actors() if tagged(a,GENERATED)]
        sun=[a for a in generated if isinstance(a,unreal.DirectionalLight)]
        sky=[a for a in generated if isinstance(a,unreal.SkyLight)]
        rect=[a for a in generated if isinstance(a,unreal.RectLight)]
        require(len(sun)==len(sky)==1 and len(rect)==len(LAYOUT['lights']),f'Éclairage généré incomplet : {name}')
        for light in rect:
            pos=light.get_actor_location()
            planned=min(LAYOUT['lights'],key=lambda x:sum((v-w)**2 for v,w in zip(x['at'],[pos.x,pos.y,pos.z])))
            require(sum((v-w)**2 for v,w in zip(planned['at'],[pos.x,pos.y,pos.z]))<1,f'Luminaire non reconnu : {name}')
        sun[0].modify()
        c=sun[0].get_component_by_class(unreal.DirectionalLightComponent)
        c.modify()
        c.set_intensity(SUN_LUX)
        sky[0].modify()
        c=sky[0].get_component_by_class(unreal.SkyLightComponent)
        c.modify()
        c.set_intensity(SKY_INTENSITY)
        powers=[]
        for light in rect:
            pos=light.get_actor_location()
            planned=min(LAYOUT['lights'],key=lambda x:sum((v-w)**2 for v,w in zip(x['at'],[pos.x,pos.y,pos.z])))
            light.modify()
            c=light.get_component_by_class(unreal.RectLightComponent)
            c.modify()
            c.set_intensity(planned['intensity']*INTERIOR_SCALE)
            powers.append(c.get_editor_property('intensity'))
        volume=level_exposure()
        volume.modify()
        apply_exposure(volume, store=name == 'StoreV02')
        require(levels.save_current_level(),name)
        results[name]={'actors_before':native,'luminaires':powers,'EV100':FIXED_EV100,'bias':-2.5}
    proof={'status':'ok','sun_lux':SUN_LUX,'basket_uses_standard_mesh':basket_ok,'textures_base_color':evidence,'maps':results}
    (REPORT.parent/'MarketLightingRepair.json').write_text(json.dumps(proof,indent=2),encoding='utf-8')
    unreal.log(f'MARKET_LIGHTING_OK {proof}')

if __import__('os').environ.get('MARKET_REPAIR_LIGHTING')=='1':
    repair_lighting()
else:
    bootstrap()
