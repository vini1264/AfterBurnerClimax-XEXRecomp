#include "game/button_text.h"

#include <cctype>
#include <cstring>

#include "core/input.h"
#include "game/cursor.h"
#include "game/keyboard.h"
#include "game/write_text.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_82162388);  // UTF-8 to the font's characters

namespace button_text {

namespace {

// a text about to be written or measured
constexpr uint32_t kWritten = 0x822094AC;
constexpr uint32_t kMeasured = 0x82209110;
constexpr uint32_t kCaller = 200;  // on the stack: who writes it
constexpr size_t kLongest = 1000;
constexpr float kPressStartMiddle = 12;  // below where its picture is placed

// the Controls page is about the controller itself
constexpr uint32_t kControlsRow = 0x821416D8;
constexpr uint32_t kControlsPause = 0x82141898;

struct Glyph {
    const char* text;
    uint16_t button;
};
constexpr Glyph kGlyphs[] = {
    {"\xC2\x84", input::kB},
    {"\xC2\x85", input::kA},
    {"\xC2\x86", input::kY},
    {"\xC2\x87", input::kX},
    // two halves each
    {"\xC4\x80\xC4\x81", input::kStart},
    {"\xC4\x82\xC4\x83", input::kBack},
    {"\xC4\x84\xC4\x85", input::kLeftShoulder},
    {"\xC4\x88\xC4\x89", input::kRightShoulder},
};

std::string Name(uint16_t button) {
    uint8_t vk = 0;
    if (cursor::Used() == cursor::Device::Mouse) vk = button == input::kA ? 0x01 : button == input::kB ? 0x02 : 0;
    for (size_t i = 0; !vk && i < keyboard::Actions().size(); i++) {
        const keyboard::Action& action = keyboard::Actions()[i];
        if (action.layout != keyboard::Layout::Menu || action.button != button) continue;
        for (int slot = 0; !vk && slot < keyboard::kSlots; slot++) vk = keyboard::Key(i, slot);
    }
    if (!vk) return "";
    std::string name = keyboard::ShortLabel(vk);
    for (size_t i = 1; i < name.size(); i++)
        if (std::isalpha(uint8_t(name[i - 1]))) name[i] = char(std::tolower(uint8_t(name[i])));
    return "[" + name + "]";
}

}  // namespace

std::string Shown(const std::string& text) {
    if (cursor::Used() == cursor::Device::Controller) return text;
    std::string out = text;
    for (const Glyph& glyph : kGlyphs) {
        size_t at = out.find(glyph.text);
        if (at == std::string::npos) continue;
        std::string name = Name(glyph.button);
        if (name.empty()) continue;
        size_t size = std::strlen(glyph.text);
        for (; at != std::string::npos; at = out.find(glyph.text, at + name.size())) out.replace(at, size, name);
    }
    return out;
}

bool WritePressStart(PPCContext& ctx, uint8_t* base, uint32_t picture) {
    std::string key = cursor::Used() == cursor::Device::Controller ? "" : Name(input::kA);
    if (key.empty()) return false;
    for (char& c : key) c = char(std::toupper(uint8_t(c)));
    write_text::WriteTitle(ctx, base, picture, 0, kPressStartMiddle, "PRESS " + key, 1.1f, 0xFFFFFF, 0x0A2878);
    return true;
}

}  // namespace button_text

PPC_FUNC(sub_82162388) {
    uint32_t from = uint32_t(ctx.lr);
    uint32_t caller = from == button_text::kWritten ? kernel::R32(uint32_t(ctx.r[1]) + button_text::kCaller) : 0;
    bool controls = caller == button_text::kControlsRow || caller == button_text::kControlsPause;
    if ((from == button_text::kWritten && !controls) || from == button_text::kMeasured) {
        std::string text = static_cast<const char*>(kernel::HostPtr(uint32_t(ctx.r[4])));
        std::string shown = button_text::Shown(text);
        if (shown != text && shown.size() < button_text::kLongest) {
            static uint32_t at = mem::AllocSystem(uint32_t(button_text::kLongest));
            std::memcpy(kernel::HostPtr(at), shown.c_str(), shown.size() + 1);
            ctx.r[4] = at;
            ctx.r[5] = shown.size() + 1;
        }
    }
    __imp__sub_82162388(ctx, base);
}
