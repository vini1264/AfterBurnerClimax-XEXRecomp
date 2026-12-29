#pragma once
#include <cstdint>

// the mouse in the game's own menus: pointing picks a row, a click presses the button it stands for
namespace menu_mouse {

void Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp);  // window thread
void Update();                                          // guest thread, each frame before the controllers are read
uint16_t Buttons();                                     // what a click holds now
bool Pointing();  // a screen in a stage that takes the pointer: the aircraft, CONTINUE?, the initials
void Press(uint16_t button);

// for a screen that answers the mouse itself, to ask for each frame
struct Mouse {
    bool on = false;
    float x = 0;  // of 1280 by 720
    float y = 0;
    bool moved = false;
    bool clicked = false;
    bool back = false;  // the right button
    int wheel = 0;        // notches, up is positive
};
Mouse Take();
void PictureMoved(uint32_t from, uint32_t picture, uint32_t to);

}  // namespace menu_mouse
