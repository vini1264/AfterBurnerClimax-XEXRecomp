#include "game/write_text.h"

#include <bit>
#include <cstring>
#include <map>

#include "kernel/memory.h"

PPC_EXTERN_FUNC(sub_82207860);  // picks a font
PPC_EXTERN_FUNC(sub_82207CA0);  // its layer
PPC_EXTERN_FUNC(sub_82207BF0);  // its colour
PPC_EXTERN_FUNC(sub_82207AD8);  // where to write
PPC_EXTERN_FUNC(sub_822094D0);  // writes

namespace write_text {

namespace {

using kernel::R32;

constexpr uint32_t kPen = 0x84ABF110;  // points to what the text functions keep
constexpr uint32_t kFont = 5;
constexpr float kFontHeight = 32;

void Write(PPCContext& ctx, uint8_t* base, uint32_t text, float x, float y, uint32_t colour) {
    Call(sub_82207BF0, ctx, base, colour);
    ctx.f[1] = x;
    ctx.f[2] = y;
    sub_82207AD8(ctx, base);
    Call(sub_822094D0, ctx, base, text);
}

}  // namespace

void SetFloat(uint32_t at, float value) { kernel::W32(at, std::bit_cast<uint32_t>(value)); }

uint32_t GuestText(const std::string& text) {
    static std::map<std::string, uint32_t> made;
    auto [it, fresh] = made.try_emplace(text);
    if (fresh) {
        it->second = mem::AllocSystem(uint32_t(text.size() + 1));
        std::memcpy(kernel::HostPtr(it->second), text.c_str(), text.size() + 1);
    }
    return it->second;
}

void WriteTitle(PPCContext& ctx, uint8_t* base, uint32_t picture, float x, float y, const std::string& title, float size,
                uint32_t colour, uint32_t outline) {
    uint32_t text = GuestText("\x02" + title);  // centred
    uint32_t alpha = R32(picture + 8) & 0xFF000000;
    x += GF(picture + 24);
    y += GF(picture + 28) - kFontHeight * size / 2;
    Call(sub_82207860, ctx, base, kFont);
    ctx.f[1] = GF(picture + 156);  // the layer
    sub_82207CA0(ctx, base);
    for (uint32_t scaled : {40, 44, 48, 52}) SetFloat(R32(kPen) + scaled, GF(R32(kPen) + scaled) * size);
    if (outline)
        for (int dy = -2; dy <= 2; dy += 2)
            for (int dx = -2; dx <= 4; dx += 2) Write(ctx, base, text, x + float(dx), y + float(dy), alpha | outline);
    for (int dx = 0; dx <= (outline ? 2 : 1); dx++) Write(ctx, base, text, x + float(dx), y, alpha | colour);
}

}  // namespace write_text
