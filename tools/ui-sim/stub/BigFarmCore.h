#pragma once
#include "Arduino.h"
namespace bf { class JsonWriter; bool timeValid(); String moduleId(); const char *firmwareVersion(); String nowText(); String humanBytes(uint64_t); String hostName(); }
// Thèmes : mêmes données que le firmware (générées depuis themes/themes.json).
#include "../../../firmware/common/BigFarmCore/src/bf_theme_data.h"
namespace bf { namespace theme { const Data &current(); uint32_t screen(Color c); bool set(const String &id); uint32_t revision(); } }
