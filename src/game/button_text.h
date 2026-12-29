#pragma once
#include <cstdint>
#include <string>

struct PPCContext;

// the controller's buttons in the game's texts, as the keyboard's or the mouse's when they are in use
namespace button_text {

std::string Shown(const std::string& text);  // "[Esc]:Back" for "(B):Back"
bool WritePressStart(PPCContext& ctx, uint8_t* base, uint32_t picture);  // in its place, false for a controller

}  // namespace button_text
