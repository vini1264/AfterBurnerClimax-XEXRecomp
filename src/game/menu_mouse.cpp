// The game draws its menus with a few functions: they tell where each row, arrow and button guide is on the screen.
// The row under the pointer goes in where the game asks for up and down, clicks in as a controller's buttons

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/panel.h"
#include "core/input.h"
#include "game/button_text.h"
#include "game/cursor.h"
#include "game/flight.h"
#include "game/keyboard.h"
#include "game/menu_mouse.h"
#include "game/route_select.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

// drawing
PPC_EXTERN_FUNC(__imp__sub_82207AD8);  // where to write
PPC_EXTERN_FUNC(__imp__sub_822094D0);  // writes
PPC_EXTERN_FUNC(__imp__sub_82135340);  // the bar on the selected row
PPC_EXTERN_FUNC(__imp__sub_82135800);  // the arrows either side of a value
PPC_EXTERN_FUNC(__imp__sub_8217B668);  // finds a place by name in a layout
PPC_EXTERN_FUNC(sub_822090A0);         // measures a text
// reading the controllers
PPC_EXTERN_FUNC(__imp__sub_8223BF48);  // moves a selection up and down
PPC_EXTERN_FUNC(__imp__sub_8223C0A0);  // left and right
PPC_EXTERN_FUNC(__imp__sub_8223BD90);  // the player pressing a button, -1 for none

namespace menu_mouse {

namespace {

using kernel::R32;
using kernel::R8;

// who calls
constexpr uint32_t kQuestionBar = 0x82136218;
constexpr uint32_t kGuidesWritten[] = {0x82136510, 0x82226E24, 0x821D95A4};  // menus, aircraft, Training
constexpr uint32_t kOptionsFrame = 0x8213A2D8;
constexpr uint32_t kMedalsFrame = 0x8214C874;
constexpr uint32_t kTrainingPlace = 0x82158624;
constexpr uint32_t kScorePlace = 0x8214B404;
constexpr uint32_t kControlTypeArrows = 0x821412D4;  // these two are for the shoulder buttons
constexpr uint32_t kLeaderboardArrows = 0x82149158;
constexpr uint32_t kPlaneLeft = 0x82227828;
constexpr uint32_t kPlaneRight = 0x8222785C;
constexpr uint32_t kPlanePaint = 0x822278E4;
constexpr uint32_t kContinueRight = 0x822071BC;
constexpr uint32_t kContinueLeft = 0x822071E8;
constexpr uint32_t kTrainingLeft = 0x82158E08;
constexpr uint32_t kTrainingRight = 0x82158E60;
constexpr uint32_t kTrainingUp = 0x82158E98;
constexpr uint32_t kTrainingDown = 0x82158EB0;

// every menu
constexpr uint32_t kSelected = 76;
constexpr uint32_t kValue = 80;
constexpr uint32_t kMenuSize = 0x400;  // at most, its windows are inside it

constexpr uint32_t kPauseSelected = 0x825B40EC + 80;
constexpr uint32_t kPauseHidden = 44;  // from there, a byte for each row

// the arrows
constexpr uint32_t kArrowLeftOn = 12;
constexpr uint32_t kArrowRightOn = 13;
constexpr uint32_t kArrowsX = 28;

// the route map, a stage in each column
constexpr uint32_t kStages = 15;
constexpr uint32_t kTraining = 0x825B9254;  // starts with its step, 0 to choose the stage
constexpr uint32_t kTrainingStage = 4;
constexpr uint32_t kTrainingRoute = 8;
constexpr uint32_t kTrainingForks = 0x82002760;  // by stage, 8 bytes each
constexpr uint32_t kScoreForks = 0x8200209C;     // 4 bytes each
constexpr uint32_t kForkSwapped = 2;             // its routes are the other way up

// the aircraft and CONTINUE? screens
constexpr uint32_t kPlane = 124;
constexpr uint32_t kPaint = 136;
constexpr uint32_t kContinueNo = 48;

// the screen is 1280 by 720
constexpr float kTextHeight = 32;
constexpr float kRowReach = 18;
constexpr float kRowGap = 80;  // a title is further from the rows
constexpr float kBarHalf = 340;     // around centred rows
constexpr float kBarBefore = 60;    // around the others
constexpr float kBarAfter = 810;
constexpr float kArrowReach = 26;
constexpr float kValueReach = 90;  // the left arrow moves with the value's length
constexpr float kPlaceReach = 32;

constexpr int kPressFrames = 3;
constexpr int kGapFrames = 3;
constexpr int kQuestionFrames = 75;  // the gun may still be firing when CONTINUE? shows up
constexpr int kWaitFrames = 40;      // for the selection to get to where the click was
constexpr ULONGLONG kFocusMs = 250;  // the click that brings the window back is not the game's

struct Point {
    float x = 0;
    float y = 0;
};

struct Area {
    float left, top, right, bottom;
    bool Has(Point p) const { return p.x >= left && p.x < right && p.y >= top && p.y < bottom; }
};

constexpr Area kPlaneTabs[] = {{335, 570, 520, 616}, {528, 570, 750, 616}, {758, 570, 962, 616}};
// the F-14D has its paints on the right, the other two on the left
constexpr uint32_t kTomcat = 1;
constexpr Area kTomcatPaints[] = {{850, 280, 1015, 330}, {850, 330, 1015, 385}, {850, 385, 1015, 440}, {850, 440, 1015, 505}};
constexpr Area kOtherPaints[] = {{235, 282, 410, 328}, {235, 328, 410, 376}, {235, 376, 410, 425}, {235, 425, 410, 475}};
constexpr Area kPlaneArrows[] = {{165, 495, 310, 570}, {970, 495, 1115, 570}};
constexpr Area kTomcatItself = {165, 150, 830, 495};
constexpr Area kOtherItself = {430, 150, 1120, 495};
constexpr Area kContinueAnswers[] = {{300, 280, 505, 360}, {770, 280, 975, 360}};

struct Text {
    Point at;
    bool centred = false;
};

struct Bar {
    uint32_t window;
    size_t text;  // its row's is the next one written
    bool question;
};

struct Arrows {
    float left, right, y;
    bool on[2];
    bool shoulders;
    uint16_t Button(bool right_one) const {
        if (shoulders) return right_one ? input::kRightShoulder : input::kLeftShoulder;
        return right_one ? input::kDpadRight : input::kDpadLeft;
    }
};

struct Grid {
    uint32_t menu = 0;
    Point first;
    Point step;
};

struct Place {
    Point at;
    uint32_t stage;
    uint32_t route;
};

struct Guide {
    Area area;
    uint16_t button;
};

// what a frame drew
struct Screen {
    std::vector<Text> texts;
    std::vector<Bar> bars;
    std::vector<Arrows> arrows;
    std::vector<Place> places;
    std::vector<Guide> guides;
    Grid grid;
    uint32_t training = 0;  // those the game asked a button for
    uint32_t plane = 0;
    uint32_t question = 0;
    bool taken = false;  // by a screen with its own mouse
};

Screen g_drawn;  // the last whole frame
Screen g_drawing;
bool g_on = false;
Point g_pointer;
bool g_moved = false;   // in this frame
bool g_follow = false;  // the pointer was the last to pick a row, not the keys
bool g_moved_row = false;
int g_plane_wanted = -1;
int g_paint_wanted = -1;

std::atomic<bool> g_mouse_moved{false};
std::atomic<bool> g_clicked{false};
std::atomic<bool> g_right_clicked{false};
std::atomic<int> g_wheel{0};
std::atomic<uint16_t> g_buttons{0};
int g_press = 0;
int g_gap = 0;
int g_question_shown = 0;
int g_wait = 0;  // frames left for the click to be answered

bool Near(float a, float b, float reach) { return std::abs(a - b) <= reach; }

struct Row {
    int index = -1;
    float y = 0;  // its middle
};

// the rows of the menu whose selection is kept there, by the column its texts are in
Row RowAt(uint32_t selection, uint32_t last) {
    auto bar = std::find_if(g_drawn.bars.begin(), g_drawn.bars.end(), [&](const Bar& b) {
        return b.window > selection && b.window < selection + kMenuSize;
    });
    if (bar == g_drawn.bars.end()) return {};
    const std::vector<Text>& texts = g_drawn.texts;
    std::vector<float> rows;
    Point column;
    bool centred = true;
    if (bar->question) {
        if (!bar->text) return {};
        column = texts[bar->text - 1].at;
        rows = {column.y, column.y + kTextHeight};
    } else {
        if (bar->text >= texts.size()) return {};
        column = texts[bar->text].at;
        centred = texts[bar->text].centred;
        rows = {column.y};
        // not counted by the selection, the drawing can be a frame behind it
        for (size_t i = bar->text; i-- > 0;)
            if (texts[i].at.x == column.x && texts[i].at.y < rows.front() && rows.front() - texts[i].at.y < kRowGap)
                rows.insert(rows.begin(), texts[i].at.y);
        for (size_t i = bar->text + 1; i < texts.size(); i++)
            if (texts[i].at.x == column.x && texts[i].at.y > rows.back() && texts[i].at.y - rows.back() < kRowGap)
                rows.push_back(texts[i].at.y);
    }
    if (g_pointer.x < column.x - (centred ? kBarHalf : kBarBefore) ||
        g_pointer.x > column.x + (centred ? kBarHalf : kBarAfter))
        return {};
    Row best;
    float distance = kRowReach;
    size_t row = 0;
    for (uint32_t index = 0; index <= last && row < rows.size(); index++) {
        if (selection == kPauseSelected && R8(selection + kPauseHidden + index)) continue;
        float middle = rows[row++] + kTextHeight / 2;
        float d = std::abs(g_pointer.y - middle);
        if (d <= distance) best = {int(index), middle}, distance = d;
    }
    return best;
}

// which cell of a grid of pictures, -1 for none
int CellAt(bool across, uint32_t last) {
    const Grid& grid = g_drawn.grid;
    float cell[2] = {(g_pointer.x - grid.first.x) / grid.step.x, (g_pointer.y - grid.first.y) / grid.step.y};
    for (float at : cell)
        if (!Near(at, std::round(at), 0.45f)) return -1;
    int index = int(std::round(cell[across ? 0 : 1]));
    return index >= 0 && index <= int(last) ? index : -1;
}

const Place* PlaceAt() {
    const Place* best = nullptr;
    float distance = kPlaceReach;
    for (const Place& place : g_drawn.places) {
        float d = std::hypot(place.at.x - g_pointer.x, place.at.y - g_pointer.y);
        if (d < distance) best = &place, distance = d;
    }
    return best;
}

template <size_t N>
int AreaAt(const Area (&areas)[N]) {
    for (size_t i = 0; i < N; i++)
        if (areas[i].Has(g_pointer)) return int(i);
    return -1;
}

// the selection the pointer asks for, and what a click on it presses
struct Pick {
    bool found = false;
    bool there = false;  // the game has got to it
    uint16_t button = input::kA;
};

struct Asked {
    uint32_t selection = 0;
    uint32_t last = 0;
};
Asked g_rows_asked, g_rows_seen;    // the menu that asked for up and down
Asked g_value_asked, g_value_seen;  // for left and right

Pick PickRow() {
    uint32_t selection = g_rows_seen.selection;
    if (!selection) return {};
    uint32_t menu = selection - kSelected;
    if (g_drawn.grid.menu == menu) {
        int down = CellAt(false, g_rows_seen.last);
        int across = g_value_seen.selection ? CellAt(true, g_value_seen.last) : -1;
        return {down >= 0 && across >= 0, down == int(R32(selection)) && across == int(R32(menu + kValue))};
    }
    Row row = RowAt(selection, g_rows_seen.last);
    if (row.index < 0) return {};
    Pick pick{true, row.index == int(R32(selection))};
    for (const Arrows& arrows : g_drawn.arrows) {
        if (!Near(arrows.y, row.y, kRowReach)) continue;
        bool left_half = g_pointer.x > arrows.left - kValueReach && g_pointer.x < (arrows.left + arrows.right) / 2;
        if (keyboard::KeyPageOpen()) {
            if (g_pointer.x > arrows.left && g_pointer.x < arrows.right) keyboard::PickKey(left_half ? 0 : 1);
            return pick;
        }
        pick.button = left_half ? input::kDpadLeft : input::kDpadRight;
        if (!arrows.on[0] && !arrows.on[1]) pick.button = 0;
    }
    return pick;
}

Pick PickPlace() {
    const Place* place = PlaceAt();
    if (!place) return {};
    if (g_drawn.training)
        return {true, R32(g_drawn.training + kTrainingStage) == place->stage &&
                          R32(g_drawn.training + kTrainingRoute) == place->route};
    uint32_t menu = g_value_seen.selection - kValue;
    return {g_value_seen.selection != 0,
            R32(menu + kValue) == place->stage && R32(menu + kSelected) == place->route};
}

// false to try again next frame
bool Click() {
    for (const Guide& guide : g_drawn.guides)
        if (guide.area.Has(g_pointer)) {
            Press(guide.button);
            return true;
        }
    for (const Arrows& arrows : g_drawn.arrows)
        for (int right = 0; right < 2; right++)
            if (Near(g_pointer.x, right ? arrows.right : arrows.left, kArrowReach) &&
                Near(g_pointer.y, arrows.y, kArrowReach)) {
                if (arrows.on[right]) Press(arrows.Button(right));
                return true;
            }
    if (g_drawn.plane) {
        int plane = int(R32(g_drawn.plane + kPlane));
        bool tomcat = plane == kTomcat;
        if (int tab = AreaAt(kPlaneTabs); tab >= 0) g_plane_wanted = tab;
        else if (int paint = AreaAt(tomcat ? kTomcatPaints : kOtherPaints); paint >= 0) g_paint_wanted = paint;
        else if (int arrow = AreaAt(kPlaneArrows); arrow >= 0) Press(arrow ? input::kDpadRight : input::kDpadLeft);
        else if ((tomcat ? kTomcatItself : kOtherItself).Has(g_pointer)) Press(input::kA);
        if (g_plane_wanted == plane) g_plane_wanted = -1;
        return true;
    }
    if (g_drawn.question) {
        int answer = AreaAt(kContinueAnswers);
        if (answer < 0) return true;
        if (int(R32(g_drawn.question + kContinueNo)) != answer) return false;
        Press(input::kA);
        return true;
    }
    bool map = !g_drawn.places.empty();
    Pick pick = map ? PickPlace() : PickRow();
    if (pick.found && !pick.there) return false;
    if (pick.found) {
        if (pick.button) Press(pick.button);
        return true;
    }
    bool choice = map || g_drawn.grid.menu || !g_drawn.bars.empty();
    if (!g_drawn.arrows.empty()) {
        choice = std::none_of(g_drawn.arrows.begin(), g_drawn.arrows.end(), [](const Arrows& arrows) {
            return g_pointer.x > arrows.left && g_pointer.x < arrows.right && Near(g_pointer.y, arrows.y, kArrowReach);
        });
    }
    if (!choice && (!flight::InStage() || flight::InMenu())) Press(input::kA);
    return true;
}

void Answer() {
    if (g_press) {
        if (!--g_press) {
            g_buttons = 0;
            g_gap = kGapFrames;
        }
        return;
    }
    if (g_gap && g_gap--) return;
    if (g_drawn.taken) return;
    if (g_clicked.exchange(false)) g_wait = kWaitFrames;
    if (g_wait) {
        g_follow = true;
        g_wait = Click() ? 0 : g_wait - 1;
        return;
    }
    bool back = g_right_clicked.exchange(false);
    int wheel = g_wheel.load() / WHEEL_DELTA;
    if (back) {
        bool only_enter = !g_drawn.arrows.empty() && !g_drawn.guides.empty() &&
                          std::none_of(g_drawn.guides.begin(), g_drawn.guides.end(),
                                       [](const Guide& guide) { return guide.button == input::kB; });
        if (!flight::InStage() || flight::InMenu() || g_drawn.plane) Press(only_enter ? input::kA : input::kB);
    } else if (wheel) {
        g_wheel -= (wheel > 0 ? 1 : -1) * WHEEL_DELTA;
        Press(wheel > 0 ? input::kDpadUp : input::kDpadDown);
    }
}

void Forget() {
    g_clicked = false;
    g_right_clicked = false;
    g_wheel = 0;
    g_buttons = 0;
    g_press = 0;
    g_gap = 0;
    g_wait = 0;
    g_plane_wanted = -1;
    g_paint_wanted = -1;
}

// what the pointer puts in a selection, false to leave it
bool Move(uint32_t selection, int target) {
    if (!g_on || !g_follow || g_moved_row || target < 0 || target == int(R32(selection))) return false;
    g_moved_row = true;  // a row that is refused is asked for again in the same frame
    kernel::W32(selection, uint32_t(target));
    return true;
}

int RowWanted(uint32_t selection, uint32_t last) {
    uint32_t menu = selection - kSelected;
    if (g_drawn.grid.menu == menu) return CellAt(true, INT_MAX) >= 0 ? CellAt(false, last) : -1;
    if (g_drawn.places.empty()) return RowAt(selection, last).index;
    const Place* place = PlaceAt();
    return place && R32(menu + kValue) == place->stage ? int(place->route) : -1;
}

int ValueWanted(uint32_t selection, uint32_t last) {
    uint32_t menu = selection - kValue;
    if (g_drawn.grid.menu == menu) return CellAt(false, INT_MAX) >= 0 ? CellAt(true, last) : -1;
    const Place* place = g_drawn.training ? nullptr : PlaceAt();
    return place && place->stage <= last ? int(place->stage) : -1;
}

// a button the pointer asks of the screens that read their own
bool Wanted(uint32_t from, uint32_t screen) {
    const Place* place = nullptr;
    int route = 0;
    switch (from) {
        case kPlaneLeft:
            g_drawing.plane = screen;
            return g_plane_wanted >= 0 && g_plane_wanted < int(R32(screen + kPlane));
        case kPlaneRight:
            if (g_plane_wanted == int(R32(screen + kPlane))) g_plane_wanted = -1;
            return g_plane_wanted > int(R32(screen + kPlane));
        case kPlanePaint:
            if (g_paint_wanted == int(R32(screen + kPaint))) g_paint_wanted = -1;
            return g_paint_wanted >= 0;
        case kContinueLeft:
            g_drawing.question = screen;
            return g_follow && AreaAt(kContinueAnswers) == 0 && R32(screen + kContinueNo) == 1;
        case kContinueRight:
            return g_follow && AreaAt(kContinueAnswers) == 1 && R32(screen + kContinueNo) == 0;
        case kTrainingLeft:
        case kTrainingRight:
        case kTrainingUp:
        case kTrainingDown:
            g_drawing.training = screen;
            place = g_follow ? PlaceAt() : nullptr;
            break;
    }
    if (!place) return false;
    uint32_t stage = R32(screen + kTrainingStage);
    if (from == kTrainingLeft) return place->stage < stage;
    if (from == kTrainingRight) return place->stage > stage;
    if (place->stage != stage) return false;
    route = int(place->route) - int(R32(screen + kTrainingRoute));
    if (R32(kTrainingForks + stage * 8) == kForkSwapped) route = -route;
    return from == kTrainingUp ? route < 0 : route > 0;
}

uint32_t Scratch() {
    static uint32_t at = mem::AllocSystem(512);
    return at;
}

float Measure(PPCContext& ctx, uint8_t* base, const std::string& text) {
    PPCContext call = ctx;
    uint32_t out = Scratch();
    std::memcpy(kernel::HostPtr(out + 16), text.c_str(), text.size() + 1);
    call.r[1] -= 256;
    call.r[3] = out;
    call.r[4] = out + 16;
    sub_822090A0(call, base);
    return float(int32_t(R32(out + 8)) - int32_t(R32(out)));
}

// "(B):Back  (A):Enter" ending at that point
void AddGuides(PPCContext& ctx, uint8_t* base, const char* text, Point end) {
    struct Part {
        float from, to;  // from the end
        uint16_t button;
    };
    static std::map<std::string, std::vector<Part>> known;
    auto [it, fresh] = known.try_emplace(button_text::Shown(text));
    if (fresh) {
        const std::string all = text;
        if (all.size() > 300) return;
        float width = Measure(ctx, base, all);
        static const std::map<char, uint16_t> kGlyphs = {
            {'\x84', input::kB}, {'\x85', input::kA}, {'\x86', input::kY}, {'\x87', input::kX}};
        for (size_t at = 0; (at = all.find('\xC2', at)) != std::string::npos; at += 2) {
            auto glyph = kGlyphs.find(at + 1 < all.size() ? all[at + 1] : 0);
            if (glyph == kGlyphs.end()) continue;
            size_t next = all.find("  ", at);
            float from = at ? Measure(ctx, base, all.substr(0, at)) : 0;
            float to = next == std::string::npos ? width : Measure(ctx, base, all.substr(0, next));
            it->second.push_back({from - width, to - width, glyph->second});
        }
    }
    for (const Part& part : it->second)
        g_drawing.guides.push_back(
            {{end.x + part.from - 6, end.y - 4, end.x + part.to + 6, end.y + kTextHeight + 4}, part.button});
}

// the score's map only looks for the place it is at
void AddScorePlaces(PPCContext& ctx, uint8_t* base, uint32_t layout) {
    for (uint32_t stage = 0; stage < kStages; stage++) {
        uint32_t fork = R32(kScoreForks + stage * 4);
        for (uint32_t route = 0; route < (fork ? 2u : 1u); route++) {
            const char* suffix = !fork ? "" : fork == kForkSwapped ? (route ? "s" : "") : (route ? "b" : "a");
            char name[32];
            std::snprintf(name, sizeof(name), "p_route_%02u%s_c", stage + 1, suffix);
            std::memcpy(kernel::HostPtr(Scratch()), name, sizeof(name));
            PPCContext call = ctx;
            call.r[1] -= 256;
            call.r[3] = layout;
            call.r[4] = Scratch();
            __imp__sub_8217B668(call, base);
            if (uint32_t at = uint32_t(call.r[3])) g_drawing.places.push_back({{GF(at), GF(at + 4)}, stage, route});
        }
    }
}

}  // namespace

bool Pointing() { return g_drawn.plane || g_drawn.question || g_drawn.taken; }

void Press(uint16_t button) {
    g_buttons = button;
    g_press = kPressFrames;
}

Mouse Take() {
    g_drawing.taken = true;
    if (!g_on) return {};
    int wheel = g_wheel.load() / WHEEL_DELTA;
    g_wheel -= wheel * WHEEL_DELTA;
    return {true, g_pointer.x, g_pointer.y, g_moved, g_clicked.exchange(false), g_right_clicked.exchange(false), wheel};
}

uint16_t Buttons() { return g_buttons; }

void Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp) {
    static ULONGLONG focused = 0;
    static LPARAM rest = 0;
    switch (msg) {
        case WM_SETFOCUS: focused = GetTickCount64(); break;
        case WM_MOUSEMOVE:
            if (lp != rest) g_mouse_moved = true;  // Windows sends it too when a window opens or closes
            rest = lp;
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (GetTickCount64() - focused > kFocusMs) g_clicked = true;
            break;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONDBLCLK:
            if (app::panel::IsOpen()) {  // goes back there too
                intptr_t result = 0;
                app::panel::Message(hwnd, WM_KEYDOWN, VK_ESCAPE, 0, &result);
                break;
            }
            if (GetTickCount64() - focused > kFocusMs) g_right_clicked = true;
            break;
        case WM_MOUSEWHEEL: g_wheel += GET_WHEEL_DELTA_WPARAM(wp); break;
    }
}

void Update() {
    g_drawn = std::move(g_drawing);
    g_drawing = {};
    g_rows_seen = g_rows_asked;
    g_value_seen = g_value_asked;
    g_rows_asked = {};
    g_value_asked = {};
    g_moved_row = false;
    RECT frame{};
    g_on = input::KeyboardPort() >= 0 && GetForegroundWindow() == app::Window() && !app::panel::IsOpen() &&
           !keyboard::Capturing() && !flight::Flying() && cursor::Frame(frame);
    if (!g_on) {
        Forget();
        return;
    }
    POINT at{};
    GetCursorPos(&at);
    g_pointer.x = float(at.x - frame.left) * 1280 / float(frame.right - frame.left);
    g_pointer.y = float(at.y - frame.top) * 720 / float(frame.bottom - frame.top);
    g_moved = g_mouse_moved.exchange(false);
    if (g_moved) g_follow = true;
    g_question_shown = g_drawn.question ? g_question_shown + 1 : 0;
    if (g_question_shown && g_question_shown < kQuestionFrames) {
        g_follow = false;
        g_clicked = false;
    }
    Answer();
}

void PictureMoved(uint32_t from, uint32_t picture, uint32_t to) {
    if (from != kOptionsFrame && from != kMedalsFrame) return;
    bool options = from == kOptionsFrame;
    Grid& grid = g_drawing.grid;
    grid.menu = picture - (options ? 464 : 348);
    grid.step = options ? Point{122, 56} : Point{90, 101};
    grid.first = {GF(to) - float(R32(grid.menu + kValue)) * grid.step.x,
                  GF(to + 4) - float(R32(grid.menu + kSelected)) * grid.step.y};
}

}  // namespace menu_mouse

using namespace menu_mouse;

PPC_FUNC(sub_82207AD8) {
    g_drawing.texts.push_back({{float(ctx.f[1]), float(ctx.f[2])}});
    __imp__sub_82207AD8(ctx, base);
}

PPC_FUNC(sub_822094D0) {
    uint32_t from = uint32_t(ctx.lr);
    uint32_t text = uint32_t(ctx.r[5]);
    if (!g_drawing.texts.empty()) {
        Text& last = g_drawing.texts.back();
        if (R8(uint32_t(ctx.r[3])) == 2 || (R8(uint32_t(ctx.r[3])) == '%' && ctx.r[4] && R8(uint32_t(ctx.r[4])) == 2))
            last.centred = true;
        if (std::count(std::begin(kGuidesWritten), std::end(kGuidesWritten), from) && text)
            AddGuides(ctx, base, static_cast<const char*>(kernel::HostPtr(text)), last.at);
    }
    __imp__sub_822094D0(ctx, base);
}

PPC_FUNC(sub_82135340) {
    g_drawing.bars.push_back({uint32_t(ctx.r[3]), g_drawing.texts.size(), uint32_t(ctx.lr) == kQuestionBar});
    __imp__sub_82135340(ctx, base);
}

PPC_FUNC(sub_82135800) {
    uint32_t arrows = uint32_t(ctx.r[3]);
    float half = float(ctx.f[3]) / 2 + 12;
    float y = float(ctx.f[2]) + 2 + kTextHeight / 2;
    uint32_t from = uint32_t(ctx.lr);
    __imp__sub_82135800(ctx, base);
    float x = GF(arrows + kArrowsX);
    g_drawing.arrows.push_back(
        {x - half, x + half, y, {R8(arrows + kArrowLeftOn) != 0, R8(arrows + kArrowRightOn) != 0},
         from == kControlTypeArrows || from == kLeaderboardArrows});
}

PPC_FUNC(sub_8217B668) {
    uint32_t from = uint32_t(ctx.lr);
    uint32_t layout = uint32_t(ctx.r[3]);
    uint32_t stack = uint32_t(ctx.r[1]);
    if (from == kScorePlace) {
        PPCContext call = ctx;
        AddScorePlaces(call, base, layout);
    }
    __imp__sub_8217B668(ctx, base);
    uint32_t at = uint32_t(ctx.r[3]);
    if (from == kTrainingPlace && at && !R32(kTraining))
        g_drawing.places.push_back({{GF(at), GF(at + 4)}, R32(stack + 92), R32(stack + 88)});
}

PPC_FUNC(sub_8223BF48) {
    uint32_t selection = uint32_t(ctx.r[3]);
    uint32_t last = uint32_t(ctx.r[4]);
    g_rows_asked = {selection, last};
    __imp__sub_8223BF48(ctx, base);
    if (uint8_t(ctx.r[3])) g_follow = false;
    else if (Move(selection, RowWanted(selection, last))) ctx.r[3] = 1;
}

PPC_FUNC(sub_8223C0A0) {
    uint32_t selection = uint32_t(ctx.r[3]);
    uint32_t last = uint32_t(ctx.r[4]);
    g_value_asked = {selection, last};
    __imp__sub_8223C0A0(ctx, base);
    if (uint8_t(ctx.r[3])) g_follow = false;
    else if (Move(selection, ValueWanted(selection, last))) ctx.r[3] = 1;
}

PPC_FUNC(sub_8223BD90) {
    uint32_t from = uint32_t(ctx.lr);
    uint32_t screen = uint32_t(ctx.r[31]);
    __imp__sub_8223BD90(ctx, base);
    bool wanted = Wanted(from, screen);
    if (int32_t(ctx.r[3]) < 0) {
        if ((wanted && g_on) || route_select::Wanted(from)) ctx.r[3] = 0;
    } else if ((from >= kTrainingLeft && from <= kTrainingDown) || from == kContinueLeft || from == kContinueRight) {
        g_follow = false;
    }
}
