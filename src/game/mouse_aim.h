#pragma once

// the reticle on the mouse's pointer
namespace mouse_aim {

extern bool g_enabled;  // in settings.toml
extern bool g_follow;   // the plane flies towards the pointer too

void Update();                      // guest thread, each frame
void Moved();                       // window thread: the player moved the mouse
void StopUsing();                   // the controller's stick took over
bool Steer(bool climb, float& to);  // that axis of the stick for the plane to follow, false to leave it

}  // namespace mouse_aim
