#pragma once
#include <cstdint>

struct tagRECT;

namespace input {
struct Pad;
}

// the mouse cursor over the window: gone in a stage, and in the menus while a controller is used
namespace cursor {

void Pad(int port, const input::Pad& pad);
bool Message(uint32_t msg, uintptr_t wp, intptr_t lp);  // window thread, true takes WM_SETCURSOR
void InStage(bool in_stage, const tagRECT* keep);  // guest thread, each frame: kept inside that, null to let go of it
enum class Device { Controller, Keyboard, Mouse };
Device Used();  // the last one player 1 touched

bool Frame(tagRECT& out);         // the game's picture in the window, in the desktop's pixels
void MoveTo(int x, int y);       // on the desktop, not taken for the player's

}  // namespace cursor
