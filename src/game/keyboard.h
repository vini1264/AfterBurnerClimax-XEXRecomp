#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "app/panel.h"

namespace keyboard {

void Pad(int port, input::Pad& pad);  // adds the menus' keys and pause to the port the settings give the keyboard
int FlightSide();       // the keys flying to a side, -1 left and 1 right
bool FlightConfirms();  // the gun or Enter newly pressed in flight

// key_binds.cpp

enum class Layout { Flight, Menu };
enum class Control { Button, Up, Down, Left, Right, Gun, Missile, Climax, Faster, Slower };

constexpr int kSlots = 2;

struct Action {
    const char* name;  // in settings.toml
    const char* label;
    Layout layout;
    Control control;
    uint16_t button;
    uint8_t keys[kSlots];  // virtual keys at first, the mouse's buttons among them, 0 for none
};

std::span<const Action> Actions();
uint8_t Key(size_t action, int slot);
void Bind(size_t action, int slot, uint8_t vk);  // another action's key is swapped with the one it had
void RestoreKeys();
std::string KeyLabel(uint8_t vk);
std::string ShortLabel(uint8_t vk);  // for the game's menus

// GameInfo::load and save
void Load(const void* table);
void Save(void* table);

// keyboard_tab.cpp

void AddTab();  // GameInfo::init
bool Message(uint32_t msg, uintptr_t wp, intptr_t lp);  // window thread, true takes a key pressed for a new binding
void StartCapture(size_t action, int slot);  // the next key pressed is bound to it
bool Capturing();
void KeepCapturing();  // each frame, or the wait ends
void CancelCapture();

// keyboard_menu.cpp: the pages of RECOMP SETTINGS

std::vector<app::panel::MenuRow> MouseRows();
void StepMouse(size_t row);
std::vector<app::panel::MenuRow> KeyRows(size_t selected);
void StepKey();             // Enter changes the row's other key
void ChangeKey(size_t row);
void PickKey(int slot);     // the one Enter changes
bool KeyPageOpen();

}  // namespace keyboard
