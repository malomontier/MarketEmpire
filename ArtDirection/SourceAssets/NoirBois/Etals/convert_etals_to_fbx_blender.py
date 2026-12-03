import bpy, os
base_dir = os.path.dirname(os.path.abspath(__file__))
for name in ["SM_Gondole_Rayon_120cm", "SM_Frigo_Vitrine_Boissons", "SM_Etal_Bois_FruitsLegumes", "SM_Palette_Europe_Promo"]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.obj_import(filepath=os.path.join(base_dir, f"{name}.obj"), forward_axis='X', up_axis='Z')
    bpy.ops.export_scene.fbx(filepath=os.path.join(base_dir, f"{name}.fbx"), use_selection=False, global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL', axis_forward='X', axis_up='Z', mesh_smooth_type='FACE', use_tspace=True)
