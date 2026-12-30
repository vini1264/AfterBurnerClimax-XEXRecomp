#include "app/app.h"
#include "app/panel.h"
#include "core/input.h"
#include "game/cursor.h"
#include "game/keyboard.h"
#include "game/menu_mouse.h"
#include "game/mouse_aim.h"
#include "game/skip_intro.h"
#include "game_names.h"

namespace {

void Init() {
    keyboard::AddTab();
    skip_intro::AddRow();
}

void Pad(int port, input::Pad& pad) {
    cursor::Pad(port, pad);
    keyboard::Pad(port, pad);
    app::panel::Pad(port, pad);
}

bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    if (cursor::Message(msg, wp, lp)) {
        *result = 1;
        return true;
    }
    if (!keyboard::Message(msg, wp, lp)) {
        menu_mouse::Message(hwnd, msg, wp, lp);
        return app::panel::Message(hwnd, msg, wp, lp, result);
    }
    *result = 0;
    return true;
}

}  // namespace

// what the runtime asks of the game; strings must be set, hooks may stay null
// GAME_TITLE, GAME_EXE and GAME_XEX come from config/game.toml, L"" makes them wide
const app::GameInfo app::kGame = {
    .title = L"" GAME_TITLE " - XEX Recomp",        // window and splash
    .short_title = L"" GAME_TITLE " - XEX Recomp",  // message boxes
    .name = L"" GAME_EXE,                 // window classes, crash dumps, handover event
    .log = GAME_EXE,                      // log file prefix
    .settings = "settings.toml",          // settings file beside the exe
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), its Xbox Live Arcade package, or " GAME_XEX
               " with its folders beside it.",
    .images = {{GAME_XEX, GAME_EXE}},     // each recompiled xex and its exe, for title launches
    .options = {{"skip_intro", &skip_intro::g_enabled},
                {"mouse_aim", &mouse_aim::g_enabled},
                {"plane_follows_mouse", &mouse_aim::g_follow}},  // game settings kept in the settings file
    .load = keyboard::Load,               // reads more from the settings file's toml::table
    .save = keyboard::Save,               // writes more into it
    .init = Init,                         // after the settings load, before the window and boot
    .loaded = nullptr,                    // image in memory, before its entry point runs
    .window = nullptr,                    // the game window is up
    .message = Message,                   // window messages first; true takes one
    .ui = app::panel::Draw,               // ImGui drawing each frame, the settings panel on F10
    .pad = Pad,                           // changes a polled pad
    .rumble = nullptr,                    // changes a rumble before it is set
    .achievements = app::panel::ShowAchievements,  // the list the game asks the console for
    .sign_in = app::panel::ShowSignIn,    // asks for a profile name when the game wants one signed in
    .message_box = app::panel::ShowMessageBox,  // the questions it asks through the console
    .type_text = app::panel::ShowKeyboard,      // the text it asks for
    .font = nullptr,                      // reads a .ttf from the game's files for the F10 panel
    .picture_font = nullptr,              // or its letters as a picture
    .compiler_colours = {},               // first start compiler window, 0xFFRRGGBB as the F10 menu; 0 the default
    .shader_files = {"media\\x360\\shader_hlsl.farc"},  // the console's shaders in it are built ahead
    .title_frame_rate = true,             // 60 fps is its own; the SDK's test for more froze the game for 0.2 s
    .keyboard = true,                     // src feeds it the keyboard and mouse, INPUT DEVICES offers them
};
