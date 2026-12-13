#pragma once

#include <cstdint>

enum ThemePaletteSlot : uint32_t {
  ThemePaletteSlot_Base00 = 0x00,
  ThemePaletteSlot_Base01 = 0x01,
  ThemePaletteSlot_Base02 = 0x02,
  ThemePaletteSlot_Base03 = 0x03,
  ThemePaletteSlot_Base04 = 0x04,
  ThemePaletteSlot_Base05 = 0x05,
  ThemePaletteSlot_Base06 = 0x06,
  ThemePaletteSlot_Base07 = 0x07,
  ThemePaletteSlot_Base08 = 0x08,
  ThemePaletteSlot_Base09 = 0x09,
  ThemePaletteSlot_Base0A = 0x0A,
  ThemePaletteSlot_Base0B = 0x0B,
  ThemePaletteSlot_Base0C = 0x0C,
  ThemePaletteSlot_Base0D = 0x0D,
  ThemePaletteSlot_Base0E = 0x0E,
  ThemePaletteSlot_Base0F = 0x0F,
  ThemePaletteSlot_Count = 0x10,
};

struct ThemePalette {
  uint32_t argb[ThemePaletteSlot_Count];
};

bool theme_palette_register_config_values(void *handle, const char *prefix);
void theme_palette_fill_from_config_values(ThemePalette *palette);
void theme_palette_release_config_values(void);
