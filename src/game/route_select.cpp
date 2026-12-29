#include "game/route_select.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "app/app.h"
#include "app/panel.h"
#include "game/cursor.h"
#include "game/keyboard.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_8223C440);  // the player pressing Enter, -1 for none

namespace route_select {

namespace {

// who calls
constexpr uint32_t kLeft = 0x821F16B8;
constexpr uint32_t kRight = 0x821F16E4;
constexpr uint32_t kConfirm = 0x821F168C;

constexpr float kMiddle = 0.15f;  // of the way to the screen's edge, neither side

// -1 left, 1 right, 0 leaves it
int Side() {
    if (int side = keyboard::FlightSide()) return side;
    RECT frame{};
    POINT at{};
    if (cursor::Used() != cursor::Device::Mouse || GetForegroundWindow() != app::Window() || app::panel::IsOpen() ||
        !cursor::Frame(frame) || !GetCursorPos(&at))
        return 0;
    float x = 2.0f * float(at.x - frame.left) / float(frame.right - frame.left) - 1.0f;
    return x < -kMiddle ? -1 : x > kMiddle ? 1 : 0;
}

}  // namespace

bool Wanted(uint32_t from) { return (from == kLeft && Side() < 0) || (from == kRight && Side() > 0); }

}  // namespace route_select

PPC_FUNC(sub_8223C440) {
    bool route = uint32_t(ctx.lr) == route_select::kConfirm;
    __imp__sub_8223C440(ctx, base);
    if (route && int32_t(ctx.r[3]) < 0 && keyboard::FlightConfirms()) ctx.r[3] = 0;
}
