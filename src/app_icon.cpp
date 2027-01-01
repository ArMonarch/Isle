#include "app_icon.hpp"

#include <cctype>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

static const uint32_t APP_ICON_HICOLOR_SIZE_COUNT = 12;
static const uint32_t APP_ICON_FILE_EXTENSION_COUNT = 2;
static const uint32_t APP_ICON_DESKTOP_FILE_NAME_COUNT = 2;

static const char *const app_icon_hicolor_sizes[APP_ICON_HICOLOR_SIZE_COUNT] = {
    "32x32",   "16x16@2",  "48x48",   "64x64",     "32x32@2",   "128x128",
    "256x256", "scalable", "512x512", "128x128@2", "256x256@2", "1024x1024",
};

static const char *const app_icon_file_extensions[APP_ICON_FILE_EXTENSION_COUNT] = {"png", "svg"};

static bool app_icon_path_is_a_regular_file(const char *path) {
  struct stat status;
  return stat(path, &status) == 0 && S_ISREG(status.st_mode);
}

static bool app_icon_find_regular_file_at_relative_path_in_xdg_data_home_then_xdg_data_directories(
    const char *relative_path,
    char *path,
    size_t path_capacity
) {
  const char *home = getenv("XDG_DATA_HOME");
  const char *home_suffix = "";
  if (!home || !home[0]) {
    home = getenv("HOME");
    home_suffix = "/.local/share";
  }
  if (home && (size_t)snprintf(path, path_capacity, "%s%s/%s", home, home_suffix, relative_path) < path_capacity &&
      app_icon_path_is_a_regular_file(path))
    return true;

  const char *directories = getenv("XDG_DATA_DIRS");
  if (!directories || !directories[0])
    directories = "/usr/local/share:/usr/share";
  while (directories[0]) {
    size_t length = strcspn(directories, ":");
    if (length > 0 &&
        (size_t)snprintf(path, path_capacity, "%.*s/%s", (int)length, directories, relative_path) < path_capacity &&
        app_icon_path_is_a_regular_file(path))
      return true;
    directories += length + (directories[length] == ':');
  }
  return false;
}

static void app_icon_read_icon_name_from_first_whole_icon_line_of_desktop_file_if_any(
    const char *desktop_file_path,
    char *icon_name,
    size_t icon_name_capacity
) {
  FILE *file = fopen(desktop_file_path, "re");
  if (!file)
    return;
  char line[PATH_MAX];
  bool next_read_starts_line = true;
  while (fgets(line, sizeof(line), file)) {
    size_t length = strlen(line);
    const bool read_starts_line = next_read_starts_line;
    const bool read_ends_line = (length > 0 && line[length - 1] == '\n') || feof(file);
    next_read_starts_line = read_ends_line;
    if (!read_starts_line || !read_ends_line || strncmp(line, "Icon=", 5) != 0)
      continue;
    while (length > 5 && isspace((unsigned char)line[length - 1]))
      line[--length] = '\0';
    const char *value = line + 5;
    while (isspace((unsigned char)value[0]))
      value++;
    if (value[0])
      snprintf(icon_name, icon_name_capacity, "%s", value);
    break;
  }
  fclose(file);
}

bool app_icon_find_file_path_for_window_class(const char *window_class, char *path, size_t path_capacity) {
  char lower_case_class[NAME_MAX];
  size_t class_length = strlen(window_class);
  if (class_length == 0 || class_length >= sizeof(lower_case_class) || strchr(window_class, '/'))
    return false;
  for (size_t i = 0; i <= class_length; i++)
    lower_case_class[i] = (char)tolower((unsigned char)window_class[i]);

  char relative_path[PATH_MAX];
  char icon_name[PATH_MAX];
  snprintf(icon_name, sizeof(icon_name), "%s", window_class);
  const char *const desktop_file_names[APP_ICON_DESKTOP_FILE_NAME_COUNT] = {window_class, lower_case_class};
  for (uint32_t name = 0; name < APP_ICON_DESKTOP_FILE_NAME_COUNT; name++) {
    char desktop_file_path[PATH_MAX];
    snprintf(relative_path, sizeof(relative_path), "applications/%s.desktop", desktop_file_names[name]);
    if (app_icon_find_regular_file_at_relative_path_in_xdg_data_home_then_xdg_data_directories(
            relative_path, desktop_file_path, sizeof(desktop_file_path)
        )) {
      app_icon_read_icon_name_from_first_whole_icon_line_of_desktop_file_if_any(
          desktop_file_path, icon_name, sizeof(icon_name)
      );
      break;
    }
  }

  if (icon_name[0] == '/')
    return (size_t)snprintf(path, path_capacity, "%s", icon_name) < path_capacity &&
           app_icon_path_is_a_regular_file(path);
  if (strchr(icon_name, '/'))
    return false;

  for (uint32_t size = 0; size < APP_ICON_HICOLOR_SIZE_COUNT; size++) {
    for (uint32_t extension = 0; extension < APP_ICON_FILE_EXTENSION_COUNT; extension++) {
      if ((size_t)snprintf(
              relative_path, sizeof(relative_path), "icons/hicolor/%s/apps/%s.%s", app_icon_hicolor_sizes[size],
              icon_name, app_icon_file_extensions[extension]
          ) < sizeof(relative_path) &&
          app_icon_find_regular_file_at_relative_path_in_xdg_data_home_then_xdg_data_directories(
              relative_path, path, path_capacity
          ))
        return true;
    }
  }
  for (uint32_t extension = 0; extension < APP_ICON_FILE_EXTENSION_COUNT; extension++) {
    if ((size_t)snprintf(
            relative_path, sizeof(relative_path), "pixmaps/%s.%s", icon_name, app_icon_file_extensions[extension]
        ) < sizeof(relative_path) &&
        app_icon_find_regular_file_at_relative_path_in_xdg_data_home_then_xdg_data_directories(
            relative_path, path, path_capacity
        ))
      return true;
  }
  return false;
}
