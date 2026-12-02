"""Applique le profil de StoreV02 et les mipmaps des impressions des six archives livrées."""
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(unreal.Paths.project_dir()).resolve() / 'Scripts'))
from StoreRenderProfile import apply_to_exterior_light, apply_to_volume


MAP = '/Game/MarketEmpire/Maps/StoreV02'
ART = '/Game/MarketEmpire/Art/Reassort/'
PRINTS = (
    'T_ME_EauSourceV2_Label', 'T_ME_EauSourcePack_BottleLabel', 'T_ME_EauSourcePack_Film',
    'T_Archive_Cola_Imprime', 'T_Archive_Orange_Imprime', 'T_Archive_CitronVert_Imprime',
    'T_Archive_ThePeche_Imprime', 'T_Archive_EauMinerale_Imprime', 'T_Archive_MineralePack_Film',
    'T_Archive_Carton_Kraft', 'T_Archive_Carton_Imprime', 'T_ME_Benne_Cartons_BaseColor',
)


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(MAP)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    volumes = [a for a in actors if isinstance(a, unreal.PostProcessVolume) and a.get_editor_property('unbound')]
    if len(volumes) != 1:
        raise RuntimeError(f'{MAP} contient {len(volumes)} volumes de post-traitement globaux')
    exterior_tags = ('MarketRecycleFill', 'ME_AfterRainArt_Porche',
                     'ME_AfterRainArt_Rue', 'ME_AfterRainArt_RetourRue')
    lights = [a.get_component_by_class(unreal.RectLightComponent) for a in actors
              if any(a.actor_has_tag(tag) for tag in exterior_tags)]
    if not lights or any(light is None for light in lights):
        raise RuntimeError('Éclairage rectangulaire du point de tri introuvable')
    textures = [unreal.EditorAssetLibrary.load_asset(ART + name) for name in PRINTS]
    for name, texture in zip(PRINTS, textures):
        if not isinstance(texture, unreal.Texture2D) or not texture.get_editor_property('srgb'):
            raise RuntimeError(f'Texture couleur attendue pour {name}')

    changed = 0
    sharpen = unreal.TextureMipGenSettings.TMGS_SHARPEN4
    for texture in textures:
        if texture.get_editor_property('mip_gen_settings') != sharpen:
            texture.set_editor_property('mip_gen_settings', sharpen)
            if not unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False):
                raise RuntimeError(texture.get_path_name())
            changed += 1
    volume_changed = apply_to_volume(volumes[0])
    changed_lights = sum(apply_to_exterior_light(light) for light in lights)
    if (volume_changed or changed_lights) and not levels.save_current_level():
        raise RuntimeError(f'Échec d’enregistrement de {MAP}')
    unreal.log(f'MARKET_ULTRA_OK prints={len(textures)} changed={changed} volume_changed={volume_changed} changed_lights={changed_lights}')


if __name__ == '__main__':
    main()
