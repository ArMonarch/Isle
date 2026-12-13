#include "theme.hpp"

#include <config/values/types/ColorValue.hpp>
#include <cstdio>
#include <plugins/PluginAPI.hpp>

static const uint32_t theme_palette_default_argb[ThemePaletteSlot_Count] = {
    0xFF181818, 0xFF282828, 0xFF383838, 0xFF585858, 0xFFB8B8B8, 0xFFD8D8D8, 0xFFE8E8E8, 0xFFF8F8F8,
    0xFFAB4642, 0xFFDC9656, 0xFFF7CA88, 0xFFA1B56C, 0xFF86C1B9, 0xFF7CAFC2, 0xFFBA8BAF, 0xFFA16946,
};

static char theme_palette_config_value_names[ThemePaletteSlot_Count][32];
static SP<Config::Values::CColorValue> theme_palette_config_values[ThemePaletteSlot_Count];

static bool theme_palette_register_config_value_for_slot(void *handle, const char *prefix, ThemePaletteSlot slot) {
  char *name = theme_palette_config_value_names[slot];
  size_t name_capacity = sizeof(theme_palette_config_value_names[slot]);
  int name_length = snprintf(name, name_capacity, "%s:base%02X", prefix, slot);
  if (name_length < 0 || (size_t)name_length >= name_capacity)
    return false;
  theme_palette_config_values[slot] = makeShared<Config::Values::CColorValue>(
      name, "Base16 palette colour", (Config::INTEGER)theme_palette_default_argb[slot]
  );
  if (!HyprlandAPI::addConfigValueV2(handle, theme_palette_config_values[slot])) {
    theme_palette_config_values[slot] = nullptr;
    return false;
  }
  return true;
}

bool theme_palette_register_config_values(void *handle, const char *prefix) {
  bool all_registered = true;
  for (uint32_t slot = 0; slot < ThemePaletteSlot_Count; slot++)
    all_registered &= theme_palette_register_config_value_for_slot(handle, prefix, (ThemePaletteSlot)slot);
  return all_registered;
}

void theme_palette_fill_from_config_values(ThemePalette *palette) {
  for (uint32_t slot = 0; slot < ThemePaletteSlot_Count; slot++) {
    const SP<Config::Values::CColorValue> &value = theme_palette_config_values[slot];
    palette->argb[slot] = value ? (uint32_t)value->value() : theme_palette_default_argb[slot];
  }
}

void theme_palette_release_config_values(void) {
  for (uint32_t slot = 0; slot < ThemePaletteSlot_Count; slot++)
    theme_palette_config_values[slot] = nullptr;
}
