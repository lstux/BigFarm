// Fichier généré par tools/themes/gen.py depuis themes/ : ne pas modifier à la main.
#pragma once

#include <Arduino.h>

namespace bf {
namespace theme {

enum Color : uint8_t { C_BG, C_SURFACE, C_SURFACE2, C_TEXT, C_MUTED, C_ACCENT, C_ACCENT2, C_HEADER1, C_HEADER2, C_BORDER, C_DANGER, C_ACCENTTEXT, C_COUNT };

struct Data {
  const char *id;
  const char *name;
  uint32_t light[C_COUNT];
  uint32_t dark[C_COUNT];
  const char *motif;  // SVG en ligne
};

extern const char kDefaultId[];
extern const Data kThemes[];
extern const size_t kThemeCount;

}  // namespace theme
}  // namespace bf
