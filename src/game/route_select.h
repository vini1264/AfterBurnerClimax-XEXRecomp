#pragma once
#include <cstdint>

// ROUTE SELECT at the end of a stage, which only asks for a controller's directions
namespace route_select {

bool Wanted(uint32_t from);  // does the keyboard or the mouse ask for the side looked for there

}  // namespace route_select
