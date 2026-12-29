// The mouse and the plane's keys in the RECOMP SETTINGS menu. The rest of the keys are in the F10 panel

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "app/app.h"
#include "game/keyboard.h"
#include "game/mouse_aim.h"

namespace keyboard {

namespace {

constexpr size_t kPageRows = 9;

constexpr uint64_t kPageMs = 100;

int g_slot = 0;  // the key of the selected row that Enter changes
uint64_t g_shown = 0;

std::vector<size_t> PageActions() {
    std::vector<size_t> list;
    for (size_t i = 0; i < Actions().size() && list.size() < kPageRows; i++)
        if (Actions()[i].layout == Layout::Flight) list.push_back(i);
    return list;
}

std::string Keys(size_t action, bool selected) {
    if (selected && Capturing()) return "Press a key";
    std::string text;
    for (int slot = 0; slot < kSlots; slot++) {
        if (!selected && slot && !Key(action, slot)) continue;
        std::string key = ShortLabel(Key(action, slot));
        if (slot) text += " / ";
        text += selected && slot == g_slot ? "[" + key + "]" : key;
    }
    return text;
}

}  // namespace

std::string ShortLabel(uint8_t vk) {
    static const std::map<std::string, const char*> kShort = {
        {"LEFT SHIFT", "L SHIFT"}, {"RIGHT SHIFT", "R SHIFT"}, {"LEFT CTRL", "L CTRL"},      {"RIGHT CTRL", "R CTRL"},
        {"LEFT CLICK", "L CLICK"}, {"RIGHT CLICK", "R CLICK"}, {"MIDDLE CLICK", "M CLICK"}};
    std::string label = vk ? KeyLabel(vk) : "-";
    auto it = kShort.find(label);
    return it == kShort.end() ? label : it->second;
}

std::vector<app::panel::MenuRow> MouseRows() {
    return {{"MOUSE AIM", mouse_aim::g_enabled ? "ON" : "OFF", false},
            {"PLANE FOLLOWS MOUSE", mouse_aim::g_follow ? "ON" : "OFF", !mouse_aim::g_enabled}};
}

void StepMouse(size_t row) {
    bool& on = row ? mouse_aim::g_follow : mouse_aim::g_enabled;
    on = !on;
    app::Save();
}

std::vector<app::panel::MenuRow> KeyRows(size_t selected) {
    g_shown = GetTickCount64();
    if (Capturing()) KeepCapturing();
    std::vector<app::panel::MenuRow> rows;
    for (size_t action : PageActions()) rows.push_back({Actions()[action].label, Keys(action, rows.size() == selected), false});
    return rows;
}

void StepKey() { g_slot = (g_slot + 1) % kSlots; }

void PickKey(int slot) { g_slot = slot; }

bool KeyPageOpen() { return GetTickCount64() - g_shown < kPageMs; }

void ChangeKey(size_t row) {
    std::vector<size_t> actions = PageActions();
    if (row < actions.size()) StartCapture(actions[row], g_slot);
}

}  // namespace keyboard
