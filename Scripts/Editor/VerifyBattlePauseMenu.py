"""Verify native pause/resume in PIE and capture the menu without changing map assets."""
import json
from pathlib import Path
import time

import unreal


output = Path(unreal.Paths.project_dir()) / "output" / "pause-menu"
output.mkdir(parents=True, exist_ok=True)
editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
started = time.monotonic()
phase = 0
phase_started = started
paused_time = 0.0
handle = None


def finish(success, message):
    global phase, phase_started
    (output / "verification.json").write_text(json.dumps(
        {"success": success, "message": message}, ensure_ascii=False, indent=2), encoding="utf-8")
    unreal.log("PAUSE_MENU_VERIFIED: " + message) if success else unreal.log_error(message)
    editor.editor_request_end_play()
    phase = 4
    phase_started = time.monotonic()


def tick(_delta):
    global phase, phase_started, paused_time
    try:
        world = worlds.get_game_world()
        if phase == 4:
            if world is None or time.monotonic() - phase_started > 3:
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.SystemLibrary.quit_editor()
            return
        if time.monotonic() - started > 90:
            raise RuntimeError("Pause verification timed out")
        if world is None:
            return
        # The engine's internal Blueprint subsystem library is not exposed to Python.
        names = ["BattleHUDSubsystem"] + ["BattleHUDSubsystem_" + str(index) for index in range(16)]
        ui = next((candidate for name in names
                   if isinstance(candidate := unreal.find_object(world, name), unreal.BattleHUDSubsystem)), None)
        if ui is None:
            return
        if phase == 0:
            if time.monotonic() - started < 5:
                return
            ui.toggle_pause_menu()
            if not ui.is_pause_menu_open():
                return
            if not unreal.GameplayStatics.is_game_paused(world):
                raise RuntimeError("Opening the pause menu did not pause the game")
            paused_time = unreal.GameplayStatics.get_time_seconds(world)
            phase_started = time.monotonic()
            phase = 1
        elif phase == 1 and time.monotonic() - phase_started > 0.75:
            if abs(unreal.GameplayStatics.get_time_seconds(world) - paused_time) > 0.001:
                raise RuntimeError("Game time advanced while the pause menu was open")
            menus = unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.PauseMenu, False)
            if len(menus) != 1 or not menus[0].is_in_viewport():
                raise RuntimeError("Pause menu was not attached to the viewport")
            screenshot = (output / "pause-menu.png").as_posix()
            unreal.SystemLibrary.execute_console_command(world, "Shot SHOWUI filename=" + screenshot + " -nosuffix")
            phase_started = time.monotonic()
            phase = 2
        elif phase == 2 and time.monotonic() - phase_started > 0.5:
            if not ui.resume_game() or unreal.GameplayStatics.is_game_paused(world):
                raise RuntimeError("Resume did not clear the pause state")
            if ui.is_pause_menu_open():
                raise RuntimeError("Pause menu remained active after resume")
            paused_time = unreal.GameplayStatics.get_time_seconds(world)
            phase_started = time.monotonic()
            phase = 3
        elif phase == 3 and time.monotonic() - phase_started > 0.5:
            if unreal.GameplayStatics.get_time_seconds(world) <= paused_time:
                raise RuntimeError("Game time did not advance after resume")
            finish(True, "Pause freezes game time, menu is visible, resume restores game time")
    except Exception as error:
        finish(False, str(error))


handle = unreal.register_slate_post_tick_callback(tick)
editor.editor_request_begin_play()
