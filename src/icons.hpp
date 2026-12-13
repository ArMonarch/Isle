#pragma once

#include <cstdint>

static inline const double ICON_VIEWBOX_SIZE = 16.0;

enum IsleIcon : uint32_t {
  IsleIcon_ModeFloating = 0,
  IsleIcon_ModeTiled = 1,
  IsleIcon_Minimize = 2,
  IsleIcon_Maximize = 3,
  IsleIcon_Close = 4,
  IsleIcon_Restore = 5,
  IsleIcon_Count = 6,
};

struct IsleIconShape {
  const float *points;
  const uint32_t *contour_point_counts;
  uint32_t contour_count;
};

#define ISLE_ARRAY_COUNT(array) ((uint32_t)(sizeof(array) / sizeof((array)[0])))

static const float isle_icon_mode_floating_points[] = {
    13.0f,   8.0f,
    12.83f,  9.294f,
    12.33f,  10.5f,
    11.536f, 11.536f,
    10.5f,   12.33f,
    9.294f,  12.83f,
    8.0f,    13.0f,
    6.706f,  12.83f,
    5.5f,    12.33f,
    4.464f,  11.536f,
    3.67f,   10.5f,
    3.17f,   9.294f,
    3.0f,    8.0f,
    3.17f,   6.706f,
    3.67f,   5.5f,
    4.464f,  4.464f,
    5.5f,    3.67f,
    6.706f,  3.17f,
    8.0f,    3.0f,
    9.294f,  3.17f,
    10.5f,   3.67f,
    11.536f, 4.464f,
    12.33f,  5.5f,
    12.83f,  6.706f,
    12.0f,   8.0f,
    11.864f, 9.035f,
    11.464f, 10.0f,
    10.828f, 10.828f,
    10.0f,   11.464f,
    9.035f,  11.864f,
    8.0f,    12.0f,
    6.965f,  11.864f,
    6.0f,    11.464f,
    5.172f,  10.828f,
    4.536f,  10.0f,
    4.136f,  9.035f,
    4.0f,    8.0f,
    4.136f,  6.965f,
    4.536f,  6.0f,
    5.172f,  5.172f,
    6.0f,    4.536f,
    6.965f,  4.136f,
    8.0f,    4.0f,
    9.035f,  4.136f,
    10.0f,   4.536f,
    10.828f, 5.172f,
    11.464f, 6.0f,
    11.864f, 6.965f,
};
static const uint32_t isle_icon_mode_floating_contour_point_counts[] = {24, 24};

static const float isle_icon_mode_tiled_points[] = {
    4.0f,  4.0f,
    12.0f, 4.0f,
    12.0f, 12.0f,
    4.0f,  12.0f,
    5.0f,  5.0f,
    11.0f, 5.0f,
    11.0f, 11.0f,
    5.0f,  11.0f,
};
static const uint32_t isle_icon_mode_tiled_contour_point_counts[] = {4, 4};

static const float isle_icon_minimize_points[] = {
    8.0f,    11.707f,
    2.0f,    5.707f,
    2.707f,  5.0f,
    8.0f,    10.293f,
    13.293f, 5.0f,
    14.0f,   5.707f,
};
static const uint32_t isle_icon_minimize_contour_point_counts[] = {6};

static const float isle_icon_maximize_points[] = {
    8.0f,    4.293f,
    2.0f,    10.293f,
    2.707f,  11.0f,
    8.0f,    5.707f,
    13.293f, 11.0f,
    14.0f,   10.293f,
};
static const uint32_t isle_icon_maximize_contour_point_counts[] = {6};

static const float isle_icon_close_points[] = {
    4.0f,    3.152f,
    3.152f,  4.0f,
    7.152f,  8.0f,
    3.152f,  12.0f,
    4.0f,    12.848f,
    8.0f,    8.848f,
    12.0f,   12.848f,
    12.848f, 12.0f,
    8.848f,  8.0f,
    12.848f, 4.0f,
    12.0f,   3.152f,
    8.0f,    7.152f,
};
static const uint32_t isle_icon_close_contour_point_counts[] = {12};

static const float isle_icon_restore_points[] = {
    8.0f,    2.293f,
    7.646f,  2.646f,
    2.293f,  8.0f,
    8.0f,    13.707f,
    13.707f, 8.0f,
    8.0f,    3.707f,
    12.293f, 8.0f,
    8.0f,    12.293f,
    3.707f,  8.0f,
};
static const uint32_t isle_icon_restore_contour_point_counts[] = {5, 4};

static const IsleIconShape isle_icon_shapes[IsleIcon_Count] = {
    {
        .points = isle_icon_mode_floating_points,
        .contour_point_counts = isle_icon_mode_floating_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_mode_floating_contour_point_counts),
    },
    {
        .points = isle_icon_mode_tiled_points,
        .contour_point_counts = isle_icon_mode_tiled_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_mode_tiled_contour_point_counts),
    },
    {
        .points = isle_icon_minimize_points,
        .contour_point_counts = isle_icon_minimize_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_minimize_contour_point_counts),
    },
    {
        .points = isle_icon_maximize_points,
        .contour_point_counts = isle_icon_maximize_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_maximize_contour_point_counts),
    },
    {
        .points = isle_icon_close_points,
        .contour_point_counts = isle_icon_close_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_close_contour_point_counts),
    },
    {
        .points = isle_icon_restore_points,
        .contour_point_counts = isle_icon_restore_contour_point_counts,
        .contour_count = ISLE_ARRAY_COUNT(isle_icon_restore_contour_point_counts),
    },
};
