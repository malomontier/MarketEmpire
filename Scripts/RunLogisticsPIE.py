"""Démarre la recette logistique dans une session Play In Editor isolée."""
import time

import unreal


level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
started_at = time.monotonic()
requested = False


def start_logistics(_delta):
    global requested
    if time.monotonic() - started_at > 120:
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log_error("MARKET_LOGISTIQUE_FAIL démarrage PIE expiré")
        return
    if not requested:
        if not level.is_in_play_in_editor():
            level.editor_request_begin_play()
        requested = True
        return
    world = editor.get_game_world()
    if not world or not world.get_name().endswith("StoreV02"):
        return
    controller = unreal.GameplayStatics.get_player_controller(world, 0)
    if controller and unreal.GameplayStatics.get_player_pawn(world, 0):
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.execute_console_command(world, "Market.QA.Logistique", controller)


if "ReassortQA" in unreal.Paths.project_saved_dir() and "-MarketReassortQA" in unreal.SystemLibrary.get_command_line():
    handle = unreal.register_slate_post_tick_callback(start_logistics)
else:
    unreal.log_error("MARKET_LOGISTIQUE_FAIL utiliser une sauvegarde de recette isolée")
