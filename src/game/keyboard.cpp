// The keyboard and the mouse's buttons: the plane's controls go in where the game asks for its actions, past the
// controller type picked in its settings, and the menus' as a controller's buttons

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <bitset>
#include <chrono>
#include <cmath>
#include <mutex>

#include "app/app.h"
#include "app/panel.h"
#include "core/input.h"
#include "game/flight.h"
#include "game/keyboard.h"
#include "game/menu_mouse.h"
#include "game/mouse_aim.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_82237920);  // reads the controllers, each frame
PPC_EXTERN_FUNC(__imp__sub_822073F8);  // moves a player's plane
PPC_EXTERN_FUNC(__imp__sub_82237340);  // is a player's action on
PPC_EXTERN_FUNC(__imp__sub_822373D0);  // a player's axis, -1 to 1

namespace {

constexpr uint32_t kGameState = 0x84781BB4;
constexpr uint32_t kDemo = 4;
constexpr uint32_t kDemoRanking = 5;
constexpr uint32_t kStage = 7;
constexpr uint32_t kPressStart = 13;
constexpr uint32_t kCredits = 14;
constexpr uint32_t kTasks = 0x825B4D8C;
constexpr uint32_t kMainMenu = 0x825B3214;
constexpr uint32_t kPause = 0x825B408C;      // there all through a stage
constexpr uint32_t kPauseMenu = 0x825B40EC;

// the player's plane
constexpr uint32_t kFlags = 80;
constexpr uint32_t kControlled = 0x80000000;
constexpr uint32_t kDoing = 440;
constexpr uint32_t kInTheAir = 2;
constexpr uint32_t kHit = 3;

// actions 0 to 5: the gun, missiles and Climax Mode, each newly pressed and then held
constexpr uint32_t kActions = 3;
// axes
constexpr uint32_t kSide = 6;
constexpr uint32_t kClimb = 7;
constexpr uint32_t kThrottle = 8;  // -1 is full speed

constexpr float kTiltSeconds = 0.12f;  // from straight to full
constexpr float kStickMoved = 0.3f;

uint32_t g_frame = 0;
uint32_t g_flown = 0;  // the last frame the plane moved

struct Held {
    uint32_t actions = 0;
    uint32_t pressed = 0;
    float side = 0.0f;
    float climb = 0.0f;
    float throttle = 0.0f;
    bool enter = false;
    bool entered = false;  // newly
};
Held g_held;

uint32_t State() { return kernel::R32(kGameState); }

// the menus on the screen; 0 asks for any
bool MenuOpen(uint32_t menu) {
    uint32_t tasks = kernel::R32(kTasks);
    uint32_t list = tasks ? kernel::R32(tasks + 16) : 0;
    if (!list) return false;
    for (uint32_t at = kernel::R32(list); at && at != list; at = kernel::R32(at)) {
        uint32_t task = kernel::R32(at + 8);
        if (menu ? task == menu : task != kPause) return true;
    }
    return false;
}

}  // namespace

namespace flight {

bool InStage() { return State() == kStage; }
bool InMenu() { return MenuOpen(0); }
bool Flying() {
    uint32_t doing = kernel::R32(kPlayer + kDoing);
    return InStage() && g_flown && g_frame - g_flown <= 1 && (doing == kInTheAir || doing == kHit) &&
           (kernel::R32(kPlayer + kFlags) & kControlled);
}
bool AtTitle() {
    uint32_t state = State();
    return (state == kDemo || state == kDemoRanking || state == kPressStart || state == kCredits) &&
           !MenuOpen(kMainMenu);  // the demo goes on behind it
}

}  // namespace flight

namespace keyboard {

namespace {

enum class Mode { Title, Menu, Pause, Stage, Flight };  // Stage: what comes between flying, no menu

std::mutex g_lock;
Mode g_mode = Mode::Menu;
std::bitset<256> g_stale[2];  // by layout, held since before the mode changed
std::chrono::steady_clock::time_point g_last;

bool Down(int vk) {
    if ((vk == VK_LBUTTON || vk == VK_RBUTTON) && GetSystemMetrics(SM_SWAPBUTTON)) vk ^= VK_LBUTTON | VK_RBUTTON;
    return GetAsyncKeyState(vk) & 0x8000;
}

// Alt+Enter, Alt+Tab and Alt+F4 are not the game's
bool Listening() {
    return input::KeyboardPort() >= 0 && GetForegroundWindow() == app::Window() && !Down(VK_MENU) &&
           !app::panel::IsOpen();
}

Mode CurrentMode() {
    if (flight::Flying()) return Mode::Flight;
    if (flight::InStage()) return flight::InMenu() ? Mode::Pause : Mode::Stage;
    return flight::AtTitle() ? Mode::Title : Mode::Menu;
}

// under g_lock, false while no key counts
bool Ready() {
    Mode mode = CurrentMode();
    bool listening = Listening() && !Capturing();
    // a key does nothing until it is let go, but one held in flight goes on after a cutscene
    auto stage = [](Mode m) { return m == Mode::Stage || m == Mode::Flight; };
    if (mode != g_mode || !listening) g_stale[size_t(Layout::Menu)].set();
    if (!stage(mode) || !stage(g_mode) || !listening) g_stale[size_t(Layout::Flight)].set();
    g_mode = mode;
    return listening;
}

bool ActionHeld(size_t action) {
    bool held = false;
    std::bitset<256>& stale = g_stale[size_t(Actions()[action].layout)];
    for (int slot = 0; slot < kSlots; slot++) {
        uint8_t vk = Key(action, slot);
        if (!vk) continue;
        if (!Down(vk)) stale.reset(vk);
        else held |= !stale[vk];
    }
    return held;
}

float Tilt(float now, float target, float seconds) {
    if (now * target < 0.0f) now = 0.0f;
    float step = seconds / kTiltSeconds;
    return now + std::clamp(target - now, -step, step);
}

void ReadFlight() {
    auto now = std::chrono::steady_clock::now();
    float seconds = std::min(std::chrono::duration<float>(now - g_last).count(), 0.05f);
    g_last = now;
    std::lock_guard lock(g_lock);
    Held was = g_held;
    g_held = {};
    if (!Ready() || g_mode != Mode::Flight) return;
    float side = 0.0f;
    float climb = 0.0f;
    for (size_t i = 0; i < Actions().size(); i++) {
        if (Actions()[i].layout == Layout::Menu && Actions()[i].button == input::kA) g_held.enter = ActionHeld(i);
        if (Actions()[i].layout != Layout::Flight || !ActionHeld(i)) continue;
        switch (Actions()[i].control) {
            case Control::Up: climb += 1.0f; break;
            case Control::Down: climb -= 1.0f; break;
            case Control::Left: side -= 1.0f; break;
            case Control::Right: side += 1.0f; break;
            case Control::Gun: g_held.actions |= 1; break;
            case Control::Missile: g_held.actions |= 2; break;
            case Control::Climax: g_held.actions |= 4; break;
            case Control::Faster: g_held.throttle -= 1.0f; break;
            case Control::Slower: g_held.throttle += 1.0f; break;
            case Control::Button: break;
        }
    }
    g_held.pressed = g_held.actions & ~was.actions;
    g_held.entered = g_held.enter && !was.enter;
    g_held.side = Tilt(was.side, side, seconds);
    g_held.climb = Tilt(was.climb, climb, seconds);
}

}  // namespace

int FlightSide() { return g_held.side < 0.0f ? -1 : g_held.side > 0.0f ? 1 : 0; }

bool FlightConfirms() { return (g_held.pressed & 1) || g_held.entered; }

void Pad(int port, input::Pad& pad) {
    if (port != input::KeyboardPort()) return;
    std::lock_guard lock(g_lock);
    if (!Ready()) return;
    Layout layout = g_mode == Mode::Flight ? Layout::Flight : Layout::Menu;
    uint16_t pressed = g_mode == Mode::Flight ? uint16_t(0) : menu_mouse::Buttons();
    for (size_t i = 0; i < Actions().size(); i++) {
        const Action& action = Actions()[i];
        if (action.layout == layout && action.control == Control::Button && ActionHeld(i)) pressed |= action.button;
    }
    pad.buttons |= pressed;
    // PRESS START takes no A, and only Start leaves the pause menu or a cutscene
    if (g_mode == Mode::Title && (pressed & input::kA)) pad.buttons |= input::kStart;
    bool resumes = g_mode == Mode::Stage || (g_mode == Mode::Pause && MenuOpen(kPauseMenu));
    if (resumes && (pressed & input::kB)) pad.buttons |= input::kStart;
}

}  // namespace keyboard

PPC_FUNC(sub_82237920) {
    g_frame++;
    menu_mouse::Update();
    keyboard::ReadFlight();
    mouse_aim::Update();
    __imp__sub_82237920(ctx, base);
}

PPC_FUNC(sub_822073F8) {
    if (uint32_t(ctx.r[3]) == flight::kPlayer) g_flown = g_frame;
    __imp__sub_822073F8(ctx, base);
}

PPC_FUNC(sub_82237340) {
    uint32_t player = uint32_t(ctx.r[3]);
    uint32_t action = uint32_t(ctx.r[4]);
    __imp__sub_82237340(ctx, base);
    if (player || action >= kActions * 2 || !flight::Flying()) return;
    uint32_t held = action & 1 ? g_held.actions : g_held.pressed;
    if (held & (1u << (action / 2))) ctx.r[3] = 1;
}

PPC_FUNC(sub_822373D0) {
    uint32_t player = uint32_t(ctx.r[3]);
    uint32_t axis = uint32_t(ctx.r[4]);
    __imp__sub_822373D0(ctx, base);
    if (player || !flight::Flying()) return;
    double stick = ctx.f[1];
    if (axis == kThrottle) {
        if (g_held.throttle != 0.0f) ctx.f[1] = g_held.throttle;
        return;
    }
    if (axis != kSide && axis != kClimb) return;
    if (std::abs(stick) > kStickMoved) mouse_aim::StopUsing();
    float steer = 0.0f;
    if (g_held.side != 0.0f || g_held.climb != 0.0f) ctx.f[1] = axis == kSide ? g_held.side : g_held.climb;
    else if (mouse_aim::Steer(axis == kClimb, steer)) ctx.f[1] = steer;
}
