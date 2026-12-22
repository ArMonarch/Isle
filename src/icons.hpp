#pragma once

#include <cstdint>

static inline const double ICON_VIEWBOX_SIZE = 16.0;

enum IsleIcon : uint32_t {
  IsleIcon_Minimize = 0,
  IsleIcon_Maximize = 1,
  IsleIcon_Close = 2,
  IsleIcon_Restore = 3,
  IsleIcon_Count = 4,
};

struct IsleIconShape {
  const float *points;
  const uint32_t *contour_point_counts;
  uint32_t contour_count;
};

#define ISLE_ARRAY_COUNT(array) ((uint32_t)(sizeof(array) / sizeof((array)[0])))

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
