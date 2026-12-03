"""Démarre une recette isolée sélectionnée par -MarketPlayTest."""
import time

import unreal


level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
started_at = time.monotonic()
requested = False
scenarios = {
    "logistique": "Market.QA.Logistique",
    "terminalux": "Market.QA.TerminalUX",
    "terminaluxlevel2": "Market.QA.TerminalUX Level2",
    "furniture": "Market.QA.Furniture",
    "clients": "Market.QA.CustomerFlow",
    "vente": "Market.QA.Reassort",
}
arguments = unreal.SystemLibrary.get_command_line().lower().split()
selection = next((arg.partition("=")[2] for arg in arguments if arg.startswith("-marketplaytest=")), "logistique")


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
        unreal.SystemLibrary.execute_console_command(world, scenarios[selection], controller)


if selection not in scenarios:
    unreal.log_error(f"Recette PIE inconnue : {selection}")
elif selection == "vente" and not {"-marketsaleqa", "-marketterminalqa"}.issubset(arguments):
    unreal.log_error("MARKET_SALE_QA_FAIL vente requiert -MarketSaleQA -MarketTerminalQA")
elif "ReassortQA" in unreal.Paths.project_saved_dir() and "-marketreassortqa" in arguments:
    handle = unreal.register_slate_post_tick_callback(start_logistics)
else:
    unreal.log_error("MARKET_LOGISTIQUE_FAIL utiliser une sauvegarde de recette isolée")
