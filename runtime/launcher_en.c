/* English texts of the launcher window (launcher.h). */
#include "launcher.h"

const char *const launcher_en[T_COUNT] = {
    [T_SUBTITLE] = "for The Settlers IV Gold Edition",
    [T_QUIT] = "Quit",
    [T_BACK] = "Back",
    [T_NEXT] = "Next",
    [T_OK] = "OK",
    [T_ERROR] = "Error",
    [T_WELCOME_TITLE] = "Welcome",
    [T_WELCOME_TEXT] = "ReSettlered IV runs The Settlers IV Gold Edition as a native "
        "program on this computer. The game is not included. You need your own copy, "
        "the Gold Edition from GOG.",
    [T_WELCOME_FOLDER] = "Choose the folder The Settlers IV is installed in (the one "
        "with the folder Exe in it). The game stays there and is only read. Saved "
        "games and settings go to ReSettlered IV's data folder.",
    [T_CHOOSE_FOLDER] = "Choose game folder…",
    [T_NO_GAME] = "%s holds no Settlers IV: Exe/S4_Main.exe is missing.",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "The game is translated into code for this computer. This takes "
        "a few seconds and happens again when ReSettlered IV or the game changes.",
    [T_TRANSLATE_FAILED] = "The game could not be translated.",
    [T_HOT_TITLE] = "Optimizing the game",
    [T_HOT_TEXT] = "GCC is optimizing the translated game: %d of %d.",
    [T_HOT_FAILED] = "The faster code could not be built. The game runs, only slower.",
    [T_TRANSLATED] = "The game has been translated again.",
    [T_PLAY] = "Play",
    [T_SETTINGS] = "Settings",
    [T_PATCHES] = "Patches",
    [T_TOOLS] = "Tools",
    [T_GAME_AT] = "Game folder: %s",
    [T_GAME_FAILED] = "The game stopped with an error.",
    [T_GAME_CRASHED] = "The game ended unexpectedly (code %d).",
    [T_SEE_LOG] = "The log has the details.",
    [T_SETTINGS_TEXT] = "Settings apply from the next start of the game.",
    [T_SET_LANGUAGE] = "Language: English",
    [T_SET_RENDERER] = "Drawing: %s",
    [T_RENDER_GPU] = "graphics card",
    [T_RENDER_SOFTWARE] = "software",
    [T_SET_LOG] = "Log: %s",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DETAILED] = "detailed",
    [T_LOG_EVERYTHING] = "everything",
    [T_PATCHES_TEXT] = "Small changes to the game, each of which can be switched off. "
        "Switched off, the game behaves as the original. They apply from the next start "
        "of the game.",
    [T_GROUP_COMFORT] = "Comfort",
    [T_PATCH_DRAG_SCROLL] = "Dragging with the right button",
    [T_PATCH_DRAG_SCROLL_HINT] = "Also with scrolling at the screen border on. The "
        "original turns dragging off in fullscreen then.",
    [T_PATCH_DRAG_BOARD] = "Grab the map",
    [T_PATCH_DRAG_BOARD_HINT] = "The right button grabs the map as in ReSettlered II: "
        "the map follows the pointer, and the pointer stays free.",
    [T_PATCH_SKIP_INTRO] = "Skip intro",
    [T_PATCH_SKIP_INTRO_HINT] = "No Ubisoft or Blue Byte logo and no opening cinematic: "
        "the game starts in the main menu.",
    [T_PATCH_NO_RENDER_MIX] = "Objects in hardware with the landscape",
    [T_PATCH_NO_RENDER_MIX_HINT] = "When the landscape runs in hardware, the objects do too. "
        "Mixed, the game stutters badly because every frame is read back from the card.",
    [T_PATCH_MODERN_DISPLAY] = "Resolution and graphics settings",
    [T_PATCH_MODERN_DISPLAY_HINT] = "The in-game graphics panel offers every resolution of the monitor, "
        "fullscreen, borderless or window, and graphics card or software. Off: as the original.",
    [T_TOOLS_TEXT] = "The game folder, the translation and ReSettlered IV's folders.",
    [T_CHANGE_FOLDER] = "Choose another game folder…",
    [T_RETRANSLATE] = "Translate again",
    [T_OPEN_SAVES] = "Open saved games",
    [T_OPEN_DATA] = "Open data folder",
    [T_OPEN_LOG] = "Open log",
    [T_OPEN_LOG_SHORT] = "Open log",
    [T_LANGUAGE_TITLE] = "Language",
    [T_SET_GAME_LANGUAGE] = "Game language: %s",
    [T_GAME_LANGUAGE_TITLE] = "Game language",
    [T_AS_INSTALLED] = "As installed: %s",
};
