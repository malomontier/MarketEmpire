"""Publishes a limited read-only view of the current Unreal Editor level for local MCP."""
import json
import os
import time
from pathlib import Path
import tempfile
import unreal as u

PROJECT = Path(u.Paths.project_dir()).resolve()
SAVED = Path(u.Paths.project_saved_dir()).resolve()
DEST = SAVED / "MarketEmpireMCP" / "scene.json"
CAP = 1500
PERIOD = 2.0
_next = 0.0
_last_warning = -120.0

def _point(v):
    return [round(float(v.x), 2), round(float(v.y), 2), round(float(v.z), 2)]

def _update(_dt):
    global _next, _last_warning
    now = time.monotonic()
    if now < _next:
        return
    _next = now + PERIOD
    temp = None
    try:
        editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
        world = editor.get_editor_world() if editor else None
        if not world or not world.get_path_name().startswith("/Game/"):
            return
        sys = u.get_editor_subsystem(u.EditorActorSubsystem)
        if not sys:
            return
        actors = sorted(sys.get_all_level_actors(), key=lambda a: a.get_path_name())
        rows = []
        for a in actors[:CAP]:
            try:
                rows.append(dict(label=a.get_actor_label()[:180], object=a.get_name()[:180],
                                 class_name=a.get_class().get_name()[:120], location_cm=_point(a.get_actor_location())))
            except Exception:
                continue
        data = dict(schema=1, project=PROJECT.name, level=world.get_path_name(),
                    source="unreal_editor", engine=u.SystemLibrary.get_engine_version(),
                    sampled_at=time.time(), actor_count=len(actors), actors=rows)
        packed = json.dumps(data, ensure_ascii=False, allow_nan=False, separators=(",", ":"))
        DEST.parent.mkdir(exist_ok=True, parents=True)
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=DEST.parent,
                                         prefix="snapshot-", suffix=".tmp", delete=False) as out:
            temp = out.name
            out.write(packed)
        os.replace(temp, DEST)
        temp = None
    except Exception as e:
        if now - _last_warning > 60:
            _last_warning = now
            u.log_warning("MarketEmpire MCP snapshot unavailable: " + type(e).__name__)
    finally:
        if temp:
            try: os.unlink(temp)
            except OSError: pass

if PROJECT.name == "MarketEmpire" and SAVED == PROJECT / "Saved":
    _handle = u.register_slate_post_tick_callback(_update)
