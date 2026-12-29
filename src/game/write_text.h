#pragma once
#include <cstdint>
#include <string>

#include "xdk/hle.h"

// writing with the game's font
namespace write_text {

inline uint32_t Call(PPCFunc* function, PPCContext& ctx, uint8_t* base, uint32_t a, uint32_t b = 0) {
    ctx.r[3] = a;
    ctx.r[4] = b;
    function(ctx, base);
    return uint32_t(ctx.r[3]);
}

void SetFloat(uint32_t at, float value);
uint32_t GuestText(const std::string& text);  // kept for good: menus hold on to the pointer

// text around x, y from a picture not drawn, thicker than the font, with an outline of another colour if not 0
void WriteTitle(PPCContext& ctx, uint8_t* base, uint32_t picture, float x, float y, const std::string& title, float size,
                uint32_t colour, uint32_t outline);

}  // namespace write_text
