from pathlib import Path
import json
import os
import sys
import unreal as u

project = Path(u.Paths.project_dir()).resolve()
base = Path(__file__).resolve().parent
sys.path.insert(0, str(base))
import AfterRainTerrain
import AfterRainArt
import AfterRainSky

path = '/Game/MarketEmpire/Maps/StoreV02'
src = Path(os.environ.get('ME_AFTER_RAIN_SOURCE', project/'ArtDirection/source3d/AfterRain'))
report = Path(u.Paths.project_saved_dir()).resolve()/'AfterRainInstall.json'
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actor_sys = u.get_editor_subsystem(u.EditorActorSubsystem)

def fixture_signatures():
    values = {}
    for actor in actor_sys.get_all_level_actors():
        if isinstance(actor, (u.MarketFixture, u.MarketDoor, u.PlayerStart)) or actor.actor_has_tag(u.Name('MarketRecycleBin')):
            p = actor.get_actor_location()
            values[actor.get_name()] = (actor.get_class().get_name(), p.x, p.y, p.z)
    return values

if not levels.load_level(path):
    raise RuntimeError(f'Carte introuvable : {path}')
fixtures = fixture_signatures()
if not fixtures:
    raise RuntimeError('Aucune installation utile avant modification')
ground = AfterRainTerrain.install(src)
art = AfterRainArt.install(src)
sky = AfterRainSky.install()
if fixtures != fixture_signatures():
    raise RuntimeError("Position ou identit\u00e9 d'une installation utile modifi\u00e9e")
if not levels.save_current_level():
    raise RuntimeError('\u00c9chec de sauvegarde StoreV02')
result = {'map':path, 'terrain':ground, 'art':art, 'sky':sky, 'unchanged_fixtures':len(fixtures)}
report.parent.mkdir(parents=True, exist_ok=True)
report.write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding='utf-8')
u.log('MARKET_AFTER_RAIN_INSTALL_OK ' + str(report))
