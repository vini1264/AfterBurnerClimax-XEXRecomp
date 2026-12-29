// The mouse in the ranking's initials: a click on a letter goes to it and enters it, the wheel moves by one, the arrows
// at the ends keep moving while pointed at, and the right button erases

#include <algorithm>
#include <cmath>
#include <deque>

#include "core/input.h"
#include "game/cursor.h"
#include "game/menu_mouse.h"
#include "game/write_text.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_821E2340);  // runs the screen, each frame
PPC_EXTERN_FUNC(sub_82237310);         // a player's buttons
PPC_EXTERN_FUNC(sub_82233070);         // plays a sound

namespace {

using kernel::R32;
using kernel::R8;
using kernel::W32;
using kernel::W8;

// the screen
constexpr uint32_t kStep = 0;
constexpr uint32_t kChoosing = 1;
constexpr uint32_t kEntered = 16;
constexpr uint32_t kInitials = 20;
constexpr uint32_t kLetter = 284;  // in the middle
constexpr uint32_t kTarget = 288;  // the letters roll until it is
constexpr uint32_t kRolled = 292;  // part of a letter
constexpr uint32_t kSide = 296;    // 1 for the letters before, -1 for those after
constexpr uint32_t kRushing = 304;

constexpr uint32_t kLetters = 0x8253720C;
constexpr int kCount = 57;
constexpr uint8_t kErase = 8;
constexpr uint8_t kEnd = 10;
constexpr uint32_t kEraseSound = 0x1008A;

constexpr uint32_t kHeld = 4;
constexpr uint32_t kHeldLeft = 0x80;
constexpr uint32_t kHeldRight = 0x40;

// the letters' row, of a 1280 by 720 screen
constexpr float kTop = 480;
constexpr float kBottom = 570;
constexpr float kMiddle = 636.5f;
constexpr float kSpacing = 75;
constexpr float kShown = 5.5f;  // letters to each side

constexpr int kSettleFrames = 20;  // the gun may still be firing
constexpr int kEnterFrames = 8;

int g_frames = 0;
int g_wait = 0;
int g_notches = 0;
bool g_pointing = false;  // the mouse moved after the keys
std::deque<int> g_enter;  // letters clicked

int Wrap(int letter) { return (letter % kCount + kCount) % kCount; }

int Find(uint8_t character) {
    for (int i = 0; i < kCount; i++)
        if (R8(kLetters + i) == character) return i;
    return 0;
}

void RollTo(uint32_t screen, int letter) {
    int ahead = Wrap(letter - int(R32(screen + kLetter)));
    if (!ahead) return;
    W32(screen + kTarget, uint32_t(letter));
    W32(screen + kSide, ahead > kCount / 2 ? 1u : uint32_t(-1));
    W8(screen + kRushing, 1);
}

// only erasing and the end are left after the third
bool Allowed(uint32_t screen, int letter) {
    uint8_t character = R8(kLetters + letter);
    return R32(screen + kEntered) < 3 || character == kErase || character == kEnd;
}

// letters from the middle, false off the row
bool OnRow(const menu_mouse::Mouse& mouse, float& from_middle) {
    from_middle = (mouse.x - kMiddle) / kSpacing;
    return mouse.y >= kTop && mouse.y < kBottom;
}

// the arrow pointed at, as the held button it stands for
uint32_t Update(PPCContext ctx, uint8_t* base, uint32_t screen) {
    menu_mouse::Mouse mouse = menu_mouse::Take();
    if (R32(screen + kStep) != kChoosing || !mouse.on) {
        g_frames = 0;
        g_wait = 0;
        g_notches = 0;
        g_pointing = false;
        g_enter.clear();
        return 0;
    }
    if (++g_frames < kSettleFrames) return 0;
    if (mouse.moved) g_pointing = true;
    if (cursor::Used() != cursor::Device::Mouse) g_pointing = false;

    float from_middle = 0;
    bool on_row = OnRow(mouse, from_middle);
    bool on_letters = on_row && std::abs(from_middle) < kShown;
    uint32_t entered = R32(screen + kEntered);
    int letter = int(R32(screen + kLetter));
    if (mouse.clicked && on_letters) {
        float rolled = GF(screen + kRolled) * float(int32_t(R32(screen + kSide)));
        g_enter.push_back(Wrap(letter + int(std::lround(from_middle - rolled))));
    } else if (mouse.clicked && !on_row) {
        g_enter.push_back(int(R32(screen + kTarget)));
    }
    g_notches = std::clamp(g_notches + mouse.wheel, -kCount / 2, kCount / 2);

    if (g_wait) {
        g_wait--;
        return 0;
    }
    if (R8(screen + kRushing) || letter != int(R32(screen + kTarget))) return 0;
    if (mouse.back && entered > 0 && entered <= 3) {
        W8(screen + kInitials + entered - 1, 0);
        W32(screen + kEntered, entered - 1);
        ctx.r[1] -= 256;
        write_text::Call(sub_82233070, ctx, base, kEraseSound);
        return 0;
    }
    if (!g_enter.empty()) {
        int wanted = g_enter.front();
        if (!Allowed(screen, wanted)) {
            g_enter.pop_front();
        } else if (wanted != letter) {
            RollTo(screen, wanted);
        } else {
            g_enter.pop_front();
            menu_mouse::Press(input::kA);
            g_wait = kEnterFrames;
        }
        return 0;
    }
    if (g_notches) {
        RollTo(screen, entered < 3 ? Wrap(letter - g_notches) : Find(g_notches > 0 ? kErase : kEnd));
        g_notches = 0;
        return 0;
    }
    if (!g_pointing || !on_row || on_letters) return 0;
    return from_middle < 0 ? kHeldLeft : kHeldRight;
}

}  // namespace

PPC_FUNC(sub_821E2340) {
    uint32_t screen = uint32_t(ctx.r[3]);
    uint32_t arrow = Update(ctx, base, screen);
    PPCContext call = ctx;
    call.r[1] -= 256;
    uint32_t held = write_text::Call(sub_82237310, call, base, 0) + kHeld;
    uint32_t was = R32(held);
    if (arrow) W32(held, was | arrow);
    __imp__sub_821E2340(ctx, base);
    W32(held, was);
}
