// The game aims at one point ahead of the plane: it draws the reticle there, locks on to what is around it on the
// screen and fires the gun at it. While the mouse is used that point goes under the pointer

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>

#include "app/app.h"
#include "app/panel.h"
#include "core/input.h"
#include "game/cursor.h"
#include "game/flight.h"
#include "game/menu_mouse.h"
#include "game/mouse_aim.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_82178FF0);  // moves a picture: the reticle, once the game has worked out where it is

namespace mouse_aim {

bool g_enabled = true;
bool g_follow = true;

namespace {

using kernel::R32;
using kernel::W32;

constexpr uint32_t kReticle = flight::kPlayer + 428;    // on the screen, from its top left
constexpr uint32_t kLockPoint = flight::kPlayer + 848;  // the same from its middle with y up, the missiles'
constexpr uint32_t kAimPoint = flight::kPlayer + 856;   // in the world, the gun's
constexpr uint32_t kScreenSize = 0x84AE337C;

constexpr uint32_t kCamera = 0x83C51B14;
constexpr uint32_t kCameraFocal = 44;
constexpr uint32_t kCameraView = 48;  // 3 rows of 4
constexpr uint32_t kCameraCentre = 352;

constexpr float kFullStick = 0.6f;     // of the way to the screen's edge
constexpr float kSwingSeconds = 0.3f;  // from side to side, quicker makes the plane roll

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

std::atomic<bool> g_used{false};
bool g_aiming = false;
Point g_pointer;  // -1 to 1 over the screen, y up
Point g_stick;
std::chrono::steady_clock::time_point g_last;

void SetFloat(uint32_t at, float value) { W32(at, std::bit_cast<uint32_t>(value)); }

float Towards(float now, float target, float step) { return now + std::clamp(target - now, -step, step); }

// the player's own pointer starts from the middle
void NewStage(bool in_stage, const RECT& frame) {
    static bool was = false;
    if (in_stage && !was) {
        g_used = false;
        g_stick = {};
        cursor::MoveTo((frame.left + frame.right) / 2, (frame.top + frame.bottom) / 2);
    }
    was = in_stage;
}

}  // namespace

void Moved() { g_used = true; }

void StopUsing() { g_used = false; }

void Update() {
    auto now = std::chrono::steady_clock::now();
    float seconds = std::min(std::chrono::duration<float>(now - g_last).count(), 0.05f);
    g_last = now;
    RECT frame{};
    bool in_stage = GetForegroundWindow() == app::Window() && !app::panel::IsOpen() && flight::InStage() &&
                    !flight::InMenu() && !menu_mouse::Pointing();
    bool ours = in_stage && g_enabled && input::KeyboardPort() >= 0 && cursor::Frame(frame);
    if (ours && flight::Flying()) NewStage(true, frame);
    else if (!flight::InStage()) NewStage(false, frame);
    g_aiming = ours && flight::Flying() && g_used;
    cursor::InStage(in_stage, ours ? &frame : nullptr);
    if (!g_aiming) {
        g_stick = {};
        return;
    }
    POINT at{};
    GetCursorPos(&at);
    g_pointer.x = std::clamp(2.0f * float(at.x - frame.left) / float(frame.right - frame.left) - 1.0f, -1.0f, 1.0f);
    g_pointer.y = std::clamp(1.0f - 2.0f * float(at.y - frame.top) / float(frame.bottom - frame.top), -1.0f, 1.0f);
    float step = seconds * 2.0f / kSwingSeconds;
    g_stick.x = Towards(g_stick.x, std::clamp(g_pointer.x / kFullStick, -1.0f, 1.0f), step);
    g_stick.y = Towards(g_stick.y, std::clamp(g_pointer.y / kFullStick, -1.0f, 1.0f), step);
}

bool Steer(bool climb, float& to) {
    if (!g_aiming || !g_follow) return false;
    to = climb ? g_stick.y : g_stick.x;
    return true;
}

// the point stays as far from the camera as the game had it
void Place() {
    uint32_t camera = R32(kCamera);
    auto view = [&](uint32_t row, uint32_t column) { return GF(camera + kCameraView + row * 16 + column * 4); };
    float depth = view(2, 3);
    for (uint32_t axis = 0; axis < 3; axis++) depth += view(2, axis) * GF(kAimPoint + axis * 4);
    if (depth >= 0.0f) return;
    float half_w = GF(kScreenSize) / 2;
    float half_h = GF(kScreenSize + 4) / 2;
    float x = g_pointer.x * half_w;
    float y = g_pointer.y * half_h;
    float scale = -depth / GF(camera + kCameraFocal);
    float seen[3] = {(x - GF(camera + kCameraCentre)) * scale, (y - GF(camera + kCameraCentre + 4)) * scale, depth};
    for (uint32_t axis = 0; axis < 3; axis++) {
        float sum = 0.0f;
        for (uint32_t row = 0; row < 3; row++) sum += view(row, axis) * (seen[row] - view(row, 3));
        SetFloat(kAimPoint + axis * 4, sum);
    }
    SetFloat(kLockPoint, x);
    SetFloat(kLockPoint + 4, y);
    SetFloat(kReticle, half_w + x);
    SetFloat(kReticle + 4, half_h - y);
}

}  // namespace mouse_aim

PPC_FUNC(sub_82178FF0) {
    if (uint32_t(ctx.r[4]) == mouse_aim::kReticle && mouse_aim::g_aiming) mouse_aim::Place();
    menu_mouse::PictureMoved(uint32_t(ctx.lr), uint32_t(ctx.r[3]), uint32_t(ctx.r[4]));
    __imp__sub_82178FF0(ctx, base);
}
