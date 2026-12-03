"""Met à jour les matériaux des boissons et le volume de rendu du magasin."""
from pathlib import Path
import sys

import unreal as u

sys.path.insert(0, str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Scripts'))
from ArchiveOptics import apply, check
from ShelfOptics import build
from StoreRenderProfile import apply_to_volume


def main():
    level = u.get_editor_subsystem(u.LevelEditorSubsystem)
    store = '/Game/MarketEmpire/Maps/StoreV02'
    check(level.load_level(store), store)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
    volumes = [a for a in actors if isinstance(a, u.PostProcessVolume) and a.get_editor_property('unbound')]
    check(len(volumes) == 1, 'Volume global de StoreV02')
    panels = [a.get_component_by_class(u.RectLightComponent) for a in actors if isinstance(a, u.RectLight)]
    skies = [a.get_component_by_class(u.SkyLightComponent) for a in actors if isinstance(a, u.SkyLight)]
    check(len(panels) >= 2 and any(c.get_editor_property('real_time_capture') for c in skies), 'Éclairage StoreV02')
    apply()
    build()
    if apply_to_volume(volumes[0]):
        check(level.save_current_level(), store)
    u.log('ME_LOOK_APPLIED')


if __name__ == '__main__':
    main()
