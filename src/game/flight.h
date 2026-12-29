#pragma once
#include <cstdint>

// what the game is doing with the player's plane
namespace flight {

constexpr uint32_t kPlayer = 0x84ABC1D8;

bool Flying();    // the player has the plane: not in a cutscene, shot down, paused or in the title's demo
bool InStage();   // from picking the plane on, paused included
bool InMenu();    // one is open, the pause menu among them
bool AtTitle();   // PRESS START and the demo and rankings around it

}  // namespace flight
