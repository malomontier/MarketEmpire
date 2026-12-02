import math


POST_PROCESS_SETTINGS = {
    'motion_blur_amount': 0.0,
    'motion_blur_max': 0.0,
    'scene_fringe_intensity': 0.0,
    'film_grain_intensity': 0.0,
    'lumen_final_gather_quality': 4.0,
    'lumen_scene_lighting_quality': 2.0,
    'lumen_scene_detail': 2.0,
    'lumen_front_layer_translucency_reflections': True,
    'lumen_reflection_quality': 4.0,
    'lumen_max_reflection_bounces': 1,
    'lumen_max_refraction_bounces': 1,
    'lumen_max_roughness_to_trace_reflections': 0.18,
}


def apply_to_volume(volume):
    settings = volume.get_editor_property('settings')
    overrides = {'override_' + name: True for name in POST_PROCESS_SETTINGS}
    changes = {name: value for name, value in (overrides | POST_PROCESS_SETTINGS).items()
               if not math.isclose(settings.get_editor_property(name), value, abs_tol=1e-6)}
    unbound = volume.get_editor_property('unbound')
    if unbound and not changes:
        return False

    volume.modify()
    if not unbound:
        volume.set_editor_property('unbound', True)
    if changes:
        for name, value in changes.items():
            settings.set_editor_property(name, value)
        volume.set_editor_property('settings', settings)
    return True


def apply_to_exterior_light(light):
    import unreal

    desired = {'allow_mega_lights': False, 'cast_raytraced_shadow': unreal.CastRayTracedShadow.DISABLED}
    changes = {key: value for key, value in desired.items() if light.get_editor_property(key) != value}
    if changes:
        light.modify()
        for key, value in changes.items():
            light.set_editor_property(key, value)
    return bool(changes)
