// RECOMP SETTINGS in the main menu: the game's Help & Options list and Settings page with rows of our own

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "app/app.h"
#include "app/panel.h"
#include "game/button_text.h"
#include "game/keyboard.h"
#include "game/skip_intro.h"
#include "game/write_text.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_8214DC78);  // text by id
PPC_EXTERN_FUNC(__imp__sub_82236010);  // draws a picture
PPC_EXTERN_FUNC(__imp__sub_8214E2E8);  // is this the trial
PPC_EXTERN_FUNC(__imp__sub_82151DD8);  // is there a storage device to save to
// the main menu
PPC_EXTERN_FUNC(__imp__sub_8213CA48);  // each frame
// Help & Options
PPC_EXTERN_FUNC(__imp__sub_8213EBE8);  // opens it
PPC_EXTERN_FUNC(__imp__sub_82140B28);  // each frame
// its list
PPC_EXTERN_FUNC(__imp__sub_8213ECA8);  // opened
PPC_EXTERN_FUNC(__imp__sub_8213ED78);  // each frame
PPC_EXTERN_FUNC(__imp__sub_8213EEF0);  // drawn
// its Settings page
PPC_EXTERN_FUNC(__imp__sub_8213F9A8);  // opened
PPC_EXTERN_FUNC(__imp__sub_8213FB40);  // each frame
PPC_EXTERN_FUNC(__imp__sub_8213FC48);  // closed: saves the game's settings
PPC_EXTERN_FUNC(__imp__sub_821428C8);  // drawn
PPC_EXTERN_FUNC(__imp__sub_8213FE48);  // another row
PPC_EXTERN_FUNC(__imp__sub_8213FF30);  // another value
PPC_EXTERN_FUNC(__imp__sub_82140098);  // Enter: closes it
// what they are made with
PPC_EXTERN_FUNC(sub_82147D60);  // is a task still there
PPC_EXTERN_FUNC(sub_82137070);  // frees the hint and button guide
PPC_EXTERN_FUNC(sub_821356B0);  // frees a window
PPC_EXTERN_FUNC(sub_82135770);  // frees the arrows
PPC_EXTERN_FUNC(sub_82136AF0);  // closes the hint and button guide
PPC_EXTERN_FUNC(sub_82136BD0);  // closes a window, false while it is still opening
PPC_EXTERN_FUNC(sub_82135AE8);  // closes the arrows
PPC_EXTERN_FUNC(sub_821369B8);  // the sound of a move
PPC_EXTERN_FUNC(sub_821369E0);  // of going back
PPC_EXTERN_FUNC(sub_821369E8);  // of Enter
PPC_EXTERN_FUNC(sub_82136AA8);  // sets the button guide
PPC_EXTERN_FUNC(sub_8223C480);  // the player pressing Back, -1 for none

using namespace write_text;

namespace {

namespace panel = app::panel;
using kernel::R32;
using kernel::R8;
using kernel::W32;
using kernel::W8;

// the main menu
constexpr uint32_t kMenuState = 76;
constexpr uint32_t kMenuListOpen = 1;
constexpr uint32_t kMenuList = 88;
constexpr uint32_t kHelpRow = 6;
constexpr uint32_t kRow = 7;  // the trial's Unlock Full Game
// where the menu asks if it is the trial for that row alone
constexpr uint32_t kRowDrawn = 0x8213D34C;
constexpr uint32_t kRowReached = 0x8213D4A0;
constexpr uint32_t kRowsSpaced = 0x8213D44C;  // the trial's 9 rows are closer together

// every menu
constexpr uint32_t kSelected = 76;
constexpr uint32_t kValue = 80;
constexpr uint32_t kPicked = 84;
constexpr uint32_t kLastRow = 328;
constexpr uint32_t kLastValue = 336;

// Help & Options
constexpr uint32_t kState = 76;
constexpr uint32_t kListOpen = 1;
constexpr uint32_t kList = 80;
constexpr uint32_t kSettingsRow = 2;

// its Settings page
constexpr uint32_t kPageValues = 344;
constexpr uint32_t kPageWindow = 396;
constexpr uint32_t kPageClosing = 432;
constexpr uint32_t kPageArrows = 436;
constexpr uint32_t kPageRows = 9;
constexpr uint32_t kDefaults[kPageRows] = {15, 5, 15, 1, 1, 0, 0, 1, 2};  // drawn green

constexpr uint32_t kBackEnterGuide = 3;

// text ids
constexpr uint32_t kMenuLabel = 323;
constexpr uint32_t kMenuHint = 87;
constexpr uint32_t kExitLabel = 324;  // Return to Game Library, the console's
constexpr uint32_t kExitHint = 88;
constexpr uint32_t kDontTurnOff[] = {308, 723, 724, 725, 726};  // "... your console" while saving or loading
constexpr uint32_t kListLabels = 522;
constexpr uint32_t kListHints = 231;
constexpr uint32_t kPageLabels[kPageRows] = {579, 557, 601, 541, 544, 547, 550, 553, 527};  // each followed by its values
constexpr uint32_t kPageHints = 236;
constexpr uint32_t kNoValue = 401;

// pictures
constexpr uint32_t kListTitle = 0x20329;
constexpr uint32_t kPageTitle = 0x20332;  // the middle of the red band and SETTINGS on it
constexpr float kPageTitleWidth = 156;
constexpr float kPageTitleHeight = 36;
constexpr uint32_t kPageBand = 0x2006F;  // plain red, either side of that
constexpr float kPageBandWidth = 46.24f;
constexpr uint32_t kPressStart = 0x202E9;  // on the title screen
constexpr uint32_t kStretch = 76;  // a picture's width in its matrix

constexpr const char* kSkipIntro = "SKIP INTRO";  // the row src adds to the panel's

constexpr const char* kKeyHint = "Enter changes the key in [ ]. Left and Right pick it.";
constexpr const char* kWaitHint = "Press a key or a mouse button. Delete: none. F10: cancel.";

struct RowText {
    const char* label;
    const char* hint;
};
// by the panel's label
const std::map<std::string_view, RowText> kRowTexts = {
    {"MONITOR", {"Monitor", "Choose the monitor the game is shown on."}},
    {"DISPLAY MODE", {"Display Mode", "Choose fullscreen, borderless or windowed."}},
    {"RESOLUTION", {"Resolution", "Set the output resolution."}},
    {"RENDER RESOLUTION", {"Render Scale", "Set the resolution the game is drawn at."}},
    {"VERTICAL SYNC", {"Vertical Sync", "Prevent screen tearing."}},
    {"HDR OUTPUT", {"HDR Output", "Use HDR on a display that supports it."}},
    {"FPS COUNTER", {"FPS Counter", "Show the frame rate on the screen."}},
    {"COLOUR BLIND MODE", {"Colour Blind Mode", "Adjust the colours for colour blindness."}},
    {"RENDERER", {"Renderer", "Choose the graphics API."}},
    {"MSAA", {"MSAA", "Smooth the edges of the 3D models."}},
    {"ANISOTROPIC FILTERING", {"Anisotropic Filtering", "Sharpen textures seen at an angle."}},
    {"PAUSE ON FOCUS LOSS", {"Pause on Focus Loss", "Pause while another window is in use."}},
    {kSkipIntro, {"Skip Intro", "Go straight to the title. Used on the next start."}},
    {"ACHIEVEMENT NOTIFICATION", {"Achievement Notification", "Show a message for each achievement."}},
    {"GAME VERSION", {"Game Version", "Play the full game or the trial. Used on the next start."}},
    {"LANGUAGE", {"Language", "Choose the language. Used on the next start."}},
    {"AUDIO OUTPUT", {"Audio Output", "Choose the speaker setup."}},
    {"MOUSE AIM", {"Mouse Aim", "Put the reticle on the mouse's pointer."}},
    {"PLANE FOLLOWS MOUSE", {"Plane Follows Mouse", "ON: fly towards the pointer. OFF: fly with the keys alone."}},
    {"FLY UP", {"Fly Up", kKeyHint}},
    {"FLY DOWN", {"Fly Down", kKeyHint}},
    {"FLY LEFT", {"Fly Left", kKeyHint}},
    {"FLY RIGHT", {"Fly Right", kKeyHint}},
    {"GUN", {"Gun", kKeyHint}},
    {"MISSILES", {"Missiles", kKeyHint}},
    {"CLIMAX MODE", {"Climax Mode", kKeyHint}},
    {"SPEED UP", {"Speed Up", kKeyHint}},
    {"SLOW DOWN", {"Slow Down", kKeyHint}},
};

struct Page {
    const char* heading;  // the panel's, for the first three
    const char* title;
    const char* hint;
};
constexpr Page kPages[] = {
    {"DISPLAY", "Display", "Adjust the window, resolution and frame."},
    {"GRAPHICS", "Graphics", "Adjust the renderer and image quality."},
    {"GENERAL", "General", "Adjust the sound, notifications and startup."},
    {"MOUSE", "Mouse", "Adjust how the mouse aims."},
    {"KEYBOARD", "Keyboard", "Change the keys used in flight."},
};
constexpr uint32_t kPageCount = uint32_t(std::size(kPages));  // all the list's window holds
constexpr uint32_t kMousePage = 3;
constexpr uint32_t kKeyPage = 4;

enum class Drawing { Game, List, Page };

bool g_ours = false;  // Help & Options is open as RECOMP SETTINGS
uint32_t g_page = 0;
std::vector<panel::MenuRow> g_rows;
Drawing g_text = Drawing::Game;  // whose texts and pictures are asked for

bool FullGame(PPCContext& ctx, uint8_t* base) { return !uint8_t(Call(__imp__sub_8214E2E8, ctx, base, 0)); }

// the panel's capitals as the game writes
std::string Capitalized(const std::string& text) {
    static const std::map<std::string, const char*> kWords = {
        {"ON", "ON"}, {"OFF", "OFF"}, {"DIRECTX", "DirectX"}, {"PRIMARY", "Main"}};
    std::string out;
    for (size_t at = 0; at < text.size();) {
        size_t end = at;
        while (end < text.size() && text[end] >= 'A' && text[end] <= 'Z') end++;
        if (end == at) {
            out += text[at++];
            continue;
        }
        std::string word = text.substr(at, end - at);
        if (auto it = kWords.find(word); it != kWords.end()) word = it->second;
        else for (size_t i = 1; i < word.size(); i++) word[i] = char(std::tolower(word[i]));
        out += word;
        at = end;
    }
    return out;
}

void ReadRows(uint32_t selected) {
    g_rows.clear();
    if (g_page == kMousePage) g_rows = keyboard::MouseRows();
    if (g_page == kKeyPage) g_rows = keyboard::KeyRows(selected);
    for (const panel::MenuRow& row : panel::MenuRows(kPages[g_page].heading)) {
        g_rows.push_back(row);
        if (row.label == std::string_view("PAUSE ON FOCUS LOSS"))
            g_rows.push_back({kSkipIntro, skip_intro::g_enabled ? "ON" : "OFF", false});
    }
    if (g_rows.size() > kPageRows) g_rows.resize(kPageRows);
}

void StepRow(uint32_t row, int step) {
    const char* label = g_rows[row].label;
    if (g_page == kMousePage) return keyboard::StepMouse(row);
    if (g_page == kKeyPage) return keyboard::StepKey();
    if (label != kSkipIntro) {
        panel::StepMenuRow(label, step);
        return;
    }
    skip_intro::g_enabled = !skip_intro::g_enabled;
    app::Save();
}

RowText TextOf(const panel::MenuRow& row) {
    auto it = kRowTexts.find(row.label);
    return it == kRowTexts.end() ? RowText{row.label, ""} : it->second;
}

uint32_t ListText(uint32_t id) {
    for (uint32_t i = 0; i < kPageCount; i++) {
        if (id == kListLabels + i) return GuestText(kPages[i].title);
        if (id == kListHints + i) return GuestText(kPages[i].hint);
    }
    return 0;
}

uint32_t PageText(uint32_t id) {
    if (id == kNoValue) return GuestText("");
    for (uint32_t i = 0; i < kPageRows; i++) {
        bool ours = i < g_rows.size();
        if (id == kPageLabels[i]) return GuestText(ours ? TextOf(g_rows[i]).label : "");
        if (!ours) continue;
        if (id == kPageLabels[i] + kDefaults[i] + 1) return GuestText(Capitalized(g_rows[i].value));
        if (id == kPageHints + i)
            return GuestText(g_page == kKeyPage && keyboard::Capturing() ? kWaitHint
                             : panel::ChangesHeld() ? "Enter applies the changes, Back discards them."
                                                    : TextOf(g_rows[i]).hint);
    }
    return 0;
}

uint32_t SayPc(uint32_t text) {
    constexpr std::string_view kConsole = "console";
    std::string said = static_cast<const char*>(kernel::HostPtr(text));
    size_t at = said.find(kConsole);
    return at == said.npos ? text : GuestText(said.replace(at, kConsole.size(), "PC"));
}

uint32_t OurText(uint32_t id) {
    if (id == kExitLabel) return GuestText("EXIT");
    if (id == kExitHint) return GuestText("Quit the game.");
    if (g_text == Drawing::List) return ListText(id);
    return g_text == Drawing::Page ? PageText(id) : 0;
}

void WithText(Drawing text, PPCFunc* function, PPCContext& ctx, uint8_t* base) {
    if (g_ours) g_text = text;
    function(ctx, base);
    g_text = Drawing::Game;
}

// the selected row's value stays the middle of three, so both ways step it
void ReadyRow(uint32_t page) {
    uint32_t row = R32(page + kSelected);
    bool steps = row < g_rows.size() && !g_rows[row].greyed;
    W32(page + kValue, steps ? 1 : 0);
    W32(page + kLastValue, steps ? 2 : 0);
    W8(page + kPageArrows + 12, steps);
    W8(page + kPageArrows + 13, steps);
}

void ClosePage(PPCContext& ctx, uint8_t* base, uint32_t page) {
    Call(sub_82136AF0, ctx, base, page);
    if (!uint8_t(Call(sub_82136BD0, ctx, base, page + kPageWindow))) Call(sub_821356B0, ctx, base, page + kPageWindow);
    Call(sub_82135AE8, ctx, base, page + kPageArrows);
    W8(page + kPageClosing, 1);
}

}  // namespace

PPC_FUNC(sub_8214DC78) {
    uint32_t id = uint32_t(ctx.r[3]);
    uint32_t text = OurText(id);
    if ((id == kMenuLabel || id == kMenuHint) && FullGame(ctx, base))
        text = GuestText(id == kMenuLabel ? "RECOMP SETTINGS" : "Adjust the recompilation settings.");
    ctx.r[3] = text ? text : id;
    if (text) return;
    __imp__sub_8214DC78(ctx, base);
    if (std::ranges::count(kDontTurnOff, id) && ctx.r[3]) ctx.r[3] = SayPc(uint32_t(ctx.r[3]));
}

PPC_FUNC(sub_82236010) {
    uint32_t picture = uint32_t(ctx.r[3]);
    if (R32(picture + 4) == kPressStart && button_text::WritePressStart(ctx, base, picture)) return;
    uint32_t id = g_text == Drawing::Game ? 0 : R32(picture + 4);
    if (id == kListTitle) {
        WriteTitle(ctx, base, picture, 0, 0, "RECOMP SETTINGS", 1.35f, 0xFFFFFF, 0x0A2878);
        return;
    }
    if (id == kPageTitle) {
        WriteTitle(ctx, base, picture, kPageTitleWidth / 2, kPageTitleHeight / 2, kPages[g_page].heading, 1, 0x000028, 0);
        return;
    }
    float stretch = GF(picture + kStretch);
    bool band = id == kPageBand && stretch > 0;  // the left one covers the middle too
    if (band) SetFloat(picture + kStretch, stretch * (1 + kPageTitleWidth / kPageBandWidth));
    __imp__sub_82236010(ctx, base);
    if (band) SetFloat(picture + kStretch, stretch);
}

PPC_FUNC(sub_8214E2E8) {
    uint32_t from = uint32_t(ctx.lr);
    __imp__sub_8214E2E8(ctx, base);
    if (from == kRowDrawn || from == kRowReached || from == kRowsSpaced) ctx.r[3] = 1;
}

PPC_FUNC(sub_82151DD8) {
    __imp__sub_82151DD8(ctx, base);
    if (g_text != Drawing::Game) ctx.r[3] = 1;
}

PPC_FUNC(sub_8213CA48) {
    uint32_t menu = uint32_t(ctx.r[3]);
    uint32_t list = menu + kMenuList;
    bool picked = R32(menu + kMenuState) == kMenuListOpen && !uint8_t(Call(sub_82147D60, ctx, base, list)) &&
                  R8(list + kPicked) && R32(list + kSelected) == kRow && FullGame(ctx, base);
    if (picked) W32(list + kSelected, kHelpRow);
    ctx.r[3] = menu;
    __imp__sub_8213CA48(ctx, base);
    if (!picked) return;
    W32(list + kSelected, kRow);
    g_ours = true;
}

PPC_FUNC(sub_8213EBE8) {
    g_ours = false;
    __imp__sub_8213EBE8(ctx, base);
}

// every row opens the Settings page
PPC_FUNC(sub_82140B28) {
    uint32_t screen = uint32_t(ctx.r[3]);
    uint32_t list = screen + kList;
    bool picked = g_ours && R32(screen + kState) == kListOpen && !uint8_t(Call(sub_82147D60, ctx, base, list)) &&
                  R8(list + kPicked) && R32(list + kSelected) < kPageCount;
    if (picked) {
        g_page = R32(list + kSelected);
        W32(list + kSelected, kSettingsRow);
    }
    ctx.r[3] = screen;
    __imp__sub_82140B28(ctx, base);
    if (picked) W32(list + kSelected, g_page);
}

PPC_FUNC(sub_8213ECA8) { WithText(Drawing::List, __imp__sub_8213ECA8, ctx, base); }

PPC_FUNC(sub_8213ED78) { WithText(Drawing::List, __imp__sub_8213ED78, ctx, base); }

PPC_FUNC(sub_8213EEF0) { WithText(Drawing::List, __imp__sub_8213EEF0, ctx, base); }

PPC_FUNC(sub_8213F9A8) {
    uint32_t page = uint32_t(ctx.r[3]);
    __imp__sub_8213F9A8(ctx, base);
    if (!g_ours) return;
    ReadRows(R32(page + kSelected));
    W32(page + kLastRow, uint32_t(g_rows.size() - 1));
    for (uint32_t i = 0; i < kPageRows; i++) W32(page + kPageValues + i * 4, kDefaults[i]);
    ReadyRow(page);
}

PPC_FUNC(sub_8213FB40) {
    uint32_t page = uint32_t(ctx.r[3]);
    if (g_ours) ReadRows(R32(page + kSelected));
    WithText(Drawing::Page, __imp__sub_8213FB40, ctx, base);
    if (!g_ours || R8(page + kPageClosing)) return;
    uint64_t result = ctx.r[3];
    Call(sub_82136AA8, ctx, base, page, kBackEnterGuide);
    if (int32_t(Call(sub_8223C480, ctx, base, 0)) >= 0) {
        panel::DropChanges();
        if (g_page == kKeyPage) keyboard::CancelCapture();
        Call(sub_821369E0, ctx, base, page);
        ClosePage(ctx, base, page);
    }
    ctx.r[3] = result;
}

PPC_FUNC(sub_82140098) {
    if (g_ours && g_page == kKeyPage) {
        uint32_t page = uint32_t(ctx.r[3]);
        Call(sub_821369E8, ctx, base, page);
        keyboard::ChangeKey(R32(page + kSelected));
        return;
    }
    if (g_ours) panel::ApplyChanges();
    __imp__sub_82140098(ctx, base);
}

PPC_FUNC(sub_8213FC48) {
    if (!g_ours) {
        __imp__sub_8213FC48(ctx, base);
        return;
    }
    uint32_t page = uint32_t(ctx.r[3]);
    panel::DropChanges();
    Call(sub_82137070, ctx, base, page);
    Call(sub_821356B0, ctx, base, page + kPageWindow);
    Call(sub_82135770, ctx, base, page + kPageArrows);
    ctx.r[3] = 1;
}

PPC_FUNC(sub_821428C8) { WithText(Drawing::Page, __imp__sub_821428C8, ctx, base); }

PPC_FUNC(sub_8213FE48) {
    if (!g_ours) {
        __imp__sub_8213FE48(ctx, base);
        return;
    }
    uint32_t page = uint32_t(ctx.r[3]);
    uint32_t direction = uint32_t(ctx.r[4]);
    ReadyRow(page);
    Call(sub_821369B8, ctx, base, page, direction);
    ctx.r[3] = 1;
}

PPC_FUNC(sub_8213FF30) {
    if (!g_ours) {
        __imp__sub_8213FF30(ctx, base);
        return;
    }
    uint32_t page = uint32_t(ctx.r[3]);
    int32_t step = int32_t(ctx.r[4]);
    uint32_t row = R32(page + kSelected);
    if (row < g_rows.size()) StepRow(row, step);
    ReadRows(row);
    ReadyRow(page);
    W32(page + kPageArrows + 16, uint32_t(step));  // the arrow that moves
    Call(sub_821369B8, ctx, base, page, uint32_t(step));
    ctx.r[3] = 1;
}
