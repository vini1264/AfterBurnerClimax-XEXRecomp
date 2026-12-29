#include "game/cursor.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>

#include "app/app.h"
#include "core/input.h"
#include "game/mouse_aim.h"

namespace cursor {

namespace {

constexpr int kStickFar = 0x4000;  // half way out
constexpr int kTriggerFar = 0x40;
constexpr int kNudge = 4;  // pixels; a controller rumbling on the desk moves the mouse

std::atomic<bool> g_hidden{false};  // a controller is used
std::atomic<bool> g_in_stage{false};
std::atomic<LPARAM> g_rest{0};      // where the mouse was left, in the window
std::atomic<uint32_t> g_held[app::kPorts];
std::atomic<Device> g_used{Device::Keyboard};

// Windows only asks for the cursor once the mouse moves
void Refresh() {
    HWND hwnd = static_cast<HWND>(app::Window());
    PostMessageW(hwnd, WM_SETCURSOR, WPARAM(hwnd), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
}

void Hide(bool hide) {
    if (g_hidden.exchange(hide) != hide) Refresh();
}

uint32_t Held(const input::Pad& pad) {
    auto far_out = [](int x, int y) { return std::max(std::abs(x), std::abs(y)) >= kStickFar; };
    return pad.buttons | uint32_t(pad.left_trigger >= kTriggerFar) << 16 |
           uint32_t(pad.right_trigger >= kTriggerFar) << 17 | uint32_t(far_out(pad.lx, pad.ly)) << 18 |
           uint32_t(far_out(pad.rx, pad.ry)) << 19;
}

}  // namespace

void Pad(int port, const input::Pad& pad) {
    uint32_t held = Held(pad);
    // only what is newly pressed, or a held trigger would fight the mouse over the cursor
    bool pressed = held & ~g_held[port].exchange(held);
    if (!pressed || GetForegroundWindow() != app::Window()) return;
    Hide(true);
    if (port == input::KeyboardPort()) g_used = Device::Controller;
}

Device Used() {
    static const bool plugged_in = [] {
        if (input::AnyConnected() && g_used == Device::Keyboard) g_used = Device::Controller;
        return true;
    }();
    (void)plugged_in;
    return input::KeyboardPort() < 0 ? Device::Controller : g_used.load();
}

void InStage(bool in_stage, const RECT* keep) {
    static bool held = false;
    if (keep) ClipCursor(keep);  // Windows lets go of it by itself on a change of window
    else if (held) ClipCursor(nullptr);
    held = keep != nullptr;
    if (g_in_stage.exchange(in_stage) != in_stage) Refresh();
}

bool Frame(RECT& out) {
    HWND hwnd = static_cast<HWND>(app::Window());
    RECT client{};
    POINT corner{};
    if (!GetClientRect(hwnd, &client) || !ClientToScreen(hwnd, &corner)) return false;
    float w = float(client.right);
    float h = float(client.bottom);
    if (w < 1 || h < 1) return false;
    float frame_w = std::min(w, h * app::FrameAspect());
    float frame_h = frame_w / app::FrameAspect();
    out.left = corner.x + LONG((w - frame_w) / 2);
    out.top = corner.y + LONG((h - frame_h) / 2);
    out.right = out.left + LONG(frame_w);
    out.bottom = out.top + LONG(frame_h);
    return out.right > out.left && out.bottom > out.top;
}

void MoveTo(int x, int y) {
    POINT at{x, y};
    ScreenToClient(static_cast<HWND>(app::Window()), &at);
    g_rest = MAKELPARAM(at.x, at.y);
    SetCursorPos(x, y);
}

bool Message(uint32_t msg, uintptr_t, intptr_t lp) {
    switch (msg) {
        case WM_MOUSEMOVE: {
            int x = int16_t(lp);
            int y = int16_t(lp >> 16);
            LPARAM rest = g_rest;
            if (std::abs(x - int16_t(rest)) + std::abs(y - int16_t(rest >> 16)) <= kNudge) break;
            g_rest = lp;
            Hide(false);
            g_used = Device::Mouse;
            mouse_aim::Moved();
            break;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_MOUSEWHEEL:
            Hide(false);
            g_used = Device::Mouse;
            break;
        case WM_KEYDOWN: g_used = Device::Keyboard; break;
        case WM_KILLFOCUS:
            ClipCursor(nullptr);
            Hide(false);
            break;
        case WM_SETCURSOR:
            if (LOWORD(lp) != HTCLIENT) break;
            // the window's class has no cursor for Windows to put back
            SetCursor(g_hidden || g_in_stage ? nullptr : LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));  // IDC_ARROW
            return true;
    }
    return false;
}

}  // namespace cursor
